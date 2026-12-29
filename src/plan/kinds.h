// The things that can be planned, read from data files or told by a code mod. Knows nothing of the game, so test/ can try it alone.
#pragma once
#include "data.h"
#include "pieces.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace plan {
enum class Shape { thing, line, road };
struct Use { std::string item; double amount; bool per_metre; };   // "gravel_m3 1.2 m" or "wood_pole 1"
struct Point { double x, y, z; };
struct Node { double x, y, z, rose; bool fixed; };               // a point of a network that came to other ground
struct Option { std::string key, title, unit; double least = 0, most = 0, step = 0, usual = 0; };      // what the player may set on one
struct Fact { std::string title, text; };
// What a kind is, and the answers of the mod it belongs to. Planner itself knows no more about any of them than this
struct Thing {
    std::string type, title, about, layer, link, model, solid, from;      // layer: the section it is in. from: the file or mod it came with
    Shape shape = Shape::thing;
    bool free = false, hidden = false;
    double w = 1, l = 1, h = 1;
    double step = 0;                                               // a row: how far apart they stand
    std::vector<Use> uses; std::vector<Option> options;
    // any of these may be empty: then Planner does the plain thing
    std::function<bool(Piece*, std::string* why)> place;
    std::function<bool(const Piece* from, const Piece& to, std::string* why)> join;
    std::function<std::vector<Point>(const Piece&, const std::vector<Point>& clicked, std::string* say)> route;
    std::function<bool(const Piece&, std::vector<Node>& nodes, const std::vector<std::pair<int, int>>& links)> settle;
    std::function<std::vector<Point>(const Piece&, int strand)> path;
    std::function<std::vector<Fact>(const Piece&)> facts;
    std::function<std::vector<Need>(const Piece&)> asks;           // a code mod's own answer, in place of `uses`
};
struct Layer { std::string id, title; unsigned color; std::function<void()> check; };      // a section of the list. color: 0xRRGGBB
struct Item { std::string title; double price; };

class Catalog {
public:
    // Reads one file. What is wrong in it is left out and named in `wrong`; the rest still counts.
    bool Read(const std::string& text, const std::string& from, std::vector<std::string>* wrong, const std::string& folder = "");      // folder: where its models are
    bool Tell(Thing t, std::string* why);
    bool Tell(Layer l, std::string* why);
    const Thing* Find(const std::string& type) const;
    const std::vector<Thing>& All() const { return things; }
    const std::vector<Layer>& Layers() const { return layers; }
    const Layer& LayerOf(const std::string& id);                   // one nobody described gets a plain look
    std::string Title(const std::string& item) const;
    double Price(const std::string& item) const;                   // below 0: nobody knows
    std::vector<Need> Needs(const Piece& p, const Pieces& all) const;
private:
    std::vector<Thing> things; std::vector<Layer> layers; std::map<std::string, Item> items;
};
double Set(const Thing& t, const Piece& p, const std::string& key);      // an option as the player has it on this one, or its usual value
double Wide(const Thing& t, const Piece& p);                       // a road may be set wider or narrower: its option "width"
double Length(const Piece& p, const Pieces& all);                  // metres between the two pieces a line joins
}
