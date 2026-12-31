# Before the Village, Phase 6

Is it early permanent settlement, and not farming itself, that keeps early peoples from living across their worlds? Two opt-in research rules, alone and together, against the game as it is. The game sets neither.

The criteria were written before any run: [the declaration](../../tools/research/campaigns/village-6.txt), sealed inside every campaign's manifest.

## How the game does it now

Read from the source at `4c32aba2`, the commit Phase 5 was merged as.

| Step | Rule | Where |
| --- | --- | --- |
| Start | Three bands, 300 people. | `begin_society` |
| Band to camp | Low water, a hearth or insulation, and 0.10 years of food to spare. Year 1. | `survival_finish` |
| Wintering | A camp comes through one lean season with food left. | `survival_finish` |
| Camp to village | A wintered camp puts in 0.075 of building a season, more where winters are cold, while it keeps a reserve, and is a village at 0.43. About five seasons, so year 2. **It never asks whether staying is better than moving.** | `survival_finish` |
| Seasonal moves | A band moves only if the next season here falls short, a cache waits elsewhere, or it is exposed or hungry. Moving throws away the camp's building. | `survival_moves` |
| Growth | 1% a year foraging, 1.5% herding, 2.5% farming, less with hunger or no room. | `step_season` |
| Splitting | At a full village 30% leave for land within three cells, every ten years at most. Pioneers (18 days) and voyages also start from villages. **Bands and camps are left out of all of them.** | `step_season`, `send_pioneers`, `send_voyagers` |
| Where to | Yield, travel, a people's stories and closeness to others. | `best_land` |
| Sowing | A wintered village, a crop for the ground, fields that would feed it 1.45 times. Year 2. | `survival_finish` |
| Culture | A daughter keeps its people, practices, kinds and annals. Peoples part when groups are long out of touch. | `found_group`, `peoples.cpp` |

So a mobile group can neither divide nor weigh a village against its round, and it stops being mobile in about two years.

## The two rules

`sim/core/include/societas/sim/mobility.h` holds every constant. Both rules judge land by what people can walk to from a camp and not by the cell, which is 112 km across at level 6 and 28 km at level 8.

**A, rounds** (`--rounds 1`). A band goes on moving with the seasons, comes back to camps it knows, and builds a village only where staying is better.

- Each year, at the end of the lean season, a camp works out two years as it stands: staying (one range, all year, in a village's shelter) and moving (up to four camps a season, two days lost a move). It uses the engine's own seasonal catch, hands, cold and storage.
- It settles for one of three reasons. *Food*: wild food and water here carry it through a lean year too, and moving would leave no more to spare than the building is worth. *Known fields*: it holds a crop this ground would feed it by. *Packed*: its round no longer feeds it, and a crop grows here that would.
- Otherwise it stays mobile, and the reason is counted: *dry*, *lean season*, *lean year*, *better*, *no ground*. No date, no ban on farming, no chance.
- It builds as before once it has decided. A camp it leaves is remembered (four at most) and loses a fifth of its building a year. Ground it has camped on is used up and grows back over a year.
- The move itself is still the engine's `survival_moves`, with its score, reach (12 days) and threshold.

**B, fission** (`--fission 1`). Once a year, after the harvest, a band or a camp can send 40% of its people to found another band.

- Both halves need at least 25 people. They must be fed, with food for the way and a month in hand for those who stay. Ten years must have passed since it last parted.
- They go to free land within 12 days on foot that would feed them, for one of two reasons. *Pressure*: an ordinary season takes the whole group more than three camps. *Opportunity*: land at most a tenth worse than their own lies open.
- The daughter is made by the engine's `found_group`, so stores and goods are divided, and people, ancestry, practices and kinds go with it. It eats 1.5 times the usual on the way, and carries no more than a band can: the rest stays with the parent.
- No boats, no chance, no multiplier. A look that finds nothing while good land lies across water within 320 km is counted.

### Parameters

| Constant | Value | Unit | Rule | Where it comes from |
| --- | ---: | --- | --- | --- |
| `kDayKm` | 10 | km | both | A forager's day out and back |
| `kWildKm2` | 105 | km² | both | A third of that disc: what can be carried home falls to nothing at its edge |
| `kHerdKm2` | 314 | km² | both | The whole disc |
| `kWaterKm2` | 700 | km² | both | One level 8 cell, on which the engine's fishing was balanced |
| `kFreshSeasons` | 4 | seasons' growth | both | Ground unused for a year still holds the year's |
| `kMoveDays` | 2 | days | A | Lost to gathering at each move |
| `kMostCamps` | 4 | camps a season | A | A yearly round of up to 16 ranges |
| `kLeanRain`, `kLeanWarmC` | 0.75, -1 | share of rain, °C | A | The lean year a village must come through |
| `kLeastRainMm` | 300 | mm a year | A | In that lean year, where no river or lake is |
| `kShelterWorth` | 0.27 | years of food | A | The engine's own weight on a camp's building |
| `kKnownCamps` | 4 | camps | A | |
| `kCampKeeps` | 0.8 | share a year | A | Of an empty camp's building |
| `kEasyCamps` | 3 | camps a season | B | A move a month |
| `kAsGood` | 1.1 | ratio | B | How much more moving open land may ask |
| `kDaughterShare` | 0.4 | share | B | |
| `kLeastBand` | 25 | people | B | In each half |
| `kSplitCooldownYears` | 10 | years | B | The engine's own, for villages |
| `kLookAgain` | 5 | years | B | After finding no land |
| `kRound` | 12 | days on foot | B | The engine's own reach for a moving band |

Unchanged in every arm: sowing at 1.45, village splits at 1.0, no plots, world generation, sailing.

### Limits of the prototype

- The rules change decisions, not harvests. What a group really gathers is still the engine's catch over its whole cell, so at level 6 a camp that decides one place cannot feed it may still eat well there and grow to thousands of people without a village. Phase 5 had the same distortion. Level 8 is much closer to a real range.
- A camp a band comes back to is one other cell. Moves within a cell count only as food and used ground.
- "Lean year" is one fixed year and not the weather the group remembers.
- A group chooses by food, water, shelter and work done. Kin, trade and safety do not enter.
- Bands that part do not come together again except by the engine's own rules.
- **Saves.** The switches, the camps a band remembers and the ledger are never saved. A world loaded from a save has the game's rules, whatever it was made with. What followed from the rules (who lives where, what they hold) is ordinary state and stays. Research runs always start from the seed.
