// The openings that stairs leave in the floor they come up through. They are never kept: where both are says all of it.
// Knows nothing of the game, so test/ can try all of it alone.
#pragma once
#include "kinds.h"
#include "layout.h"

namespace plan {
constexpr double HEADROOM = 2.03;                                  // meters, over the line along the edges of the steps
struct Gap { double x, z, w, l; uint32_t cause; };                 // in the floor's own space: the middle, and how wide and long
bool Deck(const Thing& t);                                         // an upper floor: it lies on walls and is flat
std::vector<Gap> Gaps(const Piece& floor, const Pieces& all, const Catalog& c);
bool Open(const Piece& floor, double x, double z, const Pieces& all, const Catalog& c);      // is there an opening at this place on the map
bool ToFloor(const Thing& t, Piece* p, const Pieces& all, const Catalog& c);      // stairs below a floor get the height that takes them to its top. false: there is none they could reach
bool OnFloor(const Thing& t, const Piece& p, const Pieces& all, const Catalog& c);      // do they end at the top of the floor over them, or is there none: then the player has not set another height
}
