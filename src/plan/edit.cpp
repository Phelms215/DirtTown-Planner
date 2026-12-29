#include "edit.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace plan {
uint32_t Stand(Pen& p, const Thing& t, const Spot& s) {
    for (const auto& [id, o] : p.all.All()) if (o.type == t.type && std::hypot(o.at[0] - s.x, o.at[2] - s.z) < .1) return id;
    Piece n; n.type = t.type; n.layer = t.layer; n.plan = p.drawing; n.at[0] = s.x; n.at[1] = Height(t, s, p.ground); n.at[2] = s.z; n.yaw = s.yaw;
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
uint32_t Split(Pen& p, uint32_t line, double x, double z) {
    const Piece* l = p.all.Get(line); if (!l || l->ends.size() != 2) return 0;
    const Piece was = *l; const Thing* t = p.kinds.Find(was.type); const Piece *a = p.all.Get(was.ends[0]), *b = p.all.Get(was.ends[1]); if (!t || !a || !b) return 0;
    const double ux = b->at[0] - a->at[0], uz = b->at[2] - a->at[2], q = std::clamp(((x - a->at[0]) * ux + (z - a->at[2]) * uz) / std::max(1e-6, ux * ux + uz * uz), 0., 1.);
    const double y0 = LineEnd(p.all, *t, was, 0), y1 = LineEnd(p.all, *t, was, 1), y = y0 + (y1 - y0) * q;
    Piece m; m.type = POINT; m.layer = was.layer; m.plan = was.plan; m.at[0] = a->at[0] + ux * q; m.at[1] = y; m.at[2] = a->at[2] + uz * q;
    const uint32_t id = p.all.Add(m); p.all.Remove(line);
    Piece one = was, two = was; one.ends = { was.ends[0], id }; two.ends = { id, was.ends[1] };
    if (t->depth > 0) { one.more.Set("y", Array{ y0, y }); two.more.Set("y", Array{ y, y1 }); }
    p.all.Add(one); p.all.Add(two); return id;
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
void Shift(Pen& p, const std::vector<uint32_t>& ids, double dx, double dz, float turn) {
    const Dot m = Middle(p.all, ids); const double s = std::sin(turn), c = std::cos(turn); std::map<uint32_t, double> rose;
    for (uint32_t i : Standing(p.all, ids)) if (Piece* q = p.all.Edit(i)) {
        const double px = q->at[0] - m.x, pz = q->at[2] - m.z, g0 = p.ground(q->at[0], q->at[2]), x = m.x + px * c + pz * s + dx, z = m.z - px * s + pz * c + dz, g1 = p.ground(x, z), up = std::isfinite(g0) && std::isfinite(g1) ? g1 - g0 : 0;
        q->at[0] = x; q->at[1] += up; q->at[2] = z; q->yaw = std::remainder(q->yaw + turn, 6.2831853f); rose[i] = up;
    }
    std::vector<std::pair<uint32_t, Array>> deep;
    for (const auto& [id, l] : p.all.All()) if (l.ends.size() == 2 && (rose.count(l.ends[0]) || rose.count(l.ends[1]))) if (const std::vector<double> y = l.more.Numbers("y"); y.size() == 2) deep.push_back({ id, Array{ y[0] + (rose.count(l.ends[0]) ? rose[l.ends[0]] : 0), y[1] + (rose.count(l.ends[1]) ? rose[l.ends[1]] : 0) } });
    for (const auto& [id, y] : deep) p.all.Edit(id)->more.Set("y", y);
}
}
