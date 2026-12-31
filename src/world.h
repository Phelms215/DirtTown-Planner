// Holograms: what is planned, drawn in the world where it will stand
#pragma once
#include "plan/solid.h"
#include <cstdint>
namespace world {
void Site();                                                       // another map: its models are loaded anew
void Draw(uintptr_t site);                                         // once for each picture
void Again();                                                      // something was switched on or off
// While building in 3D
void Building(bool on, plan::Seen seen);                           // shows the plan more solid, holograms or not, and only what `seen` lets through
void Ghost(const plan::Pieces* pieces, bool fine);                 // what is in hand, until told again. fine: it can go there. Null: nothing
void Mark(uint32_t id, unsigned color);                            // a bright line around this piece
void Lines(std::vector<std::pair<plan::Edge, unsigned>> lines);    // thin bright lines, until told again
}
