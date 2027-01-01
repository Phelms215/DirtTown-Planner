#include "survey.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <map>
#include <set>

namespace plan {
static double Flat_(const Point& a, const Point& b) { return std::hypot(a.x - b.x, a.z - b.z); }
static double Nearest(const std::vector<Point>& v, const Point& p) { double d = 1e18; for (const Point& q : v) d = std::min(d, Flat_(p, q)); return d; }

// ---- roads
std::vector<Track> Tracks(const Pieces& all, const std::vector<uint32_t>& lines) {
    struct End { uint32_t line; int end; bool operator<(const End& o) const { return line != o.line ? line < o.line : end < o.end; } bool operator==(const End& o) const { return line == o.line && end == o.end; } };
    std::map<uint32_t, std::vector<End>> at; std::set<uint32_t> in; for (uint32_t i : lines) if (const Piece* p = all.Get(i); p && p->ends.size() == 2 && p->ends[0] != p->ends[1] && all.Get(p->ends[0]) && all.Get(p->ends[1]) && in.insert(i).second) for (int e = 0; e < 2; e++) at[p->ends[(size_t)e]].push_back({ i, e });
    const auto Away = [&](const End& e) { const Piece* l = all.Get(e.line); const Piece *a = all.Get(l->ends[(size_t)e.end]), *b = all.Get(l->ends[(size_t)(1 - e.end)]); const double x = b->at[0] - a->at[0], z = b->at[2] - a->at[2], m = std::max(1e-9, std::hypot(x, z)); return Dot{ x / m, z / m }; };
    std::map<End, End> next; for (const auto& [node, ends] : at) {
        if (ends.size() == 2) { next[ends[0]] = ends[1]; next[ends[1]] = ends[0]; continue; }
        struct Pair { double turn; End a, b; }; std::vector<Pair> pairs; for (size_t i = 0; i < ends.size(); i++) for (size_t k = i + 1; k < ends.size(); k++) { const Dot a = Away(ends[i]), b = Away(ends[k]); pairs.push_back({ a.x * b.x + a.z * b.z, ends[i], ends[k] }); }
        std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.turn < b.turn; });
        for (const Pair& p : pairs) if (p.turn < -.7 && !next.count(p.a) && !next.count(p.b)) { next[p.a] = p.b; next[p.b] = p.a; }      // within 45 degrees of straight on
    }
    std::vector<Track> out; std::set<uint32_t> done; const auto Put = [&](Track& t, uint32_t node) { const Piece* q = all.Get(node); t.p.push_back({ q->at[0], q->at[1], q->at[2] }); };
    for (uint32_t i : in) if (!done.count(i)) {
        End from{ i, 0 }; bool loop = false; for (auto n = next.find(from); n != next.end(); n = next.find(from)) { from = { n->second.line, 1 - n->second.end }; if (from.line == i) { loop = true; from = { i, 0 }; break; } }      // back to where it begins
        Track t; t.loop = loop; Put(t, all.Get(from.line)->ends[(size_t)from.end]);
        for (End e = from;;) { done.insert(e.line); t.ids.push_back(e.line); const End far_{ e.line, 1 - e.end }; Put(t, all.Get(e.line)->ends[(size_t)far_.end]); const auto n = next.find(far_); if (n == next.end() || done.count(n->second.line)) break; e = n->second; }
        out.push_back(std::move(t));
    }
    return out;
}
std::vector<Point> Ditch(const std::vector<Point>& line, double depth, const Ground& ground) {
    std::vector<Point> v; if (line.size() < 2) return v;
    for (size_t i = 0; i + 1 < line.size(); i++) {
        const Point &a = line[i], &b = line[i + 1]; const double m = std::hypot(b.x - a.x, b.z - a.z); if (m < 1e-6) continue; const double sx = (b.z - a.z) / m * 4, sz = -(b.x - a.x) / m * 4; const int n = std::max(1, (int)std::ceil(m));
        for (int k = v.empty() ? 0 : 1; k <= n; k++) { const double t = (double)k / n, x = a.x + (b.x - a.x) * t, z = a.z + (b.z - a.z) * t; double h[3] = { ground(x, z), ground(x + sx, z + sz), ground(x - sx, z - sz) }; for (double& q : h) if (!std::isfinite(q)) q = std::isfinite(h[0]) ? h[0] : a.y + (b.y - a.y) * t; std::sort(h, h + 3); v.push_back({ x, h[1] - depth, z }); }
    }
    std::vector<Point> even = v; for (size_t i = 0; i < v.size(); i++) { const size_t r = std::min({ i, v.size() - 1 - i, (size_t)4 }); double s = 0; for (size_t k = i - r; k <= i + r; k++) s += v[k].y; even[i].y = s / (double)(2 * r + 1); }
    return even;
}
std::vector<Track> TracksOf(const Pen& p, const std::vector<uint32_t>& picked) {
    std::vector<uint32_t> roads; for (uint32_t i : picked) if (const Piece* q = p.all.Get(i); q && q->ends.size() == 2) if (const Thing* t = p.kinds.Find(q->type); t && t->shape == Shape::road) roads.push_back(i);
    if (roads.size() != 1) return Tracks(p.all, roads);
    std::vector<Track> v = Tracks(p.all, Run(p, roads[0])); std::erase_if(v, [&](const Track& t) { return std::find(t.ids.begin(), t.ids.end(), roads[0]) == t.ids.end(); }); return v;
}

