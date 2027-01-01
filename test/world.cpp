// The holograms: src/world.cpp itself, over a plan without the game. How much it gives the game to draw, and how long it takes to make: a house of two stories with sixty things of other mods in it
#include "check.h"
#include "../src/plan/sweep.h"
#include "mod.h"
#include <chrono>
#include <filesystem>
#include <map>
static int _wfopen_s(FILE** f, const char* path, const wchar_t*) { *f = fopen(path, "wb"); return !*f; }
#include "../src/world.cpp"
static std::vector<std::pair<int, Pose>> drawn; static std::map<std::string, int> loaded; static int asked = 0;
namespace host {
const char* const MOD = "planner"; plan::Pieces pieces; plan::Catalog kinds; std::string map = "test"; bool holograms = true, cage = false; uintptr_t site = 1; plan::Sheets sheets; std::set<std::string> hidden_sheets; std::set<uint32_t> taken; double me[3] = {}, seen_from[3] = {}; plan::Ground ground = [](double, double) { return 0.; };
static void Said(const char*, const char* f, ...) { printf("  log: %s\n", f); } static MLApi Quiet() { MLApi a{}; a.Log = Said; return a; } static const MLApi quiet = Quiet(); const MLApi* ml = &quiet;
const plan::Thing* KindOf(const plan::Piece& p) { return kinds.Find(p.type); } bool Shown(const plan::Piece&) { return true; } std::string Home() { return "build-test/holograms"; }
}
namespace game { int LoadModel(uintptr_t, const char* path) { return loaded.try_emplace(path, (int)loaded.size()).first->second; } void Draw(uintptr_t, int model, const Pose& at, float, float) { drawn.push_back({ model, at }); } }
using namespace plan;
static const Thing& K(const char* t) { return *mod::kinds.Find(t); }
static int Trade(const PlanPiece* p, PlanFace* out, int most) {   // like those of a building mod: a plate, or something round with a cover
    asked++; double s[3]; if (!mod::api.Size(p, s)) return 0; int n = 0; auto Q = [&](PlanPoint a, PlanPoint b, PlanPoint c, PlanPoint d) { if (n < most) out[n++] = { { a, b, c, d } }; };
    auto Block = [&](double x, double y0, double y1, double z0, double z1) { for (double z : { z0, z1 }) Q({ -x, y0, z }, { x, y0, z }, { x, y1, z }, { -x, y1, z }); for (int i : { -1, 1 }) Q({ i * x, y0, z0 }, { i * x, y0, z1 }, { i * x, y1, z1 }, { i * x, y1, z0 }); for (double y : { y0, y1 }) Q({ -x, y, z0 }, { -x, y, z1 }, { x, y, z1 }, { x, y, z0 }); };
    if (strcmp(p->type, "t.lamp")) { Block(s[0] / 2, 0, s[2], -s[1] / 2, 0); Block(s[0] / 4, s[2] * .2, s[2] * .8, 0, s[1] / 2); return n; }
    for (int i = 0; i < 12; i++) { const double a = i * .5236, b = a + .5236, r = s[0] / 2; const PlanPoint u{ r * std::sin(a), 0, r * std::cos(a) }, v{ r * std::sin(b), 0, r * std::cos(b) }; Q(u, v, { v.x, s[2], v.z }, { u.x, s[2], u.z }); for (double y : { 0., s[2] }) Q({ 0, y, 0 }, { u.x, y, u.z }, { v.x, y, v.z }, { v.x, y, v.z }); } return n;
}
static void Tell(const char* type, int flags, float w, float l, float h, int shape = PLAN_THING) { PlanKind k{}; k.type = k.title = type; k.section = "t"; k.shape = shape; k.flags = flags; k.w = w; k.l = l; k.h = h; CHECK(mod::api.Tell(&k)); if (shape == PLAN_THING) { PlanForm f{}; f.size = sizeof f; f.type = type; f.color = 0xE0B020; f.faces = Trade; CHECK(mod::api.Form(&f)); } }
static double Ms(std::chrono::steady_clock::time_point t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); }
static uint32_t Drop(const char* type, V3 at, double yaw) { Pen p = mod::Hand(); Piece d = Draft(p, K(type)); d.at[0] = at.x; d.at[1] = at.y; d.at[2] = at.z; d.yaw = (float)yaw; return mod::all.Add(d); }
static std::vector<V3> Corners(const std::string& path) { std::string f; std::vector<Triangle_> t; std::vector<V3> v; if (ReadFile(path, &f) && ReadMesh(f, &t)) for (const Triangle_& q : t) for (const auto& e : q.p) v.push_back({ e[0], e[1], e[2] }); return v; }
static void House() {
    std::string why; Pen p = mod::Hand(); { Pen q = mod::Hand(Table().Set("width", 8).Set("length", 10)); Stand(q, K("building.foundation"), { 0, 0, 0 }); }
    for (double y : { .1, 2.8 }) {
        CHECK(Enclose(p, K("building.wall"), Trace(Sweep::box, { { -3.925, y, -4.925 }, { 3.925, y, 4.925 } }, 0, 1, 8), &why) == 4); Upright(p, K("building.wall.inside"), { -3.925, y, 0 }, { 3.925, y, 0 }, &why); Upright(p, K("building.wall.inside"), { 0, y, 0 }, { 0, y, 4.925 }, &why); std::vector<Wall> walls = Walls(mod::all, mod::kinds);
        for (const Wall& w : walls) if (std::fabs(w.a.y - y) < .1) { for (double x : { 1.5, w.m - 1.5 }) { Piece d = Draft(p, K(w.thick > .12 ? "building.window" : "building.door.inside")); if (Seat(K(d.type.c_str()), &d, w, x, mod::all, mod::kinds, &why)) Raise(p, K(d.type.c_str()), d, &why); } if (w.thick > .12) { Piece d = Draft(p, K("building.facade.siding")); if (Cover(K(d.type.c_str()), &d, w, w.Off(0, 0) > 0 ? -1 : 1, mod::all, mod::kinds, &why)) Raise(p, K(d.type.c_str()), d, &why); } }
        const char* lid = y < 1 ? "building.floor" : "building.roof.gable"; Area a; CHECK(Whole(walls[y < 1 ? 0 : walls.size() - 1], mod::all, mod::kinds, &a)); Piece d = Draft(p, K(lid)); CHECK(Laid(p, K(lid), &d, a, &why) && Raise(p, K(lid), d, &why));
        for (int i = 0; i < 20; i++) Drop(i % 4 ? "t.outlet" : "t.switch", { -3.5 + (i % 10) * .75, y + (i % 4 ? .3 : 1.2), i < 10 ? -4.84 : 4.84 }, i < 10 ? 0 : 3.14159265); for (int i = 0; i < 5; i++) Drop("t.lamp", { -3. + i * 1.5, y + 2.3, -2.5 }, 0); for (int i = 0; i < 5; i++) LayRun(p, K("t.wire"), { { -3.5 + i, y + .4, -4.8 }, { -3.5 + i, y + 2.3, -4.8 }, { 3, y + 2.3, -4.8 + i * .1 } }, &why);
    }
    Drop("building.stairs", { 2, .1, -2.5 }, 0);
}
int main() {
    CHECK(mod::Start()); std::filesystem::remove_all("build-test/holograms"); const PlanSection s = { "t", "Trades", 0xE0B020, nullptr }; mod::api.Section(&s); Tell("t.outlet", PLAN_FREE | PLAN_ON_WALL, .07f, .015f, .115f); Tell("t.switch", PLAN_FREE | PLAN_ON_WALL, .07f, .015f, .115f); Tell("t.lamp", PLAN_FREE | PLAN_ON_CEILING, .34f, .34f, .1f); Tell("t.wire", PLAN_RUN, .014f, 0, 0, PLAN_LINE);
    House(); host::kinds = mod::kinds; host::pieces = mod::all; host::seen_from[2] = 14; host::seen_from[1] = 3;
    size_t calm_[2]; int asked_[2]; for (bool b : { false, true }) {
        world::Building(b, nullptr); auto t = std::chrono::steady_clock::now(); drawn.clear(); asked = 0; world::Draw(1); const double first = Ms(t); const size_t n = drawn.size(); const int one = asked;
        for (int i = 0; i < 200; i++) world::Draw(1); drawn.clear(); asked = 0; world::Draw(1); const size_t calm = drawn.size(); t = std::chrono::steady_clock::now(); world::Again(); world::Draw(1); const double again = Ms(t); t = std::chrono::steady_clock::now(); host::pieces.Edit(host::pieces.All().begin()->first); world::Draw(1); const double changed = Ms(t);
        t = std::chrono::steady_clock::now(); Hit h; for (int i = 0; i < 100; i++) Cast({ { 0, 1.6, 0 }, { std::sin(i * .06), -.1, std::cos(i * .06) } }, host::pieces, host::kinds, host::ground, 120, nullptr, &h); const double cast = Ms(t) / 100;
        calm_[b] = calm; asked_[b] = one; printf("  %s: %zu pieces, %zu draws at first and %zu when calm, %zu models. Made in %.2f ms, again in %.2f ms, after a change in %.2f ms. %d forms asked at first. Pointing takes %.3f ms\n", b ? "in 3D" : "on foot", host::pieces.All().size(), n, calm, loaded.size(), first, again, changed, one, cast);
    }
    // ---- few things to draw once the plan is left alone, few models, and nothing worked out again without a reason
    CHECK(calm_[0] < 400 && calm_[1] < 400 && loaded.size() < 100); CHECK(asked_[0] == 50 && asked_[1] == 0);
    { asked = 0; for (int i = 0; i < 1000; i++) world::Draw(1); CHECK(asked == 0); host::pieces.Edit(1); world::Draw(1); CHECK(asked == 50); }
    // ---- and they are drawn where the plan has them: every corner of the outlets, lamps and walls is a corner of a model where that stands
    { for (int i = 0; i < 200; i++) world::Draw(1); drawn.clear(); world::Draw(1); std::vector<V3> at; std::map<int, std::vector<V3>> corners; std::map<int, std::string> path; for (const auto& [f, i] : loaded) path[i] = f;
      for (const auto& [m, pose] : drawn) if (path[m].find("shape_") != std::string::npos && path[m].find("_s_") != std::string::npos) { if (!corners.count(m)) corners[m] = Corners(path[m]); for (const V3& v : corners[m]) at.push_back({ pose.at[0] + pose.x[0] * v.x + pose.y[0] * v.y + pose.z[0] * v.z, pose.at[1] + pose.x[1] * v.x + pose.y[1] * v.y + pose.z[1] * v.z, pose.at[2] + pose.x[2] * v.x + pose.y[2] * v.y + pose.z[2] * v.z }); }
      CHECK(at.size() > 1000); int looked = 0, off = 0; for (const auto& [id, p] : host::pieces.All()) if (p.type == "t.outlet" || p.type == "t.lamp" || p.type == "building.wall") for (const Face& f : Shape3(p, host::pieces, host::kinds).faces) { const auto& q = f.p[0]; looked++; off += std::none_of(at.begin(), at.end(), [&](const V3& v) { return std::fabs(v.x - q[0]) + std::fabs(v.y - q[1]) + std::fabs(v.z - q[2]) < .002; }); } CHECK(looked > 500 && off == 0); }
    // ---- while the wheel is turned no model is made for each step
    { const size_t had = loaded.size(); Piece* w = host::pieces.Edit(host::pieces.All().rbegin()->first); for (int i = 0; i < 60; i++) { w = host::pieces.Edit(w->id); w->more.Set("length", 3 + i * .1); world::Draw(1); } CHECK(loaded.size() == had); for (int i = 0; i < 200; i++) world::Draw(1); CHECK(loaded.size() > had && loaded.size() < had + 12); }
    // ---- a customer's sheet as big as the highway job: two roads of 500 m, a deck, a border. It is seen, it is hidden, and it costs little
    { host::pieces.Clear(); for (int i = 0; i < 5; i++) world::Draw(1); drawn.clear(); world::Draw(1); const size_t none = drawn.size(); Sheet s; s.id = s.title = "job"; for (int r : { 0, 16 }) { Marked m; m.kind = Mark::strip; m.wide = 9.6; for (int i = -50; i <= 50; i++) m.points.push_back({ i * 5., 1.5, r + 20 * std::sin(i / 15.) }); s.marks.push_back(m); }
      { Marked m; m.kind = Mark::area; for (int side : { -1, 1 }) for (int i = -10; i <= 10; i++) m.points.push_back({ i * -25. * side, NAN, 8 + side * 40. }); s.marks.push_back(m); m.kind = Mark::strip; m.wide = 9.6; m.deep = 1; m.points = { { -17, 3, 30 }, { 17, 3, 30 } }; s.marks.push_back(m); }
      host::sheets["job"] = s; world::Again(); drawn.clear(); const auto t = std::chrono::steady_clock::now(); world::Draw(1); printf("  a sheet: %zu draws, made in %.2f ms\n", drawn.size() - none, Ms(t)); CHECK(drawn.size() > none + 100 && drawn.size() < none + 1200);
      host::hidden_sheets.insert("job"); world::Again(); drawn.clear(); world::Draw(1); CHECK(drawn.size() == none); host::sheets.clear(); host::hidden_sheets.clear(); }
    return Done();
}
