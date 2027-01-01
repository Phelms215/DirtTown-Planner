// "Set the stakes": the game's own grade sticks at the planned heights, for the player's Hold grade or a hired hand to grade to
#pragma once
#include "plan/survey.h"
#include <cstdint>
#include <string>
#include <vector>
namespace stakes {
extern plan::Book book;                                           // which sticks are ours. host keeps it in the plan's file
constexpr double MARGIN = 1;                                      // how far outside a building its stakes stand, in meters
bool Can();                                                       // false: not on this version of the game
void Site();                                                      // another map
void Tick(uintptr_t site);                                        // a few sticks at a time
void Saved();                                                     // the game was saved
bool Busy();                                                      // some are still on their way
// For roads, foundations and pads among these. Those that were set for them before are pulled first. false: `say` is why nothing was done
bool Set(const std::vector<uint32_t>& picked, std::string* say, double lower = 0);      // lower: how far under the top of a road its marks are, for the ground its stone goes on
int Standing(const std::vector<uint32_t>& picked);                // how many of ours stand there as they were set
void Pull(const std::vector<uint32_t>& picked);
struct Row { std::string title; std::vector<uint32_t> ids; std::string key; };
std::vector<Row> Lost();                                          // those whose road or building is not on the plan any more, and other mods'
// Another mod's: a line or an outline with heights, under a name of its own
bool Tell(const std::string& key, const std::string& name, const std::vector<plan::Point>& at, bool road, std::string* say);
int Called(const std::string& key);
int PullCalled(const std::string& key);                           // how many will be pulled
}
