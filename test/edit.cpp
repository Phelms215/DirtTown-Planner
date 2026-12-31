// What a player does to a plan, with made-up kinds: placing, joining, moving, copying, undo, files
#include "check.h"
#include "mod.h"
#include <filesystem>
using namespace plan;
static size_t Count(const Pieces& all, const char* type) { size_t n = 0; for (const auto& [i, p] : all.All()) n += p.type == type; return n; }
static std::vector<uint32_t> Ids(const Pieces& all) { std::vector<uint32_t> v; for (const auto& [i, p] : all.All()) v.push_back(i); return v; }
static bool Near(double a, double b) { return std::fabs(a - b) < 1e-6; }
int main() {
    std::string why, text; Catalog c; CHECK(ReadFile("mod/planner.planner.toml", &text) && c.Read(text, "planner", nullptr)); std::vector<std::string> wrong;
    CHECK(c.Read("[[kind]]\ntype = \"z.post\"\ntitle = \"Post\"\nsection = \"z\"\nsize = [1, 1, 8]\nfree = true\nstep = 45\nlink = \"z.rope\"\n[[kind]]\ntype = \"z.rope\"\ntitle = \"Rope\"\nsection = \"z\"\nshape = \"line\"\nsize = [0.1, 0, 0]\nneeds = [\"rope 2 m\"]\n[[kind]]\ntype = \"z.hose\"\ntitle = \"Hose\"\nsection = \"z\"\nshape = \"line\"\nsize = [0.1, 0, 0]\n[[kind]]\ntype = \"z.pad\"\ntitle = \"Pad\"\nsection = \"z\"\nsize = [3, 3, 0.15]\n[[kind]]\ntype = \"z.slab\"\ntitle = \"Slab\"\nsection = \"z\"\nsize = [2, 2, 0.1]\n[items]\nrope = [\"Rope, m\", 3]\n", "z", &wrong) && wrong.empty());
    { Thing r = *c.Find("z.rope"); r.join = [](const Piece*, const Piece& b, std::string*) { return b.type == "z.post"; }; CHECK(c.Tell(r, &why)); }
    auto K = [&](const char* t) -> const Thing& { return *c.Find(t); }; const Ground slope = [](double x, double) { return .1 * x; }, flat = [](double x, double z) { return std::fabs(x) > 500 || std::fabs(z) > 500 ? NAN : 0.; };
    {   // files that are wrong are named, and the rest of them counts. A section nobody described gets its name
        const size_t had = c.All().size(); c.Read("[[kind]]\ntype = \"bad one\"\ntitle = \"x\"\nsection = \"m\"\nsize = [1, 1, 1]\n[[kind]]\ntype = \"m.b\"\ntitle = \"x\"\nsection = \"m\"\nsize = [1, 1]\n[[kind]]\ntype = \"m.c\"\ntitle = \"x\"\nsection = \"m\"\nsize = [1, 1, 1]\nneeds = [\"pump\"]\n[[kind]]\ntype = \"m.ok\"\ntitle = \"x\"\nsection = \"mine\"\nsize = [1, 1, 1]\n", "m", &wrong); CHECK(wrong.size() == 3 && c.All().size() == had + 1 && c.LayerOf("mine").title == "Mine"); CHECK(!c.Read("[[kind]\n", "broken", nullptr));
        Thing t = K("m.ok"); t.w = NAN; CHECK(!c.Tell(t, &why)); t = K("m.ok"); t.options = { { "size", "Size", "m", 5, 1, 1, 3 } }; CHECK(!c.Tell(t, &why)); CHECK(!c.Tell(Layer{ "", "x", 0, nullptr }, &why)); CHECK(c.Title("rope") == "Rope, m" && c.Price("rope") == 3 && c.Price("nope") < 0);
        for (const Thing& o : c.All()) { if (o.from == "planner") CHECK(!o.about.empty()); if (o.from == "planner") for (const Use& u : o.uses) CHECK(c.Price(u.item) >= 0); }
    }
    {   // on the grid, flush against its own sort, in rows and filling an area
        Pieces all; Pen p{ all, c, flat, "" }; const Spot s = Snap(K("z.pad"), 1.03, 2.2, .2f, all, .6); CHECK(Near(std::fmod(std::fabs(s.x) + 1.5, .25), 0) && s.yaw == 0); Stand(p, K("z.pad"), { 0, 0, 0 }); const Spot n = Snap(K("z.pad"), 3.2, .3, 0, all, .6); CHECK(Near(n.x, 3) && Near(n.z, 0));
        const auto r = Row(K("z.post"), { 0, 0 }, { 0, 200 }, 0, all, .6); CHECK(r.size() == 6 && Near(r.back().z, 200)); CHECK(Row(K("z.post"), { 0, 0 }, { 0, 1 }, 0, all, .6).size() == 1); CHECK(Fill(K("z.pad"), { 50, 0 }, { 59, -6 }, all, .6).size() == 12);
    }
    {   // a row with its line, undone and done again. One was built since: undo leaves that alone. Taking a post takes its rope
        Pieces all; Pen p{ all, c, slope, "Drawing 1" }; History h; h.Begin(all); CHECK(StandRow(p, K("z.post"), Row(K("z.post"), { 0, 0 }, { 0, 180 }, 0, all, .6), &why) == 5); CHECK(h.End(all) && Count(all, "z.post") == 5 && Count(all, "z.rope") == 4); const std::string was = all.Save();
        h.Begin(all); CHECK(!h.End(all) && h.Undos() == 1); CHECK(h.Undo(all) && all.All().empty() && h.Redo(all) && all.Save() == was && !h.Redo(all)); double m = 0; for (const auto& [i, q] : all.All()) for (const Need& u : c.Needs(q, all)) m += u.amount; CHECK(Near(m, 360));
        uint32_t w = 0; for (const auto& [i, q] : all.All()) if (q.type == "z.rope") w = i; CHECK(Run(p, w).size() == 9); h.Begin(all); all.Remove(all.Get(w)->ends[0]); h.End(all); CHECK(Count(all, "z.rope") == 2); h.Undo(all); CHECK(all.Save() == was);
        const uint32_t first = all.All().begin()->first; all.Turn(first, State::built); h.Undo(all); CHECK(all.All().size() == 1 && all.Get(first)->state == State::built);
    }
    {   // twice the same, on itself, and where it may not go
        Pieces all; Pen p{ all, c, flat, "" }; const uint32_t a = Stand(p, K("z.post"), { 0, 0, 0 }), b = Stand(p, K("z.post"), { 0, 40, 0 }), h = Stand(p, K("building.house"), { 60, 0, 0 }); CHECK(String(p, K("z.rope"), a, b, &why)); CHECK(!String(p, K("z.rope"), b, a, &why) && !String(p, K("z.rope"), a, a, &why) && !String(p, K("z.rope"), a, h, &why)); CHECK(Stand(p, K("z.post"), { 0, .05, 0 }) == a);
        // a line that finds its own way joins things, and its own sort halfway
        auto Lay_ = [&](std::vector<Dot> d) { const Course w = Way(K("z.hose"), {}, d, all, c, flat, 2); Lay(p, K("z.hose"), w); return w; }; const Course one = Lay_({ { 0, 1 }, { 60, 1 } }); CHECK(one.first == a && one.last == h && Count(all, "z.hose") == 1); const Course two = Lay_({ { 30, 1 }, { 30, 50 } }); CHECK(two.first_line && Count(all, "z.hose") == 3 && Count(all, POINT) == 2); CHECK(Way(K("z.hose"), {}, { { 480, 0 }, { 560, 0 } }, all, c, flat, 1).off);
    }
    {   // moving and turning: heights follow the ground, lines follow their ends, what is on the grid stays on it
        Pieces all; Pen p{ all, c, slope, "" }; const uint32_t a = Stand(p, K("z.post"), { 0, 0, 0 }), b = Stand(p, K("z.post"), { 40, 0, 0 }); CHECK(Near(TurnStep(p, { a, b }), .26179939f)); const double had = all.Get(b)->at[1]; Shift(p, { a, b }, 10, 5, 0); CHECK(Near(all.Get(b)->at[0], 50) && Near(all.Get(b)->at[1], had + 1));
        Shift(p, { a, b }, 0, 0, 1.57079633f); CHECK(std::fabs(all.Get(a)->at[0] - 30) < 1e-4 && std::fabs(std::fabs(all.Get(a)->at[2] - 5) - 20) < 1e-4); const uint32_t pad = Stand(p, K("z.pad"), Snap(K("z.pad"), 70, 70, 0, all, .6)); CHECK(TurnStep(p, { pad }) > 1.5);
    }
    {   // pads: level on a slope, what stands on one goes with it, and all of it lands right from a blueprint
        Pieces all; Pen p{ all, c, slope, "" }; const Thing &g = K("z.pad"), &t = K("z.post"), &s = K("z.slab"); StandPad(p, g, Fill(g, { 0, 0 }, { 24, 24 }, all, .1)); const double top = all.All().begin()->second.at[1] + g.h; for (const auto& [i, q] : all.All()) CHECK(Near(q.at[1] + g.h, top)); const std::vector<uint32_t> pads = Ids(all);
        const uint32_t t1 = Stand(p, t, { 4, 4, 0 }), t2 = Stand(p, t, { 20, 20, 0 }); StandPad(p, s, { { 10.5, 10.5, 0 } }); uint32_t slab = 0; for (const auto& [i, q] : all.All()) if (q.type == s.type) slab = i; CHECK(Near(all.Get(t1)->at[1], top) && Near(all.Get(t2)->at[1], top) && Near(all.Get(slab)->at[1], top)); CHECK(Check(c, all).empty());
        Sink(p, pads, .4); CHECK(Near(all.Get(t1)->at[1], top + .4) && Near(all.Get(slab)->at[1], top + .4)); Sink(p, pads, -.4); Shift(p, Ids(all), 30, 0, 1.57079633f); const double now = all.Get(pads[0])->at[1] + g.h; CHECK(std::fabs(now - top - 3) < .01 && Near(all.Get(t1)->at[1], now) && Near(all.Get(slab)->at[1], now));
        const std::string bp = Print(p, Ids(all), 40, 10); std::vector<uint32_t> out; all.Clear(); CHECK(all.Paste(bp, 200, NAN, 0, .5f, "", &out, &why)); Rest(p, out); double y = NAN; for (const auto& [i, q] : all.All()) { CHECK(!q.more.Find("over")); if (q.type == g.type) y = q.at[1] + g.h; } for (const auto& [i, q] : all.All()) if (q.type == t.type) CHECK(Near(q.at[1], y));
        Stand(p, K("building.large"), { 100, 100, 0 }); Stand(p, t, { 105, 105, 0 }); CHECK(Check(c, all).size() == 1);      // a small thing wholly inside a large one
    }
    {   // what was built goes with the game's save
        Pieces all; Pen p{ all, c, flat, "" }; const uint32_t a = Stand(p, K("z.post"), { 0, 0, 0 }), b = Stand(p, K("z.post"), { 40, 0, 0 }); all.Turn(a, State::built); all.Settle(); all.Turn(b, State::built); all.Turn(a, State::damaged); Pieces again; CHECK(again.Load(all.Save(), &why)); CHECK(again.Revert() == 2 && again.Get(a)->state == State::built && again.Get(b)->state == State::planned && again.Revert() == 0);
    }
    {   // a blueprint, turned and somewhere else, with the options and notes on its pieces. Broken ones change nothing
        Pieces all; Pen p{ all, c, flat, "" }; const uint32_t a = Stand(p, K("z.post"), { 10, 10, 0 }), b = Stand(p, K("z.post"), { 10, 50, 0 }), w = String(p, K("z.rope"), a, b, nullptr); all.Turn(a, State::built); all.Edit(w)->more.Set("load", 7); std::vector<uint32_t> out; CHECK(all.Paste(all.Copy({ w }, 10, 10), 100, 3, 100, 1.57079633f, "Two", &out, &why) && out.size() == 3); double far_ = 0;
        for (uint32_t i : out) { const Piece* q = all.Get(i); CHECK(q->plan == "Two" && q->state == State::planned && !q->more.Find("was")); if (q->ends.empty()) { CHECK(Near(q->at[1], 3)); far_ = std::max(far_, std::hypot(q->at[0] - 100, q->at[2] - 100)); } else CHECK(q->more.Number("load") == 7); } CHECK(std::fabs(far_ - 40) < 1e-4); CHECK(all.Copy({}, 0, 0).empty());
        for (const char* broken : { "nonsense", "format = 9\n", "format = 1\n", "format = 1\n[[piece]]\nid = 1\n", "format = 1\n[[piece]]\nid = 1\ntype = \"a\"\nat = [0, 0, 0]\nends = [7, 8]\n", "format = 1\n[[piece]]\nid = 1\ntype = \"a\"\nat = [0, 0, 0]\n[[piece]]\nid = 1\ntype = \"a\"\nat = [0, 0, 0]\n" }) { const size_t had = all.All().size(); why.clear(); CHECK(!all.Paste(broken, 0, 0, 0, 0, "", nullptr, &why) && !why.empty() && all.All().size() == had); }
    }
    {   // where the mods are, whether we came as a folder or in a zip that the loader unpacked
        namespace fs = std::filesystem; const std::string lib = "build-test/lib", mods = lib + "/steamapps/common/Dirt Town/mods", zips = mods + "/.unpacked", shop = lib + "/steamapps/workshop/content/5275590", home = lib + "/me/mods";
        fs::remove_all(lib); for (const std::string& d : { mods + "/b", mods + "/a", mods + "/_off", zips + "/Two-1.0/c", zips + "/Two-1.0/c_items", zips + "/One-1.0", shop + "/77", home + "/mine" }) fs::create_directories(d); if (FILE* x = fopen((zips + "/One-1.0/mod.toml").c_str(), "wb")) fclose(x);
        const std::vector<std::string> others = { mods + "/a", mods + "/b", zips + "/One-1.0", zips + "/Two-1.0/c", zips + "/Two-1.0/c_items", home + "/mine", shop + "/77" };
        const auto sees = [&](const std::string& us) { fs::create_directories(us); std::vector<std::string> v{ us }; v.insert(v.end(), others.begin(), others.end()); const bool ok = ModFolders(us, home) == v; fs::remove_all(us); return ok; };
        CHECK(sees(mods + "/planner")); CHECK(sees(zips + "/Planner-0.1.1/planner")); fs::remove_all(zips + "/Planner-0.1.1");
        fs::create_directories(mods + "/planner"); CHECK(sees(zips + "/Planner-0.1.1/planner")); CHECK(!ModFolders("nowhere/planner", "").empty()); fs::remove_all(lib);
    }
    {   // which file goes with a save: its own, unless a new game was first saved while the game closed
        namespace fs = std::filesystem; const std::string own = "build-test/own.toml", fresh = "build-test/new.toml", save = "build-test/game.save";
        const auto at = [t = fs::file_time_type::clock::now()](const std::string& f, int minutes) { if (FILE* x = fopen(f.c_str(), "wb")) fclose(x); fs::last_write_time(f, t + std::chrono::minutes(minutes)); };
        const std::string spare = own + ".spare"; const auto none = [&] { for (const std::string& f : { own, fresh, spare, save }) Remove(f); };
        none(); at(save, 5); CHECK(Latest(own, fresh, save) == own); at(own, 1); CHECK(Latest(own, fresh, save) == own);
        at(fresh, 4); CHECK(Latest(own, fresh, save) == fresh);    // own is what a deleted save of that name left
        fs::remove(own); CHECK(Latest(own, fresh, save) == fresh);
        at(own, 4); at(fresh, 2); CHECK(Latest(own, fresh, save) == own);      // a new game that was never saved, before this one was played on
        at(fresh, 9); CHECK(Latest(own, fresh, save) == own);      // or after it
        at(spare, 6); CHECK(Latest(own, fresh, save) == spare); at(own, 7); CHECK(Latest(own, fresh, save) == own);      // own could not be written, and then it could
        at(fresh, 4); at(own, 1); CHECK(Latest(own, fresh, save) == spare); at(spare, 3); CHECK(Latest(own, fresh, save) == fresh);
        fs::remove(fresh); fs::remove(own); CHECK(Latest(own, fresh, save) == spare); fs::remove(save); CHECK(Latest(own, fresh, save) == spare); none();
    }
    {   // the disk refuses a plan: nothing is lost, and it goes over once the disk takes it
        namespace fs = std::filesystem; const std::string own = "build-test/own.toml", fresh = "build-test/new.toml", spare = own + ".spare", wall = own + ".new"; std::string got, from; for (const std::string& f : { own, fresh, spare }) Remove(f);
        CHECK(SaveSafely(fresh, "one", &why) && SaveSafely(fresh, "two", &why)); fs::create_directories(wall);
        CHECK(!Keep(own, fresh, "three", &why) && !why.empty() && !fs::exists(own) && LoadSafely(spare, &got, &from) && got == "three" && !fs::exists(fresh));
        Remove(spare); fs::create_directories(spare + ".new"); CHECK(SaveSafely(fresh, "one", &why) && SaveSafely(fresh, "two", &why) && !Keep(own, fresh, "three", &why));
        CHECK(LoadSafely(spare, &got, &from) && got == "two" && fs::exists(spare + ".1") && !fs::exists(fresh) && !fs::exists(fresh + ".1"));      // not even a spare one: the new game's file takes that name
        fs::remove(wall); fs::remove(spare + ".new"); CHECK(Keep(own, fresh, "three", &why) && LoadSafely(own, &got, &from) && got == "three" && !fs::exists(spare) && !fs::exists(spare + ".1"));
        CHECK(SaveSafely(own, "four", &why)); Aside(own); CHECK(!fs::exists(own) && LoadSafely(own + ".broken", &got, &from) && got == "four" && fs::exists(own + ".broken.1")); Remove(own + ".broken");
    }
    {   // files: a broken one falls back to the one before it
        const std::string f = "build-test/plan.toml"; for (const char* t : { "", ".1", ".2", ".3" }) std::filesystem::remove(f + t); std::string got, from; CHECK(SaveSafely(f, "one", &why) && SaveSafely(f, "two", &why) && LoadSafely(f, &got, &from) && got == "two"); if (FILE* x = fopen(f.c_str(), "wb")) { fputs("half a fi", x); fclose(x); } CHECK(LoadSafely(f, &got, &from) && got == "one" && from == f + ".1");
    }
    return Done();
}
