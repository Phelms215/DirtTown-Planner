// Taking up what stands on a map: pointing at it, whether it fits elsewhere, how high it goes, and what it is called
#include "../src/plan/carry.h"
#include "check.h"
#include <cmath>
using namespace plan;
static bool Near(double a, double b) { return std::fabs(a - b) < 1e-6; }
int main() {
    Bulk a; a.at = { 10, 2, 5 }; a.e[0] = -1; a.e[1] = 1; a.e[2] = -3; a.e[3] = 3; CHECK(Near(Room(a), 12) && Near(Tall(a), 1.7));
    CHECK(Near(Meets({ { 10, 2.5, 15 }, { 0, 0, -1 } }, a), 6.9) && Meets({ { 10, 2.5, 15 }, { 0, 0, 1 } }, a) < 0 && Meets({ { 12, 2.5, 15 }, { 0, 0, -1 } }, a) < 0 && Near(Meets({ { 10, 12, 5 }, { 0, -1, 0 } }, a), 8.3));
    Bulk q = a; q.yaw = 1.5707963267948966; CHECK(Meets({ { 12, 2.5, 15 }, { 0, 0, -1 } }, q) > 0 && Meets({ { 10, 2.5, 7.5 }, { 0, 0, 1 } }, q) < 0);
    Bulk b = a; b.at.x = 11.9; CHECK(Into(a, b, .05) && !Into(a, b, .15)); b.at.x = 12.1; CHECK(!Into(a, b, 0)); b.yaw = 1.5707963267948966; CHECK(Into(a, b, .5)); b.at = { 14.2, 0, 8 }; b.yaw = .7853981633974483; CHECK(!Into(a, b, .3));
    const Ground hill = [](double x, double) { return x > 50 ? NAN : x * .1; }; CHECK(Near(Rest(a, hill), 1.1) && Near(Rest(q, hill), 1.3)); b.at.x = 49; CHECK(!std::isfinite(Rest(b, hill)));
    CHECK(Cage(a, 1).size() == 15 && Near(Cage(a, 1)[0].a.y, 1) && Cage(a, 1)[12].b.z > 9);      // the arrow is before it
    CHECK(Named("delivered_lp_supply_2") == "lp_supply" && Named("large_loader") == "large_loader" && Named("lp_2x4_10") == "lp_2x4" && Named("dozer") == "dozer" && Words("large_loader") == "Large loader" && Words("").empty());
    return Done();
}
