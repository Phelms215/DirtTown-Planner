// Moving what really stands on the map while flying over it: point at a thing, click, point elsewhere, click. No crane, no truck
#pragma once
#include "plan/solid.h"
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
namespace things {
bool On();
void Set(bool on);                                                // off: what was taken up stays where it is
bool Let();                                                       // lets go of what was taken up. false: there was nothing
void Site();                                                      // another map
void Tick(uintptr_t site);                                        // sets down what was decided on in a picture
bool Undo();                                                      // the last one goes back. false: there is none
// In each picture. turn: steps of 15 degrees. name: what is pointed at or taken up. false: it cannot go there
bool Point(const plan::Ray& eye, double reach, bool click, bool right, int turn, std::vector<std::pair<plan::Edge, unsigned>>* lines, std::string* say, std::string* name);
}
