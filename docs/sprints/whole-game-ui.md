# Whole-game UI

**Status: both stages are built. The pull request waits for the owner's final playtest and merge.** Stage 1 was a playable slice of Chronicles. Stage 2 takes the same direction through worldbuilding, emergence, the choice of a mode, Sandbox and the rest of Chronicles.

The goal: look at the world, know where you are and what you can do next, then see what your choice meant without hunting for the right menu.

## Play it

```powershell
git lfs pull
tools/whole-game-ui.ps1            # Chronicles, paused over Hilim
tools/whole-game-ui.ps1 -Sandbox   # the same save as Sandbox
tools/whole-game-ui.ps1 -NewGame   # the title: a new planet, emergence and the choice of a mode
tools/whole-game-ui.ps1 -Check     # plays all three by itself; captures go to build/whole-game-ui/
```

The first two open [peoples_apart_y1100.societas](peoples-you-can-tell-apart/peoples_apart_y1100.societas) (seed 22, year 1101 on screen, 330 Mana, 0 Acumen). It is only read, and anything you save goes to the tool runs' own folder, `user://tool_saves`. `-NewGame` is the ordinary game, with your own settings and saves.

## Final playtest checklist

**Worldbuilding** (`-NewGame`, then **New game**)

- [ ] The workspace opens on **What will be hard**. Each of the five tabs says what it is for, and one is open at a time.
- [ ] Choose a brush in **Land**, use it, then press `Esc`. Click the globe: the page tells you about that land, and Back returns to the tab you left.
- [ ] **Map layers** opens on the left. Choose Temperature, close the panel: the colours stay, with their key.
- [ ] **Begin the age of life…** says what locks for good. **Keep building** changes nothing.
- [ ] **Choose where they begin** reads any land you click, and refuses land that can't feed people, with the nearest that can.

**Emergence and the choice of a mode**

- [ ] After the film, name the people. Then compare Sandbox and Chronicles side by side; nothing is chosen for you, and **Back** keeps the name.
- [ ] The game opens on **The world**: who needs help, the peoples, what you can take on, and ways to look back.

**Sandbox** (`-Sandbox`)

- [ ] No Mana or Acumen in the bar, and no prices on the pages.
- [ ] Click open land, choose **3 rings**, then a change. The plan names who gains and who loses. Make it: the land's page is there for the next one.
- [ ] On a town, **What the land holds** also changes what the village stores, sows and keeps.

**Chronicles** (`tools/whole-game-ui.ps1`)

- [ ] The walk below: a town, its route, the partner and back; a paid change; its watch; the generation; the report.
- [ ] Choose **Rain** under **Powers** and click the land. The forecast is held there and nothing is spent. Turn the wind, compare, then **Cast rain** or **Put it away**.
- [ ] **Help a people** (from **The world**) lists every Great Person, rite and project by kind. Choose one, then a place on the map.
- [ ] Open the **Record**. **Go there** moves the map to where it happened and leaves the Record open; Back returns to the page you came from.

**Anywhere**

- [ ] `Esc` always steps back once: the tool, the page, then the menu.
- [ ] Try 1280 × 720 and an interface scale of 125%. Every page's main button stays in view.
- [ ] Load one of your own older saves. It keeps its rules, and **Choose a mode** is in the bar.

## A walk through Chronicles

1. **The town.** Click **Hilim**, the town in the middle of the screen under the sun badge. Its page says what is wrong, what it lacks, who it trades with, and what you can do there with the price beside each.
2. **The route.** Under **Who they trade with**, choose **Hadi**. The page shows what goes each way, how much is lost, and what the route is to each end. **Follow the cargo** rides along it; **Return to your view** puts the camera back. **Visit Hadi** opens the partner. Step back with the link at the top left, `Esc` or the mouse's back button: each step returns to the page and the view you left.
3. **The change.** On Hilim's page choose **Enrich the soil** (10 Mana). The plan shows now and after, who it touches, what the game will look for, and what you have left. **Spend 10 Mana** confirms; **Don't** or `Esc` costs nothing. The change is then followed on the **Generations** page, which the top bar opens at any time and which counts the seasons left. **Let time run until it shows** stops when it is judged.
4. **The generation.** When it holds, **Let 30 years pass**. The report has three parts: what your change did (judged by the game), Hilim then and now (measured, not explained), and what else happened (seen, not judged). **Visit** goes to a consequence, and Back returns to the report.

