#include "game.h"
#include "trees.h"
#include <cmath>
#include <cstddef>
#include <malloc.h>

namespace game {
struct Text { const char* p; uint64_t n; char buf[16]; };          // the game's std::string
static const MLApi* ml; static const char* mod; static const GameBuild* B;
static void (*orig_frame)(uintptr_t); static void* (*orig_frame_gives)(void*, uintptr_t); static void (*draw_cb)(uintptr_t);
template <class F> static F Fn(const Routine& r) { return reinterpret_cast<F>(ml->game + r.rva); }

// ---- the camera. The game works it out for each picture, and the next thing it does is a call we listen to. There we put ours in its place,
// for that picture only, so there is nothing to put back
struct View { double at[4]; float yaw, pitch, fov; };
static int (*orig_after)(uintptr_t); static uintptr_t fly_site; static Eye fly;
static int After(uintptr_t site) {
    __try { if (fly_site && site == fly_site) { View& v = At<View>(site + B->camera); v.at[0] = fly.at[0]; v.at[1] = fly.at[1]; v.at[2] = v.at[3] = fly.at[2]; v.yaw = fly.yaw; v.pitch = fly.pitch; v.fov = fly.fov; } }
    __except (EXCEPTION_EXECUTE_HANDLER) { fly_site = 0; }
    return orig_after(site);
}
bool CanFly() { return orig_after != nullptr; }
void Fly(uintptr_t site, const Eye* eye) { if (eye) fly = *eye; fly_site = eye && orig_after ? site : 0; }
bool Camera(uintptr_t site, Eye* out) {
    if (!B) return false;
    __try { const View& v = At<View>(site + B->camera); *out = { { v.at[0], v.at[1], v.at[2] }, v.yaw, v.pitch, v.fov }; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    return std::isfinite(out->at[0] + out->at[1] + out->at[2] + out->yaw + out->pitch) && out->fov > 5 && out->fov < 170;
}

// ---- trees out of sight. For each picture the game goes through its list of trees and picks those in view. For that one call the list is empty, as on
// a map without any, and right after it is as it was. Nothing in the list or in the trees themselves is written to, so the game's world and its saves know nothing of it
static void (*orig_pick)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t); static uintptr_t bare_site; static int bare;
static uintptr_t Rails(uintptr_t list, uint64_t of, uint64_t all) {
    static uint8_t* copy = nullptr; static uint64_t room = 0;
    if (room < all) { _aligned_free(copy); copy = (uint8_t*)_aligned_malloc((size_t)(all * trees::ONE), 32); room = copy ? all : 0; if (!copy) return list; }
    trees::Copy(copy, (const uint8_t*)list, of, all); return (uintptr_t)copy;
}
static void Pick(uintptr_t view, uintptr_t site, uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d) {
    if (bare <= 0 || !site || site != bare_site) { orig_pick(view, site, a, b, c, d); return; }
    bare--; uintptr_t& list = At<uintptr_t>(site + B->grown); uint64_t& count = At<uint64_t>(site + B->grown + 8); const uintptr_t was = list; const uint64_t had = count, of = At<uint64_t>(site + B->trees);
    const trees::Way how = trees::How(was != 0, of, had); if (how == trees::EMPTY) count = 0; else if (how == trees::COPY) list = Rails(was, of, had);
    __try { orig_pick(view, site, a, b, c, d); } __finally { list = was; count = had; }
}
bool CanHideTrees() { return orig_pick != nullptr; }
void HideTrees(uintptr_t site) { bare_site = site; bare = site && orig_pick ? 4 : 0; }

// ---- the game's belt and meters out of sight. The game has a switch for them among the player's settings, and reads it once for each picture. That one question
// gets a copy with the switch off. The settings themselves are not touched, so nothing of it can end up in the player's file
static uintptr_t (*orig_settings)(); static int plain; static uint8_t answer[0x60];
static uintptr_t Settings() {
    const uintptr_t s = orig_settings(); if (plain <= 0 || !s) return s;
    plain--; memcpy(answer, (const void*)s, sizeof answer); answer[B->hud] = 0; return (uintptr_t)answer;
}
bool CanHideHud() { return orig_settings != nullptr; }
void HideHud(bool on) { plain = on && orig_settings ? 4 : 0; }

static void Drawn(uintptr_t site) {
    __try { if (draw_cb) draw_cb(site); }
    __except (EXCEPTION_EXECUTE_HANDLER) { draw_cb = nullptr; ml->Log(mod, "drawing the holograms failed. They are off until the game is started again"); }
}
static void Frame(uintptr_t site) { orig_frame(site); Drawn(site); }
static void* FrameGives(void* out, uintptr_t site) { void* const given = orig_frame_gives(out, site); Drawn(site); return given; }
bool Init(const MLApi* api, const char* name, void (*on_draw)(uintptr_t)) {
    ml = api; mod = name; draw_cb = on_draw; B = FindBuild(ml->game_id);
    if (!B) { ml->Log(mod, "off: it does not know this version of the game (%s) yet", ml->game_id); return false; }
    const struct { const char* what; const Routine& r; } all[] = { { "load model", B->load_model }, { "alloc", B->alloc }, { "release", B->release }, { "ground", B->ground }, { "ground cell", B->cell }, { "frame", B->frame_fn } };
    for (const auto& a : all) if (!Matches(ml->game, a.r)) { ml->Log(mod, "off: the game's %s routine is not what was expected", a.what); B = nullptr; return false; }
    if (!(B->frame_gives ? ml->HookCall(mod, B->frame.site, B->frame.target, (void*)&FrameGives, (void**)&orig_frame_gives) : ml->HookCall(mod, B->frame.site, B->frame.target, (void*)&Frame, (void**)&orig_frame))) { ml->Log(mod, "off: the drawing call could not be hooked"); B = nullptr; return false; }
    if (!Matches(ml->game, B->after_fn) || !ml->HookCall(mod, B->after_camera.site, B->after_camera.target, (void*)&After, (void**)&orig_after)) { orig_after = nullptr; ml->Log(mod, "building in 3D is off: the camera was not found. The board works"); }
    if (!Matches(ml->game, B->pick_fn) || !ml->HookCall(mod, B->pick.site, B->pick.target, (void*)&Pick, (void**)&orig_pick)) { orig_pick = nullptr; ml->Log(mod, "trees cannot be hidden: the routine that picks them was not what was expected"); }
    if (B->hud >= (int)sizeof answer || !Matches(ml->game, B->settings_fn) || !ml->HookCall(mod, B->settings.site, B->settings.target, (void*)&Settings, (void**)&orig_settings)) { orig_settings = nullptr; ml->Log(mod, "the game's own belt stays on the screen while building in 3D: its switch was not found"); }
    return true;
}

static bool Read(uintptr_t at, char* out, size_t n) {
    const Text& t = At<Text>(at); *out = 0; if (!t.p || !t.n || t.n >= n) return false;
    memcpy(out, t.p, (size_t)t.n); out[t.n] = 0; return true;
}
static bool ReadPath(uintptr_t at, char* out, size_t n) {
    if (!B->plain) return Read(at, out, n);
    const char* p = At<const char*>(at); *out = 0; const size_t many = p ? strnlen(p, n) : 0; if (!many || many >= n) return false;
    memcpy(out, p, many + 1); return true;
}
static bool ReadFiles(uintptr_t site, char* file, char* save, char* title, size_t n) {
    __try { Read(site + B->site_name, title, n); ReadPath(site + B->site_save, save, n); return ReadPath(site + B->site_file, file, n) && !strstr(file, "/data/ui/"); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool SiteFiles(uintptr_t site, std::string* file, std::string* save, std::string* title) {
    char f[1024] = "", s[1024] = "", t[1024] = ""; if (!B || !site || !ReadFiles(site, f, s, t, sizeof f)) return false;
    *file = f; *save = s; *title = t; return true;
}
bool Look(uintptr_t site, float* yaw) {
    if (!B) return false;
    __try {
        const uintptr_t w = ml->Controlled(site); char name[64] = ""; if (!w || !ml->MachineName(w, name, sizeof name) || strncmp(name, "walker", 6)) return false;
        *yaw = At<float>(w + B->look_yaw); return std::isfinite(*yaw);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

// ---- the ground. A cell is 32 bytes: a base height, the materials of its four layers as bytes at +0xC, their thicknesses at
// +0x10. Five bits of the byte are the material, the game masks them so. The 16 bits at +0xA are how wet it is: all of them set is under water
struct Grid { uint32_t w, h; float cell; int32_t ox, oz; };
static bool ReadGrid(uintptr_t site, Grid* g) {
    const uintptr_t at = site + B->grid; *g = { At<uint32_t>(at + 0x9C), At<uint32_t>(at + 0xA0), At<float>(at + 0xAC), At<int32_t>(at + 0xBC), At<int32_t>(at + 0xC0) };
    return g->w && g->h && g->w <= 16384 && g->h <= 16384 && g->cell > .01f && g->cell < 100;
}
static bool CellAt(const Grid& g, double x, double z, uint32_t* n) {
    const double ix = std::floor(x / g.cell) - g.ox, iz = std::floor(z / g.cell) - g.oz; if (!(ix >= 0 && iz >= 0 && ix < g.w && iz < g.h)) return false;
    *n = (uint32_t)iz * g.w + (uint32_t)ix; return true;
}
bool Edges(uintptr_t site, double least[2], double most[2]) {
    if (!B) return false;
    __try { Grid g; if (!ReadGrid(site, &g)) return false; least[0] = g.ox * (double)g.cell; least[1] = g.oz * (double)g.cell; most[0] = least[0] + g.w * (double)g.cell; most[1] = least[1] + g.h * (double)g.cell; return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool Surface(uintptr_t site, double x, double z, Top* out) {
    if (!B) return false;
    __try {
        Grid g; uint32_t n; if (!ReadGrid(site, &g) || !CellAt(g, x, z, &n)) return false;
        const uint8_t* p = Fn<const uint8_t* (*)(uintptr_t, uint32_t)>(B->cell)(site + B->grid, n); if (!p) return false;
        float t; uint16_t wet; memcpy(&out->height, p, 4); memcpy(&wet, p + 0xA, 2); out->material = -1; out->water = wet == 0xFFFF;
        for (int i = 0; i < 4; i++) { memcpy(&t, p + 0x10 + 4 * i, 4); if (t > 0) { out->height += t; out->material = p[0xC + i] & 31; } }
        return out->material >= 0 && std::isfinite(out->height);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
float Ground(uintptr_t site, double x, double z) {                 // the game answers beyond the edge as well, but there is nothing there to stand on
    if (!B) return NAN;
    __try { Grid g; uint32_t n; if (!ReadGrid(site, &g) || !CellAt(g, x, z, &n)) return NAN; return Fn<float (*)(uintptr_t, float, float)>(B->ground)(site, (float)x, (float)z); } __except (EXCEPTION_EXECUTE_HANDLER) { return NAN; }
}
constexpr size_t MATERIAL = 0x178;
int Material(uintptr_t site, const char* name) {
    if (!B) return -1;
    __try {
        const uintptr_t list = At<uintptr_t>(site + B->materials); const uint64_t n = At<uint64_t>(site + B->materials + 8);
        for (uint64_t i = 0; i < n && i < 256; i++) { const Text& t = At<Text>(list + i * MATERIAL); if (t.n == strlen(name) && !memcmp(t.p, name, t.n)) return (int)i; }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return -1;
}

// ---- machines, for the map
size_t Machines(uintptr_t site) { if (!B) return 0; __try { const uint64_t n = At<uint64_t>(site + B->machines + 8); return n < 100000 ? (size_t)n : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
bool Where(uintptr_t site, size_t i, double xyz[3]) {
    if (i >= Machines(site)) return false;
    alignas(32) double c[4] = {};                                  // the getter writes four
    __try { const uintptr_t m = At<uintptr_t>(At<uintptr_t>(site + B->machines) + i * 8); if (!m) return false; (*(void* (***)(double*, uintptr_t))m)[B->pos_slot](c, m); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    memcpy(xyz, c, 3 * sizeof(double)); return std::isfinite(c[0]) && std::isfinite(c[1]) && std::isfinite(c[2]);
}

uintptr_t Machine(uintptr_t site, size_t i) { if (i >= Machines(site)) return 0; __try { return At<uintptr_t>(At<uintptr_t>(site + B->machines) + i * 8); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; } }
bool CanMove() { static int can = -1; if (can < 0 && B) { can = Matches(ml->game, B->foot) && Matches(ml->game, B->free_sized) && Matches(ml->game, B->place_at); if (!can) ml->Log(mod, "things cannot be moved: the game's routines for it are not what was expected"); } return can > 0; }
bool Heading(uintptr_t m, double* yaw) {
    alignas(64) float f[32] = {}; if (!B || !m) return false;
    __try { (*(void* (***)(float*, uintptr_t))m)[B->axes_slot](f, m); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    for (int k = 0; k < 3; k++) { const float l = f[k * 4] * f[k * 4] + f[k * 4 + 1] * f[k * 4 + 1] + f[k * 4 + 2] * f[k * 4 + 2]; if (!(l > .95f && l < 1.05f)) return false; }
    *yaw = std::atan2(f[8], f[10]); return true;
}
struct Covers { float e[4]; uint64_t pad; uintptr_t from, to, end; };
static bool FootBody(uintptr_t site, size_t i, float e[4]) {
    Covers f{}; const bool ok = Fn<bool (*)(uintptr_t, uint64_t, uint64_t, void*)>(B->foot)(site, i, 0, &f); if (f.from) Fn<void (*)(uintptr_t, uint64_t)>(B->free_sized)(f.from, f.end - f.from); memcpy(e, f.e, sizeof f.e); return ok;
}
bool Footprint(uintptr_t site, size_t i, float e[4]) {
    if (!CanMove() || !Machine(site, i)) return false; __try { if (!FootBody(site, i, e)) return false; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    for (int k = 0; k < 4; k += 2) if (e[k] > e[k + 1]) { const float t = e[k]; e[k] = e[k + 1]; e[k + 1] = t; }
    return std::isfinite(e[0] + e[1] + e[2] + e[3]) && e[1] - e[0] < 100 && e[3] - e[2] < 100;
}
bool Put(uintptr_t site, size_t i, double x, double y, double z, float yaw) {
    if (!CanMove() || !Machine(site, i) || !std::isfinite(x + y + z + yaw)) return false; alignas(32) const double p[4] = { x, y, z, z };
    __try { Fn<void (*)(uintptr_t, uint64_t, const double*, float, void*)>(B->place_at)(site, (uint64_t)i, p, yaw, nullptr); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

// ---- models
static int LoadBody(uintptr_t site, const char* path) { Text t{ path, strlen(path), {} }; return Fn<int (*)(uintptr_t, const Text*)>(B->load_model)(site, &t); }
int LoadModel(uintptr_t site, const char* path) { if (!B) return -1; __try { return LoadBody(site, path); } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; } }

// One entry of the picture's list of things to draw, as the game fills it for its own rock drill
#pragma pack(push, 1)
struct Item {
    Pose at;
    float tint[3]; int32_t three; uint64_t z0; uint16_t model, range; uint8_t material, z1[3];
    uint8_t z2[26]; uint8_t ff, z3[5];
    float up[2]; uint8_t own, z4[3]; float one2; uint8_t z5[8]; float through; uint8_t z7[0x24];
    float axis[8]; uint8_t z6[0x20];
};
#pragma pack(pop)
static_assert(sizeof(Item) == 0x120 && offsetof(Item, model) == 0x78 && offsetof(Item, ff) == 0x9A && offsetof(Item, up) == 0xA0 && offsetof(Item, axis) == 0xE0 && offsetof(Item, through) == 0xB8);
struct Range { int32_t part; uint8_t material, rest[0x27]; };
static_assert(sizeof(Range) == 0x2C);

static uintptr_t ModelAt(uintptr_t site, int i) {                  // they sit two to a block in a std::deque
    const uintptr_t d = site + B->models; const int64_t n = int64_t(At<uintptr_t>(d) - At<uintptr_t>(d + 8)) / B->model_size + i;
    return At<uintptr_t>(At<uintptr_t>(d + 0x18) + (n >> 1) * 8) + (n & 1) * B->model_size;
}
static void Append(uintptr_t site, const Item& it) {
    uintptr_t& list = At<uintptr_t>(site + B->items); uint64_t &count = At<uint64_t>(site + B->items + 8), &room = At<uint64_t>(site + B->items + 16);
    if (count == room) {
        const uint64_t more = room ? room * 2 : 64; const uintptr_t to = Fn<uintptr_t (*)(size_t, size_t)>(B->alloc)(more * sizeof(Item), 32); if (!to) return;
        if (count) memcpy((void*)to, (void*)list, count * sizeof(Item));
        Fn<void (*)(uintptr_t, size_t)>(B->release)(list, 32); list = to; room = more;
    }
    memcpy((void*)(list + count * sizeof(Item)), &it, sizeof it); count++;
}
// glow: times its colour, so it shines, in the shade as well. through: the game leaves out that share of its dots, as it does for what stands before the camera
void Draw(uintptr_t site, int model, const Pose& at, float glow, float through) {
    if (!B || model < 0) return;
    const uintptr_t m = ModelAt(site, model), ranges = At<uintptr_t>(m + 0x18); const uint64_t n = At<uint64_t>(m + 0x20);
    for (uint64_t i = 0; i < n && i < 64; i++) {
        Item it{}; it.at = at; it.tint[0] = it.tint[1] = it.tint[2] = glow; it.through = through; it.one2 = it.up[1] = it.axis[2] = 1; it.three = 3; it.ff = 0xFF; it.own = 1;
        it.model = (uint16_t)model; it.range = (uint16_t)i; it.material = At<Range>(ranges + i * sizeof(Range)).material;
        Append(site, it);
    }
}
}
