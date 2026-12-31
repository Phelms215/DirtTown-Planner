// The table sdk/planner.h describes, for other mods
#include "bars.h"
#include "board.h"
#include "build3d.h"
#include "host.h"
#include "plan/raise.h"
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
static int ApiKinds(PlanKind* out, int most) {
    const auto& all = kinds.All(); if (out) for (int i = 0; i < std::min(most, (int)all.size()); i++) {
        const plan::Thing& t = all[(size_t)i]; PlanKind& k = out[i]; k = {}; k.type = t.type.c_str(); k.title = t.title.c_str(); k.about = t.about.c_str(); k.section = t.layer.c_str(); k.shape = (int)t.shape; k.flags = (t.free ? PLAN_FREE : 0) | (t.hidden ? PLAN_HIDDEN : 0) | (t.on_top ? PLAN_ON_TOP : t.spread ? PLAN_SPREAD : 0) | (t.upright ? PLAN_UPRIGHT : 0) | (t.opening ? PLAN_OPENING : 0) | (t.on_wall ? PLAN_ON_WALL : 0) | (t.on_ceiling ? PLAN_ON_CEILING : 0);
        k.w = (float)t.w; k.l = (float)t.l; k.h = (float)t.h; k.step = (float)t.step; k.link = t.link.c_str(); k.model = t.model.c_str(); k.solid = t.solid.c_str();
    }
    return (int)all.size();
}
static const char* ApiMap() { return map.c_str(); }
static int ApiPieces(const char* type, PlanPiece* out, int most) {
    const std::string want = type ? type : ""; int n = 0; for (const auto& [id, p] : pieces.All()) if (p.type.rfind(want, 0) == 0) { if (out && n < most) Fill(p, &out[n]); n++; } return n;
}
static int ApiPiece(uint32_t id, PlanPiece* out) { const plan::Piece* p = pieces.Get(id); if (p && out) Fill(*p, out); return p != nullptr; }
static uint32_t ApiAdd(const PlanPiece* p) {
    if (!p || map.empty() || !Ends(p->type, sizeof p->type) || !Ends(p->section, sizeof p->section) || !Ends(p->drawing, sizeof p->drawing) || !*p->type || p->state < 0 || p->state > 2 || !std::isfinite(p->at[0]) || !std::isfinite(p->at[1]) || !std::isfinite(p->at[2]) || !std::isfinite(p->yaw)) return 0;
    if ((p->ends[0] != 0) != (p->ends[1] != 0) || (p->ends[0] && p->ends[0] == p->ends[1])) return 0;
    const plan::Thing* t = kinds.Find(p->type); if (!t && strcmp(p->type, plan::POINT)) return 0;
    plan::Piece q; q.type = p->type; q.layer = *p->section ? p->section : t ? t->layer : ""; q.plan = *p->drawing ? p->drawing : drawing; q.state = (plan::State)p->state; std::copy(p->at, p->at + 3, q.at); q.yaw = p->yaw; if (q.layer.empty()) return 0;
    if (p->ends[0]) { for (uint32_t e : p->ends) if (const plan::Piece* o = pieces.Get(e); !o || !o->ends.empty()) return 0; q.ends = { p->ends[0], p->ends[1] }; }
    return pieces.Add(q);
}
static int ApiRemove(uint32_t id) { return pieces.Remove(id); }
static int ApiMove(uint32_t id, double x, double y, double z, float yaw) {
    const plan::Piece* p = pieces.Get(id); if (!p || !p->ends.empty() || !std::isfinite(x + z + yaw) || std::isinf(y)) return 0;
    if (std::isnan(y)) y = ground(x, z);
    if (!std::isfinite(y)) return 0;
    if (p->at[0] == x && p->at[1] == y && p->at[2] == z && p->yaw == yaw) return 1;
    plan::Piece* q = pieces.Edit(id); q->at[0] = x; q->at[1] = y; q->at[2] = z; q->yaw = yaw; return 1;
}
static int ApiState(uint32_t id, int state) { return state >= 0 && state <= 2 && pieces.Turn(id, (plan::State)state); }
static int ApiBuilt(const char* type, double x, double z, double within) {
    uint32_t best = 0; for (const auto& [id, p] : pieces.All()) if (type && p.type == type && p.state == plan::State::planned) {
        double px = p.at[0], pz = p.at[2]; if (p.ends.size() == 2) { const plan::Piece *a = pieces.Get(p.ends[0]), *b = pieces.Get(p.ends[1]); if (!a || !b) continue; px = (a->at[0] + b->at[0]) / 2; pz = (a->at[2] + b->at[2]) / 2; }
        if (const double d = std::hypot(px - x, pz - z); d <= within) { within = d; best = id; }
    }
    if (best) pieces.Turn(best, plan::State::built); return (int)best;
}
static int ApiNote(uint32_t id, const char* key, char* out, int n) { const plan::Piece* p = pieces.Get(id); return Put(p && key ? p->more.Text(key) : "", out, n); }
static void ApiSetNote(uint32_t id, const char* key, const char* text) {
    if (!key || !*key || !strcmp(key, "was") || !strcmp(key, "over") || strpbrk(key, " =\"\n[]#")) return;      // these two are Planner's own
    if (plan::Piece* p = pieces.Edit(id)) { if (text && *text) p->more.Set(key, text); else p->more.Drop(key); }
}
static unsigned ApiChanges() { return pieces.Changes(); }
static int ApiNeeds(const char* of, PlanNeed* out, int most) { const auto v = Materials(of ? of : ""); if (out) for (int i = 0; i < std::min(most, (int)v.size()); i++) { out[i] = {}; Put(v[(size_t)i].item, out[i].item, sizeof out[i].item); out[i].amount = v[(size_t)i].amount; } return (int)v.size(); }
static int ApiCopy(const uint32_t* ids, int n, double x, double z, char* out, int room) { if (!ids || n <= 0) return 0; const std::string s = plan::Print(Pen(), { ids, ids + n }, x, z); if (out && (int)s.size() >= room) return 0; Put(s, out, room); return (int)s.size(); }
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
    const plan::Size s = plan::Extent(*t, q); o[0] = s.w; o[1] = s.l; o[2] = s.h; if (t->shape != plan::Shape::thing) if (const plan::Piece *a = pieces.Get(p->ends[0]), *b = pieces.Get(p->ends[1]); a && b) o[1] = std::hypot(b->at[0] - a->at[0], b->at[2] - a->at[2]); return 1;
}
static int ApiOpenings(uint32_t line, PlanPiece* out, int most) { const plan::Piece* p = pieces.Get(line); plan::Wall w; if (!p || !plan::Stands(*p, pieces, kinds, &w)) return 0; int n = 0; for (const plan::Hole& h : plan::Holes(w, pieces, kinds)) if (const plan::Piece* o = pieces.Get(h.id)) { if (out && n < most) Fill(*o, &out[n]); n++; } return n; }
static int ApiBar(const PlanBar* b) { std::string why; if (!b) return 0; if (bars::Tell(*b, &why)) return 1; ml->Log(MOD, "left out: %s", why.c_str()); return 0; }
static void ApiShowBar(const char* id, int on) { if (bars::Bar* b = id ? bars::Find(id) : nullptr) b->shown = on != 0; }
static void ApiPick(const char* id, int slot) { if (bars::Bar* b = id ? bars::Find(id) : nullptr) bars::Take(*b, slot); }
static int ApiInHand(const char* id) { const bars::Bar* b = id ? bars::Find(id) : nullptr; return !b || (!b->shown && !(build3d::IsOpen() && &bars::Up() == b)) ? -1 : b->hand; }
static void ApiBuild(int on) { build3d::Show(on != 0); }
static int ApiBuilding() { return build3d::IsOpen(); }
static int ApiAim(PlanAim* out) { return build3d::Aim(out); }

static const PlannerApi API = { PLANNER_API, ApiSection, ApiTell, ApiKinds, ApiMap, ApiPieces, ApiPiece, ApiAdd, ApiRemove, ApiState, ApiBuilt, ApiNote, ApiSetNote, ApiChanges, ApiGround, ApiOption, Warn, ApiNeeds, PriceFrom, ApiCopy, ApiPaste, ApiOpen, ApiShow, ApiHolograms, ApiMove,
    ApiForm, ApiSize, ApiOpenings, ApiBar, ApiShowBar, ApiPick, ApiInHand, ApiBuild, ApiBuilding, ApiAim, build3d::Sketch };
extern "C" __declspec(dllexport) const PlannerApi* PlannerGet(int version) { return ml && version >= 1 && version <= PLANNER_API ? &API : nullptr; }