## What was wrong

Read from the code and from [the old town card](whole-game-ui/before-town.jpg), [route card](whole-game-ui/before-route.jpg) and [resource editor](whole-game-ui/before-resources.jpg) over the same save.

- Clicking a town opened its *people's* card. Nothing opened a town, so its needs, trade and possible changes sat in three places.
- A route, the resource editor, Generations and Acumen each had a panel, a position and a way to close. None led back to the one before.
- The editor asked which resource to change before saying what the place lacked.
- A watch lived in a panel the player had to know about, and the jump was a button in it.
- After a jump, judged results and things that merely happened were listed together.
- Clicking where a route crosses a river opened the river gauge, although the tip under the pointer named the route.

## The direction

- **The map is the main view.** One bar holds the mode, what can be spent, time, and the ways in to everything else.
- **One workspace, on the right.** It follows the selection, and remembers the pages behind it with the view each was read from.
- **A page is laid out for its task.** A place reads as trouble, needs, trade and actions; a route as two ends with goods between them; a plan as now and after; a report as a table of two years.
- **Amber means the next step or the selection.** Violet is Mana, gold is Acumen; green and red are gain and loss, always with a word.
- **The left edge is the map's own**: its layers, who is followed, and news. Each waits when there is no room.
- **Reading costs nothing.** A change is planned, a weather forecast is held, and only the button that names the act spends.
- **Say how a thing is known.** A watch compares with the day the player acted, except weather, which is compared with the same seasons without it. Each page says which.

Type is Alegreya Sans, with Alegreya Italic for what people say (both under the SIL Open Font License, in `game/assets/fonts/`).

## How it is built

The shell is in [`game/scripts/ui/shell/`](../../game/scripts/ui/shell/): [`game_shell.gd`](../../game/scripts/ui/shell/game_shell.gd) (bar, workspace, trail, map marks), `shell_theme.gd`, `shell_page.gd` (the parts pages are made of) and one file per page. It reads live simulation data and calls the commands the old interface calls. No rule, price, mode restriction or save field changed, and there are no C++ changes.

`Part2Hud.PANELS` names the longer tools (the powers, Acumen, Carry the Flame, Challenges, the Record, voices and others). The workspace borrows one at a time and gives it back, so each keeps its own content current.

What the shell replaced:

| Before | Now |
|---|---|
| Worldbuilding's left panel, layer bar and column of maps | One page with five tabs, and **Map layers** on demand |
| The climate inspector | A page of the workspace, with a way back |
| A chip and a pinned card for each people | **The world**, and a page for each people |
| The tool dock and its six tabs | **Powers**, one list by what each works on, then a page for the power in hand |
| Sandbox's resource editor | The land's page, with its reach |
| The Generations panel, the route card and the Record and voices sidebars | Pages on one trail |
| One 51-line menu for Acumen | A list by kind, with what each does and its price |
| One dialog for the name and the mode | Two steps, the second a comparison |

Three behaviours changed with it:

- **Weather is held where you click, then cast.** One click used to pay at once. Shift-click still does.
- **A layer's small map can no longer be hidden by itself.** They all show in Map layers.
- **A click that begins on a panel never reaches the land behind it.** Before, a page that changed as its button was let go could select the land underneath.

## Before and after

