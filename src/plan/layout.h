// Where things go when a player draws: snapping, rows, and the way of lines and roads.
// Knows nothing of the game: the ground comes in as a function, so test/ can try all of it alone.
#pragma once
#include "kinds.h"
#include "pieces.h"
#include <functional>
#include <string>
#include <vector>

namespace plan {
using Ground = std::function<double(double x, double z)>;          // height in metres; not a number off the map
struct Spot { double x = 0, z = 0; float yaw = 0; };
struct Dot { double x, z; };

// One thing at the mouse: on the ground's grid, or flush against another of its sort. near_: how close counts, in metres
Spot Snap(const Thing& t, double x, double z, float yaw, const Pieces& all, double near_);
// A row from one point to another: side by side, or evenly spread when the kind has a step
std::vector<Spot> Row(const Thing& t, Dot from, Dot to, float yaw, const Pieces& all, double near_);
// Things that lie flat and side by side fill a rectangle: pads, gravel
std::vector<Spot> Fill(const Thing& t, Dot from, Dot to, const Pieces& all, double near_);
bool Flat(const Thing& t);                                         // a pad or gravel: dragging makes a bigger one, and all of it lies at one height
double Height(const Size& e, const Spot& s, const Ground& g);      // the highest ground under it, 0 off the map

bool Bears(const Thing& t);                                        // things stand on it: a pad, or a foundation
const Piece* PadUnder(const Thing& t, double x, double z, const Pieces& all, const Catalog& c, uint32_t self = 0);      // the pad this would stand on, or null
double Foot(const Thing& t, const Spot& s, const Pieces& all, const Catalog& c, const Ground& g, uint32_t self = 0, const Size* size = nullptr);      // on top of the pad that is there, or on the ground
struct Along { double x, z, ground, y; };
struct Course {                                                    // the way of a line or road that is being drawn
    std::vector<Along> p; double length = 0; std::string say;      // say: what its mod tells the player about it
    bool off = false;                                              // part of it is off the map
    uint32_t first = 0, last = 0;                                  // pieces it joins on to at its ends
    uint32_t first_line = 0, last_line = 0;                        // or lines it joins somewhere along their way
};
// Through these places. join: how close counts as joining on, in metres. draft: a piece with the options the player has set
Course Way(const Thing& t, const Piece& draft, const std::vector<Dot>& points, const Pieces& all, const Catalog& c, const Ground& g, double join);
struct Warning { std::string text; double x, z; };
std::vector<Warning> Check(const Catalog& c, const Pieces& all);
bool Covers(const Thing& t, const Piece& p, double x, double z, double more);      // is this point on it
bool Shares(const Piece& point, const Thing& t, const Pieces& all, const Catalog& c);      // may an upright line of this kind end at this plain point: one of its own section, or the end of any other wall
extern const char* const SITE;                                     // the type of a site, see sites.h. Nothing joins on to one
extern const char* const POINT;                                    // the type of the plain points lines and roads run through
}
