# Street life

Close to a village, its people act out what the simulation says they are living through. There is no status banner: the crew, their pace and posture, their loads, the props and the ground carry it. The place's tooltip gives one line for a viewer who asks.

Three parts, each with one job:

| Part | Where | Job |
| --- | --- | --- |
| The reading | `sim/core/src/sim/street_life.cpp` (`street::read`) | Derives one condition and its cause from the saved state. Changes nothing, is never saved. |
| The scene | `game/scripts/street_life.gd` | Turns the reading into crews, routes, props and water for the one place the camera is close to. |
| The figures | `sim_trade.cpp` (`step_street_folk`), `street_folk.gd`, `street_folk.gdshaderinc` | Moves each person along their route and poses the limbs. One mesh and one draw call for everybody (and one more for their shadows). |

`SimCore.get_street_readings(ids)` is the shared, read-only contract. Any view may ask for it: id to `{condition, cause, strength, since_years, short_of_food, hungry, dry, high_water, harvest, crop}`.

## Which condition is read

First match wins. A blow is acted on before anything else, and hunger now comes before anything still to be put right.

| Order | Condition | When |
| --- | --- | --- |
| 1 | Struck: raid or storm | In the last season (0.25 year); of two, the later. A storm counts only if it cost them something: a life, 1% of a year's food or 5% of the crop. |
| 2 | Struck: flood | The season's river stands at 2.0 times normal or more, and they live on the flood ground. |
| 3 | Lean, hungry | Rations are cut now (`ProblemStage::Crisis`). |
| 4 | Mending: raid or storm | Within a year of the blow. |
| 5 | Mending: flood | The year's crop lost 5% or more to water, by a river, homes still on the flood ground. |
| 6 | Lean, warned | The food warning stands (`ProblemStage::Warning`). |
| 7 | Mending: hunger | They ate less than 95% of their need over the last year. |
| 8 | Thriving | Settled, eight seasons without hunger, 1.6 years' food for the year ahead and 0.4 goods traded a head a year. |
| 9 | Ordinary | Otherwise. |

What else holds is told beside the condition (`short_of_food`, `hungry`, `dry`, `harvest`), so a flooded village that is hungry still says so.

## What each one looks like

| Condition | People | Ground and props |
| --- | --- | --- |
| Ordinary | Out to the fields with a hoe, gardens, well and store errands, a few talking | None added. In the harvest season sheaves are carried in and ricks stand by the store. |
| Thriving | A crowd at the stalls, sacks carried from store to stall, knots of talkers | Market stalls with goods beside them |
| Lean | A line at the store with empty baskets, heads down; people sitting against their walls; slow walkers. When the rain or river has failed, water on yokes. | Empty skids by the store. The roofs' amber and red are older and unchanged. |
| Struck, flood | From the wet homes with bundles, running to the highest ground their streets reach, and back; others wave them up | Water standing in the low streets |
| Struck, storm | Planks carried clear, shovels, someone calling for help | Homes and barns with their roofs torn open, trunks and broken timber before them |
| Struck, raid | Everyone drawn in to the square with bundles; a watch with spears where the streets leave | None |
| Mending, flood | Shovels in the mud, baskets of silt carried off | Silt and pools where the water stood |
| Mending, storm or raid | Mallets at the walls, planks carried from the store | Woodpiles and the last trunks. After a storm the roofs are re-laid, then patched. |
| Mending, hunger | Sacks carried in from the edge of the place, hands in the gardens | Some full stacks, one empty skid |

## What is known and what is drawn

The simulation knows villages, not villagers. What it does not know is chosen for the picture and must stay plausible:

- **Who and how many.** The crew is a sample, 12 to 72 people by population. Nobody has an identity.
- **Where.** Every route runs between real spots of the town plan (homes, store, landing, street ends, gardens) along its own streets, over the land as drawn.
- **Which homes.** The simulation knows how far the river stands over the flood ground, not which homes are wet. The water covers the lowest homes first and fills the drawn land to that level from the river's side. How many homes a storm opened follows from its wind and what they build of (`street::storm_homes`), and holds beside any condition. Which ones is drawn by lot from the storm and the place's seed (`TownDresser._storm_hurt`), and the crews work at those. After a raid the buildings are not damaged.
- **The market.** Stalls stand for the trade the village has had over recent years (`trade_avg`), not for a fair on a given day.

## Time, motion and distance

- The people move only while time runs. Paused, everything holds still and the posture and props still tell the state. *Reduce motion* does the same with time running: a change of condition is then a cut, never oftener than every three seconds.
- When the condition changes, the old crew leaves over about four seconds and the new one comes out of its doors. If time stops halfway, the new scene is shown at once, because warnings and crises pause play as they arrive.
- A scene stands at least three seconds, except that a blow cuts in.
- Faster than a year a second a season's flood lasts a fraction of a second, so only ordinary, thriving and lean are shown.
- After a load or a long flight the land comes in finer over a few seconds. The scene looks at the ground under it four times a second and is set out again when that has moved.
- One place at a time, within 0.9 km (times the preset's range scale). Beyond that, and at every other place, the plain walkers of `town_activity_view.gd` go on as before. Carts keep carrying what `TownFlow` says moved, now along the streets at the place in focus.

## Buildings in a state

A home or barn has torn, mending and patched models beside its whole one, made by a pass over it (`game/assets/art/src/building_states.py`). In the game `homestead/ell` torn is `homestead_torn/ell`; `SceneryAssets.in_state` gives the key, or the whole building's where there is no such model, and `SceneryAssets.whole` goes back. Choose the state last: size and place follow from the whole building. What changes a state must also be in the village's layout signature (`SimCore::places_diff`), or the place is not laid out again.

## Adding a sign

Rest it on a field of the reading. If the field is missing, add it to `street::Reading` with a test, not to the view. Keep the crew's signs, the props and the ground saying the same thing, and check the still picture as well as the clip. `tools/settlement-shots.ps1` films a place at a chosen year (`"until"`) from a fixed camera; `sim_tests -ns -tc="street life: survey*"` with `STREET_SAVE` lists which places pass through which states in a save.
