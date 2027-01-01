// Planner's own building parts: a foundation, walls with doors and windows, floors and roofs. Through the SDK only, as any other mod would do it.
// The amounts are those of plain wood framing: a stud each 16 inches, sheets of 4 by 8 feet, a tenth more for what is cut off.
#include "own.h"
#include "road.h"
#include "shape.h"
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
    area = std::max(0., area); if (!strcmp(p->type, "building.wall.foundation")) { l.Put("concrete_m3", area * s[0]); l.Put("rebar_m", area * 6); return l.n; }
    if (!strcmp(p->type, "building.wall.block")) { l.Whole("concrete_block", area * 12.5 * 1.05); l.Put("concrete_m3", area * .02); return l.n; }
    const double tall = std::max(1., std::ceil(s[2] / EIGHT - .02)), studs = std::max(2., std::ceil(s[1] / STUD) + 1 + beside);
    l.Whole(s[0] >= .14 ? "lumber_2x6" : "lumber_2x4", studs * tall + std::ceil(3 * s[1] / EIGHT)); l.Whole("lumber_2x10", header / TWELVE); l.Sheets("drywall", Inside(p->type) ? 2 * area : area);
    if (!Inside(p->type)) { l.Sheets("osb", area); l.Put("siding_m2", area * WASTE); l.Put("insulation_m2", area); }
    return l.n;
}
// What one buys for an opening. The first that its type begins with
static const char* const BUY[][2] = {
    { "building.window.store", "window_m2" }, { "building.window.double", "window_double" }, { "building.window.triple", "window_triple" }, { "building.window.slider", "window_slider" }, { "building.window.picture", "window_m2" }, { "building.window", "window" },
    { "building.door.garage.double", "garage_door_double" }, { "building.door.garage", "garage_door" }, { "building.door.rollup", "rollup_door" }, { "building.door.double", "door_double" }, { "building.door.french", "door_french" }, { "building.door.slider", "door_slider" },
    { "building.door.glass", "door_glass" }, { "building.door.sidelights", "door_sidelights" }, { "building.door.side", "door_side" }, { "building.door.security", "door_security" }, { "building.door.closet", "door_closet" }, { "building.door.sliding.inside", "door_barn" }, { "building.door.inside", "door_inside" }, { "building.door.opening", "" }, { "building.door", "door" },
};
static int DoorNeeds(const PlanPiece* p, PlanNeed* out, int most) {
    List l{ out, most }; double s[3]; if (!api->Size(p, s)) return 0;
    for (const auto& b : BUY) if (!strncmp(p->type, b[0], strlen(b[0]))) { if (*b[1]) l.Put(b[1], strstr(b[1], "_m2") ? s[0] * s[2] : 1); break; }
    return l.n;
}
static int DoorFaces(const PlanPiece* p, PlanFace* out, int most) { return OpeningFaces(api, p, out, most); }

