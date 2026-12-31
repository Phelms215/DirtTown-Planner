// More than a straight line: a rectangle, a circle or an arc, of walls, roads, curbs or lines. Knows nothing of the game, so test/ can try it alone.
#pragma once
#include "edit.h"
#include "raise.h"
#include <vector>

namespace plan {
enum class Sweep { line, box, circle, arc };
size_t Clicks(Sweep s);                                            // how many places one points at. A circle: its middle, then how wide. An arc: both ends, then how far it bends
struct Outline { std::vector<V3> p; bool closed = false; double m = 0, r = 0; };      // m: how long it is in all. r: of a circle or an arc
// yaw: which way the sides of a rectangle run. piece: a bend is made of straight ones this long at most, and of `least` or more for a full circle
Outline Trace(Sweep s, const std::vector<V3>& at, double yaw, double piece, int least);
std::vector<std::vector<Dot>> Ways(Sweep s, const std::vector<V3>& at, double yaw);      // the same for a road or a line, each to be laid by itself. They meet at their ends: what is laid first is what the next one joins
int Enclose(Pen& p, const Thing& t, const Outline& o, std::string* why);      // upright ones along it. Returns how many
int LayAll(Pen& p, const Thing& t, const std::vector<std::vector<Dot>>& ways, std::string* why);
// Where two stretches of road meet at an angle their outer corners leave a gap. ways: from there along each, level and of length 1. wide: half of each road.
// x and z: both outer corners, seen from there, in the order in which the triangle looks up. false: they go straight on
bool Wedge(V3 way0, double wide0, V3 way1, double wide1, V3* x, V3* z);
// A pipe or a wire through a building: from one place to the next with square corners, up or down first. yaw: which way the walls run. straight: no corners
std::vector<V3> Square(V3 a, V3 b, double yaw, bool straight);
int LayRun(Pen& p, const Thing& t, const std::vector<V3>& at, std::string* why);
}
