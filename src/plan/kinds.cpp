#include "kinds.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace plan {
static bool Id(const std::string& s) { return !s.empty() && s.size() < 48 && std::all_of(s.begin(), s.end(), [](unsigned char c) { return isalnum(c) || c == '.' || c == '_' || c == '-'; }); }
static bool Color(const std::string& s, unsigned* out) {
    if (s.size() != 7 || s[0] != '#') return false;
    char* end = nullptr; *out = (unsigned)strtoul(s.c_str() + 1, &end, 16); return !*end;
}
unsigned Catalog::Next() { static unsigned n = 0; return ++n; }
static bool Path(const std::string& s) { const size_t cut = s.find('/'); return Id(s.substr(0, cut)) && (cut == std::string::npos || Id(s.substr(cut + 1))); }
bool Catalog::Tell(Tab t, std::string* why) {
    if (!Path(t.id) || t.title.empty() || !std::isfinite(t.order)) { if (why) *why = "a tab needs an id such as \"power\" or \"power/supports\", and a title"; return false; }
    changes = Next(); for (Tab& o : tabs) if (o.id == t.id) { o = std::move(t); return true; }
    tabs.push_back(std::move(t)); return true;
}
bool Catalog::Under(const std::string& type, const std::vector<std::string>& v, std::string* why) {
    for (const std::string& s : v) if (!Path(s)) { if (why) *why = type + ": \"" + s + "\" is no place in the menu. It should read \"power/supports\""; return false; }
    if (const auto i = at.find(type); i != at.end()) { things[i->second].tabs = v; changes = Next(); return true; }
    if (why) *why = type + ": there is no kind of that name yet"; return false;
}
static bool ReadUse(const std::string& s, Use* u) {
    std::istringstream in(s); std::string per, more; u->per_metre = false;
    if (!(in >> u->item >> u->amount) || !Id(u->item) || !std::isfinite(u->amount) || u->amount < 0) return false;
    if (in >> per) { if (per != "m" || in >> more) return false; u->per_metre = true; }
    return true;
}
static bool ReadOption(const std::string& s, Option* o) {
    std::vector<std::string> v; std::string part; std::istringstream in(s + ","); while (std::getline(in, part, ',')) { const size_t a = part.find_first_not_of(' '), b = part.find_last_not_of(' '); v.push_back(a == std::string::npos ? "" : part.substr(a, b - a + 1)); }
    if (v.size() != 7) return false;
    double n[4]; for (int i = 0; i < 4; i++) { char* end = nullptr; n[i] = std::strtod(v[(size_t)i + 3].c_str(), &end); if (v[(size_t)i + 3].empty() || *end) return false; }
    *o = { v[0], v[1], v[2], n[0], n[1], n[2], n[3] }; return true;
}
const Thing* Catalog::Find(const std::string& type) const { const auto i = at.find(type); return i == at.end() ? nullptr : &things[i->second]; }

bool Catalog::Tell(Thing t, std::string* why) {
    auto no = [&](const char* w) { if (why) *why = (t.type.empty() ? std::string("a kind") : t.type) + " " + w; return false; };
    if (!Id(t.type)) return no("needs a type: letters, numbers, dots and dashes, under 48 of them");
    if (t.title.empty()) return no("needs a title");
    if (!Id(t.layer) || t.layer.size() >= 24) return no("needs a section, under 24 letters");
    for (double v : { t.w, t.l, t.h, t.step }) if (!std::isfinite(v) || v < 0 || v > 1000) return no("has a size that is below 0, over 1000 or not a number");
    if (t.shape == Shape::thing && (t.w <= 0 || t.l <= 0)) return no("needs a width and a length");
    if (t.shape != Shape::thing && t.w <= 0) return no("needs a width");
    if (t.on_top) t.spread = true;
    if (t.spread && t.shape != Shape::thing) return no("is drawn from corner to corner, so it has to be a thing");
    if (t.upright && (t.shape != Shape::line || t.join || t.h < .1)) return no("stands upright, so it has to be a line without join, and with a height");
    if (t.cover) t.on_wall = true;
    if (t.run && (t.shape != Shape::line || t.join || t.upright)) return no("runs along walls, so it has to be a line without join, and not upright");
    for (const std::string& s : t.tabs) if (!Path(s)) return no("has a place in the menu that should read \"power/supports\"");
    if (t.opening + t.on_wall + t.on_ceiling + t.spread > 1 || ((t.opening || t.on_wall || t.on_ceiling) && t.shape != Shape::thing)) return no("can only be one of these: an opening, on a wall, on a ceiling, or drawn from corner to corner");
    if (t.spread) for (const char* key : { "length", "width" }) if (std::none_of(t.options.begin(), t.options.end(), [&](const Option& o) { return o.key == key; })) { const double v = *key == 'w' ? t.w : t.l; t.options.insert(t.options.begin(), { key, *key == 'w' ? "Width" : "Length", "m", std::min(.5, v), std::max(60., v), .25, v }); }
    for (const Option& o : t.options) if (!Id(o.key) || o.title.empty() || !std::isfinite(o.least + o.most + o.step + o.usual) || o.step <= 0 || o.least > o.usual || o.usual > o.most) return no("has an option that needs a key, a title, a step, and its usual value between the least and the most");
    changes = Next(); if (const auto i = at.find(t.type); i != at.end()) { things[i->second] = std::move(t); return true; }
    LayerOf(t.layer); at[t.type] = things.size(); things.push_back(std::move(t)); return true;
}