// ---- what covers a wall: outside, or a finish on the inside. Its area is what is left between the openings
static double Covers(const PlanPiece* p) {
    static std::vector<PlanFace> v; const int n = api->Faces(p->id, nullptr, 0); if (n <= 0) return 0; v.resize((size_t)n); api->Faces(p->id, v.data(), n); const double x = std::sin(p->yaw), z = std::cos(p->yaw); double sum = 0;
    for (const PlanFace& f : v) { const PlanPoint u{ f.p[1].x - f.p[0].x, f.p[1].y - f.p[0].y, f.p[1].z - f.p[0].z }, w{ f.p[3].x - f.p[0].x, f.p[3].y - f.p[0].y, f.p[3].z - f.p[0].z }; const double nx = u.y * w.z - u.z * w.y, ny = u.z * w.x - u.x * w.z, nz = u.x * w.y - u.y * w.x, m = std::sqrt(nx * nx + ny * ny + nz * nz); if (std::fabs(nx * x + nz * z) > .9 * m) sum += m; }
    return sum;
}
static const char* const SKIN[][2] = { { "building.facade.siding", "siding_m2" }, { "building.facade.brick", "brick_m2" }, { "building.facade.stone", "stone_m2" }, { "building.facade.stucco", "stucco_m2" }, { "building.facade.wood", "wood_siding_m2" }, { "building.facade.metal", "metal_panel_m2" }, { "building.finish.tile", "tile_m2" }, { "building.finish.wood", "wood_panel_m2" } };
static int SkinNeeds(const PlanPiece* p, PlanNeed* out, int most) { List l{ out, most }; for (const auto& s : SKIN) if (!strcmp(s[0], p->type)) l.Put(s[1], Covers(p) * WASTE); return l.n; }
static int SkinFacts(const PlanPiece* p, PlanFact* out, int most) { const double a = Covers(p); return a > 0 ? Say(out, most, 0, "Area", "%.1f m2", a) : 0; }
static int AwningFaces(const PlanPiece* p, PlanFace* out, int most) {      // from the wall down to its front edge
    double s[3]; if (!api->Size(p, s)) return 0; Faces f{ out, most }; const double w = s[0] / 2, l = s[1] / 2, h = s[2], y = h * .25; f.Quad({ -w, h, -l }, { w, h, -l }, { w, y, l }, { -w, y, l }); f.Up(-w, w, 0, y, l); for (double x : { -w, w }) f.Quad({ x, 0, l }, { x, y, l }, { x, h, -l }, { x, h, -l }); return f.n;
}
static int RailNeeds(const PlanPiece* p, PlanNeed* out, int most) { double s[3]; List l{ out, most }; if (api->Size(p, s)) l.Put("railing_m", s[1]); return l.n; }
static int OneNeeds(const PlanPiece* p, PlanNeed* out, int most) {
    List l{ out, most }; double s[3]; if (!api->Size(p, s)) return 0;
    if (!strcmp(p->type, "building.awning")) l.Put("awning", 1); else if (!strcmp(p->type, "building.sign")) l.Put("sign_m2", s[0] * s[2]); else if (!strcmp(p->type, "building.column")) l.Put("column", 1); else if (!strcmp(p->type, "building.pier") || !strcmp(p->type, "building.footing")) { l.Put("concrete_m3", s[0] * s[1] * s[2]); l.Put("rebar_m", 4 * (s[0] + s[1] + s[2])); }
    return l.n;
}
static int PierPlace(PlanPiece* p, char*, int) { double s[3]; if (const double y = High(p->at[0], p->at[2]); api->Size(p, s) && std::isfinite(y) && std::fabs(p->at[1] - y) < .05) p->at[1] = y + (strcmp(p->type, "building.footing") ? .15 : 0) - s[2]; return 1; }      // most of it is in the ground
static int StairsFaces(const PlanPiece* p, PlanFace* out, int most) { return StairFaces(api, p, out, most); }
static int StairsFacts(const PlanPiece* p, PlanFact* out, int most) { return StairFacts(api, p, out, most); }
static int StairsFlights(const PlanPiece* p, PlanFlight* out, int most) { return StairFlights(api, p, out, most); }
static int StairsLandings(const PlanPiece* p, PlanLanding* out, int most) { return StairLandings(api, p, out, most); }
static int StairsNeeds(const PlanPiece* p, PlanNeed* out, int most) { return StairNeeds(api, p, out, most); }

