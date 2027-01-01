#include "sheet.h"
#include <algorithm>
#include <cmath>

namespace plan {
bool Sheet::Copies() const { return std::any_of(marks.begin(), marks.end(), [](const Marked& m) { return !m.copy.empty(); }); }
bool Right(const Sheet& s, std::string* why) {
    const auto no = [&](const char* w) { *why = "the sheet \"" + s.id + "\" " + w; return false; };
    if (s.id.empty() || s.title.empty()) return no("needs an id and a title");
    if (s.marks.size() > 200) return no("has more than 200 marks");
    for (const Marked& m : s.marks) {
        const size_t least = m.kind == Mark::spot ? 1 : m.kind == Mark::strip ? 2 : 3;
        if (m.points.size() < least || m.points.size() > 2000) return no("has a mark with too few or too many points");
        for (const Point& p : m.points) if (!std::isfinite(p.x) || !std::isfinite(p.z) || std::isinf(p.y)) return no("has a point that is no place");
        if (m.kind == Mark::strip && !(m.wide > 0 && m.wide < 200 && m.deep >= 0 && m.deep < 50)) return no("has a strip without a width");
    }
    return true;
}
static V3 At(const Point& p, const Ground& g, double last) { const double y = std::isfinite(p.y) ? p.y : g(p.x, p.z); return { p.x, std::isfinite(y) ? y : last, p.z }; }
static void Fence(const std::vector<Point>& q, const Ground& g, Solid* o) {      // two lines along it that follow the ground, and a post at each corner
    double last = 0; for (const Point& p : q) if (const double y = g(p.x, p.z); std::isfinite(y)) { last = y; break; }
    for (size_t i = 0; i < q.size(); i++) {
        const Point &a = q[i], &b = q[(i + 1) % q.size()]; const double m = std::hypot(b.x - a.x, b.z - a.z); if (m < .01) continue;
        const int n = std::clamp((int)std::ceil(m / 6), 1, 60); V3 from = At({ a.x, NAN, a.z }, g, last); last = from.y;
        if (q.size() <= 8) o->edges.push_back({ from, from + V3{ 0, 2, 0 } });      // not around a circle
        for (int k = 1; k <= n; k++) { const double t = (double)k / n; const V3 to = At({ a.x + (b.x - a.x) * t, NAN, a.z + (b.z - a.z) * t }, g, last); last = to.y; for (double up : { .15, 1. }) o->edges.push_back({ from + V3{ 0, up, 0 }, to + V3{ 0, up, 0 } }); from = to; }
    }
}
static Face Quad(V3 a, V3 b, V3 c, V3 d) { Face f{}; const V3 v[4] = { a, b, c, d }; for (int i = 0; i < 4; i++) { f.p[i][0] = v[i].x; f.p[i][1] = v[i].y; f.p[i][2] = v[i].z; } return f; }
static std::vector<Point> Even(const std::vector<Point>& v) {      // no more points than it takes: each stretch is a few things for the game to draw, and a highway has hundreds
    const std::vector<Point> t = Thin(v, .05); std::vector<Point> o{ t[0] };
    for (size_t i = 1; i < t.size(); i++) { const Point &a = t[i - 1], &b = t[i]; const int n = std::max(1, (int)std::ceil(std::hypot(b.x - a.x, b.z - a.z) / 12)); for (int k = 1; k <= n; k++) { const double f = (double)k / n; o.push_back({ a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, a.z + (b.z - a.z) * f }); } }
    return o;
}
static void Strip3(const Marked& m, const Ground& g, Solid* o) {
    std::vector<V3> p; double last = 0; for (const Point& q : m.deep > 0 ? Thin(m.points, .05) : Even(m.points)) { const V3 v = At(q, g, last); last = v.y; if (p.empty() || std::hypot(v.x - p.back().x, v.z - p.back().z) > .01) p.push_back(v); }
    if (p.size() < 2) return;
    std::vector<V3> side[2];                                       // both edges, mitred in the bends
    for (size_t i = 0; i < p.size(); i++) {
        const V3 a = p[i ? i - 1 : 0], b = p[std::min(i + 1, p.size() - 1)]; const double m2 = std::max(1e-6, std::hypot(b.x - a.x, b.z - a.z)), nx = (b.z - a.z) / m2 * m.wide / 2, nz = -(b.x - a.x) / m2 * m.wide / 2;
        for (int s = 0; s < 2; s++) side[s].push_back({ p[i].x + (s ? -nx : nx), p[i].y, p[i].z + (s ? -nz : nz) });
    }
    if (m.deep > 0) {                                              // a deck, as thick as it is, where it is
        const V3 down{ 0, -m.deep, 0 };
        for (size_t i = 0; i + 1 < p.size(); i++) {
            o->faces.push_back(Quad(side[0][i], side[0][i + 1], side[1][i + 1], side[1][i]));
            for (const auto& s : side) { o->faces.push_back(Quad(s[i], s[i + 1], s[i + 1] + down, s[i] + down)); o->edges.push_back({ s[i], s[i + 1] }); o->edges.push_back({ s[i] + down, s[i + 1] + down }); }
        }
        for (const size_t i : { (size_t)0, p.size() - 1 }) { for (const V3 up : { V3{}, down }) o->edges.push_back({ side[0][i] + up, side[1][i] + up }); for (const auto& s : side) o->edges.push_back({ s[i], s[i] + down }); }
        return;
    }
    const auto over = [&](V3 v, double more) { const double y = g(v.x, v.z); v.y = (std::isfinite(y) ? std::max(y, v.y) : v.y) + more; return v; };      // on top of the grass that is still there
    for (size_t i = 0; i + 1 < p.size(); i++) {
        V3 q[4] = { side[0][i], side[0][i + 1], side[1][i + 1], side[1][i] }; const double a = over(p[i], .17).y, b = over(p[i + 1], .17).y; q[0].y = q[3].y = a; q[1].y = q[2].y = b; o->faces.push_back(Quad(q[0], q[1], q[2], q[3]));
        for (const auto& s : side) o->edges.push_back({ over(s[i], .1), over(s[i + 1], .1) });
        if (i % 4 == 0) for (const auto& s : side) if (const double y = g(s[i].x, s[i].z); std::isfinite(y) && s[i].y - y > .2) o->edges.push_back({ { s[i].x, y, s[i].z }, s[i] });      // how high it is filled
    }
    for (const size_t i : { (size_t)0, p.size() - 1 }) o->edges.push_back({ over(side[0][i], .1), over(side[1][i], .1) });
}
Look3 Seen3(const Marked& m, const Ground& g) {
    Look3 o; o.bad = m.kind == Mark::keep_out;
    if (m.kind == Mark::strip) Strip3(m, g, &o.solid);
    else if (m.kind != Mark::spot) Fence(m.points, g, &o.solid);
    else {                                                         // a pole with a diamond, to be seen from afar
        const V3 f = At(m.points[0], g, 0), t = f + V3{ 0, 7, 0 }, up = t + V3{ 0, 1, 0 }, mid[4] = { t + V3{ .5, .5, 0 }, t + V3{ 0, .5, .5 }, t + V3{ -.5, .5, 0 }, t + V3{ 0, .5, -.5 } }; o.solid.edges.push_back({ f, t });
        for (int i = 0; i < 4; i++) { o.solid.edges.push_back({ t, mid[i] }); o.solid.edges.push_back({ mid[i], up }); o.solid.edges.push_back({ mid[i], mid[(i + 1) % 4] }); o.solid.faces.push_back(Quad(t, mid[i], mid[(i + 1) % 4], mid[(i + 1) % 4])); o.solid.faces.push_back(Quad(up, mid[i], mid[(i + 1) % 4], mid[(i + 1) % 4])); }
    }
    return o;
}
static double Off(const Point& p, const Point& a, const Point& b) {      // from the straight line, also in height
    const double ux = b.x - a.x, uz = b.z - a.z, q = std::clamp(((p.x - a.x) * ux + (p.z - a.z) * uz) / std::max(1e-9, ux * ux + uz * uz), 0., 1.); double d = std::hypot(p.x - a.x - ux * q, p.z - a.z - uz * q);
    if (std::isfinite(p.y) && std::isfinite(a.y) && std::isfinite(b.y)) d = std::max(d, std::fabs(p.y - a.y - (b.y - a.y) * q)); return d;
}
std::vector<Point> Thin(const std::vector<Point>& v, double off) {
    if (v.size() < 3) return v;
    std::vector<char> keep(v.size()); keep.front() = keep.back() = 1; std::vector<std::pair<size_t, size_t>> todo{ { 0, v.size() - 1 } };
    while (!todo.empty()) { const auto [a, b] = todo.back(); todo.pop_back(); double most = off; size_t at = 0; for (size_t i = a + 1; i < b; i++) if (const double d = Off(v[i], v[a], v[b]); d > most) { most = d; at = i; } if (at) { keep[at] = 1; todo.push_back({ a, at }); todo.push_back({ at, b }); } }
    std::vector<Point> o; for (size_t i = 0; i < v.size(); i++) if (keep[i]) o.push_back(v[i]); return o;
}
int Copy(const Sheet& s, Pieces* all, const Catalog& c, const Ground& g, const std::string& drawing) {
    int put = 0;
    for (const Marked& m : s.marks) {
        const Thing* t = m.copy.empty() ? nullptr : c.Find(m.copy); if (!t || t->shape != Shape::road) continue; uint32_t last = 0;
        bool there = false; for (const auto& [id, p] : all->All()) if (p.type == t->type && p.plan == drawing && p.ends.size() == 2) for (uint32_t e : p.ends) if (const Piece* q = all->Get(e)) there |= std::hypot(q->at[0] - m.points[0].x, q->at[2] - m.points[0].z) < .05; if (there) continue;      // copied before
        for (const Point& q : Thin(m.points, .1)) {
            const double y = std::isfinite(q.y) ? q.y : g(q.x, q.z); if (!std::isfinite(y)) { last = 0; continue; }
            Piece p; p.type = POINT; p.layer = t->layer; p.plan = drawing; p.at[0] = q.x; p.at[1] = y; p.at[2] = q.z; const uint32_t id = all->Add(p);
            if (last) { Piece r; r.type = t->type; r.layer = t->layer; r.plan = drawing; r.ends = { last, id }; if (m.wide > 0) r.more.Set("width", m.wide); all->Add(r); put++; } last = id;
        }
    }
    return put;
}
}
