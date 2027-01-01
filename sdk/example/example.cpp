// An example of a mod that works with Planner. It brings a section of its own with a flag pole and strings of lights between them, and
// does the thinking while the player plans: how far a string reaches, how it sags, what it draws, and whether that is too much.
// You build a pole by standing at a planned one and pressing a key. Without Planner the mod still loads, and says so.
#include "../planner.h"
#include "modloader.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

static const char* const MOD = "planner_example"; static const char *const POLE = "example.flagpole", *const LIGHTS = "example.lights";
static const MLApi* ml; static const PlannerApi* planner;
static constexpr double REACH = 25, SOCKET = 2000;                 // meters, and the watts one socket gives

static bool Ends(const PlanPiece* p, PlanPiece* a, PlanPiece* b) { return planner->Piece(p->ends[0], a) && planner->Piece(p->ends[1], b); }
static double Metres(const PlanPiece& a, const PlanPiece& b) { return std::hypot(a.at[0] - b.at[0], a.at[2] - b.at[2]); }
static double Watts(const PlanPiece* p) { PlanPiece a, b; return Ends(p, &a, &b) ? std::floor(Metres(a, b)) * planner->Option(p, "bulb") : 0; }      // a bulb each meter

static int PoleNeeds(const PlanPiece*, PlanNeed* out, int most) { if (most < 1) return 0; strcpy_s(out[0].item, "steel_pipe_m"); out[0].amount = 8; return 1; }
static int Join(const char*, const PlanPiece* from, const PlanPiece* to, char* why, int n) {      // may the string go there?
    if (strcmp(to->type, POLE)) { snprintf(why, (size_t)n, "Lights go from one flag pole to another"); return 0; }
    if (from && Metres(*from, *to) > REACH) { snprintf(why, (size_t)n, "That is %.0f m. The most is %.0f m", Metres(*from, *to), REACH); return 0; }
    return 1;
}
static int Path(const PlanPiece* p, int strand, PlanPoint* out, int most) {      // where it hangs: Planner draws the hologram along it
    PlanPiece a, b; if (strand || most < 9 || !Ends(p, &a, &b)) return 0;
    const double m = Metres(a, b); for (int i = 0; i < 9; i++) { const double s = i / 8.; out[i] = { a.at[0] + (b.at[0] - a.at[0]) * s, a.at[1] + 7.5 + (b.at[1] - a.at[1]) * s - m * .2 * s * (1 - s), a.at[2] + (b.at[2] - a.at[2]) * s }; } return 9;
}
static int Facts(const PlanPiece* p, PlanFact* out, int most) { if (most < 1) return 0; strcpy_s(out[0].title, "Draws"); snprintf(out[0].text, sizeof out[0].text, "%.0f W", Watts(p)); return 1; }
static int LightNeeds(const PlanPiece* p, PlanNeed* out, int most) { PlanPiece a, b; if (most < 1 || !Ends(p, &a, &b)) return 0; strcpy_s(out[0].item, "light_string_m"); out[0].amount = Metres(a, b); return 1; }
static void Check() {                                              // all strings at once: what hangs together runs from one socket
    std::vector<PlanPiece> v((size_t)planner->Pieces(LIGHTS, nullptr, 0)); planner->Pieces(LIGHTS, v.data(), (int)v.size()); std::vector<char> seen(v.size(), 0);
    for (size_t i = 0; i < v.size(); i++) if (!seen[i]) {
        std::vector<size_t> run{ i }; seen[i] = 1; double sum = 0;
        for (size_t k = 0; k < run.size(); k++) { const PlanPiece& p = v[run[k]]; sum += Watts(&p); for (size_t j = 0; j < v.size(); j++) if (!seen[j] && (v[j].ends[0] == p.ends[0] || v[j].ends[0] == p.ends[1] || v[j].ends[1] == p.ends[0] || v[j].ends[1] == p.ends[1])) { seen[j] = 1; run.push_back(j); } }
        if (sum > SOCKET) { char s[96]; snprintf(s, sizeof s, "These lights draw %.0f W. One socket gives %.0f", sum, SOCKET); planner->Warn(v[i].id, s); }
    }
}
// A hot bar: things to place, and a tool of our own that draws in the world while it is in hand
static double from[3]; static bool measuring = false;
static void Taken(int) { measuring = false; }
static int ReadWall(const PlanAim* a, char* say, int n) {          // since version 4: a wall as it stands, for a mod that builds what is planned
    PlanPiece p; double s[3], foot[3], end[3]; if (planner->version < 4 || !planner->Piece(a->piece, &p) || !planner->Line(p.id, foot, end) || !planner->Size(&p, s)) { snprintf(say, (size_t)n, "Point at a wall"); return 0; }
    for (int i = 0; i <= 1; i++) { const double up = i * s[2], u[3] = { foot[0], foot[1] + up, foot[2] }, v[3] = { end[0], end[1] + up, end[2] }; planner->Sketch(u, v, 0x40FF80); }
    snprintf(say, (size_t)n, "%.2f m long, %.2f m high, %d openings", s[1], s[2], planner->Openings(p.id, nullptr, 0)); return 1;
}
static int Aim(int slot, const PlanAim* a, char* say, int n) {     // the slots without a kind: the tape, and the one that reads a wall
    if (slot == 4) return ReadWall(a, say, n);
    if (a->what == PLAN_AIM_NOTHING) { snprintf(say, (size_t)n, "Point at something"); return 0; }
    if (!measuring) { snprintf(say, (size_t)n, "Click where to measure from"); return 1; }
    planner->Sketch(from, a->at, 0xFFD040); snprintf(say, (size_t)n, "%.2f m", std::sqrt((a->at[0] - from[0]) * (a->at[0] - from[0]) + (a->at[1] - from[1]) * (a->at[1] - from[1]) + (a->at[2] - from[2]) * (a->at[2] - from[2]))); return 1;
}
static void Use(int slot, const PlanAim* a, int button) { if (slot != 3) return; measuring = button == 0; if (measuring) memcpy(from, a->at, sizeof from); }
static void AddBars() {
    const PlanSlot slots[] = { { nullptr, POLE }, { nullptr, LIGHTS }, { nullptr, "example.barrier" }, { "Tape measure", nullptr, nullptr, 0xE0B020 }, { "Read a wall", nullptr, nullptr, 0x40C070 } };
    PlanBar b{}; b.size = sizeof b; b.id = "example.bar"; b.title = "SDK example"; b.flags = PLAN_BAR_BUILD; b.slots = slots; b.slot_count = 5; b.taken = Taken; b.aim = Aim; b.use = Use; planner->Bar(&b);
    const PlanSlot foot[] = { { "Hammer", nullptr, nullptr, 0x9A6A3C }, { "Nails", nullptr, "120", 0x808890 } };      // one for on foot. Which slot is in hand is ours to say
    PlanBar w{}; w.size = sizeof w; w.id = "example.belt"; w.title = "Tool belt"; w.flags = PLAN_BAR_WORLD; w.slots = foot; w.slot_count = 2; planner->Bar(&w); planner->Pick("example.belt", 0);
}
static void Join() {                                               // from the first tick, so it does not matter which mod loads first
    planner = PlannerBind(); if (!planner) { ml->Log(MOD, "Planner is not installed: nothing to do"); return; }
    const PlanSection section = { "example", "SDK example", 0x3C9A8C, Check }; planner->Section(&section);
    PlanKind k{}; k.type = POLE; k.title = "Flag pole, 8 m"; k.about = "From the SDK example. Stand at a planned one and press the key to build it."; k.section = "example";
    k.shape = PLAN_THING; k.flags = PLAN_FREE; k.w = k.l = .4f; k.h = 8; k.step = 20; k.link = LIGHTS; k.needs = PoleNeeds; planner->Tell(&k);
    const PlanOption bulb = { "bulb", "Each bulb", "W", 5, 60, 5, 10 }; PlanKind l{}; l.type = LIGHTS; l.title = "String of lights"; l.about = "From the SDK example. Hangs between two flag poles."; l.section = "example";
    l.shape = PLAN_LINE; l.w = .06f; l.options = &bulb; l.option_count = 1; l.join = Join; l.path = Path; l.facts = Facts; l.needs = LightNeeds; planner->Tell(&l);
    if (planner->version >= 3) AddBars();
}
// Since version 6: a trench for the cable, 20 m to the north of where you stand and 60 cm deep, staked for Hold grade. The same key pulls the stakes again
static void Trench(const double me[3]) {
    const char* const key = "example.trench"; if (planner->Staked(key)) { planner->Unstake(key); ml->Toast("The stakes of the trench are pulled"); return; }
    const double a = planner->Ground(me[0], me[2] - 1), b = planner->Ground(me[0], me[2] - 21); const PlanPoint bottom[] = { { me[0], a - .6, me[2] - 1 }, { me[0], b - .6, me[2] - 21 } };
    PlanStakes s{}; s.size = sizeof s; s.key = key; s.name = "Cable trench"; s.kind = PLAN_STAKES_LINE; s.points = bottom; s.count = 2; char why[160]; ml->Toast(planner->Stake(&s, why, sizeof why) ? "The trench is staked" : why);
}
static void Tick(uintptr_t site) {
    static bool joined = false; if (!joined) { joined = true; Join(); }
    if (static bool on = false; planner && planner->version >= 3 && ml->KeyPressed(MOD, "belt")) planner->ShowBar("example.belt", on = !on);
    if (double at[3]; planner && planner->version >= 6 && *planner->Map() && ml->KeyPressed(MOD, "trench") && ml->PlayerPos(site, at)) Trench(at);
    double me[3]; if (!planner || !*planner->Map() || !ml->KeyPressed(MOD, "build") || !ml->PlayerPos(site, me)) return;
    // a real mod would now do the work in the world. Here we only say that it is done
    ml->Toast(planner->Built(POLE, me[0], me[2], 4) ? "The flag pole is up" : "No flag pole is planned here");
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH && (ml = MLBind()) != nullptr) { DisableThreadLibraryCalls(h); ml->Subscribe(MOD, ML_TICK, (void*)&Tick); }
    return TRUE;
}
