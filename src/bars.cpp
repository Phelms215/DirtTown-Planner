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
static std::deque<Bar> all; static unsigned stamp = 1, read = 0;

bool Empty(const plan::Slot& s) { return s.type.empty() && s.title.empty(); }
const plan::Thing* Kind(const plan::Slot& s) { return s.type.empty() ? nullptr : host::kinds.Find(s.type); }
std::string Title(const plan::Slot& s) { if (!s.title.empty()) return s.title; if (const plan::Thing* t = Kind(s)) return t->title; return s.type.empty() ? "" : s.type + " (its mod is not here)"; }
Bar* Find(const std::string& id) { for (Bar& b : all) if (b.id == id) return &b; return nullptr; }
static Bar& Get(const std::string& id) { if (Bar* b = Find(id)) return *b; all.push_back({}); all.back().id = id; return all.back(); }
static void Read() {                                               // those of the data files, which may have been read again for another map
    if (read == host::kinds.Changes()) return;
    read = host::kinds.Changes(); stamp++; for (const plan::Row_& r : host::kinds.Rows()) { Bar& b = Get(r.id); if (b.code) continue; b.title = r.title; b.slots = r.slots; }
}
bool Tell(const PlanBar& b, std::string* why) {
    if (b.size < (int)sizeof b || !b.id || !*b.id || strpbrk(b.id, " =\"\n[]#")) { *why = "a hot bar needs its size and an id without blanks"; return false; }
    if (b.slot_count <= 0) { stamp++; std::erase_if(all, [&](const Bar& o) { return o.id == b.id && o.code; }); return true; }
    if (!b.title || !*b.title || !b.slots || b.slot_count > SLOTS || !(b.flags & (PLAN_BAR_BUILD | PLAN_BAR_WORLD))) { *why = std::string(b.id) + ": a hot bar needs a title, a place to be shown and at most nine slots"; return false; }
    Bar& o = Get(b.id); const int hand = o.hand; const bool shown = o.shown; o = {}; o.id = b.id; o.title = b.title; o.flags = b.flags; o.code = true; o.shown = shown; o.taken = b.taken; o.aim = b.aim; o.use = b.use; o.turn = b.turn;
    auto s = [](const char* t) { return std::string(t ? t : ""); }; for (int i = 0; i < b.slot_count; i++) o.slots.push_back({ s(b.slots[i].title), s(b.slots[i].type), s(b.slots[i].count), b.slots[i].color & 0xFFFFFF });
    o.hand = hand < b.slot_count ? hand : -1; stamp++; return true;
}
std::vector<Bar*> Build() { Read(); std::vector<Bar*> v; for (bool code : { false, true }) for (Bar& b : all) if (b.code == code && (b.flags & PLAN_BAR_BUILD)) v.push_back(&b); return v; }
unsigned Changes() { Read(); return stamp; }
void Take(Bar& b, int slot) { if (slot < 0 || slot >= (int)b.slots.size()) slot = -1; if (b.hand == slot) return; b.hand = slot; if (b.taken) host::Try(b.id, "taken", [&] { b.taken(slot); }); }

