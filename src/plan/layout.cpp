#include "layout.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace plan {
static constexpr double PI = 3.14159265358979;
const char* const POINT = "plan.point"; const char* const SITE = "plan.site";

// ---- things
static double OnGrid(double size, double v) { return std::lround(size * 4) % 2 == 0 ? std::round(v * 4) / 4 : (std::floor(v * 4) + 0.5) / 4; }      // an edge always lies on a quarter metre
static bool Across(float yaw) { return std::lround(yaw / (PI / 2)) % 2 != 0; }
static float Quarter(double yaw) { return (float)(std::round(yaw / (PI / 2)) * (PI / 2)); }
bool Covers(const Thing& t, const Piece& p, double x, double z, double more) {
    const Size e = Extent(t, p); const double dx = x - p.at[0], dz = z - p.at[2], s = std::sin(p.yaw), c = std::cos(p.yaw);
    return std::fabs(dx * c - dz * s) <= e.w / 2 + more && std::fabs(dx * s + dz * c) <= e.l / 2 + more;
}
bool Shares(const Piece& o, const Thing& t, const Pieces& all, const Catalog& c) {
    if (o.type != POINT) return false; if (o.layer == t.layer) return true;
    for (const auto& [id, l] : all.All()) if (l.ends.size() == 2 && (l.ends[0] == o.id || l.ends[1] == o.id)) if (const Thing* k = c.Find(l.type); k && k->upright) return true;
    return false;
}
Spot Snap(const Thing& t, double x, double z, float yaw, const Pieces& all, double near_) {
    if (!t.free) { yaw = Quarter(yaw); x = OnGrid(Across(yaw) ? t.l : t.w, x); z = OnGrid(Across(yaw) ? t.w : t.l, z); }
    Spot s{ x, z, yaw }; if (t.step > 0 || t.spread) return s;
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
bool Flat(const Thing& t) { return t.shape == Shape::thing && !t.spread && !t.free && t.step <= 0 && t.w == t.l && t.h <= .2; }
bool Bears(const Thing& t) { return Flat(t) || (t.spread && !t.on_top); }
double Height(const Size& t, const Spot& s, const Ground& g) {
    double high = -1e9; const double c = std::cos(s.yaw), n = std::sin(s.yaw);
    for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) { const double a = i * t.w / 2, b = j * t.l / 2, y = g(s.x + a * c + b * n, s.z - a * n + b * c); if (std::isfinite(y)) high = std::max(high, y); }
    return high > -1e8 ? high : 0;
}

const Piece* PadUnder(const Thing& t, double x, double z, const Pieces& all, const Catalog& c, uint32_t self) {
    const Piece* best = nullptr; double top = -1e9;
    for (const auto& [id, p] : all.All()) if (id != self && p.ends.empty() && p.type != t.type) if (const Thing* o = c.Find(p.type); o && Bears(*o) && Covers(*o, p, x, z, .2) && !(Bears(t) && self && id > self)) if (const double y = p.at[1] + Extent(*o, p).h; y > top) { top = y; best = &p; }      // of two pads the one laid first is below
    return best;
}
double Foot(const Thing& t, const Spot& s, const Pieces& all, const Catalog& c, const Ground& g, uint32_t self, const Size* size) {
    const Piece* pad = PadUnder(t, s.x, s.z, all, c, self); return pad ? pad->at[1] + Extent(*c.Find(pad->type), *pad).h : Height(size ? *size : Size{ t.w, t.l, t.h }, s, g);
}

