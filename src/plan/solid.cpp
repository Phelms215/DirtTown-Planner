#include "solid.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace plan {
bool Stands(const Piece& p, const Pieces& all, const Catalog& c, Wall* o) {
    if (p.ends.size() != 2) return false;
    const Thing* t = c.Find(p.type); if (!t || !t->upright) return false;
    const Piece *a = all.Get(p.ends[0]), *b = all.Get(p.ends[1]); if (!a || !b) return false;
    const Size s = Extent(*t, p); o->id = p.id; o->t = t; o->thick = s.w; o->high = s.h; o->a = { a->at[0], a->at[1], a->at[2] }; o->b = { b->at[0], b->at[1], b->at[2] };
    o->m = std::hypot(o->b.x - o->a.x, o->b.z - o->a.z); if (o->m < .01) return false;
    o->way = { (o->b.x - o->a.x) / o->m, 0, (o->b.z - o->a.z) / o->m }; return true;
}
std::vector<Wall> Walls(const Pieces& all, const Catalog& c) { std::vector<Wall> v; Wall w; for (const auto& [id, p] : all.All()) if (Stands(p, all, c, &w)) v.push_back(w); return v; }
bool Fits(const Wall& w, const Thing& t, const Piece& p, Hole* o) {
    if (!t.opening || !p.ends.empty() || std::fabs(w.Off(p.at[0], p.at[2])) > w.thick / 2 + .1) return false;
    const double x = w.Along(p.at[0], p.at[2]), low = p.at[1] - w.a.y; if (x < -.05 || x > w.m + .05 || low < -.1 || low > w.high - .05) return false;      // one that begins at its top is in the wall above
    if (std::fabs(std::cos(p.yaw) * w.way.x - std::sin(p.yaw) * w.way.z) < .95) return false;      // its width runs along the wall
    const Size s = Extent(t, p); *o = { p.id, x - s.w / 2, x + s.w / 2, std::max(0., low), low + s.h }; return true;
}
std::vector<Hole> Holes(const Wall& w, const Pieces& all, const Catalog& c, uint32_t but) {
    std::vector<Hole> v; Hole h; for (const auto& [id, p] : all.All()) if (id != but && p.ends.empty()) if (const Thing* t = c.Find(p.type); t && t->opening && Fits(w, *t, p, &h)) v.push_back(h);
    std::sort(v.begin(), v.end(), [](const Hole& a, const Hole& b) { return a.from < b.from; }); return v;
}

