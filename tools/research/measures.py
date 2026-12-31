"""What each figure of a sample is, from version 2 on (docs/research-station.md). One list, used three ways: to check
that a sample holds these figures and no others, to define them in a campaign's manifest, and to label them
in its exports and report. `*` stands for a name that varies (a practice, a reason).

    path                          unit       what it is
A unit ending in `?` may be null: the simulation has no such state, or there is nothing to take it over.
"""

_REACH = "home = the first people's own landmass; strait = over water at most 100 km wide, by way of any land " \
         "people can live on; near_shore = at most 320 km; ocean = wider"

_TEXT = """
year | years | Since the first people appeared.
population.total | people | In all living groups.
settlements.villages | places | Settled places: Home::Village. One can hold thousands and stands for a district about 28 km across.
settlements.bands | groups | Groups not settled: bands and camps.
settlements.peoples | peoples | Peoples with anyone left.
settlements.largest | people | In the largest group.
technology.practices | practices | Of the 51, those anyone knows or uses now.
technology.settlements_by_practice.*.known | groups | Groups that know it.
technology.settlements_by_practice.*.used | groups | Groups that use it, at 0.25 of full use or more.
exploration.regions.*.reachable | regions | Regions (about 220 km across) at least a quarter habitable, by how they can be reached. Taken from the land alone, before anyone moves.
exploration.regions.*.lived_in | regions | Of those, with anyone living there now.
exploration.regions.*.ever | regions | Of those, ever lived in.
exploration.forager_regions.*.reachable | regions | The same, counting only land that feeds foragers.
exploration.forager_regions.*.lived_in | regions | Of those, with anyone living there now.
exploration.landmasses.*.reachable | landmasses | Landmasses with 10,000 km2 of habitable land or more.
exploration.landmasses.*.lived_on | landmasses | Of those, lived on now.
exploration.km2.*.habitable | km2 | Land that can feed 0.04 people a km2 or more by gathering, fields or herds.
exploration.km2.*.worked | km2 | Land some people lives on or works (the engine's own land use).
exploration.founded.daughters | groups | Founded so far within 3 cells of the parent, the engine's reach for an ordinary split.
exploration.founded.pioneers | groups | Founded so far farther off: by pioneers, voyagers or the hungry.
exploration.founded.by_bands | groups | Of all those, founded by a place that had still been a band or camp the year before: it settled, and sent people on at once.
exploration.founded.ended | groups | Groups gone so far: died out, emptied or taken into a town.
exploration.founded.km_median | km | From parent to daughter.
exploration.founded.km_most | km | The farthest.
exploration.crossings.strait | groups | Groups that moved to or were founded on another landmass, over water of at most 100 km.
exploration.crossings.near_shore | groups | Over at most 320 km.
exploration.crossings.ocean | groups | Over more.
exploration.crossings.before_sailing | groups | Of all those, by a people that had not learned to sail out of sight of land.
exploration.frontier.settled | places | Settled places.
exploration.frontier.crowded | places | Of those, whose people could work more land than they have. Only these ever send anyone away for want of land.
exploration.frontier.found_no_land | places | Of those, that looked for free land near them, found none and are waiting to look again.
exploration.frontier.too_big_to_split | places | Of those, so large that no cell within 3 would feed the 45% of their people the engine asks of a new site.
exploration.frontier.years_still | years | Since anyone last reached a region nobody had lived in.
exploration.farthest_km | km | From the homeland to the farthest group.
subsistence.band.*.groups | groups | Mobile bands (Home::Band), by way of life.
subsistence.band.*.people | people | In them.
subsistence.camp.*.groups | groups | Seasonal camps (Home::Camp).
subsistence.camp.*.people | people | In them.
subsistence.village.*.groups | groups | Settled places (Home::Village).
subsistence.village.*.people | people | In them.
subsistence.food_share.grain | share | Of the food made last year. Grain includes roots and garden crops.
subsistence.food_share.livestock | share | From herds.
subsistence.food_share.fish | share | From the water.
subsistence.food_share.wild | share | Gathered and hunted.
subsistence.sizes.p10 | people | In settled places: a tenth are smaller.
subsistence.sizes.median | people | Half are smaller.
subsistence.sizes.p90 | people | A tenth are larger.
subsistence.sizes.largest | people | The largest settled place.
subsistence.sizes.largest_share | share | Of everyone, living in it.
subsistence.ranks.towns | places | That the engine ranks a town.
subsistence.ranks.cities | places | A city or great city.
subsistence.camps.caches_kept | groups | Mobile groups with a cache standing somewhere else now.
subsistence.camps.returns_to_cache | moves | Moves back to a cache so far, from the Record.
subsistence.camps.camp_moves | moves | Other camp moves so far, from the Record.
subsistence.camps.moves | moves | Groups seen on another cell than the year before, so far. Moves within a year and back do not show.
subsistence.camps.unread | entries | Record entries lost before they were read. Above 0, the two counts from the Record are too low.
subsistence.changes.settled | changes | Bands and camps that became villages so far.
subsistence.changes.unsettled | changes | And villages that went back.
subsistence.changes.to_farming | changes | Groups that took up farming so far.
subsistence.changes.from_farming | changes | And that gave it up.
subsistence.without_fields.villages_100_years | places | Settled places a century old or more that do not farm.
subsistence.without_fields.people | people | In them.
subsistence.crowding.median | ratio | Land a settled place's people could work, over the land it has. At 1 it is full.
subsistence.crowding.p90 | ratio | A tenth are above this.
cultures.peoples | peoples | Peoples with anyone left.
cultures.sailing_peoples | peoples | Of those, that sail out of sight of land.
cultures.live_by.* | peoples | By the engine's five ways of life for a people.
cultures.rule.* | peoples | By how they are governed.
cultures.unlikeness | share? | How unlike the peoples are: over all pairs, the mean share of the practices either uses that only one does. Null with fewer than two settled peoples.
cultures.contacts.current | pairs | Pairs of peoples in touch.
cultures.contacts.by_sea | pairs | Of those, by ship.
cultures.contacts.trading | pairs | Trading.
cultures.contacts.raiding | pairs | Raiding.
cultures.contacts.at_war | pairs | At war.
cultures.contacts.trade_links | links | Pairs of settled places near enough to trade.
cultures.contacts.open_routes | routes | Open trade routes, one for each good from one place to another.
cultures.practices.ever_known | practices | Of the 51, ever known by anyone.
cultures.practices.ever_used | practices | Ever used by anyone.
cultures.annals.worked_out | entries | Practices worked out, not learned: the first in a region or people.
cultures.annals.learned | entries | Learned from another place, as the first in a region or people.
cultures.annals.carried | entries | Carried by migrants into a new region or people.
cultures.annals.lapsed | entries | Fallen out of use in a whole people.
cultures.annals.refused | entries | Known in a region for 100 years and not taken up.
cultures.annals.lost | entries | Forgotten in a place.
cultures.annals.full | flag | 1 once the annals hold their most (32,768): later entries are missing.
supply.settled | places | Settled places.
supply.*.stops.* | places | Settled places by where the chain from the ground to use first breaks for them.
supply.*.people.* | people | In them.
supply.*.facts.beds | cells | Cells over a bed of it, on land reached over at most 100 km of water.
supply.*.facts.linked_to_digger | places | With somebody along their trade links who dug any last year.
supply.*.facts.dug | places | That dug any last year.
supply.*.facts.sent | places | That were sent any.
supply.*.facts.enough | places | That used at least 0.15 of their full need, the least a smith works with.
supply.*.facts.knows | places? | That know the craft. Null for coal: it is burned as it comes.
supply.*.facts.uses | places? | That use it.
supply.*.facts.made_a_year | units | Dug last year, in all.
supply.*.facts.used_a_year | units | Used last year, in all.
supply.*.facts.bed_km_nearest | km? | From any settled place to a bed, at the least.
supply.*.facts.bed_km_median | km? | From half the settled places to the nearest bed.
supply.food.facts.hungry_and_sent_nothing | places | Hungry places no trade brings food to.
supply.industry.thousand_people | places | Settled places of 1,000 people or more, the least for workshops.
supply.industry.and_iron_or_cloth | places | Of those, that also work iron or weave.
supply.industry.and_counting | places | Of those, that also use weights, tallies, shell money or coin.
supply.industry.and_know_workshops | places | Of those, that also know workshops.
supply.industry.and_use_them | places | Of those, that also use them.
supply.industry.open | places | Of all settled places, with workshops standing.
supply.industry.working | places | That made wares last year.
supply.industry.powered | places | Driven by water, wind or steam.
supply.industry.engines | places | With steam engines built.
supply.industry.railways | lines | Laid.
supply.industry.steam_fleets | places | With steamers.
supply.industry.wares_a_year | wares | Made last year, in all.
supply.industry.hands_share | share | Of the people in settled places, at workshops.
supply.industry.idle.* | places | Workshops by what holds them back.
supply.industry.not_used_because.* | places | Places that know workshops and do not use them, by the engine's reason.
health.births | people | So far, net of ordinary deaths, which the engine does not count apart.
health.deaths | people | So far, of hunger, sickness, filth and storms. Raids and war are not in it.
health.years_falling | years | Years so far that ended with fewer people.
health.years_counted | years | Of so many.
health.worst_yearly_fall | share | Of everyone, lost in the worst year.
health.hunger.groups | groups | Hungry last season.
health.hunger.people_share | share | Of everyone, in them.
health.hunger.stores_years | years | Food in store, a person.
health.water.settled | places | Settled places.
health.water.short_places | places | With under 0.9 of the water they need.
health.water.short_people_share | share | Of everyone, in them.
health.water.foul_places | places | With water under 0.7 clean.
health.water.foul_people_share | share | Of everyone, in them.
health.sickness.outbreaks | outbreaks | Of people's sicknesses, so far.
health.sickness.places_struck | places | By them, so far; a place counts each time.
health.sickness.flux_deaths | people | So far.
health.sickness.fever_deaths | people | So far.
health.sickness.filth_deaths | people | So far, of everyday filth.
health.sickness.sick_people_share | share | Of everyone, sickened last year.
"""

