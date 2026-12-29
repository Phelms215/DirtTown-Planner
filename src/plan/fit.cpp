// Lines and roads that came to other ground, by a move or out of a blueprint. What hangs together goes back to the mod it belongs
// to as one network, and that mod says how high each point is to lie now.
#include "edit.h"
#include <cmath>
#include <set>

namespace plan {
void Fit(Pen& p, const std::map<uint32_t, double>& rose) {
    auto Rose = [&](uint32_t id) { const auto f = rose.find(id); return f == rose.end() ? 0. : f->second; };
    std::set<uint32_t> left; for (const auto& [id, l] : p.all.All()) if (l.ends.size() == 2 && l.state == State::planned && (rose.count(l.ends[0]) || rose.count(l.ends[1]))) if (const Thing* t = p.kinds.Find(l.type); t && t->settle) left.insert(id);
    while (!left.empty()) {
        std::vector<uint32_t> g{ *left.begin() }; left.erase(left.begin()); const std::string layer = p.all.Get(g[0])->layer; const Thing* t = p.kinds.Find(p.all.Get(g[0])->type);
        for (size_t i = 0; i < g.size(); i++) for (const uint32_t e : std::vector<uint32_t>(p.all.Get(g[i])->ends)) for (auto o = left.begin(); o != left.end();) { const Piece& q = *p.all.Get(*o); if (q.layer == layer && (q.ends[0] == e || q.ends[1] == e)) { g.push_back(*o); o = left.erase(o); } else ++o; }
        const std::set<uint32_t> own(g.begin(), g.end()); std::map<uint32_t, int> at; std::vector<uint32_t> ids; std::vector<Node> nodes; std::vector<std::pair<int, int>> links; double lo = 1e9, hi = -1e9;
        for (uint32_t l : g) { int two[2]; for (int e = 0; e < 2; e++) { const uint32_t n = p.all.Get(l)->ends[(size_t)e]; if (!at.count(n)) { const Piece& q = *p.all.Get(n); at[n] = (int)nodes.size(); ids.push_back(n); nodes.push_back({ q.at[0], q.at[1], q.at[2], Rose(n), q.type != POINT }); lo = std::min(lo, Rose(n)); hi = std::max(hi, Rose(n)); } two[e] = at[n]; } links.push_back({ two[0], two[1] }); }
        if (hi - lo < .05) continue;                               // it came along as it was
        for (const auto& [id, l] : p.all.All()) if (l.ends.size() == 2 && l.layer == layer && !own.count(id)) for (uint32_t e : l.ends) if (at.count(e)) nodes[(size_t)at[e]].fixed = true;
        if (!t->settle(*p.all.Get(g[0]), nodes, links)) continue;
        for (size_t i = 0; i < ids.size(); i++) if (!nodes[i].fixed && std::isfinite(nodes[i].y)) p.all.Edit(ids[i])->at[1] = nodes[i].y;
    }
}
}
