// The build mode and its menu as they are in the game, over a plan without the game: a made-up mouse and keyboard work them, and what is on the screen goes into a picture.
// The world behind it is drawn plainly here: it only shows where things are. How they look in the game is another matter
#include "windows.h"
#include "../../third_party/modloader/paper.h"
#include "../../src/board.h"
#include "../../src/build3d.h"
#include "../../src/controls.h"
#include "../../src/escape.h"
#include "../../src/game/game.h"
#include "../../src/host.h"
#include "../../src/menu.h"
#include "../../src/plan/raise.h"
#include "../../src/plan/sweep.h"
#include "../../src/plan/tabs.h"
#include "../../src/world.h"
#include "../check.h"
#include "../mod.h"
#include "../../src/things.h"
#include "../../src/stakes.h"
#include <algorithm>
#include <functional>
#include <utility>

static ImFont* fonts[5]; static std::string toast; static game::Eye eye; static plan::Pieces ghost; static bool fine = true; static uint32_t marked = 0; static std::vector<std::pair<plan::Edge, unsigned>> lines; static int number = -1; static bool pressed = false; static plan::Seen seen;
static void Said(const char*, const char* f, ...) { printf("  log: %s\n", f); }
static const char* Named(uintptr_t m);
static MLApi Api() {
    MLApi a{}; a.Log = Said; a.Toast = [](const char* s) { toast = s; }; a.FreeMouse = [](const char*, int) {}; a.Setting = [](const char*, const char*, char*, int) { return 0; };
    a.KeyName = [](const char*, const char* k, char* o, int n) { snprintf(o, (size_t)n, "%s", !strcmp(k, "open") ? "F6" : !strcmp(k, "controls") ? "F1" : "Ctrl + F6"); return 1; };
    a.ImGui = [](MLImGui* g) { *g = {}; g->context = ImGui::GetCurrentContext(); g->scale = 1; g->alloc = [](size_t n, void*) { return malloc(n); }; g->free = [](void* p, void*) { free(p); }; g->font_black = fonts[0]; g->font_bold = fonts[1]; g->font_regular = fonts[2]; g->font_mono = fonts[3]; g->font_mono_bold = fonts[4]; return 1; }; a.Controlled = [](uintptr_t) -> uintptr_t { return 100; }; a.MachineName = [](uintptr_t m, char* o, int n) { snprintf(o, (size_t)n, "%s", Named(m)); return 1; }; a.Log = Said; return a;
}
static const MLApi table = Api();
namespace host {
const char* const MOD = "planner"; const MLApi* ml = &table; plan::Pieces pieces; plan::Catalog kinds; plan::History history; std::string map = "test", title, drawing = "Drawing 1"; std::set<std::string> hidden, hidden_drawings; bool holograms = true, cage = false, controls_board = true, controls_world = true, controls_build = false, no_trees = false; uintptr_t site = 1; plan::Sheets sheets; std::set<std::string> hidden_sheets; std::set<uint32_t> taken; double me[3] = { 14, 0, 14 }, seen_from[3] = {};
plan::Ground ground = [](double x, double z) { return std::fabs(x) < 500 && std::fabs(z) < 500 ? 0. : NAN; }; std::map<std::string, plan::Table> settings; std::map<std::string, std::vector<std::string>> own_bars;
void Trees() { no_trees = !no_trees; } void ViewChanged() {} plan::Pen Pen() { return { pieces, kinds, ground, drawing }; } const plan::Thing* KindOf(const plan::Piece& p) { return kinds.Find(p.type); }
bool Shown(const plan::Piece& p) { const plan::Thing* t = KindOf(p); return !hidden.count(p.layer) && (!t || !hidden.count(plan::Place(*t))); } std::set<std::string> Drawings() { return { drawing }; } std::string Home() { return ""; }
std::vector<Line> Materials(const std::string&) { std::map<std::string, double> sum; for (const auto& [id, p] : pieces.All()) for (const plan::Need& n : kinds.Needs(p, pieces)) sum[n.item] += n.amount; std::vector<Line> v; for (const auto& [i, n] : sum) v.push_back({ i, kinds.Title(i), n, kinds.Price(i) * n }); std::stable_sort(v.begin(), v.end(), [](const Line& a, const Line& b) { return a.cost > b.cost; }); return v; }
const std::vector<plan::Warning>& Warnings() { static std::vector<plan::Warning> v; v = mod::Look(); return v; }
bool Try(const std::string&, const char*, const std::function<void()>& f) { f(); return true; }
}
namespace game { bool CanFly() { return true; } bool CanHideHud() { return true; } bool Camera(uintptr_t, Eye* o) { *o = eye; return true; } void Fly(uintptr_t, const Eye* e) { if (e) eye = *e; } bool Edges(uintptr_t, double lo[2], double hi[2]) { lo[0] = lo[1] = -500; hi[0] = hi[1] = 500; return true; } }
struct Real { const char* name; double at[3]; float yaw, e[4]; }; static std::vector<Real> reals; static int put = 0;      // what stands on the map
namespace game {
bool CanMove() { return true; } size_t Machines(uintptr_t) { return reals.size(); } uintptr_t Machine(uintptr_t, size_t i) { return i < reals.size() ? 100 + i : 0; }
bool Where(uintptr_t, size_t i, double o[3]) { for (int k = 0; k < 3; k++) o[k] = reals[i].at[k]; return true; } bool Heading(uintptr_t m, double* y) { *y = reals[m - 100].yaw; return true; }
bool Footprint(uintptr_t, size_t i, float o[4]) { for (int k = 0; k < 4; k++) o[k] = reals[i].e[k]; return true; }
bool Put(uintptr_t, size_t i, double x, double y, double z, float yaw) { put++; Real& r = reals[i]; r.at[0] = x; r.at[1] = y; r.at[2] = z; r.yaw = yaw; return true; }
}
namespace game { bool Surface(uintptr_t, double x, double z, Top* o) { *o = { (float)(4 * std::sin(x / 60) * std::cos(z / 80)), 0, std::fabs(x - 40 - 10 * std::sin(z / 30)) < 7 }; return std::fabs(x) < 500 && std::fabs(z) < 500; } int Material(uintptr_t, const char* n) { return strcmp(n, "topsoil") ? -1 : 0; } bool Look(uintptr_t, float* y) { *y = .6f; return true; } }
namespace stakes { plan::Book book; bool Can() { return true; } bool Busy() { return false; } bool Set(const std::vector<uint32_t>&, std::string*, double) { return true; } int Standing(const std::vector<uint32_t>&) { return 0; } void Pull(const std::vector<uint32_t>&) {} std::vector<Row> Lost() { return {}; } int PullCalled(const std::string&) { return 0; } }
namespace host { double TrenchOf(const std::string&) { return 0; } std::vector<Print> Blueprints() { return {}; } bool Keep(const std::string&, const std::string&, std::string*) { return true; } bool Forget(const Print&) { return true; } }
static const char* Named(uintptr_t m) { return m - 100 < reals.size() ? reals[m - 100].name : ""; }
namespace world { void Again() {} void Building(bool, plan::Seen s) { seen = s; } void Ghost(const plan::Pieces* p, bool f) { if (p) ghost = *p; else ghost.Clear(); fine = f; } void Mark(uint32_t id, unsigned) { marked = id; } void Lines(std::vector<std::pair<plan::Edge, unsigned>> v) { lines = v; } }
static bool held_keys = false, box = false;                       // box: the game asks whether to respawn
namespace escape { void Hold(bool on, bool all) { held_keys = on && all; } int Number() { return std::exchange(number, -1); } bool Pressed() { return std::exchange(pressed, false); } bool Next(int*, bool*) { return false; } }

