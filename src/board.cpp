#include "board.h"
#include "build3d.h"
#include "controls.h"
#include "escape.h"
#include "game/game.h"
#include "host.h"
#include "own/own.h"
#include "plan/raise.h"
#include "stakes.h"
#include "world.h"
#include "paper.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>

namespace board {
using host::pieces; using host::kinds; using host::history; using host::settings; using plan::Dot; using plan::Piece; using plan::Shape; using plan::Spot; using plan::State; using plan::Thing;
static constexpr float PI = 3.14159265f;
enum Tool { SELECT, PLACE, PASTE, MEASURE, SITE };
static bool open_ = false, fresh = false; static unsigned frames = 0;
static Tool tool = SELECT; static std::string chosen, unfolded = "roads";      // the kind to place, and the layer whose list is open
static std::set<uint32_t> picked; static uint32_t from = 0; static std::vector<Dot> clicked; static float turn = 0;
static bool dragging = false, moving = false; static double dx0, dz0; static std::string print, print_text; static std::map<uint32_t, Piece> print_parts;
static char print_name[48] = "", piece_name[48] = "", drawing_name[48] = ""; static uint32_t named = 0; static bool all_drawings = true;
static uint32_t site_ = 0, again = 0, site_named = 0; static char site_name[48] = ""; static bool site_ask = false;      // site_: the one picked in the list. again: the one whose rectangle is drawn anew. site_ask: its name is typed next

static const Thing* Chosen() { return tool == PLACE ? kinds.Find(chosen) : nullptr; }
static void Take(Tool t) { tool = t; from = 0; clicked.clear(); dragging = moving = false; turn = 0; if (t != SITE) again = 0; }
template <class F> static void Edit(F f) { history.Begin(pieces); f(); history.End(pieces); std::erase_if(picked, [](uint32_t id) { return !pieces.Get(id); }); if (!pieces.Get(from)) from = 0; }
static plan::Pen Hand(const Thing& t) { plan::Pen p = host::Pen(); p.set = settings[t.type]; return p; }
static Piece Draft(const Thing& t) { Piece p; p.type = t.type; p.layer = t.layer; p.plan = host::drawing; for (const auto& [k, v] : settings[t.type].keys) p.more.Set(k, v); return p; }
static std::vector<uint32_t> Picked() { return { picked.begin(), picked.end() }; }
static void Take(const std::vector<uint32_t>& ids) { picked = { ids.begin(), ids.end() }; }
bool IsOpen() { return open_; }

// ---- the view
static double cx = 0, cz = 0; static float zoom = 6;               // the middle in metres, and pixels to a metre
struct View {
    ImVec2 a, b;
    ImVec2 To(double x, double z) const { return ImVec2((a.x + b.x) / 2 + (float)((x - cx) * zoom), (a.y + b.y) / 2 + (float)((z - cz) * zoom)); }      // north is up and is -z, east is +x, as on the game's own map
    double X(float px) const { return cx + (px - (a.x + b.x) / 2) / zoom; }
    double Z(float py) const { return cz + (py - (a.y + b.y) / 2) / zoom; }
};
void Show(bool on) {
    if (on && host::map.empty()) return;
    escape::Hold(on); open_ = fresh = on; Take(SELECT); if (on) { cx = host::me[0]; cz = host::me[2]; }
    host::ml->FreeMouse(host::MOD, on);
}
void Back() { const double x = cx, z = cz; Show(true); cx = x; cz = z; }
void Site() { picked.clear(); site_ = site_named = 0; Take(SELECT); if (open_) Show(false); print.clear(); named = 0; }

static ImU32 Rgb(unsigned c, int a = 255) { return IM_COL32(c >> 16 & 255, c >> 8 & 255, c & 255, a); }
static ImU32 Color(const std::string& layer) { return Rgb(kinds.LayerOf(layer).color); }
static ImU32 Paint(const Piece& p) { return Rgb(kinds.Paint(p)); }
static plan::Size Big(const Piece& p) { const Thing* t = kinds.Find(p.type); return t ? plan::Extent(*t, p) : plan::Size{ 1, 1, 1 }; }

// ---- the ground, as a smooth picture with contour lines. Made again only when the view moves, and now and then for what was dug
static constexpr int GW = 150, GH = 112;
static struct { ImU32 col[(GW + 1) * (GH + 1)]; double x = 0, z = 0; float zoom = 0, w = 0, h = 0; unsigned at = 0; struct Seg { float x0, z0, x1, z1; bool fifth; }; std::vector<Seg> lines; double step = 1; } land;
static void Sample(const View& v) {
    const float w = v.b.x - v.a.x, h = v.b.y - v.a.y; if (land.at && land.x == cx && land.z == cz && land.zoom == zoom && land.w == w && land.h == h && frames - land.at < 300) return;
    static const struct { const char* name; int r, g, b; } LOOK[] = { { "sand", 214, 190, 140 }, { "gravel", 166, 162, 152 }, { "clay", 182, 122, 92 }, { "asphalt", 92, 94, 100 }, { "ice", 190, 220, 236 }, { "snow", 240, 244, 248 },
        { "rock", 136, 134, 130 }, { "concrete", 200, 200, 196 }, { "duff", 112, 126, 78 }, { "topsoil", 128, 142, 86 }, { "moraine", 156, 144, 122 }, { "dirt", 170, 130, 92 }, { "gold_ore", 214, 170, 70 }, { "quartz", 226, 222, 226 }, { "wet_concrete", 126, 130, 132 } };
    static ImVec4 by[32]; static uintptr_t of = 0; static float high[(GW + 1) * (GH + 1)]; static int top[(GW + 1) * (GH + 1)]; static bool wet[(GW + 1) * (GH + 1)];
    if (of != host::site || land.at == 0) { of = host::site; for (ImVec4& c : by) c = ImVec4(156, 138, 108, 1); for (const auto& l : LOOK) if (const int m = game::Material(host::site, l.name); m >= 0 && m < 32) by[m] = ImVec4((float)l.r, (float)l.g, (float)l.b, 1); }
    land.x = cx; land.z = cz; land.zoom = zoom; land.w = w; land.h = h; land.at = std::max(frames, 1u); float lo = 1e9f, hi = -1e9f; const float sx = w / GW, sy = h / GH;
    for (int j = 0, n = 0; j <= GH; j++) for (int i = 0; i <= GW; i++, n++) { game::Top t; top[n] = -1; high[n] = NAN; wet[n] = false; if (game::Surface(host::site, v.X(v.a.x + i * sx), v.Z(v.a.y + j * sy), &t)) { top[n] = t.material; high[n] = t.height; wet[n] = t.water; lo = std::min(lo, t.height); hi = std::max(hi, t.height); } }
    for (int j = 0, n = 0; j <= GH; j++) for (int i = 0; i <= GW; i++, n++) {
        if (top[n] < 0) { land.col[n] = IM_COL32(74, 68, 54, 255); continue; }
        const float r = i < GW && top[n + 1] >= 0 ? high[n + 1] - high[n] : 0, d = j < GH && top[n + GW + 1] >= 0 ? high[n + GW + 1] - high[n] : 0, lit = std::clamp(1.06f + (r + d) * zoom / sx * .45f, .6f, 1.3f); const ImVec4 c = wet[n] ? ImVec4(96, 156, 206, 1) : by[top[n] & 31];      // lit from the upper left, as printed maps are
        land.col[n] = IM_COL32((int)std::min(255.f, c.x * lit), (int)std::min(255.f, c.y * lit), (int)std::min(255.f, c.z * lit), 255);
    }
    land.lines.clear(); if (hi <= lo) return;
    land.step = .5; for (double s : { .5, 1., 2., 5., 10., 20., 50. }) { land.step = s; if ((hi - lo) / s <= 16) break; }
    for (int j = 0; j < GH; j++) for (int i = 0; i < GW; i++) {
        const int n = j * (GW + 1) + i; const float q[4] = { high[n], high[n + 1], high[n + GW + 2], high[n + GW + 1] }; if (!(std::isfinite(q[0]) && std::isfinite(q[1]) && std::isfinite(q[2]) && std::isfinite(q[3]))) continue;
        const float a = std::min({ q[0], q[1], q[2], q[3] }), b = std::max({ q[0], q[1], q[2], q[3] }); if ((b - a) / land.step > 4) continue;      // a cliff: the shading shows it
        for (double l = std::ceil(a / land.step) * land.step; l < b; l += land.step) {
            float px[4], py[4]; int c = 0; static const int X[] = { 0, 1, 1, 0 }, Y[] = { 0, 0, 1, 1 };
            for (int e = 0; e < 4; e++) { const float u = q[e], w2 = q[(e + 1) % 4]; if ((u <= l) == (w2 <= l)) continue; const float s = (float)((l - u) / (w2 - u)); px[c] = i + X[e] + (X[(e + 1) % 4] - X[e]) * s; py[c++] = j + Y[e] + (Y[(e + 1) % 4] - Y[e]) * s; }
            for (int k = 0; k + 1 < c && land.lines.size() < 7000; k += 2) land.lines.push_back({ (float)v.X(v.a.x + px[k] * sx), (float)v.Z(v.a.y + py[k] * sy), (float)v.X(v.a.x + px[k + 1] * sx), (float)v.Z(v.a.y + py[k + 1] * sy), std::llround(l / land.step) % 5 == 0 });
        }
    }
}
static void Land(ImDrawList* dl, const View& v) {
    Sample(v); const float sx = (v.b.x - v.a.x) / GW, sy = (v.b.y - v.a.y) / GH; const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
    dl->PrimReserve(GW * GH * 6, (GW + 1) * (GH + 1)); const unsigned base = dl->_VtxCurrentIdx;
    for (int j = 0, n = 0; j <= GH; j++) for (int i = 0; i <= GW; i++, n++) dl->PrimWriteVtx(ImVec2(v.a.x + i * sx, v.a.y + j * sy), uv, land.col[n]);
    for (int j = 0; j < GH; j++) for (int i = 0; i < GW; i++) { const unsigned n = base + (unsigned)(j * (GW + 1) + i); for (unsigned k : { n, n + 1, n + GW + 2, n, n + GW + 2, n + GW + 1 }) dl->PrimWriteIdx((ImDrawIdx)k); }
    for (const auto& l : land.lines) dl->AddLine(v.To(l.x0, l.z0), v.To(l.x1, l.z1), IM_COL32(70, 50, 24, l.fifth ? 120 : 55), l.fifth ? 1.6f : 1);
}

// ---- drawing pieces
static void Box(ImDrawList* dl, const View& v, double w, double l, double x, double z, double yaw, ImU32 c, bool solid, bool thick) {
    const double s = std::sin(yaw), n = std::cos(yaw); static const float W[4] = { -1, 1, 1, -1 }, L[4] = { -1, -1, 1, 1 }; ImVec2 q[4]; w = std::max(w, 5. / zoom); l = std::max(l, 5. / zoom);
    for (int i = 0; i < 4; i++) { const double a = W[i] * w / 2, b = L[i] * l / 2; q[i] = v.To(x + a * n + b * s, z - a * s + b * n); }
    dl->AddConvexPolyFilled(q, 4, paper::Col(c, solid ? .85f : .32f)); dl->AddPolyline(q, 4, c, ImDrawFlags_Closed, thick ? 3.f : 1.5f);
}
static void Band(ImDrawList* dl, const View& v, double w, Dot a, Dot b, ImU32 c, bool solid, bool thick) { Box(dl, v, w, std::hypot(b.x - a.x, b.z - a.z) + .2, (a.x + b.x) / 2, (a.z + b.z) / 2, std::atan2(b.x - a.x, b.z - a.z), c, solid, thick); }
static void Dashes(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 c, float t, float on, float off) {
    const float m = std::hypot(b.x - a.x, b.y - a.y); if (m < 1) return; const int most = 200; const float step = std::max(on + off, m / most);
    for (float s = 0; s < m; s += step) { const float e = std::min(m, s + on); dl->AddLine(ImVec2(a.x + (b.x - a.x) * s / m, a.y + (b.y - a.y) * s / m), ImVec2(a.x + (b.x - a.x) * e / m, a.y + (b.y - a.y) * e / m), c, t); }
}
static void Strand(ImDrawList* dl, const View& v, const Thing& t, Dot a, Dot b, ImU32 c, State s, bool hot) {      // planned: dashes. Built: solid
    const float w = std::max(hot ? 4.f : 2.f, (float)t.w * zoom); dl->AddLine(v.To(a.x, a.z), v.To(b.x, b.z), paper::Col(paper::kPaper, .75f), w + 3); if (s == State::built) dl->AddLine(v.To(a.x, a.z), v.To(b.x, b.z), c, w); else Dashes(dl, v.To(a.x, a.z), v.To(b.x, b.z), c, w, 9, 4);
}
static void Label(ImDrawList* dl, ImVec2 p, const char* t, ImU32 c = paper::kInk) { paper::Font f(paper::fBold, 14); const ImVec2 s = ImGui::CalcTextSize(t); p.x -= s.x / 2; dl->AddRectFilled(ImVec2(p.x - 3, p.y - 1), ImVec2(p.x + s.x + 3, p.y + s.y + 1), paper::Col(paper::kPaper, .85f)); dl->AddText(p, c, t); }

static std::vector<plan::Warning> warnings; static std::vector<host::Line> materials; static unsigned worked = 0, worked_at = 0; static std::string worked_for;
static void Work() {
    const std::string of = all_drawings ? "" : host::drawing; if (!fresh && worked == pieces.Changes() && worked_for == of && frames - worked_at < 600) return;
    worked = pieces.Changes(); worked_at = frames; worked_for = of; warnings = host::Warnings(); materials = host::Materials(of);
}

static bool Takes(const Thing& line, const Piece& p) { return p.ends.empty() && p.type != plan::POINT && p.type != plan::SITE && p.id != from && line.join(pieces.Get(from), p, nullptr); }
static uint32_t Under(const View& v, ImVec2 m, const Thing* line) {      // the piece at the mouse: what stands before what lies. line: only what this one may go to
    const double x = v.X(m.x), z = v.Z(m.y); uint32_t at = 0; double best = 1e9;
    for (const auto& [id, p] : pieces.All()) {
        const Thing* t = host::KindOf(p); if (!t || !host::Shown(p) || (line && !Takes(*line, p))) continue; double d;
        if (p.ends.size() == 2) {
            const Piece *a = pieces.Get(p.ends[0]), *b = pieces.Get(p.ends[1]); if (!a || !b) continue;
            const double ux = b->at[0] - a->at[0], uz = b->at[2] - a->at[2], q = std::clamp(((x - a->at[0]) * ux + (z - a->at[2]) * uz) / std::max(1e-6, ux * ux + uz * uz), 0., 1.), off = std::hypot(x - a->at[0] - ux * q, z - a->at[2] - uz * q) * zoom, wide = t->shape == Shape::road ? plan::Wide(*t, p) / 2 * zoom : 6;
            if (off > std::max(6., wide)) continue; d = (t->shape == Shape::road ? 2000 : t->upright ? 100 : 1000) + off;
        } else if (line) { d = std::hypot(p.at[0] - x, p.at[2] - z) * zoom; if (d > 16) continue; }
        else if (plan::Covers(*t, p, x, z, 5 / zoom)) d = std::hypot(p.at[0] - x, p.at[2] - z) + (t->on_top ? 5000 : t->spread ? 3000 : t->h <= .2 ? 500 : 0); else continue;      // what stands on a pad comes before the pad
        if (d < best) { best = d; at = id; }
    }
    return at;
}

// What lies on the walls would hide the rooms: only its edges and its ridge
static void Outline(ImDrawList* dl, const View& v, const Thing& t, const Piece& p, ImU32 c, bool hot) {
    if (t.faces) { for (const plan::Edge& e : plan::Shape3(p, pieces, kinds).edges) Dashes(dl, v.To(e.a.x, e.a.z), v.To(e.b.x, e.b.z), c, hot ? 3.f : 1.8f, 12, 5); return; }
    const plan::Size z = plan::Extent(t, p); const double s = std::sin(p.yaw), n = std::cos(p.yaw); ImVec2 q[4]; static const float W[4] = { -1, 1, 1, -1 }, L[4] = { -1, -1, 1, 1 }; for (int i = 0; i < 4; i++) { const double a = W[i] * z.w / 2, b = L[i] * z.l / 2; q[i] = v.To(p.at[0] + a * n + b * s, p.at[2] - a * s + b * n); } for (int i = 0; i < 4; i++) Dashes(dl, q[i], q[(i + 1) % 4], c, hot ? 3.f : 1.8f, 12, 5);
}
static void Pieces(ImDrawList* dl, const View& v, uint32_t at) {
    const double x0 = v.X(v.a.x), x1 = v.X(v.b.x), z0 = v.Z(v.a.y), z1 = v.Z(v.b.y);
    for (int pass = 0; pass < 5; pass++) for (const auto& [id, p] : pieces.All()) {      // roads, then what lies flat, then lines, then the rest, then what lies over it all
        const Thing* t = host::KindOf(p); if (!t || !host::Shown(p)) continue;
        const plan::Size e = plan::Extent(*t, p); if (pass != (t->on_top ? 4 : t->shape == Shape::road ? 0 : t->upright ? 2 : Shape::thing == t->shape && t->spread ? 1 : t->shape == Shape::line ? 2 : t->h <= .2 ? 1 : 3)) continue;
        const ImU32 c = p.state == State::damaged ? paper::kRed : Paint(p); const bool hot = id == at || picked.count(id) || id == from;
        if (p.ends.size() == 2) {
            const Piece *a = pieces.Get(p.ends[0]), *b = pieces.Get(p.ends[1]); if (!a || !b || std::max(a->at[0], b->at[0]) < x0 - 10 || std::min(a->at[0], b->at[0]) > x1 + 10 || std::max(a->at[2], b->at[2]) < z0 - 10 || std::min(a->at[2], b->at[2]) > z1 + 10) continue;
            const Dot u{ a->at[0], a->at[2] }, w{ b->at[0], b->at[2] };
            if (t->shape == Shape::road) Band(dl, v, plan::Wide(*t, p), u, w, c, p.state == State::built, hot); else if (t->upright) Band(dl, v, e.w, u, w, c, true, hot); else Strand(dl, v, *t, u, w, c, p.state, hot);
        } else {
            const double r = (e.w + e.l) / 2 + 5; if (p.at[0] < x0 - r || p.at[0] > x1 + r || p.at[2] < z0 - r || p.at[2] > z1 + r) continue;
            if (t->on_top) Outline(dl, v, *t, p, c, hot); else Box(dl, v, e.w, e.l, p.at[0], p.at[2], p.yaw, c, p.state == State::built, hot);
            if (const std::string n = p.more.Text("name"); !n.empty() && zoom > .6f) Label(dl, ImVec2(v.To(p.at[0], p.at[2]).x, v.To(0, p.at[2] + e.l / 2).y + 6), n.c_str());
        }
    }
}

// Sheets: what a customer wants, in blue under the player's own. What to keep off is red
static void Sheets(ImDrawList* dl, const View& v) {
    for (const auto& [id, s] : host::sheets) if (!host::hidden_sheets.count(id)) for (const plan::Marked& m : s.marks) {
        const ImU32 c = m.kind == plan::Mark::keep_out ? paper::kRed : IM_COL32(24, 96, 200, 255); std::vector<ImVec2> q; for (const plan::Point& p : m.points) q.push_back(v.To(p.x, p.z));
        if (m.kind == plan::Mark::spot) { const float r = 7 * paper::S(); dl->AddQuadFilled(ImVec2(q[0].x, q[0].y - r), ImVec2(q[0].x + r, q[0].y), ImVec2(q[0].x, q[0].y + r), ImVec2(q[0].x - r, q[0].y), c); dl->AddQuad(ImVec2(q[0].x, q[0].y - r), ImVec2(q[0].x + r, q[0].y), ImVec2(q[0].x, q[0].y + r), ImVec2(q[0].x - r, q[0].y), IM_COL32_WHITE, 1.5f); if (!m.name.empty()) Label(dl, ImVec2(q[0].x, q[0].y + r + 3), m.name.c_str(), c); continue; }
        if (m.kind == plan::Mark::strip) {
            dl->AddPolyline(q.data(), (int)q.size(), paper::Col(c, .28f), 0, std::max(3.f, (float)m.wide * zoom)); if (const float half = (float)m.wide * zoom / 2; half > 3) for (int edge : { -1, 1 }) {      // its edges, or it is lost over water
                std::vector<ImVec2> e; for (size_t i = 0; i < q.size(); i++) { const ImVec2 a = q[i ? i - 1 : 0], b = q[std::min(i + 1, q.size() - 1)]; const float l = std::max(.01f, std::hypot(b.x - a.x, b.y - a.y)); e.push_back(ImVec2(q[i].x - (b.y - a.y) / l * half * (float)edge, q[i].y + (b.x - a.x) / l * half * (float)edge)); }
                dl->AddPolyline(e.data(), (int)e.size(), c, 0, 2.f);
            }
            dl->AddPolyline(q.data(), (int)q.size(), c, 0, 1.6f); const size_t k = q.size() / 2; if (!m.name.empty()) Label(dl, ImVec2(q[k].x, q[k].y + std::max(6.f, (float)m.wide * zoom / 2 + 4)), m.name.c_str(), c); continue;
        }
        if (m.kind == plan::Mark::keep_out) dl->AddConcavePolyFilled(q.data(), (int)q.size(), paper::Col(c, .16f)); ImVec2 top = q[0];
        for (size_t i = 0; i < q.size(); i++) { Dashes(dl, q[i], q[(i + 1) % q.size()], c, 2.f, 10, 5); if (q[i].y < top.y) top = q[i]; }
        if (!m.name.empty()) { ImVec2 a = q[0], b = q[0]; for (const ImVec2& p : q) { a.x = std::min(a.x, p.x); b.x = std::max(b.x, p.x); a.y = std::min(a.y, p.y); } Label(dl, ImVec2((a.x + b.x) / 2, a.y + 4), m.name.c_str(), c); }
    }
}

// Sites: a dashed rectangle with its name, which can be clicked. Returns the one whose name is at the mouse
constexpr ImU32 ORANGE = IM_COL32(196, 84, 16, 255);
static uint32_t Sites(ImDrawList* dl, const View& v, ImVec2 m) {
    uint32_t at = 0; for (const plan::Plot& s : plan::Plots(pieces)) {
        const ImVec2 a = v.To(s.x0, s.z0), b = v.To(s.x1, s.z1); if (b.x < v.a.x || a.x > v.b.x || b.y < v.a.y || a.y > v.b.y) continue; const float w = s.id == site_ ? 3.5f : 2.f;
        if (s.id == site_) dl->AddRectFilled(a, b, paper::Col(ORANGE, .12f)); Dashes(dl, a, ImVec2(b.x, a.y), ORANGE, w, 14, 6); Dashes(dl, ImVec2(b.x, a.y), b, ORANGE, w, 14, 6); Dashes(dl, b, ImVec2(a.x, b.y), ORANGE, w, 14, 6); Dashes(dl, ImVec2(a.x, b.y), a, ORANGE, w, 14, 6);
        paper::Font f(paper::fBold, 15); const ImVec2 z = ImGui::CalcTextSize(s.name.c_str()), p(std::clamp(a.x, v.a.x, std::max(v.a.x, v.b.x - z.x - 10)), std::clamp(a.y - z.y - 4, v.a.y, v.b.y)), q(p.x + z.x + 10, p.y + z.y + 4);
        dl->AddRectFilled(p, q, ORANGE); dl->AddText(ImVec2(p.x + 5, p.y + 2), paper::kPaper, s.name.c_str()); if (m.x >= p.x && m.x < q.x && m.y >= p.y && m.y < q.y) at = s.id;
    }
    return at;
}

static void Lift(double up) {
    static std::set<uint32_t> what; static unsigned when = 0, change = 0; const bool on = what == picked && change == pieces.Changes() && frames - when < 120; const size_t had = history.Undos();
    Edit([&] { plan::Pen p = host::Pen(); plan::Sink(p, Picked(), up); }); if (on && history.Undos() > had) history.Merge();      // one undo for all of it
    what = picked; when = frames; change = pieces.Changes();
}
// How the selected pieces lie to the ground, in words. "" when it says nothing, as for a line that goes from one thing to another
static std::string Level() {
    double lo = 1e9, hi = -1e9; int roads = 0, things = 0; char s[80];
    for (uint32_t id : picked) if (const Piece* p = pieces.Get(id)) if (const Thing* t = host::KindOf(*p)) {
        if (p->ends.empty() && plan::Flat(*t)) { roads++; for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) { const double a = i * t->w / 2, b = j * t->l / 2, c = std::cos(p->yaw), n = std::sin(p->yaw), y = p->at[1] - host::ground(p->at[0] + a * c + b * n, p->at[2] - a * n + b * c); if (std::isfinite(y)) { lo = std::min(lo, y); hi = std::max(hi, y); } } continue; }
        if (p->ends.empty()) { const double y = p->at[1] - plan::Foot(*t, { p->at[0], p->at[2], p->yaw }, pieces, kinds, host::ground, id); lo = std::min(lo, y); hi = std::max(hi, y); things++; continue; }
        const Piece *a = pieces.Get(p->ends[0]), *b = pieces.Get(p->ends[1]); if (!a || !b || t->join) continue;
        (t->shape == Shape::road ? roads : things)++; const double ya = a->at[1], yb = b->at[1];
        for (double q : { 0., .25, .5, .75, 1. }) if (const double y = ya + (yb - ya) * q - host::ground(a->at[0] + (b->at[0] - a->at[0]) * q, a->at[2] + (b->at[2] - a->at[2]) * q); std::isfinite(y)) { lo = std::min(lo, y); hi = std::max(hi, y); }
    }
    if (hi < lo || (roads > 0) == (things > 0)) return "";
    if (roads) { if (hi < .05 && lo > -.05) return "level with it"; if (lo > -.05) snprintf(s, sizeof s, "fill up to %.1f m", hi); else if (hi < .05) snprintf(s, sizeof s, "dig up to %.1f m", -lo); else snprintf(s, sizeof s, "fill %.1f, dig %.1f m", hi, -lo); return s; }
    if (std::max(std::fabs(hi), std::fabs(lo)) < .05) return "on it"; const double y = std::fabs(hi) > std::fabs(lo) ? hi : lo; snprintf(s, sizeof s, "%.1f m %s it", std::fabs(y), y > 0 ? "above" : "below"); return s;
}

