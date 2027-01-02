#pragma once
#include <cstdint>
#include <vector>

namespace societas::river_beds {

// How high the beds of a planet's rivers lie, settled down each of them from its source to the sea, so that no
// water is drawn running uphill. A bed is laid on the heights of the cells it joins, but is drawn on country that
// wanders from those heights: where that lies lower the bed goes down with it, and stays down, and the river
// has cut its way through whatever rises beyond.
struct Reach {
    int32_t from = -1, to = -1;  // the cells it joins
    bool sunk = false;           // it runs underground: what comes up beyond owes it nothing
    double fall_km = 0.0, fall_m = 0.0;  // where a waterfall of it is, and its drop (0: none); settled, no more than it has to fall
    // At points down its course, the bed as if the waterfall were not there:
    std::vector<double> km;
    std::vector<double> bed_m;   // as it was laid, above the sea; as it is settled, afterwards
    std::vector<double> most_m;  // the highest the country there can carry the river itself
    std::vector<double> least_m;  // where it has to wade through a lake: the bed level with that; else below 0. Or empty.
};

// `lake_bed_m`: for each cell, the bed that brings a river level with the lake there, or below 0 where there is
// none. A river that runs into a lake stands at least that high all the way from its source or the last lake.
void settle(std::vector<Reach> &reaches, const std::vector<float> &lake_bed_m);

}  // namespace societas::river_beds
