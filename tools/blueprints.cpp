// Lays out the blueprints that come with Planner, on flat ground, and checks that Planner finds nothing wrong with them.
//   test/run.sh builds and runs it: blueprints <mod folder>
#include "../src/plan/edit.h"
#include "../src/plan/file.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace plan;
static Catalog kinds; static const Ground flat = [](double, double) { return 0.; }; static int wrong = 0;
static const Thing& K(const char* t) { const Thing* k = kinds.Find(t); if (!k) { printf("no kind %s\n", t); exit(1); } return *k; }
static constexpr float N = 0, E = 1.57079633f;
static uint32_t Put(Pen& p, const char* t, double x, double z, float yaw = N, const char* name = "") { const uint32_t id = Stand(p, K(t), { x, z, yaw }); if (*name) p.all.Edit(id)->more.Set("name", name); return id; }
static void Wire(Pen& p, const char* t, uint32_t a, uint32_t b) { std::string why; if (!String(p, K(t), a, b, &why)) { printf("%s: %s\n", t, why.c_str()); wrong++; } }
static void Dig(Pen& p, const char* t, std::vector<Dot> way) { Lay(p, K(t), Pipe(K(t), way, p.all, p.ground, 1)); }
static void Fence(Pen& p, double x0, double z0, double x1, double z1, double gate) {      // all around, with a gate in the south side
    for (double x = x0 + 1.5; x < x1; x += 3) { Put(p, "site.fence", x, z0, E); if (std::fabs(x - gate) > 3) Put(p, "site.fence", x, z1, E); }
    for (double z = z0 + 1.5; z < z1; z += 3) { Put(p, "site.fence", x0, z); Put(p, "site.fence", x1, z); }
    Put(p, "site.gate", gate, z1, E);
}
static void Save(const std::string& folder, const char* name, Pieces& all) {
    for (const Warning& w : Check(kinds, all, flat)) { printf("%s: %s at %.1f %.1f\n", name, w.text.c_str(), w.x, w.z); wrong++; }
    std::vector<uint32_t> ids; for (const auto& [id, q] : all.All()) ids.push_back(id); const Pen p{ all, kinds, flat, "" }; std::string text = Print(p, ids, 0, 0), why; std::map<uint32_t, Piece> again;
    if (!Pieces::Read(text, &again, &why) || again.size() != all.All().size()) { printf("%s: %s\n", name, why.c_str()); wrong++; }
    FILE* f = fopen((folder + "/" + name + ".toml").c_str(), "wb"); if (!f || fwrite(text.data(), 1, text.size(), f) != text.size()) { printf("%s was not written\n", name); wrong++; } if (f) fclose(f);
    printf("%s: %zu pieces\n", name, ids.size());
}
int main(int n, char** arg) {
    std::string text; if (n < 2 || !ReadFile("mod/planner.planner.toml", &text) || !kinds.Read(text, "planner", nullptr)) return 1;
    {   // high voltage comes in from the north, street power goes out to the south
        Pieces all; Pen p{ all, kinds, flat, "" }; StandPad(p, K("site.gravel"), Fill(K("site.gravel"), { -13.5, -16.5 }, { 13.5, 16.5 }, all, .1));
        const uint32_t frame = Put(p, "station.deadend", 0, -12), sw = Put(p, "station.disconnect", 0, -5), br = Put(p, "station.breaker", 0, 0), tr = Put(p, "station.transformer", 0, 6, N, "T1"), out = Put(p, "station.breaker", 0, 12), house = Put(p, "station.control", -10, 4);
        Wire(p, "station.bus", frame, sw); Wire(p, "station.bus", sw, br); Wire(p, "station.bus", br, tr); Wire(p, "station.bus", tr, out); Fence(p, -15, -18, 15, 18, 10.5);
        const uint32_t pole = Put(p, "power.pole", 0, 24); Wire(p, "power.line", out, pole); Dig(p, "power.cable", { { 0, 6 }, { -10, 4 } }); (void)house; Save(arg[1], "Small substation", all);
    }
    {   // a street with four houses: power on poles, water, sewer and gas in the ground
        Pieces all; Pen p{ all, kinds, flat, "" }; const double L = 80; Lay(p, K("road.asphalt.6"), Road(K("road.asphalt.6"), { { 0, -L / 2 }, { 0, L / 2 } }, all, flat)); const double at[] = { -20, 20 };
        StandRow(p, K("power.pole"), Row(K("power.pole"), { 5, -40 }, { 5, 40 }, 0, all, .1), nullptr);
        Dig(p, "water.main", { { -5, -40 }, { -5, 40 } }); Dig(p, "gas.main", { { -7, -40 }, { -7, 40 } }); StandRow(p, K("sewer.manhole"), Row(K("sewer.manhole"), { 0, 38 }, { 0, -38 }, 0, all, .1), nullptr);
        std::vector<uint32_t> poles; for (const auto& [id, q] : all.All()) if (q.type == "power.pole") poles.push_back(id);
        for (double z : at) for (int s : { -1, 1 }) {
            const double x = s * 20; const uint32_t h = Put(p, "building.house", x, z, (float)(-s * E)); double best = 1e9; uint32_t near_ = 0; for (uint32_t i : poles) if (const Piece* q = all.Get(i); std::hypot(q->at[0] - x, q->at[2] - z) < best) { best = std::hypot(q->at[0] - x, q->at[2] - z); near_ = i; }
            Wire(p, "power.drop", near_, h);
        }
        Put(p, "water.hydrant", -5, 0); Save(arg[1], "Street with four houses", all);
    }
    return wrong != 0;
}
