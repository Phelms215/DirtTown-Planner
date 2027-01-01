// Stairs: the opening they leave in the floor above, how high they get, and what other mods read of them
#include "table.h"
using namespace plan;
static const PlannerApi* a; static std::string why;
static const Thing& K(const char* t) { return *kinds.Find(t); }
static bool About(double x, double y, double e = 1e-3) { return std::fabs(x - y) < e; }
static double Under_(const std::vector<PlanGap>& v) { double n = 0; for (const PlanGap& g : v) n += g.wide * g.lng; return n; }
static std::vector<PlanGap> GapsOf(uint32_t id) { std::vector<PlanGap> v((size_t)a->Gaps(id, nullptr, 0)); a->Gaps(id, v.data(), (int)v.size()); return v; }
static uint32_t Put_(const char* type, V3 at, float yaw, Table set = {}) { plan::Pen p = mod::Hand(set); p.own = set.Find("height") != nullptr; Piece d = Draft(p, K(type)); d.at[0] = at.x; d.at[1] = at.y; d.at[2] = at.z; d.yaw = yaw; if (!p.own) ToFloor(K(type), &d, pieces, kinds); return Raise(p, K(type), d, &why); }
static uint32_t Floor(double y, float yaw, double w = 8, double l = 10) { return Put_("building.floor", { 0, y, 0 }, yaw, Table().Set("width", w).Set("length", l)); }
static V3 On(V3 at, float yaw, double x, double z) { return { at.x + x * std::cos(yaw) + z * std::sin(yaw), at.y, at.z - x * std::sin(yaw) + z * std::cos(yaw) }; }
static Hit Look(V3 from, V3 to) { V3 d = to - from; const double n = std::sqrt(Dot3(d, d)); Hit h; if (!Cast({ from, d * (1 / n) }, pieces, kinds, ground, 100, nullptr, &h)) h.piece = 999999; return h; }
// Somebody 2.03 m tall walks up: nowhere is there floor in his way. And a hand's width beside the opening there is
static bool Walks(uint32_t stairs, uint32_t floor) {
    std::vector<PlanFlight> f((size_t)a->Flights(stairs, nullptr, 0)); a->Flights(stairs, f.data(), (int)f.size()); std::vector<PlanLanding> l((size_t)a->Landings(stairs, nullptr, 0)); a->Landings(stairs, l.data(), (int)l.size()); const Piece fl = *pieces.Get(floor);
    auto Free = [&](V3 p) { return p.y + 2.03 <= fl.at[1] + 1e-6 || p.y >= fl.at[1] + .3 - 1e-6 || Open(fl, p.x, p.z, pieces, kinds) || !Covers(K("building.floor"), fl, p.x, p.z, -.02); };
    for (const PlanFlight& q : f) for (int i = 0; i < q.steps; i++) for (double u : { .01, .5, .99 }) for (double x : { -.49, 0., .49 }) { const V3 p = On({ q.at[0], q.at[1] + q.rise * (i + u), q.at[2] }, q.yaw, x * q.wide, q.run * (i + u)); if (!Free(p)) return false; }
    for (const PlanLanding& q : l) for (double u : { -.49, 0., .49 }) for (double x : { -.49, 0., .49 }) if (!Free(On({ q.at[0], q.at[1], q.at[2] }, q.yaw, x * q.wide, u * q.lng))) return false;
    return !f.empty();
}
static double Area_(uint32_t id, bool top) { PlanPiece p; a->Piece(id, &p); double s[3]; a->Size(&p, s); const double y = p.at[1] + (top ? s[2] : 0); std::vector<PlanFace> v((size_t)a->Faces(id, nullptr, 0)); a->Faces(id, v.data(), (int)v.size()); double sum = 0; for (const PlanFace& f : v) if (std::all_of(f.p, f.p + 4, [&](const PlanPoint& q) { return About(q.y, y); })) { double n = 0; for (int i = 0; i < 4; i++) { const PlanPoint &q = f.p[i], &r = f.p[(i + 1) % 4]; n += q.x * r.z - r.x * q.z; } sum += std::fabs(n) / 2; } return sum; }
static double Need_(uint32_t id, const char* item) { double n = 0; for (const Need& u : kinds.Needs(*pieces.Get(id), pieces)) if (u.item == item) n += u.amount; return n; }

