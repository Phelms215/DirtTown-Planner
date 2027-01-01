#include "build3d.h"
#include "bars.h"
#include "board.h"
#include "controls.h"
#include "escape.h"
#include "game/game.h"
#include "host.h"
#include "menu.h"
#include "paper.h"
#include "plan/raise.h"
#include "plan/sweep.h"
#include "plan/tabs.h"
#include "things.h"
#include "world.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <windows.h>

namespace build3d {
using host::history; using host::kinds; using host::pieces; using plan::Hit; using plan::Piece; using plan::Shape; using plan::Thing; using plan::V3;
static constexpr float PI = 3.14159265f; static constexpr double REACH = 120;
static bool open_ = false, fresh = false, list = false, bill = false, layers = false; static game::Eye eye; static V3 speed;      // list: the mouse is free, to click in the menu
static std::string loose; static int turns = 0, option = 0; static uint32_t moving = 0;      // loose: a kind in hand that is not in the menu. moving: the piece that was taken up
static bool begun = false, pressed = false; static V3 start, first; static std::vector<plan::Dot> clicked; static uint32_t from = 0;      // what is being drawn
static double reached = NAN; static bool own_height = false;      // of stairs in hand: the height that takes them to the floor above, and whether the player set another
static plan::Sweep sweep = plan::Sweep::line; static std::vector<V3> dots; static V3 leans;      // leans: which way the wall looks that a pipe was last clicked on. how walls, roads and lines are drawn, and what was clicked for that
static Hit hit; static bool hits = false; static std::vector<std::pair<plan::Edge, unsigned>> lines;
static std::map<uint32_t, int> storeys; static int top = 0, shown = 99; static unsigned counted = ~0u;
static uint32_t site_ = 0; static plan::Plot plot; static bool back = false;      // the site one builds on, 0: all of the map. back: from the board, and there one goes afterwards

bool IsOpen() { return open_; }
uint32_t On() { return open_ ? site_ : 0; }
static void Drop() { begun = pressed = false; clicked.clear(); dots.clear(); from = 0; moving = 0; }
static bool Seen(const Piece& p) { if (!host::Shown(p)) return false; const auto f = storeys.find(p.id); return f == storeys.end() || f->second <= shown; }
static bool Here(const Piece& p) { return Seen(p) && p.id != moving && (!site_ || plan::Touches(plot, p, pieces, kinds)); }      // what one can point at. What is being moved is in hand, not there
static bool Firm(const Piece& p) { const Thing* t = host::KindOf(p); return Here(p) && !(t && t->shape == Shape::line && !t->upright); }      // and put something on: no pipe or wire
template <class F> static bool Edit(F f) {                          // false: it went over the border of the site, and nothing was changed
    history.Begin(pieces); f(); const bool fine = !site_ || plan::Kept(plot, history.Before(), pieces, kinds); if (fine) history.End(pieces); else { history.Cancel(pieces); host::ml->Toast("That is outside the site"); }
    if (!pieces.Get(from)) from = 0; if (!pieces.Get(moving)) moving = 0; return fine;
}
static plan::Pen Hand(const Thing& t) { plan::Pen p = host::Pen(); p.set = host::settings[t.type]; p.own = own_height; return p; }

// The keys the game does not get to see, on to ImGui. Also after the screen was shut: one that was down then still has to come up
static void Keys(const MLImGui& m) {
    int key; bool down, begun_ = false;
    while (escape::Next(&key, &down)) {
        if (!begun_) { begun_ = true; paper::Begin(m); } ImGuiKey k = ImGuiKey_None; if (key >= 'A' && key <= 'Z') k = (ImGuiKey)(ImGuiKey_A + key - 'A');
        else switch (key) { case VK_SPACE: k = ImGuiKey_Space; break; case VK_TAB: k = ImGuiKey_Tab; break; case VK_DELETE: k = ImGuiKey_Delete; break; case VK_PRIOR: k = ImGuiKey_PageUp; break; case VK_NEXT: k = ImGuiKey_PageDown; break; }
        if (k != ImGuiKey_None) ImGui::GetIO().AddKeyEvent(k, down);
    }
}
// The game asks something, whether to respawn for instance, or its menu is open: the mouse and the keys are for that until it is answered
static bool asked = false;
static bool on_menu = false, turning = false;                       // on_menu: the mouse was on something of ours in the last picture. turning: with the right button held
static bool Asks() {
    for (const char* name : { "respawn", "recover", "leave", "notice", "esc menu", "settings", "session mods", "rename site", "sell" }) if (const ImGuiWindow* w = ImGui::FindWindowByName(name); w && (w->Active || w->WasActive) && !w->Hidden) return true;
    return false;
}

void Show(bool on) {
    if (on == open_ || (on && host::map.empty())) return;
    if (on && !game::CanFly()) { host::ml->Toast("Building in 3D does not work on this version of the game"); return; }
    if (on) {
        if (board::IsOpen()) board::Show(false);
        if (!game::Camera(host::site, &eye)) eye = { { host::me[0], host::me[1] + 1.7, host::me[2] }, 0, 0, 55 };
        counted = ~0u; shown = 99; speed = {};
    } else { game::Fly(host::site, nullptr); menu::Take(-1); site_ = 0; things::Set(false); }
    open_ = fresh = on; asked = bill = layers = on_menu = turning = false; list = on;      // first one picks something from the menu
    loose.clear(); turns = 0; Drop(); hits = false; lines.clear();
    escape::Hold(on, true); host::ml->FreeMouse(host::MOD, on); world::Building(on, on ? plan::Seen(Seen) : plan::Seen());
    if (!on && back) { back = false; board::Back(); }
}
bool Open(uint32_t id, bool to_board) {
    plan::Plot s; if (host::map.empty() || !plan::PlotOf(pieces, id, &s)) return false; if (!open_) Show(true); if (!open_) return false;
    Drop(); site_ = id; plot = s; back = to_board; const plan::Seat3 o = plan::Overlook(s, host::ground); eye.at[0] = o.at.x; eye.at[1] = o.at.y; eye.at[2] = o.at.z; eye.yaw = o.yaw; eye.pitch = o.pitch; return true;
}
void Site() { Drop(); back = false; if (open_) Show(false); }
bool Aim(PlanAim* o) {
    if (!open_ || !o) return false; *o = {}; const double c = std::cos(eye.pitch); const V3 w{ c * std::sin(eye.yaw), std::sin(eye.pitch), -c * std::cos(eye.yaw) };
    for (int i = 0; i < 3; i++) o->from[i] = eye.at[i]; o->way[0] = (float)w.x; o->way[1] = (float)w.y; o->way[2] = (float)w.z; if (!hits) return true;
    o->what = hit.piece ? PLAN_AIM_PIECE : PLAN_AIM_GROUND; o->piece = hit.piece; o->at[0] = hit.at.x; o->at[1] = hit.at.y; o->at[2] = hit.at.z; o->out[0] = (float)hit.out.x; o->out[1] = (float)hit.out.y; o->out[2] = (float)hit.out.z; o->away = hit.away; return true;
}
void Sketch(const double a[3], const double b[3], unsigned color) { if (open_ && a && b && lines.size() < 2000 && std::isfinite(a[0] + a[1] + a[2] + b[0] + b[1] + b[2])) lines.push_back({ { { a[0], a[1], a[2] }, { b[0], b[1], b[2] } }, color & 0xFFFFFF }); }

// ---- the eye. The mouse is put back to the middle of the window for each picture, and how far it had come turns the view
static double Number(const char* key, double usual, double least, double most) { char s[32] = ""; host::ml->Setting(host::MOD, key, s, sizeof s); char* end = nullptr; const double v = strtod(s, &end); return end != s && std::isfinite(v) ? std::clamp(v, least, most) : usual; }
static void Turn(LONG x, LONG y) { const float k = .0022f * (float)Number("look speed", 1, .1, 10); eye.yaw = std::remainder(eye.yaw + (float)x * k, 2 * PI); eye.pitch = std::clamp(eye.pitch - (float)y * k, -1.55f, 1.55f); }
static void Look() {
    static bool had = false; static POINT grab; HWND h = GetForegroundWindow(); DWORD id = 0; if (h) GetWindowThreadProcessId(h, &id);
    if (id != GetCurrentProcessId()) { had = turning = false; return; }      // the player is in another window
    if (list) {                                                    // the mouse is free: it goes back to where the button was pressed for each picture
        had = false; POINT now; if (!GetCursorPos(&now)) return; if (ImGui::IsMouseClicked(1) && !on_menu) { turning = true; grab = now; } else if (!ImGui::IsMouseDown(1)) turning = false;
        if (turning) { Turn(now.x - grab.x, now.y - grab.y); SetCursorPos(grab.x, grab.y); } return;
    }
    turning = false;
    RECT r; if (!GetClientRect(h, &r)) return; POINT mid{ (r.right - r.left) / 2, (r.bottom - r.top) / 2 }, now; ClientToScreen(h, &mid); if (!GetCursorPos(&now)) return;
    static double since = 0; if (fresh || !had) since = ImGui::GetTime();      // the game lets go of the mouse a moment later, and puts it back where it took it
    if (had && ImGui::GetTime() - since > .25 && std::abs(now.x - mid.x) < r.right * .4 && std::abs(now.y - mid.y) < r.bottom * .45) Turn(now.x - mid.x, now.y - mid.y);
    SetCursorPos(mid.x, mid.y); had = true;
}
static void Fly() {
    const ImGuiIO& io = ImGui::GetIO(); const double dt = std::min(.1f, io.DeltaTime); auto D = [](ImGuiKey k) { return ImGui::IsKeyDown(k) ? 1. : 0.; }; V3 to;
    { const double f = D(ImGuiKey_W) - D(ImGuiKey_S), s = D(ImGuiKey_D) - D(ImGuiKey_A), u = D(ImGuiKey_Space) - (io.KeyShift ? 1. : 0.); to = { std::sin(eye.yaw) * f + std::cos(eye.yaw) * s, u, -std::cos(eye.yaw) * f + std::sin(eye.yaw) * s }; }
    if (const double m = std::hypot(to.x, to.z); m > 1) { to.x /= m; to.z /= m; }
    to = to * (Number("fly speed", 8, 1, 60) * (io.KeyCtrl ? 4 : 1)); speed = speed + (to - speed) * (1 - std::exp(-12 * dt));
    double at[3] = { eye.at[0] + speed.x * dt, eye.at[1] + speed.y * dt, eye.at[2] + speed.z * dt };
    if (double lo[2], hi[2]; game::Edges(host::site, lo, hi)) { at[0] = std::clamp(at[0], lo[0] - 40, hi[0] + 40); at[2] = std::clamp(at[2], lo[1] - 40, hi[1] + 40); }
    if (site_) { at[0] = std::clamp(at[0], plot.x0 - 40, plot.x1 + 40); at[2] = std::clamp(at[2], plot.z0 - 40, plot.z1 + 40); }
    if (const double g = host::ground(at[0], at[2]); std::isfinite(g)) at[1] = std::clamp(at[1], g + .3, g + 250);
    if (std::isfinite(at[0] + at[1] + at[2])) std::copy(at, at + 3, eye.at); game::Fly(host::site, &eye); std::copy(eye.at, eye.at + 3, host::seen_from);
}
static plan::Ray View() { const double c = std::cos(eye.pitch); return { { eye.at[0], eye.at[1], eye.at[2] }, { c * std::sin(eye.yaw), std::sin(eye.pitch), -c * std::cos(eye.yaw) } }; }

// ---- what is in hand
static const Thing* Held() {
    if (const Piece* p = moving ? pieces.Get(moving) : nullptr) return host::KindOf(*p);
    if (!loose.empty()) return kinds.Find(loose); const plan::Slot* s = menu::Held(); return s ? bars::Kind(*s) : nullptr;
}
static void Fresh() { things::Set(false); loose.clear(); turns = option = 0; own_height = false; reached = NAN; Drop(); }      // something else is in hand now
static void TakeSlot(int s) { menu::Take(s); Fresh(); }
static void TakeKind(const std::string& type) { Fresh(); if (!menu::Go(type)) { menu::Take(-1); loose = type; } }      // from where it is in the menu, or loose
static std::vector<const plan::Option*> Options(const Thing& t) { std::vector<const plan::Option*> v; for (const plan::Option& o : t.options) if (!t.spread || (o.key != "width" && o.key != "length")) v.push_back(&o); return v; }
static float Turned(const Thing& t) { return (float)std::remainder(turns * (t.opening ? PI : t.free || t.spread ? PI / 12 : PI / 2), 2 * PI); }
static void Say(char* out, size_t n, const char* s) { snprintf(out, n, "%s", s); }

struct Ghosts { plan::Pieces p; bool fine = true; };
static uint32_t PutPoint(plan::Pieces& all, const Thing& t, double x, double y, double z) { Piece p; p.type = plan::POINT; p.layer = t.layer; p.at[0] = x; p.at[1] = y; p.at[2] = z; return all.Add(p); }
static void Between_(Ghosts& g, const Piece& draft, const Thing& t, V3 a, V3 b) { Piece l = draft; l.id = 0; l.ends = { PutPoint(g.p, t, a.x, a.y, a.z), PutPoint(g.p, t, b.x, b.y, b.z) }; g.p.Add(l); }

// A wall: from corner to corner, and on from there. A drag makes one
static void DrawWall(const Thing& t, Ghosts& g, char* say, size_t n, bool down, bool up, bool right) {
    plan::Pen p = Hand(t); const Piece d = plan::Draft(p, t); const double inset = plan::Extent(t, d).w / 2; const bool free_ = ImGui::GetIO().KeyAlt; V3 at; bool ok = false;
    if (begun) { if (plan::Level(View(), start.y, REACH, &at)) { at = plan::Corner(at, inset, pieces, kinds, &start, free_); at.y = start.y; ok = true; } }
    else if (hits) { at = hit.at; at.y = plan::FootOf(hit, pieces, kinds); at = plan::Corner(at, inset, pieces, kinds, nullptr, free_); ok = true; }
    if (right) { if (begun) Drop(); else TakeSlot(-1); return; }
    if (!ok) { if (begun) Say(say, n, "Look down at where it ends"); return; }
    const double m = begun ? std::hypot(at.x - start.x, at.z - start.z) : 0; const double high = plan::Extent(t, d).h;
    if (begun && m >= .2) { Between_(g, d, t, start, at); snprintf(say, n, "%.2f m. Right click to stop", m); } else { lines.push_back({ { at, { at.x, at.y + high, at.z } }, 0xFFFFFF }); Say(say, n, begun ? "Click where it ends" : "Click where it starts, or drag"); }
    auto Put = [&] { std::string why; bool done = false; const bool fine = Edit([&] { plan::Pen q = Hand(t); done = plan::Upright(q, t, start, at, &why) != 0; }); if (!done) host::ml->Toast(why.c_str()); return done && fine; };
    if (down) { if (!begun) { begun = pressed = true; start = first = at; } else if (m >= .2 && Put()) { if (std::hypot(at.x - first.x, at.z - first.z) < .05) Drop(); else start = at; } }
    else if (up && pressed) { pressed = false; if (m > .6) { Put(); Drop(); } }
}
// A foundation, a floor or a roof: from corner to corner. A floor and a roof also go over the whole building with one click
static void DrawArea(const Thing& t, Ghosts& g, char* say, size_t n, bool down, bool up, bool right) {
    plan::Pen p = Hand(t); Piece d = plan::Draft(p, t); std::string why; const bool free_ = ImGui::GetIO().KeyAlt; V3 at; bool ok = false;
    if (right) { if (begun) Drop(); else TakeSlot(-1); return; }
    if (begun && plan::Level(View(), start.y, REACH, &at)) { if (!free_) { const double y = at.y; at.y = first.y; at = plan::Corner(at, 0, pieces, kinds, nullptr, false); at.y = y; } ok = true; }
    const bool drawn = begun && ok && std::hypot(at.x - start.x, at.z - start.z) > 1;
    auto Put = [&](Piece q) { bool done = false; std::string w; Edit([&] { plan::Pen o = Hand(t); const uint32_t id = plan::Raise(o, t, q, &w); done = id != 0; if (done && shown < 99) { shown = std::max(shown, plan::Storey(*pieces.Get(id), pieces, kinds)); world::Again(); } }); if (!done) host::ml->Toast(w.c_str()); };
    if (drawn) {
        const plan::Area a = plan::Between(t, start, at, t.on_top ? (float)first.x : Turned(t)); g.fine = plan::Laid(p, t, &d, a, &why); g.p.Add(d); if (g.fine) snprintf(say, n, "%.2f x %.2f m", a.w, a.l); else Say(say, n, why.c_str());
        if ((down || (up && pressed)) && g.fine) { Put(d); Drop(); } else if (up) pressed = false; return;
    }
    if (t.on_top) {
        if (!hits) return; g.fine = plan::Roofed(p, t, &d, hit, turns & 1, &why); if (g.fine) { g.p.Add(d); const plan::Size e = plan::Extent(t, d); snprintf(say, n, "%.2f x %.2f m. Click to put it on, or drag a part", e.w, e.l); } else Say(say, n, why.c_str());
        if (down && g.fine) { V3 s; begun = pressed = true; const double foot = plan::FootOf(hit, pieces, kinds); start = { hit.at.x, d.at[1], hit.at.z }; if (plan::Level(View(), d.at[1], REACH, &s)) { s.y = foot; s = plan::Corner(s, 0, pieces, kinds, nullptr, false); start.x = s.x; start.z = s.z; } first = { d.yaw, foot, 0 }; }
        else if (up && pressed) { if (g.fine) Put(d); Drop(); }      // no drag: over all of it
        else if (!pressed) begun = false; return;
    }
    if (begun) { if (up) pressed = false; Say(say, n, "Click on the opposite corner"); lines.push_back({ { start, start + V3{ 0, 1, 0 } }, 0xFFFFFF }); return; }
    if (!hits) return; at = hit.at; at.y = plan::FootOf(hit, pieces, kinds); if (!free_) at = plan::Corner(at, 0, pieces, kinds, nullptr, false);
    lines.push_back({ { at, at + V3{ 0, 1, 0 } }, 0xFFFFFF }); Say(say, n, "Drag from corner to corner. R turns it"); if (down) { begun = pressed = true; start = first = at; }
}
// Roads and lines along a way, as on the board
static void DrawWay(const Thing& t, Ghosts& g, char* say, size_t n, bool down, bool right) {
    const Piece d = plan::Draft(Hand(t), t); std::vector<plan::Dot> q = clicked; if (hits && (q.empty() || std::hypot(q.back().x - hit.at.x, q.back().z - hit.at.z) > .5)) q.push_back({ hit.at.x, hit.at.z });
    const plan::Course c = plan::Way(t, d, right ? clicked : q, pieces, kinds, host::ground, 1.5); uint32_t last = 0; g.fine = !c.off;
    for (const plan::Along& a : c.p) { const uint32_t i = PutPoint(g.p, t, a.x, a.y, a.z); if (last) { Piece l = d; l.id = 0; l.ends = { last, i }; g.p.Add(l); } last = i; }
    if (c.off) Say(say, n, "That is off the map"); else if (clicked.empty()) Say(say, n, "Click where it starts, then along its way"); else if (!c.say.empty()) snprintf(say, n, "%s. Right click to finish", c.say.c_str()); else snprintf(say, n, "%.0f m. Right click to finish", c.length);
    if (down && hits && std::isfinite(host::ground(hit.at.x, hit.at.z)) && (clicked.empty() || std::hypot(clicked.back().x - hit.at.x, clicked.back().z - hit.at.z) > .5)) clicked.push_back({ hit.at.x, hit.at.z });
    if (right) { if (clicked.empty()) { TakeSlot(-1); return; } if (clicked.size() > 1 && !c.off && c.p.size() > 1) Edit([&] { plan::Pen p = Hand(t); plan::Lay(p, t, c); }); else if (c.off) host::ml->Toast("Part of that is off the map"); clicked.clear(); }
}
// Walls, roads, curbs and lines as a rectangle, a circle or an arc
static bool Bends(const Thing& t) { return t.shape != Shape::thing && !t.join && !t.run; }
static float Base(V3 at) { const Piece* b = plan::Under(at, pieces, kinds); return b ? b->yaw : 0; }      // which way the sides run: as the foundation or the floor there
static void DrawSweep(const Thing& t, Ghosts& g, char* say, size_t n, bool down, bool up, bool right) {
    using plan::Sweep; if (right) { if (dots.empty()) TakeSlot(-1); else dots.clear(); pressed = false; return; }
    plan::Pen p = Hand(t); const Piece d = plan::Draft(p, t); const bool free_ = ImGui::GetIO().KeyAlt, first_ = dots.empty(); const size_t want = plan::Clicks(sweep); V3 at; bool ok = false;
    if (t.upright) {
        const double in = sweep == Sweep::circle ? 0 : plan::Extent(t, d).w / 2;
        if (first_) { if (hits) { at = hit.at; at.y = plan::FootOf(hit, pieces, kinds); ok = true; } } else { ok = plan::Level(View(), dots[0].y, REACH, &at); at.y = dots[0].y; }
        if (ok && (first_ || sweep == Sweep::box || (sweep == Sweep::arc && dots.size() == 1))) at = plan::Corner(at, in, pieces, kinds, nullptr, free_);
    } else if (hits) { at = hit.at; ok = true; if (!free_) { at.x = std::round(at.x * 4) / 4; at.z = std::round(at.z * 4) / 4; } if (!first_) at.y = dots[0].y; }
    if (!ok) { Say(say, n, first_ ? "Point at the ground, or at a floor" : "Look down at where it ends"); return; }
    if (sweep == Sweep::circle && !first_ && !free_) { const double r = std::hypot(at.x - dots[0].x, at.z - dots[0].z), to = std::max(.5, std::round(r * 4) / 4); if (r > .05) { at.x = dots[0].x + (at.x - dots[0].x) * to / r; at.z = dots[0].z + (at.z - dots[0].z) * to / r; } }
    std::vector<V3> v = dots; v.push_back(at); lines.push_back({ { at, at + V3{ 0, 1, 0 } }, 0xFFFFFF }); const float yaw = Base(v[0]); plan::Outline o;
    if (v.size() == want) o = plan::Trace(sweep, v, yaw, t.upright ? 1.2 : 3, t.upright ? 8 : 32);
    if (v.size() < want || o.p.size() < 2) {
        if (v.size() == 2 && want == 3) lines.push_back({ { v[0], v[1] }, 0xFFFFFF });
        Say(say, n, sweep == Sweep::circle ? (first_ ? "Click in the middle of it" : "Click how wide it is") : sweep == Sweep::box ? (first_ ? "Click on a corner, or drag to the opposite one" : "Click on the opposite corner") : first_ ? "Click where it starts" : v.size() == 2 ? "Click where it ends" : "Click how far it bends");
    } else {
        const size_t c = o.p.size(); std::string why; const double half = plan::Wide(t, d) / 2;
        if (t.upright) for (size_t i = 0; i + (o.closed ? 0 : 1) < c; i++) Between_(g, d, t, o.p[i], o.p[(i + 1) % c]);
        else {
            if (t.shape == Shape::road && o.r > 0 && o.r < half + 1) { g.fine = false; why = "Too tight for a road this wide"; }
            for (const auto& w : plan::Ways(sweep, v, yaw)) { const plan::Course q = plan::Way(t, d, w, pieces, kinds, host::ground, .3); if (q.off) { g.fine = false; why = "Part of that is off the map"; } uint32_t was = 0; for (const plan::Along& a : q.p) { const uint32_t i = PutPoint(g.p, t, a.x, a.y, a.z); if (was) { Piece l = d; l.id = 0; l.ends = { was, i }; g.p.Add(l); } was = i; } }
        }
        if (!g.fine) Say(say, n, why.c_str()); else if (sweep == Sweep::circle) snprintf(say, n, "%.2f m across, %.0f m around", 2 * o.r, o.m); else if (sweep == Sweep::box) snprintf(say, n, "%.2f x %.2f m", std::hypot(o.p[1].x - o.p[0].x, o.p[1].z - o.p[0].z), std::hypot(o.p[2].x - o.p[1].x, o.p[2].z - o.p[1].z)); else snprintf(say, n, "%.1f m long", o.m);
        if ((down || (up && pressed && o.m > 2)) && g.fine) {
            int done = 0; Edit([&] { plan::Pen q = Hand(t); done = t.upright ? plan::Enclose(q, t, o, &why) : plan::LayAll(q, t, plan::Ways(sweep, v, yaw), &why); }); if (!done) host::ml->Toast(why.c_str()); dots.clear(); pressed = false; return;
        }
    }
    if (down && dots.size() + 1 < want) { dots.push_back(at); pressed = dots.size() == 1 && want == 2; } else if (up) pressed = false;
}
// Pipes and wires: from place to place along what one points at, with square corners. Alt: straight
static void DrawRun(const Thing& t, Ghosts& g, char* say, size_t n, bool down, bool right) {
    const Piece d = plan::Draft(Hand(t), t); V3 out, at = hits ? plan::Beside(t, hit, pieces, kinds, &out) : V3{};
    if (hits) for (const auto& [id, p] : pieces.All()) if (p.type == plan::POINT && p.layer == t.layer) { const V3 q{ p.at[0], p.at[1], p.at[2] }, e = q - at; if (plan::Dot3(e, e) < .04) at = q; }      // on from one that ends there
    std::vector<V3> v = dots; if (hits) { if (v.empty()) v.push_back(at); else { const auto s = plan::Square(v.back(), at, Base(v.back()), ImGui::GetIO().KeyAlt, leans, out); v.insert(v.end(), s.begin() + 1, s.end()); } }
    const std::vector<V3>& now = right ? dots : v; double m = 0; uint32_t was = 0; for (size_t i = 0; i < now.size(); i++) { const uint32_t id = PutPoint(g.p, t, now[i].x, now[i].y, now[i].z); if (was) { Piece l = d; l.id = 0; l.ends = { was, id }; g.p.Add(l); const V3 e = now[i] - now[i - 1]; m += std::sqrt(plan::Dot3(e, e)); } was = id; }
    if (dots.empty()) Say(say, n, "Click where it starts, on a wall, a floor or a ceiling"); else snprintf(say, n, "%.1f m. Right click to finish", m);
    if (down && hits && (dots.empty() || v.size() > dots.size())) { dots = v; leans = out; }
    if (right) { if (dots.empty()) { TakeSlot(-1); return; } std::string why; if (dots.size() > 1) Edit([&] { plan::Pen p = Hand(t); plan::LayRun(p, t, dots, &why); }); if (!why.empty()) host::ml->Toast(why.c_str()); dots.clear(); }
}
// A line from one thing to the next, for kinds whose mod says what it may join
static void DrawJoin(const Thing& t, Ghosts& g, char* say, size_t n, bool down, bool right) {
    if (right) { if (from) from = 0; else TakeSlot(-1); return; }
    const uint32_t at = plan::Toward(View(), pieces, kinds, REACH, [&](const Piece& p) { return p.ends.empty() && p.type != plan::POINT && p.id != from && Here(p) && t.join(pieces.Get(from), p, nullptr); });
    const Piece *f = pieces.Get(from), *o = pieces.Get(at); if (o) world::Mark(at, 0xFFFFFF);
    if (!f) Say(say, n, o ? "Click to start here" : "Point at the one it starts at");
    else {
        Piece d = plan::Draft(Hand(t), t); d.ends = { from, at }; std::string s; if (o && t.facts) for (const plan::Fact& a : t.facts(d)) s += a.title + " " + a.text + ". ";
        const V3 b = o ? V3{ o->at[0], o->at[1], o->at[2] } : hits ? hit.at : V3{ f->at[0], f->at[1], f->at[2] }; std::string why; const Piece* wrong = !o && hit.piece != from ? pieces.Get(hit.piece) : nullptr; if (wrong && wrong->ends.empty()) t.join(f, *wrong, &why);
        const double hf = plan::Extent(*host::KindOf(*f), *f).h, ho = o ? plan::Extent(*host::KindOf(*o), *o).h : 0; lines.push_back({ { { f->at[0], f->at[1] + hf, f->at[2] }, { b.x, b.y + ho, b.z } }, why.empty() ? kinds.Paint(d) : 0xFF3020 }); g.fine = why.empty();
        if (!why.empty()) Say(say, n, why.c_str()); else snprintf(say, n, "%.0f m. %sClick the next one. Right click to finish", std::hypot(f->at[0] - b.x, f->at[2] - b.z), s.c_str());
    }
    if (down && at) { if (!from) from = at; else { std::string why; bool ok = false; const uint32_t a = from; Edit([&] { plan::Pen p = Hand(t); ok = plan::String(p, t, a, at, &why) != 0; }); if (!ok && !why.empty()) host::ml->Toast(why.c_str()); if (ok || why.empty()) from = at; } }
}
// All the rest: it stands, hangs or sits where one points. Dragging makes a row, or a bigger area of what lies flat
static void DrawThing(const Thing& t, Ghosts& g, char* say, size_t n, bool down, bool up, bool right) {
    if (right) { if (begun) Drop(); else TakeSlot(-1); return; } if (!hits) { if (up) begun = pressed = false; return; }
    plan::Pen p = Hand(t); Piece d = plan::Draft(p, t); d.yaw = Turned(t); std::string why; const bool rows = !t.opening && !t.on_wall && !t.on_ceiling;
    if (begun && rows && std::hypot(hit.at.x - start.x, hit.at.z - start.z) > std::max(1., std::min(t.w, t.l) * .75)) {
        const plan::Dot a{ start.x, start.z }, b{ hit.at.x, hit.at.z }; const auto run = plan::Flat(t) ? plan::Fill(t, a, b, pieces, .6) : plan::Row(t, a, b, d.yaw, pieces, .6);
        for (size_t i = 0; i < run.size() && i < 400; i++) { Piece q = d; q.at[0] = run[i].x; q.at[2] = run[i].z; q.yaw = run[i].yaw; const plan::Size e = plan::Extent(t, q); q.at[1] = plan::Foot(t, run[i], pieces, kinds, host::ground, 0, &e); if (std::isfinite(q.at[1])) g.p.Add(q); else g.fine = false; }
        if (g.fine) snprintf(say, n, "%d of them, %.0f m", (int)run.size(), std::hypot(b.x - a.x, b.z - a.z)); else Say(say, n, "Part of that is off the map");
        if (up) { if (g.fine) Edit([&] { plan::Pen q = Hand(t); if (plan::Flat(t)) plan::StandPad(q, t, run, &why); else plan::StandRow(q, t, run, &why); }); if (!why.empty()) host::ml->Toast(why.c_str()); Drop(); } return;
    }
    const double high = plan::Extent(t, d).h; g.fine = plan::Aimed(p, t, &d, hit, &why); reached = g.fine && plan::Extent(t, d).h != high ? plan::Extent(t, d).h : NAN; if (!g.fine) { d.at[0] = hit.at.x; d.at[1] = hit.at.y; d.at[2] = hit.at.z; Say(say, n, why.c_str()); } if (g.fine || !t.cover) g.p.Add(d);
    if (down) { begun = true; start = hit.at; } else if (up && begun) { Drop(); if (g.fine) Edit([&] { plan::Pen q = Hand(t); if (plan::Flat(t)) { plan::StandPad(q, t, { { d.at[0], d.at[2], d.yaw } }, &why); return; } plan::Raise(q, t, d, &why); }); if (!why.empty()) host::ml->Toast(why.c_str()); }
}
// Something that is there already, taken up to be put elsewhere
static void Move(const Piece& was, const Thing& t, Ghosts& g, char* say, size_t n, bool down, bool right) {
    if (right) { Drop(); return; } if (!hits) return; plan::Pen p = Hand(t); p.own = !plan::OnFloor(t, was, pieces, kinds); Piece d = was; d.yaw = (float)std::remainder(was.yaw + Turned(t), 2 * PI); std::string why;
    if (t.on_top) { d = was; g.fine = plan::Roofed(p, t, &d, hit, turns & 1, &why); }
    else if (t.spread) { const plan::Size e = plan::Extent(t, was); g.fine = plan::Laid(p, t, &d, { hit.at, d.yaw, e.w, e.l }, &why); }
    else g.fine = plan::Aimed(p, t, &d, hit, &why);
    if (g.fine) g.p.Add(d); Say(say, n, g.fine ? "Click to put it here. Right click leaves it where it was" : why.c_str()); world::Mark(was.id, 0xFFB020); if (!down || !g.fine) return;
    bool tied = t.spread && !t.on_top; for (const auto& [id, l] : pieces.All()) tied |= std::count(l.ends.begin(), l.ends.end(), was.id) != 0; const uint32_t id = was.id; const double dx = d.at[0] - was.at[0], dz = d.at[2] - was.at[2]; const float dy = d.yaw - was.yaw;
    Edit([&] { if (tied) { plan::Pen q = host::Pen(); plan::Shift(q, { id }, dx, dz, dy); } else if (Piece* q = pieces.Edit(id)) { std::copy(d.at, d.at + 3, q->at); q->yaw = d.yaw; q->more = d.more; } }); Drop(); turns = 0;
}

static void Adjust(const Thing& t, int way) {                      // the option that is picked, of what is in hand or of what one looks at
    const auto o = Options(t); if (o.empty()) return; const plan::Option& s = *o[(size_t)option % o.size()];
    if (Held() && !moving) { const bool high = t.climb && s.key == "height"; const double v = std::clamp((high && std::isfinite(reached) ? reached : plan::Set(t, plan::Draft(Hand(t), t), s.key)) + way * s.step, s.least, s.most); own_height |= high; reached = NAN; host::settings[t.type].Set(s.key, v); return; }
    const uint32_t id = moving ? moving : hit.piece; const Piece* p = pieces.Get(id); if (!p) return; static uint32_t had = 0; static unsigned change = 0; static double when = 0; const bool on = had == id && change == pieces.Changes() && ImGui::GetTime() - when < 2; const size_t undos = history.Undos();
    const double v = std::clamp(plan::Set(t, *p, s.key) + way * s.step, s.least, s.most); Edit([&] { if (Piece* q = pieces.Edit(id)) q->more.Set(s.key, v); }); if (on && history.Undos() > undos) history.Merge(); had = id; change = pieces.Changes(); when = ImGui::GetTime();
}

// ---- what is on the screen
static void Plate(ImDrawList* dl, float x, float y, const char* s, float size, ImU32 c = paper::kInk) { const float k = paper::S(); paper::Font f(paper::fBold, size); const ImVec2 z = ImGui::CalcTextSize(s), p(std::floor(x - z.x / 2), std::floor(y)); dl->AddRectFilled(ImVec2(p.x - 9 * k, p.y - 3 * k), ImVec2(p.x + z.x + 9 * k, p.y + z.y + 3 * k), paper::Col(paper::kPaper, .94f)); dl->AddText(p, c, s); }
static std::string Values(const Thing& t, const Piece& p, bool pick) { std::string v; const auto o = Options(t); for (size_t i = 0; i < o.size(); i++) { char s[96]; const bool on = pick && i == (size_t)option % o.size(); const double is = plan::Set(t, p, o[i]->key); if (t.cover && o[i]->key == "up" && is <= 0) snprintf(s, sizeof s, "%s%s%s the top%s", v.empty() ? "" : "    ", on ? "[ " : "", o[i]->title.c_str(), on ? " ]" : ""); else snprintf(s, sizeof s, "%s%s%s %g%s%s%s", v.empty() ? "" : "    ", on ? "[ " : "", o[i]->title.c_str(), is, o[i]->unit.empty() ? "" : " ", o[i]->unit.c_str(), on ? " ]" : ""); v += s; } return v; }
static void Bill(ImVec2 size, float y) {
    const float k = paper::S(), w = 330 * k; ImGui::SetNextWindowPos(ImVec2(size.x - w - 14 * k, y)); ImGui::SetNextWindowSize(ImVec2(w, 0)); ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0), ImVec2(w, size.y - 260 * k)); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * k, 12 * k));
    if (ImGui::Begin("##planner_bill", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBackground)) {
        ImDrawList* dl = ImGui::GetWindowDrawList(); const ImVec2 a = ImGui::GetWindowPos(), s = ImGui::GetWindowSize(); dl->PushClipRectFullScreen(); paper::Paper(dl, a, ImVec2(a.x + s.x, a.y + s.y)); dl->PopClipRect();
        static std::vector<host::Line> v; static unsigned of = ~0u; if (of != pieces.Changes() || fresh) { of = pieces.Changes(); v = host::Materials(""); }
        const float in = ImGui::GetContentRegionAvail().x; auto Two = [&](const char* l, const char* r) { paper::Font f(paper::fLabel, 16); const ImVec2 p = ImGui::GetCursorScreenPos(); dl->AddText(p, paper::kInk, l); dl->AddText(ImVec2(p.x + in - ImGui::CalcTextSize(r).x, p.y), paper::kInk, r); ImGui::Dummy(ImVec2(in, 19 * k)); };
        paper::Sub("Materials"); double cost = 0; char b[48]; if (v.empty()) paper::Dim("Nothing is planned yet"); for (const host::Line& l : v) { snprintf(b, sizeof b, l.amount >= 100 || l.amount == std::floor(l.amount) ? "%.0f" : "%.1f", std::ceil(l.amount * 10 - 1e-6) / 10); Two(l.title.c_str(), b); cost += std::max(0., l.cost); }
        if (!v.empty()) { std::string c = std::to_string(std::llround(cost)); for (int i = (int)c.size() - 3; i > 0; i -= 3) c.insert((size_t)i, ","); Two("Costs about", ("$" + c).c_str()); }
        const auto& w2 = host::Warnings(); if (!w2.empty()) { paper::Sub("Look out for"); for (size_t i = 0; i < w2.size() && i < 8; i++) paper::Note(w2[i].text.c_str()); }
    }
    ImGui::End(); ImGui::PopStyleVar();
}
static void Undo(bool back_) { if (back_ && things::On() && things::Undo()) return; if (back_) history.Undo(pieces); else history.Redo(pieces); Drop(); }
static void Floors(int way) { shown = std::clamp(std::min(shown, top) + way, 0, top); if (shown == top) shown = 99; world::Again(); }
static bool Lit(const menu::Sub& s) { for (const plan::Slot& o : s.slots) if (const Thing* t = bars::Kind(o); t && plan::Place(*t) == s.path && !host::hidden.count(t->layer)) return !host::hidden.count(s.path); return false; }
static void Light(const menu::Sub& s, bool on) { if (on) { host::hidden.erase(s.path); for (const plan::Slot& o : s.slots) if (const Thing* t = bars::Kind(o)) host::hidden.erase(t->layer); } else host::hidden.insert(s.path); }
// What one sees: each tab of the menu that has something planned, and the storeys
static bool Layers(ImVec2 all, float y) {
    const float k = paper::S(), w = 330 * k; ImGui::SetNextWindowPos(ImVec2(all.x - w - 14 * k, y)); ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0), ImVec2(w, all.y - y - 240 * k)); ImGui::SetNextWindowSize(ImVec2(w, 0)); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * k, 12 * k)); bool over = false;
    if (ImGui::Begin("##planner_layers", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | (list ? 0 : ImGuiWindowFlags_NoInputs))) {
        ImDrawList* dl = ImGui::GetWindowDrawList(); const ImVec2 a = ImGui::GetWindowPos(), z = ImGui::GetWindowSize(); dl->PushClipRectFullScreen(); paper::Paper(dl, a, ImVec2(a.x + z.x, a.y + z.y)); dl->PopClipRect(); over = ImGui::IsMouseHoveringRect(a, ImVec2(a.x + z.x, a.y + z.y), false);
        std::map<std::string, int> many; for (const auto& [id, p] : pieces.All()) if (const Thing* t = host::KindOf(p); t && !t->hidden) many[plan::Place(*t)]++;
        const float in = ImGui::GetContentRegionAvail().x; auto Row = [&](const char* id, const std::string& title, const char* right, bool lit, float left, bool head) {
            ImGui::PushID(id); const ImVec2 p = ImGui::GetCursorScreenPos(); const float h = 24 * k; const bool click = ImGui::InvisibleButton("##l", ImVec2(in, h)); if (ImGui::IsItemHovered()) dl->AddRectFilled(p, ImVec2(p.x + in, p.y + h), paper::Col(paper::kInk, .1f)); ImGui::PopID();
            const float b = 13 * k; const ImVec2 q(p.x + left, p.y + (h - b) / 2); if (lit) dl->AddRectFilled(ImVec2(q.x + 3 * k, q.y + 3 * k), ImVec2(q.x + b - 3 * k, q.y + b - 3 * k), paper::kInk); paper::Frame(dl, q, ImVec2(q.x + b, q.y + b), paper::Px(1.5f), paper::kInk);
            paper::Font f(head ? paper::fBold : paper::fLabel, 16); const ImVec2 s = ImGui::CalcTextSize(title.c_str()); const ImU32 c = paper::Col(paper::kInk, lit ? 1.f : .5f); dl->AddText(ImVec2(q.x + b + 8 * k, p.y + (h - s.y) / 2), c, title.c_str()); const float r = ImGui::CalcTextSize(right).x; dl->AddText(ImVec2(p.x + in - r, p.y + (h - s.y) / 2), c, right); return click;
        };
        paper::Sub("Layers"); bool any = false; for (const menu::Group& g : menu::All()) {
            std::vector<const menu::Sub*> v; for (const menu::Sub& s : g.subs) if (many.count(s.path) && !s.bar) v.push_back(&s); if (v.empty()) continue; any = true;
            const bool lit = std::any_of(v.begin(), v.end(), [](const menu::Sub* s) { return Lit(*s); }); if (Row(g.id.c_str(), g.title, "", lit, 0, true)) { for (const menu::Sub* s : v) Light(*s, !lit); host::ViewChanged(); world::Again(); }
            for (const menu::Sub* s : v) { char n[16]; snprintf(n, sizeof n, "%d", many[s->path]); if (Row(s->path.c_str(), s->title, n, Lit(*s), 20 * k, false)) { Light(*s, !Lit(*s)); host::ViewChanged(); world::Again(); } }
        }
        if (!any) paper::Dim("Nothing is planned yet");
        if (top > 0) { paper::Sub("Stories"); for (int i = top; i >= 0; i--) { char t[48]; if (i) snprintf(t, sizeof t, "Up to story %d", i + 1); else Say(t, sizeof t, "Ground floor only"); if (Row(t, i == top ? "All of them" : t, "", std::min(shown, top) == i, 0, false)) { shown = i == top ? 99 : i; world::Again(); } } }
        if (!host::sheets.empty()) { paper::Sub("What the customer wants"); for (const auto& [id, s] : host::sheets) { const bool lit = !host::hidden_sheets.count(id); if (Row(("s" + id).c_str(), s.title, "", lit, 0, false)) { if (lit) host::hidden_sheets.insert(id); else host::hidden_sheets.erase(id); host::ViewChanged(); world::Again(); } } }
        if (host::Drawings().size() > 1) { paper::Sub("Drawings"); for (const std::string& d : host::Drawings()) { const bool lit = !host::hidden_drawings.count(d); if (Row(("d" + d).c_str(), d, d == host::drawing ? "in use" : "", lit, 0, false)) { if (lit) host::hidden_drawings.insert(d); else host::hidden_drawings.erase(d); world::Again(); } } }
    }
    ImGui::End(); ImGui::PopStyleVar(); return list && over;
}
static void Things() { const bool on = !things::On(); TakeSlot(-1); things::Set(on); if (things::On()) list = false; }
// The strip at the top: what one does all the time, to click on or to be reminded of its key. true: the mouse is on it
static bool Strip(ImDrawList* dl, ImVec2 all, float* foot) {
    const float k = paper::S(), h = menu::WordHigh(), pad = 5 * k; static float w = 0; const ImVec2 a(std::floor(all.x - w - 14 * k), std::floor(14 * k)); const ImVec2 b(a.x + w, a.y + h + 2 * pad); paper::Paper(dl, a, b); float x = a.x + pad; const float y = a.y + pad; bool stop = false;
    if (menu::Word(dl, &x, y, "Mouse", "E", list, list)) { list = false; Drop(); }
    if (menu::Word(dl, &x, y, "Move things", "F", things::On(), list)) Things();
    if (menu::Word(dl, &x, y, "Undo", "Ctrl Z", false, list, things::On() || history.Undos() > 0)) Undo(true); if (menu::Word(dl, &x, y, "Redo", "Ctrl Y", false, list, history.Redos() > 0)) Undo(false);
    if (menu::Word(dl, &x, y, "Layers", "L", layers, list)) { layers = !layers; if (layers) bill = false; } if (menu::Word(dl, &x, y, "Materials", "M", bill, list)) { bill = !bill; if (bill) layers = false; }
    if (menu::Word(dl, &x, y, host::no_trees ? "Show trees" : "Hide trees", "V", false, list)) host::Trees(); if (menu::Word(dl, &x, y, "Story down", "PgDn", false, list, top > 0 && std::min(shown, top) > 0)) Floors(-1); if (menu::Word(dl, &x, y, "Story up", "PgUp", false, list, shown < top)) Floors(1);
    if (menu::Word(dl, &x, y, "Stop", "Esc", false, list)) stop = true;
    w = x + pad - a.x; *foot = b.y + 10 * k; const bool over = list && ImGui::IsMouseHoveringRect(a, b, false); if (stop) Show(false); return over;
}