// The game: begin with the two farthest apart, then take in again and again the stick farthest from those that are in, where it makes the line the least longer. In floats, as there
std::vector<int> Order(const std::vector<Point>& sticks) {
    const int n = (int)sticks.size(); std::vector<int> by((size_t)n); for (int i = 0; i < n; i++) by[(size_t)i] = i;
    std::vector<float> x, z; for (const Point& p : sticks) { x.push_back((float)p.x); z.push_back((float)p.z); }
    const auto X = [&](int i) { return x[(size_t)i]; }; const auto Z = [&](int i) { return z[(size_t)i]; };
    std::stable_sort(by.begin(), by.end(), [&](int a, int b) { return X(a) != X(b) ? X(a) < X(b) : Z(a) < Z(b); }); if (n < 3) return by;
    const auto D = [&](int a, int b) { return std::hypot(X(a) - X(b), Z(a) - Z(b)); };
    int a = by[0], b = by[1]; float far_ = -1; for (int i = 0; i < n; i++) for (int k = i + 1; k < n; k++) if (const float d = D(by[(size_t)i], by[(size_t)k]); d > far_) { far_ = d; a = by[(size_t)i]; b = by[(size_t)k]; }
    std::vector<int> way{ a, b }; std::vector<char> in((size_t)n, 0); in[(size_t)a] = in[(size_t)b] = 1; std::vector<float> close((size_t)n); for (int i = 0; i < n; i++) close[(size_t)i] = std::min(D(i, a), D(i, b));
    while ((int)way.size() < n) {
        int p = -1; float most = -1; for (int i : by) if (!in[(size_t)i] && close[(size_t)i] > most) { most = close[(size_t)i]; p = i; }
        if (p < 0) break;
        size_t place = 0; float cost = D(p, way.front()); for (size_t i = 0; i + 1 < way.size(); i++) if (const float c = D(way[i], p) + D(p, way[i + 1]) - D(way[i], way[i + 1]); c < cost) { cost = c; place = i + 1; }
        if (D(way.back(), p) < cost) place = way.size();
        way.insert(way.begin() + (long)place, p); in[(size_t)p] = 1; for (int i = 0; i < n; i++) close[(size_t)i] = std::min(close[(size_t)i], D(i, p));
    }
    if (const int f = way.front(), l = way.back(); X(f) > X(l) || (X(f) == X(l) && Z(f) > Z(l))) std::reverse(way.begin(), way.end());
    return way;
}
bool Runs(const std::vector<Point>& s) { const std::vector<int> o = Order(s); bool up = true, down = true; for (size_t i = 0; i < o.size(); i++) { up &= o[i] == (int)i; down &= o[i] == (int)(o.size() - 1 - i); } return up || down; }
// The game: the nearest stretch of the line, past its ends the last one goes on. Within `soft` of a stick the next stretch's slope is mixed in
double Level(const std::vector<Point>& s, double soft, double x, double z, int* stretch) {
    if (s.empty()) return NAN;
    if (s.size() == 1) return s[0].y;
    const auto Along = [&](size_t i) { const double ux = s[i + 1].x - s[i].x, uz = s[i + 1].z - s[i].z; return ((x - s[i].x) * ux + (z - s[i].z) * uz) / std::max(1e-12, ux * ux + uz * uz); };
    const auto High = [&](size_t i, double q) { return s[i].y + (s[i + 1].y - s[i].y) * q; };
    size_t best = 0; double least = 1e18, at = 0; for (size_t i = 0; i + 1 < s.size(); i++) { double q = Along(i); if (i) q = std::max(0., q); if (i + 2 < s.size()) q = std::min(1., q); if (const double d = std::hypot(s[i].x + (s[i + 1].x - s[i].x) * q - x, s[i].z + (s[i + 1].z - s[i].z) * q - z); d < least) { least = d; best = i; at = q; } }
    if (stretch) *stretch = (int)best;
    double y = High(best, at); const double m = Flat_(s[best], s[best + 1]);
    const auto Mix = [&](double from, size_t other) { if (soft <= 0 || from < 0 || from >= soft) return; const double t = 1 - from / soft; y += (High(other, Along(other)) - High(best, at)) * .5 * t * t * (3 - 2 * t); };
    if (best) Mix(at * m, best - 1);
    if (best + 2 < s.size()) Mix((1 - at) * m, best + 1);
    return y;
}

