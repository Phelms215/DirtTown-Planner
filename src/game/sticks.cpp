#include "sticks.h"
#include "build.h"
#include <cmath>
#include <windows.h>

namespace game {
struct Edit { uint8_t color, what, pad[2]; uint32_t id; uint8_t road, more[3]; int32_t steps; float x, z, mark; };      // what: 0 plant, 1 pull, 3 read as a road or a pad
struct Rules { float step, repeat, rate, fast_after, fast_rate, reach, pick, gap, soft; };
struct Head { uint8_t road; uint32_t next; uintptr_t at; uint64_t count, room; };
static_assert(sizeof(Edit) == 0x1C && sizeof(Head) == 0x20 && sizeof(GradeStick) == 0x18);
// The bytes go as far as the last place we rely on: they name the offsets themselves, so these are checked along with them
struct SticksOf { const char* id; uint32_t colors; bool inside; uint32_t rules, in_hand, take; Routine edit, apply, valid, guest, nearest; };      // colors: of the site. inside: they lie in it, and not behind a pointer there
static const SticksOf kSticks[] = {
    { "8bc760ee0dcf", 0x1650, true, 0x42C, 0x408, 0x163BA,
      { 0x11C54D0, "415741564154555756534881ec60010000c5f811b42450010000488d050fe5c7000fb63a4889cb4889d680b9ba630100000f858100000080b9b8630100000f859c000000488d937c1a0000488d8b501600004989f0e816623cff" },
      { 0x11C4FD0, "4157415641554154555756534881ecc8000000c5f811b42490000000c5f811bc24a0000000c578118424b00000000fb632440fb6a1ba630100" },
      { 0x58B740, "41565756534883ec78c5f811742430c5f8117c2440c57811442450c578114c24" },
      { 0x11C54A0, "0fb681b863010084c074200fb6815c1a000084c0741531c080b9395b010000750a0fb6814063010083f001c3" },
      { 0x11C6CA0, "4883ec28c5fa101d18d2c7004881c150160000e8e8533cff4883c428c3" } },
    { "d92831bb5c11", 0x910, false, 0x42C, 0x408, 0x121C2,
      { 0x10B00C0, "4157415641554154555756534881ec58010000488d056660b7000fb63a4889cb4889d680b9c2210100000f8588000000488b891009000080bbc0210100000f859c000000488d912c0400004989f0e80d7750ff" },
      { 0x10AFC00, "4157415641554154555756534881ecc8000000c5f811b42490000000c5f811bc24a0000000c578118424b0000000440fb6220fb6b9c22101004489e54889ce48" },
      { 0x5B7820, "41565756534883ec78c5f811742430c5f8117c2440c57811442450c578114c24" },
      { 0x10B0080, "0fb681c021010084c07427488b81100900000fb6800c04000084c0741531c080b9281a010000750a0fb6814821010083f001c3" },
      { 0x10B1290, "4883ec28c5fa101db855b700488b8910090000e8b86e50ff4883c428c3" } },
};
static const MLApi* ml; static const SticksOf* S;
bool FindSticks(const MLApi* api, const char* mod) {
    ml = api; S = nullptr; for (const SticksOf& s : kSticks) if (api->game_id && !strcmp(s.id, api->game_id)) S = &s;
    if (!S) { api->Log(mod, "stakes cannot be set: this version of the game (%s) is not known yet", api->game_id ? api->game_id : ""); return false; }
    for (const Routine* r : { &S->edit, &S->apply, &S->valid, &S->guest, &S->nearest }) if (!Matches(api->game, *r)) { api->Log(mod, "stakes cannot be set: the game's routine for grade sticks at %x is not what was expected", r->rva); S = nullptr; return false; }
    return true;
}
bool CanStake() { return S != nullptr; }
static uintptr_t Colors(uintptr_t site) { return S->inside ? site + S->colors : At<uintptr_t>(site + S->colors); }
static bool ReadBody(uintptr_t site, int color, GradeColor* out) {
    const uintptr_t all = Colors(site); if (!all) return false; const Head h = At<Head>(all + (uintptr_t)color * sizeof(Head)); if (h.road > 1 || h.count > 256 || h.room < h.count || h.room > 1 << 20 || (h.count && !h.at)) return false;
    out->road = h.road != 0; out->next = h.next; out->count = (int)h.count; if (h.count) memcpy(out->at, (const void*)h.at, (size_t)h.count * sizeof(GradeStick)); return true;
}
bool ReadSticks(uintptr_t site, int color, GradeColor* out) {
    if (!S || !site || color < 0 || color > 7) return false; __try { if (!ReadBody(site, color, out)) return false; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    for (int i = 0; i < out->count; i++) if (const GradeStick& s = out->at[i]; s.id >= out->next || !std::isfinite(s.x) || !std::isfinite(s.z) || !std::isfinite(s.mark) || std::fabs(s.x) > 2e5f || std::fabs(s.z) > 2e5f) return false;
    return true;
}
bool StickRules(uintptr_t site, float* gap, float* soft, int* in_hand) {
    if (!S || !site) return false; Rules r; int hand;
    __try { const uintptr_t all = Colors(site); if (!all) return false; r = At<Rules>(all + S->rules); hand = At<int>(all + S->in_hand); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    if (!(r.gap >= 0 && r.gap <= 10) || !(r.soft >= 0 && r.soft <= 50) || !(r.step > 0 && r.step < 5)) return false;
    *gap = r.gap; *soft = r.soft; *in_hand = hand >= 0 && hand < 8 ? hand : -1; return true;
}
Hold SticksHeld(uintptr_t site) {
    __try { if (At<uint8_t>(site + S->take)) return Hold::take; return reinterpret_cast<bool (*)(uintptr_t)>(ml->game + S->guest.rva)(site) ? Hold::guest : Hold::none; } __except (EXCEPTION_EXECUTE_HANDLER) { return Hold::guest; }
}
static bool Do(uintptr_t site, const Edit& e) { if (!S || !site || e.color > 7) return false; __try { return reinterpret_cast<bool (*)(uintptr_t, const Edit*)>(ml->game + S->edit.rva)(site, &e); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
bool SetKind(uintptr_t site, int color, bool road) { Edit e{}; e.color = (uint8_t)color; e.what = 3; e.road = road; return Do(site, e); }
bool PlantStick(uintptr_t site, int color, float x, float z, float mark) { if (!std::isfinite(x) || !std::isfinite(z) || !std::isfinite(mark)) return false; Edit e{}; e.color = (uint8_t)color; e.x = x; e.z = z; e.mark = mark; return Do(site, e); }
bool PullStick(uintptr_t site, int color, uint32_t id) { Edit e{}; e.color = (uint8_t)color; e.what = 1; e.id = id; return Do(site, e); }
}
