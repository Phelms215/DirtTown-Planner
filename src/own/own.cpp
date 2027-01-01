#include "own.h"
#include "road.h"
#include "shape.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace own {
static const PlannerApi* api;
struct Sort { const char *type, *title, *about; double wide, thick, grade, gravel; const char* top; };      // gravel: m thick below the top. top: null when it is gravel itself
static const Sort SORTS[] = {
    { "road.asphalt.6", "Two-lane road", "Paved road for two trucks to pass. Set its width before you draw it, or after.", 10, .06, .10, .2, "asphalt_m3" },
    { "road.asphalt.3", "One-lane road", "Paved driveway or service road.", 5, .06, .12, .2, "asphalt_m3" },
    { "road.gravel.5", "Gravel road", "Haul road or site access. Cheap, and handles a steeper hill.", 5, 0, .12, .15, nullptr },
    { "road.base", "Road base", "Graded and covered with crushed stone, ready to be paved. A circle of it is the start of a roundabout.", 10, 0, .10, .3, nullptr },
};
static const Sort* Of(const char* type) { for (const Sort& s : SORTS) if (!strcmp(s.type, type)) return &s; return nullptr; }
double Layers(const std::string& type) { const Sort* s = Of(type.c_str()); return s ? s->thick + s->gravel : 0; }
static double Ground(double x, double z) { return api->Ground(x, z); }
static double Wide(const PlanPiece& p) { return api->Option(&p, "width"); }
static void Put(PlanNeed* out, int most, int* n, const char* item, double amount) { if (amount > 0 && *n < most) { snprintf(out[*n].item, sizeof out[*n].item, "%s", item); out[(*n)++].amount = amount; } }
static void Say(PlanFact* out, int most, int* n, const char* title, const char* text) { if (*n < most) { snprintf(out[*n].title, sizeof out[*n].title, "%s", title); snprintf(out[(*n)++].text, sizeof out->text, "%s", text); } }

