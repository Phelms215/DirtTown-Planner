#include "mesh.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace plan {
template <class T> static void Out(std::string& s, T v) { char b[sizeof v]; memcpy(b, &v, sizeof v); s.append(b, sizeof v); }
unsigned Bright(unsigned c) {
    double v[3] = { (double)(c >> 16 & 255), (double)(c >> 8 & 255), (double)(c & 255) }; const double most = std::max({ v[0], v[1], v[2], 1. }); unsigned o = 0;
    for (double x : v) o = o << 8 | (unsigned)std::clamp(x / most * 230 + 25, 0., 255.);
    return o;
}
struct V { float p[3], n[3]; };
static std::string File(const std::vector<V>& v, unsigned color);
std::string Mesh(const std::vector<Bar>& bars, unsigned color) {
    std::vector<V> v;
    for (const Bar& b : bars) {
        double w[3] = { b.b[0] - b.a[0], b.b[1] - b.a[1], b.b[2] - b.a[2] }; const double m = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]); if (m < 1e-6) continue;
        for (double& x : w) x /= m;
        const double up[3] = { std::fabs(w[1]) > .9 ? 1. : 0., std::fabs(w[1]) > .9 ? 0. : 1., 0 }; double s[3] = { w[1] * up[2] - w[2] * up[1], w[2] * up[0] - w[0] * up[2], w[0] * up[1] - w[1] * up[0] }; const double sm = std::sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]); for (double& x : s) x /= sm;
        const double t[3] = { w[1] * s[2] - w[2] * s[1], w[2] * s[0] - w[0] * s[2], w[0] * s[1] - w[1] * s[0] };
        auto At = [&](int i, bool end, const double n[3]) { const double a = i * 1.0471975512; V q; for (int k = 0; k < 3; k++) { q.p[k] = (float)((end ? b.b[k] : b.a[k]) + (s[k] * std::cos(a) + t[k] * std::sin(a)) * b.r); q.n[k] = (float)n[k]; } v.push_back(q); };
        for (int i = 0; i < 6; i++) {
            double n[3]; for (int k = 0; k < 3; k++) n[k] = s[k] * std::cos((i + .5) * 1.0471975512) + t[k] * std::sin((i + .5) * 1.0471975512);
            At(i, false, n); At(i + 1, false, n); At(i + 1, true, n); At(i, false, n); At(i + 1, true, n); At(i, true, n);
        }
        const double back[3] = { -w[0], -w[1], -w[2] };
        for (int i = 1; i < 5; i++) { At(0, false, back); At(i + 1, false, back); At(i, false, back); At(0, true, w); At(i, true, w); At(i + 1, true, w); }
    }
    return File(v, color);
}
std::string Mesh(const std::vector<Face>& faces, unsigned color) {
    std::vector<V> v;
    for (const Face& f : faces) {
        const bool same = std::fabs(f.p[1][0] - f.p[0][0]) + std::fabs(f.p[1][1] - f.p[0][1]) + std::fabs(f.p[1][2] - f.p[0][2]) < 1e-6; const int one = same ? 2 : 1, two = same ? 3 : 2;      // a triangle, with its first corner twice
        double a[3], b[3]; for (int k = 0; k < 3; k++) { a[k] = f.p[one][k] - f.p[0][k]; b[k] = f.p[two][k] - f.p[0][k]; } double n[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] }; const double m = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (m < 1e-9) continue;
        for (int side : { 1, -1 }) for (int i : { 0, 1, 2, 0, 2, 3 }) { const int at = side > 0 ? i : (4 - i) % 4; V q; for (int k = 0; k < 3; k++) { q.p[k] = (float)f.p[at][k]; q.n[k] = (float)(n[k] / m * side); } v.push_back(q); }
    }
    return File(v, color);
}
std::vector<Face> Box(double w, double l, double h) {
    const double x = w / 2, z = l / 2, y = std::max(h, .06); std::vector<Face> f{ { { { -x, y, -z }, { -x, y, z }, { x, y, z }, { x, y, -z } } } };
    for (int s : { -1, 1 }) { f.push_back({ { { -x, 0, s * z }, { x, 0, s * z }, { x, y, s * z }, { -x, y, s * z } } }); f.push_back({ { { s * x, 0, -z }, { s * x, 0, z }, { s * x, y, z }, { s * x, y, -z } } }); }
    return f;
}
static std::string File(const std::vector<V>& v, unsigned color) {
    const uint32_t n = (uint32_t)v.size(); std::string o = "DIGM";
    for (uint32_t x : { 2u, 1u, 1u, n, n }) Out(o, x);
    char name[32] = "body"; o.append(name, 32); Out(o, (int32_t)-1); for (float x : { 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f }) Out(o, x);
    for (uint32_t x : { 0u, 10u, 0u, n, 0u }) Out(o, x);
    for (const V& q : v) { for (float x : q.p) Out(o, x); for (float x : q.n) Out(o, x); for (int k : { 16, 8, 0 }) o += (char)(color >> k & 255); o += (char)(unsigned char)255; }
    for (uint32_t i = 0; i < n; i++) Out(o, i);
    return o;
}
bool ReadMesh(const std::string& f, std::vector<Triangle_>* out) {
    auto U = [&](size_t at) { uint32_t v = 0; if (at + 4 <= f.size()) memcpy(&v, f.data() + at, 4); return v; }; if (f.size() < 24 || f.compare(0, 4, "DIGM") || U(4) != 2) return false;
    const size_t parts = U(8), ranges = U(12), n = U(16), count = U(20); if (parts > 4096 || ranges > 4096 || n > 5000000 || count > 20000000) return false;
    const size_t v = 24 + parts * 64 + ranges * 20, i = v + n * 28; if (i + count * 4 > f.size()) return false;
    for (size_t k = 0; k + 2 < count; k += 3) { Triangle_ t; for (size_t c = 0; c < 3; c++) { const size_t at = U(i + (k + c) * 4); if (at >= n) return false; memcpy(t.p[c], f.data() + v + at * 28, 12); } out->push_back(t); }
    return true;
}
std::vector<Bar> Frame(double w, double l, double h) {
    std::vector<Bar> b; const double r = std::clamp(std::max({ w, l, h }) * .004, .012, .05), x = w / 2 - r, z = l / 2 - r, hi = std::max(h, .06);
    for (double y : { r, hi }) for (int s : { -1, 1 }) { b.push_back({ { -x, y, s * z }, { x, y, s * z }, r }); b.push_back({ { s * x, y, -z }, { s * x, y, z }, r }); }
    for (int i : { -1, 1 }) for (int j : { -1, 1 }) b.push_back({ { i * x, 0, j * z }, { i * x, hi, j * z }, r });
    const double c = std::min({ .2, x, z }); b.push_back({ { -c, hi, 0 }, { c, hi, 0 }, r }); b.push_back({ { 0, hi, -c }, { 0, hi, c }, r });
    return b;
}
}
