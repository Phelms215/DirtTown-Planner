// An example of a mod that works with Planner: it adds a kind from code, and hangs a little job on it. You build a flag pole by
// standing at one that is planned and pressing a key. Without Planner the mod still loads, and says so.
#include "../planner.h"
#include "modloader.h"
#include <cstring>

static const char* const MOD = "planner_example";
static const MLApi* ml; static const PlannerApi* planner;

static int Needs(const PlanPiece*, PlanNeed* out, int most) {      // what one takes, for the list of materials
    if (most < 1) return 1;
    strcpy_s(out[0].item, "steel_pipe_m"); out[0].amount = 8; return 1;
}
static void Join() {                                               // from the first tick, so it does not matter which mod loads first
    planner = PlannerBind(); if (!planner) { ml->Log(MOD, "Planner is not installed: nothing to do"); return; }
    PlanKind k{}; k.type = "example.flagpole"; k.title = "Flag pole, 8 m"; k.about = "From the SDK example. Stand at a planned one and press the key to build it."; k.layer = "site";
    k.shape = PLAN_THING; k.flags = PLAN_FREE; k.w = k.l = .4f; k.h = 8; k.step = 10; k.needs = Needs; planner->Tell(&k);
}
static void Tick(uintptr_t site) {
    static bool joined = false; if (!joined) { joined = true; Join(); }
    double me[3]; if (!planner || !*planner->Map() || !ml->KeyPressed(MOD, "build") || !ml->PlayerPos(site, me)) return;
    // a real mod would now do the work in the world. Here we only say that it is done
    ml->Toast(planner->Built("example.flagpole", me[0], me[2], 4) ? "The flag pole is up" : "No flag pole is planned here");
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why == DLL_PROCESS_ATTACH && (ml = MLBind()) != nullptr) { DisableThreadLibraryCalls(h); ml->Subscribe(MOD, ML_TICK, (void*)&Tick); }
    return TRUE;
}
