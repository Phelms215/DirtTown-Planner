// Sites: kept in the plan, undone and redone, met by nothing else, and a change in 3D that stays on one or does not
#include "../src/game/trees.h"
#include "../src/plan/sites.h"
#include "check.h"
#include "mod.h"
using namespace plan;
static bool Near(double a, double b, double by = 1e-6) { return std::fabs(a - b) < by; }
static const Thing& K(const char* t) { return *mod::kinds.Find(t); }
static Plot Make(double x0, double z0, double x1, double z1, const char* name = "") { Plot s; s.name = name; s.x0 = x0; s.z0 = z0; s.x1 = x1; s.z1 = z1; return s; }
static uint32_t Slab(double x, double z, double w, double l, float yaw = 0) { Table s; s.Set("width", w).Set("length", l); Pen p = mod::Hand(s); return Stand(p, K("building.foundation"), { x, z, yaw }); }
static uint32_t Wall_(V3 a, V3 b) { Pen p = mod::Hand(); std::string why; return Upright(p, K("building.wall"), a, b, &why); }
int main() {
    CHECK(mod::Start()); std::string why; Pieces& all = mod::all; History u; Plot s;
    auto Do = [&](auto f) { u.Begin(all); f(); return u.End(all); };
    // ---- a new one gets a name, may be drawn from any corner, and is refused when it is no rectangle
    uint32_t a = 0, b = 0; CHECK(Do([&] { a = SetPlot(all, Make(20, 30, -10, 0)); })); CHECK(a && PlotOf(all, a, &s) && s.name == "Site 1" && Near(s.x0, -10) && Near(s.x1, 20) && Near(s.z0, 0) && Near(s.z1, 30) && Near(s.W(), 30));
    CHECK(Do([&] { b = SetPlot(all, Make(100, 100, 140, 120)); }) && PlotOf(all, b, &s) && s.name == "Site 2" && Plots(all).size() == 2);
    CHECK(!SetPlot(all, Make(0, 0, 1, 30), &why) && why == "Make it a bit bigger"); CHECK(!SetPlot(all, Make(0, 0, NAN, 30), &why) && !Do([&] { SetPlot(all, Make(0, 0, 1, 1)); }));
    { Plot gone = Make(0, 0, 9, 9); gone.id = 77; CHECK(!SetPlot(all, gone, &why) && why == "That site is gone"); }
    // ---- renamed, drawn anew, deleted, and each of those taken back
    PlotOf(all, a, &s); s.name = "Barn \"north\", 50%"; CHECK(Do([&] { CHECK(SetPlot(all, s) == a); }) && PlotOf(all, a, &s) && s.name == "Barn \"north\", 50%" && Near(s.x0, -10)); CHECK(!Do([&] { SetPlot(all, s); }));      // the same again is no change
    { Plot n = Make(0, 0, 40, 50); n.id = a; CHECK(Do([&] { SetPlot(all, n); }) && PlotOf(all, a, &s) && s.name == "Barn \"north\", 50%" && Near(s.x1, 40)); }
    CHECK(Do([&] { all.Remove(a); }) && Plots(all).size() == 1); CHECK(PlotName(all) == "Site 1"); CHECK(u.Undo(all) && PlotOf(all, a, &s) && Near(s.x1, 40)); CHECK(u.Undo(all) && PlotOf(all, a, &s) && Near(s.x1, 20)); CHECK(u.Undo(all) && PlotOf(all, a, &s) && s.name == "Site 1"); CHECK(u.Undo(all) && u.Undo(all) && Plots(all).empty()); while (u.Redo(all)) {} CHECK(Plots(all).size() == 1); CHECK(u.Undo(all) && Plots(all).size() == 2);
    // ---- in the plan's file, and a plan from before there were any
    { const std::string text = all.Save(); Pieces n; CHECK(n.Load(text, &why) && Plots(n).size() == 2 && n.Save() == text && PlotOf(n, a, &s) && s.name == "Barn \"north\", 50%"); CHECK(n.Load("format = 1\nnext = 3\n[[piece]]\nid = 1\ntype = \"building.shed\"\nlayer = \"buildings\"\nstate = \"planned\"\nat = [1, 2, 3]\nyaw = 0\nends = []\nplan = \"Drawing 1\"\n", &why) && Plots(n).empty() && n.All().size() == 1); }
    // ---- nothing else meets it: no warning, no material, and a line does not join on to its middle
    CHECK(mod::Look().empty()); for (const auto& [id, p] : all.All()) CHECK(mod::kinds.Needs(p, all).empty() && !mod::kinds.Find(p.type));
    { Thing t; t.type = "z.pipe"; t.title = "Pipe"; t.layer = "z"; t.shape = Shape::line; t.w = .2; CHECK(mod::kinds.Tell(t, &why)); const Course c = mod::Along("z.pipe", { { 120.2, 110.1 }, { 160, 110 } }); CHECK(!c.first && c.p.size() > 1 && Near(c.p[0].x, 120.2)); }
    // ---- what is on a site and what is not. a wall on its border counts as on it
    all.Clear(); u.Clear(); const uint32_t id = SetPlot(all, Make(0, 0, 30, 40, "Yard")); PlotOf(all, id, &s);
    const uint32_t in = Slab(10, 10, 8, 10), over = Slab(30, 30, 8, 8), out = Slab(60, 10, 8, 10), wide = Slab(15, 20, 60, 60); auto P = [&](uint32_t i) -> const Piece& { return *all.Get(i); };
    CHECK(Within(s, P(in), all, mod::kinds) && Touches(s, P(in), all, mod::kinds)); CHECK(!Within(s, P(over), all, mod::kinds) && Touches(s, P(over), all, mod::kinds)); CHECK(!Within(s, P(out), all, mod::kinds) && !Touches(s, P(out), all, mod::kinds)); CHECK(!Within(s, P(wide), all, mod::kinds) && Touches(s, P(wide), all, mod::kinds)); all.Remove(wide);
    { const uint32_t t = Slab(15, -4, 8, 8); CHECK(!Within(s, P(t), all, mod::kinds) && Touches(s, P(t), all, mod::kinds)); all.Remove(t); const uint32_t r = Slab(5.2, 20, 10, 10), q = Slab(5, 32, 10, 10, .785398f); CHECK(Within(s, P(r), all, mod::kinds) && !Within(s, P(q), all, mod::kinds)); all.Remove(r); all.Remove(q); }
    const uint32_t edge = Wall_({ 0, 0, 20 }, { 0, 0, 30 }), through = Wall_({ -5, 0, 36 }, { 45, 0, 36 }), away = Wall_({ -5, 0, 50 }, { 45, 0, 50 }); CHECK(edge && through && away); CHECK(Within(s, P(edge), all, mod::kinds)); CHECK(!Within(s, P(through), all, mod::kinds) && Touches(s, P(through), all, mod::kinds)); CHECK(!Touches(s, P(away), all, mod::kinds));
    // ---- a change is taken when it stays on the site, and leaves no trace when it does not
    const std::string was = all.Save(); auto Try = [&](auto f) { u.Begin(all); f(); const bool ok = Kept(s, u.Before(), all, mod::kinds); if (ok) u.End(all); else u.Cancel(all); return ok; }; auto Same = [&] { Pieces n; n.Load(was, &why); return n.All() == all.All(); };
    CHECK(!Try([&] { Slab(40, 10, 4, 4); }) && Same() && u.Undos() == 0); CHECK(!Try([&] { Wall_({ 10, 0, 30 }, { 34, 0, 30 }); }) && Same()); CHECK(!Try([&] { all.Remove(out); }) && Same()); CHECK(!Try([&] { all.Edit(out)->more.Set("height", .5); }) && Same()); CHECK(!Try([&] { all.Edit(in)->at[0] = 50; }) && Same()); CHECK(!Try([&] { all.Remove(id); }) && Same()); CHECK(!Try([&] { all.Edit(in)->more.Set("width", 50); }) && Same()); CHECK(!Try([&] { all.Remove(away); }) && Same()); CHECK(!Try([&] { all.Edit(over)->at[0] = 32; }) && Same());
    CHECK(!Try([&] { for (uint32_t e : P(away).ends) all.Edit(e)->at[2] = 52; }) && Same());      // by its ends
    CHECK(Try([&] { Wall_({ 10, 0, 30 }, { 24, 0, 30 }); }) && u.Undo(all) && Same()); CHECK(Try([&] { all.Edit(in)->at[0] = 14; }) && u.Undo(all) && Same()); CHECK(Try([&] { all.Edit(over)->more.Set("height", .5); }) && u.Undo(all) && Same()); CHECK(Try([&] { all.Edit(over)->at[0] = 25; }) && u.Undo(all) && Same()); CHECK(Try([&] { all.Remove(over); }) && u.Undo(all) && Same()); CHECK(Try([&] { all.Remove(through); }) && u.Undo(all) && Same());      // one that reaches over it may go, or be brought in
    CHECK(Try([&] { Pen p = mod::Hand(); std::vector<uint32_t> ids{ in }; Shift(p, ids, 2, 3, 0); }) && u.Undo(all) && Same()); CHECK(Try([] {}) && Same());
    // ---- the border follows the ground, a hole in the map does no harm, and one looks at all of it from the south
    { const Ground hill = [](double x, double z) { return x > 25 ? NAN : x * .1 + z * .05; }; const std::vector<Edge> v = Border(s, hill); double lo = 1e9, hi = -1e9; bool on = true; for (const Edge& e : v) for (const V3& p : { e.a, e.b }) { on &= std::isfinite(p.y) && In(s, p.x, p.z, 1e-6) && (Near(p.x, 0) || Near(p.x, 30) || Near(p.z, 0) || Near(p.z, 40)); lo = std::min(lo, p.y); hi = std::max(hi, p.y); if (p.x <= 25) on &= p.y >= hill(p.x, p.z) - 1e-9 && p.y <= hill(p.x, p.z) + 2.001; } CHECK(on && v.size() > 60 && v.size() < 400); CHECK(lo >= 0 && hi < 8); }
    CHECK(Border(Make(0, 0, 3000, 3000), mod::ground).size() <= 330);
    for (const Plot& q : { s, Make(0, 0, 3, 3), Make(-200, -100, 200, 100) }) { const Seat3 e = Overlook(q, mod::ground); CHECK(e.at.y > 5 && e.at.z > q.z1 && e.yaw == 0 && e.pitch < -.2f && e.pitch > -1.55f && e.at.z <= q.z1 + 40); const V3 way{ 0, std::sin(e.pitch), -std::cos(e.pitch) }; const double m = -e.at.y / way.y; CHECK(Near(e.at.z + way.z * m, (q.z0 + q.z1) / 2, .01)); }
    { const Seat3 e = Overlook(s, [](double, double z) { return z > 40 ? 60. : 0.; }); CHECK(e.at.y >= 62); }
    // ---- the game's list of trees, without them: rails keep their place, and nothing is written to the list itself
    CHECK(trees::How(true, 5, 5) == trees::EMPTY && trees::How(true, 5, 7) == trees::COPY && trees::How(true, 0, 7) == trees::LEAVE && trees::How(true, 8, 7) == trees::LEAVE && trees::How(false, 5, 5) == trees::LEAVE && trees::How(true, 5, uint64_t(1) << 40) == trees::LEAVE);
    { std::vector<uint8_t> v(7 * trees::ONE), o(v.size()); for (size_t i = 0; i < v.size(); i++) v[i] = (uint8_t)(i * 7); const auto as = v; trees::Copy(o.data(), v.data(), 5, 7); CHECK(v == as && !memcmp(o.data() + 5 * trees::ONE, v.data() + 5 * trees::ONE, 2 * trees::ONE)); for (size_t i = 0; i < 5; i++) { double x; memcpy(&x, o.data() + i * trees::ONE + trees::AT, 8); CHECK(x == trees::OFF && !memcmp(o.data() + i * trees::ONE + trees::AT + 8, v.data() + i * trees::ONE + trees::AT + 8, trees::ONE - trees::AT - 8)); } }
    return Done();
}
