#include "pieces.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace plan {
static const char* const STATE[] = { "planned", "built", "damaged" };
const Kind* Pieces::About(const std::string& type) const { const auto i = kinds.find(type); return i == kinds.end() ? nullptr : &i->second; }
Piece* Pieces::Get(uint32_t id) { const auto i = pieces.find(id); return i == pieces.end() ? nullptr : &i->second; }
uint32_t Pieces::Add(Piece p) {
    for (uint32_t e : p.ends) if (!pieces.count(e)) return 0;
    p.id = next++;
    if (const Kind* k = About(p.type); k && p.layer.empty()) p.layer = k->layer;
    const uint32_t id = p.id;
    pieces.emplace(id, std::move(p));
    return id;
}
bool Pieces::Remove(uint32_t id) {
    if (!pieces.erase(id)) return false;
    std::vector<uint32_t> hung;
    for (const auto& [i, p] : pieces) if (std::count(p.ends.begin(), p.ends.end(), id)) hung.push_back(i);
    for (uint32_t i : hung) Remove(i);
    return true;
}
std::vector<uint32_t> Pieces::Near(double x, double z, double r) const {
    std::vector<uint32_t> out;
    for (const auto& [i, p] : pieces) if (std::hypot(p.at[0] - x, p.at[2] - z) <= r) out.push_back(i);
    return out;
}
std::map<std::string, double> Pieces::Metrics() const {
    std::map<std::string, double> out;
    out["broken"] = 0;
    for (const auto& [t, k] : kinds) if (!k.metric.empty()) out[k.metric] += 0;     // one that fell back to nothing says so
    for (const auto& [i, p] : pieces) if (p.state == State::built) if (const Kind* k = About(p.type); k && !k->metric.empty()) out[k->metric] += k->size ? k->size(p) : 1;
    for (const auto& [i, p] : pieces) out["broken"] += p.state == State::damaged;
    return out;
}
std::map<std::string, double> Pieces::Needs(const std::string& plan) const {
    std::map<std::string, double> out;
    for (const auto& [i, p] : pieces) if (p.state == State::planned && (plan.empty() || p.plan == plan)) if (const Kind* k = About(p.type); k && k->needs) for (const Need& n : k->needs(p)) out[n.item] += n.amount;
    return out;
}
static void Put(Table& t, const Piece& p) {
    Array ends; for (uint32_t e : p.ends) ends.push_back((double)e);
    t.Set("id", (double)p.id).Set("type", p.type).Set("layer", p.layer).Set("state", STATE[(int)p.state]).Set("at", Array{ p.at[0], p.at[1], p.at[2] }).Set("yaw", (double)p.yaw).Set("ends", ends).Set("plan", p.plan);
    for (const auto& [k, v] : p.more.keys) t.Set("x." + k, v);
}
static bool Get(const Table& t, Piece* p, std::string* why) {
    const std::vector<double> at = t.Numbers("at");
    p->id = (uint32_t)t.Number("id"); p->type = t.Text("type"); p->layer = t.Text("layer"); p->plan = t.Text("plan"); p->yaw = (float)t.Number("yaw");
    const std::string s = t.Text("state"); int n = -1; for (int i = 0; i < 3; i++) if (s == STATE[i]) n = i;
    if (!p->id || p->type.empty() || n < 0 || at.size() != 3) { if (why) *why = "piece " + std::to_string(p->id) + " makes no sense"; return false; }
    p->state = (State)n; for (int i = 0; i < 3; i++) p->at[i] = at[(size_t)i];
    for (double e : t.Numbers("ends")) p->ends.push_back((uint32_t)e);
    for (const auto& [k, v] : t.keys) if (k.rfind("x.", 0) == 0) p->more.Set(k.substr(2), v);
    return true;
}
std::string Pieces::Save() const {
    Data d; d.top.Set("format", 1).Set("next", (double)next);
    for (const auto& [i, p] : pieces) Put(d.Add("piece"), p);
    return Write(d);
}
static bool Read(const std::string& text, std::map<uint32_t, Piece>* out, Data* d, std::string* why) {
    if (!Parse(text, d, why)) return false;
    if (d->top.Number("format") != 1) { if (why) *why = "this file is from a newer version"; return false; }
    for (const Table* t : d->All("piece")) {
        Piece p; if (!Get(*t, &p, why)) return false;
        const uint32_t id = p.id;
        if (!out->emplace(id, std::move(p)).second) { if (why) *why = "two pieces are number " + std::to_string(id); return false; }
    }
    for (const auto& [i, p] : *out) for (uint32_t e : p.ends) if (!out->count(e)) { if (why) *why = "piece " + std::to_string(i) + " joins one that is not there"; return false; }
    return true;
}
bool Pieces::Load(const std::string& text, std::string* why) {
    Data d; std::map<uint32_t, Piece> all;
    if (!Read(text, &all, &d, why)) return false;
    pieces = std::move(all);
    next = std::max((uint32_t)d.top.Number("next", 1), pieces.empty() ? 1u : pieces.rbegin()->first + 1);
    return true;
}
bool Pieces::Lay(const Data& d, const std::function<double(double, double)>& ground, std::vector<uint32_t>* out, std::string* why) {
    std::map<double, uint32_t> now; std::vector<Piece> all; std::vector<double> ids; auto no = [&](const std::string& w) { if (why) *why = w; return false; };
    for (const Table* t : d.All("piece")) {                       // all of them read before any is put down
        Piece p; const auto at = t->Numbers("at"); const double id = t->Number("id"); const std::string s = t->Text("state", "built"); int n = -1; for (int i = 0; i < 3; i++) if (s == STATE[i]) n = i;
        p.type = t->Text("type"); p.layer = t->Text("layer"); p.yaw = (float)(t->Number("turned") * 0.0174532925); p.ends.clear();
        if (p.type.empty() || n < 0) return no("a [[piece]] needs a type, and a state of planned, built or damaged");
        if (!(id > 0) || now.count(id)) return no("each [[piece]] needs an id of its own above 0");
        for (double e : t->Numbers("ends")) { if (!now.count(e)) return no("piece " + std::to_string((int)id) + " joins one that does not come before it"); p.ends.push_back((uint32_t)e); }
        if (p.ends.empty() && at.size() != 2) return no("piece " + std::to_string((int)id) + " needs at = [x, z]");
        for (const auto& [k, v] : t->keys) if (k != "id" && k != "type" && k != "layer" && k != "at" && k != "turned" && k != "ends" && k != "state") p.more.keys.push_back({ k, v });      // what only its mod knows
        p.state = (State)n; if (at.size() == 2) { p.at[0] = at[0]; p.at[2] = at[1]; p.at[1] = ground(at[0], at[1]); if (!std::isfinite(p.at[1])) return no("piece " + std::to_string((int)id) + " is off the map"); }
        now[id] = 0; ids.push_back(id); all.push_back(p);
    }
    for (size_t i = 0; i < all.size(); i++) { for (uint32_t& e : all[i].ends) e = now[e]; const uint32_t id = Add(all[i]); now[ids[i]] = id; if (out) out->push_back(id); }
    return true;
}
std::string Pieces::Copy(const std::vector<uint32_t>& ids, double x, double z) const {
    Data d; d.top.Set("format", 1);
    const std::set<uint32_t> in(ids.begin(), ids.end());
    double low = 1e9; for (uint32_t i : in) if (const auto f = pieces.find(i); f != pieces.end() && f->second.ends.empty()) low = std::min(low, f->second.at[1]);   // a wire has no height of its own
    if (low > 1e8) low = 0;
    for (uint32_t i : in) {
        const auto f = pieces.find(i); if (f == pieces.end()) continue;
        Piece p = f->second;
        if (!std::all_of(p.ends.begin(), p.ends.end(), [&](uint32_t e) { return in.count(e); })) continue;   // half a wire is no wire
        p.at[0] -= x; p.at[1] -= p.ends.empty() ? low : 0; p.at[2] -= z; p.state = State::planned; p.plan.clear();
        Put(d.Add("piece"), p);
    }
    return Write(d);
}
bool Pieces::Paste(const std::string& blueprint, double x, double y, double z, float yaw, const std::string& plan, std::vector<uint32_t>* out, std::string* why) {
    Data d; std::map<uint32_t, Piece> all;
    if (!Read(blueprint, &all, &d, why)) return false;
    // new numbers for all first, as a piece may join a later one
    std::map<uint32_t, uint32_t> now; for (const auto& [i, p] : all) now[i] = next++;
    const double s = std::sin(yaw), c = std::cos(yaw);
    for (auto& [i, p] : all) {
        const double px = p.at[0], pz = p.at[2];
        p.at[0] = x + px * c + pz * s; p.at[1] += p.ends.empty() ? y : 0; p.at[2] = z - px * s + pz * c;
        p.yaw = std::remainder(p.yaw + yaw, 6.2831853f); p.id = now[i]; p.plan = plan; p.state = State::planned;
        for (uint32_t& e : p.ends) e = now[e];
        if (out) out->push_back(p.id);
        pieces.emplace(p.id, std::move(p));
    }
    return true;
}
}
