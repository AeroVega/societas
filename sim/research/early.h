#pragma once
// What the runner tells of the first centuries, for the control and the experimental model alike
// (docs/sprints/dawn-of-peoples.md; protocol 7). It only reads.
#include <string>
#include <vector>

#include "societas/sim/society.h"

namespace societas::research {

// At this moment, as a JSON member "early":{...}: communities by size and by how they live, the year's real food and
// work (SocietyWorld::receipts), and, in an experimental world, what the model has counted so far.
std::string early(const Society &s, const SocietyWorld &world);
// Every community now: [lat, lon, people, how they live (0 band, 1 camp, 2 settled camp, 3 village), share of work in
// fields, id, people's id], as a JSON array.
std::string places(const Society &s, const SocietyWorld &world);
// The experimental model's own history, as a JSON object: every event with its reasons and its costs.
std::string events(const Society &s, const SocietyWorld &world);

}  // namespace societas::research
