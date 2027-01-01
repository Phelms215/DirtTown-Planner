// A mod with walls, a roof, things on walls and ceilings, and wires of its own, seen from the outside: only through the SDK. Its walls must do all that Planner's own do,
// and what it reads of a piece's place must be what sdk/planner.h says, for walls drawn either way, on both sides, turned, and on the second story
#include "table.h"
#include "../src/plan/sweep.h"
using namespace plan;
static const PlannerApi* a; static std::string why; static float turned = 0; static bool other_way = false;
static const Thing& K(const char* t) { return *kinds.Find(t); }
static bool About(double x, double y, double e = 2e-3) { return std::fabs(x - y) < e; }
static V3 M(double x, double y, double z) { return { x * std::cos(turned) + z * std::sin(turned), y, -x * std::sin(turned) + z * std::cos(turned) }; }      // from the building to the map
static Hit Look(V3 from, V3 to, bool runs = true) { V3 d = to - from; Hit h; if (!Cast({ from, d * (1 / std::sqrt(Dot3(d, d))) }, pieces, kinds, ground, 100, runs ? std::function<bool(const Piece&)>() : [](const Piece& p) { return p.ends.empty() || K(p.type.c_str()).upright; }, &h)) h.piece = 999999; return h; }
static uint32_t Aim_(const char* type, V3 from, V3 to, Table set = {}, float yaw = 0) { plan::Pen p = mod::Hand(set); Piece d = Draft(p, K(type)); d.yaw = yaw; const Hit h = Look(from, to); if (!Aimed(p, K(type), &d, h, &why)) return 0; return Raise(p, K(type), d, &why); }
static std::vector<PlanPoint> Points(uint32_t id) { std::vector<PlanFace> v((size_t)a->Faces(id, nullptr, 0)); a->Faces(id, v.data(), (int)v.size()); std::vector<PlanPoint> o; for (const PlanFace& f : v) o.insert(o.end(), f.p, f.p + 4); return o; }
static V3 In(const PlanPiece& p, double x, double y, double z) { return { p.at[0] + x * std::cos(p.yaw) + z * std::sin(p.yaw), p.at[1] + y, p.at[2] - x * std::sin(p.yaw) + z * std::cos(p.yaw) }; }      // as sdk/planner.h says it
static double Apart(V3 p, V3 q) { p = p - q; return std::sqrt(Dot3(p, p)); }

