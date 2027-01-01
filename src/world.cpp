#include "world.h"
#include "plan/sweep.h"
#include "game/game.h"
#include "host.h"
#include "plan/file.h"
#include "plan/mesh.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <set>
#include <unordered_map>

namespace world {
using plan::Piece; using plan::Shape; using plan::Thing;
static constexpr double NEAR_ = 180, FAR_ = 400;                   // small things are drawn this close, tall ones and lines this far
struct V { double x, y, z; };
struct One { int model; Pose at; bool face; };
static std::vector<One> list, hand; static bool building = false; static plan::Seen only; static uint32_t marked = 0; static unsigned mark_color = 0; static std::vector<std::pair<plan::Edge, unsigned>> lines;
static std::vector<One>* into = &list; static std::map<std::string, int> models; static bool stale = true;
static unsigned made_of = 0, pictures = 0, made_at = 0; static double made_me[3];

static void Tidy();
void Site() { Tidy(); models.clear(); list.clear(); hand.clear(); lines.clear(); marked = 0; stale = true; }
void Again() { stale = true; }

static int Model(const std::string& path) { const auto m = models.find(path); return m != models.end() ? m->second : models[path] = game::LoadModel(host::site, path.c_str()); }
// Frames and bars are made once in each colour and size, and kept
template <class T> static int Made(const std::string& name, const std::vector<T>& bars, unsigned color) {
    if (host::Home().empty()) return -1;
    char c[16]; snprintf(c, sizeof c, "_%06x", color); const std::string path = host::Home() + "/models/" + name + c + ".mesh"; if (models.count(path)) return models[path];
    const std::string want = plan::Mesh(bars, color); std::string have;
    if (!plan::ReadFile(path, &have) || have != want) {
        std::error_code e; const std::filesystem::path p(std::u8string(path.begin(), path.end())); std::filesystem::create_directories(p.parent_path(), e); FILE* f = nullptr; _wfopen_s(&f, p.c_str(), L"wb");
        const bool ok = f && fwrite(want.data(), 1, want.size(), f) == want.size(); if (f) fclose(f); if (!ok) { host::ml->Log(host::MOD, "a hologram's model could not be written: %s", path.c_str()); return models[path] = -1; }
    }
    return Model(path);
}

static Pose Upright(double yaw, double x, double y, double z) {
    Pose p{}; const float s = (float)std::sin(yaw), c = (float)std::cos(yaw); p.x[0] = c; p.x[2] = -s; p.y[1] = 1; p.z[0] = s; p.z[2] = c; p.at[0] = x; p.at[1] = y; p.at[2] = p.at[3] = z; return p;
}
static void Bar(int model, V a, V b, double r) {                   // the bar is a metre long and a metre in radius: its axes stretch it
    double w[3] = { b.x - a.x, b.y - a.y, b.z - a.z }; const double m = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]); if (!(m > 1e-4) || model < 0) return;
    for (double& v : w) v /= m;
    const double level = std::hypot(w[0], w[2]); const double x[3] = { level > 1e-4 ? w[2] / level : 1, 0, level > 1e-4 ? -w[0] / level : 0 }, y[3] = { w[1] * x[2] - w[2] * x[1], w[2] * x[0] - w[0] * x[2], w[0] * x[1] - w[1] * x[0] };
    Pose p{}; for (int i = 0; i < 3; i++) { p.x[i] = (float)(x[i] * r); p.y[i] = (float)(y[i] * r); p.z[i] = (float)(w[i] * m); }
    p.at[0] = (a.x + b.x) / 2; p.at[1] = (a.y + b.y) / 2; p.at[2] = p.at[3] = (a.z + b.z) / 2; into->push_back({ model, p, false });
}
static double Away(double x, double z) { return std::hypot(x - host::seen_from[0], z - host::seen_from[2]); }
static double Closest(const Piece& a, const Piece& b) {            // how near the player gets to a line
    const double ux = b.at[0] - a.at[0], uz = b.at[2] - a.at[2], q = std::clamp(((host::seen_from[0] - a.at[0]) * ux + (host::seen_from[2] - a.at[2]) * uz) / std::max(1e-6, ux * ux + uz * uz), 0., 1.); return Away(a.at[0] + ux * q, a.at[2] + uz * q);
}
static double Ground(double x, double z, double otherwise) { const double y = host::ground(x, z); return std::isfinite(y) ? y : otherwise; }

