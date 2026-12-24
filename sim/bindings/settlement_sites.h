#pragma once
#include <vector>

#include <godot_cpp/variant/vector3.hpp>

#include "sim_internal.h"
#include "societas/sim/sim_runner.h"

// Where the places of a district stand on the drawn land. The simulation gives a district (a cell, some
// 30 km across) its people; which river bank, bay or valley floor in it they built on is worked out here
// from the land itself, the same way for every place on the planet. It depends only on what stays: the
// district, the ground, the water, and (Group::toward) the town whose market drew them there. A place
// keeps its site through every change of size, a reload and a change of detail.
namespace societas_bindings {

// The centre of a district, or (sprint 8) part of the way up its higher side for a place above the flood line.
godot::Vector3 default_village_dir(const societas::HexGrid &grid, const societas::Group &g, int cells);

// The main place's site, by the rule its founders followed (Group::site_rule).
godot::Vector3 choose_site(const societas::Snapshot &s, const societas::Group &g, const RiverMaskMirror *water);

// Where a place that has ended, or moved, stood: by the same rule, from what its mark remembers of it.
godot::Vector3 site_of(const societas::Snapshot &s, const societas::Mark &m, const RiverMaskMirror *water);

// The outlying places of a district, best ground first, none near `main_site`: as many as the land has
// room for, up to outlying::kMost. The list doesn't depend on the people, so the first of them are there
// first and the last to empty.
std::vector<godot::Vector3> outlying_sites(const societas::Snapshot &s, int cell, const godot::Vector3 &main_site,
                                           const RiverMaskMirror *water);

// Combined main + outlying site choice sharing a single Survey::spots() scan for the cell.
void choose_site_and_outlying(const societas::Snapshot &s, const societas::Group &g, const RiverMaskMirror *water,
                              bool want_outlying, godot::Vector3 &site_out, std::vector<godot::Vector3> &outlying_out);

}  // namespace societas_bindings