# What a screening work unit (protocol 3) adds: the theoretical frontier, beside what is inhabited. A region or
# landmass is "open" to a set of footholds when it is within the homeland's own reach (home or strait), or stands
# on a landmass that chains of straits of at most 100 km join to a foothold. It is a measure of the land, not a
# rule of migration: it asks nothing of anyone's boats, and nothing in the simulation reads it.
#
# Three things are easy to mix up, and the figures name them apart:
#   presence    anyone living on a landmass now, a band or a camp included (`current`, `inhabited.*_now`)
#   habitation  anyone who has ever lived on one (`historical`, `inhabited.*_ever`)
#   established a settled place (a village, not a band or camp) standing on one, now or ever (`established`)
# In protocol 3, a "foothold" in `current` and `historical` is presence or habitation: a band that visits and moves
# on counts for as long as it stays. Protocol 3's figures keep their names and their meaning. The footholds that
# open the next land are the established ones, which protocol 4 adds as the `established` section.
_SCREEN = """
expansion.global.regions | regions | Regions anywhere at least a quarter habitable, however they are reached.
expansion.global.habitable_km2 | km2 | Habitable land anywhere.
expansion.fixed.regions | regions | Static early reach: regions reachable from the first homeland over straits of at most 100 km.
expansion.fixed.habitable_km2 | km2 | Habitable land in it.
expansion.fixed.lived_in | regions | Of those regions, with anyone living there now.
expansion.fixed.ever | regions | Of those, ever lived in.
expansion.current.footholds | landmasses | Presence: landmasses with anyone living on them now, a band or a camp included.
expansion.current.regions | regions | The frontier with present groups as footholds: static reach, and what the landmasses anyone lives on now open.
expansion.current.habitable_km2 | km2 | Habitable land in it.
expansion.current.lived_in | regions | Of those regions, with anyone living there now.
expansion.historical.footholds | landmasses | Habitation: landmasses anyone has ever lived on, a band or a camp included.
expansion.historical.regions | regions | The frontier with past habitation as footholds: static reach, and what those landmasses open.
expansion.historical.habitable_km2 | km2 | Habitable land in it.
expansion.historical.ever | regions | Of those regions, ever lived in.
expansion.inhabited.regions_now | regions | Regions anywhere with anyone living there now.
expansion.inhabited.regions_ever | regions | Ever lived in, anywhere.
expansion.inhabited.landmasses_now | landmasses | Landmasses of 10,000 km2 habitable or more with anyone now.
expansion.inhabited.landmasses_ever | landmasses | Ever lived on.
expansion.over_split_bar | places | Settled places as crowded as the run's split bar, or more.
"""

