#include "pieces.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace plan {
static const char* const STATE[] = { "planned", "built", "damaged" };
static const char* const WAS = "was";                              // the note Turn leaves until the game is saved
const char* Word(State s) { return STATE[(int)s]; }
static int StateOf(const std::string& s) { for (int i = 0; i < 3; i++) if (s == STATE[i]) return i; return -1; }

bool Piece::operator==(const Piece& o) const {
    return id == o.id && type == o.type && layer == o.layer && state == o.state && at[0] == o.at[0] && at[1] == o.at[1] && at[2] == o.at[2]
        && yaw == o.yaw && ends == o.ends && plan == o.plan && more.keys == o.more.keys;
}
unsigned Pieces::Next() { static unsigned n = 0; return ++n; }
const Piece* Pieces::Get(uint32_t id) const { const auto i = pieces.find(id); return i == pieces.end() ? nullptr : &i->second; }
Piece* Pieces::Edit(uint32_t id) { const auto i = pieces.find(id); if (i == pieces.end()) return nullptr; changes = Next(); return &i->second; }
uint32_t Pieces::Add(Piece p) {
    for (uint32_t e : p.ends) if (!pieces.count(e)) return 0;
    const uint32_t id = p.id = next++; changes = Next();
    pieces.emplace(id, std::move(p));
    return id;
}
void Pieces::Put(const Piece& p) { pieces[p.id] = p; next = std::max(next, p.id + 1); changes = Next(); }
// The plain points a line or road ran through say nothing without it, and a new one would join on to what nobody sees
static void Loose(std::map<uint32_t, Piece>& all, const std::set<uint32_t>* of) {
    std::set<uint32_t> used; for (const auto& [i, p] : all) used.insert(p.ends.begin(), p.ends.end());
    std::erase_if(all, [&](const auto& p) { return p.second.type == "plan.point" && !used.count(p.first) && (!of || of->count(p.first)); });
}
bool Pieces::Remove(uint32_t id) {
    std::set<uint32_t> was; for (const auto& [i, p] : pieces) if (i == id || std::count(p.ends.begin(), p.ends.end(), id)) was.insert(p.ends.begin(), p.ends.end());
    if (!pieces.erase(id)) return false;
    changes = Next();
    std::erase_if(pieces, [&](const auto& p) { return std::count(p.second.ends.begin(), p.second.ends.end(), id) != 0; });      // nothing hangs on a line
    Loose(pieces, &was); return true;
}
void Pieces::Sweep() {
    std::erase_if(pieces, [&](const auto& p) { return std::any_of(p.second.ends.begin(), p.second.ends.end(), [&](uint32_t e) { return !pieces.count(e); }); });
    changes = Next();
}

bool Pieces::Turn(uint32_t id, State now) {
    Piece* p = Edit(id); if (!p) return false;
    if (p->state == now) return true;
    if (!p->more.Find(WAS)) p->more.Set(WAS, STATE[(int)p->state]);
    p->state = now; if (p->more.Text(WAS) == STATE[(int)now]) p->more.Drop(WAS);
    return true;
}
void Pieces::Settle() { for (auto& [id, p] : pieces) if (p.more.Find(WAS)) { p.more.Drop(WAS); changes = Next(); } }
int Pieces::Revert() {
    int n = 0;
    for (auto& [id, p] : pieces) if (p.more.Find(WAS)) { if (const int s = StateOf(p.more.Text(WAS)); s >= 0) { p.state = (State)s; n++; } p.more.Drop(WAS); changes = Next(); }
    return n;
}

