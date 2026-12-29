#include "layout.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace plan {
static constexpr double PI = 3.14159265358979;
const char* const POINT = "plan.point";

// ---- things
static double OnGrid(double size, double v) { return std::lround(size * 4) % 2 == 0 ? std::round(v * 4) / 4 : (std::floor(v * 4) + 0.5) / 4; }      // an edge always lies on a quarter metre
static bool Across(float yaw) { return std::lround(yaw / (PI / 2)) % 2 != 0; }
static float Quarter(double yaw) { return (float)(std::round(yaw / (PI / 2)) * (PI / 2)); }
bool Covers(const Thing& t, const Piece& p, double x, double z, double more) {
    const double dx = x - p.at[0], dz = z - p.at[2], s = std::sin(p.yaw), c = std::cos(p.yaw);
    return std::fabs(dx * c - dz * s) <= t.w / 2 + more && std::fabs(dx * s + dz * c) <= t.l / 2 + more;
}
Spot Snap(const Thing& t, double x, double z, float yaw, const Pieces& all, double near_) {
    if (!t.free) { yaw = Quarter(yaw); x = OnGrid(Across(yaw) ? t.l : t.w, x); z = OnGrid(Across(yaw) ? t.w : t.l, z); }
    Spot s{ x, z, yaw }; if (t.step > 0) return s;
    for (const auto& [id, p] : all.All()) if (p.type == t.type) for (int side = 0; side < 4; side++) {
        const double a = p.yaw + side * PI / 2, d = side % 2 ? t.w : t.l, px = p.at[0] + std::sin(a) * d, pz = p.at[2] + std::cos(a) * d;
        if (const double off = std::hypot(px - x, pz - z); off < near_) { near_ = off; s = { px, pz, p.yaw }; }
    }
    return s;
}
std::vector<Spot> Row(const Thing& t, Dot from, Dot to, float yaw, const Pieces& all, double near_) {
    const double away = std::hypot(to.x - from.x, to.z - from.z), step = t.step > 0 ? t.step : t.l;
    if (away < (t.step > 0 ? std::min(step * .6, std::max(2., std::max(t.w, t.l) * 1.5)) : step * .6)) return { Snap(t, from.x, from.z, yaw, all, near_) };      // spread ones: a short drag puts one at each end
    double way = std::atan2(to.x - from.x, to.z - from.z); if (!t.free) way = Quarter(way);
    const Spot first = Snap(t, from.x, from.z, (float)way, all, near_); std::vector<Spot> out;
    // spread ones never stand further apart than their step, and the last is where the player let go
    const int n = std::min(t.step > 0 ? (int)std::ceil(away / step - 1e-6) + 1 : (int)std::round(away / step) + 1, 400); const double each = t.step > 0 ? away / (n - 1) : step;
    for (int i = 0; i < n; i++) out.push_back({ first.x + std::sin(way) * each * i, first.z + std::cos(way) * each * i, (float)way });
    return out;
}
std::vector<Spot> Fill(const Thing& t, Dot from, Dot to, const Pieces& all, double near_) {
    const Spot first = Snap(t, from.x, from.z, 0, all, near_); std::vector<Spot> out;
    const int nx = std::min((int)std::round(std::fabs(to.x - from.x) / t.w) + 1, 40), nz = std::min((int)std::round(std::fabs(to.z - from.z) / t.l) + 1, 40); const double sx = to.x < from.x ? -t.w : t.w, sz = to.z < from.z ? -t.l : t.l, s = std::sin(first.yaw), c = std::cos(first.yaw);
    for (int j = 0; j < nz; j++) for (int i = 0; i < nx; i++) { const double a = i * sx, b = j * sz; out.push_back({ first.x + a * c + b * s, first.z - a * s + b * c, first.yaw }); }
    return out;
}
bool Flat(const Thing& t) { return t.shape == Shape::thing && !t.free && t.step <= 0 && t.w == t.l && t.h <= .2; }
// A strip w wide from one place to the other, at these heights at its ends: looked at in nine spots
static void Strip(const Ground& g, double w, double ax, double ay, double az, double bx, double by, double bz, Dirt* d) {
    const double m = std::hypot(bx - ax, bz - az); if (m < 1e-6) return;
    const double nx = (bz - az) / m, nz = -(bx - ax) / m;
    for (double q : { 1. / 6, .5, 5. / 6 }) for (double o : { -1. / 3, 0., 1. / 3 }) if (const double up = ay + (by - ay) * q - g(ax + (bx - ax) * q + nx * o * w, az + (bz - az) * q + nz * o * w); std::isfinite(up)) (up > 0 ? d->fill : d->dig) += std::fabs(up) * w * m / 9;
}
Dirt Earth(const Thing& t, const Piece& p, const Pieces& all, const Ground& g) {
    Dirt d;
    if (t.shape == Shape::road && p.ends.size() == 2) { const Piece *a = all.Get(p.ends[0]), *b = all.Get(p.ends[1]); if (a && b) Strip(g, t.w, a->at[0], a->at[1], a->at[2], b->at[0], b->at[1], b->at[2], &d); }
    else if (Flat(t) && p.ends.empty()) { const double s = std::sin(p.yaw) * t.l / 2, c = std::cos(p.yaw) * t.l / 2; Strip(g, t.w, p.at[0] - s, p.at[1], p.at[2] - c, p.at[0] + s, p.at[1], p.at[2] + c, &d); }
    return d;
}
double Height(const Thing& t, const Spot& s, const Ground& g) {
    double high = -1e9; const double c = std::cos(s.yaw), n = std::sin(s.yaw);
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) { const double a = i * t.w / 2, b = j * t.l / 2, y = g(s.x + a * c + b * n, s.z - a * n + b * c); if (std::isfinite(y)) high = std::max(high, y); }
    return high > -1e8 ? high : 0;
}

