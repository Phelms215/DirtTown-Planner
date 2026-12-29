// The few things Planner asks of the game: where you are, what the ground is like, and drawing a model in the world.
// It only reads the game's world and never changes it. All of it runs on the game's main thread.
#pragma once
#include "../../third_party/modloader/modloader.h"
#include "build.h"
#include <string>

struct Pose { float x[4], y[4], z[4], pad[4]; double at[4]; };     // the game's own layout: left, up, forward, place
static_assert(sizeof(Pose) == 0x60);

namespace game {
bool Init(const MLApi* api, const char* mod, void (*on_draw)(uintptr_t site));      // false: this version of the game is not known. The log says so
bool SiteFiles(uintptr_t site, std::string* file, std::string* save, std::string* title);      // the open map's file, the player's save of it and its name. false on the main menu
bool Look(uintptr_t site, float* yaw);                             // which way the player on foot looks. false when seated
float Ground(uintptr_t site, double x, double z);                  // height in metres; not a number off the map
struct Top { float height; int material; bool water; };
bool Surface(uintptr_t site, double x, double z, Top* out);        // the same with what it is made of. false off the map
bool Edges(uintptr_t site, double least[2], double most[2]);          // the map's own edges, x and z
int Material(uintptr_t site, const char* name);                    // its number on this map, or -1
size_t Machines(uintptr_t site);
bool Where(uintptr_t site, size_t machine, double xyz[3]);
int LoadModel(uintptr_t site, const char* path);                   // -1: it did not load. The game keeps one for each path
void Draw(uintptr_t site, int model, const Pose& at, float glow = 3.6f, float through = 0);      // through: how much one sees through it, 0 to 1.              // only from on_draw. The pose's axes may be longer than 1: that stretches it
}