namespace {
struct Path {                                                      // a track, by how far along it one is
    std::vector<Point> p; std::vector<double> s; bool loop;
    explicit Path(const Track& t) : loop(t.loop) { for (const Point& q : t.p) { const double d = p.empty() ? 0 : Flat_(p.back(), q); if (!p.empty() && d < .01) continue; s.push_back(s.empty() ? 0 : s.back() + d); p.push_back(q); } }
    double Long() const { return s.empty() ? 0 : s.back(); }
    Point At(double d) const { if (p.size() == 1) return p[0]; const size_t i = std::clamp<size_t>((size_t)(std::upper_bound(s.begin(), s.end(), d) - s.begin()), 1, p.size() - 1); const double q = std::clamp((d - s[i - 1]) / (s[i] - s[i - 1]), 0., 1.); const Point &a = p[i - 1], &b = p[i]; return { a.x + (b.x - a.x) * q, a.y + (b.y - a.y) * q, a.z + (b.z - a.z) * q }; }
};
struct Part { const Path* way; double from, to; std::vector<double> at; std::vector<Point> Spots() const { std::vector<Point> v; for (double d : at) v.push_back(way->At(d)); return v; } };
bool Fits(const Path& w, double a, double b, const Wish& want) {
    const Point p = w.At(a), q = w.At(b); const double ux = q.x - p.x, uz = q.z - p.z, m = ux * ux + uz * uz; if (b - a > want.apart + 1e-6) return false; if (m < 1e-9) return false;
    for (size_t i = (size_t)(std::upper_bound(w.s.begin(), w.s.end(), a + 1e-9) - w.s.begin()); i < w.s.size() && w.s[i] < b - 1e-9; i++) { const Point& o = w.p[i]; const double t = ((o.x - p.x) * ux + (o.z - p.z) * uz) / m; if (t < 0 || t > 1 || std::hypot(p.x + ux * t - o.x, p.z + uz * t - o.z) > want.side || std::fabs(p.y + (q.y - p.y) * t - o.y) > want.up) return false; }
    return true;
}
// The fewest that keep to the plan, from one end to the other: as far on as it goes, each time
void Spread(Part& c, double gap, const Wish& want) {
    c.at.clear(); if (c.to - c.from < gap) { c.at.push_back((c.from + c.to) / 2); return; }
    std::vector<double> can; for (size_t i = 0; i < c.way->s.size(); i++) { const double d = c.way->s[i]; if (!can.empty() || d > c.from) { const double was = can.empty() ? c.from : can.back(), to = std::min(d, c.to); const int n = std::max(1, (int)std::ceil((to - was) / std::min(5., want.apart) - 1e-6)); for (int k = 1; k <= n; k++) can.push_back(was + (to - was) * k / n); } if (d >= c.to) break; }
    double on = c.from; c.at.push_back(on); size_t i = 0;
    while (on < c.to - 1e-6) {
        double best = -1; int missed = 0; for (size_t k = i; k < can.size() && missed < 4; k++) { const double d = can[k]; if (d - on < gap || (d < c.to - 1e-6 && c.to - d < gap)) continue; if (best < 0 || Fits(*c.way, on, d, want)) { best = d; i = k + 1; missed = 0; } else missed++; }
        if (best < 0) best = c.to;
        c.at.push_back(on = best);
    }
}
}
static Sticks No(const std::string& why) { Sticks l; l.why = why; return l; }

