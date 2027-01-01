// The game's own grade sticks: eight colors of up to 256 each. Read as they lie in memory, added and pulled with the routine the game's own click uses,
// which checks them, works out the surface again and tells the other players. All of it on the game's main thread
#pragma once
#include "../../third_party/modloader/modloader.h"
#include <cstdint>
namespace game {
struct GradeStick { float x, z, mark, base; int32_t steps; uint32_t id; };      // the game's own layout. mark: the height it shows, in the world's meters
struct GradeColor { bool road; uint32_t next; int count; GradeStick at[256]; };      // next: the id the next one gets
bool FindSticks(const MLApi* api, const char* mod);               // once, at the start. false: not on this version, and the log says so
bool CanStake();
bool ReadSticks(uintptr_t site, int color, GradeColor* out);       // false: it does not look as it should
bool StickRules(uintptr_t site, float* gap, float* soft, int* in_hand);      // how close two may be, how far a bend in the slope is rounded, and the color the player has in hand
enum class Hold { none, guest, take };                             // why nothing can be set now: the host of the game decides, or a recorded take is playing
Hold SticksHeld(uintptr_t site);
bool SetKind(uintptr_t site, int color, bool road);                // these three are for the tick only
bool PlantStick(uintptr_t site, int color, float x, float z, float mark);
bool PullStick(uintptr_t site, int color, uint32_t id);
}
