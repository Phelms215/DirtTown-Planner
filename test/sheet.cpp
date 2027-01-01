// What a customer wants: read right, seen right, copied right
#include "check.h"
#include "mod.h"
#include "../src/plan/sheet.h"
#include <cmath>
using namespace plan;
static const Ground flat = [](double x, double z) { return std::fabs(x) > 500 || std::fabs(z) > 500 ? NAN : 10.; };
int main() {
    CHECK(mod::Start());
    std::string why; Sheet s; s.id = "job"; s.title = "Job"; Marked way; way.kind = Mark::strip; way.wide = 6; way.copy = "road.asphalt.6"; for (int i = 0; i <= 40; i++) way.points.push_back({ i * 5., 10.5, i < 20 ? 0 : (i - 20) * 2. }); s.marks.push_back(way);
    CHECK(Right(s, &why)); CHECK(s.Copies());
    { const Look3 l = Seen3(way, flat); CHECK(!l.bad && l.solid.faces.size() >= 16 && l.solid.faces.size() <= 20); for (const Face& f : l.solid.faces) for (const auto& q : f.p) CHECK(std::fabs(q[1] - 10.67) < 1e-6); bool post = false; for (const Edge& e : l.solid.edges) { CHECK(std::isfinite(e.a.x + e.a.y + e.a.z + e.b.x + e.b.y + e.b.z)); post |= e.a.y == 10 && e.b.y == 10.5; } CHECK(post);
      const auto& q = l.solid.faces[0].p; CHECK(std::fabs(std::hypot(q[0][0] - q[3][0], q[0][2] - q[3][2]) - 6) < 1e-6); }
    { Marked low = way; for (Point& p : low.points) p.y = 8; for (const Face& f : Seen3(low, flat).solid.faces) CHECK(f.p[0][1] > 10); }      // in a cut: over the ground that is still there
    { Marked deck = way; deck.deep = 1; deck.points = { { 0, 15, 0 }, { 30, 15, 0 } }; const Look3 l = Seen3(deck, flat); double lo = 99, hi = 0; for (const Face& f : l.solid.faces) for (const auto& q : f.p) { lo = std::min(lo, q[1]); hi = std::max(hi, q[1]); } CHECK(lo == 14 && hi == 15 && l.solid.faces.size() == 3); }
    { Marked off; off.kind = Mark::keep_out; off.points = { { 490, NAN, 0 }, { 510, NAN, 0 }, { 510, NAN, 20 }, { 490, NAN, 20 } }; const Look3 l = Seen3(off, flat); CHECK(l.bad && !l.solid.edges.empty() && l.solid.faces.empty()); for (const Edge& e : l.solid.edges) CHECK(std::isfinite(e.a.y) && e.a.y >= 10 && e.b.y <= 12.01); }      // partly off the map
    { Marked spot; spot.points = { { 3, NAN, 4 } }; const Look3 l = Seen3(spot, flat); CHECK(l.solid.edges[0].a.y == 10 && l.solid.edges[0].b.y == 17 && l.solid.faces.size() == 8); }
    { Sheet b = s; b.marks[0].wide = 0; CHECK(!Right(b, &why)); b = s; b.marks[0].points.resize(1); CHECK(!Right(b, &why)); b = s; b.marks[0].points[0].x = NAN; CHECK(!Right(b, &why)); b = s; b.title.clear(); CHECK(!Right(b, &why) && !why.empty()); b = s; b.marks[0].kind = Mark::area; b.marks[0].points.resize(2); CHECK(!Right(b, &why)); }
    CHECK(Thin(way.points, .1).size() == 3); CHECK(Thin({ { 0, 0, 0 }, { 1, 5, 0 }, { 2, 0, 0 } }, .1).size() == 3); CHECK(Thin({ { 0, 0, 0 }, { 1, 0, 0 } }, .1).size() == 2); CHECK(Thin({ { 0, NAN, 0 }, { 1, NAN, 0 }, { 2, NAN, 0 } }, .1).size() == 2);
    { Pieces& all = mod::all; const size_t had = all.All().size(); CHECK(Copy(s, &all, mod::kinds, flat, "Mine") == 2); CHECK(all.All().size() == had + 5); CHECK(Copy(s, &all, mod::kinds, flat, "Mine") == 0 && all.All().size() == had + 5); int roads = 0; for (const auto& [id, p] : all.All()) if (p.type == "road.asphalt.6") { roads++; CHECK(p.plan == "Mine" && p.more.Number("width") == 6 && p.ends.size() == 2 && all.Get(p.ends[0])->at[1] == 10.5); } CHECK(roads == 2);
      Sheet n = s; n.marks[0].copy = "nobody.knows"; CHECK(Copy(n, &all, mod::kinds, flat, "Mine") == 0); n.marks[0].copy.clear(); CHECK(!n.Copies() && Copy(n, &all, mod::kinds, flat, "Mine") == 0); }
    return Done();
}
