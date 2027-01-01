// Where the game's grade sticks go for what is planned, and which of those on the map are Planner's own.
// Knows nothing of the game, so test/ can try it alone. The game's rules it goes by were read from both versions, see Order() and Level()
#pragma once
#include "edit.h"
#include <cstdint>
#include <string>
#include <vector>

namespace plan {
struct Rules { double gap = .5, soft = 1; size_t most = 250; };    // the game's own: how close two sticks may be, how far a bend in the slope is rounded, and how many are in one color (it takes 256)
struct Wish { double side = .25, up = .03, apart = 25; };          // how far the line between two sticks may be off the plan, and the most between two on a straight, in meters
constexpr int COLORS = 8;

// ---- roads. One color of sticks is one line without branches: through a crossing it goes straight on, and a side road is a line of its own
struct Track { std::vector<Point> p; std::vector<uint32_t> ids; bool loop = false; };
std::vector<Track> Tracks(const Pieces& all, const std::vector<uint32_t>& lines);
// A trench along a line: `depth` under the ground, evened out over a few meters, a point every meter. Beside an open trench or a heap it still finds how high the ground was
std::vector<Point> Ditch(const std::vector<Point>& line, double depth, const Ground& ground);
std::vector<Track> TracksOf(const Pen& p, const std::vector<uint32_t>& picked);      // one stretch picked: the whole road it is in, to both sides. More: those and no others

struct Sticks { std::vector<std::vector<Point>> sets; double up = 0, side = 0; std::string why; };      // a color for each of the sets. up, side: the most the sticks are off the plan. why: it cannot be done
Sticks Lay(const std::vector<Track>& tracks, const Rules& r, const Wish& w, const std::vector<Point>& taken);      // taken: sticks that are there already

// ---- pads: level, out to `margin` beyond all that is picked. Each height is a set
struct Slab { double x, z, yaw, w, l, y; };
std::vector<Slab> Slabs(const Pen& p, const std::vector<uint32_t>& picked);      // foundations, lots and flat pads among these, at the ground they stand on
Sticks Rim(const std::vector<Slab>& slabs, double margin, const Rules& r, const std::vector<Point>& taken);
Sticks Corners(const std::vector<Point>& outline, const Rules& r, const std::vector<Point>& taken);      // as another mod gives them, each at its own height

// ---- what the game makes of a line of sticks, for checking before any are set
std::vector<int> Order(const std::vector<Point>& sticks);          // it joins them in an order of its own, whatever the order they were set in
bool Runs(const std::vector<Point>& sticks);                       // the same order as they are in here, from either end
double Level(const std::vector<Point>& in_order, double soft, double x, double z, int* stretch = nullptr);      // the height on or near the middle line

// ---- which are Planner's own
struct Stick { uint32_t id; float x, z, mark; };
struct Color { bool road = false; std::vector<Stick> sticks; };    // one of the eight, as it is on the map
struct Mine { int color; uint32_t id; float x, z, mark; };
struct Job { std::string key, name; std::vector<uint32_t> ids; bool road = true; std::vector<Mine> at; };      // key: another mod's own name for it, "" for what is planned. ids: the pieces it is for
bool Stands(const Mine& m, const std::vector<Color>& map);         // still there, and not moved by a hair
int Standing(const Job& j, const std::vector<Color>& map);
// Every stick that was set, until the game is saved without it. Nothing is struck off when sticks are pulled: if the player goes back to their save, they stand again, and are still known
class Book {
public:
    std::vector<const Job*> For(const std::vector<uint32_t>& ids) const;      // all that share a piece with these
    std::vector<const Job*> Called(const std::string& key) const;
    const std::vector<Job>& All() const { return jobs; }
    void Put(const Job& j, const Mine& m);                         // one more stick of this job
    void Saved(const std::vector<Color>& map);                     // the game was saved as it is now: what does not stand is forgotten
    void Clear() { jobs.clear(); changes++; }
    unsigned Changes() const { return changes; }
    std::string Save() const;                                      // goes at the end of the plan's file
    void Load(const std::string& text);                            // a file without any is fine
private:
    std::vector<Job> jobs; unsigned changes = 0;
};
std::vector<Mine> Pulled(const std::vector<const Job*>& jobs, const std::vector<Color>& map);      // those of them that stand
std::vector<Point> Staying(const std::vector<Color>& map, const std::vector<Mine>& pulled);
std::vector<int> Empty(const std::vector<Color>& map, const std::vector<Mine>& pulled, int in_hand);      // colors with no stick once these are pulled, the last ones first, so that the player's usual first ones stay free. The one in hand comes last
}