// ---- roads
struct Bit { PlanPiece p, a, b; double wide, m; };
static bool Read(const PlanPiece& p, Bit* o) { o->p = p; if (!api->Piece(p.ends[0], &o->a) || !api->Piece(p.ends[1], &o->b)) return false; o->wide = Wide(p); o->m = std::max(.05, std::hypot(o->b.at[0] - o->a.at[0], o->b.at[2] - o->a.at[2])); return true; }
static road::Dirt Dirt(const Bit& r) { road::Dirt d; road::Strip(Ground, r.wide, r.a.at[0], r.a.at[1], r.a.at[2], r.b.at[0], r.b.at[1], r.b.at[2], &d); return d; }
static int Route(const PlanPiece* p, const PlanPoint* clicked, int count, PlanPoint* out, int most, char* say, int n) {
    const Sort* s = Of(p->type); if (!s) return 0;
    std::vector<road::Along> v; for (int i = 0; i < count; i++) v.push_back({ clicked[i].x, clicked[i].z, 0, clicked[i].y });
    const road::Course c = road::Lay(v, Wide(*p), s->grade, Ground); if ((int)c.p.size() > most) { snprintf(say, (size_t)n, "That is too long to draw at once"); return 0; }
    for (size_t i = 0; i < c.p.size(); i++) out[i] = { c.p[i].x, c.p[i].y, c.p[i].z };
    snprintf(say, (size_t)n, "%.0f m, steepest %.0f%%. Dig %.0f m3 (red), fill %.0f m3 (blue)", c.length, c.steepest * 100, c.dirt.dig, c.dirt.fill); return (int)c.p.size();
}
// On new ground it is graded again, and what the player raised stays raised
static int Settle(const PlanPiece* p, PlanNode* node, int count, const int* links, int link_count) {
    const Sort* s = Of(p->type); if (!s) return 0;
    const double most = s->grade * .98; const size_t n = (size_t)count; std::vector<double> y, was, old, up; std::vector<char> fixed; std::vector<road::Stretch> way;
    for (size_t i = 0; i < n; i++) {
        double g = Ground(node[i].x, node[i].z); if (!std::isfinite(g)) g = node[i].y; const double from = node[i].y - node[i].rose; const bool stays = node[i].fixed != 0;
        fixed.push_back(stays); y.push_back(stays ? node[i].y : g); was.push_back(from); old.push_back(stays ? from : from - (node[i].y - g));
    }
    for (int i = 0; i < link_count; i++) { const size_t a = (size_t)links[2 * i], b = (size_t)links[2 * i + 1]; way.push_back({ a, b, std::max(.05, std::hypot(node[a].x - node[b].x, node[a].z - node[b].z)), most }); }
    road::Grade(old, fixed, way); for (size_t i = 0; i < n; i++) if (!fixed[i]) up.push_back(was[i] - old[i]);
    if (up.empty()) return 0;
    std::nth_element(up.begin(), up.begin() + (long)up.size() / 2, up.end()); const double raised = up[up.size() / 2]; for (size_t i = 0; i < n; i++) if (!fixed[i]) y[i] += raised;
    road::Grade(y, fixed, way); for (size_t i = 0; i < n; i++) node[i].y = y[i]; return 1;
}
static int RoadNeeds(const PlanPiece* p, PlanNeed* out, int most) {
    const Sort* s = Of(p->type); Bit r; int n = 0; if (!s || !Read(*p, &r)) return 0;
    if (s->top) Put(out, most, &n, s->top, r.wide * s->thick * r.m);
    Put(out, most, &n, "gravel_m3", r.wide * s->gravel * r.m); const road::Dirt d = Dirt(r); Put(out, most, &n, "dig_m3", d.dig); Put(out, most, &n, "fill_m3", d.fill); return n;
}
static int RoadFacts(const PlanPiece* p, PlanFact* out, int most) {
    Bit r; int n = 0; if (!Read(*p, &r)) return 0;
    char t[64]; snprintf(t, sizeof t, "%.1f%%", std::fabs(r.b.at[1] - r.a.at[1]) / r.m * 100); Say(out, most, &n, "Grade", t); return n;
}
static void Check() {
    std::vector<PlanPiece> all((size_t)api->Pieces("", nullptr, 0)); all.resize((size_t)std::min(api->Pieces("", all.data(), (int)all.size()), (int)all.size()));
    std::map<std::string, PlanKind> kinds; { std::vector<PlanKind> k((size_t)api->Kinds(nullptr, 0)); api->Kinds(k.data(), (int)k.size()); for (const PlanKind& o : k) kinds[o.type] = o; }
    std::vector<Bit> roads; for (const PlanPiece& p : all) if (Bit r; Of(p.type) && Read(p, &r)) roads.push_back(r);
    char s[120]; auto Open = [](const PlanPiece& p) { return p.state == PLAN_PLANNED; };
    struct Worst { double much, x, z; uint32_t id; int what; double most; }; std::vector<Worst> worst;      // each stretch of a long hill is one warning, at its worst place
    auto Add = [&](int what, double much, double most, const Bit& r) { const double x = (r.a.at[0] + r.b.at[0]) / 2, z = (r.a.at[2] + r.b.at[2]) / 2; for (Worst& w : worst) if (w.what == what && w.most == most && std::hypot(w.x - x, w.z - z) < 25) { w.x = x; w.z = z; if (much > w.much) { w.much = much; w.id = r.p.id; } return; } worst.push_back({ much, x, z, r.p.id, what, most }); };
    for (const Bit& r : roads) if (Open(r.p)) {
        const double most = Of(r.p.type)->grade; if (const double up = std::fabs(r.b.at[1] - r.a.at[1]) / r.m; up > most + .005) Add(0, up, most, r);
        if (const double d = (r.a.at[1] + r.b.at[1]) / 2 - Ground((r.a.at[0] + r.b.at[0]) / 2, (r.a.at[2] + r.b.at[2]) / 2); std::fabs(d) > 1.5) Add(d > 0 ? 1 : 2, std::fabs(d), 0, r);
    }
    for (const Worst& w : worst) { if (w.what == 0) snprintf(s, sizeof s, "Road is too steep: %.0f%%. The most is %.0f%%", w.much * 100, w.most * 100); else snprintf(s, sizeof s, "Road needs up to %.1f m of %s here", w.much, w.what == 1 ? "fill" : "digging"); api->Warn(w.id, s); }
    for (size_t i = 0; i < roads.size(); i++) for (size_t j = i + 1; j < roads.size(); j++) {
        const Bit &e = roads[i], &o = roads[j]; if ((!Open(e.p) && !Open(o.p)) || e.a.id == o.a.id || e.a.id == o.b.id || e.b.id == o.a.id || e.b.id == o.b.id) continue;
        const double ux = e.b.at[0] - e.a.at[0], uz = e.b.at[2] - e.a.at[2], vx = o.b.at[0] - o.a.at[0], vz = o.b.at[2] - o.a.at[2], wx = o.a.at[0] - e.a.at[0], wz = o.a.at[2] - e.a.at[2], det = ux * vz - uz * vx; if (std::fabs(det) < 1e-9) continue;
        const double q = (wx * vz - wz * vx) / det, r = (wx * uz - wz * ux) / det; if (q >= -1e-6 && q <= 1 + 1e-6 && r >= -1e-6 && r <= 1 + 1e-6) api->Warn(e.p.id, "Two roads cross with no junction");
    }
    for (const PlanPiece& p : all) if (!p.ends[0]) if (const auto k = kinds.find(p.type); k != kinds.end() && k->second.h > .12f && strcmp(p.section, "roads")) for (const Bit& r : roads) if (Open(p) || Open(r.p)) {
        const double ux = r.b.at[0] - r.a.at[0], uz = r.b.at[2] - r.a.at[2], q = std::clamp(((p.at[0] - r.a.at[0]) * ux + (p.at[2] - r.a.at[2]) * uz) / std::max(1e-6, ux * ux + uz * uz), 0., 1.);
        if (std::hypot(p.at[0] - r.a.at[0] - ux * q, p.at[2] - r.a.at[2] - uz * q) < r.wide / 2 - .1) { std::string t = k->second.title; snprintf(s, sizeof s, "%s is in the road", t.substr(0, t.find(',')).c_str()); api->Warn(p.id, s); break; }
    }
}