// ---- what it looks like
static V3 Turned(double x, double y, double z, const Piece& p) { const double s = std::sin(p.yaw), c = std::cos(p.yaw); return { p.at[0] + x * c + z * s, p.at[1] + y, p.at[2] - x * s + z * c }; }
static Face Quad(V3 a, V3 b, V3 c, V3 d) { return { { { a.x, a.y, a.z }, { b.x, b.y, b.z }, { c.x, c.y, c.z }, { d.x, d.y, d.z } } }; }
static void Edges(Solid* s, V3 a, V3 b, V3 c, V3 d) { s->edges.push_back({ a, b }); s->edges.push_back({ b, c }); s->edges.push_back({ c, d }); s->edges.push_back({ d, a }); }
// The solid parts of a wall: upright strips between its openings, each from one height to another
static std::vector<Strip> Strips(double x0, double x1, double high, const std::vector<Hole>& holes) {
    std::vector<double> at{ x0, x1 }; for (const Hole& h : holes) for (double x : { h.from, h.to }) if (x > x0 && x < x1) at.push_back(x);
    std::sort(at.begin(), at.end()); std::vector<Strip> v;
    for (size_t i = 0; i + 1 < at.size(); i++) {
        if (at[i + 1] - at[i] < 1e-4) continue;
        const double mid = (at[i] + at[i + 1]) / 2; std::vector<std::pair<double, double>> gone; for (const Hole& h : holes) if (h.from < mid && h.to > mid) gone.push_back({ h.low, std::min(h.high, high) });
        std::sort(gone.begin(), gone.end()); double y = 0; for (const auto& [lo, hi] : gone) { if (lo > y + 1e-4) v.push_back({ at[i], at[i + 1], y, lo }); y = std::max(y, hi); } if (y < high - 1e-4) v.push_back({ at[i], at[i + 1], y, high });
    }
    return v;
}
// Walls that meet at a corner reach through it, or there would be a notch
static double Reach(const Wall& w, const std::vector<Wall>& all, V3 end) {
    double more = 0; for (const Wall& o : all) if (o.id != w.id && std::fabs(o.a.y - w.a.y) < .3 && std::fabs(o.way.x * w.way.z - o.way.z * w.way.x) > .1) for (const V3& e : { o.a, o.b }) if (std::hypot(e.x - end.x, e.z - end.z) < .05) more = std::max(more, o.thick / 2);
    return more;
}
static void Beyond(const Wall& w, const Pieces& all, const Catalog& c, double* x0, double* x1) {
    std::vector<Wall> near_; for (const auto& [id, p] : all.All()) if (p.ends.size() == 2 && id != w.id) if (Wall o; Stands(p, all, c, &o)) near_.push_back(o);      // whatever mod it is from, and whether they share a point or not
    *x0 = -Reach(w, near_, w.a); *x1 = w.m + Reach(w, near_, w.b);
}
bool Reaching(const Wall& w, const Pieces& all, const Catalog& c, V3* from, V3* to) { if (!all.Get(w.id)) return false; double x0, x1; Beyond(w, all, c, &x0, &x1); *from = w.a + w.way * x0; *to = w.a + w.way * x1; return true; }
static Solid WallShape(const Wall& w, const Pieces& all, const Catalog& c) {
    Solid s; const std::vector<Hole> holes = Holes(w, all, c); double x0, x1; Beyond(w, all, c, &x0, &x1);
    const double t = w.thick / 2; auto At = [&](double x, double y, double side) { return V3{ w.a.x + w.way.x * x + w.way.z * side, w.a.y + y, w.a.z + w.way.z * x - w.way.x * side }; };
    for (const Strip& q : Strips(x0, x1, w.high, holes)) for (double side : { -t, t }) s.faces.push_back(Quad(At(q.from, q.low, side), At(q.to, q.low, side), At(q.to, q.high, side), At(q.from, q.high, side)));
    s.faces.push_back(Quad(At(x0, w.high, -t), At(x1, w.high, -t), At(x1, w.high, t), At(x0, w.high, t)));
    for (double x : { x0, x1 }) s.faces.push_back(Quad(At(x, 0, -t), At(x, 0, t), At(x, w.high, t), At(x, w.high, -t)));
    for (double side : { -t, t }) Edges(&s, At(x0, 0, side), At(x1, 0, side), At(x1, w.high, side), At(x0, w.high, side));
    for (double x : { x0, x1 }) { s.edges.push_back({ At(x, 0, -t), At(x, 0, t) }); s.edges.push_back({ At(x, w.high, -t), At(x, w.high, t) }); }
    for (const Hole& h : holes) {
        const double lo = std::max(x0, h.from), hi = std::min(x1, h.to), top = std::min(h.high, w.high); if (hi <= lo) continue;
        for (double x : { lo, hi }) s.faces.push_back(Quad(At(x, h.low, -t), At(x, h.low, t), At(x, top, t), At(x, top, -t)));
        s.faces.push_back(Quad(At(lo, top, -t), At(hi, top, -t), At(hi, top, t), At(lo, top, t))); if (h.low > .01) s.faces.push_back(Quad(At(lo, h.low, -t), At(hi, h.low, -t), At(hi, h.low, t), At(lo, h.low, t)));
        for (double side : { -t, t }) Edges(&s, At(lo, h.low, side), At(hi, h.low, side), At(hi, top, side), At(lo, top, side));
    }
    return s;
}
// ---- what covers a side of a wall
bool Behind(const Thing& t, const Piece& p, const Pieces& all, const Catalog& c, Wall* out, double* side) {
    if (!t.cover) return false; const double s = std::sin(p.yaw), k = std::cos(p.yaw); double best = .08;
    for (const auto& [id, o] : all.All()) if (Wall w; Stands(o, all, c, &w)) {
        const double to = s * w.way.z - k * w.way.x, off = w.Off(p.at[0], p.at[2]), x = w.Along(p.at[0], p.at[2]); if (std::fabs(to) < .98 || x < 0 || x > w.m || std::fabs(p.at[1] - w.a.y) > .3) continue;
        if (const double d = std::fabs(off * (to > 0 ? 1 : -1) - w.thick / 2 - Extent(t, p).l / 2); d < best) { best = d; *out = w; *side = to > 0 ? 1 : -1; }
    }
    return best < .08;
}
void Band(const Thing& t, const Piece& p, const Wall& w, double* low, double* high) { const double from = Set(t, p, "from"), up = Set(t, p, "up"); *high = up > .05 ? std::min(up, w.high) : w.high; *low = std::clamp(from, 0., std::max(0., *high - .1)); }
// It ends where the next wall begins on the inside of a corner, and goes around it on the outside
static double End(const Wall& w, const std::vector<Wall>& near_, V3 end, V3 on, double thick, double side) {
    double more = 0; for (const Wall& o : near_) for (int i = 0; i < 2; i++) {
        const V3 e = i ? o.b : o.a, far_ = i ? o.a : o.b; if (std::hypot(e.x - end.x, e.z - end.z) > .05) continue;
        const V3 d = far_ - e; const double to = (d.x * w.way.z - d.z * w.way.x) * side; if (std::fabs(to) < .1 * o.m) { if (d.x * on.x + d.z * on.z > 0) return 0; continue; }      // it goes straight on
        more = to > 0 ? -o.thick / 2 : o.thick / 2 + thick; if (to > 0) return more;
    }
    return more;
}
static Solid CoverShape(const Thing& t, const Piece& p, const Wall& w, double side, const Pieces& all, const Catalog& c) {
    Solid s; const std::vector<Hole> holes = Holes(w, all, c); std::vector<Wall> near_; for (const Wall& o : Walls(all, c)) if (o.id != w.id && std::fabs(o.a.y - w.a.y) < .3) near_.push_back(o);
    const double l = Extent(t, p).l, in = w.thick / 2 * side, out = (w.thick / 2 + l) * side; double low, high; Band(t, p, w, &low, &high); const double x0 = -End(w, near_, w.a, w.way * -1, l, side), x1 = w.m + End(w, near_, w.b, w.way, l, side);
    auto At = [&](double x, double y, double off) { return V3{ w.a.x + w.way.x * x + w.way.z * off, w.a.y + y, w.a.z + w.way.z * x - w.way.x * off }; }; auto Q = [&](double a, double b, double y0, double y1, double off) { s.faces.push_back(Quad(At(a, y0, off), At(b, y0, off), At(b, y1, off), At(a, y1, off))); };
    for (const Strip& q : Strips(x0, x1, w.high, holes)) if (const double y0 = std::max(low, q.low), y1 = std::min(high, q.high); y1 > y0 + 1e-4) Q(q.from, q.to, y0, y1, out);
    s.faces.push_back(Quad(At(x0, high, in), At(x1, high, in), At(x1, high, out), At(x0, high, out))); for (double x : { x0, x1 }) s.faces.push_back(Quad(At(x, low, in), At(x, low, out), At(x, high, out), At(x, high, in)));
    Edges(&s, At(x0, low, out), At(x1, low, out), At(x1, high, out), At(x0, high, out));
    for (const Hole& h : holes) if (const double y0 = std::max(low, h.low), y1 = std::min(high, h.high); y1 > y0 + .01) Edges(&s, At(h.from, y0, out), At(h.to, y0, out), At(h.to, y1, out), At(h.from, y1, out));
    return s;
}
// ---- a floor with openings in it. x and z from its corner
static Solid DeckShape(const Piece& p, const Size& e, const std::vector<Hole>& holes) {
    Solid s; auto At = [&](double x, double y, double z) { return Turned(x - e.w / 2, y, z - e.l / 2, p); }; std::vector<double> xs{ 0, e.w }, zs{ 0, e.l };
    for (const Hole& h : holes) { for (double x : { h.from, h.to }) xs.push_back(x); for (double z : { h.low, h.high }) zs.push_back(z); }
    for (auto* v : { &xs, &zs }) { std::sort(v->begin(), v->end()); v->erase(std::unique(v->begin(), v->end(), [](double a, double b) { return b - a < 1e-4; }), v->end()); }
    for (const Strip& q : Strips(0, e.w, e.l, holes)) for (double y : { 0., e.h }) s.faces.push_back(Quad(At(q.from, y, q.low), At(q.from, y, q.high), At(q.to, y, q.high), At(q.to, y, q.low)));
    const int nx = (int)xs.size() - 1, nz = (int)zs.size() - 1; auto Full = [&](int i, int j) { if (i < 0 || j < 0 || i >= nx || j >= nz) return false; const double x = (xs[(size_t)i] + xs[(size_t)i + 1]) / 2, z = (zs[(size_t)j] + zs[(size_t)j + 1]) / 2; return std::none_of(holes.begin(), holes.end(), [&](const Hole& h) { return x > h.from && x < h.to && z > h.low && z < h.high; }); };
    for (bool turned : { false, true }) {                          // its sides, outside and in the openings: where there is floor on one side only
        const auto &a = turned ? zs : xs, &b = turned ? xs : zs; const int na = turned ? nz : nx, nb = turned ? nx : nz; auto Side = [&](int i, int j) { const int u = turned ? Full(j, i - 1) : Full(i - 1, j), v = turned ? Full(j, i) : Full(i, j); return u - v; };
        for (int i = 0; i <= na; i++) for (int j = 0; j < nb; j++) if (const int d = Side(i, j)) {
            const int from = j; while (j + 1 < nb && Side(i, j + 1) == d) j++; const double u = a[(size_t)i], v0 = b[(size_t)from], v1 = b[(size_t)j + 1]; auto P = [&](double y, double v) { return turned ? At(v, y, u) : At(u, y, v); };
            s.faces.push_back(Quad(P(0, v0), P(0, v1), P(e.h, v1), P(e.h, v0))); s.edges.push_back({ P(0, v0), P(0, v1) }); s.edges.push_back({ P(e.h, v0), P(e.h, v1) }); if (!turned) for (double v : { v0, v1 }) s.edges.push_back({ P(0, v), P(e.h, v) });      // the upright ones are the ends of both ways: once is enough
        }
    }
    return s;
}
static std::vector<Hole> Cuts(const Thing& t, const Piece& p, const Size& e, const Pieces& all, const Catalog& c) { std::vector<Hole> v; if (Deck(t)) for (const Gap& g : Gaps(p, all, c)) v.push_back({ g.cause, g.x - g.w / 2 + e.w / 2, g.x + g.w / 2 + e.w / 2, g.z - g.l / 2 + e.l / 2, g.z + g.l / 2 + e.l / 2 }); return v; }
Solid Shape3(const Piece& p, const Pieces& all, const Catalog& c) {
    Solid s; const Thing* t = c.Find(p.type); if (!t) return s;
    if (Wall w; Stands(p, all, c, &w)) return WallShape(w, all, c);
    if (!p.ends.empty()) return s;
    if (Wall w; t->cover) if (double side; Behind(*t, p, all, c, &w, &side)) return CoverShape(*t, p, w, side, all, c);
    if (t->faces) {
        for (const Face& f : t->faces(p)) {
            V3 q[4]; for (int i = 0; i < 4; i++) q[i] = Turned(f.p[i][0], f.p[i][1], f.p[i][2], p);
            s.faces.push_back(Quad(q[0], q[1], q[2], q[3]));
            for (int i = 0; i < 4; i++) {                          // an edge two faces share is there once
                const V3 a = q[i], b = q[(i + 1) % 4]; auto Same = [](V3 u, V3 v) { return std::fabs(u.x - v.x) + std::fabs(u.y - v.y) + std::fabs(u.z - v.z) < 1e-3; }; if (Same(a, b)) continue;
                if (std::none_of(s.edges.begin(), s.edges.end(), [&](const Edge& e) { return (Same(e.a, a) && Same(e.b, b)) || (Same(e.a, b) && Same(e.b, a)); })) s.edges.push_back({ a, b });
            }
        }
        if (!s.faces.empty()) return s;
    }
    const Size e = Extent(*t, p); if (const std::vector<Hole> cuts = Cuts(*t, p, e, all, c); !cuts.empty()) return DeckShape(p, e, cuts);
    const double x = e.w / 2, z = e.l / 2, h = std::max(e.h, .02); auto At = [&](double i, double y, double j) { return Turned(i * x, y, j * z, p); };
    for (double y : { 0., h }) { s.faces.push_back(Quad(At(-1, y, -1), At(-1, y, 1), At(1, y, 1), At(1, y, -1))); Edges(&s, At(-1, y, -1), At(-1, y, 1), At(1, y, 1), At(1, y, -1)); }
    for (int i = 0; i < 4; i++) { static const double X[] = { -1, -1, 1, 1 }, Z[] = { -1, 1, 1, -1 }; const int j = (i + 1) % 4; s.faces.push_back(Quad(At(X[i], 0, Z[i]), At(X[j], 0, Z[j]), At(X[j], h, Z[j]), At(X[i], h, Z[i]))); s.edges.push_back({ At(X[i], 0, Z[i]), At(X[i], h, Z[i]) }); }
    return s;
}