static int RoofFaces(const PlanPiece* p, PlanFace* out, int most) {      // a low gable, in its own space
    double s[3]; if (!a->Size(p, s)) return 0; const float w = (float)s[0] / 2, l = (float)s[1] / 2, r = w / 6; const PlanFace f[4] = { { { { -w, 0, -l }, { 0, r, -l }, { 0, r, l }, { -w, 0, l } } }, { { { w, 0, -l }, { 0, r, -l }, { 0, r, l }, { w, 0, l } } }, { { { -w, 0, -l }, { w, 0, -l }, { 0, r, -l }, { 0, r, -l } } }, { { { -w, 0, l }, { w, 0, l }, { 0, r, l }, { 0, r, l } } } };
    for (int i = 0; i < std::min(4, most); i++) out[i] = f[i]; return 4;
}
static void Steel() {
    const PlanSection s = { "steel", "Steel", 0x708090, nullptr }; CHECK(a->Section(&s)); static const PlanOption tall[2] = { { "height", "Height", "m", 2, 9, .1, 4 }, { "width", "Thickness", "m", .1, .4, .05, .2 } }, size[2] = { { "width", "Width", "m", 1, 60, .25, 8 }, { "length", "Length", "m", 1, 60, .25, 10 } };
    auto T = [&](const char* type, int shape, int flags, float w, float l, float h) { PlanKind k{}; k.type = type; k.title = type; k.section = "steel"; k.shape = shape; k.flags = flags; k.w = w; k.l = l; k.h = h; if (flags & PLAN_UPRIGHT) { k.options = tall; k.option_count = 2; } if (flags & PLAN_SPREAD) { k.options = size; k.option_count = 2; } CHECK(a->Tell(&k)); };
    T("steel.wall", PLAN_LINE, PLAN_UPRIGHT, .2f, 0, 4); T("steel.roof", PLAN_THING, PLAN_SPREAD | PLAN_ON_TOP, 8, 10, .2f); T("steel.outlet", PLAN_THING, PLAN_ON_WALL, .08f, .06f, .12f); T("steel.lamp", PLAN_THING, PLAN_ON_CEILING, .3f, .3f, .1f); T("steel.pipe", PLAN_LINE, PLAN_RUN, .06f, 0, 0); T("steel.panel", PLAN_THING, PLAN_ON_SIDE | PLAN_ON_WALL, 1, .05f, 1);
    PlanForm f{}; f.size = sizeof f; f.type = "steel.roof"; f.color = 0x708090; f.faces = RoofFaces; CHECK(a->Form(&f));
}
// Four walls around a room 8 by 10 m, on the middle lines, standing at y
static std::vector<uint32_t> Room(const char* const (&types)[4], double y, double tall) {
    const V3 c[4] = { M(-4, y, -5), M(4, y, -5), M(4, y, 5), M(-4, y, 5) }; std::vector<uint32_t> v; plan::Pen p = mod::Hand(Table().Set("height", tall)); for (int i = 0; i < 4; i++) { const V3 &u = c[i], &w = c[(i + 1) % 4]; v.push_back(other_way ? Upright(p, K(types[i]), w, u, &why) : Upright(p, K(types[i]), u, w, &why)); CHECK(v.back()); } return v;
}
// Something on a wall: where it says it is, it touches the wall and stands out of it the way it was put
static void OnWall(uint32_t id, V3 aimed, V3 outward, double y) {
    PlanPiece p; double s[3]; CHECK(id && a->Piece(id, &p) && a->Size(&p, s)); if (!id) return; const V3 z = In(p, 0, 0, 1) - In(p, 0, 0, 0); CHECK(Dot3(z, outward) > .9999); const V3 back = In(p, 0, 0, -s[1] / 2), d = back - aimed; CHECK(About(d.x * outward.x + d.z * outward.z, 0)); CHECK(About(std::hypot(d.x, d.z), 0, .3)); CHECK(p.at[1] <= y + .001 && p.at[1] + s[2] >= y - .001);
    double lo = 1e9, in = 1e9; for (const PlanPoint& q : Points(id)) { lo = std::min(lo, q.y); in = std::min(in, (q.x - aimed.x) * outward.x + (q.z - aimed.z) * outward.z); } CHECK(About(lo, p.at[1]) && About(in, 0));      // and it is drawn there
}
static double Thick(const char* t) { return K(t).w; }

