// The table sdk/planner.h describes, for other mods
#include "bars.h"
#include "board.h"
#include "build3d.h"
#include "host.h"
#include "menu.h"
#include "plan/gaps.h"
#include "plan/raise.h"
#include "stakes.h"
#include "world.h"
#include <algorithm>
#include <cmath>
#include <cstring>

using namespace host;
static bool Ends(const char* s, size_t n) { return memchr(s, 0, n) != nullptr; }
static int Put(const std::string& s, char* out, int n) { if (out && n > 0) { const size_t k = std::min(s.size(), (size_t)n - 1); memcpy(out, s.data(), k); out[k] = 0; } return (int)s.size(); }
static int ApiTell(const PlanKind* k) { std::string why; if (!k) return 0; if (Tell(*k, &why)) { world::Again(); return 1; } ml->Log(MOD, "left out: %s", why.c_str()); return 0; }
static int ApiSection(const PlanSection* s) { std::string why; if (!s) return 0; if (Section(*s, &why)) { world::Again(); return 1; } ml->Log(MOD, "left out: %s", why.c_str()); return 0; }
static double ApiGround(double x, double z) { return ground(x, z); }
static double ApiOption(const PlanPiece* p, const char* key) { return p ? Option(*p, key) : 0; }
// A site is kept among the pieces, but is none for other mods: they have Sites
static const plan::Piece* Get(uint32_t id) { const plan::Piece* p = pieces.Get(id); return p && p->type != plan::SITE ? p : nullptr; }
static int ApiKinds(PlanKind* out, int most) {
    static std::map<std::string, std::vector<PlanOption>> kept; const auto& all = kinds.All(); if (out) for (int i = 0; i < std::min(most, (int)all.size()); i++) {
        const plan::Thing& t = all[(size_t)i]; PlanKind& k = out[i]; k = {}; k.type = t.type.c_str(); k.title = t.title.c_str(); k.about = t.about.c_str(); k.section = t.layer.c_str(); k.shape = (int)t.shape; k.flags = (t.free ? PLAN_FREE : 0) | (t.hidden ? PLAN_HIDDEN : 0) | (t.on_top ? PLAN_ON_TOP : t.spread ? PLAN_SPREAD : 0) | (t.upright ? PLAN_UPRIGHT : 0) | (t.opening ? PLAN_OPENING : 0) | (t.on_wall ? PLAN_ON_WALL : 0) | (t.on_ceiling ? PLAN_ON_CEILING : 0) | (t.cover ? PLAN_ON_SIDE : 0) | (t.run ? PLAN_RUN : 0);
        k.w = (float)t.w; k.l = (float)t.l; k.h = (float)t.h; k.step = (float)t.step; k.link = t.link.c_str(); k.model = t.model.c_str(); k.solid = t.solid.c_str();
        std::vector<PlanOption>& set = kept[t.type]; set.clear(); for (const plan::Option& o : t.options) set.push_back({ o.key.c_str(), o.title.c_str(), o.unit.c_str(), o.least, o.most, o.step, o.usual }); k.options = set.empty() ? nullptr : set.data(); k.option_count = (int)set.size();
    }
    return (int)all.size();
}
static const char* ApiMap() { return map.c_str(); }
static int ApiPieces(const char* type, PlanPiece* out, int most) {
    const std::string want = type ? type : ""; int n = 0; for (const auto& [id, p] : pieces.All()) if (p.type != plan::SITE && p.type.rfind(want, 0) == 0) { if (out && n < most) Fill(p, &out[n]); n++; } return n;
}
static int ApiPiece(uint32_t id, PlanPiece* out) { const plan::Piece* p = Get(id); if (p && out) Fill(*p, out); return p != nullptr; }
static uint32_t ApiAdd(const PlanPiece* p) {
    if (!p || map.empty() || !Ends(p->type, sizeof p->type) || !Ends(p->section, sizeof p->section) || !Ends(p->drawing, sizeof p->drawing) || !*p->type || p->state < 0 || p->state > 2 || !std::isfinite(p->at[0]) || !std::isfinite(p->at[1]) || !std::isfinite(p->at[2]) || !std::isfinite(p->yaw)) return 0;
    if ((p->ends[0] != 0) != (p->ends[1] != 0) || (p->ends[0] && p->ends[0] == p->ends[1])) return 0;
    const plan::Thing* t = kinds.Find(p->type); if (!t && strcmp(p->type, plan::POINT)) return 0;
    plan::Piece q; q.type = p->type; q.layer = *p->section ? p->section : t ? t->layer : ""; q.plan = *p->drawing ? p->drawing : drawing; q.state = (plan::State)p->state; std::copy(p->at, p->at + 3, q.at); q.yaw = p->yaw; if (q.layer.empty()) return 0;
    if (p->ends[0]) { for (uint32_t e : p->ends) if (const plan::Piece* o = Get(e); !o || !o->ends.empty()) return 0; q.ends = { p->ends[0], p->ends[1] }; }
    return pieces.Add(q);
}
static int ApiRemove(uint32_t id) { return Get(id) && pieces.Remove(id); }
static int ApiMove(uint32_t id, double x, double y, double z, float yaw) {
    const plan::Piece* p = Get(id); if (!p || !p->ends.empty() || !std::isfinite(x + z + yaw) || std::isinf(y)) return 0;
    if (std::isnan(y)) y = ground(x, z);
    if (!std::isfinite(y)) return 0;
    if (p->at[0] == x && p->at[1] == y && p->at[2] == z && p->yaw == yaw) return 1;
    plan::Piece* q = pieces.Edit(id); q->at[0] = x; q->at[1] = y; q->at[2] = z; q->yaw = yaw; return 1;
}
static int ApiState(uint32_t id, int state) { return state >= 0 && state <= 2 && Get(id) && pieces.Turn(id, (plan::State)state); }
static int ApiBuilt(const char* type, double x, double z, double within) {
    uint32_t best = 0; for (const auto& [id, p] : pieces.All()) if (type && p.type == type && p.state == plan::State::planned) {
        double px = p.at[0], pz = p.at[2]; if (p.ends.size() == 2) { const plan::Piece *a = pieces.Get(p.ends[0]), *b = pieces.Get(p.ends[1]); if (!a || !b) continue; px = (a->at[0] + b->at[0]) / 2; pz = (a->at[2] + b->at[2]) / 2; }
        if (const double d = std::hypot(px - x, pz - z); d <= within) { within = d; best = id; }
    }
    if (best) pieces.Turn(best, plan::State::built); return (int)best;
}
static int ApiNote(uint32_t id, const char* key, char* out, int n) { const plan::Piece* p = Get(id); std::string v; if (p && key) { v = p->more.Text(key); if (v.empty()) if (const double d = p->more.Number(key, NAN); std::isfinite(d)) { char b[32]; snprintf(b, sizeof b, "%.10g", d); v = b; } } return Put(v, out, n); }
static void ApiSetNote(uint32_t id, const char* key, const char* text) {
    if (!key || !*key || !strcmp(key, "was") || !strcmp(key, "over") || strpbrk(key, " =\"\n[]#")) return;      // these two are Planner's own
    if (plan::Piece* p = Get(id) ? pieces.Edit(id) : nullptr) {
        if (!text || !*text) { p->more.Drop(key); return; }
        // what the player can set as well is a number, or Planner itself would go by the usual value
        const plan::Thing* t = kinds.Find(p->type); char* end = nullptr; const double v = strtod(text, &end);
        if (t && !*end && std::isfinite(v) && std::any_of(t->options.begin(), t->options.end(), [&](const plan::Option& o) { return o.key == key; })) p->more.Set(key, v); else p->more.Set(key, text);
    }
}
static unsigned ApiChanges() { return pieces.Changes(); }
static int ApiNeeds(const char* of, PlanNeed* out, int most) { const auto v = Materials(of ? of : ""); if (out) for (int i = 0; i < std::min(most, (int)v.size()); i++) { out[i] = {}; Put(v[(size_t)i].item, out[i].item, sizeof out[i].item); out[i].amount = v[(size_t)i].amount; } return (int)v.size(); }
static int ApiCopy(const uint32_t* ids, int n, double x, double z, char* out, int room) { if (!ids || n <= 0) return 0; std::vector<uint32_t> which; for (int i = 0; i < n; i++) if (Get(ids[i])) which.push_back(ids[i]); const std::string s = plan::Print(Pen(), which, x, z); if (out && (int)s.size() >= room) return 0; Put(s, out, room); return (int)s.size(); }
static int ApiPaste(const char* text, double x, double y, double z, float yaw, const char* on, char* why, int n) {
    std::string w; std::vector<uint32_t> ids; if (map.empty() || !text) w = "no map is open"; else if (!std::isfinite(x + z + yaw) || std::isinf(y)) w = "that is no place"; else if (pieces.Paste(text, x, y, z, yaw, on && *on ? on : drawing, &ids, &w) && std::isnan(y)) { plan::Pen p = Pen(); ids = plan::Rest(p, ids); }
    if (why) Put(w, why, n); return (int)ids.size();
}
static int ApiOpen() { return board::IsOpen(); }
static void ApiShow(int on) { board::Show(on != 0); }
static int ApiHolograms() { return holograms; }
static int ApiForm(const PlanForm* f) { std::string why; if (!f) return 0; if (Form(*f, &why)) { world::Again(); return 1; } ml->Log(MOD, "left out: %s", why.c_str()); return 0; }
static int ApiSize(const PlanPiece* p, double* o) {
    const plan::Thing* t = p && o ? kinds.Find(p->type) : nullptr; if (!t) return 0; plan::Piece q; q.type = p->type; for (const plan::Option& s : t->options) q.more.Set(s.key, Option(*p, s.key.c_str()));
    const plan::Size s = plan::Extent(*t, q); o[0] = s.w; o[1] = s.l; o[2] = s.h; if (t->cover) if (const plan::Piece* at = Get(p->id)) { plan::Wall w; double side, low, high; if (plan::Behind(*t, *at, pieces, kinds, &w, &side)) { plan::Band(*t, *at, w, &low, &high); o[0] = w.m; o[2] = high - low; } } if (t->shape != plan::Shape::thing) if (const plan::Piece *a = pieces.Get(p->ends[0]), *b = pieces.Get(p->ends[1]); a && b) o[1] = std::hypot(b->at[0] - a->at[0], b->at[2] - a->at[2], t->run ? b->at[1] - a->at[1] : 0); return 1;
}
static int ApiOpenings(uint32_t line, PlanPiece* out, int most) { const plan::Piece* p = pieces.Get(line); plan::Wall w; if (!p || !plan::Stands(*p, pieces, kinds, &w)) return 0; int n = 0; for (const plan::Hole& h : plan::Holes(w, pieces, kinds)) if (const plan::Piece* o = pieces.Get(h.id)) { if (out && n < most) Fill(*o, &out[n]); n++; } return n; }
static int ApiBar(const PlanBar* b) { std::string why; if (!b) return 0; if (bars::Tell(*b, &why)) return 1; ml->Log(MOD, "left out: %s", why.c_str()); return 0; }
static void ApiShowBar(const char* id, int on) { if (bars::Bar* b = id ? bars::Find(id) : nullptr) b->shown = on != 0; }
static void ApiPick(const char* id, int slot) { if (bars::Bar* b = id ? bars::Find(id) : nullptr) bars::Take(*b, slot); }
static int ApiInHand(const char* id) { const bars::Bar* b = id ? bars::Find(id) : nullptr; return !b || (!b->shown && !(build3d::IsOpen() && menu::Up() == b)) ? -1 : b->hand; }
static void ApiBuild(int on) { build3d::Show(on != 0); }
static int ApiBuilding() { return build3d::IsOpen(); }
static int ApiAim(PlanAim* out) { return build3d::Aim(out); }

