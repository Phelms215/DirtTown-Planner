#include "edit.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace plan {
uint32_t Stand(Pen& p, const Thing& t, const Spot& s) {
    for (const auto& [id, o] : p.all.All()) if (o.type == t.type && std::hypot(o.at[0] - s.x, o.at[2] - s.z) < .1) return id;
    Piece n; n.type = t.type; n.layer = t.layer; n.plan = p.drawing; n.at[0] = s.x; n.at[1] = Foot(t, s, p.all, p.kinds, p.ground); n.at[2] = s.z; n.yaw = s.yaw;
    return p.all.Add(n);
}
uint32_t String(Pen& p, const Thing& line, uint32_t a, uint32_t b, std::string* why) {
    auto no = [&](const std::string& w) { if (why) *why = w; return 0u; };
    const Piece *pa = p.all.Get(a), *pb = p.all.Get(b); if (!pa || !pb || a == b) return no("");
    for (const auto& [id, o] : p.all.All()) if (o.type == line.type && o.ends.size() == 2 && ((o.ends[0] == a && o.ends[1] == b) || (o.ends[0] == b && o.ends[1] == a))) return no("");
    const double m = std::hypot(pa->at[0] - pb->at[0], pa->at[2] - pb->at[2]);
    if (line.reach > 0 && m > line.reach + .05) { char s[120]; snprintf(s, sizeof s, "That is %.0f m. The most is %.0f m", m, line.reach); return no(s); }
    Piece n; n.type = line.type; n.layer = line.layer; n.plan = p.drawing; n.ends = { a, b };
    if (line.depth > 0) n.more.Set("y", Array{ LineEnd(p.all, line, n, 0), LineEnd(p.all, line, n, 1) });
    return p.all.Add(n);
}
int StandRow(Pen& p, const Thing& t, const std::vector<Spot>& row, std::string* why) {
    const Thing* link = t.link.empty() ? nullptr : p.kinds.Find(t.link); uint32_t last = 0; int n = 0; double y = 0;
    for (const Spot& s : row) {
        const uint32_t id = Stand(p, t, s); if (!id) continue;
        n++;
        if (link && last) if (const uint32_t l = String(p, *link, last, id, why); l && link->depth > 0) {      // a drain falls all along the row
            Piece* e = p.all.Edit(l); const std::vector<double> d = e->more.Numbers("y"); const double from = last && n > 2 ? std::min(y, d[0]) : d[0];
            y = link->fall > 0 ? std::min(d[1], from - link->fall * Length(*e, p.all)) : d[1]; e->more.Set("y", Array{ from, y });
        }
        last = id;
    }
    return n;
}
std::vector<uint32_t> Bend(Pen& p, uint32_t line, const std::vector<Along>& at) {
    const Piece* l = p.all.Get(line); const Thing* t = l ? p.kinds.Find(l->type) : nullptr; if (!t || l->ends.size() != 2 || at.empty()) return {};
    const Piece was = *l; const double end = LineEnd(p.all, *t, was, 1); double from = LineEnd(p.all, *t, was, 0); std::vector<uint32_t> out; uint32_t last = was.ends[0];
    for (size_t i = 0; i <= at.size(); i++) {
        uint32_t to = was.ends[1]; const double y = i < at.size() ? at[i].y : end;
        if (i < at.size()) { Piece m; m.type = POINT; m.layer = was.layer; m.plan = was.plan; m.at[0] = at[i].x; m.at[1] = y; m.at[2] = at[i].z; out.push_back(to = p.all.Add(m)); }
        Piece s = was; s.ends = { last, to }; if (t->depth > 0) s.more.Set("y", Array{ from, y });
        if (i) out.push_back(p.all.Add(s)); else *p.all.Edit(line) = s;      // the first stretch is the line that was there
        last = to; from = y;
    }
    return out;
}
uint32_t Split(Pen& p, uint32_t line, double x, double z) {
    const Piece* l = p.all.Get(line); if (!l || l->ends.size() != 2) return 0;
    const Thing* t = p.kinds.Find(l->type); const Piece *a = p.all.Get(l->ends[0]), *b = p.all.Get(l->ends[1]); if (!t || !a || !b) return 0;
    const double ux = b->at[0] - a->at[0], uz = b->at[2] - a->at[2], q = std::clamp(((x - a->at[0]) * ux + (z - a->at[2]) * uz) / std::max(1e-6, ux * ux + uz * uz), 0., 1.);
    Along w{}; w.x = a->at[0] + ux * q; w.z = a->at[2] + uz * q; w.y = LineEnd(p.all, *t, *l, 0) * (1 - q) + LineEnd(p.all, *t, *l, 1) * q;
    const std::vector<uint32_t> made = Bend(p, line, { w }); return made.empty() ? 0 : made[0];
}
int Lay(Pen& p, const Thing& t, const Course& c) {
    uint32_t was = 0; int n = 0; const size_t count = c.p.size();
    for (size_t i = 0; i < count; i++) {
        const bool first = i == 0, last = i + 1 == count; uint32_t id = first ? c.first : last ? c.last : 0; const uint32_t line = first ? c.first_line : last ? c.last_line : 0;
        if (!id && line) id = Split(p, line, c.p[i].x, c.p[i].z);
        if (!id) { Piece m; m.type = POINT; m.layer = t.layer; m.plan = p.drawing; m.at[0] = c.p[i].x; m.at[1] = c.p[i].y; m.at[2] = c.p[i].z; id = p.all.Add(m); }
        if (was && id && was != id) {
            Piece l; l.type = t.type; l.layer = t.layer; l.plan = p.drawing; l.ends = { was, id };
            if (t.depth > 0) l.more.Set("y", Array{ c.p[i - 1].y, c.p[i].y });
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
    auto At = [&](const Piece& q) { const Thing* t = p.kinds.Find(q.type); return !t || (Flat(*t) && !PadUnder(*t, q.at[0], q.at[2], p.all, p.kinds, q.id)) ? p.ground(q.at[0], q.at[2]) : Foot(*t, { q.at[0], q.at[2], q.yaw }, p.all, p.kinds, p.ground, q.id); };
    for (uint32_t i : what) if (const Piece* q = p.all.Get(i)) was[i] = At(*q);
    for (const auto& [i, g] : was) { Piece* q = p.all.Edit(i); const double px = q->at[0] - m.x, pz = q->at[2] - m.z; q->at[0] = m.x + px * c + pz * s + dx; q->at[2] = m.z - px * s + pz * c + dz; q->yaw = std::remainder(q->yaw + turn, 6.2831853f); }
    for (const auto& [i, g] : was) if (const Piece* q = p.all.Get(i)) if (const Thing* t = p.kinds.Find(q->type); t && Flat(*t)) {
        const Piece* below = PadUnder(*t, q->at[0], q->at[2], p.all, p.kinds, i); flat.push_back(i); if (below && was.count(below->id)) continue;      // a slab goes with the gravel below it
        const double now = At(*q); sum += std::isfinite(g) && std::isfinite(now) ? now - g : 0; lowest++;
    }
    for (uint32_t i : flat) p.all.Edit(i)->at[1] += rose[i] = sum / std::max(1, lowest);      // a pad stays level, and comes first: the rest may stand on it
    for (const auto& [i, g] : was) if (!rose.count(i)) { Piece* q = p.all.Edit(i); const double now = At(*q); q->at[1] += rose[i] = std::isfinite(g) && std::isfinite(now) ? now - g : 0; }
    std::vector<std::pair<uint32_t, Array>> deep;
    for (const auto& [id, l] : p.all.All()) if (l.ends.size() == 2 && (rose.count(l.ends[0]) || rose.count(l.ends[1]))) if (const std::vector<double> y = l.more.Numbers("y"); y.size() == 2) deep.push_back({ id, Array{ y[0] + (rose.count(l.ends[0]) ? rose[l.ends[0]] : 0), y[1] + (rose.count(l.ends[1]) ? rose[l.ends[1]] : 0) } });
    for (const auto& [id, y] : deep) p.all.Edit(id)->more.Set("y", y);
    return Fit(p, ids, rose);
}
std::string Print(const Pen& p, const std::vector<uint32_t>& ids, double x, double z) {
    Pieces all = p.all; std::set<uint32_t> in = Standing(all, ids); in.insert(ids.begin(), ids.end());
    for (uint32_t i : in) if (Piece* q = all.Edit(i)) {
        const Thing* t = p.kinds.Find(q->type);
        if (q->ends.empty()) { const double g = !t || Flat(*t) ? p.ground(q->at[0], q->at[2]) : Foot(*t, { q->at[0], q->at[2], q->yaw }, p.all, p.kinds, p.ground, i); if (std::isfinite(g)) q->more.Set("over", q->at[1] - g); continue; }
        if (!t || t->depth <= 0) continue;
        double d[2]; for (int e = 0; e < 2; e++) { const Piece* o = all.Get(q->ends[(size_t)e]); d[e] = LineEnd(p.all, *t, *q, e) - (o ? p.ground(o->at[0], o->at[2]) : NAN); }
        if (std::isfinite(d[0] + d[1])) q->more.Set("under", Array{ d[0], d[1] });
    }
    return all.Copy(ids, x, z);
}
std::vector<uint32_t> Rest(Pen& p, const std::vector<uint32_t>& ids) {
    std::map<uint32_t, double> rose; for (uint32_t i : ids) if (const Piece* q = p.all.Get(i); q && q->ends.empty()) rose[i] = -q->at[1];
    std::vector<uint32_t> flat; double sum = 0; auto Pad = [&](const Piece& q) { const Thing* t = p.kinds.Find(q.type); return t && Flat(*t); };
    for (uint32_t i : ids) if (Piece* q = p.all.Edit(i); q && q->ends.empty() && Pad(*q)) { const double g = p.ground(q->at[0], q->at[2]); sum += (std::isfinite(g) ? g : 0) + q->more.Number("over", 0) - q->at[1]; q->more.Drop("over"); flat.push_back(i); }
    for (uint32_t i : flat) p.all.Edit(i)->at[1] += sum / (double)flat.size();
    for (uint32_t i : ids) if (Piece* q = p.all.Edit(i); q && q->ends.empty() && !Pad(*q)) {      // these may stand on the pads
        const Thing* t = p.kinds.Find(q->type); const double over = q->more.Number("over", 0), g = p.ground(q->at[0], q->at[2]); q->more.Drop("over");
        q->at[1] = (t ? Foot(*t, { q->at[0], q->at[2], q->yaw }, p.all, p.kinds, p.ground, i) : std::isfinite(g) ? g : 0) + over;
    }
    for (uint32_t i : ids) if (Piece* q = p.all.Edit(i); q && q->ends.size() == 2) {
        const Thing* t = p.kinds.Find(q->type); const std::vector<double> under = q->more.Numbers("under"); q->more.Drop("under"); if (!t || t->depth <= 0) continue;
        double y[2]; for (int e = 0; e < 2; e++) { const Piece* o = p.all.Get(q->ends[(size_t)e]); const double g = o ? p.ground(o->at[0], o->at[2]) : 0; y[e] = (std::isfinite(g) ? g : 0) + (under.size() == 2 ? under[(size_t)e] : -t->depth); }
        q->more.Set("y", Array{ y[0], y[1] });
    }
    for (auto& [i, up] : rose) up += p.all.Get(i)->at[1];
    return Fit(p, ids, rose);
}
int StandPad(Pen& p, const Thing& t, const std::vector<Spot>& spots) {
    double y = 0; bool found = false; int n = 0;
    for (const auto& [id, o] : p.all.All()) if (!found && o.type == t.type) for (const Spot& s : spots) if (std::hypot(o.at[0] - s.x, o.at[2] - s.z) < t.w * 1.05) { y = o.at[1]; found = true; break; }
    if (!found && !spots.empty()) if (const Piece* below = PadUnder(t, spots[0].x, spots[0].z, p.all, p.kinds)) { y = below->at[1] + p.kinds.Find(below->type)->h; found = true; }      // a slab on gravel
    if (!found) { double sum = 0; int m = 0; for (const Spot& s : spots) for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) if (const double g = p.ground(s.x + i * t.w / 3, s.z + j * t.l / 3); std::isfinite(g)) { sum += g; m++; } if (m) y = sum / m; }
    for (const Spot& s : spots) { const size_t had = p.all.All().size(); const uint32_t id = Stand(p, t, s); n += id != 0; if (p.all.All().size() > had) p.all.Edit(id)->at[1] = y; }
    return n;
}
void Sink(Pen& p, const std::vector<uint32_t>& ids, double up) {
    std::set<uint32_t> move; const std::set<uint32_t> own(ids.begin(), ids.end());
    for (uint32_t i : ids) if (const Piece* q = p.all.Get(i)) {
        if (q->ends.empty()) {                                     // what stands on a pad goes up and down with it
            move.insert(i); if (const Thing* t = p.kinds.Find(q->type); t && Flat(*t)) for (const auto& [id, o] : p.all.All()) if (id != i && o.ends.empty()) if (const Thing* k = p.kinds.Find(o.type)) if (PadUnder(*k, o.at[0], o.at[2], p.all, p.kinds, id) == q && std::fabs(o.at[1] - q->at[1] - t->h) < .05) move.insert(id);
            continue;
        }
        const Thing* t = p.kinds.Find(q->type); if (!t || (t->shape != Shape::road && t->depth <= 0)) continue;
        for (uint32_t e : q->ends) if (const Piece* o = p.all.Get(e); o && o->type == POINT) move.insert(e);
    }
    std::vector<std::pair<uint32_t, Array>> deep;
    for (const auto& [id, l] : p.all.All()) if (l.ends.size() == 2) if (const Thing* t = p.kinds.Find(l.type); t && t->depth > 0) {
        double y[2]; bool any = false;
        for (int e = 0; e < 2; e++) { const Piece* o = p.all.Get(l.ends[(size_t)e]); const bool with = own.count(id) || (o && o->type == POINT && move.count(o->id)); y[e] = LineEnd(p.all, *t, l, e) + (with ? up : 0); any |= with; }
        if (any) deep.push_back({ id, Array{ y[0], y[1] } });
    }
    for (const auto& [id, y] : deep) p.all.Edit(id)->more.Set("y", y);
    for (uint32_t i : move) p.all.Edit(i)->at[1] += up;
}
std::vector<uint32_t> Run(const Pen& p, uint32_t line) {
    const Piece* l = p.all.Get(line); if (!l || l->ends.size() != 2) return { line };
    const std::string type = l->type; const Thing* t = p.kinds.Find(type); std::multimap<uint32_t, uint32_t> at; for (const auto& [id, o] : p.all.All()) if (o.type == type && o.ends.size() == 2) for (uint32_t e : o.ends) at.insert({ e, id });
    std::set<uint32_t> in{ line }; std::vector<uint32_t> todo{ line };
    while (!todo.empty()) { const Piece* o = p.all.Get(todo.back()); todo.pop_back(); for (uint32_t e : o->ends) { if (t && !t->ends.empty()) in.insert(e); for (auto [i, end] = at.equal_range(e); i != end; ++i) if (in.insert(i->second).second) todo.push_back(i->second); } }
    return { in.begin(), in.end() };
}
}
