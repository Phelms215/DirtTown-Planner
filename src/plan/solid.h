// Pieces as solid shapes: how big each one is, what it looks like, and which one somebody looks at. For building in 3D, and for the
// holograms of what has no model of its own. Knows nothing of the game, so test/ can try all of it alone.
#pragma once
#include "gaps.h"
#include "kinds.h"
#include "layout.h"
#include "mesh.h"
#include "pieces.h"
#include <functional>
#include <vector>

namespace plan {
struct V3 { double x = 0, y = 0, z = 0; };
inline V3 operator+(V3 a, V3 b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
inline V3 operator-(V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
inline V3 operator*(V3 a, double k) { return { a.x * k, a.y * k, a.z * k }; }
inline double Dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// A line that stands upright, as it stands. way: from a to b, a metre long and level
struct Wall { uint32_t id = 0; const Thing* t = nullptr; V3 a, b, way; double m = 0, thick = 0, high = 0; double Along(double x, double z) const { return (x - a.x) * way.x + (z - a.z) * way.z; } double Off(double x, double z) const { return (x - a.x) * way.z - (z - a.z) * way.x; } };
bool Stands(const Piece& p, const Pieces& all, const Catalog& c, Wall* out);      // false: it is no upright line
std::vector<Wall> Walls(const Pieces& all, const Catalog& c);
struct Hole { uint32_t id; double from, to, low, high; };         // along the wall, and up from its foot
bool Fits(const Wall& w, const Thing& t, const Piece& p, Hole* out);      // is this opening in this wall
bool Reaching(const Wall& w, const Pieces& all, const Catalog& c, V3* from, V3* to);      // its foot from one end to the other as it is drawn: through the corner where it meets another
std::vector<Hole> Holes(const Wall& w, const Pieces& all, const Catalog& c, uint32_t but = 0);

bool Behind(const Thing& t, const Piece& p, const Pieces& all, const Catalog& c, Wall* w, double* side);      // the wall that this one covers. side: 1 or -1, which side of it
void Band(const Thing& t, const Piece& p, const Wall& w, double* low, double* high);      // from what height to what height it covers it: its options "from" and "up", 0 for all of it
struct Edge { V3 a, b; };
struct Strip { double from, to, low, high; };                     // a solid part of a wall: along it, and up from its foot. Of a floor: along its width, and along its length, from its corner
struct Solid { std::vector<Face> faces; std::vector<Edge> edges; };       // in the world
Solid Shape3(const Piece& p, const Pieces& all, const Catalog& c);        // a box of its size, a wall with its openings, a floor with those for its stairs, or what its mod says
struct Form { Solid solid; Wall wall; bool stands = false; std::vector<Strip> strips; std::vector<Point> way; V3 lo, hi; };      // the same with what pointing needs. stands: it is a wall. way: of a line. lo, hi: all of it lies between
const Form& Kept(const Piece& p, const Pieces& all, const Catalog& c);    // worked out once, and kept until the plan or the kinds change. Only for pieces that are in `all`

struct Ray { V3 from, way; };                                     // way: a metre long
struct Hit { uint32_t piece = 0; bool ground = false; V3 at, out; double away = 0; };      // out: which way the face looks
using Seen = std::function<bool(const Piece&)>;
uint32_t Toward(const Ray& r, const Pieces& all, const Catalog& c, double reach, const Seen& takes);      // the thing nearest to the middle of the view, for joining lines. 0: none is near it
bool Level(const Ray& r, double y, double reach, V3* out);        // where one looks at this height. false: nowhere near
bool Cast(const Ray& r, const Pieces& all, const Catalog& c, const Ground& g, double reach, const Seen& seen, Hit* out);
}
