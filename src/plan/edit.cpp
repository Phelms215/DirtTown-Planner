#include "edit.h"
#include "raise.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace plan {
static void Choose(const Pen& p, const Thing& t, Piece* n) { for (const Option& o : t.options) { const Value* v = p.set.Find(o.key); n->more.Set(o.key, v ? *v : Value(o.usual)); } }      // the usual value too: a mod may change it later, and what is planned stays as it is
uint32_t Stand(Pen& p, const Thing& t, const Spot& s, std::string* why) {
    const bool high = t.opening || t.on_wall || t.on_ceiling || t.on_top;      // these can be one above another
    if (!high) for (const auto& [id, o] : p.all.All()) if (o.type == t.type && std::hypot(o.at[0] - s.x, o.at[2] - s.z) < .1) return id;
    Piece n; n.type = t.type; n.layer = t.layer; n.plan = p.drawing; Choose(p, t, &n); const Size e = Extent(t, n); n.at[0] = s.x; n.at[1] = Foot(t, s, p.all, p.kinds, p.ground, 0, &e); n.at[2] = s.z; n.yaw = s.yaw;
    if (high) return Settle(t, &n, p.all, p.kinds, why) ? Raise(p, t, n, why) : 0;
    if (t.place && !t.place(&n, why)) return 0;
    if (!p.own) ToFloor(t, &n, p.all, p.kinds);
    return p.all.Add(n);
}
uint32_t String(Pen& p, const Thing& line, uint32_t a, uint32_t b, std::string* why) {
    auto no = [&](const std::string& w) { if (why) *why = w; return 0u; };
    const Piece *pa = p.all.Get(a), *pb = p.all.Get(b); if (!pa || !pb || a == b) return no("");
    for (const auto& [id, o] : p.all.All()) if (o.type == line.type && o.ends.size() == 2 && ((o.ends[0] == a && o.ends[1] == b) || (o.ends[0] == b && o.ends[1] == a))) return no("");
    if (std::string w; line.join && !line.join(pa, *pb, &w)) return no(w);
    Piece n; n.type = line.type; n.layer = line.layer; n.plan = p.drawing; n.ends = { a, b }; Choose(p, line, &n);
    return p.all.Add(n);
}
int StandRow(Pen& p, const Thing& t, const std::vector<Spot>& row, std::string* why) {
    const Thing* link = t.link.empty() ? nullptr : p.kinds.Find(t.link); uint32_t last = 0; int n = 0; Pen plain{ p.all, p.kinds, p.ground, p.drawing };      // the options in hand are for the things, not for what goes between them
    for (const Spot& s : row) { const uint32_t id = Stand(p, t, s, why); if (!id) continue; n++; if (link && last) String(plain, *link, last, id, why); last = id; }
    return n;
}
uint32_t Split(Pen& p, uint32_t line, double x, double z) {
    const Piece* l = p.all.Get(line); if (!l || l->ends.size() != 2) return 0;
    const Piece was = *l, *a = p.all.Get(was.ends[0]), *b = p.all.Get(was.ends[1]); if (!a || !b) return 0;
    const double ux = b->at[0] - a->at[0], uz = b->at[2] - a->at[2], q = std::clamp(((x - a->at[0]) * ux + (z - a->at[2]) * uz) / std::max(1e-6, ux * ux + uz * uz), 0., 1.);
    Piece m; m.type = POINT; m.layer = was.layer; m.plan = was.plan; m.at[0] = a->at[0] + ux * q; m.at[1] = a->at[1] + (b->at[1] - a->at[1]) * q; m.at[2] = a->at[2] + uz * q;
    const uint32_t id = p.all.Add(m); Piece next = was; next.ends = { id, was.ends[1] }; p.all.Edit(line)->ends = { was.ends[0], id }; p.all.Add(next); return id;      // the first stretch is the line that was there
}
int Lay(Pen& p, const Thing& t, const Course& c) {
    uint32_t was = 0; int n = 0; const size_t count = c.p.size();
    for (size_t i = 0; i < count; i++) {
        const bool first = i == 0, last = i + 1 == count; uint32_t id = first ? c.first : last ? c.last : 0; const uint32_t line = first ? c.first_line : last ? c.last_line : 0;
        if (!id && line) id = Split(p, line, c.p[i].x, c.p[i].z);
        if (!id) { Piece m; m.type = POINT; m.layer = t.layer; m.plan = p.drawing; m.at[0] = c.p[i].x; m.at[1] = c.p[i].y; m.at[2] = c.p[i].z; id = p.all.Add(m); }
        if (was && id && was != id) {
            Piece l; l.type = t.type; l.layer = t.layer; l.plan = p.drawing; l.ends = { was, id }; Choose(p, t, &l);
            n += p.all.Add(l) != 0;
        }
        was = id;
    }
    return n;
}
// The things among these, and those at the ends of the lines among these
static std::set<uint32_t> Standing(const Pieces& all, const std::vector<uint32_t>& ids) {
    std::set<uint32_t> s; for (uint32_t i : ids) if (const Piece* q = all.Get(i)) { if (q->ends.empty()) s.insert(i); else s.insert(q->ends.begin(), q->ends.end()); }
    return s;
}
Dot Middle(const Pieces& all, const std::vector<uint32_t>& ids) {
    double x0 = 1e9, x1 = -1e9, z0 = 1e9, z1 = -1e9;
    for (uint32_t i : Standing(all, ids)) if (const Piece* q = all.Get(i)) { x0 = std::min(x0, q->at[0]); x1 = std::max(x1, q->at[0]); z0 = std::min(z0, q->at[2]); z1 = std::max(z1, q->at[2]); }
    return x1 < x0 ? Dot{ 0, 0 } : Dot{ std::round((x0 + x1) * 2) / 4, std::round((z0 + z1) * 2) / 4 };      // on a quarter metre, so things on the grid stay on it
}
float TurnStep(const Pen& p, const std::vector<uint32_t>& ids) {
    for (uint32_t i : Standing(p.all, ids)) if (const Piece* q = p.all.Get(i)) if (const Thing* t = p.kinds.Find(q->type); t && !t->free) return 1.57079633f;
    return .26179939f;
}
std::vector<uint32_t> Shift(Pen& p, const std::vector<uint32_t>& ids, double dx, double dz, float turn) {
    const Dot m = Middle(p.all, ids); const double s = std::sin(turn), c = std::cos(turn); std::map<uint32_t, double> rose, was; std::vector<uint32_t> flat; double sum = 0; int lowest = 0; const std::set<uint32_t> what = Standing(p.all, ids);
    // how high the ground, or the pad below it, is where a piece stands
    auto At = [&](const Piece& q) { const Thing* t = p.kinds.Find(q.type); if (!t || (Flat(*t) && !PadUnder(*t, q.at[0], q.at[2], p.all, p.kinds, q.id))) return p.ground(q.at[0], q.at[2]); const Size e = Extent(*t, q); return Foot(*t, { q.at[0], q.at[2], q.yaw }, p.all, p.kinds, p.ground, q.id, &e); };
    std::map<uint32_t, uint32_t> on; for (uint32_t i : what) if (const Piece* q = p.all.Get(i)) if (const Thing* t = p.kinds.Find(q->type); t && t->spread && !t->on_top) for (uint32_t k : Carried(p.all, p.kinds, i)) if (what.count(k)) on[k] = i;      // a building goes up and down with its foundation, all of it alike
    for (uint32_t i : what) if (const Piece* q = p.all.Get(i)) was[i] = At(*q);
    for (const auto& [i, g] : was) { Piece* q = p.all.Edit(i); const double px = q->at[0] - m.x, pz = q->at[2] - m.z; q->at[0] = m.x + px * c + pz * s + dx; q->at[2] = m.z - px * s + pz * c + dz; q->yaw = std::remainder(q->yaw + turn, 6.2831853f); }
    for (const auto& [i, g] : was) if (const Piece* q = p.all.Get(i)) if (const Thing* t = p.kinds.Find(q->type); t && Flat(*t)) {
        const Piece* below = PadUnder(*t, q->at[0], q->at[2], p.all, p.kinds, i); flat.push_back(i); if (below && was.count(below->id)) continue;      // a slab goes with the gravel below it
        const double now = At(*q); sum += std::isfinite(g) && std::isfinite(now) ? now - g : 0; lowest++;
    }
    for (uint32_t i : flat) p.all.Edit(i)->at[1] += rose[i] = sum / std::max(1, lowest);      // a pad stays level, and comes first: the rest may stand on it
    for (const auto& [k, base] : on) if (!rose.count(base)) { Piece* q = p.all.Edit(base); const double g = was[base], now = At(*q); q->at[1] += rose[base] = std::isfinite(g) && std::isfinite(now) ? now - g : 0; }
    for (const auto& [k, base] : on) if (!rose.count(k)) p.all.Edit(k)->at[1] += rose[k] = rose[base];
    for (const auto& [i, g] : was) if (!rose.count(i)) { Piece* q = p.all.Edit(i); const double now = At(*q); q->at[1] += rose[i] = std::isfinite(g) && std::isfinite(now) ? now - g : 0; }
    Fit(p, rose); return ids;
}
static double Under_(const Pen& p, const Thing& t, const Piece& q) { const Size e = Extent(t, q); return Foot(t, { q.at[0], q.at[2], q.yaw }, p.all, p.kinds, p.ground, q.id, &e); }
std::string Print(const Pen& p, const std::vector<uint32_t>& ids, double x, double z) {
    Pieces all = p.all; std::set<uint32_t> in = Standing(all, ids); in.insert(ids.begin(), ids.end());
    for (uint32_t i : in) if (Piece* q = all.Edit(i)) {
        const Thing* t = p.kinds.Find(q->type);
        if (q->ends.empty()) { const double g = !t || Flat(*t) ? p.ground(q->at[0], q->at[2]) : Under_(p, *t, *q); if (std::isfinite(g)) q->more.Set("over", q->at[1] - g); }
    }
    return all.Copy(ids, x, z);
}
std::vector<uint32_t> Rest(Pen& p, const std::vector<uint32_t>& ids) {
    std::map<uint32_t, double> rose; for (uint32_t i : ids) if (const Piece* q = p.all.Get(i); q && q->ends.empty()) rose[i] = -q->at[1];
    std::vector<uint32_t> flat; double sum = 0; auto Pad = [&](const Piece& q) { const Thing* t = p.kinds.Find(q.type); return t && Flat(*t); };
    for (uint32_t i : ids) if (Piece* q = p.all.Edit(i); q && q->ends.empty() && Pad(*q)) { const double g = p.ground(q->at[0], q->at[2]); sum += (std::isfinite(g) ? g : 0) + q->more.Number("over", 0) - q->at[1]; q->more.Drop("over"); flat.push_back(i); }
    for (uint32_t i : flat) p.all.Edit(i)->at[1] += sum / (double)flat.size();
    std::map<uint32_t, uint32_t> on; const std::set<uint32_t> mine(ids.begin(), ids.end()); for (uint32_t i : ids) if (const Piece* q = p.all.Get(i)) if (const Thing* t = p.kinds.Find(q->type); t && t->spread && !t->on_top) for (uint32_t k : Carried(p.all, p.kinds, i)) if (mine.count(k)) on[k] = i;      // a building stays as it was on its foundation
    for (uint32_t i : ids) if (Piece* q = p.all.Edit(i); q && q->ends.empty() && !Pad(*q) && !on.count(i)) {      // these may stand on the pads
        const Thing* t = p.kinds.Find(q->type); const double over = q->more.Number("over", 0), g = p.ground(q->at[0], q->at[2]); q->more.Drop("over");
        q->at[1] = (t ? Under_(p, *t, *q) : std::isfinite(g) ? g : 0) + over;
    }
    for (const auto& [k, base] : on) { Piece* q = p.all.Edit(k); q->more.Drop("over"); q->at[1] += p.all.Get(base)->at[1] + rose[base]; }
    for (auto& [i, up] : rose) up += p.all.Get(i)->at[1];
    Fit(p, rose); return ids;
}
int StandPad(Pen& p, const Thing& t, const std::vector<Spot>& spots, std::string* why) {
    double y = 0; bool found = false; int n = 0;
    for (const auto& [id, o] : p.all.All()) if (!found && o.type == t.type) for (const Spot& s : spots) if (std::hypot(o.at[0] - s.x, o.at[2] - s.z) < t.w * 1.05) { y = o.at[1]; found = true; break; }
    if (!found && !spots.empty()) if (const Piece* below = PadUnder(t, spots[0].x, spots[0].z, p.all, p.kinds)) { y = below->at[1] + Extent(*p.kinds.Find(below->type), *below).h; found = true; }      // a slab on gravel
    if (!found) { double sum = 0; int m = 0; for (const Spot& s : spots) for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) if (const double g = p.ground(s.x + i * t.w / 3, s.z + j * t.l / 3); std::isfinite(g)) { sum += g; m++; } if (m) y = sum / m; }
    for (const Spot& s : spots) { const size_t had = p.all.All().size(); const uint32_t id = Stand(p, t, s, why); n += id != 0; if (id && p.all.All().size() > had) p.all.Edit(id)->at[1] = y; }
    return n;
}
void Sink(Pen& p, const std::vector<uint32_t>& ids, double up) {
    std::set<uint32_t> move;
    for (uint32_t i : ids) if (const Piece* q = p.all.Get(i)) {
        if (q->ends.empty()) {                                     // what stands on a pad goes up and down with it
            for (uint32_t k : Carried(p.all, p.kinds, i)) move.insert(k);
            move.insert(i); if (const Thing* t = p.kinds.Find(q->type); t && Flat(*t)) for (const auto& [id, o] : p.all.All()) if (id != i && o.ends.empty()) if (const Thing* k = p.kinds.Find(o.type)) if (PadUnder(*k, o.at[0], o.at[2], p.all, p.kinds, id) == q && std::fabs(o.at[1] - q->at[1] - t->h) < .05) move.insert(id);
            continue;
        }
        for (uint32_t e : q->ends) if (const Piece* o = p.all.Get(e); o && o->type == POINT) move.insert(e);
    }
    for (uint32_t i : move) p.all.Edit(i)->at[1] += up;
}
std::vector<uint32_t> Run(const Pen& p, uint32_t line) {
    const Piece* l = p.all.Get(line); if (!l || l->ends.size() != 2) return { line };
    const std::string type = l->type; std::multimap<uint32_t, uint32_t> at; for (const auto& [id, o] : p.all.All()) if (o.type == type && o.ends.size() == 2) for (uint32_t e : o.ends) at.insert({ e, id });
    std::set<uint32_t> in{ line }; std::vector<uint32_t> todo{ line };
    while (!todo.empty()) { const Piece* o = p.all.Get(todo.back()); todo.pop_back(); for (uint32_t e : o->ends) { if (const Piece* q = p.all.Get(e); q && q->type != POINT) in.insert(e); for (auto [i, end] = at.equal_range(e); i != end; ++i) if (in.insert(i->second).second) todo.push_back(i->second); } }
    return { in.begin(), in.end() };
}
}
