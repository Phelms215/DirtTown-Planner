// Writes the game's .mesh files (DIGM v2) for holograms: bars, and frames one looks through
#pragma once
#include <string>
#include <vector>

namespace plan {
struct Bar { double a[3], b[3], r; };
std::string Mesh(const std::vector<Bar>& bars, unsigned color);    // 0xRRGGBB
struct Face { double p[4][3]; };                                  // seen from both sides
std::string Mesh(const std::vector<Face>& faces, unsigned color);
std::vector<Face> Box(double w, double l, double h);              // the sides and the top of the same box
std::vector<Bar> Frame(double w, double l, double h);              // the edges of a box that stands on the ground, and a cross at its middle
struct Triangle_ { float p[3][3]; };
bool ReadMesh(const std::string& file, std::vector<Triangle_>* out);      // the triangles of a .mesh, for a little picture of it. false: it is not one we know
unsigned Bright(unsigned color);                                   // a layer's colour as its holograms wear it
}