// ---- version 4
static int ApiSites(PlanSite* out, int most) {
    const std::vector<plan::Plot> v = plan::Plots(pieces); if (out) for (int i = 0; i < std::min(most, (int)v.size()); i++) { const plan::Plot& s = v[(size_t)i]; out[i] = {}; out[i].id = s.id; Put(s.name, out[i].name, sizeof out[i].name); out[i].least[0] = s.x0; out[i].least[1] = s.z0; out[i].most[0] = s.x1; out[i].most[1] = s.z1; } return (int)v.size();
}
static uint32_t ApiSetSite(const PlanSite* s) { if (!s || map.empty() || !Ends(s->name, sizeof s->name)) return 0; plan::Plot p; p.id = s->id; p.name = s->name; p.x0 = s->least[0]; p.z0 = s->least[1]; p.x1 = s->most[0]; p.z1 = s->most[1]; return plan::SetPlot(pieces, p); }
static int ApiRemoveSite(uint32_t id) { plan::Plot s; return plan::PlotOf(pieces, id, &s) && pieces.Remove(id); }
static int ApiOpenSite(uint32_t id) { return build3d::Open(id, false); }
static uint32_t ApiSiteOpen() { return build3d::On(); }
static int ApiFaces(uint32_t id, PlanFace* out, int most) {
    const plan::Piece* p = Get(id); if (!p) return 0; const plan::Solid& s = plan::Kept(*p, pieces, kinds).solid; if (out) for (int i = 0; i < std::min(most, (int)s.faces.size()); i++) for (int k = 0; k < 4; k++) { const auto& q = s.faces[(size_t)i].p[k]; out[i].p[k] = { q[0], q[1], q[2] }; } return (int)s.faces.size();
}
static void ApiTakeOver(uint32_t id, int on) { if (on ? Get(id) && taken.insert(id).second : taken.erase(id) != 0) world::Again(); }
static int ApiLine(uint32_t id, double* from, double* to) { const plan::Piece* p = Get(id); plan::Wall w; plan::V3 a, b; if (!p || !from || !to || !plan::Stands(*p, pieces, kinds, &w) || !plan::Reaching(w, pieces, kinds, &a, &b)) return 0; from[0] = a.x; from[1] = a.y; from[2] = a.z; to[0] = b.x; to[1] = b.y; to[2] = b.z; return 1; }
static int ApiTab(const char* path, const char* name, int order) { std::string why; if (path && name && Tab({ path, name, (double)order }, &why)) return 1; ml->Log(MOD, "left out: %s", why.empty() ? "a tab without a name" : why.c_str()); return 0; }
static int ApiUnder(const char* type, const char* paths) { std::string why; if (type && paths && Under(type, paths, &why)) return 1; ml->Log(MOD, "left out: %s", why.empty() ? "a place in the menu for nothing" : why.c_str()); return 0; }