# What a version 4 screening work unit adds: the established footholds, a settled place (a village) standing on a
# landmass, beside the presence and habitation of `expansion`. A band or a camp opens none of the land beyond its
# water. The frontier and the land are counted as `expansion` counts them, so the two sections compare directly.
_ESTABLISHED = """
established.now.footholds | landmasses | Established: landmasses with a settled place on them now (a village, not a band or camp).
established.now.regions | regions | The frontier held by established footholds now: static reach, and what those landmasses open.
established.now.habitable_km2 | km2 | Habitable land in it.
established.now.lived_in | regions | Of those regions, with anyone living there now.
established.ever.footholds | landmasses | Landmasses a settled place has ever stood on.
established.ever.regions | regions | The frontier ever opened by established footholds: static reach, and what those landmasses open.
established.ever.habitable_km2 | km2 | Habitable land in it.
established.ever.ever | regions | Of those, ever lived in.
"""


def _table(text):
    out = {}
    for line in text.strip().splitlines():
        path, unit, what = (part.strip() for part in line.split("|", 2))
        out[path] = (unit, what)
    return out


SAMPLE = _table(_TEXT)
SCREEN = _table(_SCREEN)
ESTABLISHED = _table(_ESTABLISHED)
ADOPTION = _table("""
adoption.first | years? | First annual observation of plots.
adoption.partial | years? | First year with at least 10% grain in local production.
adoption.majority | years? | First year with at least half grain in local production.
adoption.fixed_at_half | regions? | Fixed reachable regions ever inhabited by majority.
adoption.global_at_half | regions? | Global regions ever inhabited by majority.
adoption.grain | rations | Local grain harvested this year.
adoption.fish | rations | Local fish brought in this year.
adoption.wild | rations | Local wild food brought in this year.
adoption.herd | rations | Local livestock food brought in this year.
adoption.fields | worker-seasons | Food hands assigned to fields.
adoption.other | worker-seasons | Food hands assigned to other sources.
adoption.gardens | people | At places assigning under a tenth but some food hands to plots.
adoption.mixed | people | At places assigning 10 to under 90 percent of food hands to plots.
adoption.settled_wild | people | Settled without plots.
adoption.mobile_years | years | Sum of annual mobile population shares.
adoption.mixed_years | years | Sum of annual mixed population shares.
""")
MOBILITY = _table("""
mobility.people_years.bands | person-years | Lived so far in groups on the move without a camp, counted each season.
mobility.people_years.new_camps | person-years | In camps built where they stand, not come back to.
mobility.people_years.known_camps | person-years | In camps they left and came back to while the building stood. Only the rounds rule remembers camps.
mobility.people_years.villages | person-years | In permanent villages.
mobility.settled.food | villages | Built so far where, by weighing the year, wild food and water carry them through a lean year and moving gains nothing.
mobility.settled.known_fields | villages | Where they held a crop the ground would feed them by.
mobility.settled.packed | villages | Where their round no longer fed them and a crop grew that would.
mobility.settled.dry | villages | Built although no water could be counted on in a lean year. This and the next four are only possible without the rounds rule.
mobility.settled.lean_season | villages | Although staying leaves them short in an ordinary year.
mobility.settled.lean_year | villages | Although a lean year would.
mobility.settled.better | villages | Although moving on would do better.
mobility.settled.no_ground | villages | Although neither staying nor moving feeds them by the weighing.
mobility.weighed.food | camp-years | Yearly looks by camps so far, by the same answers. Only the rounds rule acts on them.
mobility.weighed.known_fields | camp-years | As above.
mobility.weighed.packed | camp-years | As above.
mobility.weighed.dry | camp-years | As above.
mobility.weighed.lean_season | camp-years | As above.
mobility.weighed.lean_year | camp-years | As above.
mobility.weighed.better | camp-years | As above.
mobility.weighed.no_ground | camp-years | As above.
mobility.parted.few | group-years | Yearly looks by bands and camps that sent nobody: too few people for two bands of 25. All of parted is 0 without the fission rule.
mobility.parted.cooling | group-years | Parted within ten years, or found no land within five.
mobility.parted.unready | group-years | Hungry, or without the food to share.
mobility.parted.unreachable | group-years | No other ground to live on within 12 days on foot.
mobility.parted.taken | group-years | Some, and all of it taken.
mobility.parted.poor | group-years | Free ground, too poor for a band.
mobility.parted.no_better | group-years | Free ground that would feed a band, worse than their own, or too far for their stores.
mobility.parted.opportunity | bands | Parted, for land as good as their own.
mobility.parted.pressure | bands | Parted, because a season asked more than three camps of them.
mobility.daughters.sent | bands | Daughter bands so far.
mobility.daughters.alive | bands | Of those, with anyone left.
mobility.daughters.settled | bands | Of those, in a village now.
mobility.daughters.people | people | In them now.
mobility.daughters.provisions | person-years | Food they ate on the way, so far.
mobility.daughters.over_water | bands | To another landmass.
mobility.daughters.water_in_the_way | group-years | Looks that found no land, with land a band could live on within 320 km on another landmass.
mobility.moves.all | moves | Of bands and camps to another cell, so far.
mobility.moves.returns | moves | Of those, to a camp or a cache they had left.
mobility.regions.lasting | regions | Lived in for twenty years without a break, at any time. Each region of expansion.inhabited.regions_ever is in exactly one of these three.
mobility.regions.recurring | regions | Not that, and arrived in at least three times.
mobility.regions.passing | regions | Neither.
mobility.regions.between | regions | Lived in for some seasons between two yearly looks and at none of them, so in no other count of regions.
mobility.regions.held | regions | Lived in without a break for the last twenty years.
""")
# What protocol 7 adds: how the first centuries were lived, for the game's own model and the experimental one alike,
# and under `early.model`, for the experimental one alone, what it counted (sim/dawn.h, sim/research/early.cpp).
EARLY = _table("""
early.communities | places | Communities: groups with anyone in them.
early.size.p10 | people | A tenth of communities are smaller.
early.size.median | people | Half are smaller.
early.size.p90 | people | A tenth are larger.
early.size.most | people | The largest.
early.homes.*.communities | places | By where they live: bands on the move, camps, settled_camps (a camp lived in all year; the experimental model only) and villages.
early.homes.*.people | people | In them.
early.living.*.communities | places | By what they live from: fields for at least half their work (farming), some fields (mixed), herds, or else more from the water (fishing) or the land (gathering). In the game's own model that is the ground's, not the catch.
early.living.*.people | people | In them.
early.hungry | share | Of everyone, in communities past the engine's hunger mark last season.
early.stores | years | Food in store, a person.
early.villages_unfarmed | people | In villages with under half their work in fields.
early.food.grain | rations | Food really brought in last year, before spoiling: field crops.
early.food.wild | rations | Gathered and hunted.
early.food.fish | rations | From the water.
early.food.herd | rations | From herds.
early.work.fields | workers | Food hands in fields, mean of the year.
early.work.other | workers | Other food hands.
early.model.events.* | events | So far, by kind.
early.model.people.* | people | In them.
early.model.strongest.* | foundings | By the reason that weighed most.
early.model.reasons.* | weight | What each reason added, over all foundings.
early.model.stayed.* | community-years | That could have sent out a daughter and did not, by why.
early.model.person_years.* | person-years | Lived so far, by where.
early.model.hands.* | worker-years | Work so far: gathering, in fields, lost to moving and carrying, and scouting.
early.model.accounts.* | - | Births, deaths, and food eaten on the way, left behind, given to kin, or used while building and clearing.
early.model.fed.* | ratio | Food a year at home gives over what they need; 1 is just enough.
early.model.drawn | share | Of the standing food, gone from the cells people have drawn on.
early.model.cells_used | cells | Such cells.
early.model.tension | share | Mean over people: 1 is most of a community wanting a place of their own.
early.model.bent | share | Mean readiness to go and see, over people.
early.model.stay | share | Mean leaning to living in one place all year, over people.
""")
REACH = _REACH
# A screening history's own milestones, and what the sowing margin holds: at the first yearly look after a
# place sowed, what its own fields could feed with its crop, over its people (the figure the sowing bar tests).
SCREEN_MILESTONES = {"farm_tenth": "A tenth of all people live in farming groups",
                     "farm_nine_tenths": "Nine tenths of all people live in farming groups"}