const Form& Kept(const Piece& p, const Pieces& all, const Catalog& c) {
    static std::unordered_map<uint32_t, Form> kept; static unsigned plan_ = 0, kinds_ = 0; if (plan_ != all.Changes() || kinds_ != c.Changes()) { kept.clear(); plan_ = all.Changes(); kinds_ = c.Changes(); }
    if (const auto i = kept.find(p.id); i != kept.end()) return i->second;
    Form f; const Thing* t = c.Find(p.type); f.solid = Shape3(p, all, c); f.stands = Stands(p, all, c, &f.wall);
    if (f.stands) f.strips = Strips(0, f.wall.m, f.wall.high, Holes(f.wall, all, c));
    else if (t && t->shape == Shape::line && p.ends.size() == 2) { if (t->path) f.way = t->path(p, 0); if (const Piece *a = all.Get(p.ends[0]), *b = all.Get(p.ends[1]); a && b && f.way.size() < 2) f.way = { { a->at[0], a->at[1], a->at[2] }, { b->at[0], b->at[1], b->at[2] } }; }
    else if (t && Deck(*t)) { const Size e = Extent(*t, p); f.strips = Strips(0, e.w, e.l, Cuts(*t, p, e, all, c)); }
    f.lo = { 1e9, 1e9, 1e9 }; f.hi = { -1e9, -1e9, -1e9 }; auto Take = [&](double x, double y, double z) { f.lo = { std::min(f.lo.x, x), std::min(f.lo.y, y), std::min(f.lo.z, z) }; f.hi = { std::max(f.hi.x, x), std::max(f.hi.y, y), std::max(f.hi.z, z) }; };
    for (const Face& q : f.solid.faces) for (const auto& v : q.p) Take(v[0], v[1], v[2]); for (const Point& q : f.way) Take(q.x, q.y, q.z);
    return kept[p.id] = std::move(f);
}

