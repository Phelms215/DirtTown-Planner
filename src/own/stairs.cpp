// Stairs, straight or with a turn, steps to a door, and ramps. All of it follows from the height and the space there is for it
#include "shape.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace own {
static constexpr double PI = 3.14159265358979, RISE = .19, THIN = .23;       // meters: how high a step is, and the shortest one that is still safe
struct Flight { int n[2] = { 0, 0 }; double rise = 0, run = 0, wide = 0; };      // steps in the first and the second flight
enum Sort { STRAIGHT, CORNER, BACK, RAMP };
static Sort Which(const char* t) { return !strcmp(t, "building.stairs.corner") ? CORNER : !strcmp(t, "building.stairs.back") ? BACK : !strcmp(t, "building.ramp") ? RAMP : STRAIGHT; }
static bool Read(const PlannerApi* api, const PlanPiece* p, double s[3], Flight* f) {
    if (!api->Size(p, s)) return false; const Sort k = Which(p->type); const int n = std::clamp((int)std::lround(s[2] / RISE), 1, 60); f->rise = s[2] / n;
    if (k == RAMP) return true;
    if (k == STRAIGHT) { f->wide = s[0]; f->n[0] = n; f->run = s[1] / n; return true; }
    f->wide = std::min(k == BACK ? s[0] / 2 : api->Option(p, "flight"), std::min(s[0], s[1]) * .6); const double a = s[1] - f->wide, b = k == BACK ? a : s[0] - f->wide;      // the room for each flight
    f->n[0] = std::clamp((int)std::lround((n - 1) * a / std::max(.1, a + b)), 1, std::max(1, n - 2)); f->n[1] = std::max(1, n - 1 - f->n[0]); f->run = std::min(a / f->n[0], b / f->n[1]); return true;      // the landing is a step too
}
// One flight, from z0 forward, its left side at x0
static void Go(Faces* f, double x0, double x1, double z0, double y0, int n, double run, double rise) {
    for (int i = 0; i < n; i++) { const double z = z0 + run * i, y = y0 + rise * i; f->Up(x0, x1, y, y + rise, z); f->Level(x0, x1, z, z + run, y + rise); }
    const double l = run * n, h = rise * n, deep = std::min(.28, h); for (double x : { x0, x1 }) f->Quad({ x, y0, z0 }, { x, y0 + rise, z0 }, { x, y0 + h, z0 + l }, { x, y0 + h - deep, z0 + l });      // its sides
}
int StairFaces(const PlannerApi* api, const PlanPiece* p, PlanFace* out, int most) {
    double s[3]; Flight a; if (!Read(api, p, s, &a)) return 0; Faces f{ out, most }; const double w = s[0] / 2, l = s[1] / 2, h = s[2]; const Sort k = Which(p->type);
    if (k == RAMP) { f.Quad({ -w, 0, -l }, { w, 0, -l }, { w, h, l }, { -w, h, l }); f.Up(-w, w, 0, h, l); for (double x : { -w, w }) f.Quad({ x, 0, -l }, { x, 0, l }, { x, h, l }, { x, h, l }); return f.n; }
    if (k == STRAIGHT) { Go(&f, -w, w, -l, 0, a.n[0], a.run, a.rise); return f.n; }
    const double y = a.rise * (a.n[0] + 1), end = -l + a.run * a.n[0]; Go(&f, w - a.wide, w, -l, 0, a.n[0], a.run, a.rise);      // up along the left side
    if (k == BACK) {                                               // over a landing as wide as both, and back
        f.Box(-w, w, y - .2, y, end, end + a.wide); f.Up(w - a.wide, w, y - a.rise, y, end); Faces g{ out + f.n, most - f.n }; Go(&g, -w, -w + a.wide, 0, y, a.n[1], a.run, a.rise);
        for (int i = 0; i < g.n; i++) for (PlanPoint& q : g.out[i].p) q.z = end - q.z;
        return f.n + g.n;
    }
    f.Box(w - a.wide, w, y - .2, y, end, end + a.wide); f.Up(w - a.wide, w, y - a.rise, y, end); Faces g{ out + f.n, most - f.n }; Go(&g, 0, a.wide, 0, y, a.n[1], a.run, a.rise);      // a quarter turn to the right
    for (int i = 0; i < g.n; i++) for (PlanPoint& q : g.out[i].p) { const double x = q.x, z = q.z; q.x = w - a.wide - z; q.z = end + x; }
    return f.n + g.n;
}
// The same on the map, as sdk/planner.h has it
int StairFlights(const PlannerApi* api, const PlanPiece* p, PlanFlight* out, int most) {
    double s[3]; Flight a; const Sort k = Which(p->type); if (k == RAMP || !Read(api, p, s, &a)) return 0; const double w = s[0] / 2, l = s[1] / 2, n = std::sin(p->yaw), c = std::cos(p->yaw), y = a.rise * (a.n[0] + 1), end = -l + a.run * a.n[0];
    const PlanFlight f[2] = { { { k == STRAIGHT ? 0 : w - a.wide / 2, 0, -l }, 0, a.wide, a.run, a.rise, a.n[0] }, { { k == BACK ? -w + a.wide / 2 : w - a.wide, y, k == BACK ? end : end + a.wide / 2 }, (float)(k == BACK ? PI : -PI / 2), a.wide, a.run, a.rise, a.n[1] } }; const int many = k == STRAIGHT ? 1 : 2;
    for (int i = 0; out && i < std::min(many, most); i++) { out[i] = f[i]; const double x = f[i].at[0], z = f[i].at[2]; out[i].at[0] = p->at[0] + x * c + z * n; out[i].at[1] = p->at[1] + f[i].at[1]; out[i].at[2] = p->at[2] - x * n + z * c; out[i].yaw = (float)std::remainder((double)p->yaw + f[i].yaw, 2 * PI); } return many;
}
int StairLandings(const PlannerApi* api, const PlanPiece* p, PlanLanding* out, int most) {
    double s[3]; Flight a; const Sort k = Which(p->type); if ((k != CORNER && k != BACK) || !Read(api, p, s, &a)) return 0; const double x = k == BACK ? 0 : (s[0] - a.wide) / 2, z = -s[1] / 2 + a.run * a.n[0] + a.wide / 2, n = std::sin(p->yaw), c = std::cos(p->yaw);
    if (out && most > 0) *out = { { p->at[0] + x * c + z * n, p->at[1] + a.rise * (a.n[0] + 1), p->at[2] - x * n + z * c }, p->yaw, k == BACK ? s[0] : a.wide, a.wide }; return 1;
}
int StairFacts(const PlannerApi* api, const PlanPiece* p, PlanFact* out, int most) {
    double s[3]; Flight a; if (most < 2 || !Read(api, p, s, &a)) return 0;
    if (Which(p->type) == RAMP) { snprintf(out[0].title, 32, "Slope"); snprintf(out[0].text, 64, "1 in %.0f", s[1] / std::max(.01, s[2])); return 1; }
    const int n = a.n[0] + a.n[1] + (a.n[1] > 0); snprintf(out[0].title, 32, "Steps"); snprintf(out[0].text, 64, "%d", n); snprintf(out[1].title, 32, "Each step"); snprintf(out[1].text, 64, "%.0f cm up, %.0f cm deep", a.rise * 100, a.run * 100); return 2;
}
const char* StairWrong(const PlannerApi* api, const PlanPiece* p) {
    double s[3]; Flight a; if (!Read(api, p, s, &a)) return nullptr;
    if (Which(p->type) == RAMP) return s[1] < s[2] * 5 ? "This ramp is steep. Make it longer" : nullptr;
    return a.run < THIN ? "These stairs are too steep. Give them more room" : nullptr;
}
int StairNeeds(const PlannerApi* api, const PlanPiece* p, PlanNeed* out, int most) {
    double s[3]; Flight a; if (most < 4 || !Read(api, p, s, &a)) return 0; int n = 0; auto Put = [&](const char* item, double v) { if (v > 0) { snprintf(out[n].item, sizeof out[n].item, "%s", item); out[n++].amount = v; } };
    if (Which(p->type) == RAMP || !strcmp(p->type, "building.steps")) { Put("concrete_m3", s[0] * s[1] * s[2] / 2 * (Which(p->type) == RAMP ? 1 : 1.15)); return n; }
    const int steps = a.n[0] + a.n[1]; const double along = steps * std::hypot(a.run, a.rise); Put("lumber_2x12", std::ceil(along / 4.88 - .02) * std::max(2., std::ceil(a.wide / .45) + 1)); Put("stair_tread", steps * std::ceil(a.wide / 1.22 - .02));
    if (a.n[1]) { const double w = Which(p->type) == BACK ? s[0] : a.wide; Put("lumber_2x8", std::ceil(((std::ceil(w / .41 - .02) + 1) * a.wide + 2 * w) / 4.88 - .02)); Put("osb", std::ceil(w * a.wide / 2.973 - .02)); } return n;      // the landing: a frame with a joist every 16 inches
}
}
