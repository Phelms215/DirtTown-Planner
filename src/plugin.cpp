// Planner: plan on a map what you are going to build, and see them in the world before you build them.
#include "board.h"
#include "controls.h"
#include "game/game.h"
#include "host.h"
#include "own/own.h"
#include "world.h"
#include "off.h"
#include "game/build.h"
#include <cstring>
#include <string>

using host::MOD; using host::ml;
extern "C" const PlannerApi* PlannerGet(int version);           // in api.cpp, the same one every other mod gets
static std::string folder;
// The loader guards each of these as well. What is caught here is said once, and the game goes on
static void Site(uintptr_t site) { host::Site(site); world::Site(); board::Site(); }
static void Tick(uintptr_t site) {
    static uintptr_t was = 0; static std::string file; static unsigned n = 0; static bool started = false;
    if (!started) { started = true; host::Start(folder); own::Start(PlannerGet(PLANNER_API)); }
    if (site != was || n++ % 30 == 0) { std::string f, s, t; const bool map = game::SiteFiles(site, &f, &s, &t); if (!map) f.clear(); if (site != was || f != file) { was = site; file = f; Site(site); } }
    if (host::map.empty()) return;
    double at[3]; if (ml->PlayerPos(site, at)) memcpy(host::me, at, sizeof at);
    host::Tick(site);
    const bool open = ml->KeyPressed(MOD, "open"), see = ml->KeyPressed(MOD, "holograms");      // F6 is heard with Shift held as well, so Shift + F6 would be both
    if (ml->KeyPressed(MOD, "controls")) controls::Toggle(board::IsOpen());
    if (open && !see) board::Show(!board::IsOpen());
    if (see) { host::holograms = !host::holograms; host::ViewChanged(); ml->Toast(host::holograms ? "Holograms on" : "Holograms off"); }
}
static void Frame(uintptr_t site) { board::Window(site); }

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h); const MLApi* api = MLBind(); if (!api) return TRUE;
    if (api->version < 5) { api->Log(MOD, "off: it needs Dirt Town Mod Loader 4.0 or newer"); return TRUE; }
    wchar_t at[MAX_PATH] = L""; GetModuleFileNameW(h, at, MAX_PATH); if (wchar_t* cut = wcsrchr(at, L'\\')) *cut = 0;
    char u[MAX_PATH * 3] = ""; WideCharToMultiByte(CP_UTF8, 0, at, -1, u, sizeof u, nullptr, nullptr); folder = u; for (char& c : folder) if (c == '\\') c = '/';
    if (!game::Init(api, MOD, world::Draw)) { off::Say(api, MOD, "Planner", FindBuild(api->game_id)); return TRUE; }
    ml = api; ml->Subscribe(MOD, ML_TICK, (void*)&Tick); ml->Subscribe(MOD, ML_FRAME, (void*)&Frame);
    return TRUE;
}
