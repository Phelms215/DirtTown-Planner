#include "build3d.h"
#include "bars.h"
#include "board.h"
#include "controls.h"
#include "escape.h"
#include "game/game.h"
#include "host.h"
#include "paper.h"
#include "plan/raise.h"
#include "world.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <windows.h>

namespace build3d {
using host::history; using host::kinds; using host::pieces; using plan::Hit; using plan::Piece; using plan::Shape; using plan::Thing; using plan::V3;
static constexpr float PI = 3.14159265f; static constexpr double REACH = 120;
static bool open_ = false, fresh = false, list = false, bill = false; static game::Eye eye; static V3 speed;      // list: the catalogue is up, and the mouse is free
static std::string loose; static int turns = 0, option = 0; static uint32_t moving = 0;      // loose: a kind in hand that is on no bar. moving: the piece that was taken up
static bool begun = false, pressed = false; static V3 start, first; static std::vector<plan::Dot> clicked; static uint32_t from = 0;      // what is being drawn
static Hit hit; static bool hits = false; static std::vector<std::pair<plan::Edge, unsigned>> lines;
static std::map<uint32_t, int> storeys; static int top = 0, shown = 99; static unsigned counted = ~0u;

bool IsOpen() { return open_; }
static void Drop() { begun = pressed = false; clicked.clear(); from = 0; moving = 0; }
static bool Seen(const Piece& p) { if (!host::Shown(p)) return false; const auto f = storeys.find(p.id); return f == storeys.end() || f->second <= shown; }
template <class F> static void Edit(F f) { history.Begin(pieces); f(); history.End(pieces); if (!pieces.Get(from)) from = 0; if (!pieces.Get(moving)) moving = 0; }
static plan::Pen Hand(const Thing& t) { plan::Pen p = host::Pen(); p.set = host::settings[t.type]; return p; }

void Show(bool on) {
    if (on == open_ || (on && host::map.empty())) return;
    if (on && !game::CanFly()) { host::ml->Toast("Building in 3D does not work on this version of the game"); return; }
    if (on) {
        if (board::IsOpen()) board::Show(false);
        if (!game::Camera(host::site, &eye)) eye = { { host::me[0], host::me[1] + 1.7, host::me[2] }, 0, 0, 55 };
        counted = ~0u; shown = 99; speed = {};
    } else { game::Fly(host::site, nullptr); bars::Take(bars::Up(), -1); }
    open_ = fresh = on; list = bill = false; loose.clear(); turns = 0; Drop(); hits = false; lines.clear();
    escape::Hold(on, true); host::ml->FreeMouse(host::MOD, on); world::Building(on, on ? plan::Seen(Seen) : plan::Seen());
}
void Site() { Drop(); if (open_) Show(false); }
bool Aim(PlanAim* o) {
    if (!open_ || !o) return false; *o = {}; const double c = std::cos(eye.pitch); const V3 w{ c * std::sin(eye.yaw), std::sin(eye.pitch), -c * std::cos(eye.yaw) };
    for (int i = 0; i < 3; i++) o->from[i] = eye.at[i]; o->way[0] = (float)w.x; o->way[1] = (float)w.y; o->way[2] = (float)w.z; if (!hits) return true;
    o->what = hit.piece ? PLAN_AIM_PIECE : PLAN_AIM_GROUND; o->piece = hit.piece; o->at[0] = hit.at.x; o->at[1] = hit.at.y; o->at[2] = hit.at.z; o->out[0] = (float)hit.out.x; o->out[1] = (float)hit.out.y; o->out[2] = (float)hit.out.z; o->away = hit.away; return true;
}
void Sketch(const double a[3], const double b[3], unsigned color) { if (open_ && a && b && lines.size() < 2000 && std::isfinite(a[0] + a[1] + a[2] + b[0] + b[1] + b[2])) lines.push_back({ { { a[0], a[1], a[2] }, { b[0], b[1], b[2] } }, color & 0xFFFFFF }); }

// ---- the eye. The mouse is put back to the middle of the window for each picture, and how far it had come turns the view
static double Number(const char* key, double usual, double least, double most) { char s[32] = ""; host::ml->Setting(host::MOD, key, s, sizeof s); char* end = nullptr; const double v = strtod(s, &end); return end != s && std::isfinite(v) ? std::clamp(v, least, most) : usual; }
static void Look() {
    static bool had = false; HWND h = GetForegroundWindow(); DWORD id = 0; if (h) GetWindowThreadProcessId(h, &id);
    if (list || id != GetCurrentProcessId()) { had = false; return; }      // the player is in another window
    RECT r; if (!GetClientRect(h, &r)) return; POINT mid{ (r.right - r.left) / 2, (r.bottom - r.top) / 2 }, now; ClientToScreen(h, &mid); if (!GetCursorPos(&now)) return;
    static double since = 0; if (fresh || !had) since = ImGui::GetTime();      // the game lets go of the mouse a moment later, and puts it back where it took it
    if (had && ImGui::GetTime() - since > .25 && std::abs(now.x - mid.x) < r.right * .4 && std::abs(now.y - mid.y) < r.bottom * .45) { const float k = .0022f * (float)Number("look speed", 1, .1, 10); eye.yaw = std::remainder(eye.yaw + (now.x - mid.x) * k, 2 * PI); eye.pitch = std::clamp(eye.pitch - (now.y - mid.y) * k, -1.55f, 1.55f); }
    SetCursorPos(mid.x, mid.y); had = true;
}
static void Fly() {
    const ImGuiIO& io = ImGui::GetIO(); const double dt = std::min(.1f, io.DeltaTime); auto D = [](ImGuiKey k) { return ImGui::IsKeyDown(k) ? 1. : 0.; }; V3 to;
    if (!list) { const double f = D(ImGuiKey_W) - D(ImGuiKey_S), s = D(ImGuiKey_D) - D(ImGuiKey_A), u = D(ImGuiKey_Space) - (io.KeyShift ? 1. : 0.); to = { std::sin(eye.yaw) * f + std::cos(eye.yaw) * s, u, -std::cos(eye.yaw) * f + std::sin(eye.yaw) * s }; }
    if (const double m = std::hypot(to.x, to.z); m > 1) { to.x /= m; to.z /= m; }
    to = to * (Number("fly speed", 8, 1, 60) * (io.KeyCtrl ? 4 : 1)); speed = speed + (to - speed) * (1 - std::exp(-12 * dt));
    double at[3] = { eye.at[0] + speed.x * dt, eye.at[1] + speed.y * dt, eye.at[2] + speed.z * dt };
    if (double lo[2], hi[2]; game::Edges(host::site, lo, hi)) { at[0] = std::clamp(at[0], lo[0] - 40, hi[0] + 40); at[2] = std::clamp(at[2], lo[1] - 40, hi[1] + 40); }
    if (const double g = host::ground(at[0], at[2]); std::isfinite(g)) at[1] = std::clamp(at[1], g + .3, g + 250);
    if (std::isfinite(at[0] + at[1] + at[2])) std::copy(at, at + 3, eye.at); game::Fly(host::site, &eye); std::copy(eye.at, eye.at + 3, host::seen_from);
}
static plan::Ray View() { const double c = std::cos(eye.pitch); return { { eye.at[0], eye.at[1], eye.at[2] }, { c * std::sin(eye.yaw), std::sin(eye.pitch), -c * std::cos(eye.yaw) } }; }

// ---- what is in hand
static const Thing* Held() {
    if (const Piece* p = moving ? pieces.Get(moving) : nullptr) return host::KindOf(*p);
    if (!loose.empty()) return kinds.Find(loose); const bars::Bar& b = bars::Up(); return b.hand >= 0 ? bars::Kind(b.slots[(size_t)b.hand]) : nullptr;
}
static void TakeSlot(int s) { bars::Take(bars::Up(), s); loose.clear(); turns = option = 0; Drop(); }
static void TakeKind(const std::string& type) {                    // from the bar it is on, or loose
    turns = option = 0; Drop(); for (bars::Bar* b : bars::Build()) for (int i = 0; i < bars::SLOTS; i++) if (b->slots[(size_t)i].type == type) { for (int n = 0; n < 64 && &bars::Up() != b; n++) bars::Next(1); loose.clear(); bars::Take(*b, i); return; }
    bars::Take(bars::Up(), -1); loose = type;
}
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
    auto Put = [&] { std::string why; bool done = false; Edit([&] { plan::Pen q = Hand(t); done = plan::Upright(q, t, start, at, &why) != 0; }); if (!done) host::ml->Toast(why.c_str()); return done; };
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
// A line from one thing to the next, for kinds whose mod says what it may join
static void DrawJoin(const Thing& t, Ghosts& g, char* say, size_t n, bool down, bool right) {
    if (right) { if (from) from = 0; else TakeSlot(-1); return; }
    const uint32_t at = plan::Toward(View(), pieces, kinds, REACH, [&](const Piece& p) { return p.ends.empty() && p.type != plan::POINT && p.id != from && Seen(p) && t.join(pieces.Get(from), p, nullptr); });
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
    g.fine = plan::Aimed(p, t, &d, hit, &why); if (!g.fine) { d.at[0] = hit.at.x; d.at[1] = hit.at.y; d.at[2] = hit.at.z; Say(say, n, why.c_str()); } g.p.Add(d);
    if (down) { begun = true; start = hit.at; } else if (up && begun) { Drop(); if (g.fine) Edit([&] { plan::Pen q = Hand(t); if (plan::Flat(t)) { plan::StandPad(q, t, { { d.at[0], d.at[2], d.yaw } }, &why); return; } plan::Raise(q, t, d, &why); }); if (!why.empty()) host::ml->Toast(why.c_str()); }
}
// Something that is there already, taken up to be put elsewhere
static void Move(const Piece& was, const Thing& t, Ghosts& g, char* say, size_t n, bool down, bool right) {
    if (right) { Drop(); return; } if (!hits) return; plan::Pen p = Hand(t); Piece d = was; d.yaw = (float)std::remainder(was.yaw + Turned(t), 2 * PI); std::string why;
    if (t.on_top) { d = was; g.fine = plan::Roofed(p, t, &d, hit, turns & 1, &why); }
    else if (t.spread) { const plan::Size e = plan::Extent(t, was); g.fine = plan::Laid(p, t, &d, { hit.at, d.yaw, e.w, e.l }, &why); }
    else g.fine = plan::Aimed(p, t, &d, hit, &why);
    if (g.fine) g.p.Add(d); Say(say, n, g.fine ? "Click to put it here. Right click leaves it where it was" : why.c_str()); world::Mark(was.id, 0xFFB020); if (!down || !g.fine) return;
    bool tied = t.spread && !t.on_top; for (const auto& [id, l] : pieces.All()) tied |= std::count(l.ends.begin(), l.ends.end(), was.id) != 0; const uint32_t id = was.id; const double dx = d.at[0] - was.at[0], dz = d.at[2] - was.at[2]; const float dy = d.yaw - was.yaw;
    Edit([&] { if (tied) { plan::Pen q = host::Pen(); plan::Shift(q, { id }, dx, dz, dy); } else if (Piece* q = pieces.Edit(id)) { std::copy(d.at, d.at + 3, q->at); q->yaw = d.yaw; q->more = d.more; } }); Drop(); turns = 0;
}

static void Adjust(const Thing& t, int way) {                      // the option that is picked, of what is in hand or of what one looks at
    const auto o = Options(t); if (o.empty()) return; const plan::Option& s = *o[(size_t)option % o.size()];
    if (Held() && !moving) { const double v = std::clamp(plan::Set(t, plan::Draft(Hand(t), t), s.key) + way * s.step, s.least, s.most); host::settings[t.type].Set(s.key, v); return; }
    const uint32_t id = moving ? moving : hit.piece; const Piece* p = pieces.Get(id); if (!p) return; static uint32_t had = 0; static unsigned change = 0; static double when = 0; const bool on = had == id && change == pieces.Changes() && ImGui::GetTime() - when < 2; const size_t undos = history.Undos();
    const double v = std::clamp(plan::Set(t, *p, s.key) + way * s.step, s.least, s.most); Edit([&] { if (Piece* q = pieces.Edit(id)) q->more.Set(s.key, v); }); if (on && history.Undos() > undos) history.Merge(); had = id; change = pieces.Changes(); when = ImGui::GetTime();
}

// ---- what is on the screen
static void Plate(ImDrawList* dl, float x, float y, const char* s, float size, ImU32 c = paper::kInk) { const float k = paper::S(); paper::Font f(paper::fBold, size); const ImVec2 z = ImGui::CalcTextSize(s), p(std::floor(x - z.x / 2), std::floor(y)); dl->AddRectFilled(ImVec2(p.x - 9 * k, p.y - 3 * k), ImVec2(p.x + z.x + 9 * k, p.y + z.y + 3 * k), paper::Col(paper::kPaper, .94f)); dl->AddText(p, c, s); }
static std::string Values(const Thing& t, const Piece& p, bool pick) { std::string v; const auto o = Options(t); for (size_t i = 0; i < o.size(); i++) { char s[96]; const bool on = pick && i == (size_t)option % o.size(); snprintf(s, sizeof s, "%s%s%s %g%s%s%s", v.empty() ? "" : "    ", on ? "[ " : "", o[i]->title.c_str(), plan::Set(t, p, o[i]->key), o[i]->unit.empty() ? "" : " ", o[i]->unit.c_str(), on ? " ]" : ""); v += s; } return v; }
static void Bill(ImVec2 size) {
    const float k = paper::S(), w = 330 * k; ImGui::SetNextWindowPos(ImVec2(size.x - w - 14 * k, 60 * k)); ImGui::SetNextWindowSize(ImVec2(w, 0)); ImGui::SetNextWindowSizeConstraints(ImVec2(w, 0), ImVec2(w, size.y - 260 * k)); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14 * k, 12 * k));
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
static void Catalogue(ImVec2 all) {                                // everything there is, to put on the bar
    const float k = paper::S(); const ImVec2 size(std::min(980 * k, all.x - 40 * k), std::min(640 * k, all.y - 220 * k)); ImGui::SetNextWindowSize(size); ImGui::SetNextWindowPos(ImVec2((all.x - size.x) / 2, 40 * k)); static bool was = false; if (!was) ImGui::SetNextWindowFocus(); was = true; static std::string section; bool close = false;
    if (ImGui::Begin("##planner_catalogue", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)) {
        paper::Sheet(); close = paper::Title("WHAT TO BUILD", "Close"); const float h = ImGui::GetContentRegionAvail().y - 4 * k; const std::vector<plan::Layer> layers = kinds.Layers(); auto Has = [](const std::string& l) { return std::any_of(kinds.All().begin(), kinds.All().end(), [&](const Thing& t) { return t.layer == l && !t.hidden; }); };
        if (!Has(section)) { section = "buildings"; if (!Has(section)) for (const plan::Layer& l : layers) if (Has(l.id)) { section = l.id; break; } }
        ImGui::BeginChild("##sections", ImVec2(180 * k, h)); for (const plan::Layer& l : layers) if (Has(l.id)) { ImGui::PushID(l.id.c_str()); if (paper::Button(l.title.c_str(), ImVec2(172 * k, 0), section == l.id, paper::kCaps, 30 * k)) section = l.id; ImGui::PopID(); } ImGui::EndChild(); ImGui::SameLine(0, 12 * k);
        ImGui::BeginChild("##kinds3d", ImVec2(0, h)); const float cell = 118 * k, tall = 128 * k, wide = ImGui::GetContentRegionAvail().x; const int across = std::max(1, (int)(wide / (cell + 6 * k))); int i = 0; ImDrawList* dl = ImGui::GetWindowDrawList();
        for (const Thing& t : kinds.All()) if (t.layer == section && !t.hidden) {
            if (i++ % across) ImGui::SameLine(0, 6 * k); ImGui::PushID(t.type.c_str()); const ImVec2 a = ImGui::GetCursorScreenPos(); const bool click = ImGui::InvisibleButton("##k", ImVec2(cell, tall)), over = ImGui::IsItemHovered();
            dl->AddRectFilled(a, ImVec2(a.x + cell, a.y + tall), paper::Col(paper::kInk, over ? .16f : .06f)); bars::Picture({ "", t.type, "", 0 }, a.x + 22 * k, a.y + 8 * k, cell - 44 * k);
            { paper::Font f(paper::fLabel, 14); dl->PushClipRect(a, ImVec2(a.x + cell, a.y + tall), true); const ImVec2 z = ImGui::CalcTextSize(t.title.c_str(), nullptr, false, cell - 8 * k); dl->AddText(nullptr, 0, ImVec2(a.x + 4 * k + std::max(0.f, (cell - 8 * k - z.x) / 2), a.y + 86 * k), paper::kInk, t.title.c_str(), nullptr, cell - 8 * k); dl->PopClipRect(); }
            if (over && !t.about.empty()) { paper::Font f(paper::fLabel, 15); ImGui::SetTooltip("%s", t.about.c_str()); }
            if (click) { bars::Bar& b = bars::Up(); int s = b.hand; if (s < 0) for (int j = 0; j < bars::SLOTS && s < 0; j++) if (bars::Empty(b.slots[(size_t)j])) s = j; const std::string type = t.type; if (s >= 0) bars::Put(b, s, type); turns = option = 0; Drop(); if (s >= 0 && b.slots[(size_t)s].type == type) { loose.clear(); bars::Take(b, s); } else { bars::Take(b, -1); loose = type; } }
            ImGui::PopID();
        }
        ImGui::EndChild();
    }
    ImGui::End(); if (close) { list = false; } if (!list) was = false;
}

