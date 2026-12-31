// Hot bars of other mods. While building in 3D each has a tab of its own in the menu, see menu.h, and a mod can show one out in the world
#pragma once
#include "../sdk/planner.h"
#include "plan/kinds.h"
#include <string>
#include <vector>

struct ImDrawList;
namespace bars {
constexpr int SLOTS = 9;
struct Bar {
    std::string id, title; int flags = PLAN_BAR_BUILD; std::vector<plan::Slot> slots;      // SLOTS of them at most
    bool code = false, shown = false; int hand = -1;
    void (*taken)(int) = nullptr; int (*aim)(int, const PlanAim*, char*, int) = nullptr; void (*use)(int, const PlanAim*, int) = nullptr; void (*turn)(int, int) = nullptr;
};
bool Tell(const PlanBar& b, std::string* why);
std::vector<Bar*> Build();                                         // those for building in 3D: from data files, and from code
unsigned Changes();                                                // another number when one of them came, went or changed
Bar* Find(const std::string& id);
void Take(Bar& b, int slot);                                       // -1: nothing in hand
const plan::Thing* Kind(const plan::Slot& s);                      // null: it is a tool, or empty, or the mod it is from is not here
std::string Title(const plan::Slot& s);
bool Empty(const plan::Slot& s);
float Side();                                                      // of a slot, in pixels
bool One(ImDrawList* dl, const plan::Slot& s, float x, float y, const char* key, bool hand, bool mouse);      // draws a slot. true: the mouse is over it, when mouse says it is free
bool Shown();                                                      // is there one of those
void World();                                                      // those that a mod shows out in the world
}
