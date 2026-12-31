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

## Results

Not run yet.