void Window(uintptr_t site) {
    MLImGui m; if (!open_) return; if (host::map.empty() || site != host::site) { Show(false); return; } if (!host::ml->ImGui(&m)) return;
    paper::Begin(m); static bool words = false; if (!words) { words = true; ImTextInitClassifiers(); }      // see board.cpp
    ImGuiIO& io = ImGui::GetIO(); const float k = paper::S(); const ImVec2 all = io.DisplaySize, mid(std::floor(all.x / 2), std::floor(all.y / 2)); ImGui::SetNextFrameWantCaptureKeyboard(true);
    Look(); Fly(); lines.clear(); world::Mark(0, 0);
    if (counted != pieces.Changes()) { counted = pieces.Changes(); storeys.clear(); top = 0; for (const auto& [id, p] : pieces.All()) if (const Thing* t = host::KindOf(p); t && (p.ends.empty() || t->upright)) top = std::max(top, storeys[id] = plan::Storey(p, pieces, kinds)); world::Again(); }
    hits = plan::Cast(View(), pieces, kinds, host::ground, REACH, Seen, &hit); if (!hits) hit = {};

    ImGui::SetNextWindowPos(ImVec2(0, 0)); ImGui::SetNextWindowSize(all); if (fresh) ImGui::SetNextWindowFocus(); ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    if (ImGui::Begin("##planner_3d", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav)) {
        ImDrawList* dl = ImGui::GetForegroundDrawList(); const bool look = !list && !fresh; auto Key = [&](ImGuiKey key) { return look && ImGui::IsKeyPressed(key, false); }; char say[220] = ""; Ghosts g; bars::Bar* bar = &bars::Up();
        // the bar
        if (const int i = escape::Number(); i >= 0) TakeSlot(bar->hand == i - 1 ? -1 : i - 1); if (Key(ImGuiKey_H)) TakeSlot(-1);
        if (look && io.MouseWheel != 0 && !io.KeyCtrl) { const int way = io.MouseWheel > 0 ? -1 : 1; TakeSlot(bar->hand < 0 ? (way > 0 ? 0 : bars::SLOTS - 1) : (bar->hand + way + bars::SLOTS) % bars::SLOTS); }
        if (!fresh && ImGui::IsKeyPressed(ImGuiKey_Tab, false)) { bars::Next(io.KeyShift ? -1 : 1); bar = &bars::Up(); loose.clear(); Drop(); turns = option = 0; }
        if (!fresh && !io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_E, false)) { list = !list; Drop(); } if (Key(ImGuiKey_M)) bill = !bill;
        if (look && io.KeyCtrl && (ImGui::IsKeyPressed(ImGuiKey_Z) || ImGui::IsKeyPressed(ImGuiKey_Y))) { if (ImGui::IsKeyPressed(ImGuiKey_Z)) history.Undo(pieces); else history.Redo(pieces); Drop(); }
        if (Key(ImGuiKey_PageDown) || Key(ImGuiKey_PageUp)) { shown = std::clamp(std::min(shown, top) + (ImGui::IsKeyPressed(ImGuiKey_PageUp, false) ? 1 : -1), 0, top); if (shown == top) shown = 99; world::Again(); }
        const bool down = look && ImGui::IsMouseClicked(0), up = look && ImGui::IsMouseReleased(0), right = look && ImGui::IsMouseClicked(1); const int way = io.KeyShift ? -1 : 1;
        if (Key(ImGuiKey_T)) option++;
        const Piece* at = pieces.Get(hit.piece); const Thing* of = at ? host::KindOf(*at) : nullptr;
        if (look && ImGui::IsMouseClicked(2) && of && !of->hidden) { host::settings[of->type] = {}; for (const plan::Option& o : of->options) host::settings[of->type].Set(o.key, plan::Set(*of, *at, o.key)); TakeKind(of->type); bar = &bars::Up(); }
        const plan::Slot* slot = loose.empty() && !moving && bar->hand >= 0 ? &bar->slots[(size_t)bar->hand] : nullptr; const bool tool = slot && slot->type.empty() && !slot->title.empty();
        const Thing* t = Held(); if (Key(ImGuiKey_R)) { if (tool) { if (bar->turn) host::Try(bar->id, "turn", [&] { bar->turn(bar->hand, way); }); } else turns += way; }
        if (look && io.MouseWheel != 0 && io.KeyCtrl) if (const Thing* o = t ? t : of) Adjust(*o, io.MouseWheel > 0 ? 1 : -1);
        if ((Key(ImGuiKey_X) || Key(ImGuiKey_Delete)) && at) { const uint32_t id = at->id; Edit([&] { plan::Pen p = host::Pen(); plan::Clear(p, { id }); }); Drop(); at = nullptr; of = nullptr; t = Held(); hit = {}; hits = false; }

        if (list) {} else if (tool) {
            PlanAim a; Aim(&a); bool fine = true; const int s = bar->hand; const std::string id = bar->id; if (bar->aim) host::Try(id, "aim", [&] { fine = bar->aim(s, &a, say, (int)sizeof say) != 0; }); say[sizeof say - 1] = 0;
            if (bar->use && ((down && fine) || right)) Edit([&] { host::Try(id, "use", [&] { bar->use(s, &a, right ? 1 : 0); }); });
        } else if (const Piece* was = moving ? pieces.Get(moving) : nullptr; was && t) { const Piece copy = *was; Move(copy, *t, g, say, sizeof say, down, right); }
        else if (t) {
            if (t->shape == Shape::line && t->join) DrawJoin(*t, g, say, sizeof say, down, right); else if (t->upright) DrawWall(*t, g, say, sizeof say, down, up, right); else if (t->shape != Shape::thing) DrawWay(*t, g, say, sizeof say, down, right); else if (t->spread) DrawArea(*t, g, say, sizeof say, down, up, right); else DrawThing(*t, g, say, sizeof say, down, up, right);
        } else {
            if (of) { world::Mark(at->id, 0xFFFFFF); if (at->ends.empty()) Say(say, sizeof say, "Click to move it, X removes it"); else Say(say, sizeof say, "X removes it"); }
            if (down && of && at->ends.empty()) { moving = at->id; turns = 0; }
        }
        world::Ghost(&g.p, g.fine); world::Lines(lines);

        // the crosshair and the words. The game keeps its own belt below our bar
        if (!list) { const ImU32 c = g.fine ? IM_COL32(255, 255, 255, 235) : IM_COL32(255, 70, 50, 255); const float r = 10 * k; for (int i = 0; i < 2; i++) { const float w = i ? 2 * k : 4 * k; const ImU32 q = i ? c : IM_COL32(0, 0, 0, 130); dl->AddLine(ImVec2(mid.x - r, mid.y), ImVec2(mid.x + r, mid.y), q, w); dl->AddLine(ImVec2(mid.x, mid.y - r), ImVec2(mid.x, mid.y + r), q, w); } }
        if (*say) Plate(dl, mid.x, mid.y + 34 * k, say, 17, g.fine ? paper::kInk : paper::kRed);
        const Thing* now = Held(); const float y = all.y - 72 * k; std::string name = tool ? bars::Title(*slot) : now ? now->title : slot && !bars::Empty(*slot) ? bars::Title(*slot) : of ? of->title : ""; const Thing* set = now ? now : of; std::string values;
        if (!tool && set) { at = pieces.Get(moving ? moving : hit.piece); if (now && !moving) values = Values(*set, plan::Draft(Hand(*set), *set), true); else if (at) values = Values(*set, *at, true); }
        if (!values.empty()) Plate(dl, mid.x, y - 114 * k, values.c_str(), 16); if (!name.empty()) Plate(dl, mid.x, y - 146 * k, name.c_str(), 21);
        bool other = false; const int click = bars::Draw(*bar, mid.x, y, list, &other); if (click >= 0) { if (other) bars::Put(*bar, click, ""); else TakeSlot(click); }
        { const auto n = bars::Build(); size_t i = 0; while (i < n.size() && n[i] != bar) i++; char s[96]; snprintf(s, sizeof s, "%s  %zu/%zu", bar->title.c_str(), i + 1, n.size()); paper::Font f(paper::fBold, 16); const float w = ImGui::CalcTextSize(s).x; Plate(dl, mid.x - 330 * k - w / 2, y - 48 * k, s, 16); }
        if (shown < 99) { char s[64]; if (shown) snprintf(s, sizeof s, "Up to storey %d", shown + 1); else Say(s, sizeof s, "Ground floor only"); Plate(dl, mid.x, 14 * k, s, 17); }
    }
    ImGui::End(); ImGui::PopStyleVar();
    if (list) Catalogue(all); else ImGui::SetMouseCursor(ImGuiMouseCursor_None);
    if (bill) Bill(all); if (controls::On(controls::BUILD) && !list) controls::Draw(controls::BUILD, controls::GAP * k, all.y * .5f);
    fresh = false; if (escape::Pressed()) { if (list) list = false; else if (begun || moving || from || !clicked.empty()) Drop(); else if (Held() || bars::Up().hand >= 0) TakeSlot(-1); else Show(false); }
}
}
