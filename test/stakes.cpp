// The game's grade sticks along what is planned: where they go, what the game makes of them, and which are Planner's own
#include "../src/plan/survey.h"
#include "check.h"
#include "mod.h"
#include <random>
using namespace plan;
static const Rules R; static const Wish W;
static Track Line(const std::vector<Point>& p, bool loop = false) { Track t; t.p = p; t.loop = loop; return t; }
template <class F> static Track Draw(double m, double step, F f) { Track t; for (double s = 0; s < m + 1e-9; s += step) t.p.push_back(f(s)); return t; }
static size_t Count(const Sticks& l) { size_t n = 0; for (const auto& s : l.sets) n += s.size(); return n; }
// The most the game's surface is off the plan along the road, when a machine keeps to the color of the nearest stick, as the game does
static double Off(const Track& t, const Sticks& l) {
    std::vector<std::vector<Point>> sets; for (const auto& s : l.sets) { sets.emplace_back(); for (int k : Order(s)) sets.back().push_back(s[(size_t)k]); }
    double worst = 0; for (size_t i = 0; i + 1 < t.p.size(); i++) for (double q = 0; q <= 1; q += .1) {
        const Point &a = t.p[i], &b = t.p[i + 1]; const double x = a.x + (b.x - a.x) * q, y = a.y + (b.y - a.y) * q, z = a.z + (b.z - a.z) * q; double least = 1e9; const std::vector<Point>* on = nullptr;
        for (const auto& s : sets) for (const Point& p : s) if (const double d = std::hypot(p.x - x, p.z - z); d < least) { least = d; on = &s; }
        if (!on) return 1e9;
        worst = std::max(worst, std::fabs(Level(*on, R.soft, x, z) - y));
    } return worst;
}
static bool Apart(const Sticks& l, const std::vector<Point>& taken = {}) { std::vector<Point> v = taken; for (const auto& s : l.sets) { if (s.size() > 256) return false; v.insert(v.end(), s.begin(), s.end()); } for (size_t i = 0; i < v.size(); i++) for (size_t k = i + 1; k < v.size(); k++) if (std::hypot(v[i].x - v[k].x, v[i].z - v[k].z) < .5) return false; return true; }
static void Try(const char* name, const Track& t, size_t sets, double most = .05) {
    const Sticks l = Lay({ t }, R, W, {}); const double off = Off(t, l); printf("%-22s %zu sticks in %zu colors, %.3f m off in height, %.2f m to the side %s\n", name, Count(l), l.sets.size(), std::max(off, l.up), l.side, l.why.c_str());
    CHECK(l.why.empty() && l.sets.size() == sets && off < most && l.side < .3 && Apart(l)); for (const auto& s : l.sets) CHECK(Runs(s));
}
static uint32_t next_id = 1;
static void Set(std::vector<Color>& map, Book& book, const Job& j, int color, const std::vector<Point>& s) { map[(size_t)color].road = j.road; for (const Point& p : s) { const Mine m{ color, next_id++, (float)p.x, (float)p.z, (float)p.y }; map[(size_t)color].sticks.push_back({ m.id, m.x, m.z, m.mark }); book.Put(j, m); } }
static void Take(std::vector<Color>& map, const std::vector<Mine>& v) { for (const Mine& m : v) std::erase_if(map[(size_t)m.color].sticks, [&](const Stick& s) { return s.id == m.id; }); }
int main() {
    CHECK(mod::Start()); std::string why; Pieces& all = mod::all;
    // ---- one road
    { const Track t = Line({ { 0, 5, 0 }, { 200, 11, 0 } }); const Sticks l = Lay({ t }, R, W, {}); CHECK(Count(l) == 9); Try("straight, 3 percent", t, 1); }
    Try("curve of 30 m", Draw(140, 5, [](double s) { return Point{ 30 * std::cos(s / 30), 3 + s * .05, 30 * std::sin(s / 30) }; }), 1);
    Try("curve of 12 m", Draw(30, 2, [](double s) { return Point{ 12 * std::cos(s / 12), 3 + s * .08, 12 * std::sin(s / 12) }; }), 1);
    Try("hill and dip", Draw(300, 5, [](double s) { return Point{ s, 4 * std::sin(s / 40), 0 }; }), 1);
    Try("hill in a curve", Draw(300, 5, [](double s) { return Point{ 80 * std::cos(s / 80), 4 * std::sin(s / 40), 80 * std::sin(s / 80) }; }), 1);
    Try("a sharp break", Line({ { 0, 0, 0 }, { 40, 4, 0 }, { 80, 0, 0 } }), 1);
    Try("a square corner", Line({ { 0, 0, 0 }, { 40, 1, 0 }, { 40, 2, 40 } }), 1);
    Try("very short", Line({ { 0, 1, 0 }, { 2, 1.2, 0 } }), 1); Try("shorter than the gap", Line({ { 0, 1, 0 }, { .3, 1, 0 } }), 1);
    Try("6 km", Draw(6000, 5, [](double s) { return Point{ s, 5 * std::sin(s / 150), 60 * std::sin(s / 200) }; }), 2);
    Try("hairpin, 10 m apart", Draw(231.4, 5, [](double s) { if (s < 100) return Point{ s, s * .05, 0 }; const double a = (s - 100) / 10; return a < 3.14159 ? Point{ 100 + 10 * std::sin(a), s * .05, 10 - 10 * std::cos(a) } : Point{ 100 - (s - 131.4), s * .05, 20 }; }), Lay({ Draw(231.4, 5, [](double s) { if (s < 100) return Point{ s, s * .05, 0 }; const double a = (s - 100) / 10; return a < 3.14159 ? Point{ 100 + 10 * std::sin(a), s * .05, 10 - 10 * std::cos(a) } : Point{ 100 - (s - 131.4), s * .05, 20 }; }) }, R, W, {}).sets.size());
    { Track t = Draw(2 * 3.14159265 * 20, 2 * 3.14159265 * 20 / 24, [](double s) { return Point{ 20 * std::cos(s / 20), 2 + std::sin(s / 20), 20 * std::sin(s / 20) }; }); t.loop = true; Try("roundabout", t, 2); }
    CHECK(!Lay({}, R, W, {}).why.empty() && !Lay({ Line({ { 0, 0, 0 }, { NAN, 0, 5 } }) }, R, W, {}).why.empty() && !Lay({ Line({ { 0, NAN, 0 }, { 5, 0, 5 } }) }, R, W, {}).why.empty() && !Lay({ Line({ { 0, 0, 0 }, { 1e6, 0, 5 } }) }, R, W, {}).why.empty());
    // ---- a trench along a pipe: so deep under the ground as it was, also where it is dug already and the dirt lies beside it
    { const Ground g = [](double x, double z) { return x * .02 + .03 * std::sin(x * 2) + (std::fabs(z) < .5 && x > 20 ? -1. : z > 2 && z < 6 && x > 20 ? .9 : 0.); };
      const std::vector<Point> d = Ditch({ { 0, 0, 0 }, { 40, 0, 0 }, { 40, 0, 0 }, { 60, 0, 0 } }, .6, g); CHECK(d.size() == 61 && d.front().x == 0 && d.back().x == 60); for (const Point& p : d) CHECK(std::fabs(p.y - (p.x * .02 - .6)) < .06);
      Track t; t.p = d; const Sticks l = Lay({ t }, R, { .1, .06, 25 }, {}); CHECK(l.why.empty() && l.sets.size() == 1 && l.sets[0].size() <= 8); CHECK(Ditch({ { 0, 0, 0 } }, .6, g).empty() && std::isfinite(Ditch({ { 0, 1, 0 }, { 9, 2, 0 } }, .6, [](double, double) { return (double)NAN; })[4].y)); }
    // ---- made-up winding roads: the order is right, or it is split until it is
    { std::mt19937 r(3); auto U = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(r); }; double worst = 0; int done = 0, no = 0; for (int i = 0; i < 300; i++) { Track t; double x = 0, y = 0, z = 0, a = 0, turn = 0, up = 0; const int n = 5 + (int)(r() % 150); for (int k = 0; k < n; k++) { t.p.push_back({ x, y, z }); if (k % 10 == 0) { turn = U(-.15, .15); } up = std::clamp(up + U(-.02, .02), -.1, .1); a = std::clamp(a + turn, -1.2, 1.2); x += 5 * std::cos(a); z += 5 * std::sin(a); y += 5 * up; } const Sticks l = Lay({ t }, R, W, {}); if (!l.why.empty()) { no++; continue; } done++; worst = std::max(worst, Off(t, l)); CHECK(Apart(l)); CHECK(std::fabs(l.up - Off(t, l)) < .02); } printf("winding roads: %d laid, %d refused, %.3f m off at most\n", done, no, worst); CHECK(done == 300 && worst < .06); }
    // ---- roads as the player draws them: a crossing goes straight on, and a side road is a line of its own
    { const Thing& t = *mod::kinds.Find("road.gravel.5"); mod::ground = [](double x, double) { return x * .03; }; Pen p = mod::Hand(); const Course main_ = mod::Along("road.gravel.5", { { 0, 0 }, { 120, 0 } }); CHECK(Lay(p, t, main_) > 5); const Course side = mod::Along("road.gravel.5", { { 60, 0 }, { 60, 50 } }); CHECK(Lay(p, t, side) > 3);
      std::vector<uint32_t> lines; for (const auto& [id, q] : all.All()) if (q.ends.size() == 2) lines.push_back(id);
      const std::vector<Track> v = TracksOf(p, lines); CHECK(v.size() == 2); const std::vector<Track> one = TracksOf(p, { lines[0] }); CHECK(one.size() == 1 && one[0].ids.size() > 15 && std::fabs(one[0].p.front().x - one[0].p.back().x) > 119);
      const Sticks l = Lay(v, R, W, {}); CHECK(l.why.empty() && l.sets.size() == 2 && Apart(l)); for (const Track& q : v) CHECK(Off(q, l) < .2); CHECK(TracksOf(p, {}).empty()); CHECK(TracksOf(p, { lines[0], lines[1] }).size() >= 1); all.Clear(); mod::ground = [](double, double) { return 0.; }; }
    // ---- the player's own sticks are near it, or in its way
    { const Track t = Line({ { 0, 0, 0 }, { 100, 5, 0 } }); std::vector<Point> theirs{ { 0, 9, .2 }, { 25, 9, 0 }, { 60, 9, 4 } }; const Sticks l = Lay({ t }, R, W, theirs); CHECK(l.why.empty() && Apart(l, theirs)); double near_ = 1e9; for (const Point& q : l.sets[0]) near_ = std::min(near_, std::hypot(q.x - 60, q.z)); CHECK(near_ < 5);
      std::vector<Point> wall; for (double x = -1; x < 6; x += .5) wall.push_back({ x, 0, 0 }); CHECK(Lay({ t }, R, W, wall).why.find("in its way") != std::string::npos); }
    // ---- a building
    { Table s; s.Set("width", 12.).Set("length", 20.); Pen p = mod::Hand(s); const uint32_t a = Stand(p, *mod::kinds.Find("building.foundation"), { 50, 60, .5f }); CHECK(a); const std::vector<Slab> v = Slabs(p, { a }); CHECK(v.size() == 1 && v[0].w == 12 && v[0].l == 20 && std::fabs(v[0].y - all.Get(a)->at[1]) < 1e-9);
      const Sticks l = Rim(v, 1, R, {}); CHECK(l.why.empty() && l.sets.size() == 1 && l.sets[0].size() >= 4 && Apart(l)); double far_ = 0; for (const Point& q : l.sets[0]) { CHECK(q.y == v[0].y); far_ = std::max(far_, std::hypot(q.x - 50, q.z - 60)); } CHECK(std::fabs(far_ - std::hypot(7, 11)) < 1e-6);
      Slab two = v[0]; two.x += 15; CHECK(Rim({ v[0], two }, 1, R, {}).sets.size() == 1); two.y += 1; CHECK(Rim({ v[0], two }, 1, R, {}).sets.size() == 2); CHECK(!Rim({}, 1, R, {}).why.empty());
      const Sticks big = Rim({ { 0, 0, 0, 200, 300, 2 } }, 1, R, {}); CHECK(big.why.empty() && big.sets[0].size() < 120 && Apart(big)); const Sticks beside = Rim(v, 1, R, { l.sets[0][0] }); CHECK(beside.why.empty() && Apart(beside, { l.sets[0][0] })); all.Clear(); }
    CHECK(Corners({ { 0, 1, 0 }, { 10, 1, 0 }, { 10, 2, 10 } }, R, {}).sets.size() == 1 && !Corners({ { 0, 1, 0 }, { 10, 1, 0 }, { 20, 1, 0 } }, R, {}).why.empty() && !Corners({ { 0, 1, 0 }, { 10, 1, 0 } }, R, {}).why.empty());
    // ---- set, moved by the player, set again, pulled
    std::vector<Color> map(8); map[0].sticks = { { 1, 300, 300, 5 } }; map[7].sticks = { { 4, 310, 300, 5 } }; Book book; Job j; j.name = "Gravel road"; j.ids = { 4, 5, 6 }; const Sticks l = Lay({ Line({ { 0, 5, 0 }, { 100, 8, 0 } }) }, R, W, {});
    CHECK((Empty(map, {}, 6) == std::vector<int>{ 5, 4, 3, 2, 1, 6 })); Set(map, book, j, 5, l.sets[0]); const int n = (int)l.sets[0].size(); CHECK(Standing(book.All()[0], map) == n && book.For({ 6, 99 }).size() == 1 && book.For({ 7 }).empty());
    CHECK((int)Pulled(book.For({ 4 }), map).size() == n && Empty(map, Pulled(book.For({ 4 }), map), 6)[0] == 5); CHECK(Staying(map, Pulled(book.For({ 4 }), map)).size() == 2);
    map[5].sticks[1].mark += .02f; map[5].sticks[2].x += .1f; map[5].sticks.erase(map[5].sticks.begin()); const std::vector<Mine> ours = Pulled(book.For({ 4 }), map); CHECK((int)ours.size() == n - 3);      // raised, moved and pulled by the player: no longer ours
    CHECK(Empty(map, ours, 6)[0] == 4); Take(map, ours); CHECK(map[5].sticks.size() == 2 && map[0].sticks.size() == 1); Set(map, book, j, 4, l.sets[0]); CHECK((int)Pulled(book.For({ 4 }), map).size() == n);
    // ---- kept in the plan's file, which an older Planner still reads, as this one reads an old file
    { const std::string text = all.Save() + book.Save(); Pieces q; CHECK(q.Load(text, &why)); Book b; b.Load(text); CHECK(b.Save() == book.Save() && (int)Pulled(b.For({ 4 }), map).size() == n); b.Load(all.Save()); CHECK(b.All().empty() && b.Save().empty()); b.Load("format = 1\n[[stakes]]\nname = \"x\"\ncolor = [1, 2]\nid = [1]\n[[stakes]]\ncolor = [99]\nid = [1]\nx = [0]\nz = [0]\ny = [0]\n"); CHECK(b.All().empty()); }
    // ---- pulled, and then back to the save from before that: they stand again and are still known. Once the game is saved without them they are forgotten
    { const std::vector<Color> saved = map; Take(map, Pulled(book.For({ 4 }), map)); CHECK(Pulled(book.For({ 4 }), map).empty()); CHECK((int)Pulled(book.For({ 4 }), saved).size() == n); book.Saved(map); CHECK(book.All().empty()); CHECK(map[0].sticks.size() == 1 && map[7].sticks.size() == 1); }
    { Job k; k.key = "my.trench"; k.name = "Trench"; Set(map, book, k, 3, l.sets[0]); CHECK(book.Called("my.trench").size() == 1 && book.Called("").empty() && book.For({}).empty() && book.For({ 4 }).empty()); }
    return Done();
}
