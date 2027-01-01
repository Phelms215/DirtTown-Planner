// Stands in for src/host.cpp: gives src/own, and a made-up mod, the SDK over a plan without the game. The same calls, the same answers.
#pragma once
#include "../sdk/planner.h"
#include "../src/own/own.h"
#include "../src/plan/edit.h"
#include "../src/plan/file.h"
#include "../src/plan/raise.h"
#include <cmath>
#include <cstring>
#include <set>

namespace mod {
using namespace plan;

#ifdef OVER_HOST
inline Pieces& all = host::pieces; inline Catalog& kinds = host::kinds;      // see table.h
#else
inline Pieces all; inline Catalog kinds;
#endif
inline Ground ground = [](double, double) { return 0.; }; inline std::vector<Warning> warned; inline const Piece* asking = nullptr;
inline PlanPiece Out(const Piece& p) { PlanPiece o{}; o.id = p.id; snprintf(o.type, sizeof o.type, "%s", p.type.c_str()); snprintf(o.section, sizeof o.section, "%s", p.layer.c_str()); o.state = (int)p.state; std::copy(p.at, p.at + 3, o.at); o.yaw = p.yaw; if (p.ends.size() == 2) { o.ends[0] = p.ends[0]; o.ends[1] = p.ends[1]; } return o; }
inline int Section(const PlanSection* s) { return kinds.Tell(Layer{ s->id, s->title, s->color, s->check ? std::function<void()>(s->check) : nullptr }, nullptr); }
inline int Tell(const PlanKind* k) {
    auto t = [](const char* s) { return std::string(s ? s : ""); }; Thing o; o.type = t(k->type); o.title = t(k->title); o.about = t(k->about); o.layer = t(k->section); o.link = t(k->link); o.shape = (Shape)k->shape; o.free = k->flags & PLAN_FREE; o.spread = k->flags & (PLAN_SPREAD | PLAN_ON_TOP); o.on_top = k->flags & PLAN_ON_TOP; o.upright = k->flags & PLAN_UPRIGHT; o.opening = k->flags & PLAN_OPENING; o.on_wall = k->flags & PLAN_ON_WALL; o.on_ceiling = k->flags & PLAN_ON_CEILING; o.cover = k->flags & PLAN_ON_SIDE; o.run = k->flags & PLAN_RUN; o.w = k->w; o.l = k->l; o.h = k->h; o.step = k->step;
    for (int i = 0; i < k->option_count; i++) { const PlanOption& a = k->options[i]; o.options.push_back({ a.key, a.title, a.unit, a.least, a.most, a.step, a.usual }); }
    if (k->join) o.join = [f = k->join, type = o.type](const Piece* a, const Piece& b, std::string* w) { PlanPiece x{}, y = Out(b); if (a) x = Out(*a); char s[128] = ""; const int ok = f(type.c_str(), a ? &x : nullptr, &y, s, sizeof s); if (!ok && w) *w = s; return ok != 0; };
    if (k->route) o.route = [f = k->route](const Piece& p, const std::vector<Point>& c, std::string* w) { asking = &p; std::vector<PlanPoint> in, out(4096); for (const Point& q : c) in.push_back({ q.x, q.y, q.z }); const PlanPiece q = Out(p); char s[160] = ""; const int n = f(&q, in.data(), (int)in.size(), out.data(), 4096, s, sizeof s); if (w) *w = s; asking = nullptr; std::vector<Point> v; for (int i = 0; i < n; i++) v.push_back({ out[i].x, out[i].y, out[i].z }); return v; };
    if (k->settle) o.settle = [f = k->settle](const Piece& p, std::vector<Node>& n, const std::vector<std::pair<int, int>>& links) { std::vector<PlanNode> v; std::vector<int> l; for (const Node& a : n) v.push_back({ a.x, a.y, a.z, a.rose, a.fixed }); for (auto [a, b] : links) { l.push_back(a); l.push_back(b); } const PlanPiece q = Out(p); if (!f(&q, v.data(), (int)v.size(), l.data(), (int)links.size())) return false; for (size_t i = 0; i < v.size(); i++) n[i].y = v[i].y; return true; };
    if (k->place) o.place = [f = k->place](Piece* p, std::string* w) { asking = p; PlanPiece q = Out(*p); char s[128] = ""; const int ok = f(&q, s, sizeof s); asking = nullptr; if (!ok) { if (w) *w = s; return false; } std::copy(q.at, q.at + 3, p->at); p->yaw = q.yaw; return true; };
    if (k->facts) o.facts = [f = k->facts](const Piece& p) { asking = &p; PlanFact n[12] = {}; const PlanPiece q = Out(p); const int c = f(&q, n, 12); asking = nullptr; std::vector<Fact> v; for (int i = 0; i < c; i++) v.push_back({ n[i].title, n[i].text }); return v; };
    if (k->needs) o.asks = [f = k->needs](const Piece& p) { PlanNeed n[32] = {}; const PlanPiece q = Out(p); const int c = f(&q, n, 32); std::vector<Need> v; for (int i = 0; i < c; i++) v.push_back({ n[i].item, n[i].amount }); return v; };
    return kinds.Tell(o, nullptr);
}
inline int Kinds(PlanKind* out, int most) { const auto& v = kinds.All(); for (int i = 0; out && i < std::min(most, (int)v.size()); i++) { out[i] = {}; out[i].type = v[(size_t)i].type.c_str(); out[i].title = v[(size_t)i].title.c_str(); out[i].h = (float)v[(size_t)i].h; } return (int)v.size(); }
inline int List(const char* t, PlanPiece* out, int most) { int n = 0; for (const auto& [id, p] : all.All()) if (!p.type.rfind(t, 0)) { if (out && n < most) out[n] = Out(p); n++; } return n; }
inline int One(uint32_t id, PlanPiece* out) { const Piece* p = all.Get(id); if (p) *out = Out(*p); return p != nullptr; }
inline double High(double x, double z) { return ground(x, z); }
inline double Option(const PlanPiece* p, const char* key) { const Thing* t = kinds.Find(p->type); const Piece* q = asking && asking->id == p->id ? asking : all.Get(p->id); return t ? Set(*t, q ? *q : Piece{}, key) : 0; }
inline int Form(const PlanForm* f) {
    const Thing* t = kinds.Find(f->type); if (!t) return 0;
    Thing o = *t; o.color = f->color; if (f->faces) o.faces = [fn = f->faces](const Piece& p) { asking = &p; static PlanFace v[256]; const PlanPiece q = Out(p); const int n = fn(&q, v, 256); asking = nullptr; std::vector<Face> r; for (int i = 0; i < n; i++) { Face a; for (int k = 0; k < 4; k++) { a.p[k][0] = v[i].p[k].x; a.p[k][1] = v[i].p[k].y; a.p[k][2] = v[i].p[k].z; } r.push_back(a); } return r; };
    return kinds.Tell(o, nullptr);
}
inline int Climb_(const PlanClimb* c) {
    const Thing* t = kinds.Find(c->type); if (!t || !c->flights) return 0; Thing o = *t; o.climb = [up = c->flights, flat = c->landings](const Piece& p) {
        const Piece* was = asking; asking = &p; PlanFlight f[16]; PlanLanding l[16]; const PlanPiece q = Out(p); const int n = up(&q, f, 16), m = flat ? flat(&q, l, 16) : 0; asking = was; Climb r;
        for (int i = 0; i < n; i++) r.flights.push_back({ { f[i].at[0], f[i].at[1], f[i].at[2] }, f[i].yaw, f[i].wide, f[i].run, f[i].rise, f[i].steps }); for (int i = 0; i < m; i++) r.landings.push_back({ { l[i].at[0], l[i].at[1], l[i].at[2] }, l[i].yaw, l[i].wide, l[i].lng }); return r; };
    return kinds.Tell(o, nullptr);
}
inline int Gaps_(uint32_t id, PlanGap* out, int most) { const Piece* p = all.Get(id); if (!p) return 0; const std::vector<Gap> v = Gaps(*p, all, kinds); for (int i = 0; out && i < std::min(most, (int)v.size()); i++) out[i] = { { v[(size_t)i].x, v[(size_t)i].z }, v[(size_t)i].w, v[(size_t)i].l, v[(size_t)i].cause }; return (int)v.size(); }
inline int Line_(uint32_t id, double* a, double* b) { const Piece* p = all.Get(id); Wall w; V3 u, v; if (!p || !Stands(*p, all, kinds, &w) || !Reaching(w, all, kinds, &u, &v)) return 0; a[0] = u.x; a[1] = u.y; a[2] = u.z; b[0] = v.x; b[1] = v.y; b[2] = v.z; return 1; }
inline int Size(const PlanPiece* p, double* o) { const Thing* t = kinds.Find(p->type); if (!t) return 0; const Piece* q = asking && asking->id == p->id ? asking : all.Get(p->id); const plan::Size s = Extent(*t, q ? *q : Piece{}); o[0] = s.w; o[1] = s.l; o[2] = s.h; if (q && t->shape != Shape::thing) o[1] = Long(*t, *q, all); return 1; }
inline int Openings(uint32_t id, PlanPiece* out, int most) { const Piece* p = all.Get(id); Wall w; if (!p || !Stands(*p, all, kinds, &w)) return 0; int n = 0; for (const Hole& h : Holes(w, all, kinds)) { if (out && n < most) out[n] = Out(*all.Get(h.id)); n++; } return n; }
inline void Warn(uint32_t id, const char* text) { const Piece* p = all.Get(id); if (p) warned.push_back({ text, p->at[0], p->at[2] }); }
inline int Faces_(uint32_t id, PlanFace* out, int most) { const Piece* p = all.Get(id); if (!p) return 0; const Solid s = Shape3(*p, all, kinds); for (int i = 0; out && i < std::min(most, (int)s.faces.size()); i++) for (int k = 0; k < 4; k++) { const auto& q = s.faces[(size_t)i].p[k]; out[i].p[k] = { q[0], q[1], q[2] }; } return (int)s.faces.size(); }
inline int Under_(const char* type, const char* paths) { std::vector<std::string> v; std::string s; for (const char* c = paths;; c++) if (*c == ',' || !*c) { if (!s.empty()) v.push_back(s); s.clear(); if (!*c) break; } else if (*c != ' ') s += *c; return kinds.Under(type, v, nullptr); }
inline PlannerApi api{};
inline bool Start(const PlannerApi* table = &api) { api.version = PLANNER_API; api.Section = Section; api.Tell = Tell; api.Kinds = Kinds; api.Pieces = List; api.Piece = One; api.Ground = High; api.Option = Option; api.Warn = Warn; api.Form = Form; api.Size = Size; api.Openings = Openings; api.Faces = Faces_; api.Tab = [](const char* p, const char* t, int o) { return (int)kinds.Tell(Tab{ p, t, (double)o }, nullptr); }; api.Under = Under_; api.Climb = Climb_; api.Gaps = Gaps_; api.Line = Line_; std::string t; const bool ok = ReadFile("mod/planner.planner.toml", &t) && kinds.Read(t, "planner", nullptr); own::Start(table); return ok; }
inline Pen Hand(Table set = {}) { return { all, kinds, ground, "", set }; }
inline Piece Draft(const char* type, Table set = {}) { Piece p; p.type = type; p.layer = kinds.Find(type)->layer; p.more = set; return p; }
inline Course Along(const char* type, std::vector<Dot> way, Table set = {}) { return Way(*kinds.Find(type), Draft(type, set), way, all, kinds, ground, 1); }
inline int Draw(const char* type, std::vector<Dot> way, Table set = {}) { Pen p = Hand(set); return Lay(p, *kinds.Find(type), Along(type, way, set)); }
inline const std::vector<Warning>& Look() { warned = Check(kinds, all); for (const Layer& l : std::vector<Layer>(kinds.Layers())) if (l.check) l.check(); return warned; }
inline double Sum(const std::string& item) { double n = 0; for (const auto& [id, p] : all.All()) for (const Need& u : kinds.Needs(p, all)) if (u.item == item) n += u.amount; return n; }
}