| | Before | After |
|---|---|---|
| Worldbuilding | ![Before](whole-game-ui/before-building.jpg) | ![After](whole-game-ui/after-building.jpg) |
| What locks | ![Before](whole-game-ui/before-commit.jpg) | ![After](whole-game-ui/after-commit.jpg) |
| Where they begin | ![Before](whole-game-ui/before-start.jpg) | ![After](whole-game-ui/after-start.jpg) |
| The choice of a mode | ![Before](whole-game-ui/before-mode.jpg) | ![After](whole-game-ui/after-mode.jpg) |
| Part 2's first look | ![Before](whole-game-ui/before-world.jpg) | ![After](whole-game-ui/after-world.jpg) |
| Changing the land in Sandbox | ![Before](whole-game-ui/before-land.jpg) | ![After](whole-game-ui/after-land.jpg) |
| A held forecast | ![Before](whole-game-ui/before-rain.jpg) | ![After](whole-game-ui/after-rain.jpg) |
| Acumen | ![Before](whole-game-ui/before-acumen.jpg) | ![After](whole-game-ui/after-acumen.jpg) |

The Chronicles journey, from stage 1:

| Town | Route | Plan |
|---|---|---|
| ![Hilim's page](whole-game-ui/after-town.jpg) | ![The route](whole-game-ui/after-route.jpg) | ![The plan](whole-game-ui/after-plan.jpg) |

| Watch | Held | Report | Visit |
|---|---|---|---|
| ![The watch](whole-game-ui/after-watch.jpg) | ![It held](whole-game-ui/after-held.jpg) | ![The report](whole-game-ui/after-report.jpg) | ![A consequence](whole-game-ui/after-consequence.jpg) |

At 1280 × 720: [Hilim's page](whole-game-ui/after-town-1280x720.jpg). The route tip in some captures is the computer's own pointer resting on the map.

## Checks

Run on Windows 11, Radeon RX 9070 XT, Godot 4.8, December 2026.

| Check | Result |
|---|---|
| Three journeys with real clicks ([`slice_shots.gd`](../../game/scripts/slice_shots.gd)): worldbuilding, Sandbox, Chronicles | 0 failed at 1920 × 1080, 1280 × 720, and 1920 × 1080 at 125% interface scale |
| Flow test (`--flow --settle=10`) | Pass, 386 checks |
| Smoke test | Pass |
| Story test (`story_test.gd`), first opening only | 17 checks pass. The other three openings could not be run, see below |
| Documentation links | Pass |
| The shell's own frame work | 0.03 ms a frame on average, 0.06 ms at most, over 300 paused frames |
| Native tests | Not run here: no C++ changed. CI runs them |

**Not run: the generation test and three of the four story openings.** `tools/first_rains.gd` builds their saves and stops with "The two futures no longer tell the intended story": the simulation no longer produces those openings. This branch does not touch the simulation or that script.

Failures on the way, all fixed:

- Stage 1: the first journeys missed the town because its site had no height until its models were drawn. A click on a route could select the river under it. The first full flow run failed on a script reading key codes.
- Stage 2: journeys found the click that reached the land behind a panel, and a weather power that paid on its first click. Two flow runs did not start (a variable declared twice in the test). The next failed 8 checks and the one after it 4: most expected the old layout, but one was a fault, where a held forecast drew the view so far back that the close-up land and its rivers went. The story test found that a forecast asked for before the view arrived stayed refused; it is now asked again.
- Tests changed with the layout they describe. In the story test, a count of 10 Acumen choices and a flat price of 6 Mana for sea mist were already out of date; it now checks all 52 choices and the price the forecast gives. The flow test's limit for worldbuilding's height went from 720 to 760 px (725 measured), because the page now scrolls when a window is shorter.

In the journey, richer soil at Hilim held (grain 10,573 to 14,474 a year). Over the 30 years that followed Hilim went from 9,293 to 11,983 people and stopped buying timber.

## Known limits

- **Two names for one place.** Pages and forecasts use the town's name; news, the Record and some voices still use its valley's.
- **Lit routes.** Pointing at another route puts out the selected one's light until the pointer leaves.
- **Then-and-now figures last for the session.** They are not saved, so a jump reported after a reload has no table.
- **Below 1,700 px wide the bar shows icons without words**, with the words in their tips.
- **Some of the core's own lines read poorly**, such as "3 months of food of what they use" for salt.
- **Tested on one save in the age of life**, and on the default world before it. The older-save path is checked by the flow test and not by a journey.