int main() {
    a = PlannerGet(5); CHECK(mod::Start(a));
    for (float yaw : { 0.f, .5235988f, -2.1f }) {                   // the whole house turned as well
        const V3 mid{ 0, 0, 0 };
        for (const char* type : { "building.stairs", "building.stairs.corner", "building.stairs.back" }) {
            pieces.Clear(); const uint32_t floor = Floor(2.4, yaw); CHECK(GapsOf(floor).empty()); CHECK(About(Area_(floor, true), 80)); const size_t plain = kinds.Needs(*pieces.Get(floor), pieces).size(); const double osb = Need_(floor, "osb"), dry = Need_(floor, "drywall"), joists = Need_(floor, "lumber_2x10");
            const uint32_t st = Put_(type, On(mid, yaw, 1, .5), yaw); CHECK(st); PlanPiece p; double s[3]; CHECK(a->Piece(st, &p) && a->Size(&p, s));
            std::vector<PlanFlight> f((size_t)a->Flights(st, nullptr, 0)); a->Flights(st, f.data(), (int)f.size()); std::vector<PlanLanding> l((size_t)a->Landings(st, nullptr, 0)); a->Landings(st, l.data(), (int)l.size());
            const bool turn = strcmp(type, "building.stairs") != 0; CHECK(f.size() == (turn ? 2u : 1u) && l.size() == (turn ? 1u : 0u));
            CHECK(About(f[0].at[1], 0) && About(f.back().at[1] + f.back().rise * f.back().steps, s[2], turn ? f[0].rise + 1e-3 : 1e-3));      // from the foot to the top
            if (turn) CHECK(About(l[0].at[1], f[0].rise * (f[0].steps + 1)) && About(f[1].at[1], l[0].at[1]));
            const std::vector<PlanGap> g = GapsOf(floor); CHECK(!g.empty() && std::all_of(g.begin(), g.end(), [&](const PlanGap& q) { return q.cause == st; })); CHECK(Walks(st, floor));
            for (size_t i = 0; i < g.size(); i++) for (size_t j = 0; j < i; j++) CHECK(std::fabs(g[i].at[0] - g[j].at[0]) >= (g[i].wide + g[j].wide) / 2 - 1e-6 || std::fabs(g[i].at[1] - g[j].at[1]) >= (g[i].lng + g[j].lng) / 2 - 1e-6);      // never over each other
            if (!turn) CHECK(g.size() == 1 && About(g[0].wide, s[0]) && g[0].lng < s[1] && g[0].lng > 1.5);      // no wider than the flight, and not over the bottom steps
            printf("  %s turned %.0f: opening %.2f m2 in %zu parts, %.2f x %.2f, stairs %.2f x %.2f\n", type, yaw * 57.3, Under_(g), g.size(), g[0].wide, g[0].lng, s[0], s[1]);
            // ---- never larger than needed: a hand's width shorter, and one hits the head
            if (!turn) { const PlanFlight& q = f[0]; const double low = g[0].at[1] - g[0].lng / 2, foot = .5 - q.run * q.steps / 2; const double y = q.rise * (1 + (low - foot) / q.run); CHECK(About(y + 2.03, 2.4, .001)); }
            // ---- what is drawn, what it takes and what one can click
            CHECK(About(Area_(floor, true), 80 - Under_(g), .01) && About(Area_(floor, false), 80 - Under_(g), .01)); CHECK(Need_(floor, "osb") < osb && Need_(floor, "drywall") < dry); CHECK(Need_(floor, "lumber_2x10") >= joists - 12 && plain == kinds.Needs(*pieces.Get(floor), pieces).size());
            const Piece fl = *pieces.Get(floor); const V3 in = On({ 0, 2.7, 0 }, yaw, g[0].at[0], g[0].at[1]); CHECK(Look({ in.x, 6, in.z }, { in.x, 0, in.z }).piece == st); const V3 out = On({ 0, 2.7, 0 }, yaw, -3, -4); CHECK(Look({ out.x, 6, out.z }, { out.x, 0, out.z }).piece == floor); CHECK(Look({ out.x, 1, out.z }, { out.x, 5, out.z }).piece == floor);
            for (const PlanGap& q : g) for (int i : { -1, 1 }) { const V3 e = On({ 0, 2.7, 0 }, yaw, q.at[0], q.at[1] + i * (q.lng / 2 - .01)); CHECK(Open(fl, e.x, e.z, pieces, kinds)); }
            // ---- it goes along, and is gone with them
            const V3 to = On(mid, yaw, -1, .75); CHECK(a->Move(st, to.x, 0, to.z, yaw)); const std::vector<PlanGap> m = GapsOf(floor); CHECK(m.size() == g.size() && About(m[0].at[0], g[0].at[0] - 2) && About(m[0].at[1], g[0].at[1] + .25)); CHECK(About(Area_(floor, true), 80 - Under_(g), .01));
            a->SetState(st, PLAN_BUILT); CHECK(GapsOf(floor).size() == g.size()); a->SetState(floor, PLAN_BUILT); CHECK(GapsOf(floor).size() == g.size());      // building them changes nothing
            const std::string saved = pieces.Save(); CHECK(pieces.Load(saved, &why) && GapsOf(floor).size() == g.size() && saved.find("gap") == std::string::npos);
            CHECK(a->Remove(st) && GapsOf(floor).empty() && About(Area_(floor, true), 80) && About(Need_(floor, "osb"), osb));
        }
    }
    // ---- the opening at the edge of the floor is cut off there, and one outside is none
    { pieces.Clear(); const uint32_t fl = Floor(2.4, 0), st = Put_("building.stairs", { 3.8, 0, 0 }, 0); const auto g = GapsOf(fl); CHECK(st && g.size() == 1 && About(g[0].at[0] + g[0].wide / 2, 4)); a->Move(st, 9, 0, 0, 0); CHECK(GapsOf(fl).empty()); }
    // ---- stairs turned against the floor: one rectangle along its sides, the smallest
    { pieces.Clear(); const float t = .5235988f; const uint32_t fl = Floor(2.4, 0, 12, 12), st = Put_("building.stairs", { 0, 0, 0 }, t); const auto g = GapsOf(fl); CHECK(g.size() == 1 && Walks(st, fl)); pieces.Clear(); const uint32_t f2 = Floor(2.4, t, 12, 12), s2 = Put_("building.stairs", { 0, 0, 0 }, t); const auto q = GapsOf(f2); CHECK(s2 && q.size() == 1);
      CHECK(About(g[0].wide, q[0].wide * std::cos(t) + q[0].lng * std::sin(t)) && About(g[0].lng, q[0].wide * std::sin(t) + q[0].lng * std::cos(t))); }
    // ---- a quarter turn is as exact as none
    { pieces.Clear(); const uint32_t fl = Floor(2.4, 0), st = Put_("building.stairs", { 0, 0, 0 }, 1.5707963f); double s[3]; PlanPiece p; a->Piece(st, &p); a->Size(&p, s); const auto g = GapsOf(fl); CHECK(g.size() == 1 && About(g[0].lng, s[0]) && Walks(st, fl)); }
    // ---- several under one floor, also over each other, and a second story
    { pieces.Clear(); const uint32_t fl = Floor(2.4, 0), x = Put_("building.stairs", { 2, 0, 0 }, 0), y = Put_("building.stairs", { -2, 0, 0 }, 3.1415927f), z = Put_("building.stairs", { 2.4, 0, .4 }, 0); const auto g = GapsOf(fl); CHECK(x && y && z && g.size() == 3); CHECK(Walks(x, fl) && Walks(y, fl) && Walks(z, fl)); CHECK(Area_(fl, true) > 80 - Under_(g) + .5);
      a->Remove(z); CHECK(GapsOf(fl).size() == 2 && About(Area_(fl, true), 80 - Under_(GapsOf(fl)), .01));
      const uint32_t up = Floor(5.1, 0), w = Put_("building.stairs", { 0, 2.7, 3 }, 1.5707963f); const auto h = GapsOf(up); CHECK(w && h.size() == 1 && h[0].cause == w && GapsOf(fl).size() == 2 && Walks(w, up)); }      // those of the story above leave the floor they stand on alone
    // ---- how high: to the top of the floor, when there is one in reach. The player's own height stays
    { pieces.Clear(); const uint32_t fl = Floor(3.1, 0), st = Put_("building.stairs", { 0, 0, 0 }, 0); PlanPiece p; double s[3]; a->Piece(st, &p); a->Size(&p, s); CHECK(fl && About(s[2], 3.4)); const uint32_t own = Put_("building.stairs", { 3, 0, 0 }, 0, Table().Set("height", 2.5)); a->Piece(own, &p); a->Size(&p, s); CHECK(About(s[2], 2.5));
      const uint32_t out = Put_("building.stairs", { 30, 0, 0 }, 0); a->Piece(out, &p); a->Size(&p, s); CHECK(About(s[2], 2.7));
      const uint32_t c = Put_("building.stairs.corner", { -2, 0, 0 }, 0); a->Piece(c, &p); a->Size(&p, s); CHECK(About(s[2], 3.4)); }
    { pieces.Clear(); const uint32_t near_ = Put_("building.stairs", { 0, 0, 0 }, 0), low = Put_("building.steps", { 3, 0, 0 }, 0), fl = Floor(2.55, 0); PlanPiece p; double s[3]; a->Piece(near_, &p); a->Size(&p, s); CHECK(fl && About(s[2], 2.85)); a->Piece(low, &p); double t[3]; a->Size(&p, t); CHECK(t[2] < 2.01); }      // the floor came later
    { pieces.Clear(); plan::Pen p = mod::Hand(); const uint32_t fl = Floor(3.1, 0), st = Stand(p, K("building.stairs"), { 0, 0, 0 }); PlanPiece q; double s[3]; a->Piece(st, &q); a->Size(&q, s); CHECK(fl && About(s[2], 3.4)); }      // on the board
    // ---- pointed at in 3D: on a turned foundation they stand along its sides, reach the floor above, and the wheel still sets them
    { pieces.Clear(); const float t = .5235988f; Put_("building.foundation", { 0, 0, 0 }, t, Table().Set("width", 8).Set("length", 10)); const uint32_t fl = Floor(3, t); plan::Pen p = mod::Hand(); Piece d = Draft(p, K("building.stairs")); const Hit h = Look({ 1.2, 1.5, -1 }, { 1.3, 0, .3 }); const double y = h.at.y; CHECK(h.piece && y > 0); CHECK(Aimed(p, K("building.stairs"), &d, h, &why)); CHECK(About(std::sin(2 * (d.yaw - t)), 0) && About(d.at[1], y) && About(d.at[1] + Extent(K("building.stairs"), d).h, 3.3));
      const uint32_t st = Raise(p, K("building.stairs"), d, &why); CHECK(GapsOf(fl).size() == 1 && Walks(st, fl) && OnFloor(K("building.stairs"), *pieces.Get(st), pieces, kinds)); p.own = true; p.set = Table().Set("height", 2.2); d = Draft(p, K("building.stairs")); CHECK(Aimed(p, K("building.stairs"), &d, h, &why) && About(Extent(K("building.stairs"), d).h, 2.2)); const Piece keep = *pieces.Get(st); pieces.Remove(st); const uint32_t low = Raise(p, K("building.stairs"), d, &why); CHECK(low && !OnFloor(K("building.stairs"), *pieces.Get(low), pieces, kinds));
      // one points up through the opening, at nothing, and through it down at the stairs. A thing put on the floor beside it stands on it, one over it does not
      pieces.Remove(low); pieces.Put(keep); const PlanGap g = GapsOf(fl)[0]; const V3 in = On({ 0, 3, 0 }, t, g.at[0], g.at[1] + g.lng / 2 - .1); CHECK(Look({ in.x, 7, in.z }, { in.x, 0, in.z }).piece == st); }
    // ---- steps outside, a ramp, and what is no floor
    { pieces.Clear(); const uint32_t st = Put_("building.steps", { 0, 0, 0 }, 0), r = Put_("building.ramp", { 5, 0, 0 }, 0), fl = Floor(2.4, 0), roof = Put_("building.roof.flat", { 0, 2.4, 0 }, 0); CHECK(a->Flights(st, nullptr, 0) == 1 && a->Landings(st, nullptr, 0) == 0 && a->Flights(r, nullptr, 0) == 0 && a->Flights(fl, nullptr, 0) == 0 && GapsOf(fl).empty() && GapsOf(st).empty() && GapsOf(999).empty()); (void)roof; }
    // ---- the materials of stairs
    { pieces.Clear(); for (const char* type : { "building.stairs", "building.stairs.corner", "building.stairs.back" }) { const uint32_t st = Put_(type, { 0, 0, 0 }, 0); printf("  %s:", type); for (const Need& n : kinds.Needs(*pieces.Get(st), pieces)) printf(" %s %.0f", n.item.c_str(), n.amount); printf("\n"); CHECK(Need_(st, "lumber_2x12") >= 2 && Need_(st, "stair_tread") > 10 && (Need_(st, "osb") > 0) == (type[15] != 0) && (Need_(st, "lumber_2x8") > 0) == (type[15] != 0)); } }
    // ---- stairs of another mod
    { static const auto up = [](const PlanPiece* p, PlanFlight* o, int n) { double s[3]; mod::api.Size(p, s); if (o && n > 0) *o = { { p->at[0] - std::sin(p->yaw) * s[1] / 2, p->at[1], p->at[2] - std::cos(p->yaw) * s[1] / 2 }, p->yaw, s[0], s[1] / 14, s[2] / 14, 14 }; return 1; };
      const PlanSection sec = { "zork", "Zork", 0, nullptr }; a->Section(&sec); static const PlanOption h = { "height", "Height", "m", .5, 6, .05, 2.7 }; PlanKind k{}; k.type = "zork.stair"; k.title = "Stair"; k.section = "zork"; k.w = .8f; k.l = 3.5f; k.h = 2.7f; k.options = &h; k.option_count = 1; PlanClimb c = { sizeof c, "zork.stair", up, nullptr };
      CHECK(!a->Climb(&c)); CHECK(a->Tell(&k) && a->Climb(&c)); mod::api.Size = a->Size; pieces.Clear(); const uint32_t fl = Floor(2.9, 0), st = Put_("zork.stair", { 0, 0, 0 }, 0); PlanPiece p; double s[3]; a->Piece(st, &p); a->Size(&p, s); const auto g = GapsOf(fl); CHECK(About(s[2], 3.2) && g.size() == 1 && About(g[0].wide, .8) && Walks(st, fl)); CHECK(!a->Climb(nullptr)); }
    return Done();
}
