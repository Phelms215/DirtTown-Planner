// What a player does to a plan, as whole steps: stand something up, join two with a line, lay a line or road along a way, move and turn a selection.
#pragma once
#include "layout.h"

namespace plan {
struct Pen { Pieces& all; const Catalog& kinds; const Ground& ground; std::string drawing; Table set = {}; bool own = false; };      // set: the options the player chose for what is in hand. own: the height among them is to stay, also of stairs below a floor

uint32_t Stand(Pen& p, const Thing& t, const Spot& s, std::string* why = nullptr);             // the one that is there already, when there is one on this very spot
uint32_t String(Pen& p, const Thing& line, uint32_t a, uint32_t b, std::string* why);
int StandRow(Pen& p, const Thing& t, const std::vector<Spot>& row, std::string* why);      // with the line its kind has between them. Returns how many stand
int Lay(Pen& p, const Thing& t, const Course& c);                  // Returns how many stretches
int StandPad(Pen& p, const Thing& t, const std::vector<Spot>& spots, std::string* why = nullptr);      // flat things side by side, all at one height: that of the pad they touch, or half in and half out of the ground
uint32_t Split(Pen& p, uint32_t line, double x, double z);         // puts a point in a line, for another to join it there
Dot Middle(const Pieces& all, const std::vector<uint32_t>& ids);
// Moves and turns pieces about their middle. Each keeps its height over the ground, and lines follow their ends. Returns the pieces it is now
std::vector<uint32_t> Shift(Pen& p, const std::vector<uint32_t>& ids, double dx, double dz, float turn);
void Sink(Pen& p, const std::vector<uint32_t>& ids, double up);    // raises them, or lowers them when it is below 0. The points of a line come along, what stands at its ends stays
std::vector<uint32_t> Run(const Pen& p, uint32_t line);            // all of the line or road this stretch belongs to, and the things it joins
std::string Print(const Pen& p, const std::vector<uint32_t>& ids, double x, double z);      // a blueprint that knows how each lies to the ground
std::vector<uint32_t> Rest(Pen& p, const std::vector<uint32_t>& ids);      // brings what was pasted at no height down on the ground. Returns the pieces it is now
void Fit(Pen& p, const std::map<uint32_t, double>& rose);         // in fit.cpp: has the mods level their lines and roads again on the ground they came to. rose: how far each piece went up or down
float TurnStep(const Pen& p, const std::vector<uint32_t>& ids);    // 15 degrees, or a quarter turn when something in it sits on the grid
}
