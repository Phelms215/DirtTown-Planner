// Roads and the gravel pad, through the SDK as any mod would do it
#include "check.h"
#include "mod.h"
using namespace plan;
static bool Says(const char* t) { for (const Warning& w : mod::Look()) if (w.text.find(t) != std::string::npos) return true; return false; }
static double Steepest() { double s = 0; for (const auto& [id, l] : mod::all.All()) if (l.ends.size() == 2) s = std::max(s, std::fabs(mod::all.Get(l.ends[0])->at[1] - mod::all.Get(l.ends[1])->at[1]) / Length(l, mod::all)); return s; }
int main() {
    CHECK(mod::Start()); const char* R = "road.asphalt.6";
    // width: its usual one, one the player set, and one changed afterwards
    CHECK(mod::Draw(R, { { 0, 0 }, { 0, 100 } }) >= 10); CHECK(std::fabs(mod::Sum("asphalt_m3") - 100 * 10 * .06) < .01); CHECK(std::fabs(mod::Sum("gravel_m3") - 100 * 10 * .2) < .01); CHECK(mod::Sum("dig_m3") < 1e-6);
    mod::all.Clear(); Table wide; wide.Set("width", 8); mod::Draw(R, { { 0, 0 }, { 0, 100 } }, wide); CHECK(std::fabs(mod::Sum("asphalt_m3") - 100 * 8 * .06) < .01);
    for (const auto& [id, p] : std::map<uint32_t, Piece>(mod::all.All())) if (p.ends.size() == 2) { CHECK(Wide(*mod::kinds.Find(R), p) == 8); mod::all.Edit(id)->more.Set("width", 13); } CHECK(std::fabs(mod::Sum("asphalt_m3") - 100 * 13 * .06) < .01);
    { Piece p = mod::Draft(R); p.more.Set("width", 900); CHECK(Wide(*mod::kinds.Find(R), p) == 24); }      // no wider than its mod allows
    // a wider road reaches things a narrower one passes
    Pen pen = mod::Hand(); Stand(pen, *mod::kinds.Find("site.streetlight"), { 5, 50, 0 }); CHECK(Says("in the road")); for (const auto& [id, p] : std::map<uint32_t, Piece>(mod::all.All())) if (p.ends.size() == 2) mod::all.Edit(id)->more.Set("width", 6); CHECK(!Says("in the road"));
    // over a bank it keeps to its grade, and says what it digs
    mod::all.Clear(); mod::ground = [](double, double z) { return 8 / (1 + std::exp(-(z - 100) / 4)); }; const Course c = mod::Along(R, { { 0, 0 }, { 0, 200 } }); CHECK(!c.off && c.p.size() > 20 && c.say.find("Dig") != std::string::npos);
    Lay(pen, *mod::kinds.Find(R), c); CHECK(Steepest() <= .101); CHECK(mod::Sum("dig_m3") > 10 && mod::Sum("fill_m3") > 10); CHECK(!Says("too steep"));
    // moved off the bank it is level again. Brought back, graded again. What was raised stays raised
    auto Ids = [] { std::vector<uint32_t> v; for (const auto& [id, p] : mod::all.All()) v.push_back(id); return v; };
    mod::ground = [](double x, double z) { return x > 500 ? 0 : 8 / (1 + std::exp(-(z - 100) / 4)); }; Shift(pen, Ids(), 1000, 0, 0); for (const auto& [id, p] : mod::all.All()) if (p.ends.empty()) CHECK(std::fabs(p.at[1]) < .35);
    Shift(pen, Ids(), -1000, 0, 0); CHECK(Steepest() <= .101); Shift(pen, Ids(), 1000, 0, 0); Sink(pen, Ids(), 1); Shift(pen, Ids(), 0, 40, 0); for (const auto& [id, p] : mod::all.All()) if (p.ends.empty()) CHECK(p.at[1] > .6 && p.at[1] < 1.4);
    // joining: at an end, and somewhere along
    mod::all.Clear(); mod::ground = [](double, double) { return 0.; }; mod::Draw(R, { { 0, 0 }, { 0, 100 } }); mod::Draw(R, { { 0, 52.5 }, { 60, 52.5 } }); CHECK(!Says("no junction")); mod::Draw("road.gravel.5", { { -30, 20 }, { 30, 22 } }); CHECK(Says("no junction"));
    // taken away, a road leaves nothing behind, and what branches off it stays. Undo brings all of it back
    { Pieces& all = mod::all; std::vector<uint32_t> lines; for (const auto& [id, p] : all.All()) if (p.type == R) lines.push_back(id); const std::string was = all.Save(); History h; h.Begin(all); for (uint32_t id : lines) all.Remove(id); h.End(all); std::set<uint32_t> used; size_t points = 0; for (const auto& [id, p] : all.All()) { used.insert(p.ends.begin(), p.ends.end()); points += p.type == POINT; } CHECK(points > 0 && points == used.size()); CHECK(h.Undo(all) && all.Save() == was); }
    // the pad
    mod::all.Clear(); mod::ground = [](double x, double) { return x * .1; }; StandPad(pen, *mod::kinds.Find("site.gravel"), Fill(*mod::kinds.Find("site.gravel"), { 0, 0 }, { 6, 6 }, mod::all, .1)); CHECK(mod::all.All().size() == 9 && std::fabs(mod::Sum("gravel_m3") - 9 * 1.35) < .01 && mod::Sum("dig_m3") > 1 && mod::Sum("fill_m3") > 1);
    return Done();
}