// ---- the map and what the mouse does on it
static void Finish(const Thing& k) {                               // the line or road one was clicking along
    if (clicked.size() > 1) {
        const plan::Course c = plan::Way(k, Draft(k), clicked, pieces, kinds, host::ground, std::max(1., 14. / zoom));
        if (c.off) host::ml->Toast("Part of that is off the map"); else if (c.p.size() > 1) Edit([&] { plan::Pen p = Hand(k); plan::Lay(p, k, c); }); else if (!c.say.empty()) host::ml->Toast(c.say.c_str());
    }
    clicked.clear();
}
static void Map(ImVec2 size) {
    View v; v.a = ImGui::GetCursorScreenPos(); v.b = ImVec2(v.a.x + size.x, v.a.y + size.y); ImGuiIO& io = ImGui::GetIO(); ImDrawList* dl = ImGui::GetWindowDrawList(); const float k = paper::S();
    ImGui::InvisibleButton("##map", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle); const bool over = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    if (over && io.MouseWheel != 0 && io.KeyCtrl) { if (!picked.empty()) Lift(io.MouseWheel > 0 ? .1 : -.1); }      // the wheel, as every other mod hears the keys too
    else if (over && io.MouseWheel != 0) { const double x = v.X(io.MousePos.x), z = v.Z(io.MousePos.y); zoom = std::clamp(zoom * std::pow(1.2f, io.MouseWheel), .12f, 80.f); cx += x - v.X(io.MousePos.x); cz += z - v.Z(io.MousePos.y); }
    if (held && (ImGui::IsMouseDragging(ImGuiMouseButton_Right, 4) || ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0))) { cx -= io.MouseDelta.x / zoom; cz -= io.MouseDelta.y / zoom; }
    if (double lo[2], hi[2]; game::Edges(host::site, lo, hi)) {      // the map stays in its window: a small one in the middle, a big one not past its edge
        zoom = std::max(zoom, .9f * (float)std::min(size.x / (hi[0] - lo[0]), size.y / (hi[1] - lo[1]))); const double past = 30 / zoom;
        auto Stay = [&](double& c, double a, double b, double half) { c = b - a + 2 * past <= 2 * half ? (a + b) / 2 : std::clamp(c, a - past + half, b + past - half); }; Stay(cx, lo[0], hi[0], size.x / 2 / zoom); Stay(cz, lo[1], hi[1], size.y / 2 / zoom);
    }
    dl->PushClipRect(v.a, v.b, true); Land(dl, v);
    double grid = 1; for (double g : { 1., 5., 10., 50., 100., 500., 1000. }) { grid = g; if (g * zoom >= 14) break; }
    for (double x = std::floor(v.X(v.a.x) / grid) * grid; x < v.X(v.b.x); x += grid) dl->AddLine(v.To(x, v.Z(v.a.y)), v.To(x, v.Z(v.b.y)), IM_COL32(30, 30, 30, 22));
    for (double z = std::floor(v.Z(v.a.y) / grid) * grid; z < v.Z(v.b.y); z += grid) dl->AddLine(v.To(v.X(v.a.x), z), v.To(v.X(v.b.x), z), IM_COL32(30, 30, 30, 22));

    const Thing* t = Chosen(); const double mx = v.X(io.MousePos.x), mz = v.Z(io.MousePos.y), join = std::max(1., 14. / zoom); const bool strings = t && t->shape == Shape::line && t->join, along = t && t->shape != Shape::thing && !strings;
    const uint32_t at = !over || (t && !strings) || tool == PASTE || tool == MEASURE || tool == SITE ? 0 : Under(v, io.MousePos, strings ? t : nullptr);
    if (!picked.empty()) site_ = 0;
    Sheets(dl, v); Pieces(dl, v, at); const uint32_t label = Sites(dl, v, over && tool == SELECT ? io.MousePos : ImVec2(-1, -1));
    if (zoom > 1.5f) for (size_t i = 0; i < game::Machines(host::site); i++) if (double p[3]; game::Where(host::site, i, p)) dl->AddCircle(v.To(p[0], p[2]), 4, IM_COL32(20, 20, 20, 130), 8, 1.5f);
    { float yaw = 0; const bool walks = game::Look(host::site, &yaw); const ImVec2 o = v.To(host::me[0], host::me[2]); const float way = -yaw - PI; auto q = [&](float a, float r) { return ImVec2(o.x + std::sin(way + a) * r * k, o.y + std::cos(way + a) * r * k); }; dl->AddCircleFilled(o, 6 * k, IM_COL32(255, 255, 255, 220)); if (walks) dl->AddTriangleFilled(q(0, 13), q(2.4f, 8), q(-2.4f, 8), paper::kRed); dl->AddCircleFilled(o, 4 * k, paper::kRed); }

    const bool down = over && ImGui::IsMouseClicked(ImGuiMouseButton_Left), up = ImGui::IsMouseReleased(ImGuiMouseButton_Left), typing = io.WantTextInput;
    const bool right = over && ImGui::IsMouseReleased(ImGuiMouseButton_Right) && io.MouseDragMaxDistanceSqr[ImGuiMouseButton_Right] < 16;      // a click, not the end of moving the map
    auto Key = [&](ImGuiKey key, bool ctrl = false) { return over && !typing && io.KeyCtrl == ctrl && ImGui::IsKeyPressed(key, false); };      // only with the mouse on the map, so a name typed beside its box turns nothing
    if (down) { dragging = true; dx0 = mx; dz0 = mz; }
    char tip[200] = "";
    if (Key(ImGuiKey_Z, true) || Key(ImGuiKey_Y, true)) { if (ImGui::IsKeyPressed(ImGuiKey_Z, false)) history.Undo(pieces); else history.Redo(pieces); std::erase_if(picked, [](uint32_t id) { return !pieces.Get(id); }); if (!pieces.Get(from)) from = 0; }
    const float way = io.KeyShift ? -1.f : 1.f;

    if (along) {                                                   // click along its way
        std::vector<Dot> q = clicked; if (over && (q.empty() || std::hypot(q.back().x - mx, q.back().z - mz) > .5)) q.push_back({ mx, mz });
        const plan::Course c = plan::Way(*t, Draft(*t), q, pieces, kinds, host::ground, join); const double wide = plan::Wide(*t, Draft(*t)); const ImU32 col = Color(t->layer);
        for (size_t i = 0; i + 1 < c.p.size(); i++) {
            const plan::Along &a = c.p[i], &b = c.p[i + 1]; const double d = (a.y + b.y - a.ground - b.ground) / 2;
            if (t->shape == Shape::road) Band(dl, v, wide, { a.x, a.z }, { b.x, b.z }, std::fabs(d) < .5 ? col : d > 0 ? IM_COL32(30, 90, 220, 255) : IM_COL32(205, 50, 30, 255), false, true); else Strand(dl, v, *t, { a.x, a.z }, { b.x, b.z }, col, State::planned, true);
        }
        for (const Dot& p : clicked) dl->AddCircleFilled(v.To(p.x, p.z), 4, paper::kInk);
        if (c.p.size() > 1) { if (c.first || c.first_line) dl->AddCircle(v.To(c.p.front().x, c.p.front().z), 9, paper::kRed, 0, 2.5f); if (c.last || c.last_line) dl->AddCircle(v.To(c.p.back().x, c.p.back().z), 9, paper::kRed, 0, 2.5f); }
        if (c.off) snprintf(tip, sizeof tip, "That is off the map");
        else if (clicked.empty()) snprintf(tip, sizeof tip, "Click where it starts, then along its way");
        else if (!c.say.empty()) snprintf(tip, sizeof tip, "%s. Right click to finish", c.say.c_str()); else snprintf(tip, sizeof tip, "%.0f m. Right click to finish", c.length);
        if (down && std::isfinite(host::ground(mx, mz)) && (clicked.empty() || std::hypot(clicked.back().x - mx, clicked.back().z - mz) > .5)) clicked.push_back({ mx, mz });
        if (Key(ImGuiKey_Backspace) && !clicked.empty()) clicked.pop_back();
        if (right) { if (clicked.size() > 1) Finish(*t); else if (clicked.empty()) Take(SELECT); else clicked.clear(); }
    } else if (strings) {                                          // click one end, then the next, and on from there
        if (const Piece* f = pieces.Get(from)) {
            std::string why; bool no = false; const Piece* o = at ? nullptr : pieces.Get(Under(v, io.MousePos, nullptr)); if (o && o->ends.empty() && o->id != from) no = !t->join(f, *o, &why);      // it may not go there: say why
            dl->AddLine(v.To(f->at[0], f->at[2]), io.MousePos, no ? paper::kRed : Color(t->layer), 2); std::string s; if (at && t->facts) { Piece d = Draft(*t); d.ends = { from, at }; for (const plan::Fact& a : t->facts(d)) s += a.title + " " + a.text + ". "; }
            if (no && !why.empty()) snprintf(tip, sizeof tip, "%s", why.c_str()); else snprintf(tip, sizeof tip, "%.0f m. %sClick the next one. Right click to finish", std::hypot(f->at[0] - mx, f->at[2] - mz), s.c_str());
        }
        else snprintf(tip, sizeof tip, "Click the one it starts at");
        for (const auto& [id, p] : pieces.All()) if (p.ends.empty() && host::Shown(p) && Takes(*t, p)) dl->AddCircle(v.To(p.at[0], p.at[2]), id == at ? 11.f : 8.f, id == at ? paper::kRed : paper::kInk, 0, id == at ? 2.5f : 1.5f);      // all it can go to
        if (down && at) { if (from && from != at) { std::string why; const uint32_t a = from; bool ok = false; Edit([&] { plan::Pen p = Hand(*t); ok = plan::String(p, *t, a, at, &why) != 0; }); if (!ok && !why.empty()) host::ml->Toast(why.c_str()); if (ok || why.empty()) from = at; } else from = at; }
        if (right) { if (from) from = 0; else Take(SELECT); }
    } else if (t && t->spread) {                                   // from corner to corner
        if (Key(ImGuiKey_R)) turn = std::remainder(turn + way * PI / 12, 2 * PI);
        const double ax = dragging ? dx0 : mx, az = dragging ? dz0 : mz; auto Q = [](double q) { return std::round(q * 4) / 4; }; const bool went = dragging && std::hypot(mx - dx0, mz - dz0) > .5; plan::Pen p = Hand(*t); Piece d = plan::Draft(p, *t); std::string why; bool fine = true;
        if (went) { const plan::Area a = plan::Between(*t, { Q(ax), 0, Q(az) }, { Q(mx), 0, Q(mz) }, turn); d.more.Set("width", a.w).Set("length", a.l); d.at[0] = a.at.x; d.at[2] = a.at.z; } else { d.at[0] = Q(mx); d.at[2] = Q(mz); }
        d.yaw = turn; const plan::Size e = plan::Extent(*t, d); fine = plan::Settle(*t, &d, pieces, kinds, &why); if (over) Box(dl, v, e.w, e.l, d.at[0], d.at[2], turn, fine ? Rgb(kinds.Paint(d)) : paper::kRed, false, true);
        if (!fine) snprintf(tip, sizeof tip, "%s", why.c_str()); else snprintf(tip, sizeof tip, "%.2f x %.2f m. %s", e.w, e.l, went ? "Let go to put it down" : "Click for this size, or drag from corner to corner");
        if (up && dragging && over) { Edit([&] { plan::Pen q = Hand(*t); q.set.Set("width", e.w); q.set.Set("length", e.l); plan::Stand(q, *t, { d.at[0], d.at[2], turn }, &why); }); if (!why.empty()) host::ml->Toast(why.c_str()); }
        if (right) { if (dragging) dragging = false; else Take(SELECT); }
    } else if (t && (t->opening || t->on_wall)) {                  // into or on the nearest wall
        plan::Pen p = Hand(*t); Piece d = plan::Draft(p, *t); d.at[0] = mx; d.at[2] = mz; d.yaw = turn; std::string why; if (Key(ImGuiKey_R)) turn = std::remainder(turn + PI, 2 * PI); const bool fine = plan::Settle(*t, &d, pieces, kinds, &why); const plan::Size e = Big(d);
        if (over) Box(dl, v, e.w, std::max(e.l, .15), d.at[0], d.at[2], d.yaw, fine ? Rgb(kinds.Paint(d)) : paper::kRed, fine, true); snprintf(tip, sizeof tip, "%s", fine ? "Click to put it in this wall" : why.c_str());
        if (up && dragging && over) { Edit([&] { plan::Pen q = Hand(*t); plan::Stand(q, *t, { mx, mz, turn }, &why); }); if (!why.empty()) host::ml->Toast(why.c_str()); }
        if (right) Take(SELECT);
    } else if (t) {                                                // something that stands
        if (Key(ImGuiKey_R)) turn = std::remainder(turn + way * (t->free ? PI / 12 : PI / 2), 2 * PI);
        const double near_ = std::max(.6, 14. / zoom); const std::vector<Spot> run = !dragging ? std::vector<Spot>{ plan::Snap(*t, mx, mz, turn, pieces, near_) } : plan::Flat(*t) ? plan::Fill(*t, { dx0, dz0 }, { mx, mz }, pieces, near_) : plan::Row(*t, { dx0, dz0 }, { mx, mz }, turn, pieces, near_);
        const plan::Size e = Big(Draft(*t)); if (over) for (const Spot& s : run) Box(dl, v, e.w, e.l, s.x, s.z, s.yaw, Color(t->layer), false, run.size() < 30);
        if (run.size() > 1) snprintf(tip, sizeof tip, "%d of them, %.0f m", (int)run.size(), std::hypot(mx - dx0, mz - dz0)); else snprintf(tip, sizeof tip, plan::Flat(*t) ? "Click for one, drag for a bigger area" : "Click for one, drag for a row, R turns it");
        if (up && dragging && over) {
            const bool off = std::any_of(run.begin(), run.end(), [](const Spot& s) { return !std::isfinite(host::ground(s.x, s.z)); }); std::string why;
            if (off) host::ml->Toast("Part of that is off the map"); else Edit([&] { plan::Pen p = Hand(*t); if (plan::Flat(*t)) plan::StandPad(p, *t, run, &why); else plan::StandRow(p, *t, run, &why); }); if (!why.empty()) host::ml->Toast(why.c_str());
        }
        if (right) { if (dragging) dragging = false; else Take(SELECT); }
    } else if (tool == PASTE) {
        bool loose = true; for (const auto& [id, p] : print_parts) if (const Thing* o = kinds.Find(p.type); o && p.ends.empty()) loose &= o->free;
        if (Key(ImGuiKey_R)) turn = std::remainder(turn + way * (loose ? PI / 12 : PI / 2), 2 * PI);
        const double x = std::round(mx * 4) / 4, z = std::round(mz * 4) / 4, s = std::sin(turn), c = std::cos(turn); auto Spot_ = [&](const Piece& p) { return Dot{ x + p.at[0] * c + p.at[2] * s, z - p.at[0] * s + p.at[2] * c }; };
        if (over) for (const auto& [id, p] : print_parts) if (const Thing* o = kinds.Find(p.type)) {
            if (p.ends.size() == 2) { const Dot a = Spot_(print_parts[p.ends[0]]), b = Spot_(print_parts[p.ends[1]]); if (o->shape == Shape::road) Band(dl, v, plan::Wide(*o, p), a, b, Color(p.layer), false, false); else Strand(dl, v, *o, a, b, Color(p.layer), State::planned, true); }
            else { const Dot a = Spot_(p); const plan::Size e = Big(p); Box(dl, v, e.w, e.l, a.x, a.z, p.yaw + turn, Color(p.layer), false, true); }
        }
        snprintf(tip, sizeof tip, "Click to put it down, R turns it, right click when done");
        if (down) { std::string why; const double y = host::ground(x, z); if (!std::isfinite(y)) why = "That is off the map"; else { std::vector<uint32_t> ids; Edit([&] { if (pieces.Paste(print_text, x, NAN, z, turn, host::drawing, &ids, &why)) { plan::Pen p = host::Pen(); ids = plan::Rest(p, ids); } }); picked = { ids.begin(), ids.end() }; } if (!why.empty()) host::ml->Toast(why.c_str()); }
        if (right) Take(SELECT);
    } else if (tool == MEASURE) {
        static Dot a{}, b{}; static uintptr_t of = 0; if (dragging) { a = { dx0, dz0 }; b = { mx, mz }; of = std::hypot(mx - dx0, mz - dz0) * zoom > 4 ? host::site : 0; }      // it stays until the next one
        if (of != host::site) snprintf(tip, sizeof tip, "Drag from one place to another");
        else {
            const ImVec2 p = v.To(a.x, a.z), q = v.To(b.x, b.z); const double ya = host::ground(a.x, a.z), yb = host::ground(b.x, b.z), m = std::hypot(b.x - a.x, b.z - a.z); char s[96];
            if (std::isfinite(ya + yb)) snprintf(s, sizeof s, "%.1f m, %.1f m %s, %.1f%%", m, std::fabs(yb - ya), yb >= ya ? "up" : "down", m > .1 ? std::fabs(yb - ya) / m * 100 : 0); else snprintf(s, sizeof s, "%.1f m", m);
            dl->AddLine(p, q, paper::kInk, 2.5f); dl->AddCircleFilled(p, 4, paper::kInk); dl->AddCircleFilled(q, 4, paper::kInk); Label(dl, ImVec2((p.x + q.x) / 2, (p.y + q.y) / 2 + 8 * k), s);
        }
        if (right) Take(SELECT);
    } else if (tool == SITE) {
        auto Q = [](double q) { return std::round(q * 4) / 4; }; plan::Plot s; s.id = again; s.x0 = Q(std::min(dx0, mx)); s.x1 = Q(std::max(dx0, mx)); s.z0 = Q(std::min(dz0, mz)); s.z1 = Q(std::max(dz0, mz));
        if (double lo[2], hi[2]; game::Edges(host::site, lo, hi)) { s.x0 = std::clamp(s.x0, lo[0], hi[0]); s.x1 = std::clamp(s.x1, lo[0], hi[0]); s.z0 = std::clamp(s.z0, lo[1], hi[1]); s.z1 = std::clamp(s.z1, lo[1], hi[1]); }
        if (!dragging) snprintf(tip, sizeof tip, "Drag from corner to corner"); else { snprintf(tip, sizeof tip, "%.1f x %.1f m", s.W(), s.L()); dl->AddRectFilled(v.To(s.x0, s.z0), v.To(s.x1, s.z1), paper::Col(ORANGE, .15f)); dl->AddRect(v.To(s.x0, s.z0), v.To(s.x1, s.z1), ORANGE, 0, 0, 3.f); }
        if (up && dragging) { std::string why; uint32_t id = 0; const bool fresh_ = !again; Edit([&] { id = plan::SetPlot(pieces, s, &why); }); if (!id) host::ml->Toast(why.c_str()); else { picked.clear(); site_ = id; site_named = 0; site_ask = fresh_; Take(SELECT); } }
        if (right) { if (dragging) dragging = false; else Take(SELECT); }
    } else if (label && down) { site_ = label; picked.clear(); dragging = false;
    } else {                                                       // selecting, and moving what is selected
        if (down && at && pieces.Get(at)->ends.size() == 2 && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) { const plan::Pen p = host::Pen(); if (!io.KeyShift) picked.clear(); for (uint32_t id : plan::Run(p, at)) picked.insert(id); dragging = moving = false; }
        else if (down) { moving = false; if (at) { if (!picked.count(at)) { if (!io.KeyShift) picked.clear(); picked.insert(at); } else if (io.KeyShift) { picked.erase(at); dragging = false; } moving = dragging; } }
        if (dragging) {
            const double gx = std::round((mx - dx0) * 4) / 4, gz = std::round((mz - dz0) * 4) / 4; const ImVec2 o = v.To(dx0, dz0); const bool went = std::hypot(io.MousePos.x - o.x, io.MousePos.y - o.y) > 4;
            if (moving) {
                if (went) { snprintf(tip, sizeof tip, "Move %.1f m", std::hypot(gx, gz)); for (uint32_t id : picked) if (const Piece* p = pieces.Get(id)) if (const Thing* o2 = host::KindOf(*p)) { if (p->ends.empty()) Box(dl, v, Big(*p).w, Big(*p).l, p->at[0] + gx, p->at[2] + gz, p->yaw, Color(p->layer), false, true); else if (const Piece *a = pieces.Get(p->ends[0]), *b = pieces.Get(p->ends[1]); a && b) dl->AddLine(v.To(a->at[0] + gx, a->at[2] + gz), v.To(b->at[0] + gx, b->at[2] + gz), Color(p->layer), 2); } }
                if (up && went && (gx != 0 || gz != 0)) Edit([&] { plan::Pen p = host::Pen(); Take(plan::Shift(p, Picked(), gx, gz, 0)); });
                else if (up && !went && !io.KeyShift && at) picked = { at };
            } else {
                dl->AddRectFilled(o, io.MousePos, paper::Col(paper::kInk, .08f)); dl->AddRect(o, io.MousePos, paper::kInk, 0, 0, 1.5f);
                if (up) {
                    if (!io.KeyShift) picked.clear();
                    if (went) { std::set<uint32_t> in; const double x0 = std::min(dx0, mx), x1 = std::max(dx0, mx), z0 = std::min(dz0, mz), z1 = std::max(dz0, mz); for (const auto& [id, p] : pieces.All()) if (p.ends.empty() && host::Shown(p) && p.at[0] >= x0 && p.at[0] <= x1 && p.at[2] >= z0 && p.at[2] <= z1) in.insert(id); for (const auto& [id, p] : pieces.All()) if (host::Shown(p) && host::KindOf(p) && (p.ends.empty() ? in.count(id) != 0 : in.count(p.ends[0]) && in.count(p.ends[1]))) picked.insert(id); }
                }
            }
        }
        if (right) { picked.clear(); site_ = 0; }
        if (!picked.empty() && Key(ImGuiKey_R)) Edit([&] { plan::Pen p = host::Pen(); Take(plan::Shift(p, Picked(), 0, 0, way * plan::TurnStep(p, Picked()))); });
        if (Key(ImGuiKey_A, true)) { picked.clear(); for (const auto& [id, p] : pieces.All()) if (host::Shown(p) && host::KindOf(p)) picked.insert(id); }
    }
    if (Key(ImGuiKey_Delete)) { if (!picked.empty()) Edit([] { plan::Pen p = host::Pen(); plan::Clear(p, Picked()); }); else if (site_ && tool == SELECT) Edit([] { pieces.Remove(site_); }); }
    if (!picked.empty() && Key(ImGuiKey_C, true)) { const Dot m = plan::Middle(pieces, Picked()); print_text = plan::Print(host::Pen(), Picked(), m.x, m.z); std::string why; if (plan::Pieces::Read(print_text, &print_parts, &why)) { Take(PASTE); print = ""; } }
    if (up) dragging = moving = false;

    if (at && !*tip) if (const Piece* p = pieces.Get(at)) if (const Thing* a = host::KindOf(*p)) { const std::string n = p->more.Text("name"); if (p->ends.empty()) snprintf(tip, sizeof tip, "%s%s%s, %s", n.c_str(), n.empty() ? "" : ": ", a->title.c_str(), plan::Word(p->state)); else snprintf(tip, sizeof tip, "%s, %.0f m, %s", a->title.c_str(), plan::Length(*p, pieces), plan::Word(p->state)); }
    for (const plan::Warning& w : warnings) { const ImVec2 q = v.To(w.x, w.z); if (q.x < v.a.x || q.x > v.b.x || q.y < v.a.y || q.y > v.b.y) continue; dl->AddCircleFilled(q, 10 * k, paper::Col(paper::kPaper, .8f)); dl->AddCircle(q, 10 * k, paper::kRed, 0, 2.5f); paper::Font f(paper::fBlack, 16); const ImVec2 z = ImGui::CalcTextSize("!"); dl->AddText(ImVec2(q.x - z.x / 2, q.y - z.y / 2), paper::kRed, "!"); if (over && std::hypot(io.MousePos.x - q.x, io.MousePos.y - q.y) < 11 * k) snprintf(tip, sizeof tip, "%s", w.text.c_str()); }
    {   // the scale, and how far apart the contour lines are
        const float px = (float)(grid * zoom); const int many = px < 40 ? 5 : 1; const ImVec2 o(v.a.x + 12 * k, v.b.y - 14 * k); char s[80]; snprintf(s, sizeof s, land.lines.empty() ? "%.0f m" : "%.0f m   contour lines %g m", grid * many, land.step); paper::Font f(paper::fMonoBold, 14); const ImVec2 z = ImGui::CalcTextSize(s);
        dl->AddRectFilled(ImVec2(o.x - 6 * k, o.y - 11 * k), ImVec2(o.x + px * many + z.x + 14 * k, o.y + 9 * k), paper::Col(paper::kPaper, .85f)); dl->AddLine(o, ImVec2(o.x + px * many, o.y), paper::kInk, 3); dl->AddText(ImVec2(o.x + px * many + 7 * k, o.y - z.y / 2), paper::kInk, s);
        if (over) if (const double y = host::ground(mx, mz); std::isfinite(y)) { snprintf(s, sizeof s, "height %.1f m", y); const ImVec2 r = ImGui::CalcTextSize(s); dl->AddRectFilled(ImVec2(v.b.x - r.x - 18 * k, o.y - 11 * k), ImVec2(v.b.x - 6 * k, o.y + 9 * k), paper::Col(paper::kPaper, .85f)); dl->AddText(ImVec2(v.b.x - r.x - 12 * k, o.y - r.y / 2), paper::kInk, s); }
    }
    { const ImVec2 o(v.b.x - 24 * k, v.a.y + 30 * k); dl->AddCircleFilled(o, 19 * k, paper::Col(paper::kPaper, .85f)); dl->AddTriangleFilled(ImVec2(o.x, o.y - 16 * k), ImVec2(o.x + 6 * k, o.y - 2 * k), ImVec2(o.x - 6 * k, o.y - 2 * k), paper::kInk); paper::Font f(paper::fBlack, 14); const ImVec2 z = ImGui::CalcTextSize("N"); dl->AddText(ImVec2(o.x - z.x / 2, o.y - 1 * k), paper::kInk, "N"); }
    if (pieces.All().empty() && tool == SELECT) { paper::Font f(paper::fBold, 18); const char* s = "Pick something on the left, then click on the map"; const ImVec2 z = ImGui::CalcTextSize(s), o((v.a.x + v.b.x - z.x) / 2, v.a.y + 24 * k); dl->AddRectFilled(ImVec2(o.x - 12 * k, o.y - 6 * k), ImVec2(o.x + z.x + 12 * k, o.y + z.y + 6 * k), paper::kPaper); dl->AddText(o, paper::kInk, s); }
    if (*tip && over) { paper::Font f(paper::fLabel, 16); const ImVec2 s = ImGui::CalcTextSize(tip), p(std::clamp(io.MousePos.x + 16, v.a.x + 8, std::max(v.a.x + 8, v.b.x - s.x - 8)), std::min(io.MousePos.y + 16, v.b.y - s.y - 8)); dl->AddRectFilled(ImVec2(p.x - 6, p.y - 3), ImVec2(p.x + s.x + 6, p.y + s.y + 3), paper::kPaper); paper::Frame(dl, ImVec2(p.x - 6, p.y - 3), ImVec2(p.x + s.x + 6, p.y + s.y + 3), 1, paper::kInk); dl->AddText(p, paper::kInk, tip); }
    dl->PopClipRect(); paper::Frame(dl, v.a, v.b, 2, paper::kInk);
}

