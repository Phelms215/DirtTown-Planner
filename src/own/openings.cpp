// What doors and windows look like: a frame on both sides, panes or leaves between, and the bars that tell one sort from another
#include "shape.h"
#include <algorithm>
#include <cstring>
#include <vector>

namespace own {
int OpeningFaces(const PlannerApi* api, const PlanPiece* p, PlanFace* out, int most) {
    double s[3]; if (!api->Size(p, s)) return 0; Faces f{ out, most }; const double w = s[0] / 2, h = s[2], z = s[1] / 2, by = std::min(.07, w / 4); const char* t = p->type; auto Is = [&](const char* k) { return !strcmp(t, k); };
    const bool window = !strncmp(t, "building.window", 15); const double low = window ? by : 0;      // a door has no frame below it
    for (double q : { -z, z }) { if (window) f.Ring(-w, w, 0, h, by, q); else { f.Up(-w, -w + by, 0, h, q); f.Up(w - by, w, 0, h, q); f.Up(-w + by, w - by, h - by, h, q); } }
    if (Is("building.door.opening")) return f.n;
    const double i = w - by, top = h - by, thin = .04; f.Up(-i, i, low, top, 0); auto Post = [&](double x) { for (double q : { -z / 2, z / 2 }) f.Up(x - thin, x + thin, low, top, q); }; auto Bar = [&](double x0, double x1, double y) { for (double q : { -z / 2, z / 2 }) f.Up(x0, x1, y - thin / 2, y + thin / 2, q); };
    // panels: where each begins and ends, as a part of the door's height and width. The handle has a lock over it on a door that leads out
    auto Panels = [&](std::vector<double> ys, std::vector<double> xs) { for (double q : { -z / 2, z / 2 }) for (size_t r = 0; r < ys.size(); r += 2) for (size_t c = 0; c < xs.size(); c += 2) f.Ring(-i + 2 * i * xs[c], -i + 2 * i * xs[c + 1], top * ys[r], top * ys[r + 1], .025, q); };
    auto Handle = [&](bool lock) { for (int s : { -1, 1 }) { const double from = s * z / 2, to = s * (z / 2 + .06); f.Box(i - .16, i - .05, .93, .98, std::min(from, to), std::max(from, to)); if (lock) f.Up(i - .09, i - .04, 1.07, 1.12, to); } };
    if (Is("building.window")) Bar(-i, i, h / 2);                  // a sash over a sash
    else if (Is("building.window.double")) { Post(0); Bar(-i, i, h / 2); }
    else if (Is("building.window.triple")) { Post(-i / 3); Post(i / 3); Bar(-i, i, h / 2); }
    else if (Is("building.window.slider")) { Post(0); f.Ring(0, i, low, top, thin, z / 2); }
    else if (Is("building.window.casement")) { const int n = std::max(1, (int)std::lround(2 * w / .7)); for (int k = 1; k < n; k++) Post(-i + 2 * i * k / n); }
    else if (Is("building.window.store")) { const int n = std::max(1, (int)std::lround(2 * w / 1.3)); for (int k = 1; k < n; k++) Post(-i + 2 * i * k / n); if (h > 2.4) Bar(-i, i, 2.1); }
    else if (Is("building.door.double")) { Post(0); for (int k : { -1, 1 }) f.Box(k * .14 - .015, k * .14 + .015, .95, 1.15, z, z + .05); }
    else if (Is("building.door.french")) { Post(0); for (int k : { -1, 1 }) { const double a = k < 0 ? -i : thin, b = k < 0 ? -thin : i, m = (a + b) / 2; Bar(a, b, .25); for (double q : { .25, .5, .75 }) Bar(a, b, .25 + (top - .25) * q); for (double q : { -z / 2, z / 2 }) f.Up(m - thin / 2, m + thin / 2, .25, top, q); } }
    else if (Is("building.door.slider")) { Post(0); f.Ring(0, i, low, top, thin * 1.5, z / 2); f.Ring(-i, 0, low, top, thin * 1.5, -z / 2); }
    else if (Is("building.door.glass")) { f.Ring(-i, i, 0, top, thin * 1.5, z / 2); f.Box(i - .2, i - .17, .8, 1.3, z, z + .06); }
    else if (Is("building.door.sidelights")) { const double a = std::max(i - .3, .35); Post(-a); Post(a); f.Box(a - .14, a - .11, .95, 1.1, z, z + .05); }
    else if (Is("building.door.closet")) { Post(0); Post(-i / 2); Post(i / 2); }
    else if (Is("building.door.sliding.inside")) f.Up(w, 2 * w, 0, h - by, 0);      // where it goes when it is open
    else if (!strncmp(t, "building.door.garage", 20) || Is("building.door.rollup")) { const int n = std::max(2, (int)std::lround(h / (Is("building.door.rollup") ? .7 : .53))); for (int k = 1; k < n; k++) Bar(-i, i, top * k / n); }
    else if (Is("building.door.side")) { Panels({ .10, .40 }, { .12, .47, .53, .88 }); const double a = -i + 2 * i * .12, b = -a, lo = top * .47, hi = top * .93; for (double q : { -z / 2, z / 2 }) f.Ring(a, b, lo, hi, thin, q); for (double k : { 1 / 3., 2 / 3. }) { Bar(a, b, lo + (hi - lo) * k); for (double q : { -z / 2, z / 2 }) f.Up(a + (b - a) * k - thin / 2, a + (b - a) * k + thin / 2, lo, hi, q); } Handle(true); }      // nine panes over two panels
    else if (Is("building.door.security")) { for (double q : { -z / 2, z / 2 }) { f.Ring(-i, i, 0, top, .09, q); f.Up(-i + .09, i - .09, top * .45 - .06, top * .45 + .06, q); } const int n = std::max(3, (int)std::lround((2 * i - .18) / .12)); for (int k = 1; k < n; k++) { const double x = -i + .09 + (2 * i - .18) * k / n; f.Up(x - .01, x + .01, .09, top - .09, z / 2); } Handle(true); }      // steel, with bars on the outside
    else if (!window) { if (Is("building.door.inside")) Panels({ .09, .44, .52, .93 }, { .16, .84 }); else Panels({ .10, .29, .35, .62, .68, .93 }, { .14, .46, .54, .86 }); Handle(!Is("building.door.inside")); }      // two panels between rooms, six at the front
    return f.n;
}
}
