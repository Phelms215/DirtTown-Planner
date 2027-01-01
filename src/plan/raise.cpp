#include "raise.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace plan {
static constexpr double PI = 3.14159265358979;
static double Quarter(double v) { return std::round(v * 4) / 4; }
static V3 Of(const Piece& p) { return { p.at[0], p.at[1], p.at[2] }; }
static void Local(const Piece& p, double x, double z, double* u, double* v) { const double dx = x - p.at[0], dz = z - p.at[2], s = std::sin(p.yaw), c = std::cos(p.yaw); *u = dx * c - dz * s; *v = dx * s + dz * c; }
static V3 World(const Piece& p, double u, double v, double y) { const double s = std::sin(p.yaw), c = std::cos(p.yaw); return { p.at[0] + u * c + v * s, y, p.at[2] - u * s + v * c }; }

const Piece* Under(V3 at, const Pieces& all, const Catalog& c, uint32_t but) {
    const Piece* best = nullptr; double near_ = .3;
    for (const auto& [id, p] : all.All()) if (id != but && p.ends.empty()) if (const Thing* t = c.Find(p.type); t && (Bears(*t) || (t->on_top && !t->faces)) && Covers(*t, p, at.x, at.z, .05)) if (const double d = std::fabs(p.at[1] + Extent(*t, p).h - at.y); d < near_) { near_ = d; best = &p; }
    return best;
}
V3 Corner(V3 at, double inset, const Pieces& all, const Catalog& c, const V3* from, bool loose) {
    double best = .4; bool found = false; V3 to = at; const std::vector<Wall> walls = Walls(all, c);
    for (const Wall& w : walls) for (const V3& e : { w.a, w.b }) if (std::fabs(e.y - at.y) < .3 || std::fabs(e.y + w.high - at.y) < .3) if (const double d = std::hypot(e.x - at.x, e.z - at.z); d < best && (!from || std::hypot(e.x - from->x, e.z - from->z) > .05)) { best = d; to = { e.x, at.y, e.z }; found = true; }
    if (found) return to;
    const Piece* base = Under(at, all, c); const float yaw = base ? base->yaw : 0;
    if (from && !loose) {                                          // straight on, square, or halfway between, when it is nearly that
        const double dx = at.x - from->x, dz = at.z - from->z, m = std::hypot(dx, dz), way = std::atan2(dx, dz) - yaw, even = std::round(way / (PI / 4)) * (PI / 4);
        if (m > .3 && std::fabs(way - even) < .16) { const double k = m * std::cos(way - even); at.x = from->x + std::sin(even + yaw) * k; at.z = from->z + std::cos(even + yaw) * k; }
    }
    if (base) {
        const Size e = Extent(*c.Find(base->type), *base); double q[2]; Local(*base, at.x, at.z, &q[0], &q[1]); const double half[2] = { e.w / 2, e.l / 2 };
        for (int i = 0; i < 2; i++) { const double edge = half[i] - inset; q[i] = std::fabs(std::fabs(q[i]) - edge) < .4 ? (q[i] < 0 ? -edge : edge) : Quarter(q[i] + half[i]) - half[i]; }
        to = World(*base, q[0], q[1], at.y);
    } else to = { Quarter(at.x), at.y, Quarter(at.z) };
    best = .35; for (const Wall& w : walls) if (std::fabs(w.a.y - at.y) < .3) if (const double x = w.Along(to.x, to.z), off = w.Off(to.x, to.z); x > 0 && x < w.m && std::fabs(off) < best) { best = std::fabs(off); at = to; to = { w.a.x + w.way.x * x, at.y, w.a.z + w.way.z * x }; }      // up against another wall: to its middle
    if (from && !loose && best >= .35) {                           // the grid may have pulled it a little out of line
        const double dx = to.x - from->x, dz = to.z - from->z, m = std::hypot(dx, dz), way = std::atan2(dx, dz) - yaw, even = std::round(way / (PI / 4)) * (PI / 4);
        if (m > .3 && std::fabs(way - even) < .16) { const double k = m * std::cos(way - even); to.x = from->x + std::sin(even + yaw) * k; to.z = from->z + std::cos(even + yaw) * k; }
    }
    return to;
}
static double Held(const Thing& t, const char* key, double v) { for (const Option& o : t.options) if (o.key == key) return std::clamp(v, o.least, o.most); return v; }
Area Between(const Thing& t, V3 a, V3 b, float yaw) {
    const double s = std::sin(yaw), c = std::cos(yaw), dx = b.x - a.x, dz = b.z - a.z, u = dx * c - dz * s, v = dx * s + dz * c;
    Area r; r.yaw = yaw; r.w = Held(t, "width", std::max(.25, std::fabs(u))); r.l = Held(t, "length", std::max(.25, std::fabs(v)));
    const double i = (u < 0 ? -r.w : r.w) / 2, j = (v < 0 ? -r.l : r.l) / 2; r.at = { a.x + i * c + j * s, a.y, a.z - i * s + j * c }; return r;
}
static bool Touch(const Wall& a, const Wall& b) {
    for (const V3& e : { b.a, b.b }) { const double x = std::clamp(a.Along(e.x, e.z), 0., a.m); if (std::hypot(a.a.x + a.way.x * x - e.x, a.a.z + a.way.z * x - e.z) < (a.thick + b.thick) / 2 + .1) return true; }
    return false;
}
// A railing is upright too, but holds nothing up
static std::vector<Wall> Strong(const Pieces& all, const Catalog& c) { std::vector<Wall> v = Walls(all, c); std::erase_if(v, [](const Wall& w) { return w.thick < .08; }); return v; }
bool Whole(const Wall& w, const Pieces& all, const Catalog& c, Area* o) {
    const std::vector<Wall> walls = Strong(all, c); std::vector<Wall> in{ w }; std::set<uint32_t> had{ w.id };
    for (size_t i = 0; i < in.size(); i++) for (const Wall& q : walls) if (!had.count(q.id) && std::fabs(q.a.y - w.a.y) < .3 && (Touch(in[i], q) || Touch(q, in[i]))) { had.insert(q.id); in.push_back(q); }
    double lo[2] = { 1e9, 1e9 }, hi[2] = { -1e9, -1e9 }, top = -1e9;
    for (const Wall& q : in) { top = std::max(top, q.a.y + q.high); for (const V3& e : { q.a, q.b }) for (double side : { -.5, .5 }) { const double x = e.x + q.way.z * q.thick * side, z = e.z - q.way.x * q.thick * side, k[2] = { w.Off(x, z), w.Along(x, z) }; for (int i = 0; i < 2; i++) { lo[i] = std::min(lo[i], k[i]); hi[i] = std::max(hi[i], k[i]); } } }
    if (in.size() < 2 || hi[0] - lo[0] < .5 || hi[1] - lo[1] < .5) return false;
    const double off = (lo[0] + hi[0]) / 2, along = (lo[1] + hi[1]) / 2; o->at = { w.a.x + w.way.x * along + w.way.z * off, top, w.a.z + w.way.z * along - w.way.x * off };
    o->w = hi[0] - lo[0]; o->l = hi[1] - lo[1]; o->yaw = (float)std::atan2(w.way.x, w.way.z); if (o->w > o->l + 1e-6) { std::swap(o->w, o->l); o->yaw = (float)std::remainder(o->yaw + PI / 2, 2 * PI); }
    return true;
}