// ---- files
static void Write(Table& t, const Piece& p) {
    Array ends; for (uint32_t e : p.ends) ends.push_back((double)e);
    t.Set("id", (double)p.id).Set("type", p.type).Set("layer", p.layer).Set("state", STATE[(int)p.state]).Set("at", Array{ p.at[0], p.at[1], p.at[2] }).Set("yaw", (double)p.yaw).Set("ends", ends).Set("plan", p.plan);
    for (const auto& [k, v] : p.more.keys) t.Set("x." + k, v);
}
static bool Read(const Table& t, Piece* p, std::string* why) {
    const std::vector<double> at = t.Numbers("at"); const int state = StateOf(t.Text("state", "planned")); const double id = t.Number("id");
    p->type = t.Text("type"); p->layer = t.Text("layer"); p->plan = t.Text("plan"); p->yaw = (float)t.Number("yaw");
    const bool fine = id >= 1 && id < 4e9 && !p->type.empty() && state >= 0 && at.size() == 3 && std::isfinite(p->yaw) && std::all_of(at.begin(), at.end(), [](double v) { return std::isfinite(v); });
    if (!fine) { if (why) *why = "piece " + std::to_string((long long)(std::isfinite(id) ? id : 0)) + " cannot be read"; return false; }
    p->id = (uint32_t)id; p->state = (State)state; std::copy(at.begin(), at.end(), p->at);
    for (double e : t.Numbers("ends")) { if (!(e >= 1 && e < 4e9)) { if (why) *why = "piece " + std::to_string(p->id) + " joins one that is not there"; return false; } p->ends.push_back((uint32_t)e); }
    for (const auto& [k, v] : t.keys) if (k.rfind("x.", 0) == 0) p->more.Set(k.substr(2), v);
    return true;
}
static bool ReadAll(const std::string& text, std::map<uint32_t, Piece>* out, Data* d, std::string* why) {
    if (!Parse(text, d, why)) return false;
    if (d->top.Number("format") != 1) { if (why) *why = "it is not a plan, or it was made with a newer Planner"; return false; }
    for (const Table* t : d->All("piece")) {
        Piece p; if (!Read(*t, &p, why)) return false;
        const uint32_t id = p.id;
        if (!out->emplace(id, std::move(p)).second) { if (why) *why = "two pieces have number " + std::to_string(id); return false; }
    }
    for (const auto& [i, p] : *out) {
        bool fine = p.ends.empty() || p.ends.size() == 2;
        for (uint32_t e : p.ends) { const auto o = out->find(e); fine = fine && o != out->end() && o->second.ends.empty(); }
        if (!fine) { if (why) *why = "piece " + std::to_string(i) + " joins one that is not there"; return false; }
    }
    return true;
}
bool Pieces::Read(const std::string& blueprint, std::map<uint32_t, Piece>* out, std::string* why) { Data d; out->clear(); return ReadAll(blueprint, out, &d, why); }
static const std::vector<RowKind> KINDS = { { "piece", "id", "", "id type layer state=planned|built|damaged at yaw ends plan x.*", "" }, { "stakes", "", "", "key name road for color id x z y", "" } };      // stakes: see survey.cpp
std::string Pieces::Save() const {
    Data d; d.top = top; if (!d.top.Find("format")) d.top.Set("format", 1); d.top.Set("next", (double)next);
    for (const auto& [i, p] : pieces) plan::Write(d.Add("piece"), p);
    rest.Add(&d); return plan::Write(d);
}
bool Pieces::Load(const std::string& text, std::string* why) {
    Data d; if (!Parse(text, &d, why)) return false;
    if (const double f = d.top.Number("format"); !(f >= 1 && f < 1e6)) { if (why) *why = "it is not a plan"; return false; }
    Rest r; r.Open(&d, KINDS, nullptr); std::map<uint32_t, Piece> all; std::map<uint32_t, Section> was; std::set<uint32_t> held; double high = 0;
    for (const Section& s : d.sections) {
        if (s.name != "piece") continue;
        Piece p; if (!plan::Read(s.table, &p, nullptr) || all.count(p.id)) { r.Hold(s); continue; } was[p.id] = s; const uint32_t id = p.id; all.emplace(id, std::move(p));
    }
    const auto hold = [&](uint32_t id) { const auto i = was.find(id); if (i == was.end()) return; r.Hold(i->second); all.erase(id); was.erase(i); };
    std::vector<uint32_t> bad; for (const auto& [i, p] : all) {
        bool fine = p.ends.empty() || p.ends.size() == 2; for (uint32_t e : p.ends) { const auto o = all.find(e); fine = fine && o != all.end() && o->second.ends.empty(); } if (!fine) bad.push_back(i);
    }
    for (uint32_t i : bad) hold(i);
    const auto odds = [&] { Data o; r.Add(&o); std::erase_if(o.sections, [](const Section& x) { return x.name != "piece"; }); return o.sections; };
    std::set<uint32_t> used; for (const auto& [i, p] : all) used.insert(p.ends.begin(), p.ends.end()); for (const Section& s : odds()) for (double e : s.table.Numbers("ends")) if (e >= 1 && e < 4e9) held.insert((uint32_t)e);
    for (uint32_t i : held) if (const auto p = all.find(i); p != all.end() && p->second.type == "plan.point" && !used.count(i)) hold(i);      // a point only such a line runs through
    const std::vector<Section> strange = odds(); for (const Section& s : strange) high = std::max(high, s.table.Number("id"));
    const double n = std::max(d.top.Number("next", 1), high + 1);
    Loose(all, nullptr); pieces = std::move(all); rest = std::move(r); top = std::move(d.top); odd = strange.size(); changes = Next();
    next = std::max(n >= 1 && n < 4e9 ? (uint32_t)n : 1u, pieces.empty() ? 1u : pieces.rbegin()->first + 1);
    return true;
}

