#include "check.h"
#include "../src/plan/edit.h"
#include "../src/plan/file.h"
#include <cmath>
#include <filesystem>
using namespace plan;
static size_t Count(const Pieces& all, const char* type) { size_t n = 0; for (const auto& [i, p] : all.All()) n += p.type == type; return n; }
static bool Near(double a, double b) { return std::fabs(a - b) < 1e-6; }
int main() {
    std::string text, why; ReadFile("mod/planner.planner.toml", &text); Catalog c; CHECK(c.Read(text, "planner", nullptr));
    auto K = [&](const char* t) -> const Thing& { const Thing* k = c.Find(t); if (!k) { printf("no kind %s\n", t); exit(1); } return *k; };
    const Ground slope = [](double x, double) { return .1 * x; }, flat = [](double, double) { return 0.; };
    {   // a row of poles with its line, undone and done again
        Pieces all; Pen p{ all, c, slope, "Drawing 1" }; History h; h.Begin(all); CHECK(StandRow(p, K("power.pole"), Row(K("power.pole"), { 0, 0 }, { 0, 180 }, 0, all, .6), &why) == 5); CHECK(h.End(all));
        CHECK(Count(all, "power.pole") == 5 && Count(all, "power.line") == 4); const std::string was = all.Save();
        h.Begin(all); CHECK(!h.End(all) && h.Undos() == 1);
        CHECK(h.Undo(all) && all.All().empty() && h.Redo(all) && all.Save() == was && !h.Redo(all));
        // one was built since: undo leaves that one and its state alone
        const uint32_t first = all.All().begin()->first; all.Turn(first, State::built); h.Undo(all); CHECK(all.All().size() == 1 && all.Get(first)->state == State::built);
    }
    {   // rubbing out a pole takes its wires, and undo brings all of it back
        Pieces all; Pen p{ all, c, flat, "" }; History h; StandRow(p, K("power.pole"), Row(K("power.pole"), { 0, 0 }, { 0, 90 }, 0, all, .6), nullptr); const std::string was = all.Save();
        h.Begin(all); all.Remove(2); h.End(all); CHECK(all.All().size() == 2); h.Undo(all); CHECK(all.Save() == was);
    }
    {   // too far, twice the same, and on itself
        Pieces all; Pen p{ all, c, flat, "" }; const uint32_t a = Stand(p, K("power.pole"), { 0, 0, 0 }), b = Stand(p, K("power.pole"), { 0, 80, 0 }), d = Stand(p, K("power.pole"), { 0, 40, 0 });
        CHECK(!String(p, K("power.line"), a, b, &why) && why == "That is 80 m. The most is 75 m"); CHECK(String(p, K("power.line"), a, d, &why)); CHECK(!String(p, K("power.line"), d, a, &why)); CHECK(!String(p, K("power.line"), a, a, &why)); CHECK(Stand(p, K("power.pole"), { 0, .05, 0 }) == a);
    }
    {   // a house pipe joins the main halfway, as deep as the main lies there
        Pieces all; Pen p{ all, c, slope, "" }; const Thing &m = K("water.main"), &s = K("water.service"); CHECK(Lay(p, m, Pipe(m, { { 0, 0 }, { 100, 0 } }, all, slope, 2)) == 1);
        const uint32_t house = Stand(p, K("building.house"), { 50, 30, 0 }); const Course g = Pipe(s, { { 50, .8 }, { 50, 29 } }, all, slope, 2); CHECK(g.first_line && g.last == house && Near(g.p[0].z, 0) && Near(g.p[0].y, 5 - 1.2));
        CHECK(Lay(p, s, g) == 1 && Count(all, "water.main") == 2 && Count(all, POINT) == 3); const Ground& gr = slope; for (const Warning& w : Check(c, all, gr)) { printf("  %s\n", w.text.c_str()); CHECK(false); }
        double m2 = 0; for (const auto& [i, q] : all.All()) if (q.type == "water.main") m2 += Length(q, all); CHECK(Near(m2, 100));
    }
    {   // manholes with their sewer: it falls all the way on level ground
        Pieces all; Pen p{ all, c, flat, "" }; CHECK(StandRow(p, K("sewer.manhole"), Row(K("sewer.manhole"), { 0, 0 }, { 0, 270 }, 0, all, .6), nullptr) == 4); double last = 0;
        for (const auto& [i, q] : all.All()) if (q.type == "sewer.main") { const auto y = q.more.Numbers("y"); CHECK(y.size() == 2 && y[1] < y[0] - .4 && (last == 0 || Near(y[0], last))); last = y[1]; }
        CHECK(Near(last, -2 - 270 * .005)); CHECK(Check(c, all, flat).empty());
        Piece* e = nullptr; for (const auto& [i, q] : all.All()) if (q.type == "sewer.main") e = all.Edit(i); e->more.Set("y", Array{ -2., -2. }); bool said = false; for (const Warning& w : Check(c, all, flat)) said |= w.text.find("too flat") != std::string::npos; CHECK(said);
    }
    {   // moving and turning: heights follow the ground, lines follow their ends, and things on the grid stay on it
        Pieces all; Pen p{ all, c, slope, "" }; const uint32_t a = Stand(p, K("power.pole"), { 0, 0, 0 }), b = Stand(p, K("power.pole"), { 40, 0, 0 }); String(p, K("power.line"), a, b, nullptr);
        CHECK(Near(TurnStep(p, { a, b }), .26179939f)); const double had = all.Get(b)->at[1]; Shift(p, { a, b }, 10, 5, 0); CHECK(Near(all.Get(b)->at[0], 50) && Near(all.Get(b)->at[2], 5) && Near(all.Get(b)->at[1], had + 1));
        Shift(p, { a, b }, 0, 0, 1.57079633f); CHECK(std::fabs(all.Get(a)->at[0] - 30) < 1e-4 && std::fabs(std::fabs(all.Get(a)->at[2] - 5) - 20) < 1e-4);
        const uint32_t pad = Stand(p, K("concrete.slab.pad"), Snap(K("concrete.slab.pad"), 70, 70, 0, all, .6)); CHECK(TurnStep(p, { pad }) > 1.5); Shift(p, { pad }, 1.25, 0, TurnStep(p, { pad })); CHECK(Near(std::fmod(all.Get(pad)->at[0] * 4, 1), 0) || Near(std::fmod(all.Get(pad)->at[0] * 4, 1), .5));
        const Thing& m = K("water.main"); Lay(p, m, Pipe(m, { { 0, 90 }, { 50, 90 } }, all, slope, 2)); std::vector<uint32_t> pts; for (const auto& [i, q] : all.All()) if (q.type == "water.main") pts.push_back(i); Shift(p, pts, 100, 0, 0);
        for (const auto& [i, q] : all.All()) if (q.type == "water.main") CHECK(Near(q.more.Numbers("y")[0], 10 - 1.2));
    }
    {   // raising and lowering: what joins comes along, a wire stays on its poles
        Pieces all; Pen p{ all, c, flat, "" }; const Thing &m = K("water.main"), &gas = K("gas.main"); Lay(p, m, Pipe(m, { { 0, 0 }, { 50, 0 }, { 50, 50 } }, all, flat, 2)); Lay(p, gas, Pipe(gas, { { 25, -20 }, { 25, 20 } }, all, flat, 2));
        { Pieces a2 = all; Pen p2{ a2, c, flat, "" }; History h; const std::string was2 = a2.Save(); std::vector<uint32_t> one{ a2.All().rbegin()->first }; for (int i = 0; i < 3; i++) { h.Begin(a2); Sink(p2, one, .1); h.End(a2); if (i) h.Merge(); } const std::string now2 = a2.Save(); CHECK(h.Undos() == 1 && now2 != was2 && h.Undo(a2) && a2.Save() == was2 && h.Redo(a2) && a2.Save() == now2); }
        CHECK(Check(c, all, flat).size() == 1); uint32_t g1 = 0, w1 = 0; for (const auto& [i, q] : all.All()) { if (q.type == "gas.main") g1 = i; if (q.type == "water.main" && !w1) w1 = i; }
        Sink(p, { w1 }, -.6); CHECK(Check(c, all, flat).empty()); std::vector<double> ys; for (const auto& [i, q] : all.All()) if (q.type == "water.main") for (double y : q.more.Numbers("y")) ys.push_back(y);
        CHECK(ys.size() == 4 && Near(ys[0], -1.8) && Near(ys[1], -1.8) && Near(ys[2], -1.8) && Near(ys[3], -1.2)); CHECK(Run(p, w1).size() == 2 && Run(p, g1).size() == 1);
        for (int i = 0; i < 20; i++) Sink(p, { g1 }, .1); bool said = false; for (const Warning& w : Check(c, all, flat)) said |= w.text.find("above the ground") != std::string::npos; CHECK(said);
        StandRow(p, K("power.pole"), Row(K("power.pole"), { 100, 0 }, { 100, 90 }, 0, all, .6), nullptr); uint32_t w = 0; for (const auto& [i, q] : all.All()) if (q.type == "power.line") w = i; CHECK(Run(p, w).size() == 5);
        const std::string was = all.Save(); Sink(p, { w }, -1); CHECK(all.Save() == was); const uint32_t pole = all.Get(w)->ends[0]; Sink(p, { pole }, .5); CHECK(Near(all.Get(pole)->at[1], .5));
    }
    {   // a pad is level, on a slope as well: as much to dig as to fill. It stays so when moved, and what is put next to it is as high
        Pieces all; Pen p{ all, c, slope, "" }; const Thing& pad = K("concrete.slab.pad"); CHECK(StandPad(p, pad, Fill(pad, { 0, 0 }, { 9, 6 }, all, .6)) == 12); std::vector<uint32_t> ids; double y = all.All().begin()->second.at[1]; Dirt d;
        for (const auto& [i, q] : all.All()) { ids.push_back(i); CHECK(Near(q.at[1], y)); const Dirt e = Earth(pad, q, all, slope); d.dig += e.dig; d.fill += e.fill; } CHECK(d.dig > 1 && std::fabs(d.dig - d.fill) < 1e-6);
        Shift(p, ids, 20, 3, 1.57079633f); const double y2 = all.All().begin()->second.at[1]; for (const auto& [i, q] : all.All()) CHECK(Near(q.at[1], y2)); CHECK(std::fabs(y2 - y - 2) < 1e-4);
        const Piece near_ = all.All().begin()->second; CHECK(StandPad(p, pad, { { near_.at[0] - 3, near_.at[2], 0 } }) == 1); for (const auto& [i, q] : all.All()) CHECK(Near(q.at[1], y2));
        // copied to flat ground: level and on it. A pipe keeps its depth, a pole its foot
        const Thing& m = K("water.main"); Lay(p, m, Pipe(m, { { 60, 0 }, { 90, 0 } }, all, slope, 2)); uint32_t w = 0; for (const auto& [i, q] : all.All()) if (q.type == "water.main") w = i; Sink(p, { w }, -.3); ids.push_back(w); ids.push_back(Stand(p, K("power.pole"), { 70, 20, 0 }));
        const std::string text2 = Print(p, ids, 0, 0); Pieces there; Pen q2{ there, c, flat, "" }; std::vector<uint32_t> out; CHECK(there.Paste(text2, 5, NAN, 5, 0, "", &out, &why)); Rest(q2, out);
        double pads = 0; for (const auto& [i, q] : there.All()) { CHECK(!q.more.Find("over") && !q.more.Find("under")); if (q.type == pad.type) pads = std::max(pads, std::fabs(q.at[1])); if (q.type == "power.pole") CHECK(Near(q.at[1], 0)); if (q.type == POINT) CHECK(Near(q.at[1], -1.5)); if (q.type == m.type) CHECK(Near(q.more.Numbers("y")[0], -1.5) && Near(q.more.Numbers("y")[1], -1.5)); } CHECK(pads < .2);
        Pieces high; CHECK(high.Paste(text2, 5, 40, 5, 0, "", nullptr, &why)); for (const auto& [i, q] : high.All()) CHECK(!q.more.Find("over") && !q.more.Find("under"));
    }
    {   // what stands on a pad stands on the pad, on a slope as well: placed, moved, raised and pasted
        Pieces all; Pen p{ all, c, slope, "" }; const Thing &gr = K("site.gravel"), &tr = K("station.transformer"), &pad = K("concrete.slab.pad"); StandPad(p, gr, Fill(gr, { 0, 0 }, { 24, 24 }, all, .1)); const double top = all.All().begin()->second.at[1] + gr.h;
        const uint32_t t1 = Stand(p, tr, { 4, 4, 0 }), t2 = Stand(p, tr, { 20, 20, 0 }); CHECK(Near(all.Get(t1)->at[1], top) && Near(all.Get(t2)->at[1], top)); StandPad(p, pad, { { 10.5, 10.5, 0 } }); uint32_t slab = 0; std::vector<uint32_t> ids, gravel; for (const auto& [i, q] : all.All()) { ids.push_back(i); if (q.type == pad.type) slab = i; if (q.type == gr.type) gravel.push_back(i); } CHECK(Near(all.Get(slab)->at[1], top));
        Sink(p, gravel, .4); CHECK(Near(all.Get(t1)->at[1], top + .4) && Near(all.Get(slab)->at[1], top + .4) && Near(all.Get(gravel[0])->at[1] + gr.h, top + .4)); Sink(p, gravel, -.4);
        Shift(p, ids, 30, 0, 1.57079633f); const double now = all.Get(gravel[0])->at[1] + gr.h; CHECK(std::fabs(now - top - 3) < .01 && Near(all.Get(t1)->at[1], now) && Near(all.Get(t2)->at[1], now) && Near(all.Get(slab)->at[1], now));
        const std::string text2 = Print(p, ids, 40, 10); std::vector<uint32_t> out; all.Clear(); CHECK(all.Paste(text2, 200, NAN, 0, .5f, "", &out, &why)); Rest(p, out); double g2 = NAN; for (const auto& [i, q] : all.All()) if (q.type == gr.type) g2 = q.at[1] + gr.h; for (const auto& [i, q] : all.All()) if (q.type == tr.type) CHECK(Near(q.at[1], g2));
    }
    {   // what was built goes with the game's save
        Pieces all; Pen p{ all, c, flat, "" }; const uint32_t a = Stand(p, K("power.pole"), { 0, 0, 0 }), b = Stand(p, K("power.pole"), { 40, 0, 0 }); all.Turn(a, State::built); all.Settle(); all.Turn(b, State::built); all.Turn(a, State::damaged);
        Pieces again; CHECK(again.Load(all.Save(), &why)); CHECK(again.Revert() == 2 && again.Get(a)->state == State::built && again.Get(b)->state == State::planned); CHECK(again.Revert() == 0);
        all.Turn(b, State::planned); CHECK(!all.Get(b)->more.Find("was"));
    }
    {   // a blueprint, turned and somewhere else. A wire takes its poles along
        Pieces all; Pen p{ all, c, flat, "" }; const uint32_t a = Stand(p, K("power.pole"), { 10, 10, 0 }), b = Stand(p, K("power.pole"), { 10, 50, 0 }); const uint32_t w = String(p, K("power.line"), a, b, nullptr); all.Turn(a, State::built);
        const std::string bp = all.Copy({ w }, 10, 10); std::vector<uint32_t> out; CHECK(all.Paste(bp, 100, 3, 100, 1.57079633f, "Two", &out, &why) && out.size() == 3); double far_ = 0; for (uint32_t i : out) { const Piece* q = all.Get(i); CHECK(q->plan == "Two" && q->state == State::planned && !q->more.Find("was")); if (q->ends.empty()) { CHECK(Near(q->at[1], 3)); far_ = std::max(far_, std::hypot(q->at[0] - 100, q->at[2] - 100)); } } CHECK(std::fabs(far_ - 40) < 1e-4);
        CHECK(all.Copy({}, 0, 0).empty() && !all.Paste("format = 1\n", 0, 0, 0, 0, "", nullptr, &why));
        for (const char* broken : { "nonsense", "format = 9\n", "format = 1\n[[piece]]\nid = 1\n", "format = 1\n[[piece]]\nid = 1\ntype = \"a\"\nat = [0, 0, 0]\nends = [7, 8]\n", "format = 1\n[[piece]]\nid = 1\ntype = \"a\"\nat = [0, 0, 0]\n[[piece]]\nid = 1\ntype = \"a\"\nat = [0, 0, 0]\n" }) { const size_t had = all.All().size(); why.clear(); CHECK(!all.Paste(broken, 0, 0, 0, 0, "", nullptr, &why) && !why.empty() && all.All().size() == had); }
    }
    {   // files: a broken one falls back to the one before it
        const std::string f = "build-test/plan.toml"; for (const char* t : { "", ".1", ".2", ".3" }) std::filesystem::remove(f + t); std::string got, from; CHECK(SaveSafely(f, "one", &why) && SaveSafely(f, "two", &why) && LoadSafely(f, &got, &from) && got == "two");
        if (FILE* x = fopen(f.c_str(), "wb")) { fputs("half a fi", x); fclose(x); } CHECK(LoadSafely(f, &got, &from) && got == "one" && from == f + ".1");
    }
    return Done();
}
