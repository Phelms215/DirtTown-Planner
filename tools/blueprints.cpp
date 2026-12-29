// Lays out the blueprint that comes with Planner, on flat ground, and checks that nothing is wrong with it.
//   test/run.sh builds and runs it: blueprints <folder>
#include "../test/mod.h"
using namespace plan;
int main(int n, char** arg) {
    if (n < 2 || !mod::Start()) return 1;
    int wrong = 0; Pen p = mod::Hand(); constexpr float E = 1.57079633f; mod::Draw("road.asphalt.6", { { 0, -40 }, { 0, 40 } });
    for (double z : { -20., 20. }) for (int s : { -1, 1 }) Stand(p, *mod::kinds.Find("building.house"), { s * 20., z, (float)(-s * E) });
    StandRow(p, *mod::kinds.Find("site.streetlight"), Row(*mod::kinds.Find("site.streetlight"), { 7, -30 }, { 7, 30 }, 0, mod::all, .1), nullptr);
    for (const Warning& w : mod::Look()) { printf("%s at %.1f %.1f\n", w.text.c_str(), w.x, w.z); wrong++; }
    std::vector<uint32_t> ids; for (const auto& [id, q] : mod::all.All()) ids.push_back(id); const std::string text = Print(p, ids, 0, 0); std::string why; std::map<uint32_t, Piece> again;
    if (!Pieces::Read(text, &again, &why) || again.size() != ids.size()) { printf("%s\n", why.c_str()); wrong++; }
    FILE* f = fopen((std::string(arg[1]) + "/Street with four houses.toml").c_str(), "wb"); if (!f || fwrite(text.data(), 1, text.size(), f) != text.size()) wrong++; if (f) fclose(f);
    printf("Street with four houses: %zu pieces\n", ids.size()); return wrong != 0;
}
