#include "check.h"
#include "../src/plan/file.h"
#include "../src/plan/edit.h"
#include <cmath>
using namespace plan;
static bool Says(const std::vector<Warning>& w, const char* t) { for (const Warning& x : w) if (x.text.find(t) != std::string::npos) return true; return false; }
static void Show(const char* what, const std::vector<Warning>& w) { for (const Warning& x : w) printf("  %s: %s at %.0f %.0f\n", what, x.text.c_str(), x.x, x.z); }
static const Ground LEVEL = [](double, double) { return 0.; }; static const Catalog* kinds;
static uint32_t Stand(Pieces& all, const Thing& t, double x, double z, float yaw = 0) { Pen p{ all, *kinds, LEVEL, "" }; return Stand(p, t, Spot{ x, z, yaw }); }
static void Put(Pieces& all, const Thing& t, const Course& c) { Pen p{ all, *kinds, LEVEL, "" }; CHECK(Lay(p, t, c) == (int)c.p.size() - 1); }
int main() {
    std::string text; ReadFile("mod/planner.planner.toml", &text); Catalog c; CHECK(c.Read(text, "planner", nullptr)); kinds = &c;
    auto K = [&](const char* t) -> const Thing& { const Thing* k = c.Find(t); if (!k) { printf("no kind %s\n", t); exit(1); } return *k; };
    const Ground flat = [](double x, double z) { return std::fabs(x) > 500 || std::fabs(z) > 500 ? NAN : 0.; }, hill = [](double x, double) { return 20 * std::exp(-x * x / 800); }, slope = [](double x, double) { return -.02 * x; };
    { Pieces all; const Spot s = Snap(K("concrete.slab.curb"), 1.03, 2.2, .2f, all, .6); CHECK(std::fabs(std::fmod(s.x - .125, .25)) < 1e-6 && std::fabs(s.yaw) < 1e-6);      // its edges lie on quarter metres
      Stand(all, K("concrete.slab.pad"), 0, 0); const Spot n = Snap(K("concrete.slab.pad"), 3.2, .3, 0, all, .6); CHECK(std::fabs(n.x - 3) < 1e-6 && std::fabs(n.z) < 1e-6); }
    { Pieces all; const auto r = Row(K("power.pole"), { 0, 0 }, { 0, 200 }, 0, all, .6); CHECK(r.size() == 6 && std::fabs(r.back().z - 200) < 1e-6); for (size_t i = 1; i < r.size(); i++) CHECK(r[i].z - r[i - 1].z <= 45.001); CHECK(Row(K("tower.lattice"), { 0, 0 }, { 0, 46 }, 0, all, .6).size() == 2 && Row(K("power.pole"), { 0, 0 }, { 0, 1 }, 0, all, .6).size() == 1); }
    { Pieces all; const auto f = Fill(K("site.gravel"), { 0, 0 }, { 9, -6 }, all, .6); CHECK(f.size() == 12); double lo = 9, hi = -9; for (const Spot& s : f) lo = std::min(lo, s.z), hi = std::max(hi, s.z); CHECK(std::fabs(hi - lo - 6) < 1e-6); }
    { Pieces all; const Thing& t = K("road.asphalt.6"); const Course r = Road(t, { { -80, 0 }, { 0, 10 }, { 80, 0 } }, all, hill);      // over a hill steeper than a road may be
      CHECK(r.p.size() > 20 && !r.off && r.steepest <= t.grade + .002 && r.cut > 0 && r.fill > 0); printf("  hill road: %.0f m, %.1f%%, cut %.0f, fill %.0f\n", r.length, r.steepest * 100, r.cut, r.fill);
      double bend = 0; for (size_t i = 1; i + 1 < r.p.size(); i++) bend = std::max(bend, std::fabs(std::remainder(std::atan2(r.p[i + 1].x - r.p[i].x, r.p[i + 1].z - r.p[i].z) - std::atan2(r.p[i].x - r.p[i - 1].x, r.p[i].z - r.p[i - 1].z), 6.2831853))); CHECK(bend < .4);
      CHECK(Road(t, { { 480, 0 }, { 560, 0 } }, all, flat).off); CHECK(Road(t, { { 0, 0 } }, all, flat).p.empty()); }
    { Pieces all; const Thing& t = K("road.asphalt.6"); Put(all, t, Road(t, { { -50, 0 }, { 50, 0 } }, all, flat)); CHECK(Check(c, all, flat).empty());
      const Course on = Road(t, { { 50, 1 }, { 90, 30 } }, all, flat); CHECK(on.first != 0);      // it goes on from the road that is there
      Put(all, t, Road(t, { { 2, -40 }, { 2, 40 } }, all, flat)); auto w = Check(c, all, flat); Show("crossing", w); CHECK(Says(w, "no junction"));
      Stand(all, K("power.pole"), 30, 0); Stand(all, K("sewer.manhole"), -30, 0); w = Check(c, all, flat); CHECK(Says(w, "Wood pole is in the road") && !Says(w, "Manhole")); }
    { Pieces all; const Thing &s = K("sewer.main"), &m = K("water.main"), &gas = K("gas.main"), &road = K("road.asphalt.6"); const Course d = Pipe(s, { { 0, 0 }, { 60, 0 }, { 120, 0 } }, all, flat, 2);
      for (size_t i = 1; i < d.p.size(); i++) CHECK(d.p[i].y < d.p[i - 1].y - .29); Put(all, s, d);      // it falls on level ground
      const Course down = Pipe(s, { { 0, 50 }, { 100, 50 } }, all, slope, 2); CHECK(std::fabs(down.p[1].y - (-2 - 2.0)) < 1e-6);      // and follows ground that falls faster
      Put(all, m, Pipe(m, { { 30, -20 }, { 30, 20 } }, all, flat, 2)); CHECK(!Says(Check(c, all, flat), "hits"));      // 1.2 m and 2 m down: they pass
      Put(all, gas, Pipe(gas, { { 10, 10 }, { 50, 10 } }, all, flat, 2)); auto w = Check(c, all, flat); Show("gas over water", w); CHECK(Says(w, "hits") == (std::fabs(1.2 - .9) < (.2 + .15) / 2 + .15));
      Put(all, road, Road(road, { { 80, -30 }, { 80, 30 } }, all, flat)); CHECK(!Says(Check(c, all, flat), "crosses")); }
    { Pieces all; const uint32_t h = Stand(all, K("building.house"), 40, 0), y = Stand(all, K("water.hydrant"), 0, 0); const Course p = Pipe(K("water.service"), { { .5, .5 }, { 20, 3 }, { 39, 1 } }, all, flat, 2); CHECK(p.first == y && p.last == h && p.p.size() == 3); }
    { Pieces all; const uint32_t a = Stand(all, K("power.pole"), 0, 0), b = Stand(all, K("power.pole"), 0, 90); Piece l; l.type = "power.line"; l.ends = { a, b }; all.Add(l); auto w = Check(c, all, flat); Show("long span", w); CHECK(Says(w, "90 m long. The most is 75 m")); }
    { Pieces all; Stand(all, K("site.gravel"), 0, 0); Stand(all, K("station.breaker"), 0, 0); CHECK(Check(c, all, flat).empty()); Stand(all, K("station.transformer"), 1, 0); auto w = Check(c, all, flat); Show("same spot", w); CHECK(Says(w, "same spot")); }
    { Pieces all; Stand(all, K("building.large"), 0, 0); Stand(all, K("power.generator"), 5, 5); CHECK(Says(Check(c, all, flat), "same spot")); }      // a small thing wholly inside a large one
    {   // a pipe bends with the ground and never comes out of it. A drain through the same hill only falls
        const Ground dip = [](double x, double) { return x > 40 && x < 60 ? -3 * std::sin((x - 40) / 20 * 3.14159265) : 0.; }; Pieces none; const Thing &m = *c.Find("water.main"), &d = *c.Find("sewer.main");
        const Course a = Pipe(m, { { 0, 0 }, { 100, 0 } }, none, dip, 2); CHECK(a.p.size() > 4 && a.p.size() < 14); 
        for (double x = 1; x < 100; x += 1) for (size_t i = 0; i + 1 < a.p.size(); i++) if (x >= a.p[i].x && x <= a.p[i + 1].x) { const double y = a.p[i].y + (a.p[i + 1].y - a.p[i].y) * (x - a.p[i].x) / (a.p[i + 1].x - a.p[i].x); CHECK(std::fabs(dip(x, 0) - m.depth - y) < .45); }
        const Course b = Pipe(d, { { 0, 0 }, { 100, 0 } }, none, dip, 2); for (size_t i = 0; i + 1 < b.p.size(); i++) CHECK(b.p[i].y - b.p[i + 1].y >= d.fall * (b.p[i + 1].x - b.p[i].x) - 1e-9);
        const Course s = Pipe(m, { { 0, 0 }, { 100, 0 } }, none, [](double x, double) { return x * .1; }, 2); CHECK(s.p.size() == 2);
    }
    return Done();
}
