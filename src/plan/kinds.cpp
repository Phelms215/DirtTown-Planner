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
static bool ReadUse(const std::string& s, Use* u) {
    std::istringstream in(s); std::string per, more; u->per_metre = false;
    if (!(in >> u->item >> u->amount) || !Id(u->item) || !std::isfinite(u->amount) || u->amount < 0) return false;
    if (in >> per) { if (per != "m" || in >> more) return false; u->per_metre = true; }
    return true;
}
const Thing* Catalog::Find(const std::string& type) const { for (const Thing& t : things) if (t.type == type) return &t; return nullptr; }

bool Catalog::Tell(Thing t, std::string* why) {
    auto no = [&](const char* w) { if (why) *why = (t.type.empty() ? std::string("a kind") : t.type) + " " + w; return false; };
    if (!Id(t.type)) return no("needs a type: letters, numbers, dots and dashes, under 48 of them");
    if (t.title.empty()) return no("needs a title");
    if (!Id(t.layer) || t.layer.size() >= 24) return no("needs a layer, under 24 letters");
    for (double v : { t.w, t.l, t.h, t.reach, t.depth, t.high, t.grade, t.fall, t.step, t.apart, t.hang }) if (!std::isfinite(v) || v < 0 || v > 1000) return no("has a size that is below 0, over 1000 or not a number");
    if (t.shape == Shape::thing && (t.w <= 0 || t.l <= 0)) return no("needs a width and a length");
    if (t.shape != Shape::thing && t.w <= 0) return no("needs a width");
    if (t.depth > 0 && t.high > 0) return no("cannot be buried and hang in the air");
    for (Thing& o : things) if (o.type == t.type) { o = std::move(t); return true; }
    LayerOf(t.layer); things.push_back(std::move(t)); return true;
}

bool Catalog::Read(const std::string& text, const std::string& from, std::vector<std::string>* wrong, const std::string& folder) {
    Data d; std::string why; auto bad = [&](const std::string& w) { if (wrong) wrong->push_back(from + ": " + w); };
    if (!Parse(text, &d, &why)) { bad(why); return false; }
    for (const Table* t : d.All("layer")) {
        Layer l{ t->Text("id"), t->Text("title"), 0 };
        if (!Id(l.id) || l.id.size() >= 24 || l.title.empty() || !Color(t->Text("color"), &l.color)) { bad("a [[layer]] needs an id, a title and a color such as \"#2864dc\""); continue; }
        const auto o = std::find_if(layers.begin(), layers.end(), [&](const Layer& x) { return x.id == l.id; });
        if (o != layers.end()) *o = l; else layers.push_back(l);
    }
    for (const Table* t : d.All("kind")) {
        Thing k; k.from = from; k.type = t->Text("type"); k.title = t->Text("title"); k.about = t->Text("about"); k.layer = t->Text("layer"); k.ends = t->Text("ends"); k.link = t->Text("link"); k.model = t->Text("model"); if (!k.model.empty() && !folder.empty()) k.model = folder + "/" + k.model;
        const std::string shape = t->Text("shape", "thing"); k.shape = shape == "line" ? Shape::line : shape == "road" ? Shape::road : Shape::thing;
        if (shape != "thing" && shape != "line" && shape != "road") { bad(k.type + ": shape is \"thing\", \"line\" or \"road\""); continue; }
        const std::vector<double> size = t->Numbers("size"); if (size.size() != 3) { bad(k.type + ": needs size = [wide, long, high]"); continue; }
        k.w = size[0]; k.l = size[1]; k.h = size[2]; k.free = t->Flag("free"); k.hidden = t->Flag("hidden");
        k.reach = t->Number("reach"); k.depth = t->Number("depth"); k.high = t->Number("high"); k.grade = t->Number("grade"); k.fall = t->Number("fall"); k.step = t->Number("step"); k.wires = (int)std::clamp(t->Number("wires", 1), 1., 12.); k.apart = t->Number("apart"); k.hang = t->Number("hang");
        bool ok = true; for (const std::string& s : t->Texts("needs")) { Use u; if (ReadUse(s, &u)) k.uses.push_back(u); else { bad(k.type + ": \"" + s + "\" in needs should read \"item amount\" or \"item amount m\""); ok = false; } }
        if (ok && !Tell(k, &why)) bad(why);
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
    layers.push_back({ id, title, 0x5A5040 }); return layers.back();
}
std::string Catalog::Title(const std::string& item) const { const auto i = items.find(item); return i == items.end() ? item : i->second.title; }
double Catalog::Price(const std::string& item) const { const auto i = items.find(item); return i == items.end() ? -1 : i->second.price; }

bool Joins(const std::string& ends, const std::string& type) { std::istringstream in(ends); std::string one; while (in >> one) if (type.rfind(one, 0) == 0) return true; return false; }
double Hang(const Thing& line, const Thing* on) { return on && on->hang > 0 ? on->hang : line.high; }
double Length(const Piece& p, const Pieces& all) {
    if (p.ends.size() != 2) return 0;
    const auto a = all.All().find(p.ends[0]), b = all.All().find(p.ends[1]); if (a == all.All().end() || b == all.All().end()) return 0;
    return std::hypot(a->second.at[0] - b->second.at[0], a->second.at[2] - b->second.at[2]);
}
std::vector<Need> Catalog::Needs(const Piece& p, const Pieces& all) const {
    const Thing* t = Find(p.type); if (!t) return {};
    if (t->asks) return t->asks(p);
    std::vector<Need> out; const double m = Length(p, all);
    for (const Use& u : t->uses) out.push_back({ u.item, u.per_metre ? u.amount * m : u.amount });
    return out;
}
}