// ---- a frame, and the hands
static void Frame() {
    ImGuiIO& io = ImGui::GetIO(); io.DisplaySize = ImVec2(WIDE, HIGH); io.DeltaTime = 1 / 60.f; mod::all = host::pieces; ImGui::NewFrame(); if (box) { ImGui::SetNextWindowPos(ImVec2(760, 440)); ImGui::SetNextWindowSize(ImVec2(400, 180)); ImGui::Begin("respawn", nullptr, 0x300c7); ImGui::Button("CANCEL"); ImGui::End(); } if (board::IsOpen()) board::Window(1); else build3d::Window(1); ImGui::Render(); mod::all = host::pieces;
    for (ImTextureData* t : ImGui::GetPlatformIO().Textures) if (t->Status != ImTextureStatus_OK) { if (t->Status == ImTextureStatus_WantDestroy) t->SetStatus(ImTextureStatus_Destroyed); else { t->SetTexID((ImTextureID)(intptr_t)t); t->SetStatus(ImTextureStatus_OK); } }
}
static void Key(ImGuiKey k, bool shift = false, bool ctrl = false) { ImGuiIO& io = ImGui::GetIO(); io.AddKeyEvent(ImGuiMod_Shift, shift); io.AddKeyEvent(ImGuiMod_Ctrl, ctrl); io.AddKeyEvent(k, true); Frame(); io.AddKeyEvent(k, false); io.AddKeyEvent(ImGuiMod_Shift, false); io.AddKeyEvent(ImGuiMod_Ctrl, false); Frame(); }
static void Number(int n) { number = n; Frame(); Frame(); }
static void Mouse(float x, float y) { ImGui::GetIO().AddMousePosEvent(x, y); Frame(); Frame(); }
static void Click(int b = 0) { ImGui::GetIO().AddMouseButtonEvent(b, true); Frame(); ImGui::GetIO().AddMouseButtonEvent(b, false); Frame(); }
static void From(double x, double y, double z) { eye.at[0] = x; eye.at[1] = y; eye.at[2] = z; }
static void Look(double x, double y, double z) { const double dx = x - eye.at[0], dy = y - eye.at[1], dz = z - eye.at[2]; eye.yaw = (float)std::atan2(dx, -dz); eye.pitch = (float)std::atan2(dy, std::hypot(dx, dz)); }
// build3d keeps the eye itself: it is opened anew at another place
static void Stand(double x, double y, double z, double tx, double ty, double tz) { build3d::Show(false); From(x, y, z); Look(tx, ty, tz); eye.fov = 60; build3d::Show(true); Frame(); Frame(); Key(ImGuiKey_E); Frame(); }

static void io_fly(ImGuiKey k, int n) { ImGui::GetIO().AddKeyEvent(k, true); for (int i = 0; i < n; i++) Frame(); ImGui::GetIO().AddKeyEvent(k, false); for (int i = 0; i < 40; i++) Frame(); }
static void Take(const char* type) { CHECK(menu::Go(type)); Frame(); }

