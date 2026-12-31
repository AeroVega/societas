# Gradual agriculture, Phase 5

## Declaration before runs

One intervention. Keep the two bars at 1.45 and 1.0. Protocol 5 extends 4. Selection 2.
Annual additional share of food workers and district reserved for plots is capped at
0.001 (slow), 0.005 (moderate), 0.02 (fast), versus the unchanged control.
At continuous success these span at least 500, 100 or 25 plantings to assign half the hands.
Local output can cross half sooner, later or never. No age lock. No player, no aggregation.
Use the previous screen's world and limits. Sample every 25 years, check milestones annually.

After a guarded control pilot on seed 1, Tachi screens 1,3,7,9,13,22 at level 6
through year 500 alongside Laconia at level 8 on 1 and 7 (reference opening and
exceptionally narrow fixed reach). Each seed starts with its own control. Hold out 2001 to 2012.

Primary event is half of annual locally produced food entering storage as grain,
excluding transit and trade. Compare global count of qualifying regions ever inhabited
at this event, also report fixed reach and the old half-farming label. Report missing
events as censored, with year-500 coverage separately. Proposed meaningful signal
requires at least four of six paired worlds reaching majority at least 25 years later
with at least two additional regions by majority, and positive median global region
gain by year 500. Report non-crossers separately even if they spread widely.
Reject any arm below 25% of paired final population on any screen or pilot seed.
Require at least five screen seeds with final population 0.5 to 2 times control,
year-200 mobile share at least half control, year-500 hungry share no more than
five points above control and CPU within 2x. Flag the same misses on either pilot.
No pooled estimates, no weighted score. Merge identical measured outcomes
(shares within 0.05 points, other outcomes exact), ignore hashes for selection.
Only if qualified, declare distinct representatives plus control before expanding
to 101 to 124 on Tachi, independent Laconia level 6 and bounded level 8 validation.
Nothing adopted. Phase 9 stays paused.

The [original declaration](../../tools/research/campaigns/plots-5.txt) retains four
question marks introduced by shell encoding in place of punctuation. The ranges
above restore that punctuation. The executable thresholds and panels are unchanged.

## Mechanism

Only the headless research runner sets the switch. A band can build a seasonal
camp, winter there and build a village under the original shelter and reserve
rules. A camp is a home state. Recurring seasonal rounds are not modeled.
A village can remain permanently without grain. The old Gardens practice
enriches gathering. Here a tended plot means an actual share below 10% reserved
for grain, mixed means 10 to under 90%, and field-dominant means 90% or more.
Expansion and contraction change the allocation. These are observation bins.

- Entry still needs a wintered village, suitable wild or carried crop, local rain
  or river water, and the original advantage over people, wild food and pasture.
  Set aside one rate increment, paying 0.35 annual rations per new worker out of
  stores above 0.24 a head. The first crop uses the ordinary domestication path.
  Seed access is a held kind, not a separate count of viable seeds.
- Assign fraction p of available food hands and district to crops. Remaining
  gathering, fishing and herding take 1-p of the normal seasonal catch on the
  same free-hand budget, including its land bonus. The crop gets no wild yield.
  In the reserved area, clearing is capped at 1.5 annual rations per assigned
  person, divided across the footprint. Unworked reserved land rests. A field
  produces the lesser of crop-specific land and farm labour capacity, times
  skill efficiency. Weather, wildlife, storms and blight still act. Grain
  enters storage only at harvest. The crop and gathering paths share stores.
- Efficiency starts at 80% and rises to 100% as skill closes 10% of its gap
  each successful season. Annual harvest under 0.75 per assigned person or
  loss of seed cuts skill and assignment by 20% and retires an additional
  rate increment. Zero abandons the plot. A fresh attempt must pay again.
  Otherwise, expand by rate times efficiency only if grain returns at least
  one ration per assigned person and matches other returns or land pressure
  reaches 0.85. Cash the investment from real stores. At most 95% farm.
- Land pressure uses the combined available land and weighted labour. Births
  use the previous year's combined receipts and weighted growth rate. Ration
  planning interpolates between seasonal gathering and the harvest wait.
  The dominant way switches at half the assigned hands. Existing discrete
  culture, storage, status and technology rules still see that way. Settler
  destinations still consider potential land. New bands inherit no cleared plot.
  The culture system's craft labour and the simplified domestic footprint
  remain approximations. This is one intervention with several linked terms,
  not an estimate of historical rates.

The annual ledger counts food by the four storage kinds at production, before
spoilage and consumption. Imports, transit, withdrawals and existing stock do
not count. This measures local production dependence, not diet. Control fields
include a wild component which is booked by kind. Labour is assigned worker-
seasons, including the harvest cycle's lean season. The legacy first crop can
claim 65% of field labour alongside gathering. Count both assignments and
divide field assignments by their sum. No equivalent overlap in treatment.
The control has no fractional plots. Compare grain and labour directly, and
read mixed years as time in the new allocation state. Annual sums of population
shares give population-weighted years. Shorter events between looks may be missed.

