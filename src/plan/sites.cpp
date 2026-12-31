#include "sites.h"
#include <algorithm>
#include <cmath>

namespace plan {
bool ReadPlot(const Piece& p, Plot* o) {
    if (p.type != SITE) return false; const double w = p.more.Number("width"), l = p.more.Number("length"); if (!(w > 0 && l > 0) || !std::isfinite(w + l)) return false;
    *o = { p.id, p.more.Text("name"), p.at[0] - w / 2, p.at[2] - l / 2, p.at[0] + w / 2, p.at[2] + l / 2 }; return true;
}
bool PlotOf(const Pieces& all, uint32_t id, Plot* o) { const Piece* p = all.Get(id); return p && ReadPlot(*p, o); }
std::vector<Plot> Plots(const Pieces& all) { std::vector<Plot> v; Plot s; for (const auto& [id, p] : all.All()) if (ReadPlot(p, &s)) v.push_back(s); return v; }
std::string PlotName(const Pieces& all) { const std::vector<Plot> v = Plots(all); for (int n = 1;; n++) { const std::string s = "Site " + std::to_string(n); if (std::none_of(v.begin(), v.end(), [&](const Plot& p) { return p.name == s; })) return s; } }
uint32_t SetPlot(Pieces& all, Plot s, std::string* why) {
    auto no = [&](const char* t) { if (why) *why = t; return 0u; };
    if (!std::isfinite(s.x0 + s.x1 + s.z0 + s.z1)) return no("That is no place"); if (s.x0 > s.x1) std::swap(s.x0, s.x1); if (s.z0 > s.z1) std::swap(s.z0, s.z1);
    if (s.W() < LEAST_PLOT || s.L() < LEAST_PLOT) return no("Make it a bit bigger");
    Plot was; if (s.id && !PlotOf(all, s.id, &was)) return no("That site is gone"); if (s.name.empty()) s.name = s.id ? was.name : PlotName(all);
    Piece n; if (s.id) n = *all.Get(s.id); n.type = SITE; n.layer = "sites"; n.at[0] = (s.x0 + s.x1) / 2; n.at[2] = (s.z0 + s.z1) / 2; n.more.Set("name", s.name).Set("width", s.W()).Set("length", s.L());
    if (!s.id) return all.Add(n); if (!(n == *all.Get(s.id))) *all.Edit(s.id) = n; return s.id;
}

bool In(const Plot& s, double x, double z, double more) { return x >= s.x0 - more && x <= s.x1 + more && z >= s.z0 - more && z <= s.z1 + more; }
static void Corners(const Piece& p, const Catalog& c, Dot out[4]) {
    const Thing* t = c.Find(p.type); const Size e = t ? Extent(*t, p) : Size{ 0, 0, 0 }; const double s = std::sin(p.yaw), k = std::cos(p.yaw); static const double X[] = { -.5, .5, .5, -.5 }, Z[] = { -.5, -.5, .5, .5 };
    for (int i = 0; i < 4; i++) out[i] = { p.at[0] + X[i] * e.w * k + Z[i] * e.l * s, p.at[2] - X[i] * e.w * s + Z[i] * e.l * k };
}
bool Within(const Plot& s, const Piece& p, const Pieces& all, const Catalog& c) {
    if (p.ends.size() == 2) { const Piece *a = all.Get(p.ends[0]), *b = all.Get(p.ends[1]); return a && b && In(s, a->at[0], a->at[2]) && In(s, b->at[0], b->at[2]); }
    Dot q[4]; Corners(p, c, q); return std::all_of(q, q + 4, [&](const Dot& d) { return In(s, d.x, d.z); });
}
static bool Crosses(const Plot& s, Dot a, Dot b) {                 // does this stretch pass over it
    double lo = 0, hi = 1; const double from[2] = { a.x, a.z }, way[2] = { b.x - a.x, b.z - a.z }, least[2] = { s.x0, s.z0 }, most[2] = { s.x1, s.z1 };
    for (int i = 0; i < 2; i++) { if (std::fabs(way[i]) < 1e-9) { if (from[i] < least[i] || from[i] > most[i]) return false; continue; } double u = (least[i] - from[i]) / way[i], v = (most[i] - from[i]) / way[i]; if (u > v) std::swap(u, v); lo = std::max(lo, u); hi = std::min(hi, v); }
    return lo <= hi;
}
bool Touches(const Plot& s, const Piece& p, const Pieces& all, const Catalog& c) {
    if (p.ends.size() == 2) { const Piece *a = all.Get(p.ends[0]), *b = all.Get(p.ends[1]); return a && b && Crosses(s, { a->at[0], a->at[2] }, { b->at[0], b->at[2] }); }
    Dot q[4]; Corners(p, c, q); for (int i = 0; i < 4; i++) if (Crosses(s, q[i], q[(i + 1) % 4])) return true;
    const Thing* t = c.Find(p.type); return t && Covers(*t, p, (s.x0 + s.x1) / 2, (s.z0 + s.z1) / 2, 0);      // it lies under all of the site
}
bool Kept(const Plot& s, const std::map<uint32_t, Piece>& before, const Pieces& all, const Catalog& c) {
    Pieces was; bool made = false; auto Was = [&]() -> const Pieces& { if (!made) { for (const auto& [id, p] : before) was.Put(p); made = true; } return was; };
    auto Moved = [](const Piece& a, const Piece& b) { return a.at[0] != b.at[0] || a.at[2] != b.at[2]; };
    for (const auto& [id, p] : before) {
        const Piece* n = all.Get(id); if (n && *n == p) continue; if (p.type == SITE) return false;
        if (p.type == POINT) { if (n && Moved(p, *n) && !(In(s, n->at[0], n->at[2]) && In(s, p.at[0], p.at[2]))) return false; continue; }      // one that went away went with its line
        if (!Touches(s, p, Was(), c)) return false; if (!n) continue;
        if (!Within(s, *n, all, c) && (Within(s, p, Was(), c) || Moved(p, *n) || p.yaw != n->yaw || p.ends != n->ends)) return false;      // one that lies partly on it may be changed, not moved
    }
    for (const auto& [id, p] : all.All()) if (!before.count(id) && !Within(s, p, all, c)) return false;
    return true;
}

std::vector<Edge> Border(const Plot& s, const Ground& g) {
    std::vector<Edge> v; const Dot q[4] = { { s.x0, s.z0 }, { s.x1, s.z0 }, { s.x1, s.z1 }, { s.x0, s.z1 } }; double last = 0; auto High = [&](double x, double z) { const double y = g(x, z); return std::isfinite(y) ? last = y : last; }; High((s.x0 + s.x1) / 2, (s.z0 + s.z1) / 2);
    for (int i = 0; i < 4; i++) {
        const Dot a = q[i], b = q[(i + 1) % 4]; const double m = std::hypot(b.x - a.x, b.z - a.z); const int n = std::clamp((int)std::ceil(m / 2), 1, 40); V3 from{ a.x, High(a.x, a.z), a.z }; v.push_back({ from, from + V3{ 0, 2, 0 } });
        for (int k = 1; k <= n; k++) { const double t = (double)k / n; const V3 to{ a.x + (b.x - a.x) * t, High(a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t), a.z + (b.z - a.z) * t }; for (double up : { .1, 1. }) v.push_back({ from + V3{ 0, up, 0 }, to + V3{ 0, up, 0 } }); from = to; }
    }
    return v;
}
Seat3 Overlook(const Plot& s, const Ground& g) {
    const double x = (s.x0 + s.x1) / 2, z = (s.z0 + s.z1) / 2, big = std::max(s.W(), s.L()), back = std::clamp(big * .35, 5., 30.), up = std::clamp(big * .6, 6., 150.); double floor_ = g(x, z), here = g(x, s.z1 + back); if (!std::isfinite(floor_)) floor_ = 0; if (!std::isfinite(here)) here = floor_;
    Seat3 o; o.at = { x, std::max(floor_ + up, here + 2), s.z1 + back }; o.pitch = (float)-std::atan2(o.at.y - floor_, o.at.z - z); return o;
}
}
