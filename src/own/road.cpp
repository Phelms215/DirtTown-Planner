#include "road.h"
#include <algorithm>
#include <cmath>

namespace road {
// A strip w wide from one place to the other, at these heights at its ends: looked at in nine spots
void Strip(const Ground& g, double w, double ax, double ay, double az, double bx, double by, double bz, Dirt* d) {
    const double m = std::hypot(bx - ax, bz - az); if (m < 1e-6) return;
    const double nx = (bz - az) / m, nz = -(bx - ax) / m;
    for (double q : { 1. / 6, .5, 5. / 6 }) for (double o : { -1. / 3, 0., 1. / 3 }) if (const double up = ay + (by - ay) * q - g(ax + (bx - ax) * q + nx * o * w, az + (bz - az) * q + nz * o * w); std::isfinite(up)) (up > 0 ? d->fill : d->dig) += std::fabs(up) * w * m / 9;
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
Course Lay(const std::vector<Along>& points, double wide, double grade, const Ground& g) {
    struct At { double x, z; }; Course c; std::vector<At> q; for (const Along& d : points) if (q.empty() || std::hypot(d.x - q.back().x, d.z - q.back().z) >= .5) q.push_back({ d.x, d.z });
    if (q.size() < 2) return c;
    auto P = [&](int i) -> At { const int n = (int)q.size(); if (i < 0) return { 2 * q[0].x - q[1].x, 2 * q[0].z - q[1].z }; if (i >= n) return { 2 * q[(size_t)n - 1].x - q[(size_t)n - 2].x, 2 * q[(size_t)n - 1].z - q[(size_t)n - 2].z }; return q[(size_t)i]; };
    for (int i = 0; i + 1 < (int)q.size(); i++) {
        const At a = P(i - 1), b = P(i), d = P(i + 1), e = P(i + 2); const double m = std::hypot(d.x - b.x, d.z - b.z); const int n = std::clamp((int)std::ceil(m / 5), 1, 200);
        const double in = m / std::max(1.0, std::hypot(d.x - a.x, d.z - a.z)), out = m / std::max(1.0, std::hypot(e.x - b.x, e.z - b.z));      // near points among far ones make no loops
        for (int j = i ? 1 : 0; j <= n; j++) {
            const double s = (double)j / n, s2 = s * s, s3 = s2 * s, h0 = 2 * s3 - 3 * s2 + 1, h1 = s3 - 2 * s2 + s, h2 = -2 * s3 + 3 * s2, h3 = s3 - s2;
            Along w{ h0 * b.x + h1 * (d.x - a.x) * in + h2 * d.x + h3 * (e.x - b.x) * out, h0 * b.z + h1 * (d.z - a.z) * in + h2 * d.z + h3 * (e.z - b.z) * out, 0, 0 };
            w.ground = w.y = g(w.x, w.z); if (std::isfinite(w.ground)) c.p.push_back(w); else return {};
        }
    }
    const size_t n = c.p.size(); if (n < 2) return {};
    const bool first = std::isfinite(points.front().y), last = std::isfinite(points.back().y); if (first) c.p.front().y = points.front().y; if (last) c.p.back().y = points.back().y;
    std::vector<double> y; std::vector<char> fixed(n, 0); std::vector<Stretch> way; for (const Along& w : c.p) y.push_back(w.y);
    auto Gap = [&](size_t i) { return std::max(.05, std::hypot(c.p[i + 1].x - c.p[i].x, c.p[i + 1].z - c.p[i].z)); };
    fixed[0] = first; fixed[n - 1] = last; for (size_t i = 0; i + 1 < n; i++) way.push_back({ i, i + 1, Gap(i), grade > 0 ? grade * .98 : 1 });
    Grade(y, fixed, way); for (size_t i = 0; i < n; i++) c.p[i].y = y[i];
    for (size_t i = 0; i + 1 < n; i++) { const Along &u = c.p[i], &v = c.p[i + 1]; c.length += Gap(i); c.steepest = std::max(c.steepest, std::fabs(v.y - u.y) / Gap(i)); Strip(g, wide, u.x, u.y, u.z, v.x, v.y, v.z, &c.dirt); }
    return c;
}
}
