// What a plan's file has that this version cannot read stays in it, and costs nothing else. And what is kept for older saves
#include "../src/plan/pieces.h"
#include "../src/plan/kept.h"
#include "../src/plan/file.h"
#include "check.h"
#include <filesystem>
#include <fstream>
using namespace plan; namespace fs = std::filesystem;
static size_t Count(const std::string& t, const char* w) { size_t n = 0; for (size_t i = 0; (i = t.find(w, i)) != std::string::npos; i++) n++; return n; }
int main() {
    Pieces p; for (int i = 0; i < 5; i++) { Piece q; q.type = i == 4 ? "plan.point" : "x.thing"; q.layer = "x"; q.at[0] = i; q.more.Set("size", i); p.Add(q); } Piece l; l.type = "x.line"; l.layer = "x"; l.ends = { 1, 2 }; p.Add(l); std::string why;
    std::string t = p.Save(); { Pieces q; CHECK(q.Load(t, &why) && q.All().size() == 5 && !q.Odd()); t = q.Save(); }      // the point went, as no line runs through it
    const std::string odd = "\n[[piece]]\nid = 90\ntype = \"x.thing\"\nlayer = \"x\"\nstate = \"reserved\"\nat = [1, 2, 3]\n\n[[piece]]\nid = 91\ntype = \"x.line\"\nlayer = \"x\"\nstate = \"planned\"\nat = [0, 0, 0]\nends = [6, 1]\n\n[[piece]]\nid = 92\ntype = \"x.line\"\nlayer = \"x\"\nstate = \"planned\"\nat = [0, 0, 0]\nends = [90, 93]\n"
        "\n[[piece]]\nid = 93\ntype = \"plan.point\"\nlayer = \"x\"\nstate = \"planned\"\nat = [1, 2, 3]\n\n[[piece]]\nid = 1\ntype = \"x.twin\"\nlayer = \"x\"\nstate = \"planned\"\nat = [0, 0, 0]\n\n[[comment]]\ntext = \"new\"\n";
    Pieces q; CHECK(q.Load(t + odd, &why)); CHECK(q.All().size() == 5); CHECK(q.Odd() == 5); Piece n; n.type = "x.thing"; n.layer = "x"; CHECK(q.Add(n) == 94);
    std::string s = q.Save(); for (const char* w : { "reserved", "ends = [6, 1]", "ends = [90, 93]", "plan.point", "x.twin", "[[comment]]" }) CHECK(Count(s, w) == 1);
    for (int i = 0; i < 50; i++) { Pieces r; CHECK(r.Load(s, &why)); CHECK(r.Save() == s); }      // it does not grow
    { Pieces r; std::string k = t; k.replace(k.find("yaw"), 3, "mood = \"calm\"\nyaw"); CHECK(r.Load("format = 3\nsky = \"blue\"\n" + k.substr(k.find("next")), &why)); CHECK(r.Save().find("format = 3") == 0 && Count(r.Save(), "sky = \"blue\"") == 1 && Count(r.Save(), "mood = \"calm\"") == 1); r.Edit(1)->more.Drop("size"); CHECK(Count(r.Save(), "x.size") == Count(t, "x.size") - 1); }
    { Pieces r; CHECK(!r.Load("hello = 1\n", &why) && !r.Load("[[", &why)); }
    fs::remove_all("build-test/keep"); fs::create_directories("build-test/keep/saves"); const std::string save = "build-test/keep/saves/a.save"; std::string text; const auto write = [&](const char* w) { std::ofstream(save, std::ios::trunc) << w; };
    for (const char* w : { "one", "two", "three" }) { write(w); CHECK(KeepFor("build-test/keep/planner", save, w, true, &why)); } write("two"); CHECK(KeptFor("build-test/keep/planner", save, &text) && text == "two"); write("four"); CHECK(!KeptFor("build-test/keep/planner", save, &text));
    fs::rename(save, "build-test/keep/saves/b.save"); std::ofstream("build-test/keep/saves/b.save", std::ios::trunc) << "one"; CHECK(KeptFor("build-test/keep/planner", "build-test/keep/saves/b.save", &text) && text == "one");      // into another slot
    return Done();
}
