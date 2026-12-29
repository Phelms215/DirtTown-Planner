// One record per piece of every mod's work: a form, a slab, a pole, a span of wire. Planned, built or damaged is the same
// record in another state, so plans, building, blueprints and storm damage are one thing. One file per map.
#pragma once
#include "data.h"
#include <cstdint>
#include <functional>
#include <map>

namespace plan {
enum class State { planned, built, damaged };
struct Piece {
    uint32_t id = 0;
    std::string type, layer;                                       // "concrete.curb"; the layer it is shown on in Planner
    State state = State::planned;
    double at[3] = {}; float yaw = 0;
    std::vector<uint32_t> ends;                                    // the pieces it joins, as a wire its poles
    std::string plan;                                              // the drawing it came from
    Table more;                                                    // what only its own mod knows, all under "x." in the file
};
struct Need { std::string item; double amount; };                  // what building one takes
struct Kind {                                                      // a mod tells Core of each type once
    std::string type, title, layer, metric;                        // metric: what contracts count, "" for none
    std::function<double(const Piece&)> size;                      // how much of the metric one is; 1 when empty
    std::function<std::vector<Need>(const Piece&)> needs;
};
class Pieces {
public:
    void Tell(const Kind& k) { kinds[k.type] = k; }
    const Kind* About(const std::string& type) const;
    uint32_t Add(Piece p);                                         // gives it its id; 0 when an end is not there
    bool Remove(uint32_t id);                                      // and whatever hung on it: a wire without its pole
    Piece* Get(uint32_t id);
    const std::map<uint32_t, Piece>& All() const { return pieces; }
    std::vector<uint32_t> Near(double x, double z, double r) const;
    std::map<std::string, double> Metrics() const;                 // of what is built
    std::map<std::string, double> Needs(const std::string& plan = "") const;   // of what is planned: the material list
    // A blueprint: pieces relative to a point, to put down again elsewhere, turned.
    std::string Copy(const std::vector<uint32_t>& ids, double x, double z) const;
    bool Paste(const std::string& blueprint, double x, double y, double z, float yaw, const std::string& plan, std::vector<uint32_t>* out, std::string* why);
    // What a scenario puts on a map: its [[piece]] tables, at = [x, z] on the map, their ids only among themselves.
    bool Lay(const Data& d, const std::function<double(double, double)>& ground, std::vector<uint32_t>* out, std::string* why);
    std::string Save() const;
    bool Load(const std::string& text, std::string* why);
    void Clear() { pieces.clear(); next = 1; }
private:
    std::map<uint32_t, Piece> pieces; std::map<std::string, Kind> kinds;
    uint32_t next = 1;
};
}
