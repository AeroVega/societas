#pragma once
// The ecology audit of an experimental world (docs/sprints/dawn-of-peoples.md): every community with the ground it
// stands on, the food it reached and made, and how it weighed leaving. Plain tables for tools/research/dawn_audit.py.
#include <string>

#include "societas/sim/society.h"

namespace societas::research {

std::string audit_header();
// One line a community, as it stands now; the food made is that of the year to the last harvest.
std::string audit(const Society &s, SocietyWorld &world, double year);
// One line for each look (dawn::Look) since the trace began.
std::string audit_looks(const Society &s, SocietyWorld &world);
// One line for each community and season, to year `until`.
std::string audit_seasons(const Society &s, double until);
// One line for each cell people could live on within `km` of their first home, whether or not anyone does; from a shore, how
// far the nearest other landmass is (to about 230 km, -1: none) and how many such cells it has.
std::string audit_land(const Society &s, SocietyWorld &world, double km);

}  // namespace societas::research
