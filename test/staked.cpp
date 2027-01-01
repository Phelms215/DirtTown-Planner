// "Set the stakes" as the buttons and other mods use it, src/stakes.cpp itself, over a made-up game that takes and refuses sticks as the real one does
#include "table.h"
using namespace plan;
static int Count() { int n = 0; for (const auto& c : game::sticks) n += c.count; return n; }
static void Run_() { for (int i = 0; i < 2000 && stakes::Busy(); i++) stakes::Tick(1); CHECK(!stakes::Busy()); }
static std::vector<uint32_t> Lines() { std::vector<uint32_t> v; for (const auto& [id, p] : host::pieces.All()) if (p.ends.size() == 2) v.push_back(id); return v; }
int main() {
    const PlannerApi* a = PlannerGet(6); CHECK(a && mod::Start(a)); std::string why; using namespace game; Pieces& all = host::pieces;
    sticks[0] = { true, 3, 2, { { 10, 30, 5, 5, 0, 1 }, { 20, 30, 5, 5, 0, 2 } } }; for (int i = 1; i < 8; i++) sticks[i].next = 1;
    // ---- a road: set, set again after it was raised, pulled. The player's own two stay
    mod::Draw("road.gravel.5", { { 0, 0 }, { 120, 0 } }); const std::vector<uint32_t> one{ Lines()[3] }; CHECK(one.size() == 1 && !stakes::Standing(one));
    CHECK(stakes::Set(one, &why)); CHECK(Count() == 2); Run_(); const int n = Count() - 2; CHECK(n >= 5 && sticks[7].count == n && sticks[7].road && stakes::Standing(one) == n && stakes::Standing(Lines()) == n && host::toast == std::to_string(n) + " stakes set: cyan");
    { plan::Pen p = host::Pen(); Sink(p, Lines(), .5); } CHECK(stakes::Set(one, &why)); Run_(); CHECK(Count() == n + 2 && sticks[7].count == n && std::fabs(sticks[7].at[0].mark - .5) < .2 && stakes::Standing(one) == n);
    stakes::Pull(one); Run_(); CHECK(Count() == 2 && sticks[0].count == 2 && host::toast == std::to_string(n) + " stakes pulled"); stakes::Pull(one); CHECK(!stakes::Busy());
    // ---- the player moves one of them: it stays, and the next set goes into another color
    CHECK(stakes::Set(one, &why)); Run_(); sticks[7].at[2].mark += .02f; CHECK(stakes::Standing(one) == n - 1); CHECK(!stakes::Set(one, &why) || why.find("moved") != std::string::npos); Run_(); CHECK(sticks[7].count == 1 || sticks[6].count > 0);
    { const float x = sticks[7].at[0].x, z = sticks[7].at[0].z; for (int i = 0; i < sticks[6].count; i++) CHECK(std::hypot(sticks[6].at[i].x - x, sticks[6].at[i].z - z) >= .5); } stakes::Pull(one); Run_(); CHECK(Count() == 3); PullStick(1, 7, sticks[7].at[0].id);
    // ---- refused halfway: nothing of it stays
    takes = 3; CHECK(stakes::Set(one, &why)); Run_(); CHECK(Count() == 2 && host::toast.find("taken out again") != std::string::npos); takes = 1 << 30;
    // ---- no color free, another's game, a take, a version that is not known, off the map: a sentence, and nothing is touched
    edits = 0; { GradeColor was[8]; std::copy(sticks, sticks + 8, was); for (int i = 1; i < 8; i++) { sticks[i].count = 1; sticks[i].at[0] = { 300.f + i, 300, 1, 1, 0, 1 }; sticks[i].next = 2; } CHECK(!stakes::Set(one, &why) && why.find("All eight colors") == 0); std::copy(was, was + 8, sticks); }
    held = Hold::guest; CHECK(!stakes::Set(one, &why) && why.find("host") != std::string::npos); held = Hold::take; CHECK(!stakes::Set(one, &why)); held = Hold::none; can_stake = false; CHECK(!stakes::Set(one, &why) && why.find("this version") != std::string::npos && !a->CanStake()); can_stake = true; readable = false; CHECK(!stakes::Set(one, &why)); readable = true; CHECK(!stakes::Set({}, &why) && !why.empty());
    { mod::Draw("road.gravel.5", { { 0, 200 }, { 90, 200 } }); const std::vector<uint32_t> r{ Lines().back() }; const int had = Count(); float top = NAN, low = NAN; const auto Mark = [&] { for (const auto& c : sticks) for (int i = 0; i < c.count; i++) if (std::fabs(c.at[i].z - 200) < 1) return c.at[i].mark; return (float)NAN; };
      CHECK(stakes::Set(r, &why)); Run_(); top = Mark(); CHECK(stakes::Set(r, &why, .26)); Run_(); low = Mark(); CHECK(std::fabs(top - low - .26) < .02); stakes::Pull(r); Run_(); CHECK(Count() == had); edits = 0; }
    { mod::Draw("road.gravel.5", { { 450, 100 }, { 560, 100 } }); CHECK(!stakes::Set({ Lines().back() }, &why) && why == "Part of it is off the map"); } CHECK(edits == 0 && Count() == 2 && !stakes::Busy());
    // ---- a building beside it
    { Table s; s.Set("width", 12.).Set("length", 20.); plan::Pen p = mod::Hand(s); const uint32_t f = Stand(p, *mod::kinds.Find("building.foundation"), { 50, 60, 0 }); CHECK(stakes::Set({ f }, &why)); Run_(); CHECK(sticks[7].count >= 4 && !sticks[7].road && Near(sticks[7].at[0].mark, (float)all.Get(f)->at[1])); CHECK(stakes::Lost().empty()); all.Remove(f); CHECK(stakes::Lost().size() == 1); stakes::Pull(stakes::Lost()[0].ids); Run_(); CHECK(Count() == 2 && stakes::Lost().empty()); }
    // ---- another mod's trench, through the table. Two at once, one replaced while it is still on its way
    { const PlanPoint way[] = { { 0, -1.2, 50 }, { 60, -1.5, 50 }, { 60, -2, 90 } }; PlanStakes s{}; s.size = sizeof s; s.key = "my.trench.1"; s.name = "Water main"; s.points = way; s.count = 3; char w[160] = "x"; CHECK(a->CanStake() && a->Stake(&s, w, sizeof w) == 1 && !*w && a->Staked("my.trench.1") < 0);
      PlanStakes t = s; const PlanPoint other[] = { { 0, -1, 120 }, { 40, -1, 120 } }; t.key = "my.trench.2"; t.name = nullptr; t.points = other; t.count = 2; CHECK(a->Stake(&t, w, sizeof w)); CHECK(a->Stake(&s, w, sizeof w)); Run_(); const int first = a->Staked("my.trench.1"), second = a->Staked("my.trench.2"); CHECK(first >= 5 && second >= 2 && Count() == 2 + first + second);
      bool corner = false; for (const auto& c : sticks) for (int i = 0; i < c.count; i++) corner |= std::hypot(c.at[i].x - 60, c.at[i].z - 50) < .11 && std::fabs(c.at[i].mark + 1.5) < .01; CHECK(corner); CHECK(stakes::Lost().size() == 2);
      const std::string text = all.Save() + stakes::book.Save(); stakes::book.Load(text); CHECK(a->Staked("my.trench.1") == first); CHECK(a->Unstake("my.trench.1") == first); Run_(); CHECK(a->Staked("my.trench.1") == 0 && Count() == 2 + second && a->Unstake("nobody") == 0 && a->Staked(nullptr) == 0); a->Unstake("my.trench.2"); Run_(); CHECK(Count() == 2);
      s.count = 0; CHECK(!a->Stake(&s, w, sizeof w) && *w); s.count = 3; s.key = ""; CHECK(!a->Stake(&s, w, sizeof w)); s.key = "k"; s.size = 4; CHECK(!a->Stake(&s, w, sizeof w)); CHECK(!a->Stake(nullptr, nullptr, 0)); s.size = sizeof s; s.kind = PLAN_STAKES_PAD; CHECK(a->Stake(&s, w, sizeof w)); Run_(); CHECK(a->Staked("k") == 3); a->Unstake("k"); Run_(); }
    stakes::Saved(); CHECK(stakes::book.All().empty() && Count() == 2 && sticks[0].at[0].id == 1 && sticks[0].at[1].id == 2);
    return Done();
}
