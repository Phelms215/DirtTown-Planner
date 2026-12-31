#include "host.h"
#include "game/game.h"
#include "plan/file.h"
#include "plan/tabs.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <windows.h>

namespace fs = std::filesystem;
namespace host {
const char* const MOD = "planner"; const MLApi* ml = nullptr;
plan::Pieces pieces; plan::Catalog kinds; plan::History history;
std::string map, title, drawing = "Drawing 1"; std::set<std::string> hidden, hidden_drawings; bool holograms = true, cage = false, controls_board = true, controls_world = true, controls_build = true, no_trees = false; std::set<uint32_t> taken; uintptr_t site = 0; double me[3] = {}, seen_from[3] = {};
std::map<std::string, plan::Table> settings; std::map<std::string, std::vector<std::string>> own_bars;
plan::Ground ground = [](double x, double z) { return (double)game::Ground(site, x, z); };

static std::string folder, home, save; static unsigned ticks = 0, kept = 0, seen = 0, changed_at = 0; static fs::file_time_type written; static bool view_dirty = false;
static std::vector<plan::Thing> told; static std::vector<plan::Layer> sections; struct Look { unsigned color; std::function<std::vector<plan::Face>(const plan::Piece&)> faces; }; static std::map<std::string, Look> forms; static double (*price_from)(const char*) = nullptr;
static std::vector<plan::Tab> tabs; static std::map<std::string, std::vector<std::string>> under;

static fs::path P(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static std::string S(const fs::path& p) { const auto u = p.generic_u8string(); return std::string(u.begin(), u.end()); }
static fs::file_time_type Time(const std::string& f) { std::error_code e; const auto t = fs::last_write_time(P(f), e); return e ? fs::file_time_type{} : t; }
static bool There(const std::string& f) { std::error_code e; return fs::exists(P(f), e); }
using plan::Remove;
static std::string Safe(std::string s) { for (char& c : s) if (strchr("\\/:*?\"<>|", c) || (unsigned char)c < 32) c = '_'; while (!s.empty() && (s.back() == '.' || s.back() == ' ')) s.pop_back(); return s; }

plan::Pen Pen() { return { pieces, kinds, ground, drawing }; }
const plan::Thing* KindOf(const plan::Piece& p) { return kinds.Find(p.type); }
bool Shown(const plan::Piece& p) { if (hidden.count(p.layer) || hidden_drawings.count(p.plan)) return false; if (hidden.empty()) return true; const plan::Thing* t = KindOf(p); return !t || !hidden.count(plan::Place(*t)); }
std::set<std::string> Drawings() { std::set<std::string> s{ drawing }; for (const auto& [id, p] : pieces.All()) if (!p.plan.empty()) s.insert(p.plan); return s; }
std::string Home() { return home; }

// ---- kinds, from every mod's *.planner.toml: the game's own mods folder, the player's and the Workshop's
template <class F> static void EachMod(F f) { for (const std::string& m : plan::ModFolders(folder, home.empty() ? "" : S(P(home).parent_path() / "mods"))) f(P(m)); }
static void ReadKinds() {
    kinds = {}; std::vector<std::string> wrong; std::string text; size_t files = 0;
    EachMod([&](const fs::path& mod) { for (const std::string& f : plan::FilesOf(S(mod), "planner.toml")) if (plan::ReadFile(f, &text)) { files++; kinds.Read(text, S(mod.filename()), &wrong, S(mod)); } });
    std::string why; for (const plan::Layer& l : sections) if (!kinds.Tell(l, &why)) wrong.push_back(why);
    for (const plan::Thing& t : told) if (!kinds.Tell(t, &why)) wrong.push_back(why);
    for (const auto& [type, l] : forms) if (const plan::Thing* o = kinds.Find(type); o && !o->faces) { plan::Thing t = *o; t.color = l.color; t.faces = l.faces; kinds.Tell(t, &why); }
    for (const plan::Tab& t : tabs) kinds.Tell(t, &why);
    for (const auto& [type, v] : under) if (kinds.Find(type)) kinds.Under(type, v, &why);
    for (const std::string& w : wrong) ml->Log(MOD, "left out: %s", w.c_str());
    ml->Log(MOD, "%zu things to plan, %zu of them from code. %zu files read", kinds.All().size(), told.size(), files);
}
// ---- asking the mod a piece belongs to. Its code may fail, and must not take the plan along: then it counts as having no answer
template <class F> static bool Guard(F& f) { __try { f(); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
static const plan::Piece* asking = nullptr;                        // the piece in question: one that is still being drawn is nowhere else
template <class F> static bool Ask(const plan::Piece* p, const std::string& type, const char* what, F f) {
    const plan::Piece* was = asking; asking = p; const bool ok = Guard(f); asking = was;
    static std::set<std::string> said; if (!ok && said.insert(type + what).second) ml->Log(MOD, "%s: its mod failed in %s", type.c_str(), what); return ok;
}
static std::string Words(char* s, size_t n) { s[n - 1] = 0; return s; }
static double AskPrice(const char* item) { double v = -1; auto f = [&] { v = price_from(item); }; if (!Guard(f)) price_from = nullptr; return v; }
double Option(const PlanPiece& p, const char* key) {
    const plan::Piece* q = asking && asking->id == p.id && asking->type == p.type ? asking : pieces.Get(p.id); const plan::Thing* t = kinds.Find(p.type); return t && key ? plan::Set(*t, q ? *q : plan::Piece{}, key) : 0;
}
bool Tell(const PlanKind& k, std::string* why) {
    auto s = [](const char* t) { return std::string(t ? t : ""); }; plan::Thing t; using plan::Piece; using plan::Point;
    t.type = s(k.type); t.title = s(k.title); t.about = s(k.about); t.layer = s(k.section); t.link = s(k.link); t.model = s(k.model); t.solid = s(k.solid); t.from = "code"; const std::string type = t.type;
    if (k.shape < PLAN_THING || k.shape > PLAN_ROAD) { *why = t.type + ": there is no such shape"; return false; }
    t.spread = (k.flags & (PLAN_SPREAD | PLAN_ON_TOP)) != 0; t.on_top = (k.flags & PLAN_ON_TOP) != 0; t.upright = (k.flags & PLAN_UPRIGHT) != 0; t.opening = (k.flags & PLAN_OPENING) != 0; t.on_wall = (k.flags & PLAN_ON_WALL) != 0; t.on_ceiling = (k.flags & PLAN_ON_CEILING) != 0; t.cover = (k.flags & PLAN_ON_SIDE) != 0; t.run = (k.flags & PLAN_RUN) != 0; if (const auto u = under.find(type); u != under.end()) t.tabs = u->second;
    if (const auto f = forms.find(type); f != forms.end()) { t.color = f->second.color; t.faces = f->second.faces; }
    t.shape = (plan::Shape)k.shape; t.free = (k.flags & PLAN_FREE) != 0; t.hidden = (k.flags & PLAN_HIDDEN) != 0; t.w = k.w; t.l = k.l; t.h = k.h; t.step = k.step;
    for (int i = 0; k.options && i < std::min(k.option_count, 16); i++) { const PlanOption& o = k.options[i]; t.options.push_back({ s(o.key), s(o.title), s(o.unit), o.least, o.most, o.step, o.usual }); }
    if (k.place) t.place = [fn = k.place, type](Piece* p, std::string* w) {
        PlanPiece q; Fill(*p, &q); char say[128] = ""; int ok = 1; if (!Ask(p, type, "place", [&] { ok = fn(&q, say, sizeof say); })) return true;
        if (!ok) { if (w) *w = Words(say, sizeof say); return false; }
        if (std::isfinite(q.at[0] + q.at[1] + q.at[2] + q.yaw)) { std::copy(q.at, q.at + 3, p->at); p->yaw = q.yaw; } return true;
    };
    if (k.join) t.join = [fn = k.join, type](const Piece* a, const Piece& b, std::string* w) {
        PlanPiece x, y; if (a) Fill(*a, &x); Fill(b, &y); char say[128] = ""; int ok = 0; Ask(&b, type, "join", [&] { ok = fn(type.c_str(), a ? &x : nullptr, &y, say, sizeof say); }); if (!ok && w) *w = Words(say, sizeof say); return ok != 0;
    };
    if (k.route) t.route = [fn = k.route, type](const Piece& p, const std::vector<Point>& clicked, std::string* w) {
        static std::vector<PlanPoint> out(4096); std::vector<PlanPoint> in; for (const Point& c : clicked) in.push_back({ c.x, c.y, c.z }); PlanPiece q; Fill(p, &q); char say[160] = ""; int n = 0;
        if (!Ask(&p, type, "route", [&] { n = fn(&q, in.data(), (int)in.size(), out.data(), (int)out.size(), say, sizeof say); })) return clicked;
        if (w) *w = Words(say, sizeof say); std::vector<Point> v; for (int i = 0; i < std::clamp(n, 0, (int)out.size()); i++) v.push_back({ out[(size_t)i].x, out[(size_t)i].y, out[(size_t)i].z }); return v;
    };
    if (k.settle) t.settle = [fn = k.settle, type](const Piece& p, std::vector<plan::Node>& nodes, const std::vector<std::pair<int, int>>& links) {
        std::vector<PlanNode> v; for (const plan::Node& n : nodes) v.push_back({ n.x, n.y, n.z, n.rose, n.fixed }); std::vector<int> l; for (const auto& [a, b] : links) { l.push_back(a); l.push_back(b); } PlanPiece q; Fill(p, &q); int ok = 0;
        if (!Ask(&p, type, "settle", [&] { ok = fn(&q, v.data(), (int)v.size(), l.data(), (int)links.size()); }) || !ok) return false;
        for (size_t i = 0; i < v.size(); i++) nodes[i].y = v[i].y; return true;
    };
    if (k.path) t.path = [fn = k.path, type](const Piece& p, int strand) {
        PlanPoint out[256]; PlanPiece q; Fill(p, &q); int n = 0; std::vector<Point> v; if (!Ask(&p, type, "path", [&] { n = fn(&q, strand, out, 256); })) return v;
        for (int i = 0; i < std::clamp(n, 0, 256); i++) if (std::isfinite(out[i].x + out[i].y + out[i].z)) v.push_back({ out[i].x, out[i].y, out[i].z }); return v;
    };
    if (k.facts) t.facts = [fn = k.facts, type](const Piece& p) {
        PlanFact out[12] = {}; PlanPiece q; Fill(p, &q); int n = 0; std::vector<plan::Fact> v; if (!Ask(&p, type, "facts", [&] { n = fn(&q, out, 12); })) return v;
        for (int i = 0; i < std::clamp(n, 0, 12); i++) v.push_back({ Words(out[i].title, sizeof out[i].title), Words(out[i].text, sizeof out[i].text) }); return v;
    };
    if (k.needs) t.asks = [fn = k.needs, type](const Piece& p) {
        PlanNeed out[32] = {}; PlanPiece q; Fill(p, &q); int n = 0; std::vector<plan::Need> v; if (!Ask(&p, type, "needs", [&] { n = fn(&q, out, 32); })) return v;
        for (int i = 0; i < std::clamp(n, 0, 32); i++) if (const std::string item = Words(out[i].item, sizeof out[i].item); std::isfinite(out[i].amount) && out[i].amount > 0) v.push_back({ item, out[i].amount }); return v;
    };
    if (!kinds.Tell(t, why)) return false;
    std::erase_if(told, [&](const plan::Thing& o) { return o.type == t.type; }); told.push_back(std::move(t)); return true;
}
bool Try(const std::string& who, const char* what, const std::function<void()>& f) { return Ask(nullptr, who, what, [&] { f(); }); }
bool Form(const PlanForm& f, std::string* why) {
    if (f.size < (int)sizeof f || !f.type || !kinds.Find(f.type)) { *why = std::string(f.type && f.size >= (int)sizeof f ? f.type : "a form") + ": there is no kind of that name yet"; return false; }
    const std::string type = f.type; Look l{ f.color & 0xFFFFFF, nullptr };
    if (f.faces) l.faces = [fn = f.faces, type](const plan::Piece& p) {
        static std::vector<PlanFace> out(256); PlanPiece q; Fill(p, &q); int n = 0; std::vector<plan::Face> v; if (!Ask(&p, type, "faces", [&] { n = fn(&q, out.data(), (int)out.size()); })) return v;
        for (int i = 0; i < std::clamp(n, 0, (int)out.size()); i++) { plan::Face o; bool fine = true; for (int k = 0; k < 4; k++) { const PlanPoint& c = out[(size_t)i].p[k]; o.p[k][0] = c.x; o.p[k][1] = c.y; o.p[k][2] = c.z; fine &= std::isfinite(c.x + c.y + c.z); } if (fine) v.push_back(o); } return v;
    };
    plan::Thing t = *kinds.Find(type); t.color = l.color; t.faces = l.faces; if (!kinds.Tell(t, why)) return false;
    for (plan::Thing& o : told) if (o.type == type) { o.color = l.color; o.faces = l.faces; }
    forms[type] = l; return true;
}
bool Tab(const plan::Tab& t, std::string* why) { if (!kinds.Tell(t, why)) return false; std::erase_if(tabs, [&](const plan::Tab& o) { return o.id == t.id; }); tabs.push_back(t); return true; }
bool Under(const std::string& type, const std::string& paths, std::string* why) {
    std::vector<std::string> v; std::string s; for (char c : paths + ",") if (c == ',') { if (!s.empty()) v.push_back(s); s.clear(); } else if (c != ' ') s += c;
    if (!kinds.Under(type, v, why)) return false;
    for (plan::Thing& t : told) if (t.type == type) t.tabs = v;
    under[type] = v; return true;
}
bool Section(const PlanSection& s, std::string* why) {
    plan::Layer l{ s.id ? s.id : "", s.title ? s.title : "", s.color & 0xFFFFFF, nullptr }; if (s.check) l.check = [fn = s.check, id = l.id] { Ask(nullptr, id, "check", [&] { fn(); }); };
    if (!kinds.Tell(l, why)) return false;
    std::erase_if(sections, [&](const plan::Layer& o) { return o.id == l.id; }); sections.push_back(std::move(l)); return true;
}

// ---- what is wrong with the plan
static std::vector<plan::Warning> warnings; static bool checking = false;
void Warn(uint32_t id, const char* text) {
    const plan::Piece* p = pieces.Get(id); if (!checking || !p || !text || !*text || warnings.size() >= 60) return;
    double x = p->at[0], z = p->at[2]; if (p->ends.size() == 2) { const plan::Piece *a = pieces.Get(p->ends[0]), *b = pieces.Get(p->ends[1]); if (!a || !b) return; x = (a->at[0] + b->at[0]) / 2; z = (a->at[2] + b->at[2]) / 2; }
    for (const plan::Warning& w : warnings) if (w.text == text && std::hypot(w.x - x, w.z - z) < 12) return;      // once for each place
    warnings.push_back({ text, x, z });
}
const std::vector<plan::Warning>& Warnings() {
    warnings = plan::Check(kinds, pieces); checking = true; const std::vector<plan::Layer> all = kinds.Layers(); for (const plan::Layer& l : all) if (l.check) l.check(); checking = false; return warnings;
}
void Fill(const plan::Piece& p, PlanPiece* o) {
    *o = {}; o->id = p.id; snprintf(o->type, sizeof o->type, "%s", p.type.c_str()); snprintf(o->section, sizeof o->section, "%s", p.layer.c_str()); snprintf(o->drawing, sizeof o->drawing, "%s", p.plan.c_str());
    o->state = (int)p.state; std::copy(p.at, p.at + 3, o->at); o->yaw = p.yaw; if (p.ends.size() == 2) { o->ends[0] = p.ends[0]; o->ends[1] = p.ends[1]; }
}

// ---- materials
void PriceFrom(double (*fn)(const char*)) { price_from = fn; }
double Price(const std::string& item) { if (price_from) if (const double p = AskPrice(item.c_str()); std::isfinite(p) && p >= 0) return p; return kinds.Price(item); }
std::vector<Line> Materials(const std::string& of) {
    std::map<std::string, double> sum; for (const auto& [id, p] : pieces.All()) if (p.state != plan::State::built && (of.empty() || p.plan == of)) {
        for (const plan::Need& n : kinds.Needs(p, pieces)) sum[n.item] += n.amount;
    }
    std::vector<Line> v; for (const auto& [item, n] : sum) { const double c = Price(item); v.push_back({ item, kinds.Title(item), n, c < 0 ? -1 : c * n }); }
    std::stable_sort(v.begin(), v.end(), [](const Line& a, const Line& b) { return a.cost > b.cost; }); return v;
}

// ---- files. Everything of ours is in <the player's folder>/planner: plans/, one for each save of the game, and blueprints/
static std::string Profile() {                                     // the player's folder while no save names it: the one played in last
    std::error_code e; wchar_t roaming[MAX_PATH] = L""; GetEnvironmentVariableW(L"APPDATA", roaming, MAX_PATH); std::string best; fs::file_time_type last{};
    if (*roaming) for (const auto& d : fs::directory_iterator(fs::path(roaming) / "Dirt Town", e)) {
        const std::string n = S(d.path().filename()); if (!d.is_directory(e) || n.empty() || n.find_first_not_of("0123456789") != std::string::npos) continue;
        if (const auto t = fs::last_write_time(d.path(), e); best.empty() || t > last) { last = t; best = S(d.path() / MOD); }
    }
    return best;
}
static std::string NewFile() { return home + "/plans/new-" + Safe(map) + ".toml"; }      // of a map that was not saved yet
static std::string PlanFile() { return save.empty() ? NewFile() : home + "/plans/" + S(P(save).stem()) + ".toml"; }
static std::string Stamp() { return "# with the save of " + std::to_string((long long)Time(save).time_since_epoch().count()) + "\n"; }      // which writing of the game's save this goes with
static std::string left; static bool failed = false, view_failed = false; static unsigned tried = 0, view_tried = 0;      // left: the new game's file, until the save has its own
constexpr unsigned AGAIN = 300;                                    // ticks until what could not be written is tried once more
static void Write() {
    std::string why; kept = pieces.Changes(); if (map.empty() || home.empty()) return;
    tried = ticks; const bool was = failed; failed = !plan::Keep(PlanFile(), left, Stamp() + pieces.Save(), &why);
    if (failed && !was) { ml->Log(MOD, "the plan was not saved: %s", why.c_str()); ml->Toast("The plan could not be saved"); }
}
static void WriteView() {
    view_tried = ticks; if (home.empty()) return;
    plan::Data d; plan::Array h; for (const std::string& l : hidden) h.push_back(l); d.top.Set("format", 1).Set("holograms", holograms).Set("cage", cage).Set("controls", controls_board).Set("controls_world", controls_world).Set("controls_build", controls_build).Set("hidden", h); std::string why;
    for (const auto& [id, slots] : own_bars) { plan::Array a; for (const std::string& s : slots) a.push_back(s); d.top.Set("bar." + id, a); }
    const bool was = view_failed; view_dirty = view_failed = !plan::SaveSafely(home + "/view.toml", plan::Write(d), &why); if (view_failed && !was) ml->Log(MOD, "what is shown was not saved: %s", why.c_str());
}
static void ReadView() {
    std::string text, from, why; plan::Data d; if (!plan::LoadSafely(home + "/view.toml", &text, &from) || !plan::Parse(text, &d, &why)) return;
    holograms = d.top.Flag("holograms", true); cage = d.top.Flag("cage"); controls_board = d.top.Flag("controls", true); controls_world = d.top.Flag("controls_world", true); controls_build = d.top.Flag("controls_build", true); hidden.clear(); for (const std::string& l : d.top.Texts("hidden")) hidden.insert(l);
    own_bars.clear(); for (const auto& [key, v] : d.top.keys) if (key.rfind("bar.", 0) == 0) own_bars[key.substr(4)] = d.top.Texts(key);
}
void Trees() { if (game::CanHideTrees()) no_trees = !no_trees; else ml->Toast("Trees cannot be hidden on this version of the game"); }
void ViewChanged() { view_dirty = true; }
static void Load() {
    std::string text, from, why; pieces.Clear();
    if (save.empty()) { Remove(NewFile()); Write(); return; }      // an empty one says that this game has no plan, whatever a deleted save left
    const std::string file = plan::Latest(PlanFile(), NewFile(), save); const bool whole = plan::LoadSafely(file, &text, &from);
    if (whole && !pieces.Load(text, &why)) {
        ml->Log(MOD, "the plan was not read: %s", why.c_str()); ml->Toast("This map's plan could not be read. It was put aside"); plan::Aside(file); pieces.Clear();
    } else if (!whole && There(file)) { ml->Log(MOD, "the plan and its copies are damaged"); ml->Toast("This map's plan is damaged. It was put aside"); plan::Aside(file); }
    else if (whole) {
        if (text.rfind(Stamp(), 0) == 0) { if (const int n = pieces.Revert()) ml->Log(MOD, "%d pieces are planned again: the game was not saved since they were built", n); }
        else pieces.Settle();
    }
    if (file == NewFile()) left = file;
    Write();
}
void Start(const std::string& f) { folder = f; home = Profile(); if (!home.empty()) ReadView(); ReadKinds(); }
void Site(uintptr_t s) {
    if (!map.empty() && (failed || kept != pieces.Changes())) Write();
    if (view_dirty) WriteView();
    left.clear(); failed = false; tried = view_tried = 0; site = s; map.clear(); title.clear(); save.clear(); pieces.Clear(); history.Clear(); taken.clear(); no_trees = false; hidden_drawings.clear(); drawing = "Drawing 1"; ticks = 0;
    std::string file, slot, name; if (!game::SiteFiles(s, &file, &slot, &name)) return;
    if (!slot.empty()) home = S(P(slot).parent_path().parent_path() / MOD); else if (home.empty()) home = Profile();
    if (home.empty()) { ml->Log(MOD, "the player's folder is not known until the game is saved once"); }
    const fs::path f = P(file); const std::string stem = S(f.stem()), in = S(f.parent_path().filename()); map = stem == in ? stem : in + "/" + stem; title = name; save = slot; written = save.empty() ? fs::file_time_type{} : Time(save);
    ReadKinds(); if (!home.empty()) { ReadView(); Load(); }
    if (!pieces.All().empty()) for (const auto& [id, p] : pieces.All()) if (!p.plan.empty()) { drawing = p.plan; break; }
    seen = kept = pieces.Changes(); ml->Log(MOD, "map '%s': %zu pieces on the plan", map.c_str(), pieces.All().size());
}
void Tick(uintptr_t) {
    if (map.empty()) return;
    ticks++; if (pieces.Changes() != seen) { seen = pieces.Changes(); changed_at = ticks; }
    if (ticks % 60 == 0) {
        std::string file, slot, name;
        if (game::SiteFiles(site, &file, &slot, &name) && !slot.empty() && slot != save) {      // saved for the first time, or into another slot: the plan goes along
            if (save.empty()) left = NewFile(); save = slot; if (home.empty()) home = S(P(slot).parent_path().parent_path() / MOD);
            written = Time(save); pieces.Settle(); Write();
        } else if (!save.empty()) if (const auto t = Time(save); t != written) { written = t; pieces.Settle(); Write(); }
        if (view_dirty && (!view_failed || ticks - view_tried >= AGAIN)) WriteView();
        if (failed && ticks - tried >= AGAIN) Write();
    }
    if (kept != pieces.Changes() && ticks - changed_at > 60) Write();
}

// ---- blueprints: the player's own, and those that came with a map or a mod in its blueprints folder
std::vector<Print> Blueprints() {
    std::vector<Print> v; std::error_code e;
    auto in = [&](const fs::path& dir, const std::string& from) { std::vector<Print> some; for (const auto& f : fs::directory_iterator(dir, e)) if (f.path().extension() == ".toml") some.push_back({ S(f.path().stem()), S(f.path()), from }); std::sort(some.begin(), some.end(), [](const Print& a, const Print& b) { return a.name < b.name; }); v.insert(v.end(), some.begin(), some.end()); };
    if (!home.empty()) in(P(home) / "blueprints", "");
    EachMod([&](const fs::path& m) { in(m / "blueprints", S(m.filename())); }); return v;
}
bool Keep(const std::string& name, const std::string& text, std::string* why) {
    const std::string n = Safe(name); if (n.empty()) { *why = "Give it a name first"; return false; } if (home.empty()) { *why = "Save the game once first"; return false; }
    std::error_code e; fs::create_directories(P(home) / "blueprints", e); FILE* f = nullptr; _wfopen_s(&f, P(home + "/blueprints/" + n + ".toml").c_str(), L"wb"); bool ok = f && fwrite(text.data(), 1, text.size(), f) == text.size(); if (f) ok = fclose(f) == 0 && ok;
    if (!ok) *why = "The blueprint could not be saved"; return ok;
}
bool Forget(const Print& p) { std::error_code e; return p.from.empty() && fs::remove(P(p.file), e); }
}
