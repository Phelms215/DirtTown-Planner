// Where things go when a player draws: snapping, rows, roads and pipes, and what is wrong with a plan.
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
double Height(const Thing& t, const Spot& s, const Ground& g);     // the highest ground under it, 0 off the map

const Piece* PadUnder(const Thing& t, double x, double z, const Pieces& all, const Catalog& c, uint32_t self = 0);      // the pad this would stand on, or null
double Foot(const Thing& t, const Spot& s, const Pieces& all, const Catalog& c, const Ground& g, uint32_t self = 0);      // on top of the pad that is there, or on the ground
struct Along { double x, z, ground, y; };
struct Course {                                                    // a road or a buried pipe, worked out
    std::vector<Along> p;
    double length = 0, cut = 0, fill = 0, most = 0;                // m, m3, m3, and the furthest it is from the ground
    double steepest = 0;                                           // of what was laid out, rise over run
    bool off = false;                                              // part of it is off the map
    uint32_t first = 0, last = 0;                                  // pieces it joins on to at its ends
    uint32_t first_line = 0, last_line = 0;                        // or lines it joins somewhere along their way
};
struct Stretch { size_t a, b; double m, most; };                   // between two heights: how long, and the steepest it may be
void Grade(std::vector<double>& y, const std::vector<char>& fixed, const std::vector<Stretch>& way);      // evens out the heights until no stretch is too steep
std::vector<size_t> Bends(const std::vector<Along>& v);            // which of these a pipe needs a bend at to stay within a hand of them all. The two ends always
// A road: a curve through the points, evened out until no part is steeper than its kind allows
Course Road(const Thing& t, const std::vector<Dot>& points, const Pieces& all, const Ground& g);
// A buried pipe or cable: from point to point, bending on the way where the ground does. A drain keeps falling from its first point to its last
Course Pipe(const Thing& t, const std::vector<Dot>& points, const Pieces& all, const Ground& g, double join);

struct Dirt { double dig = 0, fill = 0; };                         // m3, by the ground as it is now
Dirt Earth(const Thing& t, const Piece& p, const Pieces& all, const Ground& g);      // to bring the ground level with a road or a pad
double LineEnd(const Pieces& all, const Thing& t, const Piece& line, int end);      // how high a buried line's pipe lies at one end
struct Warning { std::string text; double x, z; };
std::vector<Warning> Check(const Catalog& c, const Pieces& all, const Ground& g);
bool Covers(const Thing& t, const Piece& p, double x, double z, double more);      // is this point on it
extern const char* const POINT;                                    // the type of the plain points roads and pipes run through
}
