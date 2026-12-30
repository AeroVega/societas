# The Village Speaks

[Six states, one camera, 6 seconds](the-village-speaks/six-states.mp4) · [Flood to clean-up, 9 seconds](the-village-speaks/flood-to-mending.mp4) · [How it works](../street-life.md) · [December 29 plan](december-29-blind-playtest-plan.md)

Branch `village-street-states`, on `main` `d16e7d3b` (after #151). No simulation rule, price or save format changed: save version 67 stays.

## Before and after

The village of Gloyev in year 550, opened from the same save in the real game. The river stands high over its homes. Before, nothing in the street showed it.

![Before and after](the-village-speaks/before-after.jpg)

Close to one village, its people now act out what the simulation says they are living through: an ordinary day, plenty, want, a blow, or putting things right. A small classifier in the core picks one condition and its cause from saved state (`street::read`). The view turns that into crews, routes, props and water. There is no banner. The place's tooltip adds one line for a viewer who asks.

![The states](the-village-speaks/states.jpg)

The first six pictures and the six-state clip are one village and one camera. Nothing was staged: the village went through all six within seven years of its own history, and the capture only waited for the year. The seventh is another village, because Gloyev was not hit by a storm in that time.

## Blind viewing

**No human has been tested.** Two fresh language-model viewers were shown four frames and one full-size still of each clip, shuffled and unlabelled, and asked what was happening before they saw any list of answers. Both reported that project notes in their session told them villages would show conditions, so their confidence is probably inflated. They saw the clips before two small changes: the flood camp then stood partly in a garden, and the storm wreckage lay closer round the stall.

| Shown | Viewer 1 (confidence) | Viewer 2 (confidence) | Read as meant |
| --- | --- | --- | --- |
| Flooded | Flood, people running with goods (96) | The same (95) | Both |
| Mending after the flood | Flood gone, cleaning up (93) | The same (82) | Both |
| Thriving | Busy market, doing well (88) | Market day, prosperity (85) | Both |
| Hungry | Short of food, queuing for rations (75) | The same (78) | Both |
| Ordinary | Ordinary working day (70) | The same (80) | Both |
| Storm just past | Building work, perhaps repair (35) | Repair, perhaps after a storm (58) | Neither: read as recovery, cause unsure |
| Recovering from hunger | Ordinary day (55) | Good harvest (50) or ordinary (45) | Neither |

What confused them:

- **Hunger:** green gardens and goods on the permanent stall argue against it. Both also asked why the roofs were red. That is an older sign of trouble, left as it was.
- **Storm:** timber work was plain, but no building looks damaged.
- **Flood:** the water could pass for ice at first, and the bundles are oversized.
- **Recovering from hunger:** nearly the same as an ordinary day. The tooltip is needed here.

A test with people is still to do. The clips and the question order above can be reused.

## In the real game

A script played the real game with key presses, clicks and the wheel on a copied save: title, load, naming, Sandbox, down to the village, then pause, run, save, load, zoom and *Reduce motion*.

| Check | Result |
| --- | --- |
| Paused, then resumed | People hold still, then move |
| A season a second, 24 s | Flood, hunger, recovery, flood, clean-up, ordinary, harvest, ordinary, thriving. No scene lasted under 3 s except where a blow or the first look cut in |
| Save and load | The same state. In one of three runs the crew was also identical. In the other two it differed, most likely because the village's numbers had changed since that crew was set out |
| Out to about 2 km and back | The people go and the same crew returns |
| *Reduce motion* | Nobody moves; two changes of scene in 8 s at both speeds tried |
| Faster than a year a second | Only ordinary, thriving and lean are shown (flow test) |

This found three faults that the captures had hidden, all fixed. After a load while paused, people were set out on coarse land and stood 5 m under the finer ground that followed. With *Reduce motion* the three-second rule was skipped. The flood camp stood inside a walled garden.

## Cost

Radeon RX 9070 XT, High, 1920 x 1080, the same view with the street's people and without, alternating. Median frame, ms:

| Place | With | Without |
| --- | --- | --- |
| Gloyev, a village | 7.76 (GPU 7.51) | 7.71 (GPU 7.47) |
| Town 13, the largest looked at | 14.97 (GPU 14.71) | 14.92 (GPU 14.66) |

CPU time is the same. Setting a scene takes 2 to 10 ms, once, when the condition changes. Low and Medium presets and slower machines were not measured. Homes hide people behind them, as they should; nothing is drawn through walls.

## Checks

- Native suite: all passed, including seven new street life tests.
- `smoke`, `opening`, `audio`: passed.
- `flow`: passed on its last run, alone. An earlier run beside a capture failed one inherited check, "a flight set off in the middle of another", which depends on the frame rate. It takes about 272 s against a listed 180 s. The new street check takes under 0.1 s of that, and #151 reports the same slowness.

## Limits and gaps

- **Storms are the weakest sign.** Buildings cannot look damaged: that needs broken roof and wall models. The record keeps the last 48 strikes on the whole planet, so in a crowded world a village's repairs often go unseen.
- **Raids** are covered by tests only. No raid turned up in the saves looked at, so there is no clip.
- **Town scenes** were looked at in one town and are played out round its heart only.
- One place at a time. Others keep the plain walkers.
- The simulation does not know which homes are wet or hurt, nor any single villager. Those are chosen for the picture. [Street life](../street-life.md) lists what is known and what is drawn.
- People are drawn 1.35 times life size, to be readable from roof height.
- Not shown: eruptions, quakes and sickness (no reading for a single village), and cold or crowding as distinct scenes. They share the queue, and the tooltip gives the cause.

**A crash that is on `main` too.** Open the save, name the people, choose Sandbox, go close to the village, then save and load at once while paused: the game dies (three of three here, one of one on `main`). With a few seconds of play first it did not. Something in the interface makes endless deferred calls on deleted controls. It is not fixed here; the steps are in the [working notes](../working-notes.md).

## For the owner's playtest

1. Load a world some centuries in, run a season a second and stay close to a village by a river.
2. Before reading the tooltip, say what is happening. Then check.
3. Is the storm worth broken-building models next, or should recovery from hunger be made plainer first?
