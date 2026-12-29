// Roads, pipes and drains that are moved or pasted onto other ground
#include "check.h"
#include "../src/plan/edit.h"
#include "../src/plan/file.h"
#include <cmath>
using namespace plan;
static size_t Count(const Pieces& all, const char* type) { size_t n = 0; for (const auto& [i, p] : all.All()) n += p.type == type; return n; }
static std::vector<uint32_t> Ids(const Pieces& all, const char* type = "") { std::vector<uint32_t> v; for (const auto& [i, p] : all.All()) if (p.type.rfind(type, 0) == 0) v.push_back(i); return v; }
int main() {
    std::string text, why; ReadFile("mod/planner.planner.toml", &text); Catalog c; CHECK(c.Read(text, "planner", nullptr));
    auto K = [&](const char* t) -> const Thing& { const Thing* k = c.Find(t); if (!k) { printf("no kind %s\n", t); exit(1); } return *k; };
    const Ground flat = [](double, double) { return 0.; }, hills = [](double x, double z) { return 4 * std::sin(x / 25) + 3 * std::cos(z / 18); }, bank = [](double, double z) { return z > 10 ? 0. : z < 4 ? 8. : (10 - z) / 6 * 8; };
    // what must be true on any ground: pipes under it and joined at one height, drains downhill, roads no steeper than they may be
    auto Right = [&](const Pieces& all, const Ground& g, const char* what) {
        bool ok = true; auto no = [&](const char* s, double v, const Piece& q) { ok = false; printf("  %s: %s %s %.2f at %.0f %.0f\n", what, q.type.c_str(), s, v, all.Get(q.ends[0])->at[0], all.Get(q.ends[0])->at[2]); };
        for (const auto& [i, q] : all.All()) if (q.ends.size() == 2) {
            const Thing& t = K(q.type.c_str()); const Piece &a = *all.Get(q.ends[0]), &b = *all.Get(q.ends[1]); const double m = Length(q, all);
            if (t.shape == Shape::road) { if (std::fabs(a.at[1] - b.at[1]) / m > t.grade + .005) no("is too steep", std::fabs(a.at[1] - b.at[1]) / m, q); continue; }
            if (t.depth <= 0) continue;
            const double y0 = LineEnd(all, t, q, 0), y1 = LineEnd(all, t, q, 1); if (a.type == POINT && std::fabs(y0 - a.at[1]) > .01) no("misses its point by", y0 - a.at[1], q); if (b.type == POINT && std::fabs(y1 - b.at[1]) > .01) no("misses its point by", y1 - b.at[1], q);
            if (t.fall > 0 && y0 - y1 < t.fall * m * .98 - .002) no("does not fall", y0 - y1, q);
            if (t.fall <= 0) for (int k = 0; k <= 20; k++) { const double s = k / 20., off = y0 + (y1 - y0) * s - g(a.at[0] + (b.at[0] - a.at[0]) * s, a.at[2] + (b.at[2] - a.at[2]) * s) + t.depth; if (std::fabs(off) > .45) { no("is off its depth by", off, q); break; } }
        }
        return ok;
    };
    ReadFile("mod/blueprints/Street with four houses.toml", &text);
    for (float turn : { 0.f, .7f, 1.57f, 3.14f }) for (const Ground* g : { &hills, &bank }) {
        Pieces all; Pen p{ all, c, *g, "" }; std::vector<uint32_t> out; CHECK(all.Paste(text, 3, NAN, 7, turn, "", &out, &why)); out = Rest(p, out); CHECK(Right(all, *g, "the street on a hill")); CHECK(out.size() == all.All().size() || Count(all, POINT) + out.size() >= all.All().size());
        for (const Warning& w : Check(c, all, *g)) if (w.text.find("too flat") != std::string::npos || w.text.find("hits") != std::string::npos || w.text.find("too steep") != std::string::npos || (w.text.find("above the ground") != std::string::npos && w.text.find("Sewer") == std::string::npos)) { printf("  %s\n", w.text.c_str()); CHECK(false); }
        out = Shift(p, Ids(all), 40, -30, .3f); CHECK(Right(all, *g, "moved over the hill"));
    }
    {   // on flat ground nothing changes but the numbers, and there and back it is what it was
        Pieces all; Pen p{ all, c, flat, "" }; std::vector<uint32_t> out; all.Paste(text, 0, NAN, 0, 0, "", &out, &why); const size_t n = all.All().size(); out = Rest(p, out); CHECK(all.All().size() == n && out.size() == n); const std::map<uint32_t, Piece> was = all.All(); Shift(p, out, 30, 20, 0); Shift(p, out, -30, -20, 0);
        CHECK(all.All().size() == was.size()); for (const auto& [i, q] : all.All()) { const Piece& w = was.at(i); CHECK(w.ends == q.ends && w.yaw == q.yaw && std::fabs(w.at[0] - q.at[0]) + std::fabs(w.at[1] - q.at[1]) + std::fabs(w.at[2] - q.at[2]) < 1e-6); }
        const Ground valley = [](double x, double z) { return x > 150 ? hypot(x - 300, z) / 9 : 0.; }; Pen q{ all, c, valley, "" }; const size_t mains = Count(all, "water.main"); out = Shift(q, out, 300, 0, 0); CHECK(Right(all, valley, "in the valley") && Count(all, "water.main") > mains + 2);
        std::vector<uint32_t> sel = Shift(q, out, -300, 0, 0); CHECK(Right(all, valley, "back on the flat") && Count(all, "water.main") == mains && Count(all, "gas.main") == 1 && all.All().size() == n); for (uint32_t i : sel) CHECK(all.Get(i));
        for (const auto& [i, r] : all.All()) if (r.type == POINT && r.layer == "roads") CHECK(std::fabs(r.at[1]) < .02);
    }
    {   // a drain that looks uphill is turned round, unless it runs into one that stays
        const Ground up = [](double x, double) { return x > 500 ? (x - 500) * .08 : 0.; }; Pieces all; Pen p{ all, c, up, "" }; const Thing& s = K("sewer.main"); StandRow(p, K("sewer.manhole"), Row(K("sewer.manhole"), { 0, 0 }, { 140, 0 }, 0, all, .6), nullptr);
        Shift(p, Ids(all), 550, 0, 0); CHECK(Right(all, up, "turned round")); for (const auto& [i, q] : all.All()) if (q.type == s.type) for (int e = 0; e < 2; e++) { const Piece& a = *all.Get(q.ends[(size_t)e]); CHECK(up(a.at[0], 0) - LineEnd(all, s, q, e) < s.depth + .3); }
        Pieces two; Pen q{ two, c, hills, "" }; Lay(q, s, Pipe(s, { { 0, 0 }, { 0, 60 } }, two, hills, 2)); const std::vector<uint32_t> main = Ids(two, "sewer.main"); const uint32_t start = two.Add([&] { Piece m; m.type = POINT; m.layer = s.layer; m.at[0] = 40; m.at[1] = hills(40, 10) - s.depth; m.at[2] = 10; return m; }());
        const std::map<uint32_t, Piece> before = two.All(); const Course side = Pipe(s, { { 40, 10 }, { 0, 30 } }, two, hills, 2); CHECK(Lay(q, s, side) > 0); Shift(q, { start }, 15, 12, 0); for (uint32_t i : main) if (const Piece* w = two.Get(i)) CHECK(LineEnd(two, s, *w, 0) == LineEnd(two, s, before.at(i), 0));
    }
    {   // what lies deeper on purpose stays deeper, a road that was raised stays raised, and what is built is left alone
        Pieces all; Pen p{ all, c, flat, "" }; const Thing &m = K("water.main"), &r = K("road.gravel.5"); Lay(p, m, Pipe(m, { { 0, 0 }, { 30, 0 }, { 60, 0 }, { 90, 0 } }, all, flat, 2)); Lay(p, r, Road(r, { { 0, 20 }, { 90, 20 } }, all, flat)); const std::vector<uint32_t> mains = Ids(all, "water.main"); CHECK(mains.size() == 3); Sink(p, { mains[1] }, -.8); Sink(p, Ids(all, "road."), .5);
        Pen q{ all, c, hills, "" }; std::vector<uint32_t> all_ = Ids(all); { std::map<uint32_t, double> rose; for (uint32_t i : all_) if (Piece* w = all.Edit(i)) { if (w->ends.empty()) { rose[i] = hills(w->at[0], w->at[2]); w->at[1] += rose[i]; } } for (uint32_t i : all_) if (Piece* w = all.Edit(i); w->ends.size() == 2 && w->more.Find("y")) { std::vector<double> y = w->more.Numbers("y"); w->more.Set("y", Array{ y[0] + rose[w->ends[0]], y[1] + rose[w->ends[1]] }); } Fit(q, all_, rose); }
        double deepest = 0, high = 0; int n = 0; for (const auto& [i, w] : all.All()) if (w.type == POINT) { const double off = w.at[1] - hills(w.at[0], w.at[2]); if (w.layer == "roads") { high += off; n++; } else deepest = std::min(deepest, off); } CHECK(std::fabs(deepest + 2) < .02 && std::fabs(high / n - .5) < .25);
        Pieces b; Pen o{ b, c, hills, "" }; Lay(o, m, Pipe(m, { { 0, 0 }, { 60, 0 } }, b, flat, 2)); const uint32_t line = Ids(b, "water.main")[0]; b.Turn(line, State::built); Shift(o, { line }, 0, 9, 0); CHECK(Count(b, "water.main") == 1);
    }
    {   // undo takes a paste on a hill back in one go
        Pieces all; Pen p{ all, c, hills, "" }; History h; Stand(p, K("power.pole"), { 90, 90, 0 }); const std::string was = all.Save(); std::vector<uint32_t> out; h.Begin(all); all.Paste(text, 0, NAN, 0, 0, "", &out, &why); Rest(p, out); h.End(all); const std::string now = all.Save(); CHECK(h.Undo(all) && Ids(all).size() == 1); CHECK(h.Redo(all) && all.Save() == now); (void)was;
    }
    return Done();
}