const Piece* PadUnder(const Thing& t, double x, double z, const Pieces& all, const Catalog& c, uint32_t self) {
    const Piece* best = nullptr; double top = -1e9;
    for (const auto& [id, p] : all.All()) if (id != self && p.ends.empty() && p.type != t.type) if (const Thing* o = c.Find(p.type); o && Flat(*o) && Covers(*o, p, x, z, .2) && !(Flat(t) && self && id > self) && p.at[1] + o->h > top) { top = p.at[1] + o->h; best = &p; }      // of two pads the one laid first is below
    return best;
}
double Foot(const Thing& t, const Spot& s, const Pieces& all, const Catalog& c, const Ground& g, uint32_t self) {
    const Piece* pad = PadUnder(t, s.x, s.z, all, c, self); return pad ? pad->at[1] + c.Find(pad->type)->h : Height(t, s, g);
}

// ---- roads and pipes
static uint32_t PointAt(const Pieces& all, const std::string& layer, Dot d, double within) {
    uint32_t id = 0; for (const auto& [i, p] : all.All()) if (p.type == POINT && p.layer == layer) if (const double a = std::hypot(p.at[0] - d.x, p.at[2] - d.z); a < within) { within = a; id = i; }
    return id;
}
static double Gap(const Course& c, size_t i) { return std::max(.05, std::hypot(c.p[i + 1].x - c.p[i].x, c.p[i + 1].z - c.p[i].z)); }
static void Measure(Course& c, double wide) {
    c.length = c.cut = c.fill = c.most = c.steepest = 0;
    for (size_t i = 0; i + 1 < c.p.size(); i++) {
        const Along &u = c.p[i], &v = c.p[i + 1]; const double m = Gap(c, i), d = ((u.y - u.ground) + (v.y - v.ground)) / 2;
        c.length += m; (d > 0 ? c.fill : c.cut) += std::fabs(d) * wide * m; c.steepest = std::max(c.steepest, std::fabs(v.y - u.y) / m);
    }
    for (const Along& w : c.p) if (std::fabs(w.y - w.ground) > std::fabs(c.most)) c.most = w.y - w.ground;
}
void Grade(std::vector<double>& y, const std::vector<char>& fixed, const std::vector<Stretch>& way) {
    std::vector<std::vector<size_t>> next(y.size()); for (const Stretch& s : way) { next[s.a].push_back(s.b); next[s.b].push_back(s.a); }
    for (int go = 0; go < 6; go++) { const std::vector<double> was = y; for (size_t i = 0; i < y.size(); i++) if (!fixed[i] && next[i].size() == 2) y[i] = was[next[i][0]] * .25 + was[i] * .5 + was[next[i][1]] * .25; }
    for (int go = 0; go < 2000; go++) {                            // what is too steep is evened out between its two ends
        double worst = 0;
        for (const Stretch& s : way) {
            const double d = y[s.b] - y[s.a], over = std::fabs(d) - s.most * s.m; if (over <= 1e-4) continue;
            worst = std::max(worst, over); const double by = d > 0 ? over : -over; const bool fa = fixed[s.a], fb = fixed[s.b]; if (!fa) y[s.a] += fb ? by : by / 2; if (!fb) y[s.b] -= fa ? by : by / 2;
        }
        if (worst < 1e-3) break;
    }
}
Course Road(const Thing& t, const std::vector<Dot>& points, const Pieces& all, const Ground& g) {
    Course c; std::vector<Dot> q; for (const Dot& d : points) if (q.empty() || std::hypot(d.x - q.back().x, d.z - q.back().z) >= .5) q.push_back(d);
    if (q.size() < 2) return c;
    c.first = PointAt(all, t.layer, q.front(), t.w / 2); c.last = PointAt(all, t.layer, q.back(), t.w / 2); if (c.first == c.last) c.last = 0;
    const auto& pieces = all.All(); if (c.first) { const Piece& p = pieces.at(c.first); q.front() = { p.at[0], p.at[2] }; } if (c.last) { const Piece& p = pieces.at(c.last); q.back() = { p.at[0], p.at[2] }; }
    auto P = [&](int i) -> Dot { const int n = (int)q.size(); if (i < 0) return { 2 * q[0].x - q[1].x, 2 * q[0].z - q[1].z }; if (i >= n) return { 2 * q[(size_t)n - 1].x - q[(size_t)n - 2].x, 2 * q[(size_t)n - 1].z - q[(size_t)n - 2].z }; return q[(size_t)i]; };
    for (int i = 0; i + 1 < (int)q.size(); i++) {
        const Dot a = P(i - 1), b = P(i), d = P(i + 1), e = P(i + 2); const double m = std::hypot(d.x - b.x, d.z - b.z); const int n = std::clamp((int)std::ceil(m / 5), 1, 200);
        const double in = m / std::max(1.0, std::hypot(d.x - a.x, d.z - a.z)), out = m / std::max(1.0, std::hypot(e.x - b.x, e.z - b.z));      // near points among far ones make no loops
        for (int j = i ? 1 : 0; j <= n; j++) {
            const double s = (double)j / n, s2 = s * s, s3 = s2 * s, h0 = 2 * s3 - 3 * s2 + 1, h1 = s3 - 2 * s2 + s, h2 = -2 * s3 + 3 * s2, h3 = s3 - s2;
            Along w{ h0 * b.x + h1 * (d.x - a.x) * in + h2 * d.x + h3 * (e.x - b.x) * out, h0 * b.z + h1 * (d.z - a.z) * in + h2 * d.z + h3 * (e.z - b.z) * out, 0, 0 };
            w.ground = w.y = g(w.x, w.z); if (std::isfinite(w.ground)) c.p.push_back(w); else c.off = true;
        }
    }
    const size_t n = c.p.size(); if (n < 2) { Course none; none.off = c.off; return none; }
    if (c.first) c.p.front().y = pieces.at(c.first).at[1]; if (c.last) c.p.back().y = pieces.at(c.last).at[1];
    std::vector<double> y; std::vector<char> fixed(n, 0); std::vector<Stretch> way; for (const Along& w : c.p) y.push_back(w.y);
    fixed[0] = c.first != 0; fixed[n - 1] = c.last != 0; for (size_t i = 0; i + 1 < n; i++) way.push_back({ i, i + 1, Gap(c, i), t.grade > 0 ? t.grade * .98 : 1 });
    Grade(y, fixed, way); for (size_t i = 0; i < n; i++) c.p[i].y = y[i];
    Measure(c, t.w); Dirt d; for (size_t i = 0; i + 1 < n; i++) Strip(g, t.w, c.p[i].x, c.p[i].y, c.p[i].z, c.p[i + 1].x, c.p[i + 1].y, c.p[i + 1].z, &d); c.cut = d.dig; c.fill = d.fill; return c;
}
std::vector<size_t> Bends(const std::vector<Along>& v) {
    std::vector<bool> keep(v.size(), false); std::vector<std::pair<size_t, size_t>> todo{ { 0, v.size() - 1 } }; keep.front() = keep.back() = true;
    while (!todo.empty()) {
        const auto [a, b] = todo.back(); todo.pop_back(); double most = .25; size_t at = 0; const double m = std::max(1e-6, std::hypot(v[b].x - v[a].x, v[b].z - v[a].z));
        for (size_t i = a + 1; i < b; i++) if (const double off = std::fabs(v[a].y + (v[b].y - v[a].y) * std::hypot(v[i].x - v[a].x, v[i].z - v[a].z) / m - v[i].y); off > most) { most = off; at = i; }
        if (at) { keep[at] = true; todo.push_back({ a, at }); todo.push_back({ at, b }); }
    }
    std::vector<size_t> out; for (size_t i = 0; i < v.size(); i++) if (keep[i]) out.push_back(i);
    return out;
}
Course Pipe(const Thing& t, const std::vector<Dot>& points, const Pieces& all, const Ground& g, double join) {
    Course c; std::vector<Dot> q; for (const Dot& d : points) if (q.empty() || std::hypot(d.x - q.back().x, d.z - q.back().z) >= .25) q.push_back(d);
    if (q.size() < 2) return c;
    // it may start and end at any thing that stands there, at a bend of another pipe of its layer, or anywhere along one
    const auto& pieces = all.All();
    auto Join = [&](Dot& d, uint32_t* piece, uint32_t* line) {
        double best = join; Dot to = d;
        for (const auto& [i, p] : pieces) if (p.ends.empty() && (p.type != POINT || p.layer == t.layer)) if (const double a = std::hypot(p.at[0] - d.x, p.at[2] - d.z); a < best) { best = a; *piece = i; to = { p.at[0], p.at[2] }; }
        if (!*piece) for (const auto& [i, p] : pieces) if (p.ends.size() == 2 && p.layer == t.layer) {
            const Piece &a = pieces.at(p.ends[0]), &b = pieces.at(p.ends[1]); if (a.type != POINT && b.type != POINT && !p.more.Find("y")) continue;      // a wire overhead is not joined from below
            const double ux = b.at[0] - a.at[0], uz = b.at[2] - a.at[2], s = std::clamp(((d.x - a.at[0]) * ux + (d.z - a.at[2]) * uz) / std::max(1e-6, ux * ux + uz * uz), 0., 1.), x = a.at[0] + ux * s, z = a.at[2] + uz * s;
            if (const double far_ = std::hypot(x - d.x, z - d.z); far_ < best) { best = far_; *line = i; to = { x, z }; }
        }
        d = to;
    };
    Join(q.front(), &c.first, &c.first_line); Join(q.back(), &c.last, &c.last_line);
    if (c.first == c.last) c.last = 0;
    if (c.first_line == c.last_line) c.last_line = 0;
    double long_ = 0; for (size_t i = 0; i + 1 < q.size(); i++) long_ += std::hypot(q[i + 1].x - q[i].x, q[i + 1].z - q[i].z);
    const double each = std::max(1., long_ / 600); std::vector<bool> bend;      // looked at every metre. bend: a point the player clicked
    auto Put = [&](double x, double z, bool b) { const double y = g(x, z); if (!std::isfinite(y)) { c.off = true; return; } c.p.push_back({ x, z, y, y - t.depth }); bend.push_back(b); };
    for (size_t i = 0; i < q.size(); i++) {
        Put(q[i].x, q[i].z, true); if (i + 1 == q.size()) break;
        const double m = std::hypot(q[i + 1].x - q[i].x, q[i + 1].z - q[i].z); const int n = (int)std::ceil(m / each - 1e-6);
        for (int k = 1; k < n; k++) Put(q[i].x + (q[i + 1].x - q[i].x) * k / n, q[i].z + (q[i + 1].z - q[i].z) * k / n, false);
    }
    if (c.p.size() < 2) { Course none; none.off = c.off; return none; }
    auto Meet = [&](uint32_t id, uint32_t line, Along& w) {        // where it joins a pipe it lies as deep as that one
        if (id && pieces.at(id).type == POINT) w.y = pieces.at(id).at[1];
        else if (line) { const Piece& l = pieces.at(line); const std::vector<double> y = l.more.Numbers("y"); if (y.size() == 2) { const Piece &a = pieces.at(l.ends[0]), &b = pieces.at(l.ends[1]); const double m = std::hypot(b.at[0] - a.at[0], b.at[2] - a.at[2]); w.y = y[0] + (y[1] - y[0]) * (m > 1e-6 ? std::hypot(w.x - a.at[0], w.z - a.at[2]) / m : 0); } }
    };
    Meet(c.first, c.first_line, c.p.front()); Meet(c.last, c.last_line, c.p.back());
    if (t.fall > 0) for (size_t i = 1; i < c.p.size(); i++) c.p[i].y = std::min(c.p[i].y, c.p[i - 1].y - t.fall * Gap(c, i - 1));      // a drain only ever goes down
    std::vector<Along> kept; size_t was = 0;
    for (size_t i = 1; i < c.p.size(); i++) if (bend[i] || i + 1 == c.p.size()) { const std::vector<Along> part(c.p.begin() + (long)was, c.p.begin() + (long)i + 1); for (size_t k : Bends(part)) if (k || kept.empty()) kept.push_back(part[k]); was = i; }
    c.p = kept;
    Measure(c, std::max(.4, t.w + .3)); return c;
}

