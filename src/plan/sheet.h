// Sheets: what a customer wants, as a drawing of theirs over the player's own. Nobody can change one here, it is in no list of materials and in no warning, and
// it is never saved: the mod that gave it gives it again. Knows nothing of the game, so test/ can try all of it alone
#pragma once
#include "solid.h"
#include <map>
#include <string>
#include <vector>

namespace plan {
enum class Mark { area, keep_out, strip, spot };
struct Marked { Mark kind = Mark::spot; std::string name, copy; std::vector<Point> points; double wide = 0, deep = 0; };      // copy: the kind of road it becomes in the player's own plan. A height that is no number: on the ground
struct Sheet { std::string id, title; std::vector<Marked> marks; bool Copies() const; };
using Sheets = std::map<std::string, Sheet>;
bool Right(const Sheet& s, std::string* why);                      // is it one that can be shown
struct Look3 { Solid solid; bool bad = false; };                   // bad: to be kept out of, so it is red
Look3 Seen3(const Marked& m, const Ground& g);                     // in the world: borders and edges follow the ground, a strip has its surface
std::vector<Point> Thin(const std::vector<Point>& way, double off);      // without the points that change it by less than this
int Copy(const Sheet& s, Pieces* all, const Catalog& c, const Ground& g, const std::string& drawing);      // its roads as pieces of the player's own. Returns how many
}
