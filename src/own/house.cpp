// Planner's own building parts: a foundation, walls with doors and windows, floors and roofs. Through the SDK only, as any other mod would do it.
// The amounts are those of plain wood framing: a stud each 16 inches, sheets of 4 by 8 feet, a tenth more for what is cut off.
#include "own.h"
#include "road.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <vector>

namespace own {
static const PlannerApi* api;
static constexpr double STUD = .4064, RAFTER = .61, SHEET = 2.973, WASTE = 1.1, EIGHT = 2.44, TWELVE = 3.66, SIXTEEN = 4.88, SQUARE = 3.07;      // metres, and m2 for a sheet and a bundle of shingles
static double Of(const PlanPiece* p, const char* key) { return api->Option(p, key); }
static double High(double x, double z) { return api->Ground(x, z); }
struct List {
    PlanNeed* out; int most, n = 0;
    void Put(const char* item, double amount) { if (amount > 1e-6 && n < most) { snprintf(out[n].item, sizeof out[n].item, "%s", item); out[n++].amount = amount; } }
    void Whole(const char* item, double amount) { Put(item, std::ceil(amount - 1e-6)); }
    void Sheets(const char* item, double area) { Whole(item, area * WASTE / SHEET); }
};
static int Say(PlanFact* out, int most, int n, const char* title, const char* form, double v) { if (n >= most) return n; snprintf(out[n].title, sizeof out[n].title, "%s", title); snprintf(out[n].text, sizeof out[n].text, form, v); return n + 1; }

// ---- the foundation. Its top is a bit above the highest ground under it, and the rest of it is in the ground or on fill
static int FootPlace(PlanPiece* p, char*, int) {
    double s[3]; if (!api->Size(p, s)) return 1;
    double high = -1e9; const double c = std::cos(p->yaw), n = std::sin(p->yaw); for (int i = -2; i <= 2; i++) for (int j = -2; j <= 2; j++) { const double a = i * s[0] / 4, b = j * s[1] / 4, y = High(p->at[0] + a * c + b * n, p->at[2] - a * n + b * c); if (std::isfinite(y)) high = std::max(high, y); }
    if (high > -1e8 && p->at[1] < high + .1) p->at[1] = high + .1 - s[2];      // else it stands on a pad
    return 1;
}
static road::Dirt FootDirt(const PlanPiece* p, const double s[3]) { road::Dirt d; const double a = std::sin(p->yaw) * s[1] / 2, b = std::cos(p->yaw) * s[1] / 2, y = p->at[1] - .1; road::Strip(High, s[0], p->at[0] - a, y, p->at[2] - b, p->at[0] + a, y, p->at[2] + b, &d); return d; }
static int FootNeeds(const PlanPiece* p, PlanNeed* out, int most) {
    double s[3]; List l{ out, most }; if (!api->Size(p, s)) return 0;
    const road::Dirt d = FootDirt(p, s); l.Put("concrete_m3", s[0] * s[1] * s[2]); l.Put("gravel_m3", s[0] * s[1] * .1); l.Put("dig_m3", d.dig); l.Put("fill_m3", d.fill); return l.n;
}
static int AreaFacts(const PlanPiece* p, PlanFact* out, int most) { double s[3]; return api->Size(p, s) ? Say(out, most, 0, "Area", "%.0f m2", s[0] * s[1]) : 0; }

// ---- walls
static bool Inside(const char* type) { return !strcmp(type, "building.wall.inside"); }
static int WallNeeds(const PlanPiece* p, PlanNeed* out, int most) {
    double s[3]; List l{ out, most }; if (!api->Size(p, s)) return 0;
    PlanPiece in[32]; const int holes = std::min(api->Openings(p->id, in, 32), 32); double area = s[1] * s[2], beside = 0, header = 0; for (int i = 0; i < holes; i++) { double o[3]; if (!api->Size(&in[i], o)) continue; area -= o[0] * o[2]; beside += 4 - std::floor(o[0] / STUD); header += 2 * (o[0] + .2); }
    area = std::max(0., area); const double tall = std::max(1., std::ceil(s[2] / EIGHT - .02)), studs = std::max(2., std::ceil(s[1] / STUD) + 1 + beside);
    l.Whole(s[0] >= .14 ? "lumber_2x6" : "lumber_2x4", studs * tall + std::ceil(3 * s[1] / EIGHT)); l.Whole("lumber_2x10", header / TWELVE); l.Sheets("drywall", Inside(p->type) ? 2 * area : area);
    if (!Inside(p->type)) { l.Sheets("osb", area); l.Put("siding_m2", area * WASTE); l.Put("insulation_m2", area); }
    return l.n;
}
static int DoorNeeds(const PlanPiece* p, PlanNeed* out, int most) { List l{ out, most }; l.Put(!strcmp(p->type, "building.window") ? "window" : !strcmp(p->type, "building.door.garage") ? "garage_door" : "door", 1); return l.n; }

// ---- what lies on the walls. A roof rises from the outside of the walls to its ridge, which runs along its length
static int FloorNeeds(const PlanPiece* p, PlanNeed* out, int most) {
    double s[3]; List l{ out, most }; if (!api->Size(p, s)) return 0;
    const double w = std::min(s[0], s[1]), m = std::max(s[0], s[1]); l.Whole("lumber_2x10", (std::ceil(m / STUD) + 1) * std::ceil(w / TWELVE - .02) + std::ceil(2 * m / TWELVE)); l.Sheets("osb", w * m); l.Sheets("drywall", w * m); return l.n;
}
enum Sort { GABLE, HIP, SHED };
static Sort Which(const char* type) { return !strcmp(type, "building.roof.hip") ? HIP : !strcmp(type, "building.roof.shed") ? SHED : GABLE; }
struct Roof { double w, l, out, slope, high; };                   // half the width and length of the walls, how far it reaches out, its rise for each metre, and how high the ridge is over the walls
static bool Read(const PlanPiece* p, Roof* r) {
    double s[3]; if (!api->Size(p, s)) return false;
    r->w = s[0] / 2; r->l = s[1] / 2; r->out = Of(p, "overhang"); r->slope = Of(p, "pitch") / 12; r->high = r->slope * (Which(p->type) == SHED ? s[0] : Which(p->type) == HIP ? std::min(r->w, r->l) : r->w); return true;
}
static int RoofFaces(const PlanPiece* p, PlanFace* out, int most) {
    Roof r; if (!Read(p, &r) || most < 6) return 0;
    const double x = r.w + r.out, z = r.l + r.out, low = -r.out * r.slope, h = r.high; int n = 0; auto Put = [&](PlanPoint a, PlanPoint b, PlanPoint c, PlanPoint d) { out[n++] = { { a, b, c, d } }; };
    switch (Which(p->type)) {
    case GABLE: for (int s : { -1, 1 }) { Put({ s * x, low, -z }, { s * x, low, z }, { 0, h, z }, { 0, h, -z }); Put({ -r.w, 0, s * r.l }, { r.w, 0, s * r.l }, { 0, h, s * r.l }, { 0, h, s * r.l }); } break;
    case HIP: { const bool along = r.l >= r.w; const double k = std::max(0., along ? r.l - r.w : r.w - r.l), i = along ? 0 : k, j = along ? k : 0;      // where the ridge ends
        for (int s : { -1, 1 }) { Put({ s * x, low, -z }, { s * x, low, z }, { s * i, h, j }, { s * i, h, -j }); Put({ -x, low, s * z }, { x, low, s * z }, { i, h, s * j }, { -i, h, s * j }); } break; }
    case SHED: { const double top = h + r.out * r.slope; Put({ x, low, -z }, { x, low, z }, { -x, top, z }, { -x, top, -z }); Put({ -r.w, 0, -r.l }, { -r.w, 0, r.l }, { -r.w, h, r.l }, { -r.w, h, -r.l }); for (int s : { -1, 1 }) Put({ r.w, 0, s * r.l }, { -r.w, 0, s * r.l }, { -r.w, h, s * r.l }, { -r.w, h, s * r.l }); break; }
    }
    return n;
}
static double RoofArea(const Roof& r) { return 4 * (r.w + r.out) * (r.l + r.out) * std::sqrt(1 + r.slope * r.slope); }
static double Ends(const PlanPiece* p, const Roof& r) { return Which(p->type) == GABLE ? 2 * r.w * r.high : Which(p->type) == SHED ? 2 * r.w * r.high + 2 * r.l * r.high : 0; }      // the wall that closes it, m2
static int RoofNeeds(const PlanPiece* p, PlanNeed* out, int most) {
    Roof r; List l{ out, most }; if (!Read(p, &r)) return 0;
    const double area = RoofArea(r), k = std::sqrt(1 + r.slope * r.slope), run = (Which(p->type) == SHED ? 2 : 1) * (r.w + r.out) * k, many = (std::ceil(2 * (r.l + r.out) / RAFTER) + 1) * (Which(p->type) == SHED ? 1 : 2), ends = Ends(p, r);
    l.Whole("lumber_2x8", many * std::ceil(run / SIXTEEN - .02) + std::ceil(2 * r.l / SIXTEEN)); l.Sheets("osb", area + ends); l.Whole("shingles", area * WASTE / SQUARE); l.Put("underlayment_m2", area * WASTE);
    if (ends > 0) { l.Whole("lumber_2x4", ends / STUD / EIGHT * WASTE); l.Put("siding_m2", ends * WASTE); } return l.n;
}
static int RoofFacts(const PlanPiece* p, PlanFact* out, int most) { Roof r; if (!Read(p, &r)) return 0; return Say(out, most, Say(out, most, 0, "Roof", "%.0f m2", RoofArea(r)), "Ridge", "%.1f m over the walls", r.high); }

static void Check() {
    std::vector<PlanPiece> all((size_t)std::max(0, api->Pieces("building.", nullptr, 0))); all.resize((size_t)std::min(api->Pieces("building.", all.data(), (int)all.size()), (int)all.size()));
    std::set<uint32_t> in; std::vector<PlanPiece> walls; for (const PlanPiece& p : all) if (p.ends[0]) { walls.push_back(p); PlanPiece o[64]; const int n = std::min(api->Openings(p.id, o, 64), 64); for (int i = 0; i < n; i++) in.insert(o[i].id); }
    for (const PlanPiece& p : all) {
        if (p.state != PLAN_PLANNED) continue;
        if ((!strncmp(p.type, "building.door", 13) || !strcmp(p.type, "building.window")) && !in.count(p.id)) { api->Warn(p.id, !strcmp(p.type, "building.window") ? "This window is in no wall" : "This door is in no wall"); continue; }
        if (strncmp(p.type, "building.roof", 13) && strcmp(p.type, "building.floor")) continue;
        double s[3]; if (!api->Size(&p, s)) continue;
        bool held = false; const double c = std::cos(p.yaw), n = std::sin(p.yaw); for (const PlanPiece& w : walls) { PlanPiece a, b; double k[3]; if (held || !api->Piece(w.ends[0], &a) || !api->Piece(w.ends[1], &b) || !api->Size(&w, k) || std::fabs(a.at[1] + k[2] - p.at[1]) > .15) continue; const double x = (a.at[0] + b.at[0]) / 2 - p.at[0], z = (a.at[2] + b.at[2]) / 2 - p.at[2]; held = std::fabs(x * c - z * n) < s[0] / 2 + .3 && std::fabs(x * n + z * c) < s[1] / 2 + .3; }
        if (!held) api->Warn(p.id, strcmp(p.type, "building.floor") ? "No walls hold up this roof" : "No walls hold up this floor");
    }
}

void House(const PlannerApi* planner) {
    api = planner; if (!api || api->version < 3) return;
    const PlanSection s = { "buildings", "Buildings", 0x7A4A28, Check }; api->Section(&s);
    struct Part { const char *type, *title, *about; int shape, flags; double w, l, h; std::vector<PlanOption> set; unsigned color; int (*place)(PlanPiece*, char*, int); int (*facts)(const PlanPiece*, PlanFact*, int); int (*needs)(const PlanPiece*, PlanNeed*, int); int (*faces)(const PlanPiece*, PlanFace*, int); };
    const PlanOption wide = { "width", "Width", "m", 1, 60, .25, 8 }, longer = { "length", "Length", "m", 1, 60, .25, 10 }, pitch = { "pitch", "Pitch", "in 12", 1, 14, 1, 5 }, over = { "overhang", "Overhang", "m", 0, 1.2, .1, .4 };
    const Part parts[] = {
        { "building.foundation", "Foundation", "A concrete slab to build on. Draw it from corner to corner. It is level, a bit above the highest ground under it.", PLAN_THING, PLAN_SPREAD, 8, 10, .3, { wide, longer, { "height", "Thickness", "m", .1, 1.2, .05, .3 } }, 0xA8A8A0, FootPlace, AreaFacts, FootNeeds, nullptr },
        { "building.wall", "Outside wall", "Draw it from corner to corner. Doors and windows go in it afterwards.", PLAN_LINE, PLAN_UPRIGHT, .15, 0, 2.4, { { "height", "Height", "m", 1, 8, .1, 2.4 }, { "width", "Thickness", "m", .1, .4, .05, .15 } }, 0xD8C090, nullptr, nullptr, WallNeeds, nullptr },
        { "building.wall.inside", "Inside wall", "Splits a building into rooms.", PLAN_LINE, PLAN_UPRIGHT, .1, 0, 2.4, { { "height", "Height", "m", 1, 8, .1, 2.4 }, { "width", "Thickness", "m", .1, .4, .05, .1 } }, 0xB8C8B8, nullptr, nullptr, WallNeeds, nullptr },
        { "building.door", "Door", "Goes in a wall.", PLAN_THING, PLAN_OPENING, .9, .08, 2.1, { { "width", "Width", "m", .6, 2.4, .1, .9 }, { "height", "Height", "m", 1.9, 3, .1, 2.1 } }, 0xA85C28, nullptr, nullptr, DoorNeeds, nullptr },
        { "building.window", "Window", "Goes in a wall, as high as you set it.", PLAN_THING, PLAN_OPENING, 1.2, .06, 1.2, { { "width", "Width", "m", .3, 4, .1, 1.2 }, { "height", "Height", "m", .3, 3, .1, 1.2 }, { "sill", "Above the floor", "m", 0, 4, .1, .9 } }, 0x58B0E0, nullptr, nullptr, DoorNeeds, nullptr },
        { "building.door.garage", "Garage door", "Wide enough for a pickup. Make it bigger for a truck.", PLAN_THING, PLAN_OPENING, 2.7, .08, 2.1, { { "width", "Width", "m", 2.4, 8, .1, 2.7 }, { "height", "Height", "m", 2.1, 6, .1, 2.1 } }, 0xC8C8C8, nullptr, nullptr, DoorNeeds, nullptr },
        { "building.floor", "Upper floor", "Lies on the walls. Build the next storey on it.", PLAN_THING, PLAN_ON_TOP, 8, 10, .3, { wide, longer }, 0xC89850, nullptr, AreaFacts, FloorNeeds, nullptr },
        { "building.roof.gable", "Gable roof", "Two slopes and a ridge. R turns the ridge the other way.", PLAN_THING, PLAN_ON_TOP, 8, 10, 1.6, { wide, longer, pitch, over }, 0xB04030, nullptr, RoofFacts, RoofNeeds, RoofFaces },
        { "building.roof.hip", "Hip roof", "Slopes on all four sides.", PLAN_THING, PLAN_ON_TOP, 8, 10, 1.6, { wide, longer, pitch, over }, 0xB04030, nullptr, RoofFacts, RoofNeeds, RoofFaces },
        { "building.roof.shed", "Shed roof", "One slope. Set a low pitch for a flat roof.", PLAN_THING, PLAN_ON_TOP, 8, 10, 1.6, { wide, longer, { "pitch", "Pitch", "in 12", .25, 12, .25, 2 }, over }, 0xB04030, nullptr, RoofFacts, RoofNeeds, RoofFaces },
    };
    for (const Part& p : parts) {
        PlanKind k = {}; k.type = p.type; k.title = p.title; k.about = p.about; k.section = "buildings"; k.shape = p.shape; k.flags = p.flags; k.w = (float)p.w; k.l = (float)p.l; k.h = (float)p.h;
        k.options = p.set.data(); k.option_count = (int)p.set.size(); k.place = p.place; k.facts = p.facts; k.needs = p.needs; api->Tell(&k);
        PlanForm f = {}; f.size = sizeof f; f.type = p.type; f.color = p.color; f.faces = p.faces; api->Form(&f);
    }
}
}