// ---- what lies on the walls. A roof rises from the outside of the walls to its ridge, which runs along its length
// The openings for stairs in it, in m2. more: how many meters of joist they take more than they save: a double one beside them and a double header at both ends. turned: the joists run along its length
static double Holes(const PlanPiece* p, bool turned, double* more) {
    PlanGap g[32]; const int n = p->id ? std::min(api->Gaps(p->id, g, 32), 32) : 0; double sum = 0, s[3]; if (n <= 0 || !api->Size(p, s)) return 0; std::vector<double> x, z; const double span = turned ? s[1] : s[0];
    for (int i = 0; i < n; i++) { for (int k : { -1, 1 }) { x.push_back(g[i].at[0] + k * g[i].wide / 2); z.push_back(g[i].at[1] + k * g[i].lng / 2); } const double along = turned ? g[i].lng : g[i].wide, across = turned ? g[i].wide : g[i].lng; *more += (i && g[i - 1].cause == g[i].cause ? 0 : 2 * span) + 4 * across - std::floor(across / STUD) * along; }
    std::sort(x.begin(), x.end()); std::sort(z.begin(), z.end());      // two of them may lie over each other: that part counts once
    for (size_t i = 0; i + 1 < x.size(); i++) for (size_t j = 0; j + 1 < z.size(); j++) { const double a = (x[i] + x[i + 1]) / 2, b = (z[j] + z[j + 1]) / 2; if (std::any_of(g, g + n, [&](const PlanGap& q) { return std::fabs(a - q.at[0]) < q.wide / 2 && std::fabs(b - q.at[1]) < q.lng / 2; })) sum += (x[i + 1] - x[i]) * (z[j + 1] - z[j]); }
    return sum;
}
static int FloorNeeds(const PlanPiece* p, PlanNeed* out, int most) {
    double s[3], more = 0; List l{ out, most }; if (!api->Size(p, s)) return 0;
    const double w = std::min(s[0], s[1]), m = std::max(s[0], s[1]), area = std::max(0., w * m - Holes(p, s[0] > s[1], &more)); l.Whole("lumber_2x10", (std::ceil(m / STUD) + 1) * std::ceil(w / TWELVE - .02) + std::ceil(2 * m / TWELVE) + std::ceil(more / TWELVE - .02)); l.Sheets("osb", area); l.Sheets("drywall", area); return l.n;
}
static int FloorFacts(const PlanPiece* p, PlanFact* out, int most) { double s[3], more = 0; if (!api->Size(p, s)) return 0; const double gone = Holes(p, false, &more); const int n = Say(out, most, 0, "Area", "%.0f m2", s[0] * s[1] - gone); return gone > 0 ? Say(out, most, n, "Opening for stairs", "%.1f m2", gone) : n; }
enum Sort { GABLE, HIP, SHED };
static Sort Which(const char* type) { return !strcmp(type, "building.roof.hip") ? HIP : !strcmp(type, "building.roof.shed") || !strcmp(type, "building.roof.flat") ? SHED : GABLE; }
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
    std::vector<PlanPiece> any((size_t)std::max(0, api->Pieces("", nullptr, 0))); any.resize((size_t)std::min(api->Pieces("", any.data(), (int)any.size()), (int)any.size()));      // walls of other mods hold a door or a roof as well as ours
    std::set<uint32_t> in; std::vector<PlanPiece> walls; for (const PlanPiece& p : any) if (double a[3], b[3]; p.ends[0] && api->Line(p.id, a, b)) { walls.push_back(p); PlanPiece o[64]; const int n = std::min(api->Openings(p.id, o, 64), 64); for (int i = 0; i < n; i++) in.insert(o[i].id); }
    for (const PlanPiece& p : all) {
        if (p.state != PLAN_PLANNED) continue;
        if (!strncmp(p.type, "building.stairs", 15) || !strcmp(p.type, "building.steps") || !strcmp(p.type, "building.ramp")) { if (const char* w = StairWrong(api, &p)) api->Warn(p.id, w); continue; }
        if ((!strncmp(p.type, "building.door", 13) || !strncmp(p.type, "building.window", 15)) && !in.count(p.id)) { api->Warn(p.id, !strncmp(p.type, "building.window", 15) ? "This window is in no wall" : "This door is in no wall"); continue; }
        if (strncmp(p.type, "building.roof", 13) && strcmp(p.type, "building.floor")) continue;
        double s[3]; if (!api->Size(&p, s)) continue;
        bool held = false; const double c = std::cos(p.yaw), n = std::sin(p.yaw); for (const PlanPiece& w : walls) { PlanPiece a, b; double k[3]; if (held || !api->Piece(w.ends[0], &a) || !api->Piece(w.ends[1], &b) || !api->Size(&w, k) || k[0] < .08 || std::fabs(a.at[1] + k[2] - p.at[1]) > .15) continue; const double x = (a.at[0] + b.at[0]) / 2 - p.at[0], z = (a.at[2] + b.at[2]) / 2 - p.at[2]; held = std::fabs(x * c - z * n) < s[0] / 2 + .3 && std::fabs(x * n + z * c) < s[1] / 2 + .3; }
        if (!held) api->Warn(p.id, strcmp(p.type, "building.floor") ? "No walls hold up this roof" : "No walls hold up this floor");
    }
}

