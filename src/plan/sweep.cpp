#include "sweep.h"
#include <algorithm>
#include <cmath>

namespace plan {
static constexpr double TAU = 6.28318530717959;
size_t Clicks(Sweep s) { return s == Sweep::arc ? 3 : 2; }
static double Flat2(V3 a, V3 b) { return std::hypot(b.x - a.x, b.z - a.z); }
static std::vector<V3> Corners(V3 a, V3 b, double yaw) {
    const double s = std::sin(yaw), c = std::cos(yaw), dx = b.x - a.x, dz = b.z - a.z, u = dx * c - dz * s, v = dx * s + dz * c;
    return { a, { a.x + u * c, a.y, a.z - u * s }, { b.x, a.y, b.z }, { a.x + v * s, a.y, a.z + v * c } };
}
// The circle through three places. false: they lie on one line
static bool Round(V3 a, V3 b, V3 c, V3* mid, double* r) {
    const double bx = b.x - a.x, bz = b.z - a.z, cx = c.x - a.x, cz = c.z - a.z, d = 2 * (bx * cz - bz * cx), bb = bx * bx + bz * bz, cc = cx * cx + cz * cz; if (std::fabs(d) < 1e-3 * std::max(1., std::sqrt(bb * cc))) return false;
    const double x = (cz * bb - bz * cc) / d, z = (bx * cc - cx * bb) / d; *mid = { a.x + x, a.y, a.z + z }; *r = std::hypot(x, z); return *r < 2000;
}
Outline Trace(Sweep s, const std::vector<V3>& at, double yaw, double piece, int least) {
    Outline o; if (at.size() < Clicks(s)) return o; const V3 a = at[0], b = at[1];
    auto Bend = [&](V3 mid, double r, double from, double turn, bool shut) {      // turn: how far around, with its sign
        o.r = r; o.m = std::fabs(turn) * r; const int n = std::clamp((int)std::ceil(o.m / std::max(.05, piece) - 1e-6), std::max(3, (int)std::ceil(least * std::fabs(turn) / TAU)), 400);
        for (int i = 0; i < n + !shut; i++) { const double k = from + turn * i / n; o.p.push_back({ mid.x + std::sin(k) * r, a.y, mid.z + std::cos(k) * r }); } o.closed = shut;
    };
    if (s == Sweep::line) { o.p = { a, { b.x, a.y, b.z } }; o.m = Flat2(a, b); }
    else if (s == Sweep::box) { o.p = Corners(a, b, yaw); o.closed = true; o.m = 2 * (Flat2(o.p[0], o.p[1]) + Flat2(o.p[1], o.p[2])); if (Flat2(o.p[0], o.p[1]) < .2 || Flat2(o.p[1], o.p[2]) < .2) o.p.clear(); }
    else if (s == Sweep::circle) { if (const double r = Flat2(a, b); r >= .4) Bend(a, r, std::atan2(b.x - a.x, b.z - a.z), TAU, true); }
    else if (Flat2(a, b) >= .4) {
        V3 mid; double r = 0;
        if (!Round(a, b, at[2], &mid, &r)) { o.p = { a, { b.x, a.y, b.z } }; o.m = Flat2(a, b); return o; }
        auto Way = [&](V3 p) { return std::atan2(p.x - mid.x, p.z - mid.z); }; auto On = [](double v) { v = std::fmod(v, TAU); return v < 0 ? v + TAU : v; };
        const double from = Way(a), to = On(Way(b) - from), by = On(Way(at[2]) - from); Bend(mid, r, from, by < to ? to : to - TAU, false); o.p.back() = { b.x, a.y, b.z };
    }
    return o;
}
std::vector<std::vector<Dot>> Ways(Sweep s, const std::vector<V3>& at, double yaw) {
    std::vector<std::vector<Dot>> v; const Outline o = Trace(s, at, yaw, 3, 32); if (o.p.size() < 2) return v; auto D = [](V3 p) { return Dot{ p.x, p.z }; };
    if (s == Sweep::box) for (size_t i = 0; i < 4; i++) v.push_back({ D(o.p[i]), D(o.p[(i + 1) % 4]) });      // each side by itself, or its corners would be rounded
    else if (s == Sweep::circle) { const size_t n = o.p.size(), half = n / 2; v.resize(2); for (size_t i = 0; i <= half; i++) v[0].push_back(D(o.p[i])); for (size_t i = half; i <= n; i++) v[1].push_back(D(o.p[i % n])); }
    else { v.push_back({}); for (const V3& p : o.p) v[0].push_back(D(p)); }
    return v;
}
int Enclose(Pen& p, const Thing& t, const Outline& o, std::string* why) {
    int n = 0; const size_t c = o.p.size(); std::string first; for (size_t i = 0; i + (o.closed ? 0 : 1) < c; i++) { std::string w; if (Upright(p, t, o.p[i], o.p[(i + 1) % c], &w)) n++; else if (first.empty()) first = w; }
    if (!n && why) *why = first.empty() ? "Make it a bit bigger" : first;
    return n;
}
int LayAll(Pen& p, const Thing& t, const std::vector<std::vector<Dot>>& ways, std::string* why) {
    int n = 0; const Piece d = Draft(p, t); if (ways.empty()) { if (why) *why = "Make it a bit bigger"; return 0; }
    for (const auto& w : ways) for (const Dot& q : w) if (!std::isfinite(p.ground(q.x, q.z))) { if (why) *why = "Part of that is off the map"; return 0; }
    for (const auto& w : ways) { const Course c = Way(t, d, w, p.all, p.kinds, p.ground, .3); if (!c.off) n += Lay(p, t, c); }
    if (!n && why) *why = "Make it a bit bigger";
    return n;
}
std::vector<V3> Square(V3 a, V3 b, double yaw, bool straight, V3 from, V3 to) {
    if (straight) return { a, b };
    auto Wall_ = [](V3 n) { return std::hypot(n.x, n.z) > .7; }; const bool wall = Wall_(from), wall2 = Wall_(to), level = std::fabs(from.y) > .7; if (std::fabs(b.y - a.y) <= .02) b.y = a.y;
    std::vector<V3> v{ a }; auto To = [&](V3 q) { const V3 d = q - v.back(); if (Dot3(d, d) > 1e-4) v.push_back(q); }; if (!level) To({ a.x, b.y, a.z }); const double y = level ? a.y : b.y;
    if (wall) yaw = std::atan2(from.x, from.z); else if (wall2) yaw = std::atan2(to.x, to.z);
    const double s = std::sin(yaw), c = std::cos(yaw), dx = b.x - a.x, dz = b.z - a.z; double u = dx * c - dz * s;      // along the wall, and then away from it
    if (wall && wall2) { const double t = std::atan2(to.x, to.z), k = std::sin(t - yaw); if (std::fabs(k) > .2) u = (dx * std::sin(t) + dz * std::cos(t)) / k; }      // as far as where both walls meet
    To({ a.x + u * c, y, a.z - u * s }); if (level) To({ b.x, y, b.z }); To(b); if (v.size() > 1) v.back() = b; return v;
}
V3 Beside(const Thing& t, const Hit& h, const Pieces& all, const Catalog& c, V3* out) {
    const double off = std::max(.02, t.w / 2) + .01; V3 at = h.at + h.out * off; *out = h.out; const Piece* o = all.Get(h.piece); const Thing* k = o ? c.Find(o->type) : nullptr;
    if (!k || !o->ends.empty() || k->spread || k->cover || k->opening || k->w >= 1.5 || k->l >= 1.5) return at;
    const Size e = Extent(*k, *o); if (k->on_wall) { *out = { std::sin(o->yaw), 0, std::cos(o->yaw) }; at = V3{ o->at[0], h.at.y, o->at[2] } + *out * (off - e.l / 2); }      // as far from the wall as all the rest of it
    else if (k->on_ceiling) { *out = { 0, -1, 0 }; at = { o->at[0], o->at[1] + e.h - off, o->at[2] }; } else { *out = {}; at.x = o->at[0]; at.z = o->at[2]; } return at;
}
int LayRun(Pen& p, const Thing& t, const std::vector<V3>& at, std::string* why) {
    auto no = [&](const char* s) { if (why) *why = s; return 0; }; if (at.size() < 2) return no("Click where it goes to");
    for (const V3& q : at) if (!std::isfinite(p.ground(q.x, q.z))) return no("Part of that is off the map");
    uint32_t was = 0; int n = 0; for (const V3& q : at) {
        uint32_t id = 0; for (const auto& [i, o] : p.all.All()) if (o.type == POINT && o.layer == t.layer && std::fabs(o.at[0] - q.x) + std::fabs(o.at[1] - q.y) + std::fabs(o.at[2] - q.z) < .04) id = i;
        if (!id) { Piece m; m.type = POINT; m.layer = t.layer; m.plan = p.drawing; m.at[0] = q.x; m.at[1] = q.y; m.at[2] = q.z; id = p.all.Add(m); }
        if (was && was != id) { Piece l = Draft(p, t); l.ends = { was, id }; n += p.all.Add(l) != 0; } was = id;
    }
    return n;
}
bool Wedge(V3 a, double wa, V3 b, double wb, V3* x, V3* z) {
    const double turn = a.x * b.z - a.z * b.x; if (std::fabs(turn) < .02) return false; const double s = turn > 0 ? 1 : -1;
    *x = { a.z * s * wa, 0, -a.x * s * wa }; *z = { -b.z * s * wb, 0, b.x * s * wb }; if (x->z * z->x - x->x * z->z < 0) std::swap(*x, *z); return true;
}
}
