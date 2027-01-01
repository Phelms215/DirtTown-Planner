#include "stakes.h"
#include "game/game.h"
#include "game/sticks.h"
#include "host.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <memory>

namespace stakes {
using namespace plan;
Book book;
struct Op { enum What { kind, plant, pull, done } what; int run; int color; Mine m; std::shared_ptr<const Job> job; std::string text; };      // text: what the player is told when the run is through
static std::vector<Op> queue; static int runs = 0; static std::vector<Mine> planted; static int planted_in = 0;
static const char* const NAMES[COLORS] = { "red", "blue", "yellow", "green", "black", "purple", "pink", "cyan" };
constexpr double BUDGET = .003;                                   // seconds of a tick. The game works out the whole color again for each stick, and for a long one that takes a moment

bool Can() { return game::CanStake(); }
bool Busy() { return !queue.empty(); }
void Site() { queue.clear(); planted.clear(); }      // host clears the book, and reads the next one
static bool Map(std::vector<Color>* out) {
    static game::GradeColor c; out->assign(COLORS, {}); for (int i = 0; i < COLORS; i++) { if (!game::ReadSticks(host::site, i, &c)) return false; (*out)[(size_t)i].road = c.road; for (int k = 0; k < c.count; k++) (*out)[(size_t)i].sticks.push_back({ c.at[k].id, c.at[k].x, c.at[k].z, c.at[k].mark }); }
    return true;
}
void Saved() { std::vector<Color> map; if (!book.All().empty() && Map(&map)) book.Saved(map); }

struct Want { Job job; Sticks sticks; };
// Checks everything first, so that either all of it is set or nothing is touched
static bool Begin(std::vector<Want> (*lay)(const void*, const Rules&, const std::vector<Point>&), const void* with, const std::vector<const Job*>& before, const std::function<bool(const Job&)>& same, bool tell, std::string* say) {
    std::vector<Color> map; float gap, soft; int hand; const auto No = [&](const char* w) { *say = w; return false; };
    if (!Can()) return No("Setting stakes does not work on this version of the game");
    if (!host::site || !Map(&map) || !game::StickRules(host::site, &gap, &soft, &hand)) return No("The game's grade sticks could not be read on this map");
    switch (game::SticksHeld(host::site)) { case game::Hold::guest: return No("Only the host of this game can set stakes"); case game::Hold::take: return No("Stakes cannot be set while a take is playing"); default: break; }
    std::vector<Op> rest; for (const Op& o : queue) if (o.what != Op::pull && o.job && same(*o.job)) continue; else rest.push_back(o);      // what was still on its way for the same road
    const std::vector<Mine> old = Pulled(before, map); std::vector<Color> then = map; for (const Op& o : rest) { auto& s = then[(size_t)o.m.color].sticks; if (o.what == Op::plant) s.push_back({ 0, o.m.x, o.m.z, o.m.mark }); if (o.what == Op::pull) std::erase_if(s, [&](const Stick& q) { return q.id == o.m.id && Stands(o.m, map); }); }
    std::vector<Mine> leave; for (const Mine& m : old) if (Stands(m, then)) leave.push_back(m);
    Rules r; r.gap = gap; r.soft = soft; std::vector<Want> wants = lay(with, r, Staying(then, leave)); size_t sets = 0, n = 0; double least[2], most[2]; if (!game::Edges(host::site, least, most)) return No("The map could not be read");
    for (const Want& w : wants) { if (!w.sticks.why.empty()) return No(w.sticks.why.c_str()); sets += w.sticks.sets.size(); for (const auto& s : w.sticks.sets) { n += s.size(); for (const Point& p : s) if (!(p.x > least[0] && p.x < most[0] && p.z > least[1] && p.z < most[1]) || !std::isfinite(p.y) || std::fabs(p.y) > 1e5) return No("Part of it is off the map"); } }
    if (!n) return No("There is nothing here to stake");
    const std::vector<int> empty = Empty(then, leave, hand); char b[200];
    if (empty.empty()) return No("All eight colors of grade sticks are in use. Pull one of them out first");
    if (sets > empty.size()) { snprintf(b, sizeof b, "This takes %zu empty colors of grade sticks, and %zu %s empty. Pull some out, or stake a part of it", sets, empty.size(), empty.size() == 1 ? "is" : "are"); return No(b); }
    queue = std::move(rest); const int run = ++runs; for (const Mine& m : leave) queue.push_back({ Op::pull, run, m.color, m, nullptr, "" });
    size_t c = 0; std::string colors; for (const Want& w : wants) { const auto job = std::make_shared<const Job>(w.job); for (const auto& s : w.sticks.sets) { const int color = empty[c++]; colors += (colors.empty() ? "" : ", ") + std::string(NAMES[color]); queue.push_back({ Op::kind, run, color, {}, job, "" }); for (const Point& p : s) queue.push_back({ Op::plant, run, color, { color, 0, (float)p.x, (float)p.z, (float)p.y }, job, "" }); } }
    size_t moved = 0; for (const Job* j : before) for (const Mine& m : j->at) if (!Stands(m, map) && m.color >= 0 && m.color < COLORS) for (const Stick& s : map[(size_t)m.color].sticks) moved += s.id == m.id;
    snprintf(b, sizeof b, "%zu stakes set: %s%s", n, colors.c_str(), moved ? ". Those you had moved stay where they are" : ""); queue.push_back({ Op::done, run, 0, {}, nullptr, tell ? b : "" }); *say = b;
    for (const Want& w : wants) if (w.sticks.up > .05) host::ml->Log(host::MOD, "stakes for %s: the line between them is up to %.2f m off the plan", w.job.name.c_str(), w.sticks.up);
    return true;
}
static std::string NameOf(uint32_t id) { const Piece* p = host::pieces.Get(id); const Thing* t = p ? host::KindOf(*p) : nullptr; return p && !p->more.Text("name").empty() ? p->more.Text("name") : t ? t->title : "Road"; }
static double below = 0;
static std::vector<Want> OnPlan(const void* with, const Rules& r, const std::vector<Point>& there) {
    const std::vector<uint32_t>& picked = *(const std::vector<uint32_t>*)with; const plan::Pen pen = host::Pen(); std::vector<Want> v; std::vector<Point> taken = there;
    std::vector<Track> tracks = TracksOf(pen, picked); for (Track& t : tracks) for (Point& p : t.p) p.y -= below;
    if (!tracks.empty()) { Want w; w.job.name = NameOf(tracks[0].ids[0]); for (const Track& t : tracks) w.job.ids.insert(w.job.ids.end(), t.ids.begin(), t.ids.end()); w.sticks = Lay(tracks, r, {}, taken); for (const auto& s : w.sticks.sets) taken.insert(taken.end(), s.begin(), s.end()); v.push_back(std::move(w)); }
    std::vector<uint32_t> low; double deep = 0; for (uint32_t i : picked) if (const Piece* p = host::pieces.Get(i); p && p->ends.size() == 2) if (const double d = host::TrenchOf(p->type); d > 0) { low.push_back(i); deep = std::max(deep, d); }
    std::vector<Track> trenches = plan::Tracks(host::pieces, low); if (!trenches.empty()) { Want w; w.job.name = NameOf(low[0]); w.job.ids = low; for (Track& t : trenches) { t.p = plan::Ditch(t.p, deep, host::ground); t.loop = false; } w.sticks = Lay(trenches, r, { .1, .06, 25 }, taken); for (const auto& s : w.sticks.sets) taken.insert(taken.end(), s.begin(), s.end()); v.push_back(std::move(w)); }
    const std::vector<Slab> slabs = Slabs(pen, picked); if (!slabs.empty()) { Want w; w.job.road = false; for (uint32_t i : picked) if (const Piece* p = host::pieces.Get(i); p && p->ends.empty()) if (const Thing* t = host::KindOf(*p); t && Bears(*t)) w.job.ids.push_back(i); w.job.name = NameOf(w.job.ids[0]); w.sticks = Rim(slabs, MARGIN, r, taken); v.push_back(std::move(w)); }
    return v;
}
// One stretch of a road stands for all of it
static std::vector<uint32_t> Whole(const std::vector<uint32_t>& picked) { std::vector<uint32_t> v = picked; for (const Track& t : TracksOf(host::Pen(), picked)) v.insert(v.end(), t.ids.begin(), t.ids.end()); return v; }
static bool Share(const Job& j, const std::vector<uint32_t>& ids) { return j.key.empty() && std::any_of(j.ids.begin(), j.ids.end(), [&](uint32_t i) { return std::find(ids.begin(), ids.end(), i) != ids.end(); }); }
bool Set(const std::vector<uint32_t>& picked, std::string* say, double lower) { below = std::isfinite(lower) ? lower : 0; const std::vector<uint32_t> all = Whole(picked); return Begin(OnPlan, &picked, book.For(all), [&](const Job& j) { return Share(j, all); }, true, say); }
static int Count(const std::vector<const Job*>& jobs) { std::vector<Color> map; return !jobs.empty() && Can() && Map(&map) ? (int)Pulled(jobs, map).size() : 0; }
int Standing(const std::vector<uint32_t>& picked) { return book.All().empty() ? 0 : Count(book.For(Whole(picked))); }
static int Out(const std::vector<const Job*>& jobs, const std::function<bool(const Job&)>& same, bool tell) {
    std::vector<Color> map; if (!Can() || !Map(&map)) return 0;
    std::erase_if(queue, [&](const Op& o) { return o.what != Op::pull && o.job && same(*o.job); }); const std::vector<Mine> v = Pulled(jobs, map); if (v.empty()) return 0;
    const game::Hold held = game::SticksHeld(host::site); if (held != game::Hold::none) { if (tell) host::ml->Toast(held == game::Hold::guest ? "Only the host of this game can pull stakes" : "Stakes cannot be pulled while a take is playing"); return 0; }
    const int run = ++runs; for (const Mine& m : v) queue.push_back({ Op::pull, run, m.color, m, nullptr, "" }); queue.push_back({ Op::done, run, 0, {}, nullptr, tell ? std::to_string(v.size()) + " stakes pulled" : "" }); return (int)v.size();
}
void Pull(const std::vector<uint32_t>& picked) { const std::vector<uint32_t> all = Whole(picked); Out(book.For(all), [&](const Job& j) { return Share(j, all); }, true); }
std::vector<Row> Lost() {
    std::vector<Row> v; std::vector<Color> map; if (book.All().empty() || !Can() || !Map(&map)) return v;
    for (const Job& j : book.All()) if (!j.key.empty() || std::none_of(j.ids.begin(), j.ids.end(), [](uint32_t i) { return host::pieces.Get(i) != nullptr; })) if (const int n = plan::Standing(j, map)) { std::string c; bool in[COLORS] = {}; for (const Mine& m : j.at) if (m.color >= 0 && m.color < COLORS && !in[m.color] && Stands(m, map)) { in[m.color] = true; c += (c.empty() ? "" : ", ") + std::string(NAMES[m.color]); } v.push_back({ j.name + ": " + std::to_string(n) + ", " + c, j.ids, j.key }); }
    return v;
}
struct Told { const std::string& key; const std::string& name; const std::vector<Point>& at; bool road; };
static std::vector<Want> OfMod(const void* with, const Rules& r, const std::vector<Point>& taken) { const Told& t = *(const Told*)with; Want w; w.job.key = t.key; w.job.name = t.name; w.job.road = t.road; if (t.road) { Track k; k.p = t.at; w.sticks = Lay({ k }, r, { .1, .02, 25 }, taken); } else w.sticks = Corners(t.at, r, taken); return { w }; }      // a trench is narrow: closer to its line than a road
bool Tell(const std::string& key, const std::string& name, const std::vector<Point>& at, bool road, std::string* say) { const Told t{ key, name, at, road }; return Begin(OfMod, &t, book.Called(key), [&](const Job& j) { return j.key == key; }, false, say); }
int Called(const std::string& key) { int n = 0; for (const Op& o : queue) n += o.what == Op::plant && o.job && o.job->key == key; return n ? -n : Count(book.Called(key)); }
int PullCalled(const std::string& key) { return Out(book.Called(key), [&](const Job& j) { return j.key == key; }, false); }

// true: as it was meant. Each stick is looked at again right before it is pulled, and right after it was planted
static bool Do(uintptr_t site, const Op& o) {
    static game::GradeColor c; if (o.what == Op::done) { if (!o.text.empty()) host::ml->Toast(o.text.c_str()); return true; }
    if (game::SticksHeld(site) != game::Hold::none) return false;
    if (o.what == Op::kind) { if (!game::ReadSticks(site, o.color, &c)) return false; return c.count ? c.road == o.job->road : c.road == o.job->road || game::SetKind(site, o.color, o.job->road); }
    if (o.what == Op::pull) { std::vector<Color> map; if (!Map(&map)) return false; return !Stands(o.m, map) || game::PullStick(site, o.color, o.m.id); }
    if (!game::ReadSticks(site, o.color, &c)) return false; const int had = c.count; if (!game::PlantStick(site, o.color, o.m.x, o.m.z, o.m.mark) || !game::ReadSticks(site, o.color, &c)) return false;
    for (int i = c.count - 1; i >= 0 && c.count == had + 1; i--) if (const game::GradeStick& s = c.at[i]; s.x == o.m.x && s.z == o.m.z && s.mark == o.m.mark) { const Mine m{ o.color, s.id, s.x, s.z, s.mark }; book.Put(*o.job, m); planted.push_back(m); return true; }
    return false;
}
void Tick(uintptr_t site) {
    if (queue.empty() || site != host::site) return;
    const auto from = std::chrono::steady_clock::now();
    while (!queue.empty() && std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count() < BUDGET) {
        const Op o = queue.front(); queue.erase(queue.begin()); if (o.run != planted_in) { planted_in = o.run; planted.clear(); }
        if (Do(site, o)) continue;
        host::ml->Log(host::MOD, "the game did not take a grade stick at %.1f %.1f. %zu that were set are pulled again", o.m.x, o.m.z, planted.size()); host::ml->Toast(o.what == Op::pull ? "The game did not let go of a stake" : "The game did not take the stakes, so they were taken out again");
        std::erase_if(queue, [&](const Op& q) { return q.run == o.run; }); if (o.what != Op::pull) { const int run = ++runs; std::vector<Op> back; for (const Mine& m : planted) back.push_back({ Op::pull, run, m.color, m, nullptr, "" }); queue.insert(queue.begin(), back.begin(), back.end()); }
    }
}
}