// ---- version 5
static int ApiGaps(uint32_t id, PlanGap* out, int most) { const plan::Piece* p = Get(id); if (!p) return 0; const std::vector<plan::Gap> v = plan::Gaps(*p, pieces, kinds); if (out) for (int i = 0; i < std::min(most, (int)v.size()); i++) { const plan::Gap& g = v[(size_t)i]; out[i] = { { g.x, g.z }, g.w, g.l, g.cause }; } return (int)v.size(); }
static plan::Climb Climb_(uint32_t id) { const plan::Piece* p = Get(id); const plan::Thing* t = p && p->ends.empty() ? kinds.Find(p->type) : nullptr; return t && t->climb ? t->climb(*p) : plan::Climb{}; }
static int ApiFlights(uint32_t id, PlanFlight* out, int most) { const std::vector<plan::Flight> v = Climb_(id).flights; if (out) for (int i = 0; i < std::min(most, (int)v.size()); i++) { const plan::Flight& f = v[(size_t)i]; out[i] = { { f.at.x, f.at.y, f.at.z }, (float)f.yaw, f.wide, f.run, f.rise, f.steps }; } return (int)v.size(); }
static int ApiLandings(uint32_t id, PlanLanding* out, int most) { const std::vector<plan::Landing> v = Climb_(id).landings; if (out) for (int i = 0; i < std::min(most, (int)v.size()); i++) { const plan::Landing& f = v[(size_t)i]; out[i] = { { f.at.x, f.at.y, f.at.z }, (float)f.yaw, f.wide, f.l }; } return (int)v.size(); }
static int ApiClimb(const PlanClimb* c) { std::string why; if (!c) return 0; if (Climb(*c, &why)) { world::Again(); return 1; } ml->Log(MOD, "left out: %s", why.c_str()); return 0; }