// ---- what one looks at
static bool Past(const Ray& r, const Form& f, double more) {       // the ray goes by all of it
    const double from[3] = { r.from.x, r.from.y, r.from.z }, way[3] = { r.way.x, r.way.y, r.way.z }, lo[3] = { f.lo.x - more, f.lo.y - more, f.lo.z - more }, hi[3] = { f.hi.x + more, f.hi.y + more, f.hi.z + more }; double in = 0, end = 1e9;
    for (int i = 0; i < 3; i++) { if (std::fabs(way[i]) < 1e-9) { if (from[i] < lo[i] || from[i] > hi[i]) return true; continue; } const double a = (lo[i] - from[i]) / way[i], b = (hi[i] - from[i]) / way[i]; in = std::max(in, std::min(a, b)); end = std::min(end, std::max(a, b)); } return in > end;
}
// A box: middle of its foot, its own left and forward, half its width and length, and its height
static bool Box(const Ray& r, V3 foot, V3 left, V3 ahead, double w, double l, double h, double* away, V3* out) {
    const V3 d = r.from - foot; const double from[3] = { Dot3(d, left), d.y, Dot3(d, ahead) }, way[3] = { Dot3(r.way, left), r.way.y, Dot3(r.way, ahead) }, lo[3] = { -w, 0, -l }, hi[3] = { w, h, l };
    double in = -1e9, end = 1e9; int side = 0; for (int i = 0; i < 3; i++) {
        if (std::fabs(way[i]) < 1e-9) { if (from[i] < lo[i] || from[i] > hi[i]) return false; continue; }
        double a = (lo[i] - from[i]) / way[i], b = (hi[i] - from[i]) / way[i]; if (a > b) std::swap(a, b);
        if (a > in) { in = a; side = i; } end = std::min(end, b);
    }
    if (in > end || in < 0) return false;                          // in < 0: one is inside it, or it lies behind
    *away = in; const double s = way[side] > 0 ? -1 : 1; *out = side == 0 ? left * s : side == 1 ? V3{ 0, s, 0 } : ahead * s; return true;
}
static bool Triangle(const Ray& r, V3 a, V3 b, V3 c, double* away, V3* out) {
    const V3 u = b - a, v = c - a, n{ u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x }; const double m = std::sqrt(Dot3(n, n)), d = Dot3(n, r.way); if (m < 1e-9 || std::fabs(d) < 1e-9 * m) return false;
    const double t = Dot3(n, a - r.from) / d; if (t < 0) return false;
    const V3 p = r.from + r.way * t - a; const double uu = Dot3(u, u), uv = Dot3(u, v), vv = Dot3(v, v), pu = Dot3(p, u), pv = Dot3(p, v), det = uu * vv - uv * uv, i = (pu * vv - pv * uv) / det, j = (pv * uu - pu * uv) / det;
    if (i < -1e-6 || j < -1e-6 || i + j > 1 + 1e-6) return false;
    *away = t; *out = n * ((d > 0 ? -1 : 1) / m); return true;
}
static double Beside(const Ray& r, V3 a, V3 b, double* away) {     // how far the ray passes from a stretch of line
    const V3 u = b - a, w = r.from - a; const double uu = std::max(1e-9, Dot3(u, u)), ur = Dot3(u, r.way), uw = Dot3(u, w), rw = Dot3(r.way, w), det = uu - ur * ur; double q = det > 1e-9 ? (uw - ur * rw) / det : 0; q = std::clamp(q, 0., 1.);
    const V3 p = a + u * q; const double t = std::max(0., Dot3(p - r.from, r.way)); const V3 d = r.from + r.way * t - p; *away = t; return std::sqrt(Dot3(d, d));
}
bool Cast(const Ray& r, const Pieces& all, const Catalog& c, const Ground& g, double reach, const Seen& seen, Hit* o) {
    *o = {}; o->away = reach; double away; V3 out;
    auto Take = [&](uint32_t id) { if (away < o->away) { o->away = away; o->piece = id; o->ground = false; o->out = out; } };
    for (const auto& [id, p] : all.All()) {
        const Thing* t = c.Find(p.type); if (!t || (seen && !seen(p))) continue;
        const Form& f = Kept(p, all, c); if (Past(r, f, f.way.empty() ? .01 : std::max(.08, t->w / 2) + reach * .006)) continue;
        if (f.stands) { const Wall& w = f.wall; const V3 left{ w.way.z, 0, -w.way.x }; for (const Strip& s : f.strips) if (Box(r, w.a + w.way * ((s.from + s.to) / 2) + V3{ 0, s.low, 0 }, left, w.way, w.thick / 2, (s.to - s.from) / 2, s.high - s.low, &away, &out)) Take(id); continue; }
        if (!p.ends.empty()) {
            for (size_t i = 0; i + 1 < f.way.size(); i++) if (Beside(r, { f.way[i].x, f.way[i].y, f.way[i].z }, { f.way[i + 1].x, f.way[i + 1].y, f.way[i + 1].z }, &away) < std::max(.08, t->w / 2) + away * .006) { out = r.way * -1; Take(id); }
            continue;
        }
        if (t->cover || t->faces) { for (const Face& q : f.solid.faces) { V3 v[4]; for (int i = 0; i < 4; i++) v[i] = { q.p[i][0], q.p[i][1], q.p[i][2] }; if (Triangle(r, v[0], v[1], v[2], &away, &out) || Triangle(r, v[0], v[2], v[3], &away, &out)) Take(id); } continue; }
        const Size e = Extent(*t, p); const double s = std::sin(p.yaw), k = std::cos(p.yaw);
        if (Deck(*t)) { for (const Strip& q : f.strips) if (Box(r, Turned((q.from + q.to - e.w) / 2, 0, (q.low + q.high - e.l) / 2, p), { k, 0, -s }, { s, 0, k }, (q.to - q.from) / 2, (q.high - q.low) / 2, e.h, &away, &out)) Take(id); continue; }      // one looks through the openings of a floor
        if (Box(r, { p.at[0], p.at[1], p.at[2] }, { k, 0, -s }, { s, 0, k }, e.w / 2, e.l / 2, std::max(e.h, .02), &away, &out)) { if (t->opening) away -= .02; Take(id); }      // a door is taken before the wall it is in
    }
    double was = 0; const double step = .25;                       // the ground, a bit at a time, then exactly
    for (double d = 0; d <= o->away + step; d += step + d * .01) {
        const V3 p = r.from + r.way * d; const double y = g(p.x, p.z); if (!std::isfinite(y) || p.y > y) { was = d; continue; }
        double lo = was, hi = d; for (int i = 0; i < 20; i++) { const double m = (lo + hi) / 2; const V3 q = r.from + r.way * m; const double h = g(q.x, q.z); (std::isfinite(h) && q.y <= h ? hi : lo) = m; }
        if (hi < o->away) {
            o->away = hi; o->piece = 0; o->ground = true; o->out = { 0, 1, 0 }; const V3 q = r.from + r.way * hi;
            for (const auto& [id, l] : all.All()) if (l.ends.size() == 2 && (!seen || seen(l))) if (const Thing* t = c.Find(l.type); t && t->shape == Shape::road) if (const Piece *a = all.Get(l.ends[0]), *b = all.Get(l.ends[1]); a && b) {      // the road that is planned there
                const double ux = b->at[0] - a->at[0], uz = b->at[2] - a->at[2], s = std::clamp(((q.x - a->at[0]) * ux + (q.z - a->at[2]) * uz) / std::max(1e-6, ux * ux + uz * uz), 0., 1.); if (std::hypot(q.x - a->at[0] - ux * s, q.z - a->at[2] - uz * s) <= Wide(*t, l) / 2) { o->piece = id; break; }
            }
        }
        break;
    }
    o->at = r.from + r.way * o->away; return o->piece || o->ground;
}
bool Level(const Ray& r, double y, double reach, V3* out) { if (std::fabs(r.way.y) < 1e-4) return false; const double m = (y - r.from.y) / r.way.y; if (m < .05 || m > reach) return false; *out = r.from + r.way * m; return true; }
uint32_t Toward(const Ray& r, const Pieces& all, const Catalog& c, double reach, const Seen& takes) {
    uint32_t best = 0; double least = .06; for (const auto& [id, p] : all.All()) if (p.ends.empty()) if (const Thing* t = c.Find(p.type); t && (!takes || takes(p))) {
        const double h = Extent(*t, p).h; for (int i = 0; i <= 4; i++) { const V3 v = V3{ p.at[0], p.at[1] + h * i / 4, p.at[2] } - r.from; const double m = Dot3(v, r.way); if (m < .3 || m > reach) continue; const V3 o = v - r.way * m; const double off = std::max(0., std::sqrt(Dot3(o, o)) - std::max(t->w, t->l) / 2) / m; if (off < least) { least = off; best = id; } }
    }
    return best;
}
}
