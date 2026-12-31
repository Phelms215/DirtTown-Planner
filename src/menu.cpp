#include "menu.h"
#include "host.h"
#include "paper.h"
#include "plan/tabs.h"
#include "world.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace menu {
static const char* const FAVORITES = "favorites/all";              // kept as the bar "mine", as Planner 0.2 did
static std::vector<Group> all; static std::string group, path; static int hand = -1, page = 0; static std::map<std::string, std::string> last;      // last: the tab that was open in each of the first row
static unsigned stamp = 0;

static std::vector<std::string> Mine() { std::vector<std::string> v; if (const auto f = host::own_bars.find("mine"); f != host::own_bars.end()) for (const std::string& s : f->second) if (!s.empty()) v.push_back(s); return v; }
const std::vector<Group>& All() {
    static unsigned kinds = 0, of = 0, made = 0; if (kinds == host::kinds.Changes() && of == bars::Changes() && made == stamp && !all.empty()) return all;
    kinds = host::kinds.Changes(); of = bars::Changes(); made = stamp; std::string held; for (const Group& g : all) for (const Sub& s : g.subs) if (g.id == group && s.path == path && !s.bar && hand >= 0 && hand < (int)s.slots.size()) held = s.slots[(size_t)hand].type; all.clear();      // a bar that was here may be gone
    for (const plan::Group& g : plan::Menu(host::kinds)) { Group o{ g.id, g.title, {} }; for (const plan::Sub& s : g.subs) { Sub q{ s.path, s.title, {}, nullptr }; for (const std::string& t : s.types) q.slots.push_back({ "", t, "", 0 }); o.subs.push_back(q); } all.push_back(o); }
    if (const auto v = bars::Build(); !v.empty()) { Group o{ "bars", "Tools", {} }; for (bars::Bar* b : v) o.subs.push_back({ "bars/" + b->id, b->title, b->slots, b }); all.push_back(o); }
    if (const auto v = Mine(); !v.empty()) { Sub q{ FAVORITES, "Your own", {}, nullptr }; for (const std::string& t : v) q.slots.push_back({ "", t, "", 0 }); all.push_back({ "favorites", "Favorites", { q } }); }
    if (all.empty()) all.push_back({ "none", "Nothing to build", { { "none/none", "", {}, nullptr } } });
    hand = -1; page = 0; for (const Group& g : all) for (const Sub& s : g.subs) if (s.path == path && !held.empty()) for (size_t i = 0; i < s.slots.size(); i++) if (s.slots[i].type == held) { hand = (int)i; page = hand / bars::SLOTS; }
    return all;
}
static const Group& First() { const auto& v = All(); for (const Group& g : v) if (g.id == group) return g; group = v.front().id; return v.front(); }
static const Sub& Second() { const Group& g = First(); for (const Sub& s : g.subs) if (s.path == path) return s; hand = -1; page = 0; path = g.subs.front().path; return g.subs.front(); }
bars::Bar* Up() { return Second().bar; }
int Hand() { const Sub& s = Second(); return s.bar ? s.bar->hand : hand; }
const plan::Slot* Held() { const Sub& s = Second(); const int h = s.bar ? s.bar->hand : hand; return h >= 0 && h < (int)s.slots.size() ? &s.slots[(size_t)h] : nullptr; }
void Take(int i) {
    const Sub& s = Second(); if (i < 0 || i >= (int)s.slots.size() || bars::Empty(s.slots[(size_t)i])) i = -1;
    if (s.bar) bars::Take(*s.bar, i); hand = i; if (i < 0) return; page = i / bars::SLOTS;
    if (const plan::Thing* t = bars::Kind(s.slots[(size_t)i])) if (host::hidden.count(plan::Place(*t)) || host::hidden.count(t->layer)) { host::hidden.erase(plan::Place(*t)); host::hidden.erase(t->layer); host::ViewChanged(); world::Again(); }      // or one would not see what one builds
}
void Step(int way) { const int n = (int)Second().slots.size(), h = Hand(); if (n) Take(h < 0 ? (way > 0 ? page * bars::SLOTS : std::min(n, (page + 1) * bars::SLOTS) - 1) : (h + way + n) % n); }
void Number(int n) { const int i = page * bars::SLOTS + n - 1; Take(n < 1 || i == Hand() ? -1 : i); }
static void Open(const std::string& g, const std::string& p) { Take(-1); last[group] = path; group = g; path = p; hand = -1; page = 0; last[g] = p; }
static void OpenGroup(const Group& g) { const auto f = last.find(g.id); const std::string p = f != last.end() && std::any_of(g.subs.begin(), g.subs.end(), [&](const Sub& s) { return s.path == f->second; }) ? f->second : g.subs.front().path; const std::string id = g.id; Open(id, p); }
void NextGroup(int way) { const auto& v = All(); const std::string now = First().id; for (size_t i = 0; i < v.size(); i++) if (v[i].id == now) { OpenGroup(v[(i + v.size() + (size_t)(way > 0 ? 1 : v.size() - 1)) % v.size()]); return; } }
void Next(int way) {
    std::vector<std::pair<std::string, std::string>> v; size_t at = 0; const std::string g0 = First().id, p0 = Second().path; for (const Group& g : All()) for (const Sub& s : g.subs) { if (g.id == g0 && s.path == p0) at = v.size(); v.push_back({ g.id, s.path }); }
    const auto to = v[(at + v.size() + (way > 0 ? 1 : v.size() - 1)) % v.size()]; Open(to.first, to.second);
}
bool Go(const std::string& type) {
    auto In = [&](const Group& g, const Sub& s) { for (size_t i = 0; i < s.slots.size(); i++) if (s.slots[i].type == type) { const std::string id = g.id, p = s.path; if (id != group || p != path) Open(id, p); Take((int)i); return true; } return false; };
    for (bool here : { true, false }) for (const Group& g : All()) for (const Sub& s : g.subs) if ((g.id == group && s.path == path) == here && In(g, s)) return true;      // where one is already, if it is there too
    return false;
}
bool Favorite(const std::string& type) { const auto v = Mine(); return std::find(v.begin(), v.end(), type) != v.end(); }
void Favorite(const std::string& type, bool on) { auto v = Mine(); std::erase(v, type); if (on) v.push_back(type); if (v.empty()) host::own_bars.erase("mine"); else host::own_bars["mine"] = v; host::ViewChanged(); stamp++; }

