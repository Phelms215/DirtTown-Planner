// The sums behind Planner's own roads: a smooth curve, a grade a truck can climb, and how much dirt that moves.
// Part of the Roads section, not of Planner: src/plan knows nothing of it.
#pragma once
#include <functional>
#include <vector>

namespace road {
using Ground = std::function<double(double x, double z)>;
struct Along { double x, z, ground, y; };                          // y given to Lay: its height where it joins on, else not a number
struct Dirt { double dig = 0, fill = 0; };                         // m3
struct Course { std::vector<Along> p; double length = 0, steepest = 0; Dirt dirt; };
struct Stretch { size_t a, b; double m, most; };                   // between two points: how long, and the steepest it may be
void Grade(std::vector<double>& y, const std::vector<char>& fixed, const std::vector<Stretch>& way);      // evens out the heights until no stretch is too steep
void Strip(const Ground& g, double wide, double ax, double ay, double az, double bx, double by, double bz, Dirt* d);      // to bring the ground level with it
Course Lay(const std::vector<Along>& points, double wide, double grade, const Ground& g);
}
