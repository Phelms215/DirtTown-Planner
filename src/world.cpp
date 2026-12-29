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
static constexpr double NEAR_ = 180, FAR_ = 400;                   // small things are drawn this close, tall ones and wires this far
struct V { double x, y, z; };
struct One { int model; Pose at; };
static std::vector<One> list; static std::map<std::string, int> models; static bool stale = true;
static unsigned made_of = 0, pictures = 0, made_at = 0; static double made_me[3];

void Site() { models.clear(); list.clear(); stale = true; }
void Again() { stale = true; }

static int Model(const std::string& path) { const auto m = models.find(path); return m != models.end() ? m->second : models[path] = game::LoadModel(host::site, path.c_str()); }
// Frames and bars are made once in each colour and size, and kept
static int Made(const std::string& name, const std::vector<plan::Bar>& bars, unsigned color) {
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
    p.at[0] = (a.x + b.x) / 2; p.at[1] = (a.y + b.y) / 2; p.at[2] = p.at[3] = (a.z + b.z) / 2; list.push_back({ model, p });
}
static double Away(double x, double z) { return std::hypot(x - host::me[0], z - host::me[2]); }
static double Closest(const Piece& a, const Piece& b) {            // how near the player gets to a line
    const double ux = b.at[0] - a.at[0], uz = b.at[2] - a.at[2], q = std::clamp(((host::me[0] - a.at[0]) * ux + (host::me[2] - a.at[2]) * uz) / std::max(1e-6, ux * ux + uz * uz), 0., 1.); return Away(a.at[0] + ux * q, a.at[2] + uz * q);
}
static double Ground(double x, double z, double otherwise) { const double y = host::ground(x, z); return std::isfinite(y) ? y : otherwise; }

static void Wires(const Thing& t, const Piece& a, const Piece& b, int bar) {
    const double dx = b.at[0] - a.at[0], dz = b.at[2] - a.at[2], m = std::max(.1, std::hypot(dx, dz)), nx = dz / m, nz = -dx / m, low = m * m * .0004;      // 1 m of sag on 50 m
    auto side = [&](const Piece& p) { double x = std::cos(p.yaw), z = -std::sin(p.yaw); const double d = x * nx + z * nz; return d < 0 ? V{ -x, 0, -z } : V{ x, 0, z }; }; const V sa = side(a), sb = side(b);      // along the crossarm, on the same side at both ends
    const Thing *ka = host::KindOf(a), *kb = host::KindOf(b); const double ha = plan::Hang(t, ka), hb = plan::Hang(t, kb), ra = ka && ka->apart > 0 ? ka->apart : t.apart, rb = kb && kb->apart > 0 ? kb->apart : t.apart;
    for (int w = 0; w < t.wires; w++) {
        const double o = w - (t.wires - 1) / 2.; const V p{ a.at[0] + sa.x * o * ra, a.at[1] + ha, a.at[2] + sa.z * o * ra }, q{ b.at[0] + sb.x * o * rb, b.at[1] + hb, b.at[2] + sb.z * o * rb }; V was = p;
        const int n = std::clamp((int)(m / 8), 2, 14); for (int i = 1; i <= n; i++) { const double s = (double)i / n; const V now{ p.x + (q.x - p.x) * s, p.y + (q.y - p.y) * s - 4 * low * s * (1 - s), p.z + (q.z - p.z) * s }; Bar(bar, was, now, std::clamp(Away(now.x, now.z) / 60, 1., 4.) * std::max(.02, t.w / 2)); was = now; }
    }
}
static void Pipe(const Thing& t, const Piece& l, const Piece& a, const Piece& b, int bar) {
    const double y0 = plan::LineEnd(host::pieces, t, l, 0), y1 = plan::LineEnd(host::pieces, t, l, 1), m = std::hypot(b.at[0] - a.at[0], b.at[2] - a.at[2]);
    Bar(bar, { a.at[0], y0, a.at[2] }, { b.at[0], y1, b.at[2] }, std::max(.03, t.w / 2));      // the pipe itself: one sees it when the trench is open
    const int n = std::clamp((int)std::ceil(m / 3), 1, 300); double x = a.at[0], z = a.at[2], y = Ground(x, z, y0);      // and its mark over it, dashed, above the grass
    for (int i = 1; i <= n; i++) {
        const double s = (double)i / n, nx = a.at[0] + (b.at[0] - a.at[0]) * s, nz = a.at[2] + (b.at[2] - a.at[2]) * s, ny = Ground(nx, nz, y0);
        if (Away(nx, nz) < NEAR_) { Bar(bar, { x, y + .4, z }, { x + (nx - x) * .7, y + .4 + (ny - y) * .7, z + (nz - z) * .7 }, .035); if (i % 5 == 0 || i == n) Bar(bar, { nx, ny, nz }, { nx, ny + .9, nz }, .02); }
        x = nx; y = ny; z = nz;
    }
}
static void Road(const Thing& t, const Piece& a, const Piece& b, int bar) {
    const double dx = b.at[0] - a.at[0], dz = b.at[2] - a.at[2], m = std::max(.1, std::hypot(dx, dz)), nx = dz / m * t.w / 2, nz = -dx / m * t.w / 2;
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
            const bool over = t->shape == Shape::line && t->high > 0; if (Closest(*a, *b) > (over ? FAR_ : NEAR_)) continue;
            static const std::vector<plan::Bar> BAR{ { { 0, 0, -.5 }, { 0, 0, .5 }, 1 } }; const int bar = Made("bar", BAR, c);
            if (t->shape == Shape::road) Road(*t, *a, *b, bar); else if (over) Wires(*t, *a, *b, bar); else Pipe(*t, p, *a, *b, bar);
        } else if (Away(p.at[0], p.at[2]) < (t->h >= 5 ? FAR_ : NEAR_)) {
            char name[64]; snprintf(name, sizeof name, "box_%.2fx%.2fx%.2f", t->w, t->l, t->h);
            int model = t->model.empty() ? -1 : Model(t->model); if (model < 0) model = Made(name, plan::Frame(t->w, t->l, t->h), c);
            double y = p.at[1];
            if (plan::Flat(*t)) {                                  // a pad lies partly in the ground: seen on top of it, with a stake at each corner from the ground to its height
                double high = y; static const std::vector<plan::Bar> BAR{ { { 0, 0, -.5 }, { 0, 0, .5 }, 1 } }; const int bar = Made("bar", BAR, c); const double s = std::sin(p.yaw), k = std::cos(p.yaw);
                for (int i : { -1, 1 }) for (int j : { -1, 1 }) { const double a = i * t->w / 2, b = j * t->l / 2, x = p.at[0] + a * k + b * s, z = p.at[2] - a * s + b * k, g = Ground(x, z, y); high = std::max(high, g); if (std::fabs(g - y) > .1) Bar(bar, { x, std::min(g, y), z }, { x, std::max(g, y), z }, .02); }
                y = high;
            }
            list.push_back({ model, Upright(p.yaw, p.at[0], y, p.at[2]) });
        }
    }
}
void Draw(uintptr_t site) {
    pictures++; if (!host::holograms || host::map.empty() || site != host::site) return;
    if (stale || made_of != host::pieces.Changes() || pictures - made_at > 240 || std::hypot(host::me[0] - made_me[0], host::me[2] - made_me[2]) > 8) Make();      // now and then too, for the ground gets dug
    for (const One& o : list) game::Draw(site, o.model, o.at);
}
}
