// Faces for Planner's own parts, in their own space: x to the left, y up, z forward
#pragma once
#include "../../sdk/planner.h"
#include <cmath>

namespace own {
struct Faces {
    PlanFace* out; int most, n = 0;
    void Quad(PlanPoint a, PlanPoint b, PlanPoint c, PlanPoint d) { if (n < most) out[n++] = { { a, b, c, d } }; }
    void Up(double x0, double x1, double y0, double y1, double z) { if (x1 - x0 > .001 && y1 - y0 > .001) Quad({ x0, y0, z }, { x1, y0, z }, { x1, y1, z }, { x0, y1, z }); }      // faces z
    void Across(double z0, double z1, double y0, double y1, double x) { Quad({ x, y0, z0 }, { x, y0, z1 }, { x, y1, z1 }, { x, y1, z0 }); }                                          // faces x
    void Level(double x0, double x1, double z0, double z1, double y) { Quad({ x0, y, z0 }, { x0, y, z1 }, { x1, y, z1 }, { x1, y, z0 }); }
    void Box(double x0, double x1, double y0, double y1, double z0, double z1) { Up(x0, x1, y0, y1, z0); Up(x0, x1, y0, y1, z1); Across(z0, z1, y0, y1, x0); Across(z0, z1, y0, y1, x1); Level(x0, x1, z0, z1, y1); }
    void Ring(double x0, double x1, double y0, double y1, double by, double z) { Up(x0, x0 + by, y0, y1, z); Up(x1 - by, x1, y0, y1, z); Up(x0 + by, x1 - by, y0, y0 + by, z); Up(x0 + by, x1 - by, y1 - by, y1, z); }      // a frame
};
int OpeningFaces(const PlannerApi* api, const PlanPiece* p, PlanFace* out, int most);      // doors and windows, in openings.cpp
int StairFaces(const PlannerApi* api, const PlanPiece* p, PlanFace* out, int most);        // in stairs.cpp
int StairFlights(const PlannerApi* api, const PlanPiece* p, PlanFlight* out, int most);
int StairLandings(const PlannerApi* api, const PlanPiece* p, PlanLanding* out, int most);
int StairFacts(const PlannerApi* api, const PlanPiece* p, PlanFact* out, int most);
int StairNeeds(const PlannerApi* api, const PlanPiece* p, PlanNeed* out, int most);
const char* StairWrong(const PlannerApi* api, const PlanPiece* p);                         // null: nothing
}