void Window(uintptr_t site) {
    MLImGui m; if (open_ && (host::map.empty() || site != host::site)) Show(false);
    if (!host::ml->ImGui(&m)) return; Keys(m); if (!open_) return;
    if (site_ && !plan::PlotOf(pieces, site_, &plot)) { Show(false); return; }      // it was undone
    paper::Begin(m); static bool words = false; if (!words) { words = true; ImTextInitClassifiers(); }      // see board.cpp
    if (const bool now = Asks(); now != asked) { asked = now; Drop(); escape::Hold(!asked, true); if (asked) { world::Ghost(nullptr, true); world::Lines({}); world::Mark(0, 0); } }
    if (asked) { fresh = true; speed = {}; game::Fly(host::site, &eye); return; }      // nothing of ours is in the way, and the view stays where it is
    ImGuiIO& io = ImGui::GetIO(); const float k = paper::S(); const ImVec2 all = io.DisplaySize, mid(std::floor(all.x / 2), std::floor(all.y / 2)); ImGui::SetNextFrameWantCaptureKeyboard(true);
    Look(); Fly(); lines.clear(); world::Mark(0, 0);
    if (counted != pieces.Changes()) { counted = pieces.Changes(); storeys.clear(); top = 0; for (const auto& [id, p] : pieces.All()) if (const Thing* t = host::KindOf(p); t && (p.ends.empty() || t->upright)) top = std::max(top, storeys[id] = plan::Storey(p, pieces, kinds)); world::Again(); }
    hits = plan::Cast(View(), pieces, kinds, host::ground, REACH, Here, &hit); if (!hits) hit = {};

    ImGui::SetNextWindowPos(ImVec2(0, 0)); ImGui::SetNextWindowSize(all); if (fresh) ImGui::SetNextWindowFocus(); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    if (ImGui::Begin("##planner_3d", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav)) {
        ImDrawList* dl = ImGui::GetForegroundDrawList(); const bool look = !list && !fresh; auto Key = [&](ImGuiKey key) { return look && ImGui::IsKeyPressed(key, false); }; char say[220] = ""; Ghosts g; const bool belt = !game::CanHideHud(); static float menu_top = 0;
        // the menu
        if (const int i = escape::Number(); i >= 0) { menu::Number(i); Fresh(); if (Held() || menu::Held()) list = false; } if (Key(ImGuiKey_H)) TakeSlot(-1);
        if (look && io.MouseWheel != 0 && !io.KeyCtrl && !things::On()) { menu::Step(io.MouseWheel > 0 ? -1 : 1); Fresh(); }
        if (!fresh && ImGui::IsKeyPressed(ImGuiKey_Tab, false)) { menu::Next(io.KeyShift ? -1 : 1); Fresh(); }
        if (!fresh && !io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Q, false)) { menu::NextGroup(io.KeyShift ? -1 : 1); Fresh(); }
        if (!fresh && !io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_E, false)) { list = !list; Drop(); } if (!fresh && ImGui::IsKeyPressed(ImGuiKey_M, false)) { bill = !bill; if (bill) layers = false; } if (!fresh && ImGui::IsKeyPressed(ImGuiKey_L, false)) { layers = !layers; if (layers) bill = false; } if (Key(ImGuiKey_V)) host::Trees();
        if (!fresh && !io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F, false)) Things();
        if (Key(ImGuiKey_G)) if (const Thing* t = Held(); t && Bends(*t)) { sweep = (plan::Sweep)(((int)sweep + (io.KeyShift ? -1 : 1) + 4) % 4); Drop(); }
        if (!fresh && io.KeyCtrl && (ImGui::IsKeyPressed(ImGuiKey_Z) || ImGui::IsKeyPressed(ImGuiKey_Y))) Undo(ImGui::IsKeyPressed(ImGuiKey_Z) && !io.KeyShift);
        if (!fresh && ImGui::IsKeyPressed(ImGuiKey_PageDown, false)) Floors(-1); if (!fresh && ImGui::IsKeyPressed(ImGuiKey_PageUp, false)) Floors(1);
        const bool down = look && ImGui::IsMouseClicked(0), up = look && ImGui::IsMouseReleased(0), right = look && ImGui::IsMouseClicked(1); const int way = io.KeyShift ? -1 : 1;
        if (Key(ImGuiKey_T)) option++;
        const Piece* at = pieces.Get(hit.piece); const Thing* of = at ? host::KindOf(*at) : nullptr;
        if (look && ImGui::IsMouseClicked(2) && !things::On() && of && !of->hidden) { host::settings[of->type] = {}; for (const plan::Option& o : of->options) host::settings[of->type].Set(o.key, plan::Set(*of, *at, o.key)); TakeKind(of->type); }
        const plan::Slot* held = loose.empty() && !moving ? menu::Held() : nullptr; const plan::Slot kept = held ? *held : plan::Slot{}; const plan::Slot* slot = held ? &kept : nullptr; bars::Bar* bar = menu::Up(); const bool tool = bar && slot && slot->type.empty() && !slot->title.empty();
        const Thing* t = Held(); if (Key(ImGuiKey_R)) { if (tool) { if (bar->turn) host::Try(bar->id, "turn", [&] { bar->turn(bar->hand, way); }); } else turns += way; }
        if (look && io.MouseWheel != 0 && io.KeyCtrl) if (const Thing* o = t ? t : of) Adjust(*o, io.MouseWheel > 0 ? 1 : -1);
        if ((Key(ImGuiKey_X) || Key(ImGuiKey_Delete)) && at && !things::On()) { const uint32_t id = at->id; Edit([&] { plan::Pen p = host::Pen(); plan::Clear(p, { id }); }); Drop(); at = nullptr; of = nullptr; t = Held(); hit = {}; hits = false; }

        if (t && !list && at && !Firm(*at)) { hits = plan::Cast(View(), pieces, kinds, host::ground, REACH, Firm, &hit); if (!hits) hit = {}; }      // through the wires, to the wall behind them
        std::string real; if (list) {} else if (things::On()) {
            std::string s; at = nullptr; of = nullptr; const int turn = (Key(ImGuiKey_R) ? way : 0) + (look && io.MouseWheel != 0 ? (io.MouseWheel > 0 ? 1 : -1) : 0);
            g.fine = things::Point(View(), REACH, down, right, turn, &lines, &s, &real); Say(say, sizeof say, s.c_str());
        } else if (tool) {
            PlanAim a; Aim(&a); bool fine = true; const int s = bar->hand; const std::string id = bar->id; if (bar->aim) host::Try(id, "aim", [&] { fine = bar->aim(s, &a, say, (int)sizeof say) != 0; }); say[sizeof say - 1] = 0;
            if (bar->use && ((down && fine) || right)) Edit([&] { host::Try(id, "use", [&] { bar->use(s, &a, right ? 1 : 0); }); });
        } else if (const Piece* was = moving ? pieces.Get(moving) : nullptr; was && t) { const Piece copy = *was; Move(copy, *t, g, say, sizeof say, down, right); }
        else if (t) {
            if (t->run) DrawRun(*t, g, say, sizeof say, down, right); else if (sweep != plan::Sweep::line && Bends(*t)) DrawSweep(*t, g, say, sizeof say, down, up, right); else if (t->shape == Shape::line && t->join) DrawJoin(*t, g, say, sizeof say, down, right); else if (t->upright) DrawWall(*t, g, say, sizeof say, down, up, right); else if (t->shape != Shape::thing) DrawWay(*t, g, say, sizeof say, down, right); else if (t->spread) DrawArea(*t, g, say, sizeof say, down, up, right); else DrawThing(*t, g, say, sizeof say, down, up, right);
        } else {
            if (of) { world::Mark(at->id, 0xFFFFFF); if (at->ends.empty()) Say(say, sizeof say, "Click to move it, X removes it"); else Say(say, sizeof say, "X removes it"); }
            else Say(say, sizeof say, "E: the mouse, to pick something from the menu");
            if (down && of && at->ends.empty()) { moving = at->id; turns = 0; }
        }
        if (site_) {
            if (g.fine) for (const auto& [id, p] : g.p.All()) if (!plan::Within(plot, p, g.p, kinds)) { g.fine = false; Say(say, sizeof say, "That is outside the site"); break; }
            for (const plan::Edge& e : plan::Border(plot, host::ground)) lines.push_back({ e, 0xFF8020 });
        }
        world::Ghost(&g.p, g.fine); world::Lines(lines);

        // the crosshair and the words. The game's own belt is out of sight. Where it cannot be, it stays below our menu
        if (!list) { const ImU32 c = g.fine ? IM_COL32(255, 255, 255, 235) : IM_COL32(255, 70, 50, 255); const float r = 10 * k; for (int i = 0; i < 2; i++) { const float w = i ? 2 * k : 4 * k; const ImU32 q = i ? c : IM_COL32(0, 0, 0, 130); dl->AddLine(ImVec2(mid.x - r, mid.y), ImVec2(mid.x + r, mid.y), q, w); dl->AddLine(ImVec2(mid.x, mid.y - r), ImVec2(mid.x, mid.y + r), q, w); } }
        if (*say) Plate(dl, mid.x, mid.y + 34 * k, say, 17, g.fine ? paper::kInk : paper::kRed);
        const Thing* now = Held(); const float y = all.y - (belt ? 72 : 12) * k; std::string name = !real.empty() ? real : tool ? bars::Title(*slot) : now ? now->title : slot && !bars::Empty(*slot) ? bars::Title(*slot) : of ? of->title : ""; const Thing* set = now ? now : of; std::string values;
        if (!tool && set) { at = pieces.Get(moving ? moving : hit.piece); if (now && !moving) { Piece d = plan::Draft(Hand(*set), *set); if (std::isfinite(reached)) d.more.Set("height", reached); values = Values(*set, d, true); } else if (at) values = Values(*set, *at, true); }
        const Thing* bends = now && !moving && Bends(*now) ? now : nullptr; float up_ = menu_top ? menu_top : y - 150 * k; bool click_away = list && ImGui::IsMouseClicked(0);
        if (bends) {                                               // how it is drawn
            static float w = 0; const float h = menu::WordHigh(); static const char* const N[] = { "Line", "Rectangle", "Circle", "Arc" }; const ImVec2 a(std::floor(mid.x - w / 2), std::floor(up_ - h - 14 * k)); paper::Paper(dl, a, ImVec2(a.x + w, a.y + h + 6 * k)); float x = a.x + 3 * k;
            for (int i = 0; i < 4; i++) if (menu::Word(dl, &x, a.y + 3 * k, N[i], i == ((int)sweep + 1) % 4 ? "G" : "", (int)sweep == i, list)) { sweep = (plan::Sweep)i; Drop(); list = false; click_away = false; } w = x + 3 * k - a.x; up_ = a.y;
        }
        const menu::Said m2 = menu::Draw(mid.x, y, all.x - 40 * k, list); menu_top = m2.top; if (m2.took) { Fresh(); list = false; }
        if (m2.on) { const Thing* t2 = bars::Kind(*m2.on); name = bars::Title(*m2.on); values = t2 ? t2->about : ""; if (!m2.on->type.empty()) Plate(dl, mid.x, up_ - 100 * k, menu::Favorite(m2.on->type) ? "Right click takes it out of your favorites" : "Right click puts it in your favorites", 14); }
        if (list && name.empty() && values.empty()) Plate(dl, mid.x, up_ - 34 * k, "Pick a piece, then click in the world to build. Hold the right button to look around", 16);
        if (!values.empty()) Plate(dl, mid.x, up_ - 34 * k, values.c_str(), 16); if (!name.empty()) Plate(dl, mid.x, up_ - 66 * k, name.c_str(), 21);
        float foot = 0; const bool strip = Strip(dl, all, &foot); if (!open_) { ImGui::End(); ImGui::PopStyleVar(); return; } bool panel = false; if (layers) panel = Layers(all, foot); if (bill) Bill(all, foot);
        if (click_away && !m2.over && !strip && !panel && !m2.took) list = false;      // a click in the world goes on building
        on_menu = list && (m2.over || strip || panel || (bends && io.MousePos.y > up_ && std::abs(io.MousePos.x - mid.x) < 200 * k));
        if (site_) { char s[96]; snprintf(s, sizeof s, "%s, %.0f x %.0f m", plot.name.c_str(), plot.W(), plot.L()); Plate(dl, mid.x, 14 * k, s, 17); }
        if (shown < 99) { char s[64]; if (shown) snprintf(s, sizeof s, "Up to story %d", shown + 1); else Say(s, sizeof s, "Ground floor only"); Plate(dl, mid.x, (site_ ? 44 : 14) * k, s, 17); }
    }
    ImGui::End(); ImGui::PopStyleVar();
    if (!list || turning) ImGui::SetMouseCursor(ImGuiMouseCursor_None);
    if (controls::On(controls::BUILD)) controls::Draw(controls::BUILD, controls::GAP * k, all.y * .5f);
    fresh = false; if (escape::Pressed()) { if (list) list = false; else if (things::On()) { if (!things::Let()) things::Set(false); } else if (begun || moving || from || !clicked.empty() || !dots.empty()) Drop(); else if (Held() || menu::Held()) TakeSlot(-1); else Show(false); }
}
}
