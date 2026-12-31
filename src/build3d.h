// Building in 3D: one flies over the site with a hot bar and puts foundations, walls, openings and roofs where one looks, as holograms
#pragma once
#include "../sdk/planner.h"
#include <cstdint>
namespace build3d {
bool IsOpen();
void Show(bool on);
void Site();                                                       // another map
void Window(uintptr_t site);                                       // in the game's own window frame
bool Aim(PlanAim* out);                                            // where the player points. false: they do not build in 3D
void Sketch(const double a[3], const double b[3], unsigned color); // a line for this picture only
}
