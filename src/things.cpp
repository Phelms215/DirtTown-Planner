#include "things.h"
#include "game/game.h"
#include "host.h"
#include "plan/carry.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace things {
using plan::Bulk;
struct Real { uintptr_t m; std::string title; Bulk b; };
struct Job { uintptr_t m; Bulk b; double foot; std::string title; bool back; };      // foot: the height it is set down at
struct Was { uintptr_t m; Bulk b; std::string title; };
static bool on = false; static std::vector<Real> all; static unsigned looked = 0, pictures = 0; static uintptr_t held = 0; static int turns = 0; static std::vector<Job> jobs; static std::vector<Was> was;

bool On() { return on; }
void Set(bool now) { if (now && !game::CanMove()) { host::ml->Toast("Moving things does not work on this version of the game"); now = false; } on = now; held = 0; turns = 0; all.clear(); looked = 0; }
bool Let() { const bool had = held != 0; held = 0; turns = 0; return had; }
void Site() { Set(false); jobs.clear(); was.clear(); }
static const Real* Of(uintptr_t m) { for (const Real& r : all) if (r.m == m) return &r; return nullptr; }
static bool Person(const char* n) { return strstr(n, "walker") || strstr(n, "avatar"); }
static void Look() {                                               // all anew a few times a second: asking what each covers takes the game a moment
    if (looked && pictures - looked < 15) return;
    looked = pictures; all.clear(); const uintptr_t own = host::ml->Controlled(host::site); char n[96];
    for (size_t i = 0; i < game::Machines(host::site); i++) {
        const uintptr_t m = game::Machine(host::site, i); double at[3], yaw; float e[4]; if (!m || m == own || !host::ml->MachineName(m, n, sizeof n) || !*n || Person(n)) continue;
        if (!game::Where(host::site, i, at) || !game::Heading(m, &yaw) || !game::Footprint(host::site, i, e)) continue;
        const std::string item = plan::Named(n), title = host::kinds.Title(item); Real r{ m, title.empty() || title == item ? plan::Words(item) : title, {} };
        r.b.at = { at[0], at[1], at[2] }; r.b.yaw = yaw; for (int k = 0; k < 4; k++) r.b.e[k] = e[k]; all.push_back(std::move(r));
    }
}
static double Under(const Bulk& b) { const double g = host::ground(b.at.x, b.at.z); return std::isfinite(g) ? std::max(g, b.at.y - .6) : b.at.y; }      // where its box is drawn from: it may lie on a truck

bool Point(const plan::Ray& eye, double reach, bool click, bool right, int turn, std::vector<std::pair<plan::Edge, unsigned>>* lines, std::string* say, std::string* name) {
    pictures++; Look(); const auto Draw = [&](const Bulk& b, double foot, unsigned color) { for (const plan::Edge& e : plan::Cage(b, foot)) lines->push_back({ e, color }); };
    const Real* r = held ? Of(held) : nullptr; if (held && !r) Let();      // it is gone
    if (!r) {
        if (right) { Set(false); return true; }
        const Real* best = nullptr; double least = reach; for (const Real& o : all) if (const double d = plan::Meets(eye, o.b); d >= 0 && d < reach) {
            const bool on_it = best && plan::Room(o.b) * 3 < plan::Room(best->b) && plan::Into(o.b, best->b, .1), under = best && plan::Room(best->b) * 3 < plan::Room(o.b) && plan::Into(o.b, best->b, .1);      // what lies on a truck, not the truck
            if (on_it || (!under && d < least)) { least = d; best = &o; }
        }
        plan::Hit h; static const plan::Pieces none; if (best && plan::Cast(eye, none, host::kinds, host::ground, reach, nullptr, &h) && h.away < least - 1) best = nullptr;      // a hill is before it
        if (!best) { *say = "Point at something that stands on the map"; return true; }
        *name = best->title; Draw(best->b, Under(best->b), 0xFFFFFF); *say = "Click to take it up"; if (!click) return true;
        for (const Real& o : all) if (&o != best && std::fabs(o.b.at.y - best->b.at.y) < 4 && plan::Into(best->b, o.b, .15) && plan::Room(best->b) * 3 > plan::Room(o.b) && plan::Room(best->b) < plan::Room(o.b) * 30) {      // a pallet comes off a truck, but a truck does not leave with its trailer behind it
            host::ml->Toast((best->title + ": " + o.title + " is on it or hitched to it. Take that off first").c_str()); return true; }
        held = best->m; turns = 0; return true;
    }
    if (right) { Let(); return true; }
    turns += turn; *name = r->title; Draw(r->b, Under(r->b), 0xFFB020); plan::Hit h; static const plan::Pieces none;
    if (!plan::Cast(eye, none, host::kinds, host::ground, reach, nullptr, &h)) { *say = "Point at the ground where it goes"; return true; }
    Bulk to = r->b; to.yaw = std::remainder(r->b.yaw + turns * 0.2617993877991494, 6.283185307179586); to.at = h.at;
    const double foot = plan::Rest(to, host::ground); if (!std::isfinite(foot)) { *say = "That is off the map"; return false; } to.at.y = foot;
    const Real* in = nullptr; for (const Real& o : all) if (o.m != held && std::fabs(o.b.at.y - foot) < 4 && plan::Into(to, o.b, .02)) in = &o;
    Draw(to, foot, in ? 0xFF3020 : 0x40E070); if (in) { *say = in->title + " stands there"; return false; }
    *say = "Click to set it down. R or the wheel turns it, right click leaves it where it was"; if (click) { jobs.push_back({ r->m, to, foot, r->title, false }); Let(); }
    return true;
}
bool Undo() {
    if (was.empty()) return false; const Was w = was.back(); was.pop_back(); const double g = plan::Rest(w.b, host::ground); jobs.push_back({ w.m, w.b, std::isfinite(g) ? std::max(g, w.b.at.y - .5) : w.b.at.y, w.title, true }); Let(); return true;
}
void Tick(uintptr_t site) {
    if (jobs.empty()) return; const std::vector<Job> now = std::move(jobs); jobs.clear();
    for (const Job& j : now) {
        size_t i = 0; const size_t n = game::Machines(site); while (i < n && game::Machine(site, i) != j.m) i++; double at[3], yaw = 0; if (i == n) { host::ml->Toast((j.title + " is gone").c_str()); continue; }
        const bool known = game::Where(site, i, at) && game::Heading(j.m, &yaw);
        if (!game::Put(site, i, j.b.at.x, j.foot + .05, j.b.at.z, (float)j.b.yaw)) { host::ml->Toast((j.title + ": the game does not let it go there").c_str()); continue; }
        host::ml->Log(host::MOD, "%s %s %.1f %.1f", j.title.c_str(), j.back ? "is back at" : "moved to", j.b.at.x, j.b.at.z);
        if (known && !j.back) { Was w{ j.m, j.b, j.title }; w.b.at = { at[0], at[1], at[2] }; w.b.yaw = yaw; was.push_back(w); if (was.size() > 50) was.erase(was.begin()); }
    }
    looked = 0;
}
}
