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
// Every community now, as a JSON string of rows "lat,lon,people,how they live (0 band, 1 camp, 2 settled camp,
// 3 village),share of work in fields,id,people's id" joined by ";". Past 2,000 communities, one row a region instead:
// its people in all, how its largest community lives, and minus the number of communities for an id.
std::string places(const Society &s, const SocietyWorld &world);
// The experimental model's own history, as a JSON object: "events" is a string of rows joined by ";": year, what,
// community, other community, from (lat, lon), to (lat, lon), people, food, over water; and for a founding also its
// strongest reason, the five reasons, the three costs, and how well fed they were at home and expected to be there.
std::string events(const Society &s, const SocietyWorld &world);

}  // namespace societas::research
