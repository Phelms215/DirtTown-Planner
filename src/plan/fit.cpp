// Roads, pipes and drains that came to other ground, by a move or out of a blueprint. They are laid again on it, the way a player's
// own click would have laid them: a pipe follows the ground, a drain runs downhill, a road keeps to its grade.
#include "edit.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <set>

namespace plan {
namespace {
struct Fitting {
    Pen& p; const std::map<uint32_t, double>& rose; std::set<uint32_t> lines; std::vector<uint32_t> fresh;
    using Lines = std::vector<uint32_t>;

    const Thing* KindOf(uint32_t id) const { const Piece* q = p.all.Get(id); return q ? p.kinds.Find(q->type) : nullptr; }
    double Ground(double x, double z, double other) const { const double g = p.ground(x, z); return std::isfinite(g) ? g : other; }
    double Ground(const Piece& q) const { return Ground(q.at[0], q.at[2], q.at[1]); }
    double Rose(uint32_t id) const { const auto f = rose.find(id); return f == rose.end() ? 0 : f->second; }
    Lines At(uint32_t node) const { Lines v; for (const auto& [id, l] : p.all.All()) if (l.ends.size() == 2 && (l.ends[0] == node || l.ends[1] == node)) v.push_back(id); return v; }
    // what hangs together, by lines of ours that `is` picks
    std::vector<Lines> Groups(const std::function<bool(const Thing&)>& is) const {
        std::vector<Lines> out; std::set<uint32_t> left; for (uint32_t l : lines) if (const Thing* t = KindOf(l); t && is(*t)) left.insert(l);
        while (!left.empty()) {
            Lines g{ *left.begin() }; left.erase(left.begin());
            for (size_t i = 0; i < g.size(); i++) for (uint32_t e : Lines(p.all.Get(g[i])->ends)) for (auto o = left.begin(); o != left.end();) { const Lines& x = p.all.Get(*o)->ends; if (x[0] == e || x[1] == e) { g.push_back(*o); o = left.erase(o); } else ++o; }
            out.push_back(g);
        }
        return out;
    }
    std::set<uint32_t> Nodes(const Lines& g) const { std::set<uint32_t> n; for (uint32_t l : g) for (uint32_t e : p.all.Get(l)->ends) n.insert(e); return n; }
    bool Same(const Lines& g) const { double lo = 1e9, hi = -1e9; for (uint32_t n : Nodes(g)) { lo = std::min(lo, Rose(n)); hi = std::max(hi, Rose(n)); } return hi - lo < .05; }      // it came along as it was
    bool Fixed(uint32_t node, bool deep) const { for (uint32_t l : At(node)) if (!lines.count(l)) if (const Thing* t = KindOf(l); t && (deep ? t->depth > 0 : t->shape == Shape::road)) return true; return false; }      // something that did not move is joined here

    // ---- roads
    void Road(const Lines& g) {
        const std::set<uint32_t> nodes = Nodes(g); std::map<uint32_t, size_t> at; std::vector<double> y, was, old, up; std::vector<char> fixed; std::vector<Stretch> way;
        for (uint32_t n : nodes) {                                 // was: its height where it came from. old: at first the ground there
            const Piece& q = *p.all.Get(n); at[n] = y.size(); const bool stays = q.type != POINT || Fixed(n, false); const double from = q.at[1] - Rose(n);
            fixed.push_back(stays); y.push_back(stays ? q.at[1] : Ground(q)); was.push_back(from); old.push_back(stays ? from : from - (q.at[1] - Ground(q)));
        }
        for (uint32_t l : g) { const Piece& q = *p.all.Get(l); const Thing& t = *KindOf(l); way.push_back({ at[q.ends[0]], at[q.ends[1]], std::max(.05, Length(q, p.all)), t.grade > 0 ? t.grade * .98 : 1 }); }
        Grade(old, fixed, way); for (size_t i = 0; i < y.size(); i++) if (!fixed[i]) up.push_back(was[i] - old[i]);
        if (up.empty()) return;
        std::nth_element(up.begin(), up.begin() + (long)up.size() / 2, up.end()); const double raised = up[up.size() / 2]; for (size_t i = 0; i < y.size(); i++) if (!fixed[i]) y[i] += raised;      // what the player raised stays raised
        Grade(y, fixed, way); for (uint32_t n : nodes) if (!fixed[at[n]]) p.all.Edit(n)->at[1] = y[at[n]];
    }