// ---- blueprints
std::string Pieces::Copy(const std::vector<uint32_t>& ids, double x, double z) const {
    Data d; d.top.Set("format", 1); std::set<uint32_t> in(ids.begin(), ids.end());
    for (uint32_t i : ids) if (const Piece* p = Get(i)) in.insert(p->ends.begin(), p->ends.end());      // a line takes what it joins along
    double low = 1e9; for (uint32_t i : in) if (const Piece* p = Get(i); p && p->ends.empty()) low = std::min(low, p->at[1]);
    if (low > 1e8) return "";
    for (uint32_t i : in) if (const Piece* f = Get(i)) {
        Piece p = *f; const bool line = !p.ends.empty();
        if (!line) { p.at[0] -= x; p.at[1] -= low; p.at[2] -= z; }
        p.more.Drop(WAS); p.state = State::planned; p.plan.clear();
        plan::Write(d.Add("piece"), p);
    }
    return plan::Write(d);
}
bool Pieces::Paste(const std::string& blueprint, double x, double y, double z, float yaw, const std::string& drawing, std::vector<uint32_t>* out, std::string* why) {
    std::map<uint32_t, Piece> all; if (!Read(blueprint, &all, why)) return false;
    if (all.empty()) { if (why) *why = "there is nothing in it"; return false; }
    const bool down = std::isnan(y); if (down) y = 0;
    std::map<uint32_t, uint32_t> now; for (const auto& [i, p] : all) now[i] = next++;      // new numbers for all first, as a piece may join a later one
    const double s = std::sin(yaw), c = std::cos(yaw);
    for (auto& [i, p] : all) {
        const double px = p.at[0], pz = p.at[2];
        if (p.ends.empty()) { p.at[0] = x + px * c + pz * s; p.at[1] += y; p.at[2] = z - px * s + pz * c; p.yaw = std::remainder(p.yaw + yaw, 6.2831853f); }
        if (!down) { p.more.Drop("over"); }
        p.id = now[i]; p.plan = drawing; p.state = State::planned;
        for (uint32_t& e : p.ends) e = now[e];
        if (out) out->push_back(p.id);
        pieces.emplace(p.id, std::move(p));
    }
    changes = Next(); return true;
}

// ---- undo
void History::Begin(const Pieces& all) { start = all.All(); }
History::Step History::Changed(const Pieces& all) const {
    Step s; const auto& now = all.All();
    for (const auto& [id, p] : start) if (const auto i = now.find(id); i == now.end()) s[id] = { true, false, p, {} }; else if (!(i->second == p)) s[id] = { true, true, p, i->second };
    for (const auto& [id, p] : now) if (!start.count(id)) s[id] = { false, true, {}, p };
    return s;
}
void History::Cancel(Pieces& all) { for (const auto& [id, w] : Changed(all)) if (!w.had) all.Remove(id); for (const auto& [id, p] : start) if (const Piece* now = all.Get(id); !now || !(*now == p)) all.Put(p); start.clear(); }
bool History::End(const Pieces& all) {
    Step s = Changed(all); start.clear(); if (s.empty()) return false;
    done.push_back(std::move(s)); undone.clear(); if (done.size() > 100) done.erase(done.begin());
    return true;
}
void History::Apply(Pieces& all, const Step& s, bool back) {
    for (const auto& [id, w] : s) {
        const bool want = back ? w.had : w.has, left = back ? w.has : w.had; const Piece &to = back ? w.before : w.after, &from = back ? w.after : w.before; const Piece* now = all.Get(id);
        if (want) {
            Piece p = to; if (now && left && now->state != from.state) { p.state = now->state; p.more = now->more; }      // it was built since: that is not undone
            all.Put(p);
        } else if (now && !(now->state != State::planned && from.state == State::planned)) all.Remove(id);
    }
    all.Sweep();
}
void History::Merge() {
    if (done.size() < 2) return;
    Step last = std::move(done.back()); done.pop_back(); Step& s = done.back();
    for (auto& [id, w] : last) if (const auto i = s.find(id); i == s.end()) s[id] = std::move(w); else { i->second.has = w.has; i->second.after = std::move(w.after); }
}
bool History::Undo(Pieces& all) { if (done.empty()) return false; Apply(all, done.back(), true); undone.push_back(std::move(done.back())); done.pop_back(); return true; }
bool History::Redo(Pieces& all) { if (undone.empty()) return false; Apply(all, undone.back(), false); done.push_back(std::move(undone.back())); undone.pop_back(); return true; }
}
