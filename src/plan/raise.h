// Building in 3D: where a corner, a wall, an opening, a floor or a roof goes when somebody points at a place, and what hangs together.
// Knows nothing of the game, so test/ can try all of it alone.
#pragma once
#include "edit.h"
#include "solid.h"

namespace plan {
const Piece* Under(V3 at, const Pieces& all, const Catalog& c, uint32_t but = 0);      // the foundation or floor one stands on here
// Snaps a corner: to a wall's end, to the edge of the floor under it, to a wall's line, or to a quarter metre. inset: how far it stays inside the edge.
// from: the corner before, to keep a wall straight. loose: no straightening
V3 Corner(V3 at, double inset, const Pieces& all, const Catalog& c, const V3* from, bool loose);
struct Area { V3 at; float yaw = 0; double w = 0, l = 0; };       // at: its middle
Area Between(const Thing& t, V3 a, V3 b, float yaw);              // the rectangle with these two corners, as big as its kind allows
bool Whole(const Wall& w, const Pieces& all, const Catalog& c, Area* out);      // around all walls that hang together with this one, at the height of their top. Its length is the longer side
// Each of these gives a piece its place, or says why it cannot be there
bool Seat(const Thing& t, Piece* p, const Wall& w, double along, const Pieces& all, const Catalog& c, std::string* why);      // an opening
bool Cover(const Thing& t, Piece* p, const Wall& w, double side, const Pieces& all, const Catalog& c, std::string* why);      // over one side of a wall, 1 or -1
bool Hang(const Thing& t, Piece* p, V3 at, V3 out, std::string* why);      // on a wall or a ceiling. out: which way that looks
bool Aimed(const Pen& p, const Thing& t, Piece* d, const Hit& h, std::string* why);      // where somebody points in 3D: in the wall, on it, below the ceiling, or on the floor or ground there. d keeps its yaw
double FootOf(const Hit& h, const Pieces& all, const Catalog& c);  // the height one builds on there: the foot of the wall, the top of the floor, or the place itself
const Wall* WallAt(const Hit& h, const std::vector<Wall>& walls, const Pieces& all, const Catalog& c);      // the wall one points at, through its doors too. Null: none
bool Roofed(const Pen& p, const Thing& t, Piece* d, const Hit& h, bool turned, std::string* why);      // a floor or roof over all of the building one points at. turned: its ridge the other way
bool Laid(const Pen& p, const Thing& t, Piece* d, const Area& a, std::string* why);      // one drawn from corner to corner
bool Settle(const Thing& t, Piece* p, const Pieces& all, const Catalog& c, std::string* why);      // from above, as on the board: the wall nearest to it, or the walls below it

Piece Draft(const Pen& p, const Thing& t);                        // one of these with the options in hand
uint32_t Raise(Pen& p, const Thing& t, Piece draft, std::string* why);      // puts it down as it is. The one that is there already, when it is the same
uint32_t Upright(Pen& p, const Thing& t, V3 a, V3 b, std::string* why);     // a wall. It joins the ends that are there
std::vector<uint32_t> Carried(const Pieces& all, const Catalog& c, uint32_t base);      // all that stands on a foundation, up to the roof
std::vector<uint32_t> With(const Pieces& all, const Catalog& c, const std::vector<uint32_t>& ids);      // these, and the openings and things in and on the walls among them
void Clear(Pen& p, const std::vector<uint32_t>& ids);             // takes them away, with those
int Storey(const Piece& p, const Pieces& all, const Catalog& c);  // how many floors and roofs are at or below it. A floor and a roof count themselves
}
