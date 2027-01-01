#include "gaps.h"
#include <algorithm>
#include <cmath>

namespace plan {
static constexpr double BODY = .3, LEAST = .01;                    // meters: how deep stairs are below the edges of their steps, and the smallest opening worth having
bool Deck(const Thing& t) { return t.on_top && !t.faces; }
struct Part { double x, z, yaw, w, from, to; };                    // seen from x, z along yaw: from there to there, and w wide
static std::vector<Part> Parts(const Climb& m, double under, double top) {
    std::vector<Part> v;
    for (const Flight& f : m.flights) {                            // the line along the edges of the steps begins one riser up
        if (f.steps < 1 || !(f.rise > 1e-4) || !(f.run > 1e-4)) continue; const double k = f.run / f.rise, l = f.run * f.steps, from = std::max(0., ((under - HEADROOM - f.at.y) / f.rise - 1) * f.run), to = std::min(l, (top + BODY - f.at.y) * k);
        if (to > from + LEAST) v.push_back({ f.at.x, f.at.z, f.yaw, f.wide, from, to });
    }
    for (const Landing& a : m.landings) if (a.at.y + HEADROOM > under + 1e-6 && a.at.y - BODY < top) v.push_back({ a.at.x, a.at.z, a.yaw, a.wide, -a.l / 2, a.l / 2 });
    return v;
}
static double Top(const Climb& m) { double y = -1e9; for (const Flight& f : m.flights) y = std::max(y, f.at.y + f.rise * f.steps); for (const Landing& a : m.landings) y = std::max(y, a.at.y); return y; }
// Two of them that make one bigger rectangle are one
static void Join(std::vector<Gap>& v) {
    constexpr double e = 1e-4; for (size_t i = 0; i < v.size(); i++) for (size_t j = 0; j < v.size(); j++) if (i != j) {
        Gap &a = v[i], b = v[j]; const bool along = std::fabs(a.x - b.x) < e && std::fabs(a.w - b.w) < e && std::fabs(std::fabs(a.z - b.z) - (a.l + b.l) / 2) < e, across = std::fabs(a.z - b.z) < e && std::fabs(a.l - b.l) < e && std::fabs(std::fabs(a.x - b.x) - (a.w + b.w) / 2) < e; if (!along && !across) continue;
        if (along) { const double lo = std::min(a.z - a.l / 2, b.z - b.l / 2), hi = std::max(a.z + a.l / 2, b.z + b.l / 2); a.z = (lo + hi) / 2; a.l = hi - lo; } else { const double lo = std::min(a.x - a.w / 2, b.x - b.w / 2), hi = std::max(a.x + a.w / 2, b.x + b.w / 2); a.x = (lo + hi) / 2; a.w = hi - lo; }
        v.erase(v.begin() + (long)j); Join(v); return;
    }
}
std::vector<Gap> Gaps(const Piece& f, const Pieces& all, const Catalog& c) {
    std::vector<Gap> out; const Thing* t = c.Find(f.type); if (!t || !Deck(*t) || !f.ends.empty()) return out;
    const Size e = Extent(*t, f); const double under = f.at[1], top = under + e.h, s = std::sin(f.yaw), k = std::cos(f.yaw), W = e.w / 2, L = e.l / 2;
    for (const auto& [id, q] : all.All()) {
        const Thing* o = q.ends.empty() ? c.Find(q.type) : nullptr; if (!o || !o->climb || q.at[1] > under - .3) continue;
        { const Size n = Extent(*o, q); if (std::hypot(q.at[0] - f.at[0], q.at[2] - f.at[2]) > std::hypot(n.w, n.l) / 2 + std::hypot(W, L) + 1) continue; }
        const Climb m = o->climb(q); if (Top(m) < under - .05) continue;      // they end below it
        const std::vector<Part> parts = Parts(m, under, top); std::vector<Gap> mine; bool along = true; for (const Part& p : parts) { const double turn = std::fabs(std::remainder(p.yaw - f.yaw, 1.5707963267948966)); along &= turn < .004; }
        double lo[2] = { 1e9, 1e9 }, hi[2] = { -1e9, -1e9 };
        for (const Part& p : parts) {
            std::vector<Dot> v; const double n = std::sin(p.yaw), h = std::cos(p.yaw); for (const auto& [a, b] : { std::pair{ -p.w / 2, p.from }, { p.w / 2, p.from }, { p.w / 2, p.to }, { -p.w / 2, p.to } }) { const double x = p.x + a * h + b * n - f.at[0], z = p.z - a * n + b * h - f.at[2]; v.push_back({ x * k - z * s, x * s + z * k }); }
            for (int side = 0; side < 4 && !v.empty(); side++) {   // what of it lies on this floor
                auto In = [&](const Dot& d) { return side == 0 ? d.x + W : side == 1 ? W - d.x : side == 2 ? d.z + L : L - d.z; }; std::vector<Dot> w;
                for (size_t i = 0; i < v.size(); i++) { const Dot &a = v[i], &b = v[(i + 1) % v.size()]; const double u = In(a), r = In(b); if (u >= 0) w.push_back(a); if ((u > 0 && r < 0) || (u < 0 && r > 0)) { const double q_ = u / (u - r); w.push_back({ a.x + (b.x - a.x) * q_, a.z + (b.z - a.z) * q_ }); } }
                v = std::move(w);
            }
            if (v.empty()) continue; if (along) { lo[0] = lo[1] = 1e9; hi[0] = hi[1] = -1e9; }
            for (const Dot& d : v) { lo[0] = std::min(lo[0], d.x); hi[0] = std::max(hi[0], d.x); lo[1] = std::min(lo[1], d.z); hi[1] = std::max(hi[1], d.z); }
            if (along && hi[0] - lo[0] > LEAST && hi[1] - lo[1] > LEAST) mine.push_back({ (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, hi[0] - lo[0], hi[1] - lo[1], id });
        }
        if (!along && hi[0] - lo[0] > LEAST && hi[1] - lo[1] > LEAST) mine.push_back({ (lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, hi[0] - lo[0], hi[1] - lo[1], id });
        Join(mine); out.insert(out.end(), mine.begin(), mine.end());
    }
    return out;
}
bool Open(const Piece& f, double x, double z, const Pieces& all, const Catalog& c) {
    const double dx = x - f.at[0], dz = z - f.at[2], s = std::sin(f.yaw), k = std::cos(f.yaw), u = dx * k - dz * s, v = dx * s + dz * k; const Thing* t = c.Find(f.type); if (!t || !Deck(*t)) return false;
    for (const Gap& g : Gaps(f, all, c)) if (std::fabs(u - g.x) < g.w / 2 && std::fabs(v - g.z) < g.l / 2) return true;
    return false;
}

// ---- how high stairs have to be. The floor they end at is the lowest one that is over the end of them
static bool Over(const Thing& t, const Piece& p, const Pieces& all, const Catalog& c, double* high) {
    const Option* h = nullptr; for (const Option& o : t.options) if (o.key == "height") h = &o; if (!t.climb || !h) return false; const Climb m = t.climb(p); if (m.flights.empty()) return false;
    const Flight& f = m.flights.back(); const double x = f.at.x + std::sin(f.yaw) * f.run * f.steps, z = f.at.z + std::cos(f.yaw) * f.run * f.steps; bool found = false;
    for (const auto& [id, q] : all.All()) if (q.ends.empty()) if (const Thing* o = c.Find(q.type); o && Deck(*o) && Covers(*o, q, x, z, .3)) if (const double y = q.at[1] + Extent(*o, q).h - p.at[1]; y >= h->least - 1e-6 && y <= h->most + 1e-6 && q.at[1] > p.at[1] - .05 && (!found || y < *high)) { *high = y; found = true; }
    return found;
}
bool ToFloor(const Thing& t, Piece* p, const Pieces& all, const Catalog& c) { double y = 0; if (!Over(t, *p, all, c, &y)) return false; p->more.Set("height", std::round(y * 1e4) / 1e4); return true; }
bool OnFloor(const Thing& t, const Piece& p, const Pieces& all, const Catalog& c) { double y = 0; return !Over(t, p, all, c, &y) || std::fabs(y - Extent(t, p).h) < .01; }
}
