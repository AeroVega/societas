#pragma once
#include <functional>

#include "societas/util/vec3.h"

namespace societas {

// Where the harbour of a place lies: on the sea's shore, dry ground behind it that a quay and a road can use
// (buildable::kShoreGrade), open water before it, and clear of any river's mouth.
//
// The shore straight towards the sea is tried first, then a little to either side. Where all of that lies under
// cliffs, the search walks the coast both ways from there to the nearest beach, as the people would.
struct ShoreGround {
    std::function<double(const Vec3 &)> height_m;         // as drawn, above the sea; below 0 in the sea
    std::function<double(const Vec3 &)> river_clear_km;   // to the nearest river's bank; empty: no rivers
};

struct ShoreSite {
    bool found = false;
    bool gentle = false;   // the ground behind is no steeper than a shore may be
    bool walked = false;   // found along the coast, not straight towards the sea
    Vec3 at{0, 0, 0};      // on dry land, at the water's edge
    Vec3 inland{0, 0, 0};  // the ground its climb was measured to
    double climb_m = 0.0;  // drawn metres over the first buildable::kShoreBackM
    double along_km = 0.0; // how far along the coast it was found
};

ShoreSite find_shore(const Vec3 &from, const Vec3 &sea, double planet_km, const ShoreGround &ground);

}  // namespace societas