bool Seat(const Thing& t, Piece* p, const Wall& w, double along, const Pieces& all, const Catalog& c, std::string* why) {
    auto no = [&](const char* s) { if (why) *why = s; return false; };
    const Size e = Extent(t, *p); const double side = .05, sill = Set(t, *p, "sill"); if (e.w > w.m - 2 * side + 1e-6) return no("This wall is too short for it"); if (sill + e.h > w.high + 1e-6) return no("This wall is too low for it");
    const std::vector<Hole> holes = Holes(w, all, c, p->id); const double least = side + e.w / 2, most = w.m - side - e.w / 2; along = std::clamp(std::round(along * 20) / 20, least, most);
    auto Free = [&](double x) { return std::none_of(holes.begin(), holes.end(), [&](const Hole& h) { return x + e.w / 2 > h.from + 1e-6 && x - e.w / 2 < h.to - 1e-6 && sill + e.h > h.low + 1e-6 && sill < h.high - 1e-6; }); };
    if (!Free(along)) {                                            // beside what is there, when that is near
        double best = 1e9; for (const Hole& h : holes) for (double x : { h.from - e.w / 2, h.to + e.w / 2 }) if (x >= least - 1e-6 && x <= most + 1e-6 && Free(x) && std::fabs(x - along) < std::fabs(best - along)) best = x;
        if (std::fabs(best - along) > e.w) return no("Something else is in the wall there"); along = best;
    }
    const bool back = std::cos(p->yaw) * w.way.x - std::sin(p->yaw) * w.way.z < 0;      // it keeps the side it looks to
    p->at[0] = w.a.x + w.way.x * along; p->at[1] = w.a.y + sill; p->at[2] = w.a.z + w.way.z * along; p->yaw = (float)std::remainder(std::atan2(-w.way.z, w.way.x) + (back ? PI : 0), 2 * PI); return true;
}
bool Hang(const Thing& t, Piece* p, V3 at, V3 out, std::string* why) {
    const Size e = Extent(t, *p);
    if (t.on_ceiling) { if (out.y > -.7) { if (why) *why = "It hangs from a ceiling: point at the underside of a floor or a roof"; return false; } p->at[0] = at.x; p->at[1] = at.y - e.h; p->at[2] = at.z; return true; }
    if (std::fabs(out.y) > .3) { if (why) *why = "It hangs on a wall: point at one"; return false; }
    p->at[0] = at.x + out.x * e.l / 2; p->at[1] = at.y - e.h / 2; p->at[2] = at.z + out.z * e.l / 2; p->yaw = (float)std::atan2(out.x, out.z); return true;
}
bool Cover(const Thing& t, Piece* p, const Wall& w, double side, const Pieces& all, const Catalog& c, std::string* why) {
    const double off = side * (w.thick / 2 + Extent(t, *p).l / 2), x = w.m / 2; p->at[0] = w.a.x + w.way.x * x + w.way.z * off; p->at[1] = w.a.y; p->at[2] = w.a.z + w.way.z * x - w.way.x * off; p->yaw = (float)std::atan2(w.way.z * side, -w.way.x * side);
    double low, high; Band(t, *p, w, &low, &high); for (const auto& [id, o] : all.All()) if (id != p->id && o.ends.empty()) if (const Thing* k = c.Find(o.type); k && k->cover) { Wall q; double s = 0; if (!Behind(*k, o, all, c, &q, &s) || q.id != w.id || s != side) continue;
        double a, b; Band(*k, o, w, &a, &b); if (a < high - .01 && b > low + .01) { if (why) *why = k->title + " is on this side already. Take it off first, or set how high it goes"; return false; }
    }
    return true;
}
bool Settle(const Thing& t, Piece* p, const Pieces& all, const Catalog& c, std::string* why) {
    auto no = [&](const char* s) { if (why) *why = s; return false; }; const std::vector<Wall> walls = Walls(all, c);
    if (t.cover) {                                                 // the side of the nearest wall one is on
        const Wall* best = nullptr; double near_ = 1.5, side = 1; for (const Wall& w : walls) { const double x = std::clamp(w.Along(p->at[0], p->at[2]), 0., w.m), d = std::hypot(w.a.x + w.way.x * x - p->at[0], w.a.z + w.way.z * x - p->at[2]); if (d < near_) { near_ = d; best = &w; side = w.Off(p->at[0], p->at[2]) < 0 ? -1 : 1; } }
        return best ? Cover(t, p, *best, side, all, c, why) : no("It covers a wall. Click on one");
    }
    if (t.opening || t.on_wall) {
        const Wall* best = nullptr; double near_ = 1.5, along = 0, side = 1; for (const Wall& w : walls) { const double x = std::clamp(w.Along(p->at[0], p->at[2]), 0., w.m), d = std::hypot(w.a.x + w.way.x * x - p->at[0], w.a.z + w.way.z * x - p->at[2]); if (d < near_ - 1e-6 || (best && d < near_ + 1e-6 && w.a.y < best->a.y)) { near_ = d; best = &w; along = x; side = w.Off(p->at[0], p->at[2]) < 0 ? -1 : 1; } }
        if (!best) return no("It goes in a wall. Click on one"); if (t.opening) return Seat(t, p, *best, along, all, c, why);
        const double up = Set(t, *p, "sill"), k = side * best->thick / 2; return Hang(t, p, { best->a.x + best->way.x * along + best->way.z * k, best->a.y + (up > 0 ? up : 1.2) + Extent(t, *p).h / 2, best->a.z + best->way.z * along - best->way.x * k }, { best->way.z * side, 0, -best->way.x * side }, why);
    }
    if (t.on_top) {                                                // on the highest walls below it, unless a floor lies there already
        double top = -1e9; for (const Wall& w : Strong(all, c)) for (double q : { .1, .5, .9 }) if (Covers(t, *p, w.a.x + w.way.x * w.m * q, w.a.z + w.way.z * w.m * q, .3)) top = std::max(top, w.a.y + w.high);
        if (top < -1e8) return no("It lies on walls, and there are none"); p->at[1] = top; return true;
    }
    if (t.on_ceiling) {
        double low = 1e9; for (const auto& [id, q] : all.All()) if (const Thing* o = c.Find(q.type); o && o->on_top && Covers(*o, q, p->at[0], p->at[2], 0) && !Open(q, p->at[0], p->at[2], all, c)) low = std::min(low, q.at[1]);
        if (low > 1e8) return no("It hangs from a ceiling, and there is none"); p->at[1] = low - Extent(t, *p).h;
    }
    return true;
}

