// What Planner itself brings to the list: roads and the gravel pad. It has only sdk/planner.h to work with, as any other mod has.
// Buildings and the rest of Site need no code: they are in mod/planner.planner.toml.
#pragma once
#include "../../sdk/planner.h"

namespace own { void Start(const PlannerApi* planner); }