// ---- version 6
static int ApiCanStake() { return stakes::Can(); }
static int ApiStake(const PlanStakes* s, char* why, int n) {
    std::string w; std::vector<plan::Point> v; const bool fine = s && s->size >= (int)sizeof *s && s->key && *s->key && (s->kind == PLAN_STAKES_LINE || s->kind == PLAN_STAKES_PAD) && s->points && s->count > 0 && s->count <= 20000;
    if (map.empty()) w = "No map is open"; else if (!fine) w = "These stakes have no key, no points or too many of them"; else { for (int i = 0; i < s->count; i++) v.push_back({ s->points[i].x, s->points[i].y, s->points[i].z }); if (stakes::Tell(s->key, s->name && *s->name ? s->name : s->key, v, s->kind == PLAN_STAKES_LINE, &w)) { Put("", why, n); return 1; } }
    Put(w, why, n); return 0;
}
static int ApiStaked(const char* key) { return key && *key ? stakes::Called(key) : 0; }
static int ApiTrench(const char* type, double depth) { if (type && Trench(type, depth)) return 1; ml->Log(MOD, "left out: a trench %.2f m deep for \"%s\", which is no line", depth, type ? type : ""); return 0; }
static int ApiUnstake(const char* key) { return key && *key ? stakes::PullCalled(key) : 0; }

