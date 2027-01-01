# Farming, migration and the screening funnel

The [research station's](../research-station.md) second campaign, `screen-1`, and the stages that follow it. It asks whether two numbers the simulation already has can give broader early habitation and slower farming, and whether what helps on a coarse planet also helps on the game's own. Nothing in the game changes: both numbers are set for a research run alone.

## The two numbers

| Parameter | The game | Tried | What it does |
| --- | --- | --- | --- |
| `sow_people` | 1.45 | 1.45, 3, 6, 12 | A settled village starts to farm only if its fields would feed this many times its people (and it passes the rule's other tests). |
| `split_crowding` | 1.0 | 1.0, 0.5, 0.25, 0.1 | A settled place sends out settlers, a pioneer party or a boat only when its people could work this share of its land. |

`people::kSplitCrowding` is also read where a crowded place takes another field. That is not migration, so the experiment leaves it at 1.0. Adopting a split value would need the same separation in code.

## How it is judged

The measures, guardrails and the rules that choose what goes further are in [the plan](../../tools/research/campaigns/screen-1.json), written and committed before any screening job ran. No score weighs one outcome against another.

## The answer

**Neither number delays farming.** Half of all people farm by year 2 in every arm, on every world, at every stage, including with the sowing bar at 12 times. The bar is nearly inert: at a village's first sowing its fields could usually feed it many times over.

**A lower split bar spreads villages wider by year 500, and that carries to the game's own planet.** There it also brings side effects the coarse planet did not show. It is not broader habitation before farming: it is farming villages spreading sooner. Simple tuning does not give the history Connie described. It awaits their reading; nothing is adopted.

**The full report** is a page on Laconia, `%LOCALAPPDATA%\societas\research-queue\campaigns\screen-1\report\report.html`, with the parameter table, heatmaps, paired differences by seed, trajectories, maps and every work unit. `paired.csv`, `funnel.json` and each campaign's validated CSV and JSON are beside it.

## What was run

| Stage | Campaign | Where | Jobs | Outcome | CPU minutes | Most memory | Hottest |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Screen: 16 arms, seeds 1, 3, 7, 9, 13, 22 | `screen-1` | Tachi, Level 6 | 96 | all completed | 41 | 182 MB | 59 °C |
| A: 5 arms, seeds 101 to 124 | `retest-1` | Tachi, Level 6 | 120 | all completed | 51 | 200 MB | 59 °C |
| B: the same arms, six seeds | `laconia-1` | Laconia, Level 6 | 30 | all completed | 4 | 171 MB | not read |
| C: the same arms, six seeds | `full-1` | Laconia, Level 8 | 30 | all completed | 15 | 901 MB | not read |

Every run reached year 500. Tachi kept the commissioned limits (120 s, 1 GiB, two threads at one processor's time, 80 °C stop). Level 8 jobs on Laconia had 900 s and 4 GiB, declared in the plan, and took under 40 s of processor time.

**The controls are the game.** On Tachi all 30 control runs gave baseline-1's state hashes at every shared year. On Laconia the six Level 6 controls gave the hashes of the runner built before this work.

| Campaign | Manifest SHA-256 |
| --- | --- |
| `screen-1` | `4fddb37a9987b1561b85fba6b463b993de81b9c66c3cf3af3792c6013cb5c9e7` |
| `retest-1` | `bce8ec8f0f218f739d2425d2c67a1a72a51d6513fc614cabbf0beee3246343fe` |
| `laconia-1` | `16fe9ea02bac77537a4bab8ef01360843e8c7c6dad99f00c4c732dc28697e04a` |
| `full-1` | `3b3754140b4bc5228221f716e6677af75d8ee9aadb8a22a090af5e77510f5cd1` |

All four were built from `f489c877` (Tachi's runner by [CI run 52915205736](https://github.com/AeroVega/societas/actions/runs/52915205736), Laconia's from a clean checkout). Each is sealed.

## Land lived in by year 500, split 0.1

Median paired difference from the control, as a share of the land within early reach.

| Stage | Control | Difference | Worlds better |
| --- | --- | --- | --- |
| Screen | 4.5% | +4.5 points | 6 of 6 |
| A | 9.0% | +6.8 points | 21 of 24 |
| B | 4.7% | +3.7 points | 6 of 6 |
| C, the game's planet | 5.9% | +5.4 points | 5 of 6 |

The screen's medians at 0.5 and 0.25 were +1.7 and +3.0 points. Those two did not go further.

## What else moved at Level 8

| Median of six worlds | Control | Split 0.1 |
| --- | --- | --- |
| People, year 500 | 275,000 | 1.21 million |
| Settled places, year 500 | 139 | 746 |
| People in bands and camps, year 200 | 6.8% | 0.8% |
| People farming, year 200 | 91.9% | 98.4% |
| Share of everyone in the largest place, year 500 | 11.6% | 3.5% |
| Processor seconds | 28 | 32 |

Level 6 got the direction of reach right and missed the fourfold population and the loss of mobile life. Treat a coarse screen as a filter for reach, not as a forecast of side effects.

## Which arms went where, and which did not

The rules shortlisted `f145-m10`, `f6-m10` and `f12-m10` (split 0.1 with the sowing bar at 1.45, 6 and 12), with `f6-m100` (sowing bar 6 alone) as the contrast. All three graduated on year-500 reach and held at Level 8. The contrast did not move any primary median at any stage.

**A weakness in the rules:** they counted arms as different if any state hash differed, so the three shortlisted are one setting in effect. 0.25 and 0.5 have six coarse worlds each and nothing more.

## Reach, measured three ways

The frontier that footholds open was checked on a made-up geography (a daughter settlement across a wider ocean, in `research_instruments_test.cpp`) and on two of the baseline's worlds under the game's own rules at Level 8. In these runs a foothold is *presence or habitation*: any landmass with a living group on it, a band or camp included. The footholds that open the next land, settled places, were not measured here; protocol 4 measures them as `established` ([research station](../research-station.md#protocol-version-4-established-footholds)). The figures below are as first reported.

- **World 7** has an early reach of 5 regions of 1,962. By year 500 its footholds had widened the frontier to 1,069 regions, with 15 lived in; by year 750, 64 were lived in.
- **World 110** has 1,927 of 2,016 regions within early reach. Footholds add nothing to speak of, and by year 850 only 20 were lived in.

## Limits

- Level 8 is six worlds to year 500. Seeds 2001 to 2012 were not run.
- Straits of 100 km or less only partly resolve on 112 km cells.
- Reach counts regions about 220 km across that anyone has lived in, not people.
- Laconia has no thermal guard, and its processor times are rougher than Tachi's.
- No target range is approved, and no score ranks the arms.

## What to try next

A recommendation, for Connie to decide. Change the structure, one research-only switch at a time, judged by the same funnel, and look at Level 8 earlier.

1. **Gradual farming uptake.** Today a village changes its whole way of life in one step, in its first lean season after wintering, if it holds a crop and 27.5% of a year's food. Let fields be a share of its food that grows over years, with their own labour and risk.
2. **Mobile-band fission.** Bands never split: settlers and pioneers leave only villages, and most people are settled within a few years. Let a band divide and move on before anyone settles.
3. **Then the split bar again**, at 0.5 and 0.25, watching population and the mobile share.

Do not adopt split 0.1 on its own.

## Re-verification after the screen

A review found that stage validation accepted one campaign as every stage: `choose screen-1 --retest retest-1 --laconia retest-1 --full retest-1` succeeded and reported three arms transferring. The reported analysis did not depend on it. Its four campaigns are the ones in the table above, and the funnel rebuilt from them is byte-identical to the report.

What changed, and what did not:

- **Changed, infrastructure only:** a campaign now fills a stage only as the screen's rules declare it, is sealed, and runs on its declared platform; the reproduction above is refused. Protocol 4 adds the `established` section. A selection version 2 is declared for later campaigns. The full list is in the pull request.
- **Unchanged:** the four manifests, results and seals (all verify, with the digests in the table above); the screen's shortlist, contrast, graduations and transfers; `report.html`, `funnel.json` and `paired.csv`, regenerated into a scratch folder and compared byte for byte; the report and the dated backup on Laconia's D drive, which matches its own SHA-256 manifest.
- **Checked, no effect on the findings:** the lowest population ratio against control was 0.709 at stage A, 0.625 at B and 0.865 at C, far from the 0.25 collapse line, so no stage was waived by a guardrail share. Protocol 3's figures are identical with the historical runner (`f489c877`) and the new one, on seed 22.
- **Not run:** no simulation was run again for these campaigns, and no new campaign was declared.
