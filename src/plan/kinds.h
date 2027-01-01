// The things that can be planned, read from data files or told by a code mod. Knows nothing of the game, so test/ can try it alone.
#pragma once
#include "data.h"
#include "mesh.h"
#include "pieces.h"
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace plan {
enum class Shape { thing, line, road };
struct Use { std::string item; double amount; bool per_metre; };   // "gravel_m3 1.2 m" or "wood_pole 1"
struct Point { double x, y, z; };
struct Node { double x, y, z, rose; bool fixed; };               // a point of a network that came to other ground
struct Option { std::string key, title, unit; double least = 0, most = 0, step = 0, usual = 0; };      // what the player may set on one
struct Fact { std::string title, text; };
struct Flight { Point at; double yaw, wide, run, rise; int steps; };      // of stairs, as sdk/planner.h has it: the middle of the foot of its first riser, and the way one walks up
struct Landing { Point at; double yaw, wide, l; };               // the middle of its top
struct Climb { std::vector<Flight> flights; std::vector<Landing> landings; };
// What a kind is, and the answers of the mod it belongs to. Planner itself knows no more about any of them than this
struct Thing {
    std::string type, title, about, layer, link, model, solid, from;      // layer: the section it is in. from: the file or mod it came with
    Shape shape = Shape::thing;
    bool free = false, hidden = false;
    // for building in 3D. spread: drawn from corner to corner. on_top: that, lying on walls. upright: a line that stands like a wall. opening: goes in one of those
    bool spread = false, on_top = false, upright = false, opening = false, on_wall = false, on_ceiling = false;
    // cover: hangs on a wall and covers one whole side of it. run: a line that goes wherever one points, along walls and ceilings, with square corners
    bool cover = false, run = false;
    unsigned color = 0;                                            // its own, 0xRRGGBB. 0: its section's
    double w = 1, l = 1, h = 1;
    double step = 0;                                               // a row: how far apart they stand
    std::vector<Use> uses; std::vector<Option> options;
    std::vector<std::string> tabs;                                 // where it is in the menu while building in 3D: "exterior/stairs". It may be in more than one place
    // any of these may be empty: then Planner does the plain thing
    std::function<bool(Piece*, std::string* why)> place;
    std::function<bool(const Piece* from, const Piece& to, std::string* why)> join;
    std::function<std::vector<Point>(const Piece&, const std::vector<Point>& clicked, std::string* say)> route;
    std::function<bool(const Piece&, std::vector<Node>& nodes, const std::vector<std::pair<int, int>>& links)> settle;
    std::function<std::vector<Point>(const Piece&, int strand)> path;
    std::function<std::vector<Fact>(const Piece&)> facts;
    std::function<std::vector<Need>(const Piece&)> asks;           // a code mod's own answer, in place of `uses`
    std::function<std::vector<Face>(const Piece&)> faces;          // what it looks like, in its own space. Empty: a box of its size, or its model
    std::function<Climb(const Piece&)> climb;                      // it is stairs: floors above leave an opening for it
};
struct Layer { std::string id, title; unsigned color; std::function<void()> check; };      // a section of the list. color: 0xRRGGBB
struct Tab { std::string id, title; double order = 500; };         // "power", or "power/supports" for one in the second row. order: the least comes first
struct Item { std::string title; double price; };
struct Slot { std::string title, type, count; unsigned color = 0; };      // one place on a hot bar
struct Row_ { std::string id, title; std::vector<Slot> slots; };   // a hot bar from a data file

class Catalog {
public:
    // Reads one file. What is wrong in it is left out and named in `wrong`; the rest still counts.
    bool Read(const std::string& text, const std::string& from, std::vector<std::string>* wrong, const std::string& folder = "");      // folder: where its models are
    bool Tell(Thing t, std::string* why);
    bool Tell(Layer l, std::string* why);
    bool Tell(Tab t, std::string* why);
    bool Under(const std::string& type, const std::vector<std::string>& tabs, std::string* why);
    const std::vector<Tab>& Tabs() const { return tabs; }
    unsigned Changes() const { return changes; }                   // another number after anything was told or read
    const Thing* Find(const std::string& type) const;
    const std::vector<Thing>& All() const { return things; }
    const std::vector<Layer>& Layers() const { return layers; }
    const Layer& LayerOf(const std::string& id);                   // one nobody described gets a plain look
    const std::vector<Row_>& Rows() const { return rows; }
    unsigned Paint(const Piece& p);                                // as it is drawn: its kind's, or its section's
    std::string Title(const std::string& item) const;
    double Price(const std::string& item) const;                   // below 0: nobody knows
    std::vector<Need> Needs(const Piece& p, const Pieces& all) const;
private:
    std::vector<Thing> things; std::vector<Layer> layers; std::map<std::string, Item> items; std::vector<Row_> rows; std::vector<Tab> tabs; std::unordered_map<std::string, size_t> at; unsigned changes = Next();      // at: where each type is in things
    static unsigned Next();
};
double Set(const Thing& t, const Piece& p, const std::string& key);      // an option as the player has it on this one, or its usual value
struct Size { double w, l, h; };
Size Extent(const Thing& t, const Piece& p);                       // how big this one is: options called "width", "length" and "height" say so, or its kind does
double Wide(const Thing& t, const Piece& p);                       // a road may be set wider or narrower: its option "width"
double Length(const Piece& p, const Pieces& all);                  // metres between the two pieces a line joins, on the map
double Long(const Thing& t, const Piece& p, const Pieces& all);    // the same, and for a pipe or a wire up and down as well
}
