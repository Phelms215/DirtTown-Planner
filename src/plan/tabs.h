// The menu while building in 3D: two rows of tabs, and what is under each. Knows nothing of the game, so test/ can try it alone.
#pragma once
#include "kinds.h"
#include <string>
#include <vector>

namespace plan {
struct Sub { std::string path, title; std::vector<std::string> types; };      // path: "exterior/stairs"
struct Group { std::string id, title; std::vector<Sub> subs; };
// Only tabs with something in them. What says no place of its own comes under a tab with the name of its section
std::vector<Group> Menu(const Catalog& c);
std::string Place(const Thing& t);                                 // where it is first in the menu. That tab is the one that hides it
}