// ---- what it looks like
float WordHigh() { return std::floor(27 * paper::S()); }
bool Word(ImDrawList* dl, float* x, float y, const char* text, const char* key, bool on, bool mouse, bool live) {
    const float k = paper::S(), h = WordHigh(); float w = 9 * k; { paper::Font f(paper::fBold, 16); w += ImGui::CalcTextSize(text).x; } if (*key) { paper::Font f(paper::fMonoBold, 12); w += 6 * k + ImGui::CalcTextSize(key).x; } w = std::floor(w + 9 * k);
    const ImVec2 a(std::floor(*x), std::floor(y)), b(a.x + w, a.y + h); const bool over = live && mouse && ImGui::IsMouseHoveringRect(a, b, false); if (on) dl->AddRectFilled(a, b, paper::kInk); else if (over) dl->AddRectFilled(a, b, paper::Col(paper::kInk, .14f));
    const ImU32 c = paper::Col(on ? paper::kPaper : paper::kInk, live ? 1.f : .35f); float at = a.x + 9 * k; { paper::Font f(paper::fBold, 16); const ImVec2 z = ImGui::CalcTextSize(text); dl->AddText(ImVec2(at, a.y + (h - z.y) / 2), c, text); at += z.x + 6 * k; }
    if (*key) { paper::Font f(paper::fMonoBold, 12); const ImVec2 z = ImGui::CalcTextSize(key); dl->AddText(ImVec2(at, a.y + (h - z.y) / 2), paper::Col(c, .6f), key); }
    *x = b.x; return over && ImGui::IsMouseClicked(0);
}
static float Wide(const char* t) { paper::Font f(paper::fBold, 16); return std::floor(ImGui::CalcTextSize(t).x + 18 * paper::S()); }
Said Draw(float x, float y, float room, bool mouse) {
    Said said; const float k = paper::S(), s = bars::Side(), gap = std::floor(5 * k), pad = std::floor(8 * k), h = WordHigh(); const std::vector<Group> v = All(); const Group g = First(); const Sub q = Second();      // copies: a click may change them
    // each row in lines as wide as there is room
    struct Bit { std::string id, title; bool on; }; struct Line { std::vector<Bit> bits; float w = 0; int row = 0; }; std::vector<Line> lines;
    auto Row = [&](const std::vector<Bit>& bits, int row) { lines.push_back({ {}, 0, row }); for (const Bit& b : bits) { const float w = Wide(b.title.c_str()); if (lines.back().w + w > room - 2 * pad && !lines.back().bits.empty()) lines.push_back({ {}, 0, row }); lines.back().bits.push_back(b); lines.back().w += w; } };
    std::vector<Bit> one, two; for (const Group& o : v) one.push_back({ o.id, o.title, o.id == g.id }); for (const Sub& o : g.subs) two.push_back({ o.path, o.title, o.path == q.path }); Row(one, 0); if (two.size() > 1 || !two[0].title.empty()) Row(two, 1);
    float w = bars::SLOTS * s + (bars::SLOTS - 1) * gap; for (const Line& l : lines) w = std::max(w, l.w); w = std::floor(w + 2 * pad); const float high = pad + lines.size() * h + 6 * k + s + pad; const ImVec2 a(std::floor(x - w / 2), std::floor(y - high));
    ImDrawList* dl = ImGui::GetForegroundDrawList(); paper::Paper(dl, a, ImVec2(a.x + w, a.y + high)); said.top = a.y; said.over = mouse && ImGui::IsMouseHoveringRect(a, ImVec2(a.x + w, a.y + high), false);
    float at = a.y + pad - 2 * k; std::string to_group, to_path;
    for (size_t i = 0; i < lines.size(); i++) {
        if (i && lines[i].row != lines[i - 1].row) dl->AddRectFilled(ImVec2(a.x + pad, at), ImVec2(a.x + w - pad, at + paper::Px(1)), paper::Col(paper::kInk, .35f));
        float px = std::floor(x - lines[i].w / 2); for (const Bit& b : lines[i].bits) if (Word(dl, &px, at, b.title.c_str(), "", b.on, mouse)) (lines[i].row ? to_path : to_group) = b.id;
        at += h;
    }
    at += 6 * k; const int n = (int)q.slots.size(), pages = std::max(1, (n + bars::SLOTS - 1) / bars::SLOTS); page = std::clamp(page, 0, pages - 1); const int now = Hand(); static const plan::Slot NONE; const float left = std::floor(x - (bars::SLOTS * s + (bars::SLOTS - 1) * gap) / 2);
    int took = -1; for (int i = 0; i < bars::SLOTS; i++) {
        const int j = page * bars::SLOTS + i; const plan::Slot& o = j < n ? q.slots[(size_t)j] : NONE; char key[4]; snprintf(key, sizeof key, "%d", i + 1); const float px = left + i * (s + gap);
        const bool over = bars::One(dl, o, px, at, j < n ? key : "", j < n && now == j, mouse && j < n); if (!over || bars::Empty(o)) continue;
        static plan::Slot below; below = o; said.on = &below; if (ImGui::IsMouseClicked(0)) took = j; if (ImGui::IsMouseClicked(1) && !o.type.empty()) Favorite(o.type, !Favorite(o.type));
    }
    if (pages > 1) { char t[24]; snprintf(t, sizeof t, "%d / %d", page + 1, pages); float px = a.x + w + 4 * k; const float py = at + (s - h) / 2; paper::Paper(dl, ImVec2(px, py - 3 * k), ImVec2(px + Wide(t) + 3 * k, py + h + 3 * k)); if (Word(dl, &px, py, t, "", false, mouse)) { page = (page + 1) % pages; } said.over |= mouse && ImGui::IsMouseHoveringRect(ImVec2(a.x + w, py), ImVec2(px, py + h), false); }
    if (took >= 0) { Take(took); said.took = true; } else if (!to_group.empty()) { for (const Group& o : All()) if (o.id == to_group) { OpenGroup(o); break; } } else if (!to_path.empty()) Open(g.id, to_path);
    return said;
}
}
