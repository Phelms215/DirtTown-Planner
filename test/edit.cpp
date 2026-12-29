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
