// What Planner itself brings to the list: roads, the gravel pad and the parts of a building. It has only sdk/planner.h to work with, as any other mod has.
// The rest of Site needs no code: it is in mod/planner.planner.toml.
#pragma once
#include <string>
#include "../../sdk/planner.h"

namespace own { void Start(const PlannerApi* planner); void House(const PlannerApi* planner); double Layers(const std::string& type);                            // how thick a road is, asphalt and stone: the ground under it is that much lower than its top. 0: not ours
}      // House: in house.cpp, Start calls it
