"""Build only the experimental translation units. Fail if anchors drift."""
from pathlib import Path
import sys

source, target = map(Path, sys.argv[1:])
code = source.read_text(encoding="utf8")


def replace(anchor, replacement):
    global code
    if code.count(anchor) != 1:
        raise ValueError(f"{source}: expected one {anchor!r}")
    code = code.replace(anchor, replacement)


def before(anchor, phase):
    replace("\n    " + anchor, f'\n    probe::phase("{phase}");\n    ' + anchor)


if source.stem == "society":
    reserve = "s.groups.reserve(2 * s.groups.size() + 16);"
    before(reserve, "reserve")
    # Keep the original safety floor for appends while references are live.
    replace(reserve, """const size_t floor_capacity = 2 * s.groups.size() + 16;
    if (s.groups.capacity() < floor_capacity)
        s.groups.reserve(floor_capacity + (probe::slack ? floor_capacity / 4 : 0));
    probe::phase("weather");""")
    before("dawn_season(x, sy);", "ground")
    replace("dawn_season(x, sy);", 'dawn_season(x, sy);\n    probe::phase("subsistence");')
    before("x.near_rock = nullptr;", "outbreaks")
    before("dawn_parting(x, harvest);", "parting")
    before("if (harvest && s.dawn.rules.branch)", "movement")
    for call, name in [
        ("yearly_peoples", "peoples"), ("yearly_civic", "towns"),
        ("yearly_culture", "knowledge"), ("yearly_trade", "annual_trade"),
        ("yearly_land", "land"), ("yearly_keepers", "keepers"), ("yearly_wonders", "ecology")
    ]:
        before(f"if (harvest) {call}(x);", name)
    before("seasonal_contact(x);", "relations")
    before("seasonal_culture(x);", "credit")
    before("seasonal_ground(x);", "hazards")
    before("s.remember(world, to);", "memory")
    before("refresh_outlooks(x);\n    update_problems(x);", "outlooks")
    before("update_problems(x);", "problems")
    before("season_powers(x, harvest);", "other")
    before("// The year's scores.", "charts")
    replace("ledger::remember_year(s, to);\n    }", 'ledger::remember_year(s, to);\n    }\n    probe::phase("other");')
elif source.stem == "peoples":
    replace("seasonal_trade(x);", 'probe::phase("trade");\n    seasonal_trade(x);\n    probe::phase("relations");')
elif source.stem == "dawn":
    before("TakenLand taken = taken_land(s);", "choices")
    before("// Too few to go on:", "kin")
    # The list of homes is stable during returns. Knowledge still changes in
    # original vector order, including when several groups share one cell.
    replace("void scouts_home(Ctx &x, Group &g) {",
            "void scouts_home(Ctx &x, Group &g, std::optional<GroupsByCell> &homes) {")
    replace("if (!st.rules.branch) return;\n    for (Group &g : s.groups) {\n        scouts_home(x, g);",
            """if (!st.rules.branch) return;
    std::optional<GroupsByCell> homes;
    for (Group &g : s.groups) {
        scouts_home(x, g, homes);""")
    replace("std::sort(way.begin(), way.end());\n    for (Group &o : x.s.groups) {",
            """std::sort(way.begin(), way.end());
    std::vector<int32_t> visitors;
    if (probe::indexed) {
        if (!homes) homes.emplace(x.s);
        const auto &at = homes->at;
        for (int32_t cell : way) {
            auto it = std::lower_bound(at.begin(), at.end(), std::make_pair(cell, -1));
            for (; it != at.end() && it->first == cell; ++it) visitors.push_back(it->second);
        }
        std::sort(visitors.begin(), visitors.end());
        visitors.erase(std::unique(visitors.begin(), visitors.end()), visitors.end());
    }
    const size_t count = probe::indexed ? visitors.size() : x.s.groups.size();
    for (size_t i = 0; i < count; ++i) {
        Group &o = x.s.groups[probe::indexed ? static_cast<size_t>(visitors[i]) : i];""")
    # Observe a second decision without committing it. Use the engine's own
    # thresholds, route, land and knowledge. Never let this change the first.
    before_choice = "if (st.trace) {\n                look.years"
    replace(before_choice, """if (probe::shadow && !hungry && pressure == 0.0 && leaving > kLeast) {
                auto &q = probe::counts;
                ++q.looks;
                if (!ground) {
                    ++q.failed;
                    Lived copy = lived;
                    bool possible = false;
                    const auto alt = weigh_places(x, g, taken, kLeast, here, copy, &possible, false);
                    if (possible) {
                        ++q.smaller;
                        if (year_at(x, g, g.cell, n - kLeast, settled).fed >= kViable) {
                            ++q.both;
                            if (alt.score >= kBar) {
                                ++q.willing;
                                q.distant += alt.place.days > 9.0;
                                q.sea += alt.place.sea;
                            }
                        }
                    }
                }
            }
            """ + before_choice)
else:
    raise ValueError(source)

target.write_text('#include "probe.h"\n#include <optional>\n' + code, encoding="utf8", newline="\n")
