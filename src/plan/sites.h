// Sites: rectangles with a name, to build on one piece of ground in 3D. A site is kept as a piece of a type of its own, so it is saved, undone and
// redone as all else is. It is on no drawing and has no kind, so nothing that asks for one ever meets it.
#pragma once
#include "solid.h"
#include <string>
#include <vector>

namespace plan {
struct Plot { uint32_t id = 0; std::string name; double x0 = 0, z0 = 0, x1 = 0, z1 = 0; double W() const { return x1 - x0; } double L() const { return z1 - z0; } };
bool ReadPlot(const Piece& p, Plot* out);                          // false: it is no site
bool PlotOf(const Pieces& all, uint32_t id, Plot* out);
std::vector<Plot> Plots(const Pieces& all);
std::string PlotName(const Pieces& all);                           // the first "Site 1" that is free
uint32_t SetPlot(Pieces& all, Plot p, std::string* why = nullptr); // id 0: a new one, which gets a name when it has none. Returns its id, or 0 with the reason
constexpr double LEAST_PLOT = 2;                                   // meters

constexpr double SLACK = .3;                                       // how far a piece may reach over the border: a wall on it is half outside
bool In(const Plot& s, double x, double z, double more = SLACK);
bool Within(const Plot& s, const Piece& p, const Pieces& all, const Catalog& c);      // all of it
bool Touches(const Plot& s, const Piece& p, const Pieces& all, const Catalog& c);     // some of it
// Did a change stay on the site? What is new or was moved must be within it, and what has nothing to do with it must be as it was
bool Kept(const Plot& s, const std::map<uint32_t, Piece>& before, const Pieces& all, const Catalog& c);
std::vector<Edge> Border(const Plot& s, const Ground& g);          // two ribbons along it that follow the ground, and posts
struct Seat3 { V3 at; float yaw = 0, pitch = 0; };                 // yaw 0 looks north
Seat3 Overlook(const Plot& s, const Ground& g);                    // from the south and above, with all of it in view
}