double LineEnd(const Pieces& all, const Thing& t, const Piece& line, int end) {
    if (const std::vector<double> y = line.more.Numbers("y"); y.size() == 2) return y[(size_t)end];
    const Piece* p = line.ends.size() == 2 ? all.Get(line.ends[(size_t)end]) : nullptr; if (!p) return 0;
    return p->type == POINT ? p->at[1] : p->at[1] - t.depth;
}

// ---- what is wrong
static std::string Short(const std::string& title) { return title.substr(0, title.find(',')); }
std::vector<Warning> Check(const Catalog& c, const Pieces& all, const Ground& g) {
    std::vector<Warning> out; char s[200]; const auto& pieces = all.All();
    auto say = [&](double x, double z) { for (const Warning& w : out) if (w.text == s && std::hypot(w.x - x, w.z - z) < 12) return; if (out.size() < 60) out.push_back({ s, x, z }); };      // once for each place
    struct Seg { const Piece* p; const Thing* t; const Piece *a, *b; }; std::vector<Seg> segs; std::vector<std::pair<const Piece*, const Thing*>> things;
    for (const auto& [id, p] : pieces) if (const Thing* t = c.Find(p.type)) {
        if (p.ends.size() == 2) { const auto a = pieces.find(p.ends[0]), b = pieces.find(p.ends[1]); if (a != pieces.end() && b != pieces.end()) segs.push_back({ &p, t, &a->second, &b->second }); }
        else things.push_back({ &p, t });
    }
    auto open = [](const Piece* p) { return p->state == State::planned; };
    struct Spot_ { double much, x, z, most, lx, lz; }; std::vector<Spot_> steep, fill, cut;      // lx, lz: the last stretch that counted to it
    auto worst = [](std::vector<Spot_>& v, double much, double x, double z, double most) { for (Spot_& w : v) if (std::hypot(w.lx - x, w.lz - z) < 25 && w.most == most) { w.lx = x; w.lz = z; if (much > w.much) { w.much = much; w.x = x; w.z = z; } return; } v.push_back({ much, x, z, most, x, z }); };
    for (const Seg& e : segs) if (open(e.p)) {
        const double m = std::max(.1, std::hypot(e.b->at[0] - e.a->at[0], e.b->at[2] - e.a->at[2])), x = (e.a->at[0] + e.b->at[0]) / 2, z = (e.a->at[2] + e.b->at[2]) / 2, y = g(x, z);
        if (e.t->reach > 0 && m > e.t->reach + .05) { snprintf(s, sizeof s, "%s is %.0f m long. The most is %.0f m", Short(e.t->title).c_str(), m, e.t->reach); say(x, z); }
        if (e.t->shape == Shape::road) {                           // each 5 m of a long hill is one warning, at its worst place
            if (const double up = std::fabs(e.b->at[1] - e.a->at[1]) / m; e.t->grade > 0 && up > e.t->grade + .005) worst(steep, up, x, z, e.t->grade);
            if (const double d = (e.a->at[1] + e.b->at[1]) / 2 - y; std::fabs(d) > 1.5) worst(d > 0 ? fill : cut, std::fabs(d), x, z, 0);
        }
    }
    for (const Spot_& w : steep) { snprintf(s, sizeof s, "Road is too steep: %.0f%%. The most is %.0f%%", w.much * 100, w.most * 100); say(w.x, w.z); }
    for (const Spot_& w : fill) { snprintf(s, sizeof s, "Road needs up to %.1f m of fill here", w.much); say(w.x, w.z); }
    for (const Spot_& w : cut) { snprintf(s, sizeof s, "Road needs up to %.1f m of digging here", w.much); say(w.x, w.z); }
    auto Over = [&](const Seg& e, double q) { return (e.a->at[1] + Hang(*e.t, c.Find(e.a->type))) * (1 - q) + (e.b->at[1] + Hang(*e.t, c.Find(e.b->type))) * q; };
    auto Under = [&](const Seg& e, double q) { return e.t->depth > 0 ? LineEnd(all, *e.t, *e.p, 0) * (1 - q) + LineEnd(all, *e.t, *e.p, 1) * q : 0; };
    for (const Seg& e : segs) if (open(e.p) && e.t->fall > 0) if (const double m = Length(*e.p, all); m > 1 && std::fabs(Under(e, 1) - Under(e, 0)) < e.t->fall * m * .9) { snprintf(s, sizeof s, "%s is too flat to drain", Short(e.t->title).c_str()); say((e.a->at[0] + e.b->at[0]) / 2, (e.a->at[2] + e.b->at[2]) / 2); }
    for (const Seg& e : segs) if (open(e.p) && e.t->depth > 0) {      // in a trench that is dug it may lie open: only what hangs in the air counts
        const int n = std::clamp((int)(Length(*e.p, all) / 3), 1, 60); double most = .3, bx = 0, bz = 0;
        for (int k = 0; k <= n; k++) { const double q = (double)k / n, x = e.a->at[0] + (e.b->at[0] - e.a->at[0]) * q, z = e.a->at[2] + (e.b->at[2] - e.a->at[2]) * q, up = Under(e, q) - g(x, z); if (up > most) { most = up; bx = x; bz = z; } }
        if (most > .3) { snprintf(s, sizeof s, "%s is %.1f m above the ground here", Short(e.t->title).c_str(), most); say(bx, bz); }
    }
    for (size_t i = 0; i < segs.size(); i++) for (size_t j = i + 1; j < segs.size(); j++) {
        const Seg &e = segs[i], &o = segs[j]; if (!open(e.p) && !open(o.p)) continue;
        const bool re = e.t->shape == Shape::road, ro = o.t->shape == Shape::road, be = e.t->depth > 0, bo = o.t->depth > 0; if (re != ro || be != bo) continue;      // a wire may cross a road, and a pipe may pass under one
        if (e.a == o.a || e.a == o.b || e.b == o.a || e.b == o.b) continue;
        const double ux = e.b->at[0] - e.a->at[0], uz = e.b->at[2] - e.a->at[2], vx = o.b->at[0] - o.a->at[0], vz = o.b->at[2] - o.a->at[2], wx = o.a->at[0] - e.a->at[0], wz = o.a->at[2] - e.a->at[2], det = ux * vz - uz * vx; if (std::fabs(det) < 1e-9) continue;
        const double q = (wx * vz - wz * vx) / det, r = (wx * uz - wz * ux) / det; if (q < -1e-6 || q > 1 + 1e-6 || r < -1e-6 || r > 1 + 1e-6) continue;
        if (re) snprintf(s, sizeof s, "Two roads cross with no junction");
        else if (be) { const double apart = std::fabs(Under(e, q) - Under(o, r)), need = (e.t->w + o.t->w) / 2 + .15; if (apart >= need) continue; snprintf(s, sizeof s, "%s hits %s. Put one deeper", Short(e.t->title).c_str(), Short(o.t->title).c_str()); }
        else if (std::fabs(Over(e, q) - Over(o, r)) > 1.5) continue;      // fiber passes well under the power
        else snprintf(s, sizeof s, e.t->type == o.t->type ? "%s crosses another one" : "%s crosses %s", Short(e.t->title).c_str(), Short(o.t->title).c_str());
        say(e.a->at[0] + ux * q, e.a->at[2] + uz * q);
    }
    for (const auto& [p, t] : things) {
        for (const Seg& e : segs) if (e.t->shape == Shape::road && t->layer != e.t->layer && t->h > .12 && (open(p) || open(e.p))) {      // a manhole cover may lie in a road
            const double ux = e.b->at[0] - e.a->at[0], uz = e.b->at[2] - e.a->at[2], q = std::clamp(((p->at[0] - e.a->at[0]) * ux + (p->at[2] - e.a->at[2]) * uz) / std::max(1e-6, ux * ux + uz * uz), 0., 1.);
            if (std::hypot(p->at[0] - e.a->at[0] - ux * q, p->at[2] - e.a->at[2] - uz * q) < e.t->w / 2 - .1) { snprintf(s, sizeof s, "%s is in the road", Short(t->title).c_str()); say(p->at[0], p->at[2]); }
        }
        if (!open(p) || t->h <= .3) continue;                      // things stand on pads and gravel: that is what they are for
        for (const auto& [o, ot] : things) if (o != p && ot->h > .3 && (!open(o) || o->id > p->id) && std::hypot(o->at[0] - p->at[0], o->at[2] - p->at[2]) < (std::hypot(t->w, t->l) + std::hypot(ot->w, ot->l)) / 2) {
            const double n = std::sin(p->yaw), k = std::cos(p->yaw); bool hit = Covers(*ot, *o, p->at[0], p->at[2], -.1) || Covers(*t, *p, o->at[0], o->at[2], -.1);
            for (int e = 0; e < 4 && !hit; e++) { const double a = (e % 2 ? 1 : -1) * std::max(0., t->w / 2 - .1), b = (e / 2 ? 1 : -1) * std::max(0., t->l / 2 - .1); hit = Covers(*ot, *o, p->at[0] + a * k + b * n, p->at[2] - a * n + b * k, -.1); }
            if (hit) { snprintf(s, sizeof s, "%s and %s are in the same spot", Short(t->title).c_str(), Short(ot->title).c_str()); say(p->at[0], p->at[2]); }
        }
    }
    return out;
}
}