bool Catalog::Tell(Layer l, std::string* why) {
    if (!Id(l.id) || l.id.size() >= 24 || l.title.empty()) { if (why) *why = "a section needs an id under 24 letters, and a title"; return false; }
    for (Layer& o : layers) if (o.id == l.id) { o = std::move(l); return true; }
    layers.push_back(std::move(l)); return true;
}
bool Catalog::Read(const std::string& text, const std::string& from, std::vector<std::string>* wrong, const std::string& folder) {
    Data d; std::string why; auto bad = [&](const std::string& w) { if (wrong) wrong->push_back(from + ": " + w); };
    if (!Parse(text, &d, &why)) { bad(why); return false; }
    for (const Table* t : d.All("section")) {
        Layer l{ t->Text("id"), t->Text("title"), 0, nullptr };
        if (!Id(l.id) || l.id.size() >= 24 || l.title.empty() || !Color(t->Text("color"), &l.color)) { bad("a [[section]] needs an id, a title and a color such as \"#2864dc\""); continue; }
        Tell(l, nullptr);
    }
    for (const Table* t : d.All("tab")) if (!Tell(Tab{ t->Text("id"), t->Text("title"), t->Number("order", 500) }, &why)) bad(why);
    for (const Table* t : d.All("kind")) {
        Thing k; k.from = from; k.type = t->Text("type"); k.title = t->Text("title"); k.about = t->Text("about"); k.layer = t->Text("section"); k.link = t->Text("link"); k.model = t->Text("model"); if (!k.model.empty() && !folder.empty()) k.model = folder + "/" + k.model; k.solid = t->Text("solid"); if (!k.solid.empty() && !folder.empty()) k.solid = folder + "/" + k.solid;
        const std::string shape = t->Text("shape", "thing"); k.shape = shape == "line" ? Shape::line : shape == "road" ? Shape::road : Shape::thing;
        if (shape != "thing" && shape != "line" && shape != "road") { bad(k.type + ": shape is \"thing\", \"line\" or \"road\""); continue; }
        const std::vector<double> size = t->Numbers("size"); if (size.size() != 3) { bad(k.type + ": needs size = [wide, long, high]"); continue; }
        k.w = size[0]; k.l = size[1]; k.h = size[2]; k.free = t->Flag("free"); k.hidden = t->Flag("hidden");
        k.step = t->Number("step"); const std::string color = t->Text("color"), on = t->Text("on"); if (!color.empty() && !Color(color, &k.color)) { bad(k.type + ": its color should read like \"#2864dc\""); continue; }
        k.spread = t->Flag("spread"); k.upright = t->Flag("upright"); k.opening = on == "opening"; k.on_wall = on == "wall"; k.on_ceiling = on == "ceiling"; k.on_top = on == "top"; k.cover = on == "side"; k.run = t->Flag("run"); k.tabs = t->Texts("tabs");
        if (!on.empty() && !k.opening && !k.on_wall && !k.on_ceiling && !k.on_top && !k.cover) { bad(k.type + ": on is \"wall\", \"side\", \"opening\", \"ceiling\" or \"top\""); continue; }
        bool set = true; for (const std::string& s : t->Texts("options")) { Option o; if (ReadOption(s, &o)) k.options.push_back(o); else { bad(k.type + ": \"" + s + "\" in options should read \"key, Title, unit, least, most, step, usual\""); set = false; } } if (!set) continue;
        bool ok = true; for (const std::string& s : t->Texts("needs")) { Use u; if (ReadUse(s, &u)) k.uses.push_back(u); else { bad(k.type + ": \"" + s + "\" in needs should read \"item amount\" or \"item amount m\""); ok = false; } }
        if (ok && !Tell(k, &why)) bad(why);
    }
    for (const Table* t : d.All("bar")) {
        Row_ r{ t->Text("id"), t->Text("title"), {} }; if (!Id(r.id) || r.title.empty() || t->Texts("slots").empty() || t->Texts("slots").size() > 9) { bad("a [[bar]] needs an id, a title and one to nine slots"); continue; }
        for (const std::string& s : t->Texts("slots")) r.slots.push_back({ "", s, "", 0 });
        std::erase_if(rows, [&](const Row_& o) { return o.id == r.id; }); rows.push_back(std::move(r));
    }
    if (const Table* t = d.One("items")) for (const auto& [id, v] : t->keys) {
        const Array* a = std::get_if<Array>(&v.v); const std::string* title = a && a->size() == 2 ? std::get_if<std::string>(&(*a)[0].v) : nullptr; const double* price = title ? std::get_if<double>(&(*a)[1].v) : nullptr;
        if (!price || !std::isfinite(*price) || *price < 0) { bad(id + ": an item is written as id = [\"Name\", price]"); continue; }
        items[id] = { *title, *price };
    }
    return true;
}

