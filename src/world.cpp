#include "world.h"
#include "game/game.h"
#include "host.h"
#include "plan/file.h"
#include "plan/mesh.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>

namespace world {
using plan::Piece; using plan::Shape; using plan::Thing;
static constexpr double NEAR_ = 180, FAR_ = 400;                   // small things are drawn this close, tall ones and lines this far
struct V { double x, y, z; };
struct One { int model; Pose at; bool face; };
static std::vector<One> list; static std::map<std::string, int> models; static bool stale = true;
static unsigned made_of = 0, pictures = 0, made_at = 0; static double made_me[3];

void Site() { models.clear(); list.clear(); stale = true; }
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
static unsigned Color(const std::string& layer) { return plan::Bright(host::kinds.LayerOf(layer).color); }

static Pose Upright(double yaw, double x, double y, double z) {
    Pose p{}; const float s = (float)std::sin(yaw), c = (float)std::cos(yaw); p.x[0] = c; p.x[2] = -s; p.y[1] = 1; p.z[0] = s; p.z[2] = c; p.at[0] = x; p.at[1] = y; p.at[2] = p.at[3] = z; return p;
}
static void Bar(int model, V a, V b, double r) {                   // the bar is a metre long and a metre in radius: its axes stretch it
    double w[3] = { b.x - a.x, b.y - a.y, b.z - a.z }; const double m = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]); if (!(m > 1e-4) || model < 0) return;
    for (double& v : w) v /= m;
    const double level = std::hypot(w[0], w[2]); const double x[3] = { level > 1e-4 ? w[2] / level : 1, 0, level > 1e-4 ? -w[0] / level : 0 }, y[3] = { w[1] * x[2] - w[2] * x[1], w[2] * x[0] - w[0] * x[2], w[0] * x[1] - w[1] * x[0] };
    Pose p{}; for (int i = 0; i < 3; i++) { p.x[i] = (float)(x[i] * r); p.y[i] = (float)(y[i] * r); p.z[i] = (float)(w[i] * m); }
    p.at[0] = (a.x + b.x) / 2; p.at[1] = (a.y + b.y) / 2; p.at[2] = p.at[3] = (a.z + b.z) / 2; list.push_back({ model, p, false });
}
static double Away(double x, double z) { return std::hypot(x - host::me[0], z - host::me[2]); }
static double Closest(const Piece& a, const Piece& b) {            // how near the player gets to a line
    const double ux = b.at[0] - a.at[0], uz = b.at[2] - a.at[2], q = std::clamp(((host::me[0] - a.at[0]) * ux + (host::me[2] - a.at[2]) * uz) / std::max(1e-6, ux * ux + uz * uz), 0., 1.); return Away(a.at[0] + ux * q, a.at[2] + uz * q);
}
static double Ground(double x, double z, double otherwise) { const double y = host::ground(x, z); return std::isfinite(y) ? y : otherwise; }

static void Line(const Thing& t, const Piece& l, const Piece& a, const Piece& b, int bar) {      // where its mod says each strand runs, or straight from one end to the other
    for (int n = 0; n < 32; n++) {
        std::vector<plan::Point> v; if (t.path) v = t.path(l, n); else if (!n) v = { { a.at[0], a.at[1], a.at[2] }, { b.at[0], b.at[1], b.at[2] } };
        if (v.size() < 2) break;
        for (size_t i = 0; i + 1 < v.size(); i++) if (const double away = Away(v[i].x, v[i].z); away < FAR_) Bar(bar, { v[i].x, v[i].y, v[i].z }, { v[i + 1].x, v[i + 1].y, v[i + 1].z }, std::clamp(away / 60, 1., 4.) * std::max(.02, t.w / 2));      // thicker far off, or it would flicker
    }
}
static const std::vector<plan::Face> PANEL{ { { { -.5, 0, -.5 }, { -.5, 0, .5 }, { .5, 0, .5 }, { .5, 0, -.5 } } } };      // a square metre, stretched to what is needed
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
static void Make() {
    list.clear(); stale = false; made_of = host::pieces.Changes(); made_at = pictures; std::copy(host::me, host::me + 3, made_me);
    for (const auto& [id, p] : host::pieces.All()) {
        if (p.state != plan::State::planned || !host::Shown(p)) continue;
        const Thing* t = host::KindOf(p); if (!t) continue;
        const unsigned c = Color(p.layer);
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
}
void Draw(uintptr_t site) {
    pictures++; if (!host::holograms || host::map.empty() || site != host::site) return;
    if (stale || made_of != host::pieces.Changes() || pictures - made_at > 240 || std::hypot(host::me[0] - made_me[0], host::me[2] - made_me[2]) > 8) Make();      // now and then too, for the ground gets dug
    for (const One& o : list) if (o.face) game::Draw(site, o.model, o.at, 1.5f, .68f); else game::Draw(site, o.model, o.at);
}
}
