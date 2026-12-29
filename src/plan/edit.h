// What a player does to a plan, as whole steps: stand something up, string a line, lay a road or pipe, move and turn a selection.
#pragma once
#include "layout.h"

namespace plan {
struct Pen { Pieces& all; const Catalog& kinds; const Ground& ground; std::string drawing; };

uint32_t Stand(Pen& p, const Thing& t, const Spot& s);             // the one that is there already, when there is one on this very spot
uint32_t String(Pen& p, const Thing& line, uint32_t a, uint32_t b, std::string* why);
int StandRow(Pen& p, const Thing& t, const std::vector<Spot>& row, std::string* why);      // with the line its kind has between them. Returns how many stand
int Lay(Pen& p, const Thing& t, const Course& c);                  // a road or a buried pipe. Returns how many stretches
int StandPad(Pen& p, const Thing& t, const std::vector<Spot>& spots);      // flat things side by side, all at one height: that of the pad they touch, or half in and half out of the ground
std::vector<uint32_t> Bend(Pen& p, uint32_t line, const std::vector<Along>& at);      // puts points in a line. Returns the new points and stretches, a point first
uint32_t Split(Pen& p, uint32_t line, double x, double z);         // puts a point in a line, for another to join it there
Dot Middle(const Pieces& all, const std::vector<uint32_t>& ids);
// Moves and turns pieces about their middle. Each keeps its height over the ground, and lines follow their ends. Returns the pieces it is now: a pipe may get more bends, or fewer
std::vector<uint32_t> Shift(Pen& p, const std::vector<uint32_t>& ids, double dx, double dz, float turn);
void Sink(Pen& p, const std::vector<uint32_t>& ids, double up);    // raises them, or lowers them when it is below 0. Pipes that join there come along. Wires hang from their poles and stay
std::vector<uint32_t> Run(const Pen& p, uint32_t line);            // all of the road, pipe or wire this stretch belongs to, and the poles a wire hangs on
std::string Print(const Pen& p, const std::vector<uint32_t>& ids, double x, double z);      // a blueprint that knows how each lies to the ground
std::vector<uint32_t> Rest(Pen& p, const std::vector<uint32_t>& ids);      // brings what was pasted at no height down on the ground. Returns the pieces it is now
std::vector<uint32_t> Fit(Pen& p, const std::vector<uint32_t>& ids, const std::map<uint32_t, double>& rose);      // in fit.cpp: lays roads and pipes again on the ground they came to. rose: how far each piece went up or down
float TurnStep(const Pen& p, const std::vector<uint32_t>& ids);    // 15 degrees, or a quarter turn when something in it sits on the grid
}