static int ApiSheet(const PlanSheet* s) {
    if (!s || s->size < (int)sizeof *s || !s->id || !*s->id || map.empty()) return 0;
    if (s->count <= 0 || !s->marks) { if (sheets.erase(s->id)) world::Again(); return 1; }
    plan::Sheet n; n.id = s->id; n.title = s->title ? s->title : ""; std::string why;
    for (int i = 0; i < s->count; i++) {
        const PlanMark& m = s->marks[i]; plan::Marked o; if (m.kind < PLAN_MARK_AREA || m.kind > PLAN_MARK_SPOT) continue;      // of a newer version
        o.kind = (plan::Mark)m.kind; o.name = m.name ? m.name : ""; o.copy = m.copy ? m.copy : ""; o.wide = m.wide; o.deep = m.deep; if (m.points) for (int k = 0; k < std::clamp(m.count, 0, 2001); k++) o.points.push_back({ m.points[k].x, m.points[k].y, m.points[k].z }); n.marks.push_back(std::move(o));
    }
    if (!plan::Right(n, &why)) { ml->Log(MOD, "left out: %s", why.c_str()); return 0; }
    sheets[n.id] = std::move(n); world::Again(); return 1;
}

static const PlannerApi API = { PLANNER_API, ApiSection, ApiTell, ApiKinds, ApiMap, ApiPieces, ApiPiece, ApiAdd, ApiRemove, ApiState, ApiBuilt, ApiNote, ApiSetNote, ApiChanges, ApiGround, ApiOption, Warn, ApiNeeds, PriceFrom, ApiCopy, ApiPaste, ApiOpen, ApiShow, ApiHolograms, ApiMove,
    ApiForm, ApiSize, ApiOpenings, ApiBar, ApiShowBar, ApiPick, ApiInHand, ApiBuild, ApiBuilding, ApiAim, build3d::Sketch,
    ApiSites, ApiSetSite, ApiRemoveSite, ApiOpenSite, ApiSiteOpen, ApiFaces, ApiTakeOver, ApiLine, ApiTab, ApiUnder,
    ApiGaps, ApiFlights, ApiLandings, ApiClimb,
    ApiCanStake, ApiStake, ApiStaked, ApiTrench, ApiUnstake, ApiSheet };
extern "C" __declspec(dllexport) const PlannerApi* PlannerGet(int version) { return ml && version >= 1 && version <= PLANNER_API ? &API : nullptr; }