const Wall* WallAt(const Hit& h, const std::vector<Wall>& walls, const Pieces& all, const Catalog& c) {
    if (!h.piece) return nullptr; for (const Wall& w : walls) if (w.id == h.piece) return &w;
    const Piece* q = all.Get(h.piece); const Thing* t = q ? c.Find(q->type) : nullptr; if (Wall w; t && t->cover) { if (double side; Behind(*t, *q, all, c, &w, &side)) for (const Wall& o : walls) if (o.id == w.id) return &o; return nullptr; }
    if (!t || !t->opening) return nullptr;
    Hole o; for (const Wall& w : walls) if (Fits(w, *t, *q, &o)) return &w; return nullptr;
}
double FootOf(const Hit& h, const Pieces& all, const Catalog& c) {
    const std::vector<Wall> walls = Walls(all, c); if (const Wall* w = WallAt(h, walls, all, c)) return w->a.y;
    if (const Piece* b = Under(h.at, all, c)) return b->at[1] + Extent(*c.Find(b->type), *b).h; return h.at.y;
}
bool Aimed(const Pen& p, const Thing& t, Piece* d, const Hit& h, std::string* why) {
    const Pieces& all = p.all; const Catalog& c = p.kinds;
    if (t.opening) { const std::vector<Wall> walls = Walls(all, c); if (const Wall* w = WallAt(h, walls, all, c)) return Seat(t, d, *w, w->Along(h.at.x, h.at.z), all, c, why); d->at[0] = h.at.x; d->at[1] = h.at.y; d->at[2] = h.at.z; return Settle(t, d, all, c, why); }
    if (t.cover) { const std::vector<Wall> walls = Walls(all, c); if (const Wall* w = WallAt(h, walls, all, c)) return Cover(t, d, *w, w->Off(h.at.x + h.out.x * .02, h.at.z + h.out.z * .02) < 0 ? -1 : 1, all, c, why); if (why) *why = "It covers a wall: point at one"; return false; }
    if (t.on_wall || t.on_ceiling) return Hang(t, d, h.at, h.out, why);
    const Size e = Extent(t, *d); V3 at = h.at; if (h.piece && std::fabs(h.out.y) < .5) at = at + h.out * (std::min(e.w, e.l) / 2 + .02);      // in front of what one points at, not in it
    Spot s = Snap(t, at.x, at.z, d->yaw, all, .6); double top = -1e9;
    if (!t.free) if (const Piece* b = Under({ at.x, FootOf(h, all, c), at.z }, all, c, d->id); b && std::fabs(std::sin(2 * b->yaw)) > .002) {      // on a floor that is turned, its own sides are the grid
        const Size f = Extent(*c.Find(b->type), *b); double u, v; Local(*b, at.x, at.z, &u, &v); const Spot q = Snap(t, u + f.w / 2, v + f.l / 2, d->yaw - b->yaw, Pieces{}, 0); const V3 w = World(*b, q.x - f.w / 2, q.z - f.l / 2, 0); s = { w.x, w.z, (float)std::remainder(q.yaw + b->yaw, 2 * PI) };
    }
    for (const auto& [id, q] : all.All()) if (id != d->id && q.ends.empty()) if (const Thing* o = c.Find(q.type); o && (Bears(*o) || (o->on_top && !o->faces)) && Covers(*o, q, s.x, s.z, 0)) if (const double y = q.at[1] + Extent(*o, q).h; y < h.at.y + .3 && y > top && !Open(q, s.x, s.z, all, c)) top = y;
    d->at[0] = s.x; d->at[2] = s.z; d->yaw = s.yaw; d->at[1] = top > -1e8 ? top : Foot(t, s, all, c, p.ground, d->id, &e);
    if (!std::isfinite(p.ground(s.x, s.z))) { if (why) *why = "That is off the map"; return false; }
    if (t.place && !t.place(d, why)) return false;
    if (!p.own) ToFloor(t, d, all, c);
    return true;
}
bool Laid(const Pen& p, const Thing& t, Piece* d, const Area& a, std::string* why) {
    d->more.Set("width", a.w).Set("length", a.l); d->at[0] = a.at.x; d->at[2] = a.at.z; d->yaw = a.yaw; const Size e = Extent(t, *d);
    d->at[1] = t.on_top ? a.at.y : Foot(t, { a.at.x, a.at.z, a.yaw }, p.all, p.kinds, p.ground, d->id, &e);
    const double s = std::sin(a.yaw), k = std::cos(a.yaw); for (int i : { -1, 1 }) for (int j : { -1, 1 }) if (!std::isfinite(p.ground(a.at.x + i * a.w / 2 * k + j * a.l / 2 * s, a.at.z - i * a.w / 2 * s + j * a.l / 2 * k))) { if (why) *why = "Part of that is off the map"; return false; }
    return !t.place || t.place(d, why);
}
bool Roofed(const Pen& p, const Thing& t, Piece* d, const Hit& h, bool turned, std::string* why) {
    const std::vector<Wall> walls = Strong(p.all, p.kinds); const Wall* w = WallAt(h, walls, p.all, p.kinds); Area a;
    if (!w) { const double y = FootOf(h, p.all, p.kinds); double near_ = 20;      // from the inside: the nearest wall on this floor
        for (const Wall& q : walls) if (std::fabs(q.a.y - y) < .3) { const double x = std::clamp(q.Along(h.at.x, h.at.z), 0., q.m), m = std::hypot(q.a.x + q.way.x * x - h.at.x, q.a.z + q.way.z * x - h.at.z); if (m < near_) { near_ = m; w = &q; } } }
    if (!w) { if (why) *why = "It lies on walls: point at one"; return false; }
    if (!Whole(*w, p.all, p.kinds, &a)) { if (why) *why = "These walls do not go around anything yet"; return false; }
    if (turned) { std::swap(a.w, a.l); a.yaw = (float)std::remainder(a.yaw + PI / 2, 2 * PI); }
    if (a.w > Held(t, "width", a.w) + .01 || a.l > Held(t, "length", a.l) + .01) { if (why) *why = "This building is too big for one. Drag a part of it"; return false; }
    return Laid(p, t, d, a, why);
}