const Layer& Catalog::LayerOf(const std::string& id) {
    for (const Layer& l : layers) if (l.id == id) return l;
    std::string title = id; if (!title.empty()) title[0] = (char)toupper((unsigned char)title[0]);
    layers.push_back({ id, title, 0x5A5040, nullptr }); return layers.back();
}
unsigned Catalog::Paint(const Piece& p) { const Thing* t = Find(p.type); return t && t->color ? t->color : LayerOf(p.layer).color; }
std::string Catalog::Title(const std::string& item) const { const auto i = items.find(item); return i == items.end() ? item : i->second.title; }
double Catalog::Price(const std::string& item) const { const auto i = items.find(item); return i == items.end() ? -1 : i->second.price; }

double Set(const Thing& t, const Piece& p, const std::string& key) {
    for (const Option& o : t.options) if (o.key == key) { const double v = p.more.Number(key, o.usual); return std::isfinite(v) ? std::clamp(v, o.least, o.most) : o.usual; }
    return 0;
}
Size Extent(const Thing& t, const Piece& p) {
    Size s{ t.w, t.l, t.h }; for (const Option& o : t.options) if (double* v = o.key == "width" ? &s.w : o.key == "length" ? &s.l : o.key == "height" ? &s.h : nullptr) if (const double n = Set(t, p, o.key); n > 0) *v = n;
    return s;
}
double Wide(const Thing& t, const Piece& p) { const double w = Set(t, p, "width"); return w > 0 ? w : t.w; }
double Length(const Piece& p, const Pieces& all) {
    if (p.ends.size() != 2) return 0;
    const auto a = all.All().find(p.ends[0]), b = all.All().find(p.ends[1]); if (a == all.All().end() || b == all.All().end()) return 0;
    return std::hypot(a->second.at[0] - b->second.at[0], a->second.at[2] - b->second.at[2]);
}
double Long(const Thing& t, const Piece& p, const Pieces& all) {
    const Piece *a = p.ends.size() == 2 ? all.Get(p.ends[0]) : nullptr, *b = a ? all.Get(p.ends[1]) : nullptr; const double m = Length(p, all); return t.run && b ? std::hypot(m, a->at[1] - b->at[1]) : m;
}
std::vector<Need> Catalog::Needs(const Piece& p, const Pieces& all) const {
    const Thing* t = Find(p.type); if (!t) return {};
    if (t->asks) return t->asks(p);
    std::vector<Need> out; const double m = Long(*t, p, all);
    for (const Use& u : t->uses) out.push_back({ u.item, u.per_metre ? u.amount * m : u.amount });
    return out;
}
}