// ---- the picture: the world with a depth for each spot, and the screen over it
static std::vector<float> px, depth;
static void Tri(const float (*v)[3], const float c[3], float a) {      // screen x, y and 1 / distance
    const float area = (v[1][0] - v[0][0]) * (v[2][1] - v[0][1]) - (v[1][1] - v[0][1]) * (v[2][0] - v[0][0]); if (std::fabs(area) < 1e-3f) return;
    const int x0 = std::max(0, (int)std::min({ v[0][0], v[1][0], v[2][0] })), x1 = std::min(WIDE - 1, (int)std::max({ v[0][0], v[1][0], v[2][0] }) + 1), y0 = std::max(0, (int)std::min({ v[0][1], v[1][1], v[2][1] })), y1 = std::min(HIGH - 1, (int)std::max({ v[0][1], v[1][1], v[2][1] }) + 1);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) { float w[3]; for (int k = 0; k < 3; k++) { const float *p = v[(k + 1) % 3], *q = v[(k + 2) % 3]; w[k] = ((q[0] - p[0]) * ((float)y + .5f - p[1]) - (q[1] - p[1]) * ((float)x + .5f - p[0])) / area; } if (w[0] < 0 || w[1] < 0 || w[2] < 0) continue; const float d = w[0] * v[0][2] + w[1] * v[1][2] + w[2] * v[2][2]; const size_t i = (size_t)y * WIDE + (size_t)x; if (d < depth[i]) continue; if (a > .9f) depth[i] = d; for (int k = 0; k < 3; k++) px[i * 3 + (size_t)k] = px[i * 3 + (size_t)k] * (1 - a) + c[k] * a; }
}
static bool Spot(plan::V3 p, float o[3]) { const double dx = p.x - eye.at[0], dy = p.y - eye.at[1], dz = p.z - eye.at[2], sy = std::sin(eye.yaw), cy = std::cos(eye.yaw), sp = std::sin(eye.pitch), cp = std::cos(eye.pitch), r = dx * cy + dz * sy, f = dx * sy - dz * cy, d = f * cp + dy * sp, u = -f * sp + dy * cp, k = HIGH / 2 / std::tan(eye.fov * 3.14159265358979 / 360); if (d < .05) return false; o[0] = (float)(WIDE / 2 + r / d * k); o[1] = (float)(HIGH / 2 - u / d * k); o[2] = (float)(1 / d); return true; }
static void Poly(const plan::V3 q[4], unsigned c, float a, float lit) { float s[4][3], col[3] = { (float)(c >> 16 & 255) / 255 * lit, (float)(c >> 8 & 255) / 255 * lit, (float)(c & 255) / 255 * lit }; for (int i = 0; i < 4; i++) if (!Spot(q[i], s[i])) return; const float t[3][3] = { { s[0][0], s[0][1], s[0][2] }, { s[2][0], s[2][1], s[2][2] }, { s[3][0], s[3][1], s[3][2] } }; Tri(s, col, a); Tri(t, col, a); }
static void Stroke(plan::V3 a, plan::V3 b, unsigned c, float wide) { float p[3], q[3]; if (!Spot(a, p) || !Spot(b, q)) return; const float dx = q[0] - p[0], dy = q[1] - p[1], m = std::max(.01f, std::hypot(dx, dy)), nx = -dy / m * wide / 2, ny = dx / m * wide / 2, col[3] = { (float)(c >> 16 & 255) / 255, (float)(c >> 8 & 255) / 255, (float)(c & 255) / 255 }; const float e = 1.004f, t[2][3][3] = { { { p[0] + nx, p[1] + ny, p[2] * e }, { p[0] - nx, p[1] - ny, p[2] * e }, { q[0] - nx, q[1] - ny, q[2] * e } }, { { p[0] + nx, p[1] + ny, p[2] * e }, { q[0] - nx, q[1] - ny, q[2] * e }, { q[0] + nx, q[1] + ny, q[2] * e } } }; Tri(t[0], col, .95f); Tri(t[1], col, .95f); }
static void Shape(const plan::Pieces& all, const plan::Piece& p, bool hand) {
    const plan::Thing* t = host::kinds.Find(p.type); if (!t) return; const unsigned c = hand && !fine ? 0xFF3020 : host::kinds.Paint(p); const float a = hand ? .6f : .92f;
    if (p.ends.size() == 2 && !t->upright) { const plan::Piece &u = *all.Get(p.ends[0]), &v = *all.Get(p.ends[1]); if (t->shape == plan::Shape::road) { const double w = plan::Wide(*t, p) / 2, dx = v.at[0] - u.at[0], dz = v.at[2] - u.at[2], m = std::max(.01, std::hypot(dx, dz)), nx = dz / m * w, nz = -dx / m * w; const plan::V3 q[4] = { { u.at[0] - nx, u.at[1] + .1, u.at[2] - nz }, { u.at[0] + nx, u.at[1] + .1, u.at[2] + nz }, { v.at[0] + nx, v.at[1] + .1, v.at[2] + nz }, { v.at[0] - nx, v.at[1] + .1, v.at[2] - nz } }; Poly(q, c, a, 1); } else Stroke({ u.at[0], u.at[1], u.at[2] }, { v.at[0], v.at[1], v.at[2] }, c, 6); return; }
    const plan::Solid s = plan::Shape3(p, all, host::kinds); for (const plan::Face& f : s.faces) { plan::V3 q[4]; for (int i = 0; i < 4; i++) q[i] = { f.p[i][0], f.p[i][1], f.p[i][2] }; const plan::V3 x = q[1] - q[0], y = q[2] - q[0]; const plan::V3 n{ x.y * y.z - x.z * y.y, x.z * y.x - x.x * y.z, x.x * y.y - x.y * y.x }; const double m = std::max(1e-9, std::sqrt(plan::Dot3(n, n))); Poly(q, c, a, (float)(.62 + .38 * std::fabs(n.y / m) + .14 * std::fabs(n.x / m))); }
    for (const plan::Edge& e : s.edges) Stroke(e.a, e.b, hand ? 0xFFFFFF : 0x303030, 1.5f);
}
static void Picture(const char* name) {
    Frame(); px.assign((size_t)WIDE * HIGH * 3, 0); depth.assign((size_t)WIDE * HIGH, 0); for (size_t i = 0; i < px.size(); i += 3) { px[i] = .62f; px[i + 1] = .76f; px[i + 2] = .9f; }
    for (int x = -60; x < 60; x++) for (int z = -60; z < 60; z++) { const plan::V3 q[4] = { { (double)x, 0, (double)z }, { (double)x + 1, 0, (double)z }, { (double)x + 1, 0, (double)z + 1 }, { (double)x, 0, (double)z + 1 } }; Poly(q, (x + z) & 1 ? 0x7C9A5C : 0x769457, 1, 1); }
    for (const auto& [id, p] : host::pieces.All()) if (!seen || seen(p)) Shape(host::pieces, p, false); for (const auto& [id, o] : host::pieces.All()) { std::vector<std::pair<plan::V3, double>> v; unsigned c = 0; for (const auto& [i, l] : host::pieces.All()) if (const plan::Thing* t = host::kinds.Find(l.type); t && t->shape == plan::Shape::road && l.ends.size() == 2 && (l.ends[0] == id || l.ends[1] == id)) { const plan::Piece& e = *host::pieces.Get(l.ends[l.ends[0] == id]); const double dx = e.at[0] - o.at[0], dz = e.at[2] - o.at[2], m = std::hypot(dx, dz); v.push_back({ { dx / m, 0, dz / m }, plan::Wide(*t, l) / 2 }); c = host::kinds.Paint(l); } plan::V3 x, z; if (v.size() == 2 && plan::Wedge(v[0].first, v[0].second, v[1].first, v[1].second, &x, &z)) { const plan::V3 a{ o.at[0], o.at[1] + .1, o.at[2] }, q[4] = { a, a + x, a + z, a }; Poly(q, c, .92f, 1); } }
    for (const auto& [id, p] : ghost.All()) Shape(ghost, p, true); if (const plan::Piece* p = host::pieces.Get(marked)) for (const plan::Edge& e : plan::Shape3(*p, host::pieces, host::kinds).edges) Stroke(e.a, e.b, 0xFFFFFF, 3); for (const auto& [e, c] : lines) Stroke(e.a, e.b, c, 3);
    for (const ImDrawList* l : ImGui::GetDrawData()->CmdLists) for (const ImDrawCmd& m : l->CmdBuffer) {
        const auto* t = (const ImTextureData*)(intptr_t)m.GetTexID(); for (unsigned i = 0; i + 2 < m.ElemCount; i += 3) {
            const ImDrawVert* v[3]; for (unsigned k = 0; k < 3; k++) v[k] = &l->VtxBuffer[(int)(l->IdxBuffer[(int)(m.IdxOffset + i + k)] + m.VtxOffset)];
            auto cross = [](ImVec2 a, ImVec2 b, float x, float y) { return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x); }; const float area = cross(v[0]->pos, v[1]->pos, v[2]->pos.x, v[2]->pos.y); if (std::fabs(area) < 1e-6f) continue;
            const int x0 = std::max({ 0, (int)m.ClipRect.x, (int)std::floor(std::min({ v[0]->pos.x, v[1]->pos.x, v[2]->pos.x })) }), x1 = std::min({ WIDE - 1, (int)m.ClipRect.z - 1, (int)std::ceil(std::max({ v[0]->pos.x, v[1]->pos.x, v[2]->pos.x })) }), y0 = std::max({ 0, (int)m.ClipRect.y, (int)std::floor(std::min({ v[0]->pos.y, v[1]->pos.y, v[2]->pos.y })) }), y1 = std::min({ HIGH - 1, (int)m.ClipRect.w - 1, (int)std::ceil(std::max({ v[0]->pos.y, v[1]->pos.y, v[2]->pos.y })) });
            for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
                float w[3]; for (int k = 0; k < 3; k++) w[k] = cross(v[(k + 1) % 3]->pos, v[(k + 2) % 3]->pos, (float)x + .5f, (float)y + .5f) / area; if (w[0] < 0 || w[1] < 0 || w[2] < 0) continue;
                float col[4] = {}, u = 0, s = 0; for (int k = 0; k < 3; k++) { for (int q = 0; q < 4; q++) col[q] += w[k] * (float)(v[k]->col >> (8 * q) & 255) / 255; u += w[k] * v[k]->uv.x; s += w[k] * v[k]->uv.y; }
                if (t && t->Pixels) { const unsigned char* p = t->Pixels + ((size_t)std::clamp((int)(s * (float)t->Height), 0, t->Height - 1) * (size_t)t->Width + (size_t)std::clamp((int)(u * (float)t->Width), 0, t->Width - 1)) * (size_t)t->BytesPerPixel; if (t->BytesPerPixel == 1) col[3] *= p[0] / 255.f; else for (int q = 0; q < 4; q++) col[q] *= p[q] / 255.f; }
                float* o = &px[((size_t)y * WIDE + (size_t)x) * 3]; for (int q = 0; q < 3; q++) o[q] = o[q] * (1 - col[3]) + col[q] * col[3];
            }
        }
    }
    const std::string f = std::string("build-test/screen/") + name + ".ppm"; FILE* o = fopen(f.c_str(), "wb"); fprintf(o, "P6 %d %d 255\n", WIDE, HIGH); for (float p : px) fputc((int)(std::clamp(p, 0.f, 1.f) * 255), o); fclose(o);
}
static size_t Count(const char* t) { size_t n = 0; for (const auto& [i, p] : host::pieces.All()) n += p.type == t; return n; }

