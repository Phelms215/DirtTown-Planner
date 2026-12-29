#include "host.h"
#include "game/game.h"
#include "plan/file.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <windows.h>

namespace fs = std::filesystem;
namespace host {
const char* const MOD = "planner"; const MLApi* ml = nullptr;
plan::Pieces pieces; plan::Catalog kinds; plan::History history;
std::string map, title, drawing = "Drawing 1"; std::set<std::string> hidden, hidden_drawings; bool holograms = true, controls_board = true, controls_world = true; uintptr_t site = 0; double me[3] = {};
plan::Ground ground = [](double x, double z) { return (double)game::Ground(site, x, z); };

static std::string folder, home, save; static unsigned ticks = 0, kept = 0, seen = 0, changed_at = 0; static fs::file_time_type written; static bool view_dirty = false;
static std::vector<plan::Thing> told; static double (*price_from)(const char*) = nullptr;

static fs::path P(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
static std::string S(const fs::path& p) { const auto u = p.generic_u8string(); return std::string(u.begin(), u.end()); }
static fs::file_time_type Time(const std::string& f) { std::error_code e; const auto t = fs::last_write_time(P(f), e); return e ? fs::file_time_type{} : t; }
static bool There(const std::string& f) { std::error_code e; return fs::exists(P(f), e); }
static void Remove(const std::string& f) { std::error_code e; for (const char* t : { "", ".1", ".2", ".3" }) fs::remove(P(f + t), e); }
static std::string Safe(std::string s) { for (char& c : s) if (strchr("\\/:*?\"<>|", c) || (unsigned char)c < 32) c = '_'; while (!s.empty() && (s.back() == '.' || s.back() == ' ')) s.pop_back(); return s; }

plan::Pen Pen() { return { pieces, kinds, ground, drawing }; }
const plan::Thing* KindOf(const plan::Piece& p) { return kinds.Find(p.type); }
bool Shown(const plan::Piece& p) { return !hidden.count(p.layer) && !hidden_drawings.count(p.plan); }
std::set<std::string> Drawings() { std::set<std::string> s{ drawing }; for (const auto& [id, p] : pieces.All()) if (!p.plan.empty()) s.insert(p.plan); return s; }
std::string Home() { return home; }

// ---- kinds, from every mod's *.planner.toml: the game's own mods folder, the player's and the Workshop's
template <class F> static void EachMod(F f) {
    std::error_code e; const fs::path us = P(folder), mods = us.parent_path(); f(us);      // ours first, so that others can replace what is in it
    auto all = [&](const fs::path& in, bool skip) { std::vector<fs::path> v; for (const auto& m : fs::directory_iterator(in, e)) if (m.is_directory(e) && !(skip && m.path().filename() == us.filename())) v.push_back(m.path()); std::sort(v.begin(), v.end()); for (const auto& m : v) f(m); };
    all(mods, true); if (!home.empty()) all(P(home).parent_path() / "mods", false);
    all(mods.parent_path().parent_path().parent_path() / "workshop" / "content" / "5275590", false);
}
static void ReadKinds() {
    kinds = {}; std::vector<std::string> wrong; std::string text; size_t files = 0;
    EachMod([&](const fs::path& mod) { for (const std::string& f : plan::FilesOf(S(mod), "planner.toml")) if (plan::ReadFile(f, &text)) { files++; kinds.Read(text, S(mod.filename()), &wrong, S(mod)); } });
    std::string why; for (const plan::Thing& t : told) if (!kinds.Tell(t, &why)) wrong.push_back(why);
    for (const std::string& w : wrong) ml->Log(MOD, "left out: %s", w.c_str());
    ml->Log(MOD, "%zu things to plan, from %zu files and %zu told by other mods", kinds.All().size(), files, told.size());
}
// Another mod's code may fail. It must not take the plan along
int AskNeeds(int (*fn)(const PlanPiece*, PlanNeed*, int), const PlanPiece* p, PlanNeed* out, int most) { __try { return fn(p, out, most); } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; } }
static double AskPrice(const char* item) { __try { return price_from(item); } __except (EXCEPTION_EXECUTE_HANDLER) { price_from = nullptr; return -1; } }
bool Tell(const PlanKind& k, std::string* why) {
    auto s = [](const char* t) { return std::string(t ? t : ""); }; plan::Thing t;
    t.type = s(k.type); t.title = s(k.title); t.about = s(k.about); t.layer = s(k.layer); t.ends = s(k.ends); t.link = s(k.link); t.model = s(k.model); t.from = "code";
    if (k.shape < PLAN_THING || k.shape > PLAN_ROAD) { *why = t.type + ": there is no such shape"; return false; }
    t.shape = (plan::Shape)k.shape; t.free = (k.flags & PLAN_FREE) != 0; t.hidden = (k.flags & PLAN_HIDDEN) != 0;
    t.w = k.w; t.l = k.l; t.h = k.h; t.reach = k.reach; t.depth = k.depth; t.high = k.high; t.grade = k.grade; t.fall = k.fall; t.step = k.step; t.wires = std::clamp(k.wires, 1, 12); t.apart = k.apart; t.hang = k.hang;
    if (k.needs) t.asks = [fn = k.needs, type = t.type](const plan::Piece& p) {
        PlanPiece q; Fill(p, &q); PlanNeed n[32] = {}; const int c = AskNeeds(fn, &q, n, 32); std::vector<plan::Need> v;
        for (int i = 0; i < std::min(c, 32); i++) { n[i].item[sizeof n[i].item - 1] = 0; if (std::isfinite(n[i].amount) && n[i].amount > 0) v.push_back({ n[i].item, n[i].amount }); }
        return v;
    };
    if (!kinds.Tell(t, why)) return false;
    std::erase_if(told, [&](const plan::Thing& o) { return o.type == t.type; }); told.push_back(std::move(t)); return true;
}
void Fill(const plan::Piece& p, PlanPiece* o) {
    *o = {}; o->id = p.id; snprintf(o->type, sizeof o->type, "%s", p.type.c_str()); snprintf(o->layer, sizeof o->layer, "%s", p.layer.c_str()); snprintf(o->drawing, sizeof o->drawing, "%s", p.plan.c_str());
    o->state = (int)p.state; std::copy(p.at, p.at + 3, o->at); o->yaw = p.yaw; if (p.ends.size() == 2) { o->ends[0] = p.ends[0]; o->ends[1] = p.ends[1]; }
}

// ---- materials
void PriceFrom(double (*fn)(const char*)) { price_from = fn; }
double Price(const std::string& item) { if (price_from) if (const double p = AskPrice(item.c_str()); std::isfinite(p) && p >= 0) return p; return kinds.Price(item); }
std::vector<Line> Materials(const std::string& of) {
    std::map<std::string, double> sum; for (const auto& [id, p] : pieces.All()) if (p.state != plan::State::built && (of.empty() || p.plan == of)) {
        for (const plan::Need& n : kinds.Needs(p, pieces)) sum[n.item] += n.amount;
        if (const plan::Thing* t = kinds.Find(p.type); t && !(p.ends.empty() && plan::PadUnder(*t, p.at[0], p.at[2], pieces, kinds, id))) { const plan::Dirt d = plan::Earth(*t, p, pieces, ground); if (d.dig > .05) sum["dig_m3"] += d.dig; if (d.fill > .05) sum["fill_m3"] += d.fill; }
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
static void Write() {
    std::string why; kept = pieces.Changes(); if (map.empty() || home.empty()) return;
    static bool said = false; if (plan::SaveSafely(PlanFile(), Stamp() + pieces.Save(), &why)) { said = false; return; }
    ml->Log(MOD, "the plan was not saved: %s", why.c_str()); if (!said) ml->Toast("The plan could not be saved"); said = true;
}
static void WriteView() {
    view_dirty = false; if (home.empty()) return;
    plan::Data d; plan::Array h; for (const std::string& l : hidden) h.push_back(l); d.top.Set("format", 1).Set("holograms", holograms).Set("controls", controls_board).Set("controls_world", controls_world).Set("hidden", h); std::string why; plan::SaveSafely(home + "/view.toml", plan::Write(d), &why);
}
static void ReadView() {
    std::string text, from, why; plan::Data d; if (!plan::LoadSafely(home + "/view.toml", &text, &from) || !plan::Parse(text, &d, &why)) return;
    holograms = d.top.Flag("holograms", true); controls_board = d.top.Flag("controls", true); controls_world = d.top.Flag("controls_world", true); hidden.clear(); for (const std::string& l : d.top.Texts("hidden")) hidden.insert(l);
}
void ViewChanged() { view_dirty = true; }
static void Load() {
    std::string text, from, why; pieces.Clear();
    if (save.empty()) { Remove(NewFile()); return; }
    std::string file = PlanFile(); bool whole = plan::LoadSafely(file, &text, &from);
    // the first save of a new map may be the one the game makes while it closes. That is younger than the last we kept of it
    if (!whole && There(NewFile()) && Time(NewFile()) <= Time(save)) { file = NewFile(); whole = plan::LoadSafely(file, &text, &from); }
    if (whole && !pieces.Load(text, &why)) {
        ml->Log(MOD, "the plan was not read: %s", why.c_str()); ml->Toast("This map's plan could not be read. It was put aside"); std::error_code e; fs::rename(P(from), P(from + ".broken"), e); pieces.Clear();
    } else if (!whole && There(file)) { ml->Log(MOD, "the plan and its copies are damaged"); ml->Toast("This map's plan is damaged. It was put aside"); std::error_code e; fs::rename(P(file), P(file + ".broken"), e); }
    else if (whole) {
        if (text.rfind(Stamp(), 0) == 0) { if (const int n = pieces.Revert()) ml->Log(MOD, "%d pieces are planned again: the game was not saved since they were built", n); }
        else pieces.Settle();
    }
    if (file == NewFile()) Remove(file);
    Write();
}
void Start(const std::string& f) { folder = f; home = Profile(); if (!home.empty()) ReadView(); ReadKinds(); }
void Site(uintptr_t s) {
    if (!map.empty() && kept != pieces.Changes()) Write();
    if (view_dirty) WriteView();
    site = s; map.clear(); title.clear(); save.clear(); pieces.Clear(); history.Clear(); hidden_drawings.clear(); drawing = "Drawing 1"; ticks = 0;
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
            const std::string was = save.empty() ? NewFile() : ""; save = slot; if (home.empty()) home = S(P(slot).parent_path().parent_path() / MOD);
            written = Time(save); pieces.Settle(); Write(); if (!was.empty()) Remove(was);
        } else if (!save.empty()) if (const auto t = Time(save); t != written) { written = t; pieces.Settle(); Write(); }
        if (view_dirty) WriteView();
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
