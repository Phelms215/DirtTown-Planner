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
// A pipe or a wire through a building: from one place to the next with square corners. from, to: which way the wall, floor or ceiling looks that it lies on at both ends, when that is known. On a wall it
// goes up or down first and then along it, over a floor and below a ceiling first along that, and around the corner of two walls it stays on both. Otherwise yaw says which way the walls run. straight: no corners
std::vector<V3> Square(V3 a, V3 b, double yaw, bool straight, V3 from = {}, V3 to = {});
V3 Beside(const Thing& t, const Hit& h, const Pieces& all, const Catalog& c, V3* out);      // the middle of a pipe or a wire at what one points at: on its surface, or at the middle of an outlet or a sink. out: which way the wall there looks, all 0 when that is not known
int LayRun(Pen& p, const Thing& t, const std::vector<V3>& at, std::string* why);
}