// ---- the gravel pad: what it takes to bring the ground level with it depends on where it lies
static constexpr float PAD = 3, THICK = .15f;
static int PadNeeds(const PlanPiece* p, PlanNeed* out, int most) {
    int n = 0; Put(out, most, &n, "gravel_m3", PAD * PAD * THICK); const double s = std::sin(p->yaw) * PAD / 2, c = std::cos(p->yaw) * PAD / 2; road::Dirt d;
    road::Strip(Ground, PAD, p->at[0] - s, p->at[1], p->at[2] - c, p->at[0] + s, p->at[1], p->at[2] + c, &d); Put(out, most, &n, "dig_m3", d.dig); Put(out, most, &n, "fill_m3", d.fill); return n;
}

// ---- parking lots: level, a bit above the highest ground, on crushed stone. The stalls are lines on top of one
struct Lot { const char *type, *title, *about; double thick, stone; const char* top; unsigned color; };
static const Lot LOTS[] = {
    { "site.parking.asphalt", "Parking lot, asphalt", "Drag it from corner to corner. Put stalls and curbs on it afterwards.", .08, .2, "asphalt_m3", 0x4A4A4E },
    { "site.parking.concrete", "Parking lot, concrete", "Drag it from corner to corner. Holds up under heavy trucks.", .15, .15, "concrete_m3", 0xB8B8B0 },
    { "site.parking.gravel", "Parking lot, gravel", "Drag it from corner to corner. The cheap one, for a yard.", 0, .2, nullptr, 0x988E7C },
};
static const Lot* LotOf(const char* type) { for (const Lot& l : LOTS) if (!strcmp(l.type, type)) return &l; return nullptr; }
static int LotPlace(PlanPiece* p, char*, int) {
    double s[3], high = -1e9; if (!api->Size(p, s)) return 1; const double c = std::cos(p->yaw), n = std::sin(p->yaw);
    for (int i = -4; i <= 4; i++) for (int j = -4; j <= 4; j++) if (const double a = i * s[0] / 8, b = j * s[1] / 8, y = Ground(p->at[0] + a * c + b * n, p->at[2] - a * n + b * c); std::isfinite(y)) high = std::max(high, y);
    if (high > -1e8) p->at[1] = high + .05 - s[2]; return 1;
}
static int LotNeeds(const PlanPiece* p, PlanNeed* out, int most) {
    const Lot* l = LotOf(p->type); double s[3]; int n = 0; if (!l || !api->Size(p, s)) return 0; const double area = s[0] * s[1]; if (l->top) Put(out, most, &n, l->top, area * l->thick); Put(out, most, &n, "gravel_m3", area * l->stone);
    road::Dirt d; const double a = std::sin(p->yaw) * s[1] / 2, b = std::cos(p->yaw) * s[1] / 2; road::Strip(Ground, s[0], p->at[0] - a, p->at[1], p->at[2] - b, p->at[0] + a, p->at[1], p->at[2] + b, &d); Put(out, most, &n, "dig_m3", d.dig); Put(out, most, &n, "fill_m3", d.fill); return n;
}
static int LotFacts(const PlanPiece* p, PlanFact* out, int most) { double s[3]; int n = 0; if (!api->Size(p, s)) return 0; char t[64]; snprintf(t, sizeof t, "%.0f m2, about %d cars", s[0] * s[1], (int)(s[0] * s[1] / 28)); Say(out, most, &n, "Area", t); return n; }
static int Stalls(const PlanPiece* p, double s[3], double* each) { if (!api->Size(p, s)) return 0; *each = api->Option(p, "stall"); return std::max(1, (int)std::floor(s[0] / std::max(1., *each) + 1e-6)); }
static int StallFaces(const PlanPiece* p, PlanFace* out, int most) {
    double s[3], each; const int n = Stalls(p, s, &each); if (!n) return 0; Faces f{ out, most }; const double w = n * each / 2, l = s[1] / 2, y = .02; for (int i = 0; i <= n; i++) f.Level(-w + i * each - .05, -w + i * each + .05, -l, l, y); f.Level(-w, w, l - .1, l, y); return f.n;
}
static int StallNeeds(const PlanPiece* p, PlanNeed* out, int most) { double s[3], each; int k = 0; if (const int n = Stalls(p, s, &each)) Put(out, most, &k, "paint_m", (n + 1) * s[1] + n * each); return k; }
static int StallFacts(const PlanPiece* p, PlanFact* out, int most) { double s[3], each; int k = 0; const int n = Stalls(p, s, &each); char t[64]; snprintf(t, sizeof t, "%d", n); Say(out, most, &k, "Stalls", t); return k; }
static int CurbNeeds(const PlanPiece* p, PlanNeed* out, int most) { double s[3]; int n = 0; if (api->Size(p, s)) Put(out, most, &n, "concrete_m3", s[1] * .15 * .45); return n; }
static void Parking() {
    const PlanOption w = { "width", "Width", "m", 2, 60, .25, 18 }, l = { "length", "Length", "m", 2, 60, .25, 24 };
    for (const Lot& o : LOTS) {
        const PlanOption set[] = { w, l }; PlanKind k = {}; k.type = o.type; k.title = o.title; k.about = o.about; k.section = "site"; k.flags = PLAN_SPREAD; k.w = 18; k.l = 24; k.h = (float)(o.thick + o.stone); k.options = set; k.option_count = 2; k.place = LotPlace; k.facts = LotFacts; k.needs = LotNeeds; api->Tell(&k);
        PlanForm f = {}; f.size = sizeof f; f.type = o.type; f.color = o.color; api->Form(&f); api->Under(o.type, "foundations/parking");
    }
    const PlanOption set[] = { { "width", "Width", "m", 2, 60, .25, 27 }, { "length", "Length", "m", 3, 8, .25, 5.5 }, { "stall", "Each stall", "m", 2.4, 4, .1, 2.7 } }; PlanKind k = {}; k.type = "site.stalls"; k.title = "Parking stalls"; k.about = "White lines for a row of cars. Drag it along a parking lot, as deep as a car is long. T sets how wide each is.";
    k.section = "site"; k.flags = PLAN_SPREAD; k.w = 27; k.l = 5.5f; k.h = .02f; k.options = set; k.option_count = 3; k.facts = StallFacts; k.needs = StallNeeds; api->Tell(&k); PlanForm f = {}; f.size = sizeof f; f.type = k.type; f.color = 0xF4F4F4; f.faces = StallFaces; api->Form(&f); api->Under(k.type, "foundations/parking");
    PlanKind c = {}; c.type = "site.curb"; c.title = "Curb"; c.about = "Concrete along a road, around a parking lot, or in a circle for the middle of a roundabout."; c.section = "site"; c.shape = PLAN_LINE; c.w = .15f; c.h = .15f; c.needs = CurbNeeds; api->Tell(&c); PlanForm g = {}; g.size = sizeof g; g.type = c.type; g.color = 0xC8C8C0; api->Form(&g); api->Under(c.type, "foundations/parking, foundations/subroad");
}

void Start(const PlannerApi* planner) {
    api = planner; if (!api) return;
    const PlanSection roads = { "roads", "Roads", 0x1F8A9E, Check }; api->Section(&roads);
    for (const Sort& s : SORTS) {
        const PlanOption width = { "width", "Width", "m", 2.5, 24, .5, s.wide }; PlanKind k = {}; k.type = s.type; k.title = s.title; k.about = s.about; k.section = "roads"; k.shape = PLAN_ROAD; k.w = (float)s.wide; k.h = (float)(s.thick + s.gravel);
        k.options = &width; k.option_count = 1; k.route = Route; k.settle = Settle; k.facts = RoadFacts; k.needs = RoadNeeds; api->Tell(&k); api->Under(s.type, "foundations/subroad");
    }
    PlanKind g = {}; g.type = "site.gravel"; g.title = "Gravel pad, 3 x 3 m"; g.about = "Hard ground for a building or a yard. Drag to make it bigger."; g.section = "site"; g.w = g.l = PAD; g.h = THICK; g.needs = PadNeeds; api->Tell(&g); api->Under(g.type, "foundations/building, foundations/parking");
    Parking(); House(api);
}
}
