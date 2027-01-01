// The plan of the open map and all that goes with it: files, kinds from every mod, prices, and what the player has switched on
#pragma once
#include "../sdk/planner.h"
#include "../third_party/modloader/modloader.h"
#include "plan/edit.h"
#include "plan/sheet.h"
#include "plan/sites.h"
#include <map>
#include <set>
#include <string>
#include <vector>

namespace host {
extern const char* const MOD;
extern const MLApi* ml;
extern plan::Pieces pieces; extern plan::Catalog kinds; extern plan::History history;
extern std::string map, title, drawing;                            // map: "" when none is open. drawing: new pieces go on this one
extern std::set<std::string> hidden, hidden_drawings;              // layers, tabs of the menu in 3D ("exterior/doors") and drawings that are switched off, on the map and in the world
extern bool holograms, cage, controls_board, controls_world, controls_build, no_trees; extern uintptr_t site;      // no_trees: out of sight while the board is open or one builds in 3D
extern plan::Sheets sheets; extern std::set<std::string> hidden_sheets;      // from other mods: what their customers want. Those one has hidden, which is kept
extern std::set<uint32_t> taken;                                   // pieces another mod draws itself
extern double me[3];
extern plan::Ground ground;
extern std::map<std::string, plan::Table> settings;                 // what the player set for each kind, for the next ones of it
extern std::map<std::string, std::vector<std::string>> own_bars;   // the hot bars the player changed: the kinds on them
extern double seen_from[3];                                        // where the picture is made from: the player, or the eye while building in 3D

void Start(const std::string& folder);                             // the mod's own folder
void Site(uintptr_t site);                                         // a map opened, or the main menu did
void Tick(uintptr_t site);
void Trees();                                                      // shows or hides them
void ViewChanged();                                                // something in hidden, holograms or drawing: it is kept too
plan::Pen Pen();
const plan::Thing* KindOf(const plan::Piece& p);
bool Shown(const plan::Piece& p);
std::set<std::string> Drawings();
std::string Home();                                                // where plans and blueprints are kept, "" when not known yet

struct Line { std::string item, title; double amount, cost; };     // cost below 0: nobody knows its price
std::vector<Line> Materials(const std::string& drawing);           // of what is still to be built. "" for all
double Price(const std::string& item);
void PriceFrom(double (*fn)(const char*));
bool Tell(const PlanKind& k, std::string* why);
bool Section(const PlanSection& s, std::string* why);
bool Form(const PlanForm& f, std::string* why);
bool Climb(const PlanClimb& c, std::string* why);
bool Tab(const plan::Tab& t, std::string* why);
bool Trench(const std::string& type, double depth); double TrenchOf(const std::string& type);      // how deep its trench is, 0: it lies in none
bool Under(const std::string& type, const std::string& paths, std::string* why);
double Option(const PlanPiece& p, const char* key);                // as the player has it on this piece, or on the one being drawn
const std::vector<plan::Warning>& Warnings();                      // Planner's own and what each section's mod found. Worked out again after a change
void Warn(uint32_t id, const char* text);
bool Try(const std::string& who, const char* what, const std::function<void()>& f);      // runs what another mod gave us. false: it failed, and the log says so once
void Fill(const plan::Piece& p, PlanPiece* out);

struct Print { std::string name, file, from; };                    // from: the mod it came with, "" for the player's own
std::vector<Print> Blueprints();
bool Keep(const std::string& name, const std::string& text, std::string* why);
bool Forget(const Print& p);
}