void House(const PlannerApi* planner) {
    api = planner; if (!api || api->version < 5) return;
    const PlanSection s = { "buildings", "Buildings", 0x7A4A28, Check }; api->Section(&s);
    struct Part { const char *type, *title, *about; int shape, flags; double w, l, h; std::vector<PlanOption> set; unsigned color; const char* tabs; int (*place)(PlanPiece*, char*, int) = nullptr; int (*facts)(const PlanPiece*, PlanFact*, int) = nullptr; int (*needs)(const PlanPiece*, PlanNeed*, int) = nullptr; int (*faces)(const PlanPiece*, PlanFace*, int) = nullptr; };
    const PlanOption wide = { "width", "Width", "m", 1, 60, .25, 8 }, longer = { "length", "Length", "m", 1, 60, .25, 10 }, pitch = { "pitch", "Pitch", "in 12", 1, 14, 1, 5 }, over = { "overhang", "Overhang", "m", 0, 1.2, .1, .4 }, from = { "from", "Starts at", "m", 0, 8, .1, 0 }, up = { "up", "Goes up to", "m", 0, 8, .1, 0 };
    auto W = [](double least, double most, double usual) { return PlanOption{ "width", "Width", "m", least, most, .1, usual }; }; auto H = [](double least, double most, double usual) { return PlanOption{ "height", "Height", "m", least, most, .1, usual }; }; auto L = [](double least, double most, double usual) { return PlanOption{ "length", "Length", "m", least, most, .1, usual }; }; auto S = [](double usual) { return PlanOption{ "sill", "Above the floor", "m", 0, 4, .1, usual }; };
    constexpr unsigned GLASS = 0x58B0E0, WOOD = 0xA85C28, METAL = 0xC8C8C8, STONE = 0xA8A8A0; const char *const WINDOWS = "exterior/windows", *const DOORS = "exterior/doors", *const INSIDE = "interior/doors", *const BOTH = "exterior/doors, interior/doors", *const STAIRS = "exterior/stairs, interior/stairs", *const SKINS = "exterior/facades", *const FINISH = "interior/finish";
    auto Hole = [&](const char* type, const char* title, const char* about, double w, double h, std::vector<PlanOption> set, unsigned color, const char* tabs) { return Part{ type, title, about, PLAN_THING, PLAN_OPENING, w, .08, h, std::move(set), color, tabs, nullptr, nullptr, DoorNeeds, DoorFaces }; };
    auto Skin = [&](const char* type, const char* title, const char* about, double thick, unsigned color, const char* tabs, PlanOption top) { return Part{ type, title, about, PLAN_THING, PLAN_ON_WALL | PLAN_ON_SIDE, 3, thick, 2.4, { from, top }, color, tabs, nullptr, SkinFacts, SkinNeeds, nullptr }; };
    auto Roof_ = [&](const char* type, const char* title, const char* about, PlanOption p) { return Part{ type, title, about, PLAN_THING, PLAN_ON_TOP, 8, 10, 1.6, { wide, longer, p, over }, 0xB04030, "exterior/roofs", nullptr, RoofFacts, RoofNeeds, RoofFaces }; };
    const Part parts[] = {
        { "building.foundation", "Foundation", "A concrete slab to build on. Draw it from corner to corner. It is level, a bit above the highest ground under it.", PLAN_THING, PLAN_SPREAD, 8, 10, .3, { wide, longer, { "height", "Thickness", "m", .1, 1.2, .05, .3 } }, STONE, "foundations/building", FootPlace, AreaFacts, FootNeeds, nullptr },
        { "building.wall.foundation", "Foundation wall", "Poured concrete, for a crawl space or a basement. Lay a floor on it and build on that.", PLAN_LINE, PLAN_UPRIGHT, .2, 0, .9, { H(.3, 3.5, .9), { "width", "Thickness", "m", .15, .5, .05, .2 } }, STONE, "foundations/building", nullptr, nullptr, WallNeeds, nullptr },
        { "building.footing", "Footing", "A concrete pad in the ground, below a post or a column.", PLAN_THING, PLAN_FREE, .9, .9, .3, { W(.4, 4, .9), L(.4, 4, .9), H(.2, 1.5, .3) }, STONE, "foundations/building", PierPlace, nullptr, OneNeeds, nullptr },
        { "building.pier", "Pier", "Concrete in a hole, for a deck or a shed. It comes 15 cm out of the ground.", PLAN_THING, PLAN_FREE, .3, .3, 1.2, { H(.4, 4, 1.2) }, STONE, "foundations/building", PierPlace, nullptr, OneNeeds, nullptr },
        { "building.wall", "Outside wall", "Draw it from corner to corner. Doors and windows go in it afterwards.", PLAN_LINE, PLAN_UPRIGHT, .15, 0, 2.4, { { "height", "Height", "m", 1, 8, .1, 2.4 }, { "width", "Thickness", "m", .1, .4, .05, .15 } }, 0xD8C090, "exterior/walls", nullptr, nullptr, WallNeeds, nullptr },
        { "building.wall.block", "Block wall", "Concrete blocks, for a garage, a shop or a warehouse.", PLAN_LINE, PLAN_UPRIGHT, .2, 0, 3, { H(.6, 10, 3), { "width", "Thickness", "m", .1, .4, .05, .2 } }, 0xB0B0AC, "exterior/walls", nullptr, nullptr, WallNeeds, nullptr },
        { "building.wall.inside", "Inside wall", "Splits a building into rooms.", PLAN_LINE, PLAN_UPRIGHT, .1, 0, 2.4, { { "height", "Height", "m", 1, 8, .1, 2.4 }, { "width", "Thickness", "m", .1, .4, .05, .1 } }, 0xB8C8B8, "exterior/inside_walls, interior/walls", nullptr, nullptr, WallNeeds, nullptr },
        Hole("building.window", "Window", "Slides up. Goes in a wall, as high as you set it.", 1.2, 1.2, { { "width", "Width", "m", .3, 4, .1, 1.2 }, { "height", "Height", "m", .3, 3, .1, 1.2 }, { "sill", "Above the floor", "m", 0, 4, .1, .9 } }, GLASS, WINDOWS),
        Hole("building.window.double", "Double wide window", "Two windows in one frame.", 1.8, 1.2, { W(1.2, 4, 1.8), H(.6, 3, 1.2), S(.9) }, GLASS, WINDOWS),
        Hole("building.window.triple", "Triple window", "Three windows in one frame, for a living room.", 2.7, 1.4, { W(1.8, 5, 2.7), H(.6, 3, 1.4), S(.7) }, GLASS, WINDOWS),
        Hole("building.window.slider", "Sliding window", "One half slides behind the other.", 1.5, 1, { W(.8, 4, 1.5), H(.4, 2, 1), S(1.1) }, GLASS, WINDOWS),
        Hole("building.window.picture", "Picture window", "One big pane that does not open.", 2.4, 1.5, { W(.6, 5, 2.4), H(.6, 3, 1.5), S(.6) }, GLASS, WINDOWS),
        Hole("building.window.casement", "Casement window", "Opens like a door.", .7, 1.2, { W(.4, 3, .7), H(.4, 2.4, 1.2), S(.9) }, GLASS, WINDOWS),
        Hole("building.window.small", "Small window", "High up, for a bathroom or a basement.", .9, .5, { W(.3, 2, .9), H(.3, 1, .5), S(1.6) }, GLASS, WINDOWS),
        Hole("building.window.store", "Store front", "Glass from the floor up.", 3.9, 2.4, { W(1, 12, 3.9), H(1.8, 6, 2.4), S(0) }, GLASS, WINDOWS),
        Hole("building.door", "Front door", "Six panels, a handle and a lock. Goes in a wall.", .9, 2.1, { { "width", "Width", "m", .6, 2.4, .1, .9 }, { "height", "Height", "m", 1.9, 3, .1, 2.1 } }, 0x4E8C94, DOORS),
        Hole("building.door.side", "Side door", "Glass on top and panels below. For the side or the back of a house, or a garage.", .9, 2.1, { W(.7, 1.2, .9), H(1.9, 3, 2.1) }, 0xE0DED4, DOORS),
        Hole("building.door.security", "Security door", "Steel with bars in front of it.", .9, 2.1, { W(.7, 1.4, .9), H(1.9, 3, 2.1) }, 0x505860, DOORS),
        Hole("building.door.double", "Double door", "Two doors that open away from each other.", 1.8, 2.1, { W(1.2, 3, 1.8), H(1.9, 3, 2.1) }, WOOD, BOTH),
        Hole("building.door.sidelights", "Front door with side windows", "A door with a narrow window on each side.", 1.7, 2.1, { W(1.4, 2.6, 1.7), H(1.9, 3, 2.1) }, WOOD, DOORS),
        Hole("building.door.french", "French doors", "Two doors full of small panes.", 1.6, 2.1, { W(1.2, 3, 1.6), H(1.9, 3, 2.1) }, GLASS, BOTH),
        Hole("building.door.slider", "Sliding glass door", "To a patio or a deck.", 1.8, 2.1, { W(1.5, 5, 1.8), H(1.9, 3, 2.1) }, GLASS, DOORS),
        Hole("building.door.glass", "Glass door", "For a shop or an office.", 1, 2.1, { W(.8, 1.4, 1), H(1.9, 3, 2.1) }, GLASS, BOTH),
        Hole("building.door.garage", "Garage door", "Wide enough for a pickup. Make it bigger for a truck.", 2.7, 2.1, { { "width", "Width", "m", 2.4, 8, .1, 2.7 }, { "height", "Height", "m", 2.1, 6, .1, 2.1 } }, METAL, DOORS),
        Hole("building.door.garage.double", "Double garage door", "For two cars side by side.", 4.9, 2.1, { W(4, 8, 4.9), H(2.1, 4, 2.1) }, METAL, DOORS),
        Hole("building.door.rollup", "Roll-up door", "For a warehouse or a loading dock. A truck fits through.", 3.7, 4.2, { W(2.4, 8, 3.7), H(2.4, 7, 4.2) }, METAL, DOORS),
        Hole("building.door.inside", "Inside door", "Between two rooms.", .8, 2.1, { W(.6, 1.2, .8), H(1.9, 3, 2.1) }, 0xC8A070, INSIDE),
        Hole("building.door.closet", "Closet doors", "They fold to the sides.", 1.5, 2.1, { W(.9, 3, 1.5), H(1.9, 3, 2.1) }, 0xC8A070, INSIDE),
        Hole("building.door.sliding.inside", "Barn door", "Slides along the wall beside it.", .9, 2.1, { W(.7, 1.8, .9), H(1.9, 3, 2.1) }, 0xC8A070, INSIDE),
        Hole("building.door.opening", "Opening without a door", "A frame and nothing in it.", 1.2, 2.1, { W(.6, 6, 1.2), H(1.9, 6, 2.1) }, 0xC8A070, BOTH),
        { "building.stairs", "Stairs", "Straight up to the next floor. R turns them.", PLAN_THING, 0, 1, 3.8, 2.7, { H(.4, 8, 2.7), W(.7, 4, 1), L(.5, 14, 3.8) }, 0xC89850, STAIRS, nullptr, StairsFacts, StairsNeeds, StairsFaces },
        { "building.stairs.corner", "Stairs around a corner", "A landing halfway, and on to the right.", PLAN_THING, 0, 2.7, 2.7, 2.7, { H(1, 8, 2.7), W(1.8, 8, 2.7), L(1.8, 8, 2.7), { "flight", "Width of the stairs", "m", .7, 2, .1, 1 } }, 0xC89850, STAIRS, nullptr, StairsFacts, StairsNeeds, StairsFaces },
        { "building.stairs.back", "Stairs back and forth", "A landing halfway, and back beside where it came up.", PLAN_THING, 0, 2.1, 2.9, 2.7, { H(1, 8, 2.7), W(1.6, 5, 2.1), L(1.8, 8, 2.9) }, 0xC89850, STAIRS, nullptr, StairsFacts, StairsNeeds, StairsFaces },
        { "building.steps", "Steps", "Concrete steps up to a door.", PLAN_THING, 0, 1.4, .9, .55, { H(.15, 2, .55), W(.8, 6, 1.4), L(.3, 3, .9) }, STONE, STAIRS, nullptr, StairsFacts, StairsNeeds, StairsFaces },
        { "building.ramp", "Ramp", "For wheels. 1 in 12 is easy for a wheelchair.", PLAN_THING, 0, 1.4, 5, .4, { H(.1, 2, .4), W(.9, 8, 1.4), L(.5, 24, 5) }, STONE, STAIRS, nullptr, StairsFacts, StairsNeeds, StairsFaces },
        { "building.railing", "Railing", "Draw it along the edge of a deck, a landing or a stairwell.", PLAN_LINE, PLAN_UPRIGHT, .05, 0, 1.07, { H(.6, 1.4, 1.1) }, 0x505050, STAIRS, nullptr, nullptr, RailNeeds, nullptr },
        { "building.floor", "Upper floor", "Lies on the walls. Build the next story on it.", PLAN_THING, PLAN_ON_TOP, 8, 10, .3, { wide, longer }, 0xC89850, "exterior/floors, interior/floors", nullptr, FloorFacts, FloorNeeds, nullptr },
        Roof_("building.roof.gable", "Gable roof", "Two slopes and a ridge. R turns the ridge the other way.", pitch), Roof_("building.roof.hip", "Hip roof", "Slopes on all four sides.", pitch),
        Roof_("building.roof.shed", "Shed roof", "One slope. Set a low pitch for a flat roof.", { "pitch", "Pitch", "in 12", .25, 12, .25, 2 }), Roof_("building.roof.flat", "Flat roof", "Just enough of a slope for the rain to run off. For a shop or a warehouse.", { "pitch", "Pitch", "in 12", .25, 1, .25, .25 }),
        Skin("building.facade.siding", "Vinyl siding", "Covers one side of a wall. Point at the wall and click.", .03, 0xD8DCE0, SKINS, up), Skin("building.facade.wood", "Wood siding", "Boards over one side of a wall.", .03, 0xB07840, SKINS, up), Skin("building.facade.brick", "Brick", "Covers one side of a wall. Set how high it goes for brick below and siding above.", .1, 0xA04830, SKINS, up),
        Skin("building.facade.stone", "Stone", "Covers one side of a wall. Often only the lowest part.", .1, 0x90887C, SKINS, { "up", "Goes up to", "m", 0, 8, .1, 1 }), Skin("building.facade.stucco", "Stucco", "Covers one side of a wall.", .03, 0xE0D0B0, SKINS, up), Skin("building.facade.metal", "Metal panels", "Covers one side of a wall, for a shop or a warehouse.", .05, 0x8098A8, SKINS, up),
        { "building.awning", "Awning", "Over a door or a shop window. Point at the wall.", PLAN_THING, PLAN_ON_WALL, 2.4, 1.2, .6, { W(.8, 12, 2.4), L(.5, 4, 1.2) }, 0x3070A0, SKINS, nullptr, nullptr, OneNeeds, AwningFaces },
        { "building.column", "Column", "Holds up a porch roof.", PLAN_THING, PLAN_FREE, .25, .25, 2.4, { H(1, 8, 2.4), W(.1, .8, .3), L(.1, .8, .3) }, 0xE0E0E0, SKINS, nullptr, nullptr, OneNeeds, nullptr },
        { "building.sign", "Sign", "On the front of a shop.", PLAN_THING, PLAN_ON_WALL, 2.4, .12, .7, { W(.5, 12, 2.4), H(.3, 3, .7) }, 0xE0B020, SKINS, nullptr, nullptr, OneNeeds, nullptr },
        Skin("building.finish.tile", "Wall tile", "For a bathroom or a kitchen. Set how high it goes.", .015, 0xA8D0D8, FINISH, { "up", "Goes up to", "m", 0, 8, .1, 1.2 }), Skin("building.finish.wood", "Wood panels", "Covers one side of a wall on the inside.", .02, 0x986838, FINISH, { "up", "Goes up to", "m", 0, 8, .1, 1 }),
    };
    for (const Part& p : parts) {
        PlanKind k = {}; k.type = p.type; k.title = p.title; k.about = p.about; k.section = "buildings"; k.shape = p.shape; k.flags = p.flags; k.w = (float)p.w; k.l = (float)p.l; k.h = (float)p.h;
        k.options = p.set.data(); k.option_count = (int)p.set.size(); k.place = p.place; k.facts = p.facts; k.needs = p.needs; api->Tell(&k);
        PlanForm f = {}; f.size = sizeof f; f.type = p.type; f.color = p.color; f.faces = p.faces; api->Form(&f); if (p.tabs) api->Under(p.type, p.tabs);
        if (p.faces == StairsFaces && strcmp(p.type, "building.ramp")) { const PlanClimb c = { sizeof c, p.type, StairsFlights, StairsLandings }; api->Climb(&c); }
    }
}
}