// ---- lines and roads: joining on, and handing the way to the mod it belongs to
Course Way(const Thing& t, const Piece& draft, const std::vector<Dot>& points, const Pieces& all, const Catalog& kinds, const Ground& g, double join) {
    Course c; std::vector<Dot> q; for (const Dot& d : points) if (q.empty() || std::hypot(d.x - q.back().x, d.z - q.back().z) >= .25) q.push_back(d);
    if (q.size() < 2) return c;
    const auto& pieces = all.All();
    if (t.upright && !t.route) {                                   // a wall: level, on the foundation that is there, or on the highest ground along it. It joins the ends of walls at its own height
        double y = -1e9; for (const Dot& d : q) { const Piece* pad = nullptr; double top = -1e9; for (const auto& [i, o] : pieces) if (o.ends.empty()) if (const Thing* k = kinds.Find(o.type); k && Bears(*k) && Covers(*k, o, d.x, d.z, .2) && o.at[1] + Extent(*k, o).h > top) { top = o.at[1] + Extent(*k, o).h; pad = &o; } const double h = pad ? top : g(d.x, d.z); if (!std::isfinite(h)) { c.off = true; return c; } y = std::max(y, h); }
        auto End = [&](Dot& d, uint32_t* id) { double best = join; for (const auto& [i, o] : pieces) if (o.type == POINT && std::fabs(o.at[1] - y) < .3) if (const double a = std::hypot(o.at[0] - d.x, o.at[2] - d.z); a < best && Shares(o, t, all, kinds)) { best = a; *id = i; d = { o.at[0], o.at[2] }; } };
        const Dot last = q.back(); End(q.front(), &c.first); if (q.size() > 1) End(q.back(), &c.last); if (c.first && c.first == c.last) { c.last = 0; q.back() = last; }
        for (const Dot& d : q) c.p.push_back({ d.x, d.z, g(d.x, d.z), y }); for (size_t i = 0; i + 1 < q.size(); i++) c.length += std::hypot(q[i + 1].x - q[i].x, q[i + 1].z - q[i].z); return c;
    }
    if (t.shape == Shape::road) join = std::max(join, Wide(t, draft) / 2);
    auto Join = [&](Dot& d, uint32_t* piece, uint32_t* line, double* y) {      // at a point of its own section, anything that stands there when it is a line, or anywhere along one of its own sort
        double best = join; Dot to = d;
        for (const auto& [i, p] : pieces) if (p.ends.empty() && p.type != SITE && (p.type == POINT ? p.layer == t.layer : t.shape == Shape::line)) if (const double a = std::hypot(p.at[0] - d.x, p.at[2] - d.z); a < best) { best = a; *piece = i; to = { p.at[0], p.at[2] }; *y = p.type == POINT ? p.at[1] : NAN; }
        if (!*piece) for (const auto& [i, p] : pieces) if (p.ends.size() == 2 && p.type == t.type) {
            const Piece &a = pieces.at(p.ends[0]), &b = pieces.at(p.ends[1]); const double ux = b.at[0] - a.at[0], uz = b.at[2] - a.at[2], s = std::clamp(((d.x - a.at[0]) * ux + (d.z - a.at[2]) * uz) / std::max(1e-6, ux * ux + uz * uz), 0., 1.), x = a.at[0] + ux * s, z = a.at[2] + uz * s;
            if (const double far_ = std::hypot(x - d.x, z - d.z); far_ < best) { best = far_; *line = i; to = { x, z }; *y = a.at[1] + (b.at[1] - a.at[1]) * s; }
        }
        d = to;
    };
    double y0 = NAN, y1 = NAN; Join(q.front(), &c.first, &c.first_line, &y0); Join(q.back(), &c.last, &c.last_line, &y1);
    if (c.first && c.first == c.last) c.last = 0, y1 = NAN;
    if (c.first_line && c.first_line == c.last_line) c.last_line = 0, y1 = NAN;
    std::vector<Point> clicked; for (const Dot& d : q) { if (!std::isfinite(g(d.x, d.z))) c.off = true; clicked.push_back({ d.x, NAN, d.z }); } clicked.front().y = y0; clicked.back().y = y1; if (c.off) return c;
    std::vector<Point> way = t.route ? t.route(draft, clicked, &c.say) : clicked;
    for (const Point& w : way) { const double ground = g(w.x, w.z); if (!std::isfinite(ground)) { c.off = true; c.p.clear(); return c; } c.p.push_back({ w.x, w.z, ground, std::isfinite(w.y) ? w.y : ground }); }
    for (size_t i = 0; i + 1 < c.p.size(); i++) c.length += std::hypot(c.p[i + 1].x - c.p[i].x, c.p[i + 1].z - c.p[i].z);
    return c;
}

// ---- what is wrong, whatever it is: two things cannot stand in one spot. The rest is for the mods to say
static std::string Short(const std::string& title) { return title.substr(0, title.find(',')); }
std::vector<Warning> Check(const Catalog& c, const Pieces& all) {
    std::vector<Warning> out; std::vector<std::pair<const Piece*, const Thing*>> things;
    for (const auto& [id, p] : all.All()) if (p.ends.empty()) if (const Thing* t = c.Find(p.type); t && !t->spread && !t->opening && !t->on_wall && !t->on_ceiling && t->h > .3) things.push_back({ &p, t });      // what is flat is there to stand on, and a building is made of what goes together
    for (size_t i = 0; i < things.size(); i++) for (size_t j = i + 1; j < things.size() && out.size() < 60; j++) {
        const auto& [p, t] = things[i]; const auto& [o, ot] = things[j]; if (p->state != State::planned && o->state != State::planned) continue;
        if (p->at[1] > o->at[1] + Extent(*ot, *o).h - .05 || o->at[1] > p->at[1] + Extent(*t, *p).h - .05) continue;      // one above the other
        if (std::hypot(o->at[0] - p->at[0], o->at[2] - p->at[2]) >= (std::hypot(t->w, t->l) + std::hypot(ot->w, ot->l)) / 2) continue;
        const double n = std::sin(p->yaw), k = std::cos(p->yaw); bool hit = Covers(*ot, *o, p->at[0], p->at[2], -.1) || Covers(*t, *p, o->at[0], o->at[2], -.1);
        for (int e = 0; e < 4 && !hit; e++) { const double a = (e % 2 ? 1 : -1) * std::max(0., t->w / 2 - .1), b = (e / 2 ? 1 : -1) * std::max(0., t->l / 2 - .1); hit = Covers(*ot, *o, p->at[0] + a * k + b * n, p->at[2] - a * n + b * k, -.1); }
        if (hit) out.push_back({ Short(t->title) + " and " + Short(ot->title) + " are in the same spot", p->at[0], p->at[2] });
    }
    return out;
}
}
