// The table other mods get: src/api.cpp itself, over a plan without the game
#include "check.h"
#include "mod.h"
#define __declspec(x)
#include "../src/api.cpp"
static uint32_t opened = 0; static int redrawn = 0;
namespace host {
const char* const MOD = "planner"; plan::Pieces pieces; plan::Catalog kinds; plan::History history; std::string map = "test", title, drawing = "Drawing 1"; std::set<uint32_t> taken; bool holograms = true; plan::Ground ground = [](double, double) { return 0.; };
static void Silent(const char*, const char*, ...) {}
static MLApi Quiet() { MLApi a{}; a.Log = Silent; return a; }
static const MLApi quiet = Quiet(); const MLApi* ml = &quiet;
plan::Pen Pen() { return { pieces, kinds, ground, drawing }; } bool Tell(const PlanKind&, std::string*) { return false; } bool Section(const PlanSection&, std::string*) { return false; } bool Form(const PlanForm&, std::string*) { return false; } bool Tab(const plan::Tab& t, std::string* w) { return kinds.Tell(t, w); } bool Under(const std::string& t, const std::string& p, std::string* w) { return kinds.Under(t, { p }, w); } void Warn(uint32_t, const char*) {} void PriceFrom(double (*)(const char*)) {} std::vector<Line> Materials(const std::string&) { return {}; }
double Option(const PlanPiece& p, const char* key) { const plan::Thing* t = kinds.Find(p.type); const plan::Piece* q = pieces.Get(p.id); return t ? plan::Set(*t, q ? *q : plan::Piece{}, key) : 0; }
void Fill(const plan::Piece& p, PlanPiece* o) { *o = mod::Out(p); }
}
namespace world { void Again() { redrawn++; } }
namespace board { bool IsOpen() { return false; } void Show(bool) {} }
namespace bars { bool Tell(const PlanBar&, std::string*) { return false; } Bar* Find(const std::string&) { return nullptr; } void Take(Bar&, int) {} }
namespace menu { bars::Bar* Up() { return nullptr; } }
namespace build3d { bool IsOpen() { return opened != 0; } void Show(bool on) { if (!on) opened = 0; } bool Open(uint32_t id, bool) { plan::Plot s; if (!plan::PlotOf(host::pieces, id, &s)) return false; opened = id; return true; } uint32_t On() { return opened; } bool Aim(PlanAim*) { return false; } void Sketch(const double*, const double*, unsigned) {} }
static bool Near(double a, double b) { return std::fabs(a - b) < 1e-6; }
int main() {
    CHECK(mod::Start()); kinds = mod::kinds; std::string why; const PlannerApi* a = PlannerGet(1); CHECK(a && a == PlannerGet(4) && a->version == 4 && !PlannerGet(5) && !PlannerGet(0));
    // ---- a small house, as a building mod would read it
    auto Hand = [](plan::Table t = {}) { plan::Pen p = Pen(); p.set = t; return p; }; auto K = [](const char* t) -> const plan::Thing& { return *kinds.Find(t); };
    plan::Pen p = Hand(plan::Table().Set("width", 8).Set("length", 10)); const uint32_t slab = plan::Stand(p, K("building.foundation"), { 0, 0, 0 }); plan::Pen q = Hand(); const double y = .1; const plan::V3 c[4] = { { -3.925, y, -4.925 }, { 3.925, y, -4.925 }, { 3.925, y, 4.925 }, { -3.925, y, 4.925 } }; uint32_t w[4]; for (int i = 0; i < 4; i++) w[i] = plan::Upright(q, K("building.wall"), c[i], c[(i + 1) % 4], &why);
    plan::Wall wall; CHECK(plan::Stands(*pieces.Get(w[0]), pieces, kinds, &wall)); plan::Piece d = plan::Draft(q, K("building.window")); CHECK(plan::Seat(K("building.window"), &d, wall, 3, pieces, kinds, &why)); const uint32_t window = plan::Raise(q, K("building.window"), d, &why);
    plan::Area all_; CHECK(plan::Whole(wall, pieces, kinds, &all_)); uint32_t lid = 0, roof = 0; d = plan::Draft(q, K("building.floor")); CHECK(plan::Laid(q, K("building.floor"), &d, all_, &why)); lid = plan::Raise(q, K("building.floor"), d, &why); CHECK(lid);
    PlanPiece o; double s[3], from[3], to[3]; CHECK(a->Piece(slab, &o) && a->Size(&o, s) && Near(o.at[1] + s[2], y) && Near(s[0], 8) && Near(s[1], 10));      // the top of a foundation is at + height
    CHECK(a->Piece(lid, &o) && a->Size(&o, s) && Near(o.at[1], y + 2.4) && Near(s[2], .3)); CHECK(a->Openings(w[0], &o, 1) == 1 && o.id == window && Near(o.at[1], y + .9) && Near(o.at[2], -4.925) && Near(o.at[0], -.925) && a->Size(&o, s) && Near(s[0], 1.2) && Near(s[2], 1.2));
    CHECK(Near(std::fabs(std::cos(o.yaw)), 1));                    // its width runs along the wall, which goes east
    // ---- the wall as it is drawn: through both corners
    CHECK(a->Line(w[0], from, to) && Near(from[0], -4) && Near(to[0], 4) && Near(from[1], y) && Near(to[1], y) && Near(from[2], -4.925) && Near(to[2], -4.925)); CHECK(a->Piece(w[0], &o) && a->Size(&o, s) && Near(s[1], 7.85) && Near(s[0], .15) && Near(o.at[0], 0)); { PlanPiece e; CHECK(a->Piece(o.ends[0], &e) && Near(e.at[0], from[0] + s[0] / 2)); }
    CHECK(!a->Line(slab, from, to) && !a->Line(999, from, to) && !a->Line(w[0], nullptr, to)); { const uint32_t one = plan::Upright(q, K("building.wall"), { 40, 0, 0 }, { 40, 0, 6 }, &why); CHECK(a->Line(one, from, to) && Near(from[2], 0) && Near(to[2], 6)); CHECK(a->Remove(one)); }
    // ---- its sides on the map
    { std::vector<PlanFace> v((size_t)a->Faces(w[0], nullptr, 0)); CHECK(v.size() > 8 && a->Faces(w[0], v.data(), (int)v.size()) == (int)v.size()); double lo = 1e9, hi = -1e9, top = -1e9; for (const PlanFace& f : v) for (const PlanPoint& e : f.p) { lo = std::min(lo, e.x); hi = std::max(hi, e.x); top = std::max(top, e.y); } CHECK(Near(lo, -4) && Near(hi, 4) && Near(top, y + 2.4)); PlanFace one[2]; CHECK(a->Faces(slab, one, 1) == 6 && !a->Faces(999, one, 2)); }
    a->Remove(lid); d = plan::Draft(q, K("building.roof.gable")); plan::Laid(q, K("building.roof.gable"), &d, all_, &why); roof = plan::Raise(q, K("building.roof.gable"), d, &why); { PlanFace v[8]; const int n = a->Faces(roof, v, 8); double hi = -1e9, x = -1e9; for (int i = 0; i < n; i++) for (const PlanPoint& e : v[i].p) { hi = std::max(hi, e.y); x = std::max(x, e.x); } CHECK(n == 4 && Near(hi, y + 2.4 + 4 * 5 / 12.) && Near(x, 4.4)); CHECK(a->Piece(roof, &o) && a->Option(&o, "pitch") == 5 && Near(a->Option(&o, "overhang"), .4)); }
    // ---- the options of each kind
    { std::vector<PlanKind> v((size_t)a->Kinds(nullptr, 0)); a->Kinds(v.data(), (int)v.size()); bool found = false; for (const PlanKind& k : v) if (!strcmp(k.type, "building.window")) { found = k.option_count == 3 && !strcmp(k.options[2].key, "sill") && Near(k.options[2].usual, .9) && (k.flags & PLAN_OPENING); } CHECK(found); }
    // ---- sites
    const int had = a->Pieces("", nullptr, 0); PlanSite t = { 0, "Lot 4", { -20, -30 }, { 20, 30 } }; const uint32_t id = a->SetSite(&t); CHECK(id && a->Sites(nullptr, 0) == 1); PlanSite back[2] = {}; CHECK(a->Sites(back, 2) == 1 && back[0].id == id && !strcmp(back[0].name, "Lot 4") && Near(back[0].least[1], -30) && Near(back[0].most[0], 20));
    CHECK(a->Pieces("", nullptr, 0) == had && a->Pieces("plan.", nullptr, 0) == 4 && !a->Piece(id, &o) && !a->Remove(id) && !a->SetState(id, PLAN_BUILT) && !a->Move(id, 1, 2, 3, 0)); a->SetNote(id, "name", "Mine"); a->Sites(back, 1); CHECK(!strcmp(back[0].name, "Lot 4")); { char x[64]; CHECK(a->Note(id, "name", x, 64) == 0); CHECK(a->Copy(&id, 1, 0, 0, nullptr, 0) == 0); PlanPiece n{}; strcpy(n.type, "plan.site"); CHECK(!a->Add(&n)); }
    back[0].most[0] = 25; strcpy(back[0].name, ""); CHECK(a->SetSite(back) == id && a->Sites(back, 1) == 1 && Near(back[0].most[0], 25) && !strcmp(back[0].name, "Lot 4")); t.most[0] = NAN; CHECK(!a->SetSite(&t) && !a->SetSite(nullptr)); memset(t.name, 'x', sizeof t.name); t.most[0] = 20; CHECK(!a->SetSite(&t)); t = { 4711, "", { 0, 0 }, { 9, 9 } }; CHECK(!a->SetSite(&t));
    CHECK(!a->OpenSite(slab) && !a->SiteOpen() && a->OpenSite(id) && a->SiteOpen() == id && a->Building()); a->Build(0); CHECK(!a->SiteOpen()); CHECK(!a->RemoveSite(slab) && a->RemoveSite(id) && !a->RemoveSite(id) && a->Sites(nullptr, 0) == 0 && a->Pieces("", nullptr, 0) == had);
    { PlanSite n = { 0, "", { 0, 0 }, { 9, 9 } }; CHECK(a->SetSite(&n)); map.clear(); CHECK(!a->SetSite(&n)); map = "test"; }
    // ---- a piece another mod draws
    redrawn = 0; a->TakeOver(w[0], 1); a->TakeOver(w[0], 1); CHECK(taken.count(w[0]) && redrawn == 1); a->TakeOver(w[0], 0); a->TakeOver(w[0], 0); CHECK(taken.empty() && redrawn == 2); a->TakeOver(999, 1); CHECK(taken.empty());
    return Done();
}