    // ---- pipes
    // Takes out the points that only bent a straight pipe with the ground it lay on
    void Straighten(const Lines& g, bool drain) {
        for (uint32_t n : Nodes(g)) {
            const Piece* q = p.all.Get(n); if (!q || q->type != POINT || !q->more.keys.empty()) continue;
            const Lines two = At(n); if (two.size() != 2 || !lines.count(two[0]) || !lines.count(two[1])) continue;
            uint32_t one = two[0], next = two[1]; if (p.all.Get(one)->ends[1] != n) std::swap(one, next);
            const Piece l = *p.all.Get(one), m = *p.all.Get(next); if (l.type != m.type || l.layer != m.layer || l.plan != m.plan || l.state != m.state) continue;
            const size_t i = l.ends[1] == n ? 0 : 1, j = m.ends[0] == n ? 1 : 0; if (drain && (i || !j)) continue;
            const Piece &a = *p.all.Get(l.ends[i]), &b = *p.all.Get(m.ends[j]); if (a.id == b.id) continue;
            const double ux = b.at[0] - a.at[0], uz = b.at[2] - a.at[2], len = std::hypot(ux, uz), s = len > 0 ? ((q->at[0] - a.at[0]) * ux + (q->at[2] - a.at[2]) * uz) / (len * len) : -1; if (s <= 0 || s >= 1 || std::hypot(a.at[0] + ux * s - q->at[0], a.at[2] + uz * s - q->at[2]) > .02) continue;
            const Thing& t = *KindOf(one); const double ya = LineEnd(p.all, t, l, (int)i), yb = LineEnd(p.all, t, m, (int)j);
            if (!drain && std::fabs(q->at[1] - Ground(*q) - (ya - Ground(a)) * (1 - s) - (yb - Ground(b)) * s) > .1) continue;      // it was put at a depth of its own
            Piece* e = p.all.Edit(one); e->ends = i ? std::vector<uint32_t>{ b.id, a.id } : std::vector<uint32_t>{ a.id, b.id }; e->more.Set("y", i ? Array{ yb, ya } : Array{ ya, yb }); p.all.Remove(n); lines.erase(next);
        }
    }
    std::vector<Along> Samples(const Piece& l) const {
        const Piece &a = *p.all.Get(l.ends[0]), &b = *p.all.Get(l.ends[1]); const double m = Length(l, p.all); const int n = std::clamp((int)std::ceil(m - 1e-6), 1, 600); std::vector<Along> v;
        for (int i = 0; i <= n; i++) { const double s = (double)i / n, x = a.at[0] + (b.at[0] - a.at[0]) * s, z = a.at[2] + (b.at[2] - a.at[2]) * s; Along w{}; w.x = x; w.z = z; w.ground = Ground(x, z, v.empty() ? a.at[1] : v.back().ground); v.push_back(w); }
        return v;
    }
    void Lay(uint32_t line, std::vector<Along> v) {                // v: where it should lie, every metre from end to end
        const std::vector<size_t> keep = Bends(v); { Piece* e = p.all.Edit(line); e->more.Set("y", Array{ v.front().y, v.back().y }); }
        std::vector<Along> at; for (size_t i : keep) if (i && i + 1 < v.size()) at.push_back(v[i]);
        for (uint32_t i : Bend(p, line, at)) { fresh.push_back(i); if (p.all.Get(i)->ends.size() == 2) lines.insert(i); }
    }
    void Pipe(uint32_t line) {
        const Piece l = *p.all.Get(line); const Thing& t = *KindOf(line); std::vector<Along> v = Samples(l); const double a = LineEnd(p.all, t, l, 0) - v.front().ground, b = LineEnd(p.all, t, l, 1) - v.back().ground, n = (double)v.size() - 1;
        for (size_t i = 0; i < v.size(); i++) v[i].y = v[i].ground + a + (b - a) * (double)i / n;
        Lay(line, v);
    }

