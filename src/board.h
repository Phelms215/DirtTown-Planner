// The drawing board: the map, the list of things to plan, materials, warnings and blueprints
#pragma once
#include <cstdint>
namespace board {
bool IsOpen();
void Show(bool on);
void Site();                                                       // another map
void Window(uintptr_t site);                                       // in the game's own window frame
}
