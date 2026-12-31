// The menu at the foot of the screen while building in 3D: a row of tabs, a second row of what is in the one that is picked, and the pictures under that
#pragma once
#include "bars.h"
#include "plan/kinds.h"
#include <string>
#include <vector>

namespace menu {
struct Sub { std::string path, title; std::vector<plan::Slot> slots; bars::Bar* bar = nullptr; };      // bar: the hot bar of another mod, with its tools
struct Group { std::string id, title; std::vector<Sub> subs; };
const std::vector<Group>& All();
bars::Bar* Up();                                                   // when the tab that is open is a hot bar. Null: it is none
int Hand();                                                        // the slot in hand, from 0. -1: none
const plan::Slot* Held();                                          // null: nothing in hand
void Take(int slot);                                               // -1: empty hand
void Step(int way);                                                // the next picture, or the one before
void Number(int n);                                                // 1 to 9, of those one sees
void Next(int way);                                                // the next tab of the second row, and on into the next of the first
void NextGroup(int way);
bool Go(const std::string& type);                                  // to where this kind is, and takes it. false: it is nowhere in the menu
bool Favorite(const std::string& type);
void Favorite(const std::string& type, bool on);
struct Said { float top = 0; bool took = false, over = false; const plan::Slot* on = nullptr; };      // top: of the whole menu. took: a picture was clicked. over: the mouse is on it. on: the picture below the mouse
Said Draw(float x, float y, float wide, bool mouse);               // with its lower middle here
// A word to click on, with its key. Returns whether it was clicked. x goes on by its width
bool Word(ImDrawList* dl, float* x, float y, const char* text, const char* key, bool on, bool mouse, bool live = true);
float WordHigh();
}