MARGIN = ("sowings", "least", "p10", "median")

BROKEN = {
    "in_use": "In use (for coal: burned)",
    "no_bed": "No bed in digging reach, and nobody along their trade links digs any",
    "no_shipment": "Somebody along their trade links digs it; none came",
    "buried": "A bed in reach, too deep for them",
    "unfound": "A bed in reach, not found yet",
    "spent": "Found, and worked out",
    "undug": "Found, and nobody digs it",
    "trickle": "Some is dug or sent, less than a smith needs",
    "no_knowledge": "Enough of it, and nobody knows the craft",
    "against_land": "Known; the place or its life has no use for it",
    "against_material": "Known; something else it takes does not come",
    "against_accord": "Known; too few work together",
    "against_hands": "Known; the hands are wanted elsewhere",
    "against_rests": "Known; it rests on a craft they lack",
}

# The years a history first reached each of these, or null.
MILESTONES = {
    "camp": "A seasonal camp",
    "village": "A settled village",
    "herding": "A group lives by herding",
    "farming": "A group farms",
    "half_farm": "Half of all people live in farming groups",
    "half_settled": "Half of all people live in settled places",
    "strait_crossing": "People settle across water of at most 100 km",
    "near_crossing": "Across at most 320 km",
    "ocean_crossing": "Across more than 320 km",
    "sailing": "A people sails out of sight of land",
    "second_people": "Two living peoples",
    "tenth_people": "Ten living peoples",
    "trade": "Goods arrive by a trade route",
    "regions_10": "A tenth of the regions reachable at home and over straits have been lived in",
    "regions_25": "A quarter of them",
    "regions_50": "Half of them",
    "regions_75": "Three quarters of them",
    "people_10k": "10,000 people",
    "people_100k": "100,000 people",
    "people_1m": "1 million people",
    "people_10m": "10 million people",
    "town": "A town, as the engine ranks it",
    "city": "A city",
    "elders": "A people governed by councils of elders",
    "chiefs": "By a chief",
    "league": "By a league",
    "copper_dug": "Copper is dug",
    "iron_dug": "Iron is dug",
    "coal_dug": "Coal is dug",
    "writing": "Writing in use",
    "coin": "Coin in use",
    "watermill": "A water mill at work",
    "windmill": "A windmill at work",
    "workshop": "Workshops stand",
    "workshop_wares": "Workshops make wares",
    "steam_engine": "A steam engine runs",
    "railway": "A railway runs",
    "steamship": "A steamer sails",
    "sickness": "An outbreak among people",
    "famine": "A settled place goes hungry",
    "craft_lost": "A craft is forgotten somewhere",
}
PRACTICE = ("known", "used", "tenth", "half", "worked_out", "learned", "carried", "lapsed", "refused", "lost")


def flat(value, at=""):
    """(path, leaf) for every figure in a sample."""
    if isinstance(value, dict):
        for key, inner in value.items():
            yield from flat(inner, f"{at}.{key}" if at else key)
    else:
        yield at, value


_EXACT = {tuple(path.split(".")): what for path, what in (*SAMPLE.items(), *SCREEN.items(), *ESTABLISHED.items(), *ADOPTION.items(), *MOBILITY.items(), *EARLY.items()) if "*" not in path}
_WILD = {}
for _path, _what in (*SAMPLE.items(), *EARLY.items()):
    if "*" in _path:
        _WILD.setdefault(len(_path.split(".")), []).append((tuple(_path.split(".")), _what))


def definition(path):
    """(unit, what it is) of a figure, or None if there is no such figure."""
    parts = tuple(path.split("."))
    if parts in _EXACT:
        return _EXACT[parts]
    for pattern, what in _WILD.get(len(parts), ()):
        if all(p in ("*", q) for p, q in zip(pattern, parts)):
            return what
    return None
