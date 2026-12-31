// Hot bars: Planner's own, those of other mods, and what the player put on them. One is up at a time while building in 3D, and a mod can show one out in the world
#pragma once
#include "../sdk/planner.h"
#include "plan/kinds.h"
#include <string>
#include <vector>

namespace bars {
constexpr int SLOTS = 9;
struct Bar {
    std::string id, title; int flags = PLAN_BAR_BUILD; std::vector<plan::Slot> slots;      // always SLOTS of them. An empty one has no title and no type
    bool code = false, shown = false; int hand = -1;
    void (*taken)(int) = nullptr; int (*aim)(int, const PlanAim*, char*, int) = nullptr; void (*use)(int, const PlanAim*, int) = nullptr; void (*turn)(int, int) = nullptr;
};
bool Tell(const PlanBar& b, std::string* why);
std::vector<Bar*> Build();                                         // those for building in 3D: from data files, from code, and the player's own
Bar* Find(const std::string& id);
Bar& Up();                                                         // the one that is up while building
void Next(int way);
void Take(Bar& b, int slot);                                       // -1: nothing in hand
void Put(Bar& b, int slot, const std::string& type);               // the player puts a kind there, "" for nothing. It is kept
void Reset(Bar& b);                                                // as it came
bool Changed(const Bar& b);
const plan::Thing* Kind(const plan::Slot& s);                      // null: it is a tool, or empty, or the mod it is from is not here
std::string Title(const plan::Slot& s);
bool Empty(const plan::Slot& s);
// Draws one with its lower middle here. Returns the slot that is clicked, with the mouse free, or -1. right: it was the right button
int Draw(Bar& b, float x, float y, bool mouse, bool* right = nullptr);
void Picture(const plan::Slot& s, float x, float y, float size, float alpha = 1);      // of what is in a slot, in the window that is open
bool Shown();                                                      // is there one of those
void World();                                                      // those that a mod shows out in the world
}