static void Building(const char* const (&types)[4]) {
    pieces.Clear(); double y = 0; const double tall = 4; const V3 sides[4] = { M(0, 0, -1), M(1, 0, 0), M(0, 0, 1), M(-1, 0, 0) }; std::vector<uint32_t> lower;
    for (int story = 0; story < 2; story++) {
        const std::vector<uint32_t> w = Room(types, y, tall); if (!story) lower = w; const double mid[4][2] = { { 0, -5 }, { 4, 0 }, { 0, 5 }, { -4, 0 } };
        // ---- where the walls are: Line, Size and their ends. Corners join, also of walls from different mods
        CHECK(a->Pieces("plan.point", nullptr, 0) == 4 * (2 * story + 1)); for (int i = 0; i < 4; i++) { PlanPiece p, e; double s[3], from[3], to[3]; CHECK(a->Piece(w[(size_t)i], &p) && a->Size(&p, s) && a->Line(p.id, from, to) && a->Piece(p.ends[0], &e)); const int prev = (i + 3) % 4, next = (i + 1) % 4; const double long_ = i % 2 ? 10 : 8;
            CHECK(About(s[0], Thick(types[i])) && About(s[1], long_) && About(s[2], tall) && About(from[1], y) && About(to[1], y)); CHECK(About(Apart({ from[0], y, from[2] }, { to[0], y, to[2] }), long_ + Thick(types[prev]) / 2 + Thick(types[next]) / 2)); CHECK(Apart({ from[0], y, from[2] }, { e.at[0], y, e.at[2] }) < .21); (void)mid; }
        for (int i = 0; i < 4; i++) { const int k = (i + 1) % 4; const double sx = i == 0 || i == 1 ? 1 : -1, sz = i == 1 || i == 2 ? 1 : -1, tx = Thick(types[i % 2 ? i : k]) / 2, tz = Thick(types[i % 2 ? k : i]) / 2; const V3 corner = M(sx * (4 + tx), y, sz * (5 + tz)); for (int j : { i, k }) { bool there = false; for (const PlanPoint& q : Points(w[(size_t)j])) there |= Apart({ q.x, q.y, q.z }, corner) < .003; CHECK(there); } }      // both are drawn to the outer corner
        // ---- doors, garage doors and windows go in it, from the outside and from the inside
        for (int i = 0; i < 4; i++) for (bool inside : { false, true }) {
            const V3 o = sides[i], along{ o.z, 0, -o.x }, c = M(mid[i][0], 0, mid[i][1]); const char* type = inside ? "building.window" : i == 0 && !story ? "building.door.garage" : i == 2 && !story ? "building.door.rollup" : "building.door"; const V3 at = c + along * (inside ? 2.8 : -1.2) + V3{ 0, y + 1.2, 0 };
            const uint32_t id = Aim_(type, at + o * (inside ? -2. : 2.), at, strstr(type, "rollup") ? Table().Set("height", 3).Set("width", 3) : Table()); if (!id) printf("  %s: %s\n", type, why.c_str()); CHECK(id); PlanPiece p, in[8]; double s[3]; if (!id || !a->Piece(id, &p) || !a->Size(&p, s)) continue; const int n = a->Openings(w[(size_t)i], in, 8); bool there = false; for (int j = 0; j < std::min(n, 8); j++) there |= in[j].id == id; CHECK(there);
            const V3 d = V3{ p.at[0], 0, p.at[2] } - c, x = In(p, 1, 0, 0) - In(p, 0, 0, 0); CHECK(About(Dot3(d, o), 0) && About(std::fabs(Dot3(x, along)), 1, 1e-6) && About(p.at[1], y + a->Option(&p, "sill"))); CHECK(Look(at + o * 2, at).piece == id && Look(at - o * 2, at).piece == id);      // it is taken before the wall, from both sides
            double lo = 1e9, hi = -1e9; for (const PlanPoint& q : Points(w[(size_t)i])) if (q.y > p.at[1] + .02 && q.y < p.at[1] + s[2] - .02) { const double u = Dot3(V3{ q.x, 0, q.z } - V3{ p.at[0], 0, p.at[2] }, along); lo = std::min(lo, u); hi = std::max(hi, u); if (std::fabs(u) < s[0] / 2 - .01) CHECK(false); }      // no piece of wall has a corner in the hole
        }
        // ---- facades: Planner's brick outside and the mod's own panel inside
        for (int i = 0; i < 4; i += 3) for (bool inside : { false, true }) { const V3 o = sides[i] * (inside ? -1. : 1.), at = M(mid[i][0], y + 2.8, mid[i][1]) + V3{ sides[i].z, 0, -sides[i].x } * -3.; const uint32_t id = Aim_(inside ? "steel.panel" : "building.facade.brick", at + o * 1.5, at); CHECK(id); PlanPiece p; double s[3]; if (!id || !a->Piece(id, &p) || !a->Size(&p, s)) continue;
            const V3 z = In(p, 0, 0, 1) - In(p, 0, 0, 0), c = M(mid[i][0], y, mid[i][1]); CHECK(Dot3(z, o) > .9999 && About(p.at[1], y) && About(s[0], i % 2 ? 10 : 8) && About(s[2], tall) && About(Dot3(V3{ p.at[0], p.at[1], p.at[2] } - c, o), Thick(types[i]) / 2 + s[1] / 2)); CHECK(About(Dot3(V3{ p.at[0], 0, p.at[2] } - V3{ c.x, 0, c.z }, { o.z, 0, -o.x }), 0));
            double area = 0; std::vector<PlanFace> v((size_t)a->Faces(id, nullptr, 0)); a->Faces(id, v.data(), (int)v.size()); for (const PlanFace& f : v) { double lo = 1e9, hi = -1e9; for (const PlanPoint& q : f.p) { const double u = Dot3(V3{ q.x, q.y, q.z } - c, o); lo = std::min(lo, u); hi = std::max(hi, u); } if (hi - lo < .001 && lo > Thick(types[i]) / 2 + s[1] - .002) { const V3 e = V3{ f.p[1].x - f.p[0].x, f.p[1].y - f.p[0].y, f.p[1].z - f.p[0].z }, g = V3{ f.p[3].x - f.p[0].x, f.p[3].y - f.p[0].y, f.p[3].z - f.p[0].z }; area += Apart(e, {}) * Apart(g, {}); } } CHECK(area > 10 && area < (i % 2 ? 11 : 9) * tall - 1.4);      // the holes are free
        }
        // ---- things on the walls, both sides, by pointing in 3D and from above on the board. Not on the facade here: wall 1 and 2 have none
        for (int i : { 1, 2 }) for (bool inside : { false, true }) { const V3 o = sides[i] * (inside ? -1. : 1.), at = M(mid[i][0], y + .4, mid[i][1]) + V3{ sides[i].z, 0, -sides[i].x } * 3.7 + o * (Thick(types[i]) / 2); const uint32_t id = Aim_("steel.outlet", at + o * 2 + V3{ 0, 1, 0 }, at); OnWall(id, at, o, y + .4); CHECK(Look(at + o * 2, at).piece == id); const PlanPiece was = [&] { PlanPiece p; a->Piece(id, &p); return p; }();
            Piece d = Draft(mod::Hand(), K("steel.outlet")); d.at[0] = at.x + o.x * .08; d.at[1] = y; d.at[2] = at.z + o.z * .08; CHECK(Settle(K("steel.outlet"), &d, pieces, kinds, &why) && About(d.at[0], was.at[0], .3) && About(std::cos(d.yaw - was.yaw), 1)); }
        { const V3 at = M(-3.6, y + 3.5, -5) + sides[0] * (Thick(types[0]) / 2 + K("building.facade.brick").l); const uint32_t id = Aim_("steel.outlet", at + sides[0] * 2., at); OnWall(id, at, sides[0], y + 3.5); }      // on the brick: out from that
        // ---- a pipe up from an outlet and around the corner of two walls: never in a wall, never through the room
        { const double r = Thick(types[1]) / 2, r2 = Thick(types[2]) / 2; const V3 p1 = M(4 - r, y + .5, 3), p2 = M(1, y + 2.4, 5 - r2); V3 n1, n2; const Hit h1 = Look(M(0, y + .5, 3), p1, false), h2 = Look(M(1, y + 2.4, 0), p2, false); const Thing& t = K("steel.pipe"); const V3 q1 = plan::Beside(t, h1, pieces, kinds, &n1), q2 = plan::Beside(t, h2, pieces, kinds, &n2); CHECK(Dot3(n1, sides[1]) < -.999 && Dot3(n2, sides[2]) < -.999 && About(Apart(q1, p1), .04) && About(Apart(q2, p2), .04));
          const std::vector<V3> v = Square(q1, q2, 0, false, n1, n2); CHECK(v.size() == 4); for (const V3& q : v) { const double u = 4 - r - Dot3(q, sides[1]), k = 5 - r2 - Dot3(q, sides[2]); CHECK(u > .039 && k > .039 && (u < .041 || k < .041)); }      // on one wall or the other all the way
          plan::Pen p = mod::Hand(); const int had = a->Pieces("steel.pipe", nullptr, 0); CHECK(LayRun(p, t, v, &why) == 3); std::vector<PlanPiece> run((size_t)a->Pieces("steel.pipe", nullptr, 0)); a->Pieces("steel.pipe", run.data(), (int)run.size()); double all_ = 0, want = 0; for (size_t i = (size_t)had; i < run.size(); i++) { double s[3], f[3], g[3]; CHECK(a->Size(&run[i], s) && About(s[0], .06) && !a->Line(run[i].id, f, g)); all_ += s[1]; } for (size_t i = 0; i + 1 < v.size(); i++) want += Apart(v[i], v[i + 1]); CHECK(About(all_, want) && want > 1.8 + 1.5);
          CHECK(Look(q1 + sides[1] * -2, q1).piece != w[1] && Look(q1 + sides[1] * -2, q1, false).piece == w[1]); }      // one can point through it, at the wall
        // ---- a floor over it, and then a roof with faces of its own
        plan::Pen p = mod::Hand(); const char* lid = story ? "steel.roof" : "building.floor"; Piece d = Draft(p, K(lid)); Hit h; for (double x : { -3., 3. }) { h = Look(M(x, y + 2.8, -8), M(x, y + 2.8, -5)); if (h.piece == w[0]) break; } if (h.piece != w[0]) h = Look(M(8, y + 2.9, 4.5), M(4, y + 2.9, 4.5));
        CHECK(Roofed(p, K(lid), &d, h, false, &why)); const uint32_t id = Raise(p, K(lid), d, &why); CHECK(id); PlanPiece q; double s[3]; CHECK(a->Piece(id, &q) && a->Size(&q, s) && About(q.at[1], y + tall) && About(s[0], 8 + (Thick(types[1]) + Thick(types[3])) / 2) && About(s[1], 10 + (Thick(types[0]) + Thick(types[2])) / 2));
        for (const PlanPoint& e : Points(id)) CHECK(e.y > y + tall - .001); if (story) { double top = 0; for (const PlanPoint& e : Points(id)) top = std::max(top, (double)e.y); CHECK(About(top, y + tall + s[0] / 12, .01)); CHECK(Look(M(1, 20, 1), M(1, 0, 1)).piece == id); break; }
        // ---- lamps below that floor
        const uint32_t lamp = Aim_("steel.lamp", M(1, y + 1, 1), M(1.2, y + tall, .7)); PlanPiece m; double k[3]; CHECK(lamp && a->Piece(lamp, &m) && a->Size(&m, k) && About(m.at[1] + k[2], y + tall)); CHECK(Look(M(1, y + 1, 1), M(1.2, y + tall, .7)).piece == lamp); y += tall + s[2];
    }
    for (const Warning& w : mod::Look()) { printf("  warned: %s\n", w.text.c_str()); CHECK(false); }
    const std::string saved = pieces.Save(); CHECK(pieces.Load(saved, &why)); PlanPiece o[8]; CHECK(a->Openings(lower[0], o, 8) == 2);
    // ---- take the wall away: what was in it and on it says so or goes with it
    plan::Pen p = mod::Hand(); Clear(p, { lower[0] }); CHECK(a->Openings(lower[0], o, 8) == 0 && !a->Piece(o[0].id, &o[1]));
}
int main() {
    a = PlannerGet(5); CHECK(mod::Start(a)); Steel();
    const char *const steel[4] = { "steel.wall", "steel.wall", "steel.wall", "steel.wall" }, *const block[4] = { "building.wall.block", "building.wall.block", "building.wall.block", "building.wall.block" }, *const wood[4] = { "building.wall", "building.wall", "building.wall", "building.wall" }, *const mixed[4] = { "steel.wall", "building.wall", "steel.wall", "building.wall.block" };
    for (float t : { 0.f, .5235988f, -1.9f }) for (bool w : { false, true }) { turned = t; other_way = w; const int was = bad; Building(steel); if (bad != was) printf("  ^ steel\n"); int k = bad; Building(block); if (bad != k) printf("  ^ block\n"); k = bad; Building(wood); if (bad != k) printf("  ^ wood\n"); k = bad; Building(mixed); if (bad != k) printf("  ^ mixed\n"); if (bad != was) { printf("  ^^ turned %.2f, %s\n", t, w ? "the other way" : "one way"); break; } }
    return Done();
}