// Files of other mods can be given to run.sh as well: each says here what it tells Planner
std::vector<void (*)(const void*)>& Others() { static std::vector<void (*)(const void*)> v; return v; }
int main() {
    ImGui::CreateContext(); ImGuiIO& io = ImGui::GetIO(); io.IniFilename = nullptr; io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures; io.ConfigInputTrickleEventQueue = false; io.DisplaySize = ImVec2(WIDE, HIGH);
    const char* const F[] = { "/mnt/c/Windows/Fonts/ariblk.ttf", "/mnt/c/Windows/Fonts/ARIALNB.TTF", "/mnt/c/Windows/Fonts/ARIALN.TTF", "/mnt/c/Windows/Fonts/consola.ttf", "/mnt/c/Windows/Fonts/consolab.ttf" }; for (int i = 0; i < 5; i++) { fonts[i] = io.Fonts->AddFontFromFileTTF(F[i], 16); if (!fonts[i]) fonts[i] = io.Fonts->AddFontDefault(); }
    ImGui::GetStyle().Colors[ImGuiCol_Text] = ImVec4(.16f, .14f, .09f, 1); ImGui::GetStyle().Colors[ImGuiCol_WindowBg] = ImVec4(0, 0, 0, 0);
    CHECK(mod::Start()); mod::ground = host::ground; std::string t; for (const char* f : { "../power/mod/lines_power.planner.toml", "../utilities/mod/dirttown_utilities.planner.toml", "../builder/mod/builder.planner.toml" }) if (plan::ReadFile(f, &t)) { std::vector<std::string> wrong; mod::kinds.Read(t, f, &wrong); for (const std::string& w : wrong) printf("  %s\n", w.c_str()); CHECK(wrong.empty()); } for (auto f : Others()) f(&mod::api); host::kinds = mod::kinds;
    // ---- a slab by hand, four walls with two clicks, a door and windows
    Stand(9, 7, 13, 0, 0, 0); Take("building.foundation"); Picture("1-menu"); CHECK(menu::Held()->type == "building.foundation");
    auto At = [](double x, double y, double z) { From(9, 7, 13); const double ex = eye.at[0], ey = eye.at[1], ez = eye.at[2]; const std::string held = menu::Held() ? menu::Held()->type : ""; (void)ex; (void)ey; (void)ez; Look(x, y, z); (void)held; };
    (void)At; { plan::Pen p = host::Pen(); p.set.Set("width", 8).Set("length", 10); plan::Stand(p, *host::kinds.Find("building.foundation"), { 0, 0, 0 }); } mod::all = host::pieces;
    Take("building.wall"); for (int i = 0; i < 4 && true; i++) { Picture("2-walls"); break; }
    Key(ImGuiKey_G); Picture("3-rectangle"); Key(ImGuiKey_G); Key(ImGuiKey_G); Key(ImGuiKey_G);
    { plan::Pen p = host::Pen(); std::string w; const auto o = plan::Trace(plan::Sweep::box, { { -3.925, .1, -4.925 }, { 3.925, .1, 4.925 } }, 0, 1, 8); plan::Enclose(p, *host::kinds.Find("building.wall"), o, &w); mod::all = host::pieces; CHECK(Count("building.wall") == 4); }
    Stand(1, 2.5, 13, 1, 1.2, 4.9); Take("building.door.french"); Click(); CHECK(Count("building.door.french") == 1); Stand(4, 2.5, 13, 3, 1.6, 4.9); Take("building.window.double"); Click(); Stand(-2, 2.5, 13, -2.4, 1.6, 4.9); Take("building.window.slider"); Click(); CHECK(Count("building.window.double") == 1 && Count("building.window.slider") == 1);
    Stand(0, 2, 14, -3.6, 2.2, 4.9); Take("building.facade.brick"); Click(); CHECK(Count("building.facade.brick") == 1); Picture("4-front"); Key(ImGuiKey_Z, false, true); CHECK(Count("building.facade.brick") == 0); Key(ImGuiKey_Y, false, true); CHECK(Count("building.facade.brick") == 1);
    // ---- the mouse on the menu: tabs, a picture, the strip, the layers
    Key(ImGuiKey_E); Mouse(700, 1040); Picture("5-mouse"); Key(ImGuiKey_L); Picture("6-layers"); Key(ImGuiKey_M); Picture("7-materials"); Key(ImGuiKey_M); Key(ImGuiKey_E);
    // ---- the game asks something: the mouse and the keys are for that, and nothing of ours is in the way. Then one goes on building
    Key(ImGuiKey_Z, false, true); Stand(0, 2, 14, -3.6, 2.2, 4.9); Take("building.facade.brick"); Frame(); CHECK(!ghost.All().empty() && held_keys && ImGui::GetMouseCursor() == ImGuiMouseCursor_None);
    { const size_t n = host::pieces.All().size(); const double was = eye.at[0]; box = true; Frame(); Frame(); CHECK(ghost.All().empty() && !held_keys && ImGui::GetMouseCursor() == ImGuiMouseCursor_Arrow && build3d::IsOpen()); Mouse(800, 480); CHECK(io.MousePos.x == 800 && ImGui::GetCurrentContext()->HoveredWindow && !strcmp(ImGui::GetCurrentContext()->HoveredWindow->Name, "respawn"));
      Click(); CHECK(host::pieces.All().size() == n && eye.at[0] == was); Picture("19-asked"); box = false; Frame(); Frame(); Frame(); CHECK(held_keys && !ghost.All().empty() && ImGui::GetMouseCursor() == ImGuiMouseCursor_None && menu::Held()->type == "building.facade.brick"); Click(); CHECK(host::pieces.All().size() == n + 1); }
    // ---- it opens with the mouse free. The right button turns the view, the keys fly, and what one picks is in hand with the crosshair
    { build3d::Show(false); From(0, 6, 20); Look(0, 0, 0); build3d::Show(true); Mouse(1500, 500); Frame(); CHECK(ImGui::GetMouseCursor() == ImGuiMouseCursor_Arrow); Picture("20-opened"); const float yaw = eye.yaw; cursor = { 1500, 500 };
      io.AddMouseButtonEvent(1, true); Frame(); cursor.x += 100; Frame(); CHECK(std::abs(eye.yaw - yaw - .22f) < .01f && cursor.x == 1500 && ImGui::GetMouseCursor() == ImGuiMouseCursor_None); io.AddMouseButtonEvent(1, false); Frame(); cursor.x += 100; Frame(); CHECK(std::abs(eye.yaw - yaw - .22f) < .01f && ImGui::GetMouseCursor() == ImGuiMouseCursor_Arrow);
      const double was = eye.at[2]; io.AddKeyEvent(ImGuiKey_W, true); for (int i = 0; i < 30; i++) Frame(); io.AddKeyEvent(ImGuiKey_W, false); Frame(); CHECK(eye.at[2] < was - 1); const size_t n = host::pieces.All().size(); Number(1); Frame(); CHECK(menu::Held() && ImGui::GetMouseCursor() == ImGuiMouseCursor_None && host::pieces.All().size() == n); }
    // ---- stairs under a floor: they reach it by themselves and leave an opening in it. The wheel sets another height, and that stays
    { host::pieces.Clear(); mod::all.Clear(); { plan::Pen p = host::Pen(); p.set.Set("width", 12).Set("length", 9); plan::Stand(p, *host::kinds.Find("building.foundation"), { 0, 0, 0 }); plan::Piece d = plan::Draft(p, *host::kinds.Find("building.floor")); d.at[1] = 2.9; host::pieces.Add(d); mod::all = host::pieces; } uint32_t fl = 0; for (const auto& [i, q] : host::pieces.All()) if (q.type == "building.floor") fl = i;
      auto Gaps = [&] { return plan::Gaps(*host::pieces.Get(fl), host::pieces, host::kinds).size(); }; auto High = [] { double y = 0; for (const auto& [i, q] : host::pieces.All()) if (q.type.rfind("building.stairs", 0) == 0) y = q.at[1] + plan::Extent(*host::kinds.Find(q.type), q).h; return y; };
      double x = -4; for (const char* t : { "building.stairs", "building.stairs.corner", "building.stairs.back" }) { Stand(x + .5, 1.8, 5.4, x, .1, .5); Take(t); Click(); CHECK(Count(t) == 1 && std::fabs(High() - 3.2) < .001); mod::all = host::pieces; x += 3.8; } CHECK(Gaps() >= 3);
      Stand(1, 9.5, 9, 0, 2.5, -.4); Picture("43-stairwell"); Stand(5.5, 1.7, 7.5, -1, 2.2, -1); Picture("44-below");
      auto Where = [] { for (const auto& [i, q] : host::pieces.All()) if (q.type.rfind("building.stairs", 0) == 0) return q; return plan::Piece{}; }; auto None = [&] { std::vector<uint32_t> v; for (const auto& [i, q] : host::pieces.All()) if (q.type.rfind("building.stairs", 0) == 0) v.push_back(i); for (uint32_t i : v) host::pieces.Remove(i); mod::all = host::pieces; }; auto Wheel = [&](float n) { ImGuiIO& o = ImGui::GetIO(); o.AddKeyEvent(ImGuiMod_Ctrl, true); Frame(); o.AddMouseWheelEvent(0, n); Frame(); o.AddKeyEvent(ImGuiMod_Ctrl, false); Frame(); };
      None(); Stand(.5, 1.8, 4.4, 0, .1, .5); Take("building.stairs"); Wheel(-1); Click(); CHECK(std::fabs(High() - 3.1) < .001); mod::all = host::pieces; Key(ImGuiKey_H); const double was = Where().at[0]; Stand(1.6, 1.8, 4.4, was, .5, Where().at[2] - 1.3); Click(); io_fly(ImGuiKey_D, 40); Click(); CHECK(Where().at[0] > was + 1 && std::fabs(High() - 3.1) < .001); mod::all = host::pieces;      // set by hand: also where it is moved to
      None(); Stand(.5, 1.8, 4.4, 0, .1, .5); Key(ImGuiKey_H); Take("building.stairs"); host::settings.erase("building.stairs"); Frame(); Click(); CHECK(std::fabs(High() - 3.2) < .001); }
    // ---- the stairs and a roundabout
    host::pieces.Clear(); mod::all.Clear(); { double x = -8; for (const char* s : { "building.stairs", "building.stairs.corner", "building.stairs.back", "building.steps", "building.ramp" }) { plan::Pen p = host::Pen(); plan::Stand(p, *host::kinds.Find(s), { x, 0, (float)2.6 }); x += 4; } } Stand(2, 6, 11, 0, 1, 0); Take("building.stairs"); Picture("8-stairs");
    host::pieces.Clear(); mod::all.Clear(); Stand(0, 26, 34, 0, 0, 0); Take("road.asphalt.6"); Key(ImGuiKey_G); Key(ImGuiKey_G); Click(); Picture("9-circle");
    { plan::Pen p = host::Pen(); std::string w; plan::LayAll(p, *host::kinds.Find("road.asphalt.6"), plan::Ways(plan::Sweep::circle, { { 0, 0, 0 }, { 15, 0, 0 } }, 0), &w); plan::LayAll(p, *host::kinds.Find("site.curb"), plan::Ways(plan::Sweep::circle, { { 0, 0, 0 }, { 9.5, 0, 0 } }, 0), &w); for (int s : { -1, 1 }) { const plan::Thing& t2 = *host::kinds.Find("road.asphalt.6"); plan::Lay(p, t2, plan::Way(t2, plan::Draft(p, t2), { { s * 45., 0 }, { s * 16., 0 } }, p.all, p.kinds, p.ground, 1)); } } Picture("10-roundabout");
    // ---- every tab, one after the other
    { int n = 0; std::string first; for (const menu::Group& g : std::vector<menu::Group>(menu::All())) for (const menu::Sub& s : g.subs) { if (first.empty()) first = s.path; CHECK(!s.slots.empty()); n++; } for (int i = 0; i < n; i++) Key(ImGuiKey_Tab); for (int i = 0; i < 3; i++) Key(ImGuiKey_Q); Take("building.window"); Number(3); CHECK(menu::Hand() == 2); Number(3); CHECK(menu::Hand() == -1); }
    { int i = 11; std::string was; for (const menu::Group& g : std::vector<menu::Group>(menu::All())) { menu::Go(g.subs[0].slots[0].type); Frame(); char f[48]; snprintf(f, sizeof f, "%d-%s", i++, g.id.c_str()); Picture(f); } }
    // ---- breaker boxes inside and their hookups outside
    if (host::kinds.Find("power.hookup.house") && host::kinds.Find("builder.panel.factory")) {
        host::pieces.Clear(); mod::all.Clear(); { plan::Pen q = host::Pen(); std::string w; plan::Enclose(q, *host::kinds.Find("building.wall"), plan::Trace(plan::Sweep::box, { { -5.925, 0, -4.925 }, { 5.925, 0, 4.925 } }, 0, 1, 8), &w); mod::all = host::pieces; }
        double x = -4.6; for (const char* t : { "power.hookup.house", "power.hookup.shop", "power.hookup.warehouse" }) { Stand(x, 1.6, 9, x, 1.25, 4.99); Take(t); Click(); CHECK(Count(t) == 1); mod::all = host::pieces; x += 2.1; }
        { const plan::Thing* k = host::kinds.Find("power.hookup.factory"); plan::Pen p = host::Pen(); plan::Piece d = plan::Draft(p, *k); d.at[0] = 4.6; d.at[1] = 0; d.at[2] = 7.6; host::pieces.Add(d); mod::all = host::pieces; }
        Stand(-1, 2.6, 15, .4, 2.4, 5); Take("power.hookup.house"); Key(ImGuiKey_0); Picture("25-hookups");
        x = -4.2; for (const char* t : { "builder.panel", "builder.panel.shop", "builder.panel.warehouse" }) { Stand(x, 1.6, 0, x, 1.25, -4.85); Take(t); Click(); CHECK(Count(t) == 1); mod::all = host::pieces; x += 1.6; }
        { const plan::Thing* k = host::kinds.Find("builder.panel.factory"); plan::Pen p = host::Pen(); plan::Piece d = plan::Draft(p, *k); d.at[0] = 2.6; d.at[1] = 0; d.at[2] = -4.2; host::pieces.Add(d); mod::all = host::pieces; }
        Stand(-.6, 1.8, 2.2, -.4, 1.2, -4.8); Take("builder.panel"); Key(ImGuiKey_0); Picture("26-breakers"); menu::Go("builder.panel"); Frame();
    }
    // ---- moving what really stands there
    { host::pieces.Clear(); mod::all.Clear(); reals = { { "walker_1", { 0, 1, 0 }, 0, { -.3f, .3f, -.3f, .3f } }, { "delivered_util_offmap_source", { 0, 0, -5 }, 0, { -.8f, .8f, -.6f, .6f } }, { "truck_2", { 8, .5, -5 }, 0, { -1, 1, -3, 3 } }, { "trailer_3", { 8, .5, -10 }, 0, { -1, 1, -4, 2.5f } }, { "pallet_1", { 8, 1, -6 }, 0, { -.4f, .4f, -.5f, .5f } } };
      auto Go = [&](double x, double z, double y = 0) { From(eye.at[0], eye.at[1], eye.at[2]); Stand(x, 5, 4, x, y, z); Key(ImGuiKey_F); for (int i = 0; i < 16; i++) Frame(); }; auto Step = [] { things::Tick(1); for (int i = 0; i < 16; i++) Frame(); };
      Go(0, -5, .5); CHECK(things::On()); Picture("40-move"); Click(); Frame(); Key(ImGuiKey_R); CHECK(put == 0); Picture("41-moving"); CHECK(!lines.empty()); Click(1); Click(1); CHECK(!things::On());      // left where it was, and then the tool is put away
      Go(0, -5, .5); Click(); { ImGuiIO& io = ImGui::GetIO(); (void)io; } Key(ImGuiKey_R); io_fly(ImGuiKey_D, 40); Picture("42-place"); Click(); Step(); CHECK(put == 1 && reals[1].at[0] > 1 && std::fabs(reals[1].yaw - .2618f) < .01f); Key(ImGuiKey_Z, false, true); Step(); CHECK(put == 2 && std::fabs(reals[1].at[0]) < .01 && std::fabs(reals[1].yaw) < .01f);
      Go(8, -2.6, 1.2); toast.clear(); Click(); CHECK(!toast.empty()); printf("  %s\n", toast.c_str()); io_fly(ImGuiKey_A, 10); Go(8, -6, 1); toast.clear(); Click(); CHECK(toast.empty()); Click(); Step(); CHECK(put == 2);      // the truck has a trailer, the pallet comes off it, and does not go into it again
      build3d::Show(false); CHECK(!things::On()); reals.clear(); }
    // ---- the doors that lead out, side by side in one wall
    { host::pieces.Clear(); mod::all.Clear(); { plan::Pen q = host::Pen(); std::string w; plan::Enclose(q, *host::kinds.Find("building.wall"), plan::Trace(plan::Sweep::box, { { -3.925, 0, -4.925 }, { 3.925, 0, 4.925 } }, 0, 1, 8), &w); mod::all = host::pieces; }
      double x = -2.4; for (const char* d : { "building.door", "building.door.side", "building.door.security", "building.door.inside" }) { Stand(x, 1.6, 9, x, 1.1, 4.9); Take(d); Click(); CHECK(Count(d) == 1); mod::all = host::pieces; x += 1.6; } Stand(0, 1.7, 8.6, 0, 1.0, 4.9); Take("building.door"); Look(0, 1.0, 4.9); Key(ImGuiKey_0); Picture("21-doors"); menu::Go("building.door.opening"); Frame(); Picture("22-more"); menu::Go("building.window"); Frame(); Picture("23-windows"); menu::Go("building.door.inside"); Frame(); Picture("24-inside"); }
    if (!Others().empty()) {                                       // a room with what the trades bring, and a street
        host::pieces.Clear(); mod::all.Clear(); auto Put = [](const char* t, double x, double y, double z, double yaw) { const plan::Thing* k = host::kinds.Find(t); if (!k) { printf("  there is no %s\n", t); return; } plan::Pen p = host::Pen(); plan::Piece d = plan::Draft(p, *k); d.at[0] = x; d.at[1] = y; d.at[2] = z; d.yaw = (float)yaw; host::pieces.Add(d); };
        { plan::Pen p = host::Pen(); p.set.Set("width", 8).Set("length", 10); plan::Stand(p, *host::kinds.Find("building.foundation"), { 0, 0, 0 }); plan::Pen q = host::Pen(); std::string w; plan::Enclose(q, *host::kinds.Find("building.wall"), plan::Trace(plan::Sweep::box, { { -3.925, .1, -4.925 }, { 3.925, .1, 4.925 } }, 0, 1, 8), &w); mod::all = host::pieces; }
        auto On = [](const char* t, double tx, double ty, double tz) { Stand(1.5, 1.7, 2, tx, ty, tz); Take(t); const size_t n = Count(t); Click(); if (Count(t) != n + 1) printf("  %s did not go on\n", t); CHECK(Count(t) == n + 1); mod::all = host::pieces; };
        On("builder.panel", -3.8, 1.5, -2.5); On("builder.outlet", -2, .5, -4.8); On("builder.outlet", 1, .5, -4.8); On("builder.switch", 3, 1.3, -4.8); On("builder.low.thermostat", 2.2, 1.6, -4.8); Put("builder.toilet", 3.2, .1, -4.4, 0); Put("builder.vanity", 1.9, .1, -4.5, 0); Put("builder.water_heater", -3.4, .1, -4.4, 0); Put("builder.stove", -1, .1, -4.45, 0); Put("builder.furnace", -3.3, .1, -.6, 1.57);
        { plan::Pen p = host::Pen(); std::string w; plan::LayRun(p, *host::kinds.Find("builder.wire"), plan::Square({ -3.82, 2.1, -2.5 }, { -2, .5, -4.82 }, 0, false), &w); plan::LayRun(p, *host::kinds.Find("builder.pipe.hot"), plan::Square({ -3.4, 1.7, -4.4 }, { 1.9, .7, -4.7 }, 0, false), &w); mod::all = host::pieces; }
        Stand(2, 1.9, 2.5, -1, 1.1, -4.8); Take("builder.wire"); Picture("30-room"); Take("builder.toilet"); Picture("31-plumbing");
        host::pieces.Clear(); mod::all.Clear(); { double x = -9; for (const char* t : { "util.hydrant", "util.manhole", "util.traffic_cabinet", "util.gas_main", "util.gas_regulator", "util.offmap_source", "util.trench_box", "util.water_valve", "util.gas_meter", "util.catch_basin" }) { Put(t, x, 0, 0, 0); x += 2; } mod::all = host::pieces; } Stand(0, 3, 9, 0, .6, 0); Take("util.hydrant"); Picture("32-street"); Take("util.traffic_cabinet"); Picture("33-data"); Take("power.supply"); Picture("34-power");
    }
    // ---- the board with what a customer wants on it, and the player's own beside it
    { host::pieces.Clear(); mod::all.Clear(); build3d::Show(false); plan::Sheet s; s.id = "test.job"; s.title = "State Highways"; auto Add = [&](plan::Mark k, const char* name, std::vector<plan::Point> v, double wide = 0, double deep = 0, const char* copy = "") { plan::Marked m; m.kind = k; m.name = name; m.points = v; m.wide = wide; m.deep = deep; m.copy = copy; s.marks.push_back(m); };
      std::vector<plan::Point> way; for (int i = -24; i <= 24; i++) way.push_back({ i * 5., NAN, 20 * std::sin(i / 12.) }); Add(plan::Mark::area, "Work area", { { -135, NAN, -50 }, { 135, NAN, -50 }, { 135, NAN, 50 }, { -135, NAN, 50 } }); Add(plan::Mark::strip, "New lanes", way, 9.6, 0, "road.asphalt.6");
      Add(plan::Mark::strip, "Bridge", { { 20, 6, 22 }, { 60, 6, 28 } }, 11, 1.1); Add(plan::Mark::keep_out, "Swamp", { { -80, NAN, 10 }, { -50, NAN, 14 }, { -46, NAN, 36 }, { -84, NAN, 40 } }); Add(plan::Mark::spot, "The house", { { 90, NAN, -30 } }); std::string why; CHECK(plan::Right(s, &why)); host::sheets[s.id] = s;
      host::me[0] = host::me[2] = 0; board::Show(true); for (int i = 0; i < 4; i++) Frame(); CHECK(board::IsOpen()); Picture("50-customer"); { plan::Pen p = host::Pen(); CHECK(plan::Copy(s, &host::pieces, host::kinds, host::ground, "Drawing 1") > 3); } for (int i = 0; i < 4; i++) Frame(); Picture("51-copied");
      host::hidden_sheets.insert(s.id); for (int i = 0; i < 4; i++) Frame(); Picture("52-hidden"); host::hidden_sheets.clear(); board::Show(false); }
    printf("%s\n", toast.c_str()); return Done();
}