// ---- the lists beside it
static std::string Fit(const std::string& s, float w) { if (ImGui::CalcTextSize(s.c_str()).x <= w) return s; std::string t = s; while (!t.empty() && ImGui::CalcTextSize((t + "...").c_str()).x > w) { do t.pop_back(); while (!t.empty() && ((unsigned char)t.back() & 0xC0) == 0x80); } return t + "..."; }
// A line one can click. eye: a small switch at its right end. Returns 1 for the line and 2 for the switch
static int Pick(const char* id, const std::string& text, bool on, float in, ImU32 mark, const bool* eye) {
    const float k = paper::S(), w = ImGui::GetContentRegionAvail().x, h = std::floor(25 * k), e = eye ? 56 * k : 0; const ImVec2 a = ImGui::GetCursorScreenPos(); ImDrawList* dl = ImGui::GetWindowDrawList(); int hit = 0; ImGui::PushID(id);
    if (ImGui::InvisibleButton("##line", ImVec2(w - e, h))) hit = 1; const bool hov = ImGui::IsItemHovered();
    if (on) dl->AddRectFilled(a, ImVec2(a.x + w - e, a.y + h), paper::kInk); else if (hov) dl->AddRectFilled(a, ImVec2(a.x + w - e, a.y + h), paper::Col(paper::kInk, .11f));
    float x = a.x + (5 + in) * k; if (mark) { dl->AddRectFilled(ImVec2(x, a.y + 7 * k), ImVec2(x + 11 * k, a.y + 18 * k), mark); x += 17 * k; }
    { paper::Font f(mark ? paper::fBold : paper::fLabel, 16); const std::string s = Fit(text, a.x + w - e - x - 4 * k); dl->AddText(ImVec2(x, a.y + (h - ImGui::GetTextLineHeight()) / 2), on ? paper::kPaper : paper::kInk, s.c_str()); }
    if (eye) { ImGui::SameLine(0, 0); if (ImGui::InvisibleButton("##eye", ImVec2(e, h))) hit = 2; const bool h2 = ImGui::IsItemHovered(); paper::Font f(paper::fBold, 12); const char* s = *eye ? "SHOWN" : "HIDDEN"; const ImVec2 z = ImGui::CalcTextSize(s); dl->AddText(ImVec2(a.x + w - z.x - 2 * k, a.y + (h - z.y) / 2), h2 ? paper::kRed : *eye ? paper::kMuted : paper::kRed, s); }
    ImGui::PopID(); return hit;
}
static void Two(const std::string& a, const char* b, float w, ImU32 c = paper::kInk) { const float k = paper::S(); const ImVec2 p = ImGui::GetCursorScreenPos(); paper::Font f(paper::fLabel, 15); ImDrawList* dl = ImGui::GetWindowDrawList(); const float r = ImGui::CalcTextSize(b).x; dl->AddText(p, c, Fit(a, w - r - 8 * k).c_str()); dl->AddText(ImVec2(p.x + w - r, p.y), c, b); ImGui::Dummy(ImVec2(w, 19 * k)); }
static bool Type(const char* id, const char* hint, char* out, size_t n, float w) { ImGui::PushStyleColor(ImGuiCol_FrameBg, paper::Col(paper::kInk, .08f)); ImGui::SetNextItemWidth(w); bool done; { paper::Font f(paper::fMonoBold, 15); done = ImGui::InputTextWithHint(id, hint, out, n, ImGuiInputTextFlags_EnterReturnsTrue); } ImGui::PopStyleColor(); return done; }
static std::string Dollars(double d) { std::string s = std::to_string(std::llround(d)); for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert((size_t)i, ","); return "$" + s; }

