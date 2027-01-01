// The table other mods get, src/api.cpp itself, over a plan without the game. Planner's own kinds and a made-up mod go through it, as they do in the game
#pragma once
#include "check.h"
#define __declspec(x)
#define OVER_HOST
#include "../src/host.h"
#include "mod.h"
#include "../src/api.cpp"
#include "../src/stakes.cpp"
static uint32_t opened = 0; static int redrawn = 0;
namespace host {
const char* const MOD = "planner"; plan::Pieces pieces; plan::Catalog kinds; plan::History history; std::string map = "test", title, drawing = "Drawing 1"; plan::Sheets sheets; std::set<uint32_t> taken; bool holograms = true; plan::Ground ground = [](double, double) { return 0.; };
static void Silent(const char*, const char*, ...) {}
static std::string toast; static MLApi Quiet() { MLApi a{}; a.Log = Silent; a.Toast = [](const char* t) { toast = t; }; return a; }
uintptr_t site = 1; const plan::Thing* KindOf(const plan::Piece& p) { return kinds.Find(p.type); }
static const MLApi quiet = Quiet(); const MLApi* ml = &quiet;
inline std::map<std::string, double> trenches; bool Trench(const std::string& type, double d) { const plan::Thing* t = kinds.Find(type); if (!t || t->shape != plan::Shape::line || !(d >= .1 && d <= 10)) return false; trenches[type] = d; return true; } double TrenchOf(const std::string& type) { const auto i = trenches.find(type); return i == trenches.end() ? 0 : i->second; }
plan::Pen Pen() { return { pieces, kinds, ground, drawing }; } bool Tell(const PlanKind& k, std::string*) { return mod::Tell(&k) != 0; } bool Section(const PlanSection& s, std::string*) { return mod::Section(&s) != 0; } bool Form(const PlanForm& f, std::string*) { return mod::Form(&f) != 0; } bool Climb(const PlanClimb& c, std::string*) { return mod::Climb_(&c) != 0; } bool Tab(const plan::Tab& t, std::string* w) { return kinds.Tell(t, w); } bool Under(const std::string& t, const std::string& p, std::string* w) { (void)w; return mod::Under_(t.c_str(), p.c_str()) != 0; } void Warn(uint32_t id, const char* text) { mod::Warn(id, text); } void PriceFrom(double (*)(const char*)) {} std::vector<Line> Materials(const std::string&) { return {}; }
double Option(const PlanPiece& p, const char* key) { return mod::Option(&p, key); }
void Fill(const plan::Piece& p, PlanPiece* o) { *o = mod::Out(p); }
}
namespace world { void Again() { redrawn++; } }
namespace board { bool IsOpen() { return false; } void Show(bool) {} }
namespace bars { bool Tell(const PlanBar&, std::string*) { return false; } Bar* Find(const std::string&) { return nullptr; } void Take(Bar&, int) {} }
namespace menu { bars::Bar* Up() { return nullptr; } }
namespace build3d { bool IsOpen() { return opened != 0; } void Show(bool on) { if (!on) opened = 0; } bool Open(uint32_t id, bool) { plan::Plot s; if (!plan::PlotOf(host::pieces, id, &s)) return false; opened = id; return true; } uint32_t On() { return opened; } bool Aim(PlanAim*) { return false; } void Sketch(const double*, const double*, unsigned) {} }
// The game's eight colors of grade sticks, with its own rules for adding one
namespace game {
static GradeColor sticks[8]; static bool can_stake = true, readable = true; static Hold held = Hold::none; static int takes = 1 << 30, edits = 0;      // takes: how many more it accepts
bool CanStake() { return can_stake; } Hold SticksHeld(uintptr_t) { return held; } bool Edges(uintptr_t, double a[2], double b[2]) { a[0] = a[1] = -500; b[0] = b[1] = 500; return true; }
bool ReadSticks(uintptr_t, int c, GradeColor* out) { *out = sticks[c]; return readable; } bool StickRules(uintptr_t, float* gap, float* soft, int* hand) { *gap = .5f; *soft = 1; *hand = 0; return true; }
bool SetKind(uintptr_t, int c, bool road) { edits++; sticks[c].road = road; return true; }
bool PlantStick(uintptr_t, int c, float x, float z, float mark) { edits++; for (const GradeColor& o : sticks) for (int i = 0; i < o.count; i++) if (std::hypot(o.at[i].x - x, o.at[i].z - z) < .5f) return false; GradeColor& g = sticks[c]; if (g.count > 255 || takes-- <= 0) return false; if (!g.next) g.next = 1; g.at[g.count++] = { x, z, mark, mark, 0, g.next++ }; return true; }
bool PullStick(uintptr_t, int c, uint32_t id) { edits++; GradeColor& g = sticks[c]; for (int i = 0; i < g.count; i++) if (g.at[i].id == id) { for (int k = i; k + 1 < g.count; k++) g.at[k] = g.at[k + 1]; g.count--; return true; } return false; }
}
[[maybe_unused]] static bool Near(double a, double b) { return std::fabs(a - b) < 1e-6; }
