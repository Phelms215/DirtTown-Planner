#include "tabs.h"
#include <algorithm>
#include <cctype>

namespace plan {
static const char* const MORE = "/more";
static std::vector<std::string> Places(const Thing& t) {
    std::vector<std::string> v; for (const std::string& s : t.tabs) { const std::string p = s.find('/') == std::string::npos ? s + MORE : s; if (std::find(v.begin(), v.end(), p) == v.end()) v.push_back(p); }
    if (v.empty()) v.push_back(t.layer + MORE);
    return v;
}
std::string Place(const Thing& t) { return Places(t).front(); }
std::vector<Group> Menu(const Catalog& c) {
    auto Known = [&](const std::string& id) -> const Tab* { for (const Tab& t : c.Tabs()) if (t.id == id) return &t; return nullptr; };
    auto Order = [&](const std::string& id) { const Tab* t = Known(id); return t ? t->order : id.size() > 5 && id.ends_with(MORE) ? 1000. : 500.; };
    auto Plain = [](std::string s) { for (char& ch : s) if (ch == '_' || ch == '-' || ch == '.') ch = ' '; if (!s.empty()) s[0] = (char)toupper((unsigned char)s[0]); return s; };
    std::vector<Group> v;
    for (const Thing& t : c.All()) if (!t.hidden) for (const std::string& path : Places(t)) {
        const std::string id = path.substr(0, path.find('/')), rest = path.substr(id.size() + 1);
        auto g = std::find_if(v.begin(), v.end(), [&](const Group& o) { return o.id == id; });
        if (g == v.end()) {
            std::string title = Plain(id); if (const Tab* k = Known(id)) title = k->title; else for (const Layer& l : c.Layers()) if (l.id == id) title = l.title;
            g = v.insert(v.end(), { id, title, {} });
        }
        auto s = std::find_if(g->subs.begin(), g->subs.end(), [&](const Sub& o) { return o.path == path; });
        if (s == g->subs.end()) { const Tab* k = Known(path); s = g->subs.insert(g->subs.end(), { path, k ? k->title : rest == "more" ? "All" : Plain(rest), {} }); }
        s->types.push_back(t.type);
    }
    std::stable_sort(v.begin(), v.end(), [&](const Group& a, const Group& b) { return Order(a.id) < Order(b.id); });
    for (Group& g : v) {
        std::stable_sort(g.subs.begin(), g.subs.end(), [&](const Sub& a, const Sub& b) { return Order(a.path) < Order(b.path); });
        if (g.subs.size() > 1 && g.subs.back().path.ends_with(MORE) && !Known(g.subs.back().path)) g.subs.back().title = "More";
    }
    return v;
}
}
