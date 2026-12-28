# What would you save?

## Creative review, December 11, 2026

Societas has a strong premise hiding inside its weakest instruction. The README asks the player to lean back until something big happens. But deciding what counts as big is the best part of being a god. A band abandoning a fishing ground might be the most important event on the planet to the person who spent three winters trying to keep it there.

The question I want players to carry from one session to the next is **Who pays for the world I want?** People should surprise you. They can move away from the river you saved, thrive somewhere you neglected, or learn to live with a flood you tried to prevent. The player owns the intervention. People own their response.

### Where the game is headed

The recent work on recognizable peoples, evolving settlements and weathered ruins gives the world memory. Keep it. The risk is that the next dozen systems each add another thing to inspect. The roadmap puts extending planetary history ahead of making a commitment to anyone who lives through it. That order rewards building a more interesting planet before we know whether players want to stay on it.

Three places where the connection breaks today:

* The film carries billions of years of momentum into a naming dialog. Naming creates attachment, then the game asks for very little of that attachment. The new promise invitation belongs here.
* A weather preview lists up to four places. The core already knows who loses water beyond those rows. A player choosing whether to help needs to know about those losses before clicking.
* A warning tells you when to stop. It does not tell you how long to watch after helping. At top speed a whole experiment can pass before you see the first result.

### The first playable answer

In Part 2, open **Make a promise**. Take one promise now, save it for a crisis, or leave it alone. Each pays ten mana at the start. To earn ten more, keep your word and add at least one person-month of food production with rain or clear skies, after subtracting production lost elsewhere. The simulation compares each affected group’s production to the same season without those weather effects. This measures production, not food eaten or lost from stores. Each can be taken once in that world. A broken promise stays in the record. There is no game over.

* **Bread for all** asks whether the worst-fed group matters more than total growth. In 18 of 20 seasons every group must get at least 90% of its ration. To earn Acumen, also meet a weather goal for a community facing a food warning or crisis when you act. Both the cast and its verdict must fall within the promise. The mana bonus still depends on total food gained.
* **Put down roots** asks whether a place can sustain permanent homes. At least one village must stand in four seasons. Different villages can qualify.
* **Many fires** asks how much growth the land can bear. In eight seasons the population must reach the whole-person target set 2% above its starting level, rounded up.

The current season counts first. Seasons need not be consecutive. Someone must survive the final season. Use **Next season** to let just one run and stop. The gold dots and coral strokes show the results. Open the Record to trace the verdict back to the choice. The promises are private. A band has no idea what you wanted from it.

### A scene worth building toward

A flood threatens a camp you helped through its first winter. Clearing the sky will send rain toward another valley. A familiar ferryman there has already mentioned water over the landing. You recognize both places. You could spend your last mana on the sky, spend more to change the course of the river, or let the camp move. Years later, a person born in the new village walks past the abandoned hearth.

The test is whether a player can tell that story without reading a generated summary. The ferryman and the linked dilemma are a direction for future work. Weather transfer, moving groups, place records and ruins already exist.

### What to test before expanding

Give someone an unfamiliar world. Stay quiet. Watch what they do after naming, what they check before spending mana and whether they visit the same place again. Ask which place they would save if they had one rain left. After five years, ask what they think their intervention changed. Compare the answer with the record and the forecast, including any mistaken attribution.

In the native seed 1 opening at grid level 6, hands-off play met all three thresholds. That is why the second gift now depends on what the player contributed. The first gift remains free mana on benign terrain. Choosing roots after villages exist may be automatic. Growth may be impossible on a crowded plain. Once a goal is out of reach, waiting for the clock can feel empty. Compare a hands-off run with a deliberate intervention on the same save before adding more goals. If players pick whichever is already true, replace universal targets with local stakes that depend on the starting conditions. If they forget the people, bring an existing voice and its place into the decision before building another economy.

### Direction for the engine and art

