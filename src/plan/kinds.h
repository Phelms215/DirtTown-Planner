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
struct Thing {
    std::string type, title, about, layer, ends, link, model, from;      // ends: starts of the types a line may join, with spaces between. from: the file or mod it came with
    Shape shape = Shape::thing;
    bool free = false, hidden = false;
    double w = 1, l = 1, h = 1;
    double reach = 0, depth = 0, high = 0, grade = 0, fall = 0, step = 0;      // high: how far up a line hangs. fall: the least a drain must drop, rise over run
    int wires = 1; double apart = 0;                               // a line overhead: how many side by side, and how far from one another. A thing: how far apart they are where they reach it
    double hang = 0;                                               // a thing: how high up it every wire hangs. 0: each line at its own height
    std::vector<Use> uses;
    std::function<std::vector<Need>(const Piece&)> asks;           // a code mod's own answer, in place of `uses`
};
struct Layer { std::string id, title; unsigned color; };           // 0xRRGGBB
struct Item { std::string title; double price; };

class Catalog {
public:
    // Reads one file. What is wrong in it is left out and named in `wrong`; the rest still counts.
    bool Read(const std::string& text, const std::string& from, std::vector<std::string>* wrong, const std::string& folder = "");      // folder: where its models are
    bool Tell(Thing t, std::string* why);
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
bool Joins(const std::string& ends, const std::string& type);
double Hang(const Thing& line, const Thing* on);                   // how high over the foot of this thing the line hangs
double Length(const Piece& p, const Pieces& all);                  // metres between the two pieces a line joins
}