Group plot state and the world ledger are transient and excluded from game saves
and state hashes. Loading returns to normal rules and discards plot state.
Ordinary consequences such as stores, held kinds and dominant way remain in a
save. These runs start from seed and never resume from a save. Compare samples
as well as hashes for repeatability. The diagnostic aggregate path is excluded.

## Level 8 pilot

Moderate adoption on seeds 1 and 7 reached half grain in years 410 and 335.
At that point each had four more inhabited regions than control at its own
crossing in year 4. By year 500 the differences were +1 and -7 regions.
Moderate ended at 24.3% and 19.9% of control population, despite growing
244 and 116 times over founding. Neither fast run added a region at its
crossing (years 79 and 116). Slow never crossed on either seed.

## Reproduction

The declaration above is part of the sealed plans. Use the clean runner commit
in `tools/research/gradual.py` and the two queue roots under the ordinary
research store, `phase5/tachi` and `phase5/laconia`. Use the station's
keep-build and deploy commands for Tachi, keep-local for Laconia. Each command
takes its own `--queue` before the verb. Run `gradual.py declare guard screen pilot`
once. Use `gradual.py dispatch guard` to run and seal the Tachi pilot. Verify it with `gradual.py verify guard`.
Only then run the same dispatch command separately for screen and pilot in concurrent processes. Each dispatch verifies its build and seals and exports its results. The worker's home, guard, latch and lock stay shared across Tachi
builds. A refusal or interruption needs inspection. Never restart after a latch.
`gradual.py verify guard screen pilot` checks the
two queues together. `plot_report.py` rebuilds paired.csv and report.html.

## Findings

Keep the current game rules. Gradual plots changed what people produced and prolonged mixed subsistence, but people usually stayed near home. No Level 6 treatment reached half grain at least 25 years later with two additional regions. All three rates failed the population floor. No shortlist, 101-124 expansion, independent Level 6 reproduction or larger Level 8 panel followed. The 12 confirmation seeds remain unused.

All 32 panel jobs had camps in year 1 and villages with plots by year 2. The control label reached half in year 2. Actual grain reached half in year 4 on five coarse seeds and year 61 on seed 7. Slow and moderate never crossed at Level 6. Fast crossed in years 360, 410 and 412 on three of six seeds, with zero, one and zero additional regions respectively. At year 500, median regions ever inhabited fell from 49 to 8, 8 and 4.5 for slow, moderate and fast.

The population veto measures shortfall against control. Every treatment grew at least 26 times from founding and no world lost more than 4.2% in its worst year. At Level 6 median annual production per head ended above control in each arm. Mobile years fell, too. The results fit slow growth in settled places better than widespread starvation. On coarse seed 1 the moderate arm kept just 0.5% of food labour on plots through year 300, still in three villages. Profitable gathering and weak land pressure can leave a small plot small.

Fishing and gathering persisted, but no annual observation found herding in any arm. Only coarse seed 7 had multiple peoples by year 500, with eight in control and three under each treatment. These panels do not establish whether the model can sustain a herding alternative.

The two Level 8 moderate runs both added four regions by majority grain, but finished at just 24% and 20% of control population. By year 500 their land differences were +1 and -7. This is a reason to keep testing resolution early, without claiming transfer. Review the trade-off before trying another mechanism. Phase 9 stays paused.

## Evidence

The self-contained report and paired.csv are in phase5 under the research store.
The three sealed campaigns used runner commit 36e956534190652c0908f56f8a0c956f79b9fcd1.
The guarded repeat matched all measurements of the first screen control.
The six screen controls matched screen-1 at 126/126 checkpoints and the two
pilot controls matched full-1 at 42/42. The post-screen design comparison
initially refused the punctuation correction in this file. Verification now
reads the archived declaration, checked byte for byte after trimming against
the worker commit. All original results and manifests were retained.

| Campaign | Years measured | Dispatch seconds | CPU seconds | Manifest SHA-256 |
| --- | ---: | ---: | ---: | --- |
| plots-guard | 500 | 23.0 | 22.2 | 1e3be2edb7029d706e0d2529b80afef7b3eb01e3df8519b0812c7206a707d97a |
| plots-screen | 12,000 | 561.8 | 542.1 | c30418e1e2e2c62da8f523cb9c798751b57fde46223d7358996f1097f210721f |
| plots-pilot | 4,000 | 135.6 | 202.0 | de3e93cd9049c1ae59a92b93ec6ce363d549119a1be5d8d5daa497715e904443 |

Tachi peaked at 56 C and 174 MB. Laconia peaked at 885 MB. Both workers
ran two threads. Only Tachi was thermally guarded, with one CPU of aggregate
quota and swap disabled. The laptop was left idle with no latch and turbo off.