Sticks Lay(const std::vector<Track>& tracks, const Rules& r, const Wish& want, const std::vector<Point>& taken) {
    std::vector<Path> ways; for (const Track& t : tracks) { for (const Point& q : t.p) if (!std::isfinite(q.x + q.y + q.z) || std::fabs(q.x) > 99000 || std::fabs(q.z) > 99000) return No("Part of it is off the map"); ways.emplace_back(t); }
    std::erase_if(ways, [](const Path& w) { return w.p.empty(); }); if (ways.empty()) return No("There is no road to stake");
    const double gap = r.gap * 1.1 + .05, between = std::max(1., gap * 1.5); std::vector<Part> parts, todo;
    for (const Path& w : ways) { const double m = w.Long(); if (w.loop && m > 8 * between) { todo.push_back({ &w, 0, m / 2, {} }); todo.push_back({ &w, m / 2 + between, m - between, {} }); } else todo.push_back({ &w, 0, m, {} }); }      // a loop in two halves: one color never closes a ring
    const auto Halve = [&](const Part& c) { const double m = (c.from + c.to) / 2; todo.push_back({ c.way, m + between / 2, c.to, {} }); todo.push_back({ c.way, c.from, m - between / 2, {} }); };
    const auto Settle = [&] { while (!todo.empty()) { Part c = todo.back(); todo.pop_back(); if (c.at.empty()) Spread(c, gap, want); if (c.at.size() > r.most || (!Runs(c.Spots()) && c.to - c.from > 4 * between)) Halve(c); else parts.push_back(std::move(c)); if (parts.size() + todo.size() > 64) return false; } return true; };
    if (!Settle()) return No("It is too long, or too winding, for the game's eight colors of sticks. Stake a part of it");
    // room to those that are there, and to the other parts where two of them meet: along the road, to the nearest place that is free
    std::vector<Point> all = taken; const auto Clear = [&](const Point& q) { return Nearest(all, q) >= gap; };
    const auto MakeRoom = [&](Part& c) {
        std::vector<double> v; for (double d : c.at) { bool put = false; for (double by = 0; by <= 3 && !put; by += .1) for (double to : { d + by, d - by }) if (to >= c.from - 1e-9 && to <= c.to + 1e-9 && (v.empty() || to - v.back() >= gap) && Clear(c.way->At(to))) { v.push_back(to); all.push_back(c.way->At(to)); put = true; break; } if (!put && (d == c.at.front() || d == c.at.back())) return false; }
        c.at = v; return !v.empty();
    };
    for (Part& c : parts) if (!MakeRoom(c)) return No("Other sticks stand in its way. Pull those first");
    // A machine keeps to the color of the nearest stick: where another color is nearer than the road's own, one more of its own goes there
    bool more = true; for (int round = 0; round < 20 && more; round++) {
        more = false; for (size_t i = 0; i < parts.size(); i++) {
            std::vector<Point> own = parts[i].Spots(), others = taken; for (size_t k = 0; k < parts.size(); k++) if (k != i) { const auto v = parts[k].Spots(); others.insert(others.end(), v.begin(), v.end()); }
            if (!others.empty()) for (double d = parts[i].from; d <= parts[i].to && own.size() <= r.most; d += 1) { const Point q = parts[i].way->At(d); const double a = Nearest(own, q), b = Nearest(others, q); if (a > 2 * gap && a > b && b > gap) { std::vector<double>& v = parts[i].at; v.insert(std::upper_bound(v.begin(), v.end(), d), d); own.push_back(q); more = true; } }
        }
    }
    for (Part& c : parts) { if (c.at.size() > r.most) return No("Other sticks stand too close along it. Pull those first, or stake a part of it"); }
    Sticks out; for (const Part& c : parts) {
        const std::vector<Point> s = c.Spots(); if (!Runs(s) && c.to - c.from > 4 * between) return No("The game would join the sticks of this road in the wrong order. Stake a part of it");
        for (double d = c.from; d <= c.to; d += .25) { const Point q = c.way->At(d); int on = 0; const double y = Level(s, r.soft, q.x, q.z, &on); out.up = std::max(out.up, std::fabs(y - q.y)); if (s.size() > 1) { const Point &a = s[(size_t)on], &b = s[(size_t)on + 1]; const double ux = b.x - a.x, uz = b.z - a.z; out.side = std::max(out.side, std::fabs((q.x - a.x) * uz - (q.z - a.z) * ux) / std::max(1e-9, std::hypot(ux, uz))); } }
        out.sets.push_back(s);
    }
    return out;
}

