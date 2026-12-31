"""The rules' numbers most likely to matter to a campaign's questions, for its report (docs/research-station.md).

Each is read from the source at the campaign's rules commit, with its line, so that the inventory cannot say
something the simulation did not run. Nothing here changes a number.

    file | how to find it | unit | what it decides | what it affects
A name is found as `constexpr ... name = value`; anything else is a regular expression whose groups are the value.
"""
import re
import subprocess

_H = "sim/core/include/societas/sim/"

_TEXT = r"""
people.h | kForageDensity | people a km2 | Foragers the richest land feeds | How far and how long people can live without fields
people.h | kWaterDensity | people a km2 | More beside a river, lake or coast | Fishing and settled life without fields
people.h | kFieldDensity | people a km2 | Rain-fed fields on the best land | Population, crowding
people.h | kFloodplainDensity | people a km2 | Fields on a floodplain | Population, first towns
people.h | kGatherAlongside | share | Wild food farmers still gather | Whether farming beats gathering
society.cpp | y\.farm\(\) > ([\d.]+) \* y\.forage | ratio | How much more fields must feed than gathering before a settled group farms | Farming, lifeways
people.h | kSowPeople | ratio | A village that has come through one lean season sows once its fields would feed this many times its people | When farming begins
survival.cpp | wild_way \? forage \* ([\d.]+) : y\.forage \* ([\d.]+) | ratio, living from weirs, groves, gardens or smoke-houses / not | And feed this many times what the land gives wild | When farming begins
survival.cpp | h\.work \+= ([\d.]+);\n        h\.provision = Provision::Stored | share a season | A wintered camp builds toward a village | How soon a camp settles
people.h | kFarmLabour | rations a farmer | Food a farmer grows in a normal year | Surplus, crafts, crowding
people.h | kGrowthForaging | a year | Growth of a well-fed gathering group | Spread of foragers
people.h | kGrowthFarming | a year | Growth of a well-fed farming group | Population, pace of everything
people.h | kPrudentSurplus | ratio | Growth stops as food a person falls to this | Whether a place ever becomes crowded enough to send people out
people.h | kStartPopulation | people | In the first bands together | The start
people.h | kStartBands | bands | At the start | The start
people.h | kSplitCrowding | ratio | A settled group sends people out once they could work this much more land than they have | Spread, founding
people.h | kSplitShare | share | Of the people who leave | Spread. With the next, how large a village can still find a site
society.cpp | g\.population \* people::kSplitShare \* ([\d.]+) | ratio | A new site must feed this many times the leavers | Whether large villages can split at all
people.h | kSplitCooldownYears | years | Between two splits of a group | Spread
people.h | kSplitReach | cells of 28 km | How far an ordinary split looks | Spread, frontier stalls
people.h | kLookAgainYears | years | A crowded group that found no land waits at least this long | Frontier stalls
people.h | kLookAgainMaxYears | years | And at most this long | Frontier stalls
people.h | kHungerSeasonsToMove | seasons | Of hunger before some leave | Movement, camps
people.h | kMoveReach | cells of 28 km | How far the hungry go | Movement
people.h | kKnownMarginKm | km | Land known round every place lived in | Where anyone can go
peoples.h | kPioneerCost | days | How far pioneers travel | Spread between regions
peoples.h | kPioneerShare | share | Of a crowded group that goes | Spread between regions
peoples.h | kPioneerCooldownYears | years | Between two parties from a group | Spread between regions
peoples.h | kPioneersPerYear | parties a year | In the whole world | Spread. A fixed number, however many people there are
settlements.h | kPioneerYears | years | The first settlers keep a free district on every side for this long | Early spacing, founding
settlements.h | kThin | people a km2 | Below this a new place keeps two districts free on every side | Where new places may stand
settlements.h | kGood | people a km2 | From here room for more neighbours by water | Where new places may stand
settlements.h | kMostNeighbours | districts of 6 | Lived on or worked round a new place, at most | Where new places may stand
survival.cpp | constexpr double (kPackYears) = ([\d.]+) | years of food | A band can carry | Mobile life
survival.cpp | constexpr double (kCampWork) = ([\d.]+) | share | Of the season's work a camp takes | Camps
survival.cpp | constexpr double (kVillageWork) = ([\d.]+) | share | Of the season's work a village takes | Settling
peoples.h | kFirstDays | days at 80 km | Voyages a people that has just learned to sail dares | Near-shore and ocean crossings
peoples.h | kFarDays | days at 80 km | And after many generations | Ocean crossings
peoples.h | kLearnYears | years | Between the two | Ocean crossings
peoples.h | kPerYear | fleets a year | In the whole world | Ocean crossings. A fixed number, however many ports there are
peoples.h | kSailChance | chance a year | A crowded port with boats sends one | Ocean crossings
economy.h | kBoatYears | years | Of building boats at a coast before anyone sails | Sailing
economy.h | kMinBoatPeople | people | In a port that keeps boats | Sailing
peoples.h | kTouchCost | days | Places this near stay one people | Diversity of peoples
peoples.h | kApartYears | years | Out of touch before a new people | Diversity of peoples
peoples.h | kDivergeYears | years | And of living differently | Diversity of peoples
peoples.h | kMaxPeoples | peoples | In the world at once | Diversity of peoples
technology.toml | years = \[(.*?)\] | years by grade 0 to 5 | Working a practice out, at full push | First discovery
technology.toml | sight = (\d+) | years | To pick up a thing one can see from a trading neighbour | Transmission
technology.toml | taught = (\d+) | years | A thing that must be taught | Transmission
technology.toml | kept = (\d+) | years | A thing kept in a craft | Transmission
culture.h | kGammaShape | shape | How the hidden amount a region must learn varies | Difference between regions and worlds
culture.h | kWorthDoing | share | Nobody works out a thing worth less than this to them | First discovery
culture.h | kRoomSmall | crafts | A village of 150 keeps up | Specialisation, adoption
culture.h | kRoomTenfold | crafts | More for every ten times the people | Specialisation, adoption
culture.h | kAdoptPerYear | a year | Toward full use | Adoption
culture.h | kFadePerYear | a year | Back when the reason goes | Loss
culture.h | kForgetPeople | people | Hard crafts are forgotten only in smaller places | Loss
culture.h | kForgetYears | years | After so long unused | Loss
geology.cpp | cover > \(digging \? (\d+) : (\d+)\) | m, digging / not | How deep a bed can be and still be found | Metals
geology.cpp | chance = \(digging \? ([\d.]+) : ([\d.]+)\) | chance a season, digging / not | A group notices a bed on its own cell | Metals
geology.cpp | if \(c != g\.cell\) chance \*= ([\d.]+) | times | On one of the six cells round it | Metals
geology.cpp | k == kIron\) chance \*= digging \? ([\d.]+) : ([\d.]+) | times, digging / not | For coal and iron | Metals
society.h | (kDeepBeds) = ([\d.]+) | times | What a deep bed holds, against the first rule | Metals
society.h | (kDeepBog) = ([\d.]+) | times | What bog iron holds | Metals
culture.h | kMetalFrom | share of need | A smith works with at least this much metal | Metals in use
culture.h | kMetalFull | share of need | And fully with this | Metals in use
economy.h | kMinDelivered | share | A trade link that delivers less is not used | Trade, metals
economy.h | kLinkReach | days | Trade links go no farther | Trade, metals, coal
economy.h | kGoodsTradeShare | share | Of a surplus offered to trade | Trade
settlements.h | kTownPeople | people | A town | Towns
settlements.h | kCityPeople | people | A city | Towns
industry.h | kFromPeople | people | Workshops need a place this large | Industry
industry.h | kFirstHands | hands | And this many free | Industry
industry.h | kMostShare | share | Of a village's people at its works, at most | Industry
industry.h | kIronPer | iron a ware | Ironwork takes this | Industry
industry.h | kEngineIron | iron a hand | An engine takes this to build | Steam
industry.h | kEngineWood | timber a hand a year | And this to run, without coal | Steam
industry.h | kRailFrom | units a year | On one way before a line is worth laying | Railways
"""


