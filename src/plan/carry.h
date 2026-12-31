// Taking up what really stands on a map, to set it down elsewhere: the room a thing takes, whether one points at it, and whether it fits there
#pragma once
#include "layout.h"
#include "solid.h"

namespace plan {
struct Bulk { V3 at; double yaw = 0; double e[4] = { -1, 1, -1, 1 }; };      // e: what it covers, in its own frame: across from, to, along from, to. at: its place, near its foot
double Tall(const Bulk& b);                                       // the game says what a thing covers, not how high it is: a guess to point at
double Meets(const Ray& r, const Bulk& b);                        // m to it. Below 0: the ray goes past
double Room(const Bulk& b);                                       // m2
bool Into(const Bulk& a, const Bulk& b, double by);               // the two overlap by more than that
double Rest(const Bulk& b, const Ground& ground);                 // the highest ground below it. Not a number when a part of it is off the map
std::vector<Edge> Cage(const Bulk& b, double foot);               // its box, with an arrow on the ground before it
std::string Named(const std::string& name);                       // "delivered_lp_supply_2" is "lp_supply", as its item is called
std::string Words(const std::string& item);                       // "large_loader" is "Large loader"
}
