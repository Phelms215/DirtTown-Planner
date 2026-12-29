// A mod Planner has never heard of adds a section, things and a line of its own, and works out what it wants to
#include "check.h"
#include "mod.h"
using namespace plan;
static int Join(const char*, const PlanPiece* a, const PlanPiece* b, char* why, int n) { if (strcmp(b->type, "zork.post")) { snprintf(why, (size_t)n, "It only goes to a post"); return 0; } if (a && std::hypot(a->at[0] - b->at[0], a->at[2] - b->at[2]) > 30) { snprintf(why, (size_t)n, "That is too far"); return 0; } return 1; }
static int Needs(const PlanPiece* p, PlanNeed* out, int) { PlanPiece a, b; if (!mod::api.Piece(p->ends[0], &a) || !mod::api.Piece(p->ends[1], &b)) return 0; snprintf(out->item, sizeof out->item, "zorkium"); out->amount = std::hypot(a.at[0] - b.at[0], a.at[2] - b.at[2]) * mod::api.Option(p, "strands"); return 1; }
static void Look() { if (mod::api.Pieces("zork.string", nullptr, 0) > 2) { PlanPiece p[8]; mod::api.Pieces("zork.string", p, 8); mod::api.Warn(p[0].id, "Too much on one string"); } }
int main() {
    CHECK(mod::Start());
    std::set<std::string> sections; for (const Layer& l : mod::kinds.Layers()) sections.insert(l.id); CHECK((sections == std::set<std::string>{ "roads", "buildings", "site" }));      // all that Planner brings by itself
    const PlanSection s = { "zork", "Zork", 0x3C9A8C, Look }; CHECK(mod::api.Section(&s));
    PlanKind post{}; post.type = "zork.post"; post.title = "Post"; post.section = "zork"; post.flags = PLAN_FREE; post.w = post.l = .3f; post.h = 3; post.step = 20; post.link = "zork.string"; CHECK(mod::api.Tell(&post));
    const PlanOption strands = { "strands", "Strands", "", 1, 9, 1, 2 }; PlanKind line{}; line.type = "zork.string"; line.title = "String"; line.section = "zork"; line.shape = PLAN_LINE; line.w = .05f; line.options = &strands; line.option_count = 1; line.join = Join; line.needs = Needs; CHECK(mod::api.Tell(&line));
    Pen p = mod::Hand(); const Thing &P = *mod::kinds.Find("zork.post"), &L = *mod::kinds.Find("zork.string"); std::string why;
    CHECK(StandRow(p, P, Row(P, { 0, 0 }, { 0, 40 }, 0, mod::all, .1), &why) == 3 && why.empty() && mod::all.All().size() == 5); CHECK(std::fabs(mod::Sum("zorkium") - 80) < .01); CHECK(mod::Look().empty());
    const uint32_t far_ = Stand(p, P, { 100, 0, 0 }), near_ = Stand(p, P, { 0, 60, 0 }), house = Stand(p, *mod::kinds.Find("building.house"), { 50, 50, 0 }); uint32_t last = 0; for (const auto& [id, q] : mod::all.All()) if (q.type == "zork.post" && std::fabs(q.at[2] - 40) < .1) last = id;
    CHECK(!String(p, L, last, far_, &why) && why == "That is too far"); CHECK(!String(p, L, last, house, &why) && why == "It only goes to a post"); Pen nine = mod::Hand(Table().Set("strands", 9)); CHECK(String(nine, L, last, near_, &why)); CHECK(std::fabs(mod::Sum("zorkium") - 80 - 180) < .01); CHECK(mod::Look().size() == 1 && mod::warned[0].text == "Too much on one string");
    // its pieces are kept while the mod is away, and are there again with it
    const std::string saved = mod::all.Save(); mod::kinds = {}; mod::Start(); Pieces again; CHECK(again.Load(saved, &why) && again.All().size() == mod::all.All().size() && again.Save() == saved); CHECK(mod::kinds.Needs(*again.Get(last), again).empty());
    return Done();
}