// ---- pads
std::vector<Slab> Slabs(const Pen& p, const std::vector<uint32_t>& picked) {
    std::vector<Slab> v; for (uint32_t i : picked) if (const Piece* q = p.all.Get(i); q && q->ends.empty()) if (const Thing* t = p.kinds.Find(q->type); t && Bears(*t)) { const Size e = Extent(*t, *q); v.push_back({ q->at[0], q->at[2], q->yaw, e.w, e.l, q->at[1] }); }
    const std::vector<Slab> all = v; std::erase_if(v, [&](const Slab& a) { return std::any_of(all.begin(), all.end(), [&](const Slab& b) { const double c = std::cos(b.yaw), s = std::sin(b.yaw), x = a.x - b.x, z = a.z - b.z; return b.y < a.y - .011 && std::fabs(x * c - z * s) < b.w / 2 && std::fabs(x * s + z * c) < b.l / 2; }); });      // a slab on its gravel: the ground is under the gravel
    return v;
}
static double Cross(const Point& o, const Point& a, const Point& b) { return (a.x - o.x) * (b.z - o.z) - (a.z - o.z) * (b.x - o.x); }
static std::vector<Point> Hull(std::vector<Point> v) {
    std::sort(v.begin(), v.end(), [](const Point& a, const Point& b) { return a.x != b.x ? a.x < b.x : a.z < b.z; }); std::vector<Point> h; if (v.size() < 3) return v;
    for (int side = 0; side < 2; side++) { const size_t from = h.size(); for (const Point& p : v) { while (h.size() >= from + 2 && Cross(h[h.size() - 2], h.back(), p) <= 1e-6) h.pop_back(); h.push_back(p); } h.pop_back(); std::reverse(v.begin(), v.end()); }
    return h;
}
Sticks Rim(const std::vector<Slab>& slabs, double margin, const Rules& r, const std::vector<Point>& taken) {
    if (slabs.empty()) return No("There is no foundation or pad to stake"); const double gap = r.gap * 1.1 + .05; std::vector<char> used(slabs.size(), 0); Sticks out; std::vector<Point> all = taken;
    for (size_t i = 0; i < slabs.size(); i++) if (!used[i]) {
        const double y = slabs[i].y; std::vector<Point> corners;
        for (size_t k = i; k < slabs.size(); k++) if (const Slab& b = slabs[k]; !used[k] && std::fabs(b.y - y) < .011) { used[k] = 1; const double c = std::cos(b.yaw), s = std::sin(b.yaw); if (!std::isfinite(b.x + b.z + b.y + b.w + b.l)) return No("Part of it is off the map"); for (int q = 0; q < 4; q++) { const double a = (q & 1 ? 1 : -1) * (b.w / 2 + margin), d = (q & 2 ? 1 : -1) * (b.l / 2 + margin); corners.push_back({ b.x + a * c + d * s, y, b.z - a * s + d * c }); } }
        const std::vector<Point> h = Hull(corners); double x0 = 1e18, x1 = -1e18, z0 = 1e18, z1 = -1e18; for (const Point& p : h) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); z0 = std::min(z0, p.z); z1 = std::max(z1, p.z); }
        const double apart = std::max(20., std::hypot(x1 - x0, z1 - z0) / 8); std::vector<Point> want = h;      // all lie at one height, so more of them change nothing but which color is the nearest
        for (size_t k = 0; k < h.size(); k++) { const Point &a = h[k], &b = h[(k + 1) % h.size()]; const int n = (int)std::ceil(Flat_(a, b) / apart); for (int q = 1; q < n; q++) want.push_back({ a.x + (b.x - a.x) * q / n, y, a.z + (b.z - a.z) * q / n }); }
        for (double x = x0 + apart / 2; x < x1; x += apart) for (double z = z0 + apart / 2; z < z1; z += apart) { const Point p{ x, y, z }; bool in = true; for (size_t k = 0; k < h.size(); k++) { const Point &a = h[k], &b = h[(k + 1) % h.size()]; in &= Cross(a, b, p) > 4 * Flat_(a, b); } if (in) want.push_back(p); }
        std::vector<Point> set; size_t corner = 0; for (const Point& p : want) { bool put = false; for (double by = 0; by <= 2 && !put; by += .25) for (int t = 0; t < (by > 0 ? 8 : 1) && !put; t++) { const Point q{ p.x + by * std::cos(t * .7853981634), y, p.z + by * std::sin(t * .7853981634) }; if (Nearest(all, q) >= gap) { all.push_back(q); set.push_back(q); put = true; } } if (!put && corner < h.size()) return No("Other sticks stand in its way. Pull those first"); corner++; }
        out.sets.push_back(set);
    }
    return out;
}
Sticks Corners(const std::vector<Point>& outline, const Rules& r, const std::vector<Point>& taken) {
    Sticks out; std::vector<Point> set; const double gap = r.gap * 1.1 + .05; for (const Point& p : outline) { if (!std::isfinite(p.x + p.y + p.z) || std::fabs(p.x) > 99000 || std::fabs(p.z) > 99000) return No("Part of it is off the map"); if (Nearest(taken, p) < gap) return No("Other sticks stand in its way. Pull those first"); if (Nearest(set, p) >= gap) set.push_back(p); }
    if (set.size() < 3) return No("A pad needs three corners or more, apart from each other"); if (set.size() > r.most) return No("It has too many corners for one color of sticks"); if (Hull(set).size() < 3) return No("The corners of the pad are all in one line");
    out.sets.push_back(set); return out;
}