static void Line(const Thing& t, const Piece& l, const Piece& a, const Piece& b, int bar) {      // where its mod says each strand runs, or straight from one end to the other
    for (int n = 0; n < 32; n++) {
        std::vector<plan::Point> v; if (t.path) v = t.path(l, n); else if (!n) v = { { a.at[0], a.at[1], a.at[2] }, { b.at[0], b.at[1], b.at[2] } };
        if (v.size() < 2) break;
        for (size_t i = 0; i + 1 < v.size(); i++) if (const double away = Away(v[i].x, v[i].z); away < FAR_) Bar(bar, { v[i].x, v[i].y, v[i].z }, { v[i + 1].x, v[i + 1].y, v[i + 1].z }, std::clamp(away / 60, 1., 4.) * std::max(.02, t.w / 2));      // thicker far off, or it would flicker
    }
}
// Any flat shape is one square metre or half of one, stretched, slanted and turned
static const std::vector<plan::Face> PANEL{ { { { -.5, 0, -.5 }, { -.5, 0, .5 }, { .5, 0, .5 }, { .5, 0, -.5 } } } }, HALF{ { { { 0, 0, 0 }, { 1, 0, 0 }, { 0, 0, 1 }, { 0, 0, 1 } } } };
static void Stretch(int model, plan::V3 at, plan::V3 x, plan::V3 z) {
    plan::V3 n{ z.y * x.z - z.z * x.y, z.z * x.x - z.x * x.z, z.x * x.y - z.y * x.x }; const double m = std::sqrt(plan::Dot3(n, n)); if (m < 1e-8 || model < 0) return;
    Pose p{}; const double k[3][3] = { { x.x, x.y, x.z }, { n.x / m, n.y / m, n.z / m }, { z.x, z.y, z.z } }; for (int i = 0; i < 3; i++) { p.x[i] = (float)k[0][i]; p.y[i] = (float)k[1][i]; p.z[i] = (float)k[2][i]; }
    p.at[0] = at.x; p.at[1] = at.y; p.at[2] = p.at[3] = at.z; into->push_back({ model, p, true });
}
static const std::vector<plan::Bar> STICK{ { { 0, 0, -.5 }, { 0, 0, .5 }, 1 } };
static void Draw3(const plan::Solid& s, unsigned face, unsigned edge, bool cage, double thick) {
    if (!cage) { const int square = Made("panel", PANEL, face), half = Made("half", HALF, face); for (const plan::Face& f : s.faces) {
        plan::V3 q[4]; for (int i = 0; i < 4; i++) q[i] = { f.p[i][0], f.p[i][1], f.p[i][2] }; const plan::V3 off = q[0] + q[2] - q[1] - q[3];
        if (plan::Dot3(off, off) < 1e-6) Stretch(square, (q[0] + q[2]) * .5, q[2] - q[1], q[1] - q[0]); else { Stretch(half, q[0], q[1] - q[0], q[2] - q[0]); Stretch(half, q[0], q[2] - q[0], q[3] - q[0]); }
    } }
    const int bar = Made("bar", STICK, edge); for (const plan::Edge& e : s.edges) Bar(bar, { e.a.x, e.a.y, e.a.z }, { e.b.x, e.b.y, e.b.z }, thick * std::clamp(Away((e.a.x + e.b.x) / 2, (e.a.z + e.b.z) / 2) / 25, 1., 6.));
}
// ---- a shape as one model. Each side and each edge on its own is a thing for the game to draw, and a house full of outlets has thousands of them. So a shape that is there more than once, or has many
// sides, becomes a model of its own, by its contents: the same outlet anywhere is the same model. That is only done once the plan has been left alone for a moment, or turning a wheel would make one for each step
struct Wish { uint32_t id; std::string name; unsigned face, edge; bool sides; int far_; };
static std::vector<Wish> wishes; static std::map<std::string, int> shapes; static std::unordered_map<uint32_t, uint64_t> names; static unsigned named = 0, named_kinds = 0, quiet = 0;      // names: of each piece's shape. quiet: pictures since the plan changed
static constexpr size_t MOST = 240, KEEP = 600; static constexpr unsigned CALM = 90;      // models at most on one map, files kept from one time to the next, and pictures to wait
static void Tidy() {                                               // called when a map opens, before the game has any of them loaded
    wishes.clear(); shapes.clear(); names.clear(); quiet = 0; if (host::Home().empty()) return; std::error_code e; const std::string at = host::Home() + "/models"; std::vector<std::filesystem::path> v;
    for (const auto& f : std::filesystem::directory_iterator(std::filesystem::path(std::u8string(at.begin(), at.end())), e)) if (f.path().filename().string().rfind("shape_", 0) == 0) v.push_back(f.path());
    if (v.size() > KEEP) for (const auto& f : v) std::filesystem::remove(f, e);
}
struct Place { plan::V3 at; double yaw; };                         // where a piece's own space is. Of a wall: at its first end, along it
static Place Own(const Piece& p, const plan::Form& f) { return f.stands ? Place{ f.wall.a, std::atan2(f.wall.way.x, f.wall.way.z) } : Place{ { p.at[0], p.at[1], p.at[2] }, p.yaw }; }
static plan::V3 Into(const Place& o, double x, double y, double z) { const double dx = x - o.at.x, dz = z - o.at.z, s = std::sin(o.yaw), c = std::cos(o.yaw); return { dx * c - dz * s, y - o.at.y, dx * s + dz * c }; }
static uint64_t Name(const Piece& p, const plan::Form& f) {
    if (named != host::pieces.Changes() || named_kinds != host::kinds.Changes()) { names.clear(); named = host::pieces.Changes(); named_kinds = host::kinds.Changes(); } if (const auto i = names.find(p.id); i != names.end()) return i->second;
    uint64_t h = 14695981039346656037ull; const Place o = Own(p, f); auto Add = [&](double x, double y, double z) { const plan::V3 q = Into(o, x, y, z); for (double v : { q.x, q.y, q.z }) h = (h ^ (uint64_t)std::llround(v * 1e4)) * 1099511628211ull; h ^= h >> 29; };
    for (const plan::Face& a : f.solid.faces) for (const auto& q : a.p) Add(q[0], q[1], q[2]); h = (h ^ (f.solid.faces.size() + 1)) * 1099511628211ull; for (const plan::Edge& e : f.solid.edges) { Add(e.a.x, e.a.y, e.a.z); Add(e.b.x, e.b.y, e.b.z); } return names[p.id] = h;
}
static std::string Called(const Wish& w, bool sides) { char c[24]; snprintf(c, sizeof c, sides ? "_s_%06x" : "_e%d_%06x", sides ? w.face : (unsigned)w.far_, w.edge); return w.name + c; }
static int Shaped(const std::string& name) { const auto i = shapes.find(name); return i == shapes.end() ? -2 : i->second; }      // -2: not made yet
static void Grant(const Wish& w) {                                 // makes the models that were wished for
    const Piece* p = host::pieces.Get(w.id); if (!p) return; const plan::Form& f = plan::Kept(*p, host::pieces, host::kinds); const Place o = Own(*p, f);
    if (w.sides && Shaped(Called(w, true)) == -2) { std::vector<plan::Face> v; for (plan::Face a : f.solid.faces) { for (auto& q : a.p) { const plan::V3 l = Into(o, q[0], q[1], q[2]); q[0] = l.x; q[1] = l.y; q[2] = l.z; } v.push_back(a); } shapes[Called(w, true)] = Made(w.name + "_s", v, w.face); }
    if (Shaped(Called(w, false)) == -2) { std::vector<plan::Bar> v; for (const plan::Edge& e : f.solid.edges) { const plan::V3 a = Into(o, e.a.x, e.a.y, e.a.z), b = Into(o, e.b.x, e.b.y, e.b.z); v.push_back({ { a.x, a.y, a.z }, { b.x, b.y, b.z }, .01 * w.far_ }); } shapes[Called(w, false)] = Made(w.name + "_e" + std::to_string(w.far_), v, w.edge); }
}
static void Shape_(const Piece& p, unsigned face, unsigned edge, bool cage, const std::unordered_map<uint64_t, int>& many) {
    const plan::Form& f = plan::Kept(p, host::pieces, host::kinds); const size_t draws = f.solid.edges.size() + (cage ? 0 : f.solid.faces.size()); const uint64_t name = Name(p, f); const auto m = many.find(name);
    if (draws >= 24 || (draws > 3 && m != many.end() && m->second > 1)) {
        const Place o = Own(p, f); const double off = Away(o.at.x, o.at.z) / 25; char n[32]; snprintf(n, sizeof n, "shape_%016llx", (unsigned long long)name); const Wish w{ p.id, n, face, edge, !cage, off <= 1.5 ? 1 : off <= 3 ? 2 : 4 };      // its edges are thicker far off
        const int sides = cage ? -1 : Shaped(Called(w, true)), edges = Shaped(Called(w, false));
        if (sides >= -1 && edges >= 0 && (cage || sides >= 0)) { const Pose at = Upright(o.yaw, o.at.x, o.at.y, o.at.z); if (!cage) list.push_back({ sides, at, true }); list.push_back({ edges, at, false }); return; }
        if (edges != -1 && (cage || sides != -1) && shapes.size() + 1 < MOST) wishes.push_back(w);
    }
    Draw3(f.solid, face, edge, cage, .01);
}
static bool Sized(const Thing& t) { return t.spread || t.upright || t.opening || t.on_wall || t.on_ceiling || t.faces || (t.shape == Shape::thing && std::any_of(t.options.begin(), t.options.end(), [](const plan::Option& o) { return o.key == "width" || o.key == "length" || o.key == "height"; })); }
static void Road(double wide, const Piece& a, const Piece& b, int bar, int panel) {
    const double dx = b.at[0] - a.at[0], dz = b.at[2] - a.at[2], m = std::max(.1, std::hypot(dx, dz)), nx = dz / m * wide / 2, nz = -dx / m * wide / 2;
    if (panel >= 0) {                                              // its surface, over the grass
        const double y0 = std::max(a.at[1], Ground(a.at[0], a.at[2], a.at[1])) + .12, y1 = std::max(b.at[1], Ground(b.at[0], b.at[2], b.at[1])) + .12; Pose p{}; p.x[0] = (float)(dz / m * wide); p.x[2] = (float)(-dx / m * wide); p.y[1] = 1; p.z[0] = (float)dx; p.z[1] = (float)(y1 - y0); p.z[2] = (float)dz;
        p.at[0] = (a.at[0] + b.at[0]) / 2; p.at[1] = (y0 + y1) / 2; p.at[2] = p.at[3] = (a.at[2] + b.at[2]) / 2; list.push_back({ panel, p, true });
    }
    for (int s : { -1, 1 }) {                                      // both edges at the height the road will have, or on the ground where that is higher, and a stake as high as the fill
        const double x0 = a.at[0] + nx * s, z0 = a.at[2] + nz * s, x1 = b.at[0] + nx * s, z1 = b.at[2] + nz * s, g0 = Ground(x0, z0, a.at[1]), g1 = Ground(x1, z1, b.at[1]);
        Bar(bar, { x0, std::max(a.at[1], g0) + .05, z0 }, { x1, std::max(b.at[1], g1) + .05, z1 }, .035); Bar(bar, { x1, std::min(b.at[1], g1), z1 }, { x1, std::max(b.at[1], g1) + .8, z1 }, .02);
    }
}
static void Bends();
static void Make() {
    list.clear(); wishes.clear(); std::vector<const Piece*> sized; std::unordered_map<uint64_t, int> many; into = &list; stale = false; made_of = host::pieces.Changes(); made_at = pictures; std::copy(host::seen_from, host::seen_from + 3, made_me);
    for (const auto& [id, p] : host::pieces.All()) {
        if (p.state != plan::State::planned || !host::Shown(p) || host::taken.count(id) || (building && only && !only(p))) continue;
        const Thing* t = host::KindOf(p); if (!t) continue;
        const unsigned plain = host::kinds.Paint(p), c = plan::Bright(plain);
        if (t->model.empty() && Sized(*t)) {
            const Piece *a = p.ends.size() == 2 ? host::pieces.Get(p.ends[0]) : &p, *b = p.ends.size() == 2 ? host::pieces.Get(p.ends[1]) : &p; if (!a || !b || Closest(*a, *b) > (t->on_wall || t->on_ceiling ? std::clamp(std::max({ t->w, t->l, t->h }) * 150, 40., NEAR_) : FAR_)) continue;      // an outlet is nothing but a dot from 40 m
            sized.push_back(&p); many[Name(p, plan::Kept(p, host::pieces, host::kinds))]++; continue;
        }
        if (p.ends.size() == 2) {
            const Piece *a = host::pieces.Get(p.ends[0]), *b = host::pieces.Get(p.ends[1]); if (!a || !b) continue;
            if (Closest(*a, *b) > (t->shape == Shape::line ? FAR_ : NEAR_)) continue;
            static const std::vector<plan::Bar> BAR{ { { 0, 0, -.5 }, { 0, 0, .5 }, 1 } }; const int bar = Made("bar", BAR, c);
            if (t->shape == Shape::road) Road(plan::Wide(*t, p), *a, *b, bar, host::cage ? -1 : Made("panel", PANEL, c)); else Line(*t, p, *a, *b, bar);
        } else if (Away(p.at[0], p.at[2]) < (t->h >= 5 ? FAR_ : NEAR_)) {
            char name[64]; snprintf(name, sizeof name, "box_%.2fx%.2fx%.2f", t->w, t->l, t->h);
            int model = t->model.empty() ? -1 : Model(t->model); if (model < 0) model = Made(name, plan::Frame(t->w, t->l, t->h), c);
            double y = p.at[1];
            if (plan::Flat(*t)) {                                  // a pad lies partly in the ground: seen on top of it, with a stake at each corner from the ground to its height
                double high = y; static const std::vector<plan::Bar> BAR{ { { 0, 0, -.5 }, { 0, 0, .5 }, 1 } }; const int bar = Made("bar", BAR, c); const double s = std::sin(p.yaw), k = std::cos(p.yaw);
                for (int i : { -1, 1 }) for (int j : { -1, 1 }) { const double a = i * t->w / 2, b = j * t->l / 2, x = p.at[0] + a * k + b * s, z = p.at[2] - a * s + b * k, g = Ground(x, z, y); high = std::max(high, g); if (std::fabs(g - y) > .1) Bar(bar, { x, std::min(g, y), z }, { x, std::max(g, y), z }, .02); }
                y = high;
            }
            Pose at = Upright(p.yaw, p.at[0], y, p.at[2]);
            if (!host::cage && plan::Flat(*t) && t->model.empty()) {      // many side by side are one surface: a frame around each would be noise from afar
                for (float& v : at.x) v *= (float)t->w; for (float& v : at.z) v *= (float)t->l; at.at[1] += t->h + .04; list.push_back({ Made("panel", PANEL, c), at, true }); continue;
            }
            list.push_back({ model, at, false });
            if (!host::cage) { int solid = t->solid.empty() ? -1 : Model(t->solid); if (solid < 0 && t->model.empty()) solid = Made("solid_" + std::string(name + 4), plan::Box(t->w, t->l, t->h), c); if (solid >= 0) list.push_back({ solid, at, true }); }
        }
    }
    for (const Piece* p : sized) { const unsigned plain = host::kinds.Paint(*p), c = plan::Bright(plain); Shape_(*p, building ? plain : c, building ? 0x303030 : c, host::cage && !building, many); }
    Bends();
    for (const auto& [id, s] : host::sheets) if (!host::hidden_sheets.count(id)) for (const plan::Marked& m : s.marks) {
        plan::Look3 l = plan::Seen3(m, host::ground); const double far_ = m.kind == plan::Mark::spot ? 1200 : FAR_;
        std::erase_if(l.solid.faces, [&](const plan::Face& f) { return Away(f.p[0][0], f.p[0][2]) > far_; }); std::erase_if(l.solid.edges, [&](const plan::Edge& e) { return Away(e.a.x, e.a.z) > far_; });
        Draw3(l.solid, l.bad ? 0xE04030 : 0x2F8FFF, l.bad ? 0xFF5040 : 0x8FD0FF, host::cage && !building, .025);
    }
}
// On the outside of a bend two stretches of road leave a gap: it is filled, or a roundabout would look like a gear wheel
static void Bends() {
    if (host::cage) return; struct Arm { V way; double wide; }; std::map<uint32_t, std::vector<Arm>> at; std::map<uint32_t, unsigned> paint;
    for (const auto& [id, p] : host::pieces.All()) if (p.ends.size() == 2 && p.state == plan::State::planned && host::Shown(p) && !host::taken.count(id) && (!building || !only || only(p))) if (const Thing* t = host::KindOf(p); t && t->shape == Shape::road)
        for (int e = 0; e < 2; e++) if (const Piece *a = host::pieces.Get(p.ends[(size_t)e]), *b = host::pieces.Get(p.ends[(size_t)(1 - e)]); a && b && Away(a->at[0], a->at[2]) < NEAR_) { const double dx = b->at[0] - a->at[0], dz = b->at[2] - a->at[2], m = std::hypot(dx, dz); if (m < .05) continue; at[a->id].push_back({ { dx / m, 0, dz / m }, plan::Wide(*t, p) / 2 }); paint[a->id] = plan::Bright(host::kinds.Paint(p)); }
    for (const auto& [id, v] : at) if (v.size() == 2) {
        plan::V3 x, z; const Piece& p = *host::pieces.Get(id); if (plan::Wedge({ v[0].way.x, 0, v[0].way.z }, v[0].wide, { v[1].way.x, 0, v[1].way.z }, v[1].wide, &x, &z)) Stretch(Made("half", HALF, paint[id]), { p.at[0], std::max(p.at[1], Ground(p.at[0], p.at[2], p.at[1])) + .12, p.at[2] }, x, z);
    }
}
// What is in hand, and the lines around what one points at, are few and made again whenever they are told
static void Whole(const plan::Pieces& all, const Piece& p, unsigned face, unsigned edge, bool cage, double thick) {
    const Thing* t = host::kinds.Find(p.type); if (!t) return;
    if (p.ends.size() == 2 && !t->upright) {
        const Piece *a = all.Get(p.ends[0]), *b = all.Get(p.ends[1]); if (!a || !b) return; const int bar = Made("bar", STICK, edge);
        if (t->shape == Shape::road) { const double wide = plan::Wide(*t, p) / 2, dx = b->at[0] - a->at[0], dz = b->at[2] - a->at[2], m = std::max(.01, std::hypot(dx, dz)); for (int s : { -1, 1 }) Bar(bar, { a->at[0] + dz / m * wide * s, a->at[1] + .15, a->at[2] - dx / m * wide * s }, { b->at[0] + dz / m * wide * s, b->at[1] + .15, b->at[2] - dx / m * wide * s }, thick * 3); }
        else Bar(bar, { a->at[0], a->at[1] + .05, a->at[2] }, { b->at[0], b->at[1] + .05, b->at[2] }, std::max(thick * 2, t->w / 2)); return;
    }
    if (t->model.empty()) {
        plan::Solid s = &all == &host::pieces ? plan::Kept(p, all, host::kinds).solid : plan::Shape3(p, all, host::kinds);
        if (t->opening && !cage) {                                 // it is in a wall that has no hole for it yet: thicker, to be seen on both sides
            const double x = std::sin(p.yaw), z = std::cos(p.yaw), k = .26 / std::max(.02, plan::Extent(*t, p).l) - 1; auto Out = [&](double& px, double& pz) { const double d = (px - p.at[0]) * x + (pz - p.at[2]) * z; px += x * d * k; pz += z * d * k; };
            for (plan::Face& f : s.faces) for (auto& q : f.p) Out(q[0], q[2]); for (plan::Edge& e : s.edges) { Out(e.a.x, e.a.z); Out(e.b.x, e.b.z); }
        }
        Draw3(s, face, edge, cage, thick); return;
    }
    const Pose at = Upright(p.yaw, p.at[0], p.at[1], p.at[2]); if (cage) { Draw3(plan::Shape3(p, all, host::kinds), face, edge, true, thick); return; }
    if (const int m = Model(t->model); m >= 0) into->push_back({ m, at, false }); if (const int m = t->solid.empty() ? -1 : Model(t->solid); m >= 0) into->push_back({ m, at, true });
}
void Building(bool on, plan::Seen seen) { building = on; only = std::move(seen); stale = true; if (!on) { hand.clear(); lines.clear(); marked = 0; } }
static plan::Pieces ghost; static bool ghost_fine = true, told = false;
void Ghost(const plan::Pieces* p, bool fine) { if (p) ghost = *p; else ghost.Clear(); ghost_fine = fine; told = true; }
void Mark(uint32_t id, unsigned color) { marked = id; mark_color = color; told = true; }
void Lines(std::vector<std::pair<plan::Edge, unsigned>> v) { lines = std::move(v); told = true; }
static void Hand() {
    told = false; hand.clear(); into = &hand;
    for (const auto& [id, p] : ghost.All()) { const unsigned c = ghost_fine ? host::kinds.Paint(p) : 0xFF3020; Whole(ghost, p, c, ghost_fine ? 0xFFFFFF : 0xFF3020, false, .014); }
    if (const Piece* p = marked ? host::pieces.Get(marked) : nullptr) Whole(host::pieces, *p, mark_color, mark_color, true, .02);
    for (const auto& [e, c] : lines) Bar(Made("bar", STICK, c & 0xFFFFFF), { e.a.x, e.a.y, e.a.z }, { e.b.x, e.b.y, e.b.z }, .012 * std::clamp(Away(e.a.x, e.a.z) / 25, 1., 6.));
    into = &list;
}
void Draw(uintptr_t site) {
    pictures++; static unsigned was = 0; if (was != host::pieces.Changes()) { was = host::pieces.Changes(); quiet = 0; } else quiet++;
    if ((!host::holograms && !building) || host::map.empty() || site != host::site) return;
    if (stale || made_of != host::pieces.Changes() || pictures - made_at > 240 || std::hypot(host::seen_from[0] - made_me[0], host::seen_from[2] - made_me[2]) > (building ? 20 : 8)) Make();      // now and then too, for the ground gets dug
    if (quiet > CALM && !wishes.empty()) { for (int i = 0; i < 2 && !wishes.empty() && shapes.size() + 1 < MOST; i++) { Grant(wishes.back()); wishes.pop_back(); } if (shapes.size() + 1 >= MOST) wishes.clear(); if (wishes.empty()) stale = true; }      // a few for each picture, so none of them takes long
    if (building && told) Hand();
    const float glow = building ? .85f : 1.5f, through = building ? .3f : .68f; for (const One& o : list) if (o.face) game::Draw(site, o.model, o.at, glow, through); else game::Draw(site, o.model, o.at, building ? .5f : 3.6f);
    if (building) for (const One& o : hand) { if (o.face) game::Draw(site, o.model, o.at, .85f, .5f); else game::Draw(site, o.model, o.at, 4); }
}
}