// ---- the little pictures: the thing itself, seen from a corner. Made once for each kind
struct Tri { ImVec2 p[3]; float lit; unsigned color; };            // color: its own, 0: that of the thing
struct Flat4 { float x0, y0, x1, y1, lit; };
struct Pic { std::vector<Tri> t; std::vector<Flat4> front; };      // from 0 to 1. front: a door or a window, seen straight from the front so that its panels and panes show
static const Pic& Of(const plan::Thing& t) {
    static std::map<std::string, Pic> had; static const void* of = nullptr; if (of != host::kinds.All().data()) { had.clear(); of = host::kinds.All().data(); }
    const auto f = had.find(t.type); if (f != had.end()) return f->second;
    Pic& pic = had[t.type]; struct Face3 { plan::V3 p[3]; unsigned color = 0; bool last = false; }; unsigned own = 0; bool last = false; std::vector<Face3> in; auto Four = [&](const plan::Face& a) { plan::V3 q[4]; for (int i = 0; i < 4; i++) q[i] = { a.p[i][0], a.p[i][1], a.p[i][2] }; in.push_back({ { q[0], q[1], q[2] }, own, last }); in.push_back({ { q[0], q[2], q[3] }, own, last }); };
    std::string file; if (std::vector<plan::Triangle_> v; !t.solid.empty() && plan::ReadFile(t.solid, &file) && plan::ReadMesh(file, &v) && v.size() < 1500) for (const plan::Triangle_& a : v) in.push_back({ { { a.p[0][0], a.p[0][1], a.p[0][2] }, { a.p[1][0], a.p[1][1], a.p[1][2] }, { a.p[2][0], a.p[2][1], a.p[2][2] } } });
    if (in.empty()) {
        plan::Pieces one; plan::Piece p; p.type = t.type; p.layer = t.layer;
        if (t.shape == plan::Shape::thing) { p.at[1] = 0; if (t.faces && !t.on_wall && !t.opening && !t.on_ceiling && !t.on_top) p.yaw = 3.14159265f; const uint32_t id = one.Add(p); for (const plan::Face& a : plan::Shape3(*one.Get(id), one, host::kinds).faces) Four(a); }
        else {                                                     // a stretch of it
            const double m = t.upright ? 3 : t.shape == plan::Shape::road ? 13 : 3; plan::Piece a, b; if (t.shape == plan::Shape::road) own = t.type.starts_with("road.asphalt") ? 0x4A4D52 : t.type.starts_with("road.gravel") ? 0xB9B2A6 : t.type == "road.base" ? 0xA5824F : 0; a.type = b.type = plan::POINT; a.layer = b.layer = t.layer; a.at[2] = -m / 2; b.at[2] = m / 2; p.ends = { one.Add(a), one.Add(b) }; const uint32_t id = one.Add(p);
            if (t.upright) for (const plan::Face& f2 : plan::Shape3(*one.Get(id), one, host::kinds).faces) Four(f2);
            else for (const plan::Face& f2 : plan::Box(std::max(t.w, .25), m, t.shape == plan::Shape::road ? .1 : .25)) Four(f2);
            if (t.type.starts_with("road.asphalt") && t.w > 7) { own = 0xE8B51E; last = true; for (int s : { -1, 1 }) { plan::Face f2{}; const float x = (float)s * .32f; const float q[4][2] = { { x - .17f, -6.5f }, { x + .17f, -6.5f }, { x + .17f, 6.5f }, { x - .17f, 6.5f } }; for (int i = 0; i < 4; i++) { f2.p[i][0] = q[i][0]; f2.p[i][1] = .1f; f2.p[i][2] = q[i][1]; } Four(f2); } }      // a double yellow line
        }
    }
    if (t.opening && t.faces && !in.empty()) {
        std::vector<std::pair<float, Flat4>> v; float lo[2] = { 1e9f, 1e9f }, hi[2] = { -1e9f, -1e9f };
        for (size_t i = 0; i + 1 < in.size(); i += 2) {            // two triangles are one face. Those that look this way, and none of the back
            const plan::V3 &p = in[i].p[0], &q = in[i].p[2]; const float z = (float)p.z; if (z < -1e-4f || std::fabs(p.z - q.z) > 1e-4 || std::fabs(p.z - in[i].p[1].z) > 1e-4) continue;
            const Flat4 o{ (float)std::min(p.x, q.x), (float)-std::max(p.y, q.y), (float)std::max(p.x, q.x), (float)-std::min(p.y, q.y), z < 1e-4f ? 1.08f : .5f }; v.push_back({ z, o }); lo[0] = std::min(lo[0], o.x0); hi[0] = std::max(hi[0], o.x1); lo[1] = std::min(lo[1], o.y0); hi[1] = std::max(hi[1], o.y1);
        }
        std::stable_sort(v.begin(), v.end(), [](const auto& x, const auto& y) { return x.first < y.first; }); const float size = std::max({ hi[0] - lo[0], hi[1] - lo[1], .001f }), mx = (lo[0] + hi[0]) / 2, my = (lo[1] + hi[1]) / 2;
        for (const auto& [z, o] : v) pic.front.push_back({ .5f + (o.x0 - mx) / size, .5f + (o.y0 - my) / size, .5f + (o.x1 - mx) / size, .5f + (o.y1 - my) / size, o.lit });
        if (!pic.front.empty()) return pic;
    }
    const double a = .7, e = .5, sa = std::sin(a), ca = std::cos(a), se = std::sin(e), ce = std::cos(e); struct Flat { ImVec2 p[3]; float lit; double deep; unsigned color; }; std::vector<Flat> v; float lo[2] = { 1e9f, 1e9f }, hi[2] = { -1e9f, -1e9f };
    for (const Face3& q : in) {
        const plan::V3 u = q.p[1] - q.p[0], w = q.p[2] - q.p[0]; plan::V3 n{ u.y * w.z - u.z * w.y, u.z * w.x - u.x * w.z, u.x * w.y - u.y * w.x }; const double m = std::sqrt(plan::Dot3(n, n)); if (m < 1e-9) continue;
        n = n * (1 / m); const double toward = n.x * sa * ce + n.y * se + n.z * ca * ce; if (toward < 0) n = n * -1; Flat f2; f2.lit = (float)std::clamp(.74 + .3 * n.y + .2 * n.x - .06 * n.z, .5, 1.1); f2.deep = q.last ? 1e6 : 0; f2.color = q.color;
        for (int i = 0; i < 3; i++) { const plan::V3 p = q.p[i]; const double x = p.x * ca - p.z * sa, d = p.x * sa + p.z * ca; f2.p[i] = ImVec2((float)x, (float)-(p.y * ce - d * se)); f2.deep += (p.y * se + d * ce) / 3; lo[0] = std::min(lo[0], f2.p[i].x); hi[0] = std::max(hi[0], f2.p[i].x); lo[1] = std::min(lo[1], f2.p[i].y); hi[1] = std::max(hi[1], f2.p[i].y); }
        v.push_back(f2);
    }
    std::sort(v.begin(), v.end(), [](const Flat& x, const Flat& y) { return x.deep < y.deep; }); const float size = std::max({ hi[0] - lo[0], hi[1] - lo[1], .001f }), mx = (lo[0] + hi[0]) / 2, my = (lo[1] + hi[1]) / 2;
    for (const Flat& f2 : v) { Tri o; o.lit = f2.lit; o.color = f2.color; for (int i = 0; i < 3; i++) o.p[i] = ImVec2(.5f + (f2.p[i].x - mx) / size, .5f + (f2.p[i].y - my) / size); pic.t.push_back(o); }
    return pic;
}
static void Paint(ImDrawList* dl, const plan::Slot& s, float x, float y, float size, float alpha) {
    const plan::Thing* t = Kind(s); const unsigned c = s.color ? s.color : t ? (t->color ? t->color : host::kinds.LayerOf(t->layer).color) : 0x8A8272;
    if (t && !Of(*t).front.empty()) {                              // on whole pixels, and nothing thinner than one
        const float thin = std::max(1.f, std::round(paper::S())); auto Line = [&](float from, float a0, float a1, float* o0, float* o1) { *o0 = std::round(from + a0 * size); *o1 = std::round(from + a1 * size); if (*o1 - *o0 < thin) *o1 = *o0 + thin; };
        for (const Flat4& f : Of(*t).front) { ImVec2 p, q; Line(x, f.x0, f.x1, &p.x, &q.x); Line(y, f.y0, f.y1, &p.y, &q.y); auto K = [&](unsigned v) { return (int)std::clamp(v * f.lit, 0.f, 255.f); }; dl->AddRectFilled(p, q, paper::Col(IM_COL32(K(c >> 16 & 255), K(c >> 8 & 255), K(c & 255), 255), alpha)); }
        return;
    }
    if (t) { const ImDrawListFlags was = dl->Flags; dl->Flags &= ~ImDrawListFlags_AntiAliasedFill; for (const Tri& f : Of(*t).t) { const unsigned c1 = f.color ? f.color : c; auto K = [&](unsigned v) { return (int)std::clamp(v * f.lit, 0.f, 255.f); }; const ImU32 col = paper::Col(IM_COL32(K(c1 >> 16 & 255), K(c1 >> 8 & 255), K(c1 & 255), 255), alpha); dl->AddTriangleFilled(ImVec2(x + f.p[0].x * size, y + f.p[0].y * size), ImVec2(x + f.p[1].x * size, y + f.p[1].y * size), ImVec2(x + f.p[2].x * size, y + f.p[2].y * size), col); } dl->Flags = was; return; }
    if (Empty(s)) return;                                          // a tool: its first letters on a plate of its colour
    dl->AddRectFilled(ImVec2(x + size * .1f, y + size * .1f), ImVec2(x + size * .9f, y + size * .9f), paper::Col(IM_COL32(c >> 16 & 255, c >> 8 & 255, c & 255, 255), alpha)); const std::string n = Title(s).substr(0, 2); paper::Font f(paper::fBlack, 22); const ImVec2 z = ImGui::CalcTextSize(n.c_str()); dl->AddText(ImVec2(x + (size - z.x) / 2, y + (size - z.y) / 2), paper::kPaper, n.c_str());
}
float Side() { return std::floor(62 * paper::S()); }
bool One(ImDrawList* dl, const plan::Slot& o, float x, float y, const char* key, bool hand, bool mouse) {
    const float k = paper::S(), s = Side(); const ImVec2 p(x, y), q(x + s, y + s); const bool over = mouse && ImGui::IsMouseHoveringRect(p, q, false);
    dl->AddRectFilled(p, q, paper::Col(paper::kInk, hand ? .2f : over ? .14f : .07f)); Paint(dl, o, p.x + s * .14f, p.y + s * .14f, s * .72f, Kind(o) || o.type.empty() ? 1.f : .3f);
    paper::Frame(dl, p, q, hand ? 3.f : 1.f, hand ? paper::kRed : paper::Col(paper::kInk, .5f));
    paper::Font f(paper::fMonoBold, 13); dl->AddText(ImVec2(p.x + 4 * k, p.y + 2 * k), hand ? paper::kRed : paper::kInk, key); if (!o.count.empty()) { const ImVec2 z = ImGui::CalcTextSize(o.count.c_str()); dl->AddText(ImVec2(q.x - z.x - 4 * k, q.y - z.y - 2 * k), paper::kInk, o.count.c_str()); }
    return over;
}
static void Draw(Bar& b, float x, float y) {
    const float k = paper::S(), s = Side(), gap = std::floor(5 * k), pad = std::floor(8 * k), w = SLOTS * s + (SLOTS - 1) * gap + 2 * pad, h = s + 2 * pad; const ImVec2 a(std::floor(x - w / 2), std::floor(y - h)); ImDrawList* dl = ImGui::GetForegroundDrawList();
    paper::Paper(dl, a, ImVec2(a.x + w, a.y + h)); static const plan::Slot NONE; for (int i = 0; i < SLOTS; i++) { char n[4]; snprintf(n, sizeof n, "%d", i + 1); One(dl, i < (int)b.slots.size() ? b.slots[(size_t)i] : NONE, a.x + pad + i * (s + gap), a.y + pad, n, b.hand == i, false); }
}
bool Shown() { return std::any_of(all.begin(), all.end(), [](const Bar& b) { return b.code && b.shown && (b.flags & PLAN_BAR_WORLD); }); }
void World() {
    for (Bar& b : all) if (b.code && b.shown && (b.flags & PLAN_BAR_WORLD)) {
        const ImVec2 size = ImGui::GetIO().DisplaySize; const float k = paper::S(); ImGui::SetNextWindowPos(ImVec2(0, 0)); ImGui::SetNextWindowSize(size);
        if (ImGui::Begin("##planner_bar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoBackground)) {
            Draw(b, size.x / 2, size.y - 72 * k); if (b.hand >= 0) { const std::string t = Title(b.slots[(size_t)b.hand]); paper::Font f(paper::fBold, 18); const ImVec2 z = ImGui::CalcTextSize(t.c_str()), p((size.x - z.x) / 2, size.y - 180 * k); ImDrawList* dl = ImGui::GetWindowDrawList(); dl->AddRectFilled(ImVec2(p.x - 8 * k, p.y - 2 * k), ImVec2(p.x + z.x + 8 * k, p.y + z.y + 2 * k), paper::kPaper); dl->AddText(p, paper::kInk, t.c_str()); }
        }
        ImGui::End(); break;                                       // one at a time
    }
}
}
