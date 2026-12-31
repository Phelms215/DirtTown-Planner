#include "bars.h"
#include "host.h"
#include "paper.h"
#include "plan/file.h"
#include "plan/solid.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <map>

namespace bars {
static std::deque<Bar> all; static std::string up = "building"; static size_t read = 0;
static const char* const MINE = "mine";

bool Empty(const plan::Slot& s) { return s.type.empty() && s.title.empty(); }
const plan::Thing* Kind(const plan::Slot& s) { return s.type.empty() ? nullptr : host::kinds.Find(s.type); }
std::string Title(const plan::Slot& s) { if (!s.title.empty()) return s.title; if (const plan::Thing* t = Kind(s)) return t->title; return s.type.empty() ? "" : s.type + " (its mod is not here)"; }
Bar* Find(const std::string& id) { for (Bar& b : all) if (b.id == id) return &b; return nullptr; }
static Bar& Get(const std::string& id) { if (Bar* b = Find(id)) return *b; all.push_back({}); all.back().id = id; return all.back(); }
static void Own(Bar& b) { if (const auto f = host::own_bars.find(b.id); f != host::own_bars.end()) for (size_t i = 0; i < b.slots.size() && i < f->second.size(); i++) if (b.slots[i].title.empty()) b.slots[i] = { "", f->second[i], "", 0 }; }
static void Fresh(Bar& b) {                                        // as its file says
    if (b.code) return;
    b.slots.assign(SLOTS, {}); for (const plan::Row_& r : host::kinds.Rows()) if (r.id == b.id) { b.title = r.title; for (size_t i = 0; i < r.slots.size() && i < SLOTS; i++) b.slots[i] = r.slots[i]; }
}
static void Read() {                                               // the data files may have been read again, for another map
    static const void* of = nullptr; const void* now = host::kinds.All().data(); if (of == now && read == host::kinds.Rows().size() && Find(MINE)) return;
    of = now; read = host::kinds.Rows().size(); for (const plan::Row_& r : host::kinds.Rows()) { Bar& b = Get(r.id); if (b.code) continue; Fresh(b); Own(b); }
    Bar& m = Get(MINE); if (m.slots.empty()) { m.title = "Your own"; m.slots.assign(SLOTS, {}); } Own(m);
}
bool Tell(const PlanBar& b, std::string* why) {
    if (b.size < (int)sizeof b || !b.id || !*b.id || strpbrk(b.id, " =\"\n[]#")) { *why = "a hot bar needs its size and an id without blanks"; return false; }
    if (b.slot_count <= 0) { std::erase_if(all, [&](const Bar& o) { return o.id == b.id && o.code; }); return true; }
    if (!b.title || !*b.title || !b.slots || b.slot_count > SLOTS || !(b.flags & (PLAN_BAR_BUILD | PLAN_BAR_WORLD))) { *why = std::string(b.id) + ": a hot bar needs a title, a place to be shown and at most nine slots"; return false; }
    Bar& o = Get(b.id); const int hand = o.hand; const bool shown = o.shown; o = {}; o.id = b.id; o.title = b.title; o.flags = b.flags; o.code = true; o.shown = shown; o.taken = b.taken; o.aim = b.aim; o.use = b.use; o.turn = b.turn;
    auto s = [](const char* t) { return std::string(t ? t : ""); }; for (int i = 0; i < b.slot_count; i++) o.slots.push_back({ s(b.slots[i].title), s(b.slots[i].type), s(b.slots[i].count), b.slots[i].color & 0xFFFFFF });
    o.hand = hand < b.slot_count ? hand : -1; o.slots.resize(SLOTS); if (o.flags & PLAN_BAR_BUILD) Own(o); return true;
}
std::vector<Bar*> Build() { Read(); std::vector<Bar*> v; for (bool code : { false, true }) for (Bar& b : all) if (b.code == code && (b.flags & PLAN_BAR_BUILD) && b.id != MINE) v.push_back(&b); if (Bar* m = Find(MINE)) v.push_back(m); return v; }
Bar& Up() { const auto v = Build(); for (Bar* b : v) if (b->id == up) return *b; up = v.front()->id; return *v.front(); }
void Take(Bar& b, int slot) { if (slot < 0 || slot >= SLOTS) slot = -1; if (b.hand == slot) return; b.hand = slot; if (b.taken) host::Try(b.id, "taken", [&] { b.taken(slot); }); }
void Next(int way) { const auto v = Build(); int at = 0; for (size_t i = 0; i < v.size(); i++) if (v[i]->id == Up().id) at = (int)i; const int hand = v[(size_t)at]->hand; Take(*v[(size_t)at], -1); Bar& b = *v[(size_t)((at + way + (int)v.size()) % (int)v.size())]; up = b.id; Take(b, hand); }
bool Changed(const Bar& b) { return host::own_bars.count(b.id) != 0; }
void Put(Bar& b, int slot, const std::string& type) {
    if (slot < 0 || slot >= SLOTS || (b.slots[(size_t)slot].type.empty() && !b.slots[(size_t)slot].title.empty())) return;      // a tool of a mod stays
    b.slots[(size_t)slot] = { "", type, "", 0 }; std::vector<std::string> v; for (const plan::Slot& s : b.slots) v.push_back(s.type); host::own_bars[b.id] = v; host::ViewChanged();
}
void Reset(Bar& b) { host::own_bars.erase(b.id); host::ViewChanged(); if (b.id == MINE) b.slots.assign(SLOTS, {}); else Fresh(b); }

// ---- the little pictures: the thing itself, seen from a corner. Made once for each kind
struct Tri { ImVec2 p[3]; float lit; };
struct Pic { std::vector<Tri> t; };                                // from 0 to 1
static const Pic& Of(const plan::Thing& t) {
    static std::map<std::string, Pic> had; static const void* of = nullptr; if (of != host::kinds.All().data()) { had.clear(); of = host::kinds.All().data(); }
    const auto f = had.find(t.type); if (f != had.end()) return f->second;
    Pic& pic = had[t.type]; struct Face3 { plan::V3 p[3]; }; std::vector<Face3> in; auto Four = [&](const plan::Face& a) { plan::V3 q[4]; for (int i = 0; i < 4; i++) q[i] = { a.p[i][0], a.p[i][1], a.p[i][2] }; in.push_back({ { q[0], q[1], q[2] } }); in.push_back({ { q[0], q[2], q[3] } }); };
    std::string file; if (std::vector<plan::Triangle_> v; !t.solid.empty() && plan::ReadFile(t.solid, &file) && plan::ReadMesh(file, &v) && v.size() < 1500) for (const plan::Triangle_& a : v) in.push_back({ { { a.p[0][0], a.p[0][1], a.p[0][2] }, { a.p[1][0], a.p[1][1], a.p[1][2] }, { a.p[2][0], a.p[2][1], a.p[2][2] } } });
    if (in.empty()) {
        plan::Pieces one; plan::Piece p; p.type = t.type; p.layer = t.layer;
        if (t.shape == plan::Shape::thing) { p.at[1] = 0; const uint32_t id = one.Add(p); for (const plan::Face& a : plan::Shape3(*one.Get(id), one, host::kinds).faces) Four(a); }
        else {                                                     // a stretch of it
            const double m = t.upright ? 3 : t.shape == plan::Shape::road ? t.w * 1.6 : 3; plan::Piece a, b; a.type = b.type = plan::POINT; a.layer = b.layer = t.layer; a.at[2] = -m / 2; b.at[2] = m / 2; p.ends = { one.Add(a), one.Add(b) }; const uint32_t id = one.Add(p);
            if (t.upright) for (const plan::Face& f2 : plan::Shape3(*one.Get(id), one, host::kinds).faces) Four(f2);
            else for (const plan::Face& f2 : plan::Box(std::max(t.w, .25), m, t.shape == plan::Shape::road ? .1 : .25)) Four(f2);
        }
    }
    const double a = .7, e = .5, sa = std::sin(a), ca = std::cos(a), se = std::sin(e), ce = std::cos(e); struct Flat { ImVec2 p[3]; float lit; double deep; }; std::vector<Flat> v; float lo[2] = { 1e9f, 1e9f }, hi[2] = { -1e9f, -1e9f };
    for (const Face3& q : in) {
        const plan::V3 u = q.p[1] - q.p[0], w = q.p[2] - q.p[0]; plan::V3 n{ u.y * w.z - u.z * w.y, u.z * w.x - u.x * w.z, u.x * w.y - u.y * w.x }; const double m = std::sqrt(plan::Dot3(n, n)); if (m < 1e-9) continue;
        n = n * (1 / m); const double toward = n.x * sa * ce + n.y * se + n.z * ca * ce; if (toward < 0) n = n * -1; Flat f2; f2.lit = (float)std::clamp(.55 + .4 * n.y + .22 * n.x - .1 * n.z, .35, 1.1); f2.deep = 0;
        for (int i = 0; i < 3; i++) { const plan::V3 p = q.p[i]; const double x = p.x * ca - p.z * sa, d = p.x * sa + p.z * ca; f2.p[i] = ImVec2((float)x, (float)-(p.y * ce - d * se)); f2.deep += (p.y * se + d * ce) / 3; lo[0] = std::min(lo[0], f2.p[i].x); hi[0] = std::max(hi[0], f2.p[i].x); lo[1] = std::min(lo[1], f2.p[i].y); hi[1] = std::max(hi[1], f2.p[i].y); }
        v.push_back(f2);
    }
    std::sort(v.begin(), v.end(), [](const Flat& x, const Flat& y) { return x.deep < y.deep; }); const float size = std::max({ hi[0] - lo[0], hi[1] - lo[1], .001f }), mx = (lo[0] + hi[0]) / 2, my = (lo[1] + hi[1]) / 2;
    for (const Flat& f2 : v) { Tri o; o.lit = f2.lit; for (int i = 0; i < 3; i++) o.p[i] = ImVec2(.5f + (f2.p[i].x - mx) / size, .5f + (f2.p[i].y - my) / size); pic.t.push_back(o); }
    return pic;
}
static void Paint(ImDrawList* dl, const plan::Slot& s, float x, float y, float size, float alpha) {
    const plan::Thing* t = Kind(s); const unsigned c = s.color ? s.color : t ? (t->color ? t->color : host::kinds.LayerOf(t->layer).color) : 0x8A8272;
    if (t) { const ImDrawListFlags was = dl->Flags; dl->Flags &= ~ImDrawListFlags_AntiAliasedFill; for (const Tri& f : Of(*t).t) { auto K = [&](unsigned v) { return (int)std::clamp(v * f.lit, 0.f, 255.f); }; const ImU32 col = paper::Col(IM_COL32(K(c >> 16 & 255), K(c >> 8 & 255), K(c & 255), 255), alpha); dl->AddTriangleFilled(ImVec2(x + f.p[0].x * size, y + f.p[0].y * size), ImVec2(x + f.p[1].x * size, y + f.p[1].y * size), ImVec2(x + f.p[2].x * size, y + f.p[2].y * size), col); } dl->Flags = was; return; }
    if (Empty(s)) return;                                          // a tool: its first letters on a plate of its colour
    dl->AddRectFilled(ImVec2(x + size * .1f, y + size * .1f), ImVec2(x + size * .9f, y + size * .9f), paper::Col(IM_COL32(c >> 16 & 255, c >> 8 & 255, c & 255, 255), alpha)); const std::string n = Title(s).substr(0, 2); paper::Font f(paper::fBlack, 22); const ImVec2 z = ImGui::CalcTextSize(n.c_str()); dl->AddText(ImVec2(x + (size - z.x) / 2, y + (size - z.y) / 2), paper::kPaper, n.c_str());
}
void Picture(const plan::Slot& s, float x, float y, float size, float alpha) { Paint(ImGui::GetWindowDrawList(), s, x, y, size, alpha); }
int Draw(Bar& b, float x, float y, bool mouse, bool* right) {
    const float k = paper::S(), s = std::floor(62 * k), gap = std::floor(5 * k), pad = std::floor(8 * k), w = SLOTS * s + (SLOTS - 1) * gap + 2 * pad, h = s + 2 * pad; const ImVec2 a(std::floor(x - w / 2), std::floor(y - h)); ImDrawList* dl = ImGui::GetForegroundDrawList(); int hit = -1;
    paper::Paper(dl, a, ImVec2(a.x + w, a.y + h));
    for (int i = 0; i < SLOTS; i++) {
        const plan::Slot& o = b.slots[(size_t)i]; const ImVec2 p(a.x + pad + i * (s + gap), a.y + pad), q(p.x + s, p.y + s); const bool hand = b.hand == i, over = mouse && ImGui::IsMouseHoveringRect(p, q);
        dl->AddRectFilled(p, q, paper::Col(paper::kInk, hand ? .2f : over ? .14f : .07f)); Paint(dl, o, p.x + s * .14f, p.y + s * .14f, s * .72f, Kind(o) || o.type.empty() ? 1.f : .3f);
        paper::Frame(dl, p, q, hand ? 3.f : 1.f, hand ? paper::kRed : paper::Col(paper::kInk, .5f));
        { paper::Font f(paper::fMonoBold, 13); char n[4]; snprintf(n, sizeof n, "%d", i + 1); dl->AddText(ImVec2(p.x + 4 * k, p.y + 2 * k), hand ? paper::kRed : paper::kInk, n); if (!o.count.empty()) { const ImVec2 z = ImGui::CalcTextSize(o.count.c_str()); dl->AddText(ImVec2(q.x - z.x - 4 * k, q.y - z.y - 2 * k), paper::kInk, o.count.c_str()); } }
        if (over) for (int m : { 0, 1 }) if (ImGui::IsMouseClicked(m)) { hit = i; if (right) *right = m == 1; }
    }
    return hit;
}
bool Shown() { return std::any_of(all.begin(), all.end(), [](const Bar& b) { return b.code && b.shown && (b.flags & PLAN_BAR_WORLD); }); }
void World() {
    for (Bar& b : all) if (b.code && b.shown && (b.flags & PLAN_BAR_WORLD)) {
        const ImVec2 size = ImGui::GetIO().DisplaySize; const float k = paper::S(); ImGui::SetNextWindowPos(ImVec2(0, 0)); ImGui::SetNextWindowSize(size);
        if (ImGui::Begin("##planner_bar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoBackground)) {
            Draw(b, size.x / 2, size.y - 72 * k, false); if (b.hand >= 0) { const std::string t = Title(b.slots[(size_t)b.hand]); paper::Font f(paper::fBold, 18); const ImVec2 z = ImGui::CalcTextSize(t.c_str()), p((size.x - z.x) / 2, size.y - 180 * k); ImDrawList* dl = ImGui::GetWindowDrawList(); dl->AddRectFilled(ImVec2(p.x - 8 * k, p.y - 2 * k), ImVec2(p.x + z.x + 8 * k, p.y + z.y + 2 * k), paper::kPaper); dl->AddText(p, paper::kInk, t.c_str()); }
        }
        ImGui::End(); break;                                       // one at a time
    }
}
}
