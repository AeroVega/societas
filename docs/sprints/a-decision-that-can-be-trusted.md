# A decision that can be trusted

December 27, 2026. Sprint 1 of [the December 27 plan](december-27-playtest-plan.md). Branch `connie/trusted-decision` from `4999bd70` (#127), Windows debug build of the extension. The save version is unchanged.

**The goal:** at one settlement, a player can answer what is happening, what they can do, what it will cost, when it might matter, and what actually happened.

**Not yet judged:** no person has played this. The machine checks below show that the numbers agree and the buttons hold still. They do not show that the page helps.

## The fish at Ollauto

Taken in the real game at 1920 × 1080 from a copy of the playtest's "The first tool users" save: the place, the preview, the result, and Help their people.

![The place, the preview, the result, and the choices for its people](trusted-decision/fish.jpg)

Lower on the place page, the place afterwards, one unaffordable choice, the rain advice, and the Record.

![The place page further down, the place afterwards, an Acumen choice, Challenges and the Record](trusted-decision/after.jpg)

- **Situation first.** A place opens with its food in one sentence, then what happened lately, what you changed there, and what you can do. What they know, trade and keep is folded below.
- **Before you spend.** The preview gives the price, what you have, what would be left, and a forecast of food with its timing. The simulation makes the forecast by trying the change on its own land and putting it back.
- **While it is applied.** The preview you agreed to stays as it was. The order carries the price and the number of changes you were shown. The simulation refuses it, with the reason, if the price moved, the Mana is short or the change was already made.
- **Afterwards.** One page says what changed, what you paid and what you have now. The change and the price paid come from saved history, so they read the same after leaving the page or loading the save.
- **Steady buttons.** A page with buttons at its foot keeps its height while details arrive. A press that lands within 0.4 s of a different button moving under the pointer is dropped.

## What each finding turned out to be

| Finding | Cause | Now |
| --- | --- | --- |
| 39: buttons moved during descent | The panel grew as details loaded | The foot stays put; it moved 0 px during a flight in the real game (after the first 10 frames) |
| 40: preview changed to 300% while "Making it…" | The preview was planned again from the changed land before the page moved on | Frozen until the answer; the result shows price and balance together |
| 42: a year-1 voice spoke of two harvests and cattle | Calm lines ignored how people live and how long they had lived | Lines must fit the speaker's way of life and the time passed |
| 42: "food for 0 months" against 21 months | The Record's entry for a land change never stored food. The panel's 21 months is expected food, with 2 in store | New entries store it, older ones leave it out, and the two measures have their own names |
| 45: "1 Acumen", then a price of 2 | The 1 was the player's balance, placed where prices go | "From 1 Acumen", the full list with prices, and "Not enough Acumen" on the button |
| 52: "little change" against +3.3 and −105.1 | The preview counts months for each person; the report counts person-months over everyone | Each now also gives the other's measure, and the preview says when earlier weather overlaps |
| 55: rain advised at Thothotur though it did little | The advice was fixed text | Rain is offered only if its forecast adds food; otherwise the limit is named, with a better change if there is one |

## What the evidence says about the game

**Update, same day:** gatherers now keep a share of a richer land's food beyond their hands' day (`people::kLandHandShare`, 0.07). In the seed-1 probes a fish change adds about 10% to a forager village (5–20%), and every village's food moves with it. The figures below describe the rule before that change.

**Richer land hardly helps a young village.** At Ollauto the fish change moves expected food from 21.3 to 21.5 months for 8 Mana, though the land could then feed 465 people instead of 318. They already gather all that 150 people can. In "The first tool users" (3 places) and "The Varathi" (28 places), every place is limited this way, and neither rain nor any of the fish, game and soil changes passes the threshold for a suggestion. At Thothotur, 75 people in the opening save, rain adds nothing.

The pages now say this. It also means the first affordable choices in a new world have little to show in the near term, which is a design question for Connie rather than a fault in the page.

## Checks

On the final code:

- Native suite: all 684 passed in 161 s (usual limit 140 s). Four new tests cover the forecast matching the committed result, one charge at the quoted price with each refusal and the receipt after save and load, rain suggested only with a forecast, and voices that fit.
- Godot stages: smoke, opening and flow passed. The flow test (201 s, usual 180 s) now also covers the frozen preview, the steady foot, a repeated press and the receipt.
- The real game: two presses made one change, 10 Mana became 2, and the preview did not change while it was applied.
- All ten playtest saves are byte-identical to the copies made at the start.

Before that:

- The flow test failed twice, first on a script error and then on 5 checks. Both were mistakes in the new test, not the game.
- I stopped a baseline run of the native suite on unmodified `main`, so there is none to compare. The longer times are below the 1.5× that counts as slow, but their cause was not established.
- Frame rate was not measured.

## Known limits

- The save from the moment of the reported fish action (year 1, 178 people at Thothotur) is not available. The case was replayed from the earlier "The first tool users" save. The reported rain figures were not reproduced.
- Where two weathers overlap, the simulation still splits the shared result between them by a simple rule. The report explains that they share it; the rule is unchanged.
- In year 1, the fish goal ("at least 1 fish a year") is met by any catch, because no year has been counted. The page says that meeting it proves nothing. How it is judged is left for Sprint 2.
- The reason for a refusal is not saved, since nothing was spent.

## Playtest guide

For Connie, on a new world or "The first tool users":

1. Open Ollauto. Before pressing anything, say what is happening there and what the fish would cost.
2. Choose the fish while the camera is still flying. Did you press what you meant to?
3. Confirm, then find what you paid and what you have left. Save, load and find it again.
4. Open Help its people with too little Acumen. Is it plain that you cannot pay before you choose?
5. Read the advice under Bread for all. Would you know what to do next?
6. **Does the place page help, or is it one more dashboard?** Say what you would remove.

Then ask someone who has not seen the game to make one decision at a settlement, without coaching. Afterwards, ask them what they did, what it cost and what came of it.
