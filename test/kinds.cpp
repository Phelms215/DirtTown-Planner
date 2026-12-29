#include "check.h"
#include "../src/plan/file.h"
#include "../src/plan/kinds.h"
#include <cmath>
#include <set>
using namespace plan;
int main() {
    std::string text; CHECK(ReadFile("mod/planner.planner.toml", &text));
    Catalog c; std::vector<std::string> wrong; CHECK(c.Read(text, "planner", &wrong)); for (const auto& w : wrong) printf("  %s\n", w.c_str()); CHECK(wrong.empty());
    CHECK(c.All().size() > 40);
    std::set<std::string> layers; for (const Layer& l : c.Layers()) layers.insert(l.id); CHECK(layers.size() == 9);      // no kind made up a layer of its own
    for (const Thing& t : c.All()) {
        CHECK(!t.about.empty()); if (t.about.empty()) printf("  %s has no description\n", t.type.c_str());
        for (const Use& u : t.uses) { CHECK(c.Price(u.item) >= 0); if (c.Price(u.item) < 0) printf("  %s needs %s, which has no price\n", t.type.c_str(), u.item.c_str()); }
        if (!t.link.empty()) { const Thing* l = c.Find(t.link); CHECK(l && l->shape == Shape::line); if (l) CHECK(l->reach == 0 || t.step <= l->reach); }      // a dragged row can always be strung
        if (!t.ends.empty()) { bool any = false; for (const Thing& o : c.All()) any |= o.type.rfind(t.ends, 0) == 0; CHECK(any); }
    }
    Pieces p; Piece a; a.type = "power.pole"; const uint32_t x = p.Add(a); a.at[0] = 30; a.at[2] = 40; const uint32_t y = p.Add(a); Piece w; w.type = "power.line"; w.ends = { x, y }; const uint32_t z = p.Add(w);
    CHECK(std::fabs(Length(*p.Get(z), p) - 50) < 1e-9);
    const auto n = c.Needs(*p.Get(z), p); CHECK(n.size() == 1 && n[0].item == "power_wire_m" && std::fabs(n[0].amount - 150) < 1e-9);
    CHECK(c.Needs(*p.Get(x), p).size() == 2);
    // another mod's file: good things are kept, wrong ones are named
    wrong.clear(); const size_t had = c.All().size();
    CHECK(c.Read("[[kind]]\ntype = \"my.pump\"\ntitle = \"Pump\"\nlayer = \"mine\"\nsize = [1, 2, 3]\nneeds = [\"pump 1\"]\n[[kind]]\ntype = \"bad one\"\ntitle = \"x\"\nlayer = \"mine\"\nsize = [1, 1, 1]\n[[kind]]\ntype = \"my.b\"\ntitle = \"x\"\nlayer = \"mine\"\nsize = [1, 1]\n[[kind]]\ntype = \"my.c\"\ntitle = \"x\"\nlayer = \"mine\"\nsize = [1, 1, 1]\nneeds = [\"pump\"]\n[items]\npump = [\"Pump\", 900]\n", "mymod", &wrong));
    CHECK(c.All().size() == had + 1 && wrong.size() == 3 && c.Title("pump") == "Pump" && c.Price("pump") == 900 && c.Title("nope") == "nope" && c.Price("nope") < 0);
    CHECK(c.LayerOf("mine").title == "Mine");
    std::string why; Thing t; t.type = "my.pump"; t.title = "Better pump"; t.layer = "mine"; CHECK(c.Tell(t, &why) && c.All().size() == had + 1 && c.Find("my.pump")->title == "Better pump");
    t.w = NAN; CHECK(!c.Tell(t, &why) && !why.empty());
    wrong.clear(); CHECK(!c.Read("[[kind]\n", "broken", &wrong) && wrong.size() == 1);
    return Done();
}