// ---- which are Planner's own
bool Stands(const Mine& m, const std::vector<Color>& map) {
    if (m.color < 0 || m.color >= (int)map.size()) return false;
    for (const Stick& s : map[(size_t)m.color].sticks) if (s.id == m.id) return std::fabs(s.x - m.x) < .002f && std::fabs(s.z - m.z) < .002f && std::fabs(s.mark - m.mark) < .002f;      // less than the smallest step the game moves one by
    return false;
}
int Standing(const Job& j, const std::vector<Color>& map) { int n = 0; for (const Mine& m : j.at) n += Stands(m, map); return n; }
std::vector<const Job*> Book::For(const std::vector<uint32_t>& ids) const { std::vector<const Job*> v; const std::set<uint32_t> in(ids.begin(), ids.end()); for (const Job& j : jobs) if (j.key.empty() && std::any_of(j.ids.begin(), j.ids.end(), [&](uint32_t i) { return in.count(i) != 0; })) v.push_back(&j); return v; }
std::vector<const Job*> Book::Called(const std::string& key) const { std::vector<const Job*> v; for (const Job& j : jobs) if (!key.empty() && j.key == key) v.push_back(&j); return v; }
void Book::Put(const Job& of, const Mine& m) {
    changes++; for (Job& j : jobs) if (j.key == of.key && j.ids == of.ids && j.road == of.road) { j.name = of.name; std::erase_if(j.at, [&](const Mine& o) { return o.color == m.color && o.id == m.id && o.x == m.x && o.z == m.z; }); j.at.push_back(m); return; }
    jobs.push_back(of); jobs.back().at = { m };
}
void Book::Saved(const std::vector<Color>& map) {
    size_t n = 0; for (Job& j : jobs) n += std::erase_if(j.at, [&](const Mine& m) { return !Stands(m, map); }); std::erase_if(jobs, [](const Job& j) { return j.at.empty(); }); if (n) changes++;
}
std::string Book::Save() const {
    if (jobs.empty()) return ""; Data d;
    for (const Job& j : jobs) { Array ids, color, id, x, z, y; for (uint32_t i : j.ids) ids.push_back((double)i); for (const Mine& m : j.at) { color.push_back(m.color); id.push_back((double)m.id); x.push_back((double)m.x); z.push_back((double)m.z); y.push_back((double)m.mark); } Table& t = d.Add("stakes"); if (!j.key.empty()) t.Set("key", j.key); t.Set("name", j.name).Set("road", j.road).Set("for", ids).Set("color", color).Set("id", id).Set("x", x).Set("z", z).Set("y", y); }
    return plan::Write(d);
}
void Book::Load(const std::string& text) {
    jobs.clear(); changes++; Data d; std::string why; if (!Parse(text, &d, &why)) return;
    for (const Table* t : d.All("stakes")) {
        Job j; j.key = t->Text("key"); j.name = t->Text("name"); j.road = t->Flag("road", true); for (double i : t->Numbers("for")) if (i >= 1 && i < 4e9) j.ids.push_back((uint32_t)i);
        const std::vector<double> c = t->Numbers("color"), id = t->Numbers("id"), x = t->Numbers("x"), z = t->Numbers("z"), y = t->Numbers("y"); if (id.size() != c.size() || x.size() != c.size() || z.size() != c.size() || y.size() != c.size()) continue;
        for (size_t i = 0; i < c.size(); i++) if (c[i] >= 0 && c[i] < COLORS && id[i] >= 0 && id[i] < 4.29e9) j.at.push_back({ (int)c[i], (uint32_t)id[i], (float)x[i], (float)z[i], (float)y[i] });
        if (!j.at.empty()) jobs.push_back(std::move(j));
    }
}
std::vector<Mine> Pulled(const std::vector<const Job*>& jobs, const std::vector<Color>& map) { std::vector<Mine> v; for (const Job* j : jobs) for (const Mine& m : j->at) if (Stands(m, map) && std::none_of(v.begin(), v.end(), [&](const Mine& o) { return o.color == m.color && o.id == m.id; })) v.push_back(m); return v; }
std::vector<Point> Staying(const std::vector<Color>& map, const std::vector<Mine>& pulled) {
    std::vector<Point> v; for (size_t c = 0; c < map.size(); c++) for (const Stick& s : map[c].sticks) if (std::none_of(pulled.begin(), pulled.end(), [&](const Mine& m) { return m.color == (int)c && m.id == s.id; })) v.push_back({ s.x, s.mark, s.z }); return v;
}
std::vector<int> Empty(const std::vector<Color>& map, const std::vector<Mine>& pulled, int in_hand) {
    std::vector<int> v; for (int c = (int)map.size() - 1; c >= 0; c--) { size_t n = map[(size_t)c].sticks.size(); for (const Mine& m : pulled) n -= m.color == c; if (!n) v.push_back(c); }
    std::stable_partition(v.begin(), v.end(), [&](int c) { return c != in_hand; }); return v;
}
}