Piece Draft(const Pen& p, const Thing& t) {
    Piece n; n.type = t.type; n.layer = t.layer; n.plan = p.drawing; for (const Option& o : t.options) { const Value* v = p.set.Find(o.key); n.more.Set(o.key, v ? *v : Value(o.usual)); } return n;
}
uint32_t Raise(Pen& p, const Thing& t, Piece n, std::string* why) {
    if (t.place && !t.place(&n, why)) return 0;
    if (!std::isfinite(p.ground(n.at[0], n.at[2]))) { if (why) *why = "That is off the map"; return 0; }
    for (const auto& [id, o] : p.all.All()) if (o.type == t.type && o.ends.empty() && std::fabs(o.at[0] - n.at[0]) + std::fabs(o.at[1] - n.at[1]) + std::fabs(o.at[2] - n.at[2]) < .1) { if (why) *why = "There is one already"; return 0; }
    if (t.on_top) for (const auto& [id, o] : p.all.All()) if (o.ends.empty() && std::fabs(o.at[1] - n.at[1]) < .1) if (const Thing* k = p.kinds.Find(o.type); k && k->on_top) {      // two of them in one place
        double u, v; Local(o, n.at[0], n.at[2], &u, &v); const Size a = Extent(*k, o), b = Extent(t, n); const double s = std::fabs(std::sin(n.yaw - o.yaw)), c = std::fabs(std::cos(n.yaw - o.yaw)); if (std::fabs(u) < (a.w + b.w * c + b.l * s) / 2 - .2 && std::fabs(v) < (a.l + b.w * s + b.l * c) / 2 - .2) { if (why) *why = k->title + " lies there already. Take it off first"; return 0; }
    }
    n.id = 0; n.ends.clear(); const uint32_t id = p.all.Add(n); if (!Deck(t)) return id;
    const double top = n.at[1] + Extent(t, n).h; std::vector<Piece> below;      // stairs that were there first, and end within half a meter of this floor
    for (const auto& [i, o] : p.all.All()) if (const Thing* k = p.kinds.Find(o.type); k && k->climb && o.ends.empty() && o.state == State::planned && o.at[1] < n.at[1]) if (Piece q = o; std::fabs(o.at[1] + Extent(*k, o).h - top) < .5 && ToFloor(*k, &q, p.all, p.kinds) && std::fabs(q.at[1] + Extent(*k, q).h - top) < .01) below.push_back(q);
    for (const Piece& q : below) if (!(q == *p.all.Get(q.id))) p.all.Put(q);
    return id;
}
uint32_t Upright(Pen& p, const Thing& t, V3 a, V3 b, std::string* why) {
    auto no = [&](const char* s) { if (why) *why = s; return 0u; };
    if (std::hypot(b.x - a.x, b.z - a.z) < .2) return no("Make it a bit longer"); if (!std::isfinite(p.ground(a.x, a.z) + p.ground(b.x, b.z))) return no("That is off the map");
    uint32_t end[2] = {}; const V3 at[2] = { a, b };
    for (int i = 0; i < 2; i++) for (const auto& [id, o] : p.all.All()) if (o.type == POINT && std::fabs(o.at[0] - at[i].x) + std::fabs(o.at[1] - at[i].y) + std::fabs(o.at[2] - at[i].z) < .05 && Shares(o, t, p.all, p.kinds)) end[i] = id;
    if (end[0] && end[1]) for (const auto& [id, o] : p.all.All()) if (o.ends.size() == 2 && ((o.ends[0] == end[0] && o.ends[1] == end[1]) || (o.ends[0] == end[1] && o.ends[1] == end[0]))) if (const Thing* k = p.kinds.Find(o.type); k && k->upright) return no("There is one already");
    for (int i = 0; i < 2; i++) if (!end[i]) { Piece m; m.type = POINT; m.layer = t.layer; m.plan = p.drawing; m.at[0] = at[i].x; m.at[1] = at[i].y; m.at[2] = at[i].z; end[i] = p.all.Add(m); }
    Piece l = Draft(p, t); l.ends = { end[0], end[1] }; return p.all.Add(l);
}
std::vector<uint32_t> Carried(const Pieces& all, const Catalog& c, uint32_t base) {
    std::vector<uint32_t> v; const Piece* b = all.Get(base); const Thing* t = b ? c.Find(b->type) : nullptr; if (!t || !t->spread) return v;
    const double top = b->at[1] + Extent(*t, *b).h - .06; for (const auto& [id, p] : all.All()) if (id != base && p.ends.empty() && p.at[1] >= top && Covers(*t, *b, p.at[0], p.at[2], .35)) v.push_back(id);
    return v;
}
std::vector<uint32_t> With(const Pieces& all, const Catalog& c, const std::vector<uint32_t>& ids) {
    std::set<uint32_t> in(ids.begin(), ids.end()); std::vector<uint32_t> v = ids; std::set<uint32_t> lines; for (uint32_t i : ids) if (const Piece* p = all.Get(i)) { if (p->ends.size() == 2) lines.insert(i); else for (const auto& [id, l] : all.All()) if (std::count(l.ends.begin(), l.ends.end(), i)) lines.insert(id); }      // a point takes its walls along
    for (uint32_t i : lines) if (Wall w; Stands(*all.Get(i), all, c, &w)) for (const auto& [id, p] : all.All()) if (!in.count(id) && p.ends.empty()) if (const Thing* t = c.Find(p.type)) {
        Hole h; const double x = w.Along(p.at[0], p.at[2]), y = p.at[1] - w.a.y;
        if ((t->opening && Fits(w, *t, p, &h)) || (t->on_wall && x > -.05 && x < w.m + .05 && y > -.1 && y < w.high && std::fabs(std::fabs(w.Off(p.at[0], p.at[2])) - w.thick / 2 - Extent(*t, p).l / 2) < .06)) { in.insert(id); v.push_back(id); }
    }
    return v;
}
void Clear(Pen& p, const std::vector<uint32_t>& ids) { for (uint32_t i : With(p.all, p.kinds, ids)) p.all.Remove(i); }
int Storey(const Piece& p, const Pieces& all, const Catalog& c) {
    V3 at = Of(p); if (p.ends.size() == 2) if (const Piece *a = all.Get(p.ends[0]), *b = all.Get(p.ends[1]); a && b) at = (Of(*a) + Of(*b)) * .5;
    int n = 0; for (const auto& [id, q] : all.All()) if (q.ends.empty() && q.at[1] <= at.y + .05) if (const Thing* t = c.Find(q.type); t && t->on_top && (id == p.id || Covers(*t, q, at.x, at.z, .2))) n++;
    return n;
}
}