// What can be set on a kind: less and more, by its step. Returns whether the player changed it
static bool Set(const plan::Option& o, double* v, float w) {
    const float k = paper::S(), b = 26 * k; char s[48]; snprintf(s, sizeof s, "%g%s%s", *v, o.unit.empty() ? "" : " ", o.unit.c_str()); const double was = *v; ImGui::PushID(o.key.c_str());
    const ImVec2 p = ImGui::GetCursorScreenPos(); { paper::Font f(paper::fLabel, 15); ImDrawList* dl = ImGui::GetWindowDrawList(); dl->AddText(ImVec2(p.x, p.y + 4 * k), paper::kInk, Fit(o.title, w - 2 * b - 84 * k).c_str()); const float m = ImGui::CalcTextSize(s).x; dl->AddText(ImVec2(p.x + w - b - 38 * k - m / 2, p.y + 4 * k), paper::kInk, s); }
    ImGui::SetCursorScreenPos(ImVec2(p.x + w - 2 * b - 76 * k, p.y)); if (paper::Button("-", ImVec2(b, 0), false, paper::kCaps, b)) *v -= o.step;
    ImGui::SetCursorScreenPos(ImVec2(p.x + w - b, p.y)); if (paper::Button("+", ImVec2(b, 0), false, paper::kCaps, b)) *v += o.step;
    ImGui::PopID(); *v = std::clamp(*v, o.least, o.most); return *v != was;
}
static void Things(float h) {
    const float k = paper::S(); const Thing* t = Chosen(); const float foot = t ? (112 + 31 * (float)t->options.size()) * k : 0;
    ImGui::BeginChild("##kinds", ImVec2(0, h - foot - (t ? ImGui::GetStyle().ItemSpacing.y : 0)));
    const std::vector<plan::Layer> layers = kinds.Layers();
    for (const plan::Layer& l : layers) {
        if (std::none_of(kinds.All().begin(), kinds.All().end(), [&](const Thing& o) { return o.layer == l.id && !o.hidden; })) continue;
        const bool shown = !host::hidden.count(l.id); const int hit = Pick(l.id.c_str(), l.title, false, 0, Rgb(l.color), &shown);
        if (hit == 1) unfolded = unfolded == l.id ? "" : l.id;
        if (hit == 2) { if (shown) host::hidden.insert(l.id); else host::hidden.erase(l.id); host::ViewChanged(); world::Again(); }
        if (unfolded == l.id) for (const Thing& o : kinds.All()) if (o.layer == l.id && !o.hidden) if (Pick(o.type.c_str(), o.title, tool == PLACE && chosen == o.type, 14, 0, nullptr)) { Take(PLACE); chosen = o.type; picked.clear(); if (host::hidden.erase(l.id)) { host::ViewChanged(); world::Again(); } }
    }
    ImGui::EndChild();
    if (t) { ImGui::BeginChild("##about", ImVec2(0, foot)); paper::Rule(); { paper::Font f(paper::fBold, 16); ImGui::PushStyleColor(ImGuiCol_Text, paper::kInk); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(t->title.c_str()); ImGui::PopTextWrapPos(); ImGui::PopStyleColor(); } paper::Note(t->about.c_str()); const Piece d = Draft(*t); for (const plan::Option& o : t->options) { double v = plan::Set(*t, d, o.key); if (Set(o, &v, ImGui::GetContentRegionAvail().x)) settings[t->type].Set(o.key, v); } ImGui::EndChild(); }
}
// The game's grade sticks for what is selected
static void Stakes(float w) {
    const float k = paper::S(); double wide = 0, deep = 0, thick = 0; bool road = false, pad = false; for (uint32_t id : picked) if (const Piece* p = pieces.Get(id)) if (const Thing* t = host::KindOf(*p)) { if (t->shape == Shape::road && p->ends.size() == 2) { road = true; thick = std::max(thick, own::Layers(p->type)); wide = std::max(wide, plan::Wide(*t, *p)); } pad |= p->ends.empty() && plan::Bears(*t); if (p->ends.size() == 2) deep = std::max(deep, host::TrenchOf(p->type)); }
    if (!road && !pad && !(deep > 0)) return;
    ImGui::Dummy(ImVec2(0, 2 * k)); if (!stakes::Can()) { paper::Note("Setting stakes does not work on this version of the game."); return; }
    static std::set<uint32_t> of; static unsigned at = 0, was = 0; static int n = 0, age = 0; if (of != picked || at != pieces.Changes() || was != stakes::book.Changes() || ++age > 30) { of = picked; at = pieces.Changes(); was = stakes::book.Changes(); age = 0; n = stakes::Standing(Picked()); }
    static bool base = false; if (thick > 0) { char b[80]; if (base) snprintf(b, sizeof b, "Marks: the ground under it, -%.0f cm", thick * 100); else snprintf(b, sizeof b, "Marks: the finished road"); if (paper::Button(b, ImVec2(w, 0), base, paper::kCaps * .85f, 26 * k)) base = !base; }
    if (paper::Button(stakes::Busy() ? "Setting..." : n ? "Set the stakes again" : "Set the stakes", ImVec2(w, 0), false, paper::kCaps * .85f, 26 * k) && !stakes::Busy()) { std::string why; if (!stakes::Set(Picked(), &why, base ? thick : 0)) host::ml->Toast(why.c_str()); }
    if (n) { char b[48]; snprintf(b, sizeof b, "Pull the stakes (%d)", n); if (paper::Button(b, ImVec2(w, 0), false, paper::kCaps * .85f, 26 * k) && !stakes::Busy()) stakes::Pull(Picked()); }
    if (road) { char b[280]; snprintf(b, sizeof b, "Grade sticks along the middle%s, at the height of %s. They hold no width: Hold grade keeps the blade level to both sides, as far as you drive. This road is %.4g m wide, %.4g m to each side.", picked.size() == 1 ? " of the whole road" : "", base && thick > 0 ? "the ground its stone goes on" : "the finished road", wide, wide / 2); paper::Note(b); }
    if (deep > 0) { char b[200]; snprintf(b, sizeof b, "Grade sticks along the line, their marks %.2g m under the ground: the bottom of the trench. Dig down to them yourself, or give the trench to a hired worker.", deep); paper::Note(b); }
    if (pad) paper::Note("Grade sticks 1 m outside it, at the height of the ground it stands on. Hold grade keeps everything inside them level.");
}
static void LostStakes(float w) {
    static std::vector<stakes::Row> rows; static int age = 0; if (++age > 30) { age = 0; rows = stakes::Lost(); } if (rows.empty()) return;
    paper::Sub("Other stakes"); int i = 0; for (const stakes::Row& r : rows) { ImGui::PushID(i++); if (paper::Button(("Pull " + r.title).c_str(), ImVec2(w, 0), false, paper::kCaps * .85f, 26 * paper::S()) && !stakes::Busy()) { if (r.key.empty()) stakes::Pull(r.ids); else stakes::PullCalled(r.key); } ImGui::PopID(); }
}
static void Selected(float w) {
    if (picked.empty()) return;
    const float k = paper::S(), half = (w - 5 * k) / 2; paper::Sub("Selected"); const Piece* one = picked.size() == 1 ? pieces.Get(*picked.begin()) : nullptr; size_t built = 0; for (uint32_t id : picked) if (const Piece* p = pieces.Get(id)) built += p->state == State::built;
    char b[64]; const Thing* t = one ? host::KindOf(*one) : nullptr; if (t) Two(t->title, plan::Word(one->state), w); else { const Thing* same = nullptr; bool mixed = false; for (uint32_t id : picked) if (const Piece* p = pieces.Get(id)) { const Thing* o = host::KindOf(*p); mixed |= same && o != same; same = o; } snprintf(b, sizeof b, "%zu", picked.size()); Two(same && !mixed ? same->title : "Pieces", b, w); }
    { double m = 0; for (uint32_t id : picked) if (const Piece* p = pieces.Get(id); p && p->ends.size() == 2) m += plan::Length(*p, pieces); if (m > 0) { snprintf(b, sizeof b, m < 20 ? "%.1f m" : "%.0f m", m); Two("Length", b, w); } }
    const std::string level = Level(); if (!level.empty()) Two("Ground", level.c_str(), w);
    if (one && t && t->facts) for (const plan::Fact& f : t->facts(*one)) Two(f.title, f.text.c_str(), w);
    { const Thing* same = nullptr; bool mixed = false; double first = 0; for (uint32_t id : picked) if (const Piece* p = pieces.Get(id); p && p->type != plan::POINT) if (const Thing* o = host::KindOf(*p); o && (o->shape != Shape::thing || picked.size() == 1 || !same)) { mixed |= same && o != same; same = o; }      // all of one kind: set them together
      if (same && !mixed) for (const plan::Option& o : same->options) { for (uint32_t id : picked) if (const Piece* p = pieces.Get(id); p && p->type == same->type) { first = plan::Set(*same, *p, o.key); break; } double v = first; if (Set(o, &v, w)) { const std::string type = same->type; const plan::Option set = o; Edit([&] { for (uint32_t id : Picked()) if (Piece* p = pieces.Edit(id); p && p->type == type) p->more.Set(set.key, v); }); break; } } }
    if (one && one->ends.empty()) {
        if (named != one->id) { named = one->id; snprintf(piece_name, sizeof piece_name, "%s", one->more.Text("name").c_str()); }
        if (Type("##name", "Name on the map", piece_name, sizeof piece_name, w) || ImGui::IsItemDeactivatedAfterEdit()) if (one->more.Text("name") != piece_name) { const uint32_t id = one->id; Edit([&] { Piece* p = pieces.Edit(id); if (*piece_name) p->more.Set("name", piece_name); else p->more.Drop("name"); }); }
    } else named = 0;
    if (paper::Button("Turn", ImVec2(half, 0), false, paper::kCaps * .85f, 26 * k)) Edit([] { plan::Pen p = host::Pen(); Take(plan::Shift(p, Picked(), 0, 0, plan::TurnStep(p, Picked()))); });
    ImGui::SameLine(0, 5 * k); if (paper::Button("Copy", ImVec2(half, 0), false, paper::kCaps * .85f, 26 * k)) { const Dot m = plan::Middle(pieces, Picked()); print_text = plan::Print(host::Pen(), Picked(), m.x, m.z); std::string why; if (plan::Pieces::Read(print_text, &print_parts, &why)) { Take(PASTE); print = ""; } }
    if (!level.empty()) { if (paper::Button("Raise", ImVec2(half, 0), false, paper::kCaps * .85f, 26 * k)) Lift(ImGui::GetIO().KeyShift ? .5 : .1); ImGui::SameLine(0, 5 * k); if (paper::Button("Lower", ImVec2(half, 0), false, paper::kCaps * .85f, 26 * k)) Lift(ImGui::GetIO().KeyShift ? -.5 : -.1); }
    const bool all_built = built == picked.size(); if (paper::Button(all_built ? "Not built yet" : "It is built", ImVec2(half, 0), false, paper::kCaps * .85f, 26 * k)) Edit([&] { for (uint32_t id : Picked()) pieces.Turn(id, all_built ? State::planned : State::built); });
    ImGui::SameLine(0, 5 * k); if (paper::Button("Delete", ImVec2(half, 0), false, paper::kCaps * .85f, 26 * k)) Edit([] { plan::Pen p = host::Pen(); plan::Clear(p, Picked()); });
    const bool other = std::any_of(picked.begin(), picked.end(), [](uint32_t id) { const Piece* p = pieces.Get(id); return p && p->plan != host::drawing; });
    if ((other || host::Drawings().size() > 1) && paper::Button(((other ? "Put on " : "On ") + host::drawing).c_str(), ImVec2(w, 0), !other, paper::kCaps * .85f, 26 * k) && other) Edit([] { for (uint32_t id : Picked()) if (Piece* p = pieces.Edit(id)) p->plan = host::drawing; });
    Stakes(w);
    ImGui::Dummy(ImVec2(0, 2 * k)); Type("##print", "Blueprint name", print_name, sizeof print_name, w);
    if (paper::Button("Save as blueprint", ImVec2(w, 0), false, paper::kCaps * .85f, 26 * k)) { const Dot m = plan::Middle(pieces, Picked()); std::string why; if (host::Keep(print_name, plan::Print(host::Pen(), Picked(), m.x, m.z), &why)) { host::ml->Toast("Blueprint saved"); *print_name = 0; } else host::ml->Toast(why.c_str()); }
}
static void SiteList(float w) {
    const float k = paper::S(), half = (w - 5 * k) / 2, h = 26 * k; const std::vector<plan::Plot> all = plan::Plots(pieces); paper::Sub("Sites"); plan::Plot on; if (!plan::PlotOf(pieces, site_, &on)) site_ = site_named = 0;
    if (all.empty()) paper::Note("A piece of ground with a name, to build on in 3D.");
    for (const plan::Plot& s : all) { ImGui::PushID((int)s.id); if (Pick("site", s.name, s.id == site_, 0, ORANGE, nullptr)) { site_ = s.id; site_named = 0; picked.clear(); cx = (s.x0 + s.x1) / 2; cz = (s.z0 + s.z1) / 2; } ImGui::PopID(); }
    if (site_ && plan::PlotOf(pieces, site_, &on)) {
        { char b[48]; snprintf(b, sizeof b, "%.1f x %.1f m", on.W(), on.L()); Two("Size", b, w); }
        if (site_named != site_) { site_named = site_; snprintf(site_name, sizeof site_name, "%s", on.name.c_str()); } if (site_ask) { ImGui::SetKeyboardFocusHere(); site_ask = false; }
        if (Type("##site", "Its name", site_name, sizeof site_name, w) || ImGui::IsItemDeactivatedAfterEdit()) { if (*site_name && on.name != site_name) { on.name = site_name; Edit([&] { plan::SetPlot(pieces, on); }); } site_named = 0; }
        if (paper::Button("Open in 3D", ImVec2(w, 0), true, paper::kCaps * .85f, h)) build3d::Open(site_, true);
        if (paper::Button("Draw again", ImVec2(half, 0), tool == SITE && again, paper::kCaps * .85f, h)) { const uint32_t id = site_; Take(SITE); again = id; }
        ImGui::SameLine(0, 5 * k); ImGui::PushID("site"); if (paper::Button("Delete", ImVec2(half, 0), false, paper::kCaps * .85f, h)) Edit([] { pieces.Remove(site_); }); ImGui::PopID();
    }
    if (paper::Button("New site", ImVec2(w, 0), tool == SITE && !again, paper::kCaps * .85f, h)) { Take(SITE); again = 0; picked.clear(); }
}
// A row of buttons, each as wide as its words ask for
static int Row(const std::vector<std::pair<const char*, bool>>& all) {
    const float k = paper::S(), gap = 5 * k, font = paper::kCaps * .88f; std::vector<float> wide; float sum = 0; { paper::Font f(paper::fBold, font); for (const auto& [text, on] : all) { std::string up = text; for (char& c : up) c = (char)toupper((unsigned char)c); wide.push_back(ImGui::CalcTextSize(up.c_str()).x); sum += wide.back(); } }
    const float more = (ImGui::GetContentRegionAvail().x - gap * (float)(all.size() - 1) - sum) / (float)all.size(); int hit = -1; for (size_t i = 0; i < all.size(); i++) { if (i) ImGui::SameLine(0, gap); ImGui::PushID(10 + (int)i); if (paper::Button(all[i].first, ImVec2(std::floor(wide[i] + more), 0), all[i].second, font, std::floor(26 * k))) hit = (int)i; ImGui::PopID(); } return hit;
}
static void Lists() {
    const float k = paper::S(), w = ImGui::GetContentRegionAvail().x - 4 * k, half = (w - 5 * k) / 2; char b[96]; ImGui::PushItemWidth(w);
    Selected(w); LostStakes(w); SiteList(w);
    if (!host::sheets.empty()) {
        paper::Sub("What the customer wants"); for (const auto& [id, s] : host::sheets) {
            ImGui::PushID(id.c_str()); const bool shown = !host::hidden_sheets.count(id); const int hit = Pick("s", s.title, false, 0, IM_COL32(24, 96, 200, 255), &shown);
            if (hit == 2) { if (shown) host::hidden_sheets.insert(id); else host::hidden_sheets.erase(id); host::ViewChanged(); world::Again(); }
            if (hit == 1) { double x = 0, z = 0; size_t n = 0; for (const plan::Marked& m : s.marks) for (const plan::Point& p : m.points) { x += p.x; z += p.z; n++; } if (n) { cx = x / (double)n; cz = z / (double)n; } }
            if (s.Copies() && paper::Button(("Copy to " + host::drawing).c_str(), ImVec2(w, 0), false, paper::kCaps * .85f, 26 * k)) { int n = 0; Edit([&] { n = plan::Copy(s, &pieces, kinds, host::ground, host::drawing); }); host::ml->Toast(n ? "Copied. This one is yours to change" : "It is on your plan already"); } ImGui::PopID();
        }
        paper::Note("Nobody can change this one. Hide it and draw your own, or copy it and change the copy.");
    }
    paper::Sub("Drawings"); static bool renaming = false, ready = false;
    for (const std::string& d : host::Drawings()) { const bool shown = !host::hidden_drawings.count(d); const int hit = Pick(d.c_str(), d, d == host::drawing, 0, 0, &shown); if (hit == 1) { host::drawing = d; renaming = false; } if (hit == 2) { if (shown) host::hidden_drawings.insert(d); else host::hidden_drawings.erase(d); world::Again(); } }
    if (renaming) {
        if (ready) { ImGui::SetKeyboardFocusHere(); ready = false; } const bool done = Type("##drawing", "New name", drawing_name, sizeof drawing_name, w); if ((paper::Button("Save the name", ImVec2(w, 0), false, paper::kCaps * .85f, 26 * k) || done) && *drawing_name) { const std::string to = drawing_name, was = host::drawing; Edit([&] { std::vector<uint32_t> ids; for (const auto& [id, p] : pieces.All()) if (p.plan == was) ids.push_back(id); for (uint32_t id : ids) pieces.Edit(id)->plan = to; }); host::drawing = to; renaming = false; }
    } else {
        if (paper::Button("New", ImVec2(half, 0), false, paper::kCaps * .85f, 26 * k)) { const auto names = host::Drawings(); int n = 1; while (names.count("Drawing " + std::to_string(n))) n++; host::drawing = "Drawing " + std::to_string(n); }
        ImGui::SameLine(0, 5 * k); if (paper::Button("Rename", ImVec2(half, 0), false, paper::kCaps * .85f, 26 * k)) { renaming = ready = true; snprintf(drawing_name, sizeof drawing_name, "%s", host::drawing.c_str()); }
    }
    paper::Sub("Materials"); { const char* const L[] = { "All drawings", "This one" }; const int hit = paper::ButtonRow(L, all_drawings ? 0 : 1, 100); if (hit >= 0) all_drawings = hit == 0; } ImGui::Dummy(ImVec2(0, 3 * k));
    double cost = 0; bool unknown = false; if (materials.empty()) paper::Dim("Nothing is planned yet");
    for (const host::Line& l : materials) { snprintf(b, sizeof b, l.amount >= 100 || l.amount == std::floor(l.amount) ? "%.0f" : "%.1f", std::ceil(l.amount * 10 - 1e-6) / 10); Two(l.title, b, w); if (l.cost < 0) unknown = true; else cost += l.cost; }
    if (!materials.empty()) { Two("Costs about", Dollars(cost).c_str(), w); if (unknown) paper::Dim("Some have no price"); }
    if (!warnings.empty()) { paper::Sub("Look out for"); for (size_t i = 0; i < warnings.size() && i < 12; i++) { ImGui::PushID((int)i); if (Pick("w", warnings[i].text, false, 0, 0, nullptr)) { cx = warnings[i].x; cz = warnings[i].z; zoom = std::max(zoom, 6.f); } if (ImGui::IsItemHovered()) { paper::Font f(paper::fLabel, 15); ImGui::SetTooltip("%s", warnings[i].text.c_str()); } ImGui::PopID(); } if (warnings.size() > 12) { snprintf(b, sizeof b, "and %zu more", warnings.size() - 12); paper::Dim(b); } }
    paper::Sub("Blueprints"); static std::vector<host::Print> files; static std::string sure; if (frames % 120 == 0 || fresh) files = host::Blueprints();
    if (files.empty()) paper::Note("Select some pieces and save them as a blueprint, to use again on any map.");
    for (const host::Print& f : files) {
        ImGui::PushID(f.file.c_str()); const bool on = tool == PASTE && print == f.file;
        if (Pick("b", f.from.empty() || f.from == host::MOD ? f.name : f.name + " (" + f.from + ")", on, 0, 0, nullptr)) { std::string text, why; FILE* in = nullptr; const std::u8string u(f.file.begin(), f.file.end()); _wfopen_s(&in, std::filesystem::path(u).c_str(), L"rb"); if (in) { char q[4096]; size_t n; while ((n = fread(q, 1, sizeof q, in)) > 0) text.append(q, n); fclose(in); } if (plan::Pieces::Read(text, &print_parts, &why) && !print_parts.empty()) { print_text = text; Take(PASTE); print = f.file; picked.clear(); } else host::ml->Toast("That blueprint cannot be read"); }
        if (on && f.from.empty()) { if (paper::Button(sure == f.file ? "Really delete it?" : "Delete this blueprint", ImVec2(w, 0), false, paper::kCaps * .8f, 24 * k)) { if (sure == f.file) { host::Forget(f); Take(SELECT); sure.clear(); files = host::Blueprints(); ImGui::PopID(); break; } sure = f.file; } }
        ImGui::PopID();
    }
    if (tool != PASTE) sure.clear();
    ImGui::PopItemWidth();
}
void Window(uintptr_t site) {
    MLImGui g; frames++; const bool here = !host::map.empty() && site == host::site; if (open_ && !here) { Show(false); return; }
    if ((!open_ && !(here && !build3d::IsOpen() && controls::On(controls::WORLD))) || !host::ml->ImGui(&g)) return;
    paper::Begin(g); static bool words = false; if (!words) { words = true; ImTextInitClassifiers(); }      // the game made the context, so our copy of the library never filled its table of word breaks
    const float k = paper::S(); const ImVec2 all = ImGui::GetIO().DisplaySize; if (!open_) { controls::Draw(controls::WORLD, controls::GAP * k, all.y * .5f); return; }
    ImGui::SetNextFrameWantCaptureKeyboard(true);                  // or Backspace would respawn the player, and a Q in a name call the bike
    const bool list = controls::On(controls::BOARD); const float room = list ? (controls::WIDE + 2 * controls::GAP) * k : 0;      // for the controls, on the left. On a narrow screen the board makes way for them
    const ImVec2 size(std::min(1360 * k, all.x - std::max(40 * k, room + 20 * k)), std::min(860 * k, all.y - 80 * k)), at(std::max((all.x - size.x) / 2, room), (all.y - size.y) / 2 + 10 * k); bool close = false;
    if (list) controls::Draw(controls::BOARD, at.x - (controls::WIDE + controls::GAP) * k, at.y);
    ImGui::SetNextWindowSize(size, ImGuiCond_Always); ImGui::SetNextWindowPos(at, ImGuiCond_Always); if (fresh) ImGui::SetNextWindowFocus();
    if (ImGui::Begin("##planner", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        Work(); paper::Sheet(); close = paper::Title("PLANNER", "Close"); const float side = 224 * k, gap = 10 * k, h = ImGui::GetContentRegionAvail().y - 4 * k, mid = ImGui::GetContentRegionAvail().x - 2 * (side + gap), bar = 34 * k;
        ImGui::BeginChild("##things", ImVec2(side, h), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse); Things(h); ImGui::EndChild(); ImGui::SameLine(0, gap);
        ImGui::BeginChild("##middle", ImVec2(mid, h), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse); {
            switch (Row({ { "Select", tool == SELECT }, { "Measure", tool == MEASURE }, { "Undo", false }, { "Redo", false }, { "Find me", false }, { "Holograms", host::holograms }, { host::cage ? "Wire cage" : "Solid", false }, { "Hide trees", host::no_trees }, { "Controls", controls::On(controls::BOARD) }, { "Build in 3D", false } })) {
            case 0: Take(SELECT); break; case 1: Take(MEASURE); break; case 2: history.Undo(pieces); std::erase_if(picked, [](uint32_t id) { return !pieces.Get(id); }); from = 0; break; case 3: history.Redo(pieces); break;
            case 4: cx = host::me[0]; cz = host::me[2]; zoom = std::max(zoom, 3.f); break; case 5: host::holograms = !host::holograms; host::ViewChanged(); break; case 6: host::cage = !host::cage; host::ViewChanged(); world::Again(); break; case 7: host::Trees(); break; case 8: controls::Toggle(controls::BOARD); break; case 9: build3d::Show(true); break; default: break; }
            ImGui::SetCursorPosY(bar); Map(ImVec2(mid, h - bar));
        } ImGui::EndChild(); ImGui::SameLine(0, gap);
        ImGui::BeginChild("##lists", ImVec2(side, h)); Lists(); ImGui::EndChild();
    }
    ImGui::End(); fresh = false;
    if (escape::Pressed()) { if (ImGui::GetIO().WantTextInput) ImGui::ClearActiveID(); else if (tool != SELECT) { Take(SELECT); print = ""; } else close = true; }
    if (close) Show(false);
}
}