    // ---- drains
    struct Flow { std::map<uint32_t, std::vector<Along>> way; std::map<uint32_t, double> level; double deep = 0; };
    Flow Run(const Lines& g, double under, bool back) const {      // from the upper ends down. back: the other way round
        Flow f; std::map<uint32_t, Lines> out; std::map<uint32_t, int> coming; std::map<uint32_t, double> in; std::vector<uint32_t> ready;
        for (uint32_t l : g) { const Lines& e = p.all.Get(l)->ends; out[e[back]].push_back(l); coming[e[!back]]++; }
        for (const auto& [n, v] : out) if (!coming.count(n)) ready.push_back(n);
        while (!ready.empty()) {
            const uint32_t n = ready.back(); ready.pop_back(); const Piece& q = *p.all.Get(n); double y = Ground(q) + under; if (in.count(n)) y = std::min(y, in[n]);
            if (q.type == POINT && Fixed(n, true)) y = q.at[1];
            f.level[n] = y; if (!out.count(n)) continue;
            for (uint32_t l : out[n]) {
                Piece c = *p.all.Get(l); if (back) std::swap(c.ends[0], c.ends[1]);
                const Thing& t = *KindOf(l); const Piece& to = *p.all.Get(c.ends[1]); std::vector<Along> v = Samples(c); const double each = Length(c, p.all) / ((double)v.size() - 1); v[0].y = y;
                if (q.type != POINT && to.type != POINT) {         // straight, from one manhole to the next
                    const double end = std::min(v.back().ground + under, y - t.fall * Length(c, p.all)); for (size_t i = 1; i < v.size(); i++) v[i].y = y + (end - y) * (double)i / ((double)v.size() - 1);
                } else for (size_t i = 1; i < v.size(); i++) v[i].y = std::min(v[i].ground + under, v[i - 1].y - t.fall * each);
                f.deep += std::max(0., v.back().ground - v.back().y); const double end = v.back().y; f.way[l] = v; in[to.id] = in.count(to.id) ? std::min(in[to.id], end) : end; if (!--coming[to.id]) ready.push_back(to.id);
            }
        }
        for (auto& [l, v] : f.way) { const uint32_t to = p.all.Get(l)->ends[!back]; if (p.all.Get(to)->type == POINT && f.level.count(to)) v.back().y = f.level[to]; }      // pipes meet at one height. Into a manhole each may drop
        return f;
    }
    void Drain(Lines g) {
        if (Same(g)) return;
        Straighten(g, true); g.erase(std::remove_if(g.begin(), g.end(), [&](uint32_t l) { return !p.all.Get(l); }), g.end());
        double under = -1e9; bool chain = true; for (uint32_t l : g) for (int e = 0; e < 2; e++) under = std::max(under, LineEnd(p.all, *KindOf(l), *p.all.Get(l), e) - Ground(*p.all.Get(p.all.Get(l)->ends[(size_t)e])));      // where it lay the least deep is how deep it was meant to be
        for (uint32_t n : Nodes(g)) { int k = 0; for (uint32_t l : g) for (uint32_t e : p.all.Get(l)->ends) k += e == n; chain &= k <= 2 && !Fixed(n, true); }
        Flow f = Run(g, under, false); if (f.way.size() < g.size()) return;      // it runs in a circle
        if (chain) if (Flow o = Run(g, under, true); o.way.size() == g.size() && o.deep < f.deep - .5) { f = o; for (uint32_t l : g) { Piece* e = p.all.Edit(l); std::swap(e->ends[0], e->ends[1]); } }      // the ground falls the other way here
        for (const auto& [n, y] : f.level) if (p.all.Get(n)->type == POINT) p.all.Edit(n)->at[1] = y;
        for (const auto& [l, v] : f.way) Lay(l, v);
    }
};
}

std::vector<uint32_t> Fit(Pen& p, const std::vector<uint32_t>& ids, const std::map<uint32_t, double>& rose) {
    Fitting f{ p, rose, {}, {} }; const std::set<uint32_t> asked(ids.begin(), ids.end());
    for (const auto& [id, l] : p.all.All()) if (l.ends.size() == 2 && l.state == State::planned && (rose.count(l.ends[0]) || rose.count(l.ends[1]))) if (const Thing* t = p.kinds.Find(l.type); t && (t->shape == Shape::road || t->depth > 0)) f.lines.insert(id);
    for (const auto& g : f.Groups([](const Thing& t) { return t.shape == Shape::road; })) if (!f.Same(g)) f.Road(g);
    for (const auto& g : f.Groups([](const Thing& t) { return t.shape != Shape::road && t.fall > 0; })) f.Drain(g);
    std::vector<uint32_t> pipes; for (uint32_t l : f.lines) if (const Thing* t = f.KindOf(l); t && t->shape != Shape::road && t->fall <= 0) pipes.push_back(l);
    if (!pipes.empty()) f.Straighten(pipes, false);
    for (uint32_t l : pipes) if (p.all.Get(l)) f.Pipe(l);
    std::vector<uint32_t> now; for (uint32_t i : ids) if (p.all.Get(i)) now.push_back(i);
    if (!asked.empty()) for (uint32_t i : f.fresh) if (p.all.Get(i)) now.push_back(i);
    return now;
}
}
