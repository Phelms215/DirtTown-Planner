#include "carry.h"
#include <algorithm>
#include <cmath>

namespace plan {
static V3 Out(const Bulk& b, double x, double y, double z) { const double s = std::sin(b.yaw), c = std::cos(b.yaw); return { b.at.x + x * c + z * s, b.at.y + y, b.at.z - x * s + z * c }; }
double Room(const Bulk& b) { return (b.e[1] - b.e[0]) * (b.e[3] - b.e[2]); }
double Tall(const Bulk& b) { return std::clamp(.5 * std::min(b.e[1] - b.e[0], b.e[3] - b.e[2]) + .7, .9, 5.); }
double Meets(const Ray& r, const Bulk& b) {
    const double s = std::sin(b.yaw), c = std::cos(b.yaw), dx = r.from.x - b.at.x, dz = r.from.z - b.at.z;
    const double p[3] = { dx * c - dz * s, r.from.y - b.at.y, dx * s + dz * c }, w[3] = { r.way.x * c - r.way.z * s, r.way.y, r.way.x * s + r.way.z * c };
    const double lo[3] = { b.e[0] - .1, -.6, b.e[2] - .1 }, hi[3] = { b.e[1] + .1, Tall(b), b.e[3] + .1 }; double in = 0, out = 1e9;
    for (int i = 0; i < 3; i++) {
        if (std::fabs(w[i]) < 1e-9) { if (p[i] < lo[i] || p[i] > hi[i]) return -1; continue; }
        const double a = (lo[i] - p[i]) / w[i], z = (hi[i] - p[i]) / w[i]; in = std::max(in, std::min(a, z)); out = std::min(out, std::max(a, z));
    }
    return in <= out ? in : -1;
}
bool Into(const Bulk& a, const Bulk& b, double by) {
    const Bulk* two[2] = { &a, &b };
    for (const Bulk* f : two) for (int side = 0; side < 2; side++) {      // along the sides of each: a gap in one of these directions is enough
        const double t = f->yaw + side * 1.5707963267948966, x = std::sin(t), z = std::cos(t); double lo[2] = { 1e18, 1e18 }, hi[2] = { -1e18, -1e18 };
        for (int k = 0; k < 2; k++) for (int i = 0; i < 4; i++) { const V3 q = Out(*two[k], two[k]->e[i & 1], 0, two[k]->e[2 + (i >> 1)]); const double d = q.x * x + q.z * z; lo[k] = std::min(lo[k], d); hi[k] = std::max(hi[k], d); }
        if (std::min(hi[0], hi[1]) - std::max(lo[0], lo[1]) <= by) return false;
    }
    return true;
}
double Rest(const Bulk& b, const Ground& ground) {
    double most = -1e18;
    for (int i = 0; i < 5; i++) for (int k = 0; k < 9; k++) { const V3 q = Out(b, b.e[0] + (b.e[1] - b.e[0]) * i / 4, 0, b.e[2] + (b.e[3] - b.e[2]) * k / 8); const double g = ground(q.x, q.z); if (!std::isfinite(g)) return NAN; most = std::max(most, g); }
    return most;
}
std::vector<Edge> Cage(const Bulk& was, double foot) {
    Bulk b = was; b.at.y = foot; const double h = Tall(b); std::vector<Edge> v; const V3 c[4] = { Out(b, b.e[0], 0, b.e[2]), Out(b, b.e[1], 0, b.e[2]), Out(b, b.e[1], 0, b.e[3]), Out(b, b.e[0], 0, b.e[3]) }, up{ 0, h, 0 };
    for (int i = 0; i < 4; i++) { const V3 a = c[i], n = c[(i + 1) % 4]; v.push_back({ a, n }); v.push_back({ a + up, n + up }); v.push_back({ a, a + up }); }
    const double m = (b.e[0] + b.e[1]) / 2; const V3 tip = Out(b, m, .05, b.e[3] + 1.2); v.push_back({ Out(b, m, .05, b.e[3] + .2), tip }); for (double x : { -.35, .35 }) v.push_back({ tip, Out(b, m + x, .05, b.e[3] + .8) });
    return v;
}
std::string Named(const std::string& name) {
    std::string s = name.rfind("delivered_", 0) == 0 ? name.substr(10) : name; const size_t u = s.rfind('_');
    if (u != std::string::npos && u > 0 && u + 1 < s.size() && s.find_first_not_of("0123456789", u + 1) == std::string::npos) s.resize(u);
    return s;
}
std::string Words(const std::string& item) { std::string s = item; std::replace(s.begin(), s.end(), '_', ' '); if (!s.empty() && s[0] >= 'a' && s[0] <= 'z') s[0] = (char)(s[0] - 'a' + 'A'); return s; }
}