# Where a number stood before it had a name, for campaigns on rules of that time.
_UNNAMED = {"kSowPeople": ("survival.cpp", r"grain > std::max\(n \* ([\d.]+), forage_bar\)")}


def read(commit, path, root):
    """A file's text at a commit."""
    return subprocess.run(["git", "show", f"{commit}:{path}"], cwd=root, capture_output=True, check=True).stdout.decode("utf-8")


def inventory(commit, root):
    """[{name, value, unit, decides, affects, file, line}] at a commit. Raises if one is not there, or is there twice."""
    where = {"society.cpp": "sim/core/src/sim/society.cpp", "survival.cpp": "sim/core/src/sim/survival.cpp",
             "geology.cpp": "sim/core/src/sim/geology.cpp", "technology.toml": "sim/core/data/technology.toml"}
    files, out = {}, []
    for line in _TEXT.strip().splitlines():
        parts = [part.strip() for part in line.split(" | ")]
        if len(parts) != 5:
            raise ValueError(f"not five parts: {line}")
        name, find, unit, decides, affects = parts
        path = where.get(name, _H + name)
        if path not in files:
            files[path] = read(commit, path, root)
        plain = re.fullmatch(r"k\w+", find)
        pattern = rf"constexpr \w+ {find} = ([^;,]+)[;,]" if plain else find
        hits = list(re.finditer(pattern, files[path]))
        if not hits and find in _UNNAMED:
            name, pattern = _UNNAMED[find]
            path, find = where[name], pattern
            files.setdefault(path, read(commit, path, root))
            plain, hits = None, list(re.finditer(pattern, files[path]))
        if len(hits) != 1:
            raise ValueError(f"{path}: {find} is there {len(hits)} times")
        groups = list(hits[0].groups())
        called = find if plain else next((g for g in groups if g.startswith("k")), None)
        value = " / ".join(re.sub(r"\.0$", "", g.strip()) for g in groups if g != called)
        out.append({"name": called or decides, "named": bool(called), "value": value, "unit": unit, "decides": decides,
                    "affects": affects, "file": path, "line": files[path].count("\n", 0, hits[0].start()) + 1})
    return out