Keep the seasonal simulation authoritative. A frame can skip seasons, so the renderer should read compact outcomes and spend detail on the place under investigation. The promise history uses one bit per season per choice. The map stays live under the panel. Future effort should go into showing two places affected by a single act, with recognizable silhouettes, terrain and sound at each. A global expansion earns its cost when something on the far coast changes a decision here.

### What the first experiment showed

In First Rains, the Aru begin with 300 people. From the same opening save, I chose Bread for all and replayed twenty seasons. Without weather, every season met the ration goal. Rain over the first group immediately reduced production by 95.5 person-months, yet every season still met the goal. Rain over the first group after twelve seasons added 30.8 person-months, yet two seasons fell short. Only the last run earned the bonus. Those are outcomes for one world. They do not establish that waiting always helps or that the people who gained food were the ones who needed it.

This is a sharper question for the next playtest. If players start optimizing the bonus while watching a group go hungry, should the world reward them for that? A future version could let a hungry community remember who lost out, then make that history matter when a different community needs its help.

Two useful design references are Sid Meier’s [Interesting Decisions](https://www.gdcvault.com/play/1015756/Do-Say-The-Right-Thing), on pacing and giving players the information to choose, and Tynan Sylvester’s [RimWorld design talk](https://www.gdcvault.com/play/1024686/-RimWorld-Contrarian-Ridiculous-and), on treating a simulation as a generator of stories. For Societas, the two tests belong together. Can I anticipate the cost before I act? Do I remember who paid it afterward?

### The Price of Rain

Two hundred years after First Rains, the Aru have spread out. Pin rain over Lilada. Follow the arc from the coast to the uplands. Davaikish expects more food. Peikai lies outside the dry circle, yet its river draws water from inside it. Click the runoff warning to visit Peikai, then **Both** to pull back.

Try leaving the wind alone first. Call rain, advance four seasons and open the largest loss. Try the same opening again and turn the wind. **Left** and **Right** cost two extra mana each time you cast. Comparing forecasts costs nothing. You can also walk away.

In my replay all three winds brought Davaikish about 52.5 extra person-months of food production. With the prevailing wind, Peikai lost 145.4. Turning right spared Peikai, but cost Deipeipeim 41.5. Turning left avoided a measurable production loss among the groups in that run. The choice came from the watershed and the places people had settled. There are no scripted penalties for these towns.

The forecast estimates food supplies and flags the largest community where the displaced weather changes river flow by at least 0.1% of normal. It can miss other risks. Weather history follows the last six casts. It credits each group with its share of the seasonal production change, showing the two ends of the storm separately in a tooltip. Simultaneous events share credit. This cannot tell us which people ate the food, or what their lives would have been like years later.

For a blind playtest I would leave the controls visible and give no instructions after the first rain. Does the player go back to the river? Do they spend some of their remaining mana there, or decide another storm would make things worse? Either answer means more if the player can name the place.

### Carry the Flame

The storm at Lilada has a prequel. In year eleven two homes have enough to eat today. Let the homeland keep the fire, and Laidaikei has lean seasons ahead. Move it and hunger comes to the homeland instead. One future includes people striking out to found Lilada on the coast during the next two years. That site is drawn in turquoise until the player acts. Leaving the flame in place for now still leaves room to intervene with weather or to change hands later.

In Part 2, press **B** to choose one community. The flame reduces that group's food requirement by a fifth. A branch belongs to this watch if it leaves the founding group or any of its new branches during the watch. It keeps its identity if it moves or changes people. The world pauses on each split. Click a settlement label or row and choose **See two futures**. Two isolated copies of the current world play out up to eight seasons, assuming no other intervention. A dashed line shows the first new band in that path. The forecast ends when the watch does, and it cannot tell you whether a place would be founded later.

**Pass the flame** commits it for four seasons, unless the group disappears or the watch ends. **Run to the next decision** stops for a handoff, a split or trouble at one of these homes. The main goal is 90 seasons out of 100 in which every branch gets at least 90% of what it needs, with at least one surviving group. If three different branches each carried the flame for four seasons as well, the player earns 12 mana. A verdict in the Record links back to the start. The map stays available until you light a new flame.

I tried leaving the flame in one home throughout the watch. It met the food goal but missed the sharing reward. Moving it to each new branch as soon as possible, then returning it to the first village, missed the food goal by one season. Waiting four more seasons before starting that rotation met both goals. These comparisons start at the lighting of the flame. The playable shortcut begins twelve seasons into that watch, at a split in the possible futures.

### The Third Path

Each column in **See two futures** shows the same season in both paths. A plus means every branch ate enough, a minus means at least one fell short. A gold edge marks a new camp. Pick a season to visit the projected location of the surviving group with the smallest ration. This leaves your choice of who receives the flame unchanged. **Rain there** pins a forecast for the weather you could send today.

Try **Beat both** in Carry the Flame. Once per generation, when both alternatives show a shortfall over eight seasons, the player can set a goal one season better than the stronger forecast. Time stays paused while they decide. The score travels with the world. A fast clock still stops at the verdict. The Record links it to the lighting of the fire.

In this opening, either course fed the family in six seasons out of eight. I kept the fire at home and sent rain there. The family ate well in all eight. There was no new camp. The marker at Lilada remembers the ground where one forecast put it. That difference matters if the player was hoping to see a coastal village. The game leaves that judgment to them.

### The Spare Bowl

In another history I gave each new branch a year with the fire and brought it home again. After the watch, two or more surviving keepers can carry the custom for another generation. A new custom can replace the old one. When ordinary trading fails, settled keepers of the same people with a surplus can send food to hungry former keepers. The usual route capacity and travel losses apply.

In this world Laidaikei sent the homeland 137.1 person-months of food. Only 128.8 arrived. Open **Spare bowl** to trace the first journey, read the memory and choose a new home to follow. The opening comes from advancing a real saved world until a delivery happens. The original journey remains visible even if its route closes.

### A sound from home

The fire has a three-note call. When a gift returns, the notes come back in reverse. Zoom toward a hearth or a storm to hear the place beneath the music. The score breathes in real time so the fastest clock cannot turn a hundred years into a burst of notes. Adjust **Music** and **World sounds** separately in Options. The music is written and synthesized by [score.py](../tools/score.py), the single instruments and the sounds of the world by [compose.py](../tools/compose.py). Python, NumPy and Blender's Ogg writer are only needed to regenerate them. [The opening](opening.md#the-score) lists the pieces.

### Rebuild the playtests

Run [export-playtest.ps1](../tools/export-playtest.ps1) from the repository root. It calls the [scenario generator](../tools/first_rains.gd) and checks the opening conditions. Keep the exported folder together. Open `build/playtest/Societas.exe` and select **Stories of the Aru**. Try First Rains, Carry the Flame, The Spare Bowl or The Price of Rain. These are alternate histories. Playing one never rewrites another opening.

Story saves are in their own subfolder. Use **Load a story save** in the story menu to resume one. The four `Play … .cmd` shortcuts still use the separate tool folder. Saves load from format version 51 on (`Simulation::kOldestSaveVersion`; the current one is `kSaveVersion`, 52); older saves are refused with a clear version message.

After export, these checks exercise the title and saves, the audio mix, and the handoff through to the next generation. Look for PASS in each log. A frame limit can also end Godot successfully.

```powershell
. ./tools/common.ps1
& (Get-GodotPath) --headless --path game --quit-after 3000 --script res://tests/story_test.gd -- --story-test
& (Get-GodotPath) --headless --path game --script res://tests/audio_test.gd -- --check-audio
& (Get-GodotPath) --headless --path game --quit-after 3000 --script res://tests/generation_test.gd -- --check-audio "--open=$PWD/build/playtest/Fire.soc" --look-cell=19378 --flame
```
