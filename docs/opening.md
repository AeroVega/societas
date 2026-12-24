# The opening

From the first black frame to the first input in Part One, the player is in one place: the dust and rock a planet is made of. The mark puts itself together, the field appears behind it, New Game moves a step nearer, and Create planet makes the field fall together into the planet they asked for.

## The parts

| Part | File | What it does |
| --- | --- | --- |
| The field | `game/scripts/opening/primordial.gd` | One 3D stage (star, disc, dust, rocks, great rocks, collisions, impact bursts) that the `Game` autoload keeps while the title, the new-game page and the film change over it. `Primordial.ensure()` makes it or returns it; `Primordial.dismiss()` frees it. Everything in it is placed in shaders from two clocks (`motion.gdshaderinc`), so the CPU does almost nothing each frame. |
| The title | `game/scripts/ui/title.gd` | The splash, the mark and the menu. The splash plays once a run; any key passes it. |
| The mark | `game/scripts/opening/emblem.gd` | Puts the emblem together from its own parts in the splash, in 6 seconds. Every picture is a function of its time `t`. See [The mark](#the-mark). |
| New Game | `game/scripts/ui/new_game.gd` | The same choices as before. It makes no planet; it hands a config to `Game.form_planet`. |
| The film | `game/scripts/opening/formation_film.gd` | Every picture is a function of its time `t`: three great impacts at 10.0, 15.6 and 22.6 s, the crust clearing from 27.6 s, the end at 38.5 s. |
| Reading ahead | `game/scripts/opening/backstage.gd` | Loads the play scene's scripts, shaders and models one a frame behind the title, so confirming does not stop the picture. It also draws each thing the film brings on once, in a small viewport nobody sees (`DRAWN`), because the graphics driver builds what a thing needs when it is first drawn. A new material or mesh layout in the film belongs in that list. |
| Look | `game/scripts/opening/opening_look.gd` | The warm theme and the serif of the menu. |
| Sound | `Soundscape.opening(cue)` in `game/scripts/soundscape.gd` | The score (`tools/score.py`), and under it the pad, the swells and the impacts (`tools/compose.py`). See [The score](#the-score). |

## How the player's own planet gets into the film

1. `Game.form_planet` sets `hold` in the config and puts the film on the screen. The play scene builds behind it, a part at a time (`main.gd`, `step()`).
2. The simulation makes the planet and holds it at tick 0 (`WorldConfig::hold`). Holding is the runner's state, not the world's: it is not saved, and it changes no result.
3. Once the planet is known, the whole stage is turned into its frame. The picture does not change, but the star now stands where the planet's sun is, with the planet's tilt.
4. Under the flash of the third impact the film's own ball is replaced by the play scene's globe, with a molten surface laid over it (`molten_globe.gdshader`). It reads the planet's elevations: heights clear first, basins last.
5. The camera ends exactly where the play scene's camera stands. `main.opened()` then makes that camera current, fades the interface in and calls `SimCore.release_hold()`, and time starts.

If the planet is not ready by 17.4 s, the film waits there, with the field still moving. After 60 s of waiting it gives the screen to the play scene, which shows its usual progress.

## Skipping

The cancel key (`Esc` unless rebound) or the button at the lower right skips. The screen fades to black, waits for the planet if it is still being made, and opens on the film's last picture. **Options > Planet formation** turns the film off for good, and **Reduce motion** has the same effect; both use that same short path. All of them hand over the same planet, byte for byte: `game/tests/opening_test.gd` compares the saves.

Loads, stories and tool runs never see the film.

## The mark

In the splash the emblem is made, all of it at once: the hills engrave themselves outward from the middle, the three planets run round their orbits and draw them, the tree grows from a shoot and opens leaf by leaf, the houses go up stone by stone and tile by tile, the river comes down its bed, and the name is poured letter by letter. At 5.15 s everything is in place and the whole picture takes over; at 6 s a gleam has passed over it. Then it stands still while Part One is read ahead, as before. Any key passes it. With **Reduce motion** the whole mark fades in instead.

Nothing is redrawn. `tools/emblem_parts.py` cuts `emblem.png` into 703 parts (276 leaves, 135 stones, 209 tiles and so on) along the engraving's own dark lines, and each part ends exactly where it was cut. It writes four files:

- `emblem_ids.png`: which part each pixel belongs to
- `emblem_flow.png`: when the ground appears, and how far down the river each point lies
- `emblem_arcs.png`: the orbits without their planets, carried on behind the tree
- `emblem_parts.json`: where each part hangs, and the tree's branches

The outlines in the tool were read off this picture, so a new emblem needs new ones. `py -3.12 tools/emblem_parts.py preview.png` draws the cut in colours.

The title shows the emblem a shade deeper than the file is stored (`emblem_look.gdshaderinc`). The parts go through the same step, so nothing changes when the whole replaces them.

`game/assets/branding/src/` holds the two supplied pictures. `tools/brand_assets.py` makes `emblem.png` (the title), `icon.png` (the window) and `icon.ico` (nine sizes, 16 to 256) from them. `tools/set-exe-icon.ps1` puts the icon into `Societas.exe` when the launcher or a playtest is built.

## Rebuilding the art

```powershell
blender --background --factory-startup --python game/assets/art/src/asteroids.py -- textures
blender --background --factory-startup --python game/assets/art/src/asteroids.py -- rocks
py -3.12 tools/brand_assets.py
py -3.12 tools/emblem_parts.py
py -3.12 tools/compose.py
py -3.12 tools/score.py
```

`tools/score.py` takes about two minutes and needs Blender for its Ogg writer. Name a piece (`tools/score.py field`) to render only that one, and add `--mix <folder>` to get each piece whole, as a `.wav` to listen to.

## The score

`tools/orchestra.py` holds the instruments and `tools/score.py` the music. Every sound is computed, from no recording. A section is many players, each with their own tuning, timing and vibrato, heard through the wood of the instrument and one hall. The plucked gut, the reed and the clay bell are the ones the game already had.

| Where | Piece | What it does |
| --- | --- | --- |
| Splash | `mark` | Plucks quicken with the stones, a bell sounds for each letter, and the chord is whole when the mark is. |
| Title and New Game | `field` | 102 seconds, repeated without a gap. The fire's three notes (D, A, D) grown into a melody. New Game holds the violins back. |
| Film | `film_*` | One piece in six parts, each started by its own cue, so a slow frame cannot pull music and picture apart. |
| Part One | `before_life`, `deep_water` | In turn, with quiet between them. |
| Part Two | `hearth`, `long_walk`, `deep_water`, `long_night` | In turn. When people go hungry, `long_night` comes next. |
| News | `answer_good`, `answer_bad` | A chord under the notes that mark an event. The piece makes room for it. |

The title's piece and the world's are three stems that play together: `ground` (basses, low strings, horns, choir), `hands` (plucks, drums) and `voice` (violins, a solo fiddle, the reed, bells). `soundscape.gd` sets how much of each is heard: hunger thins the hands, and coming close to a village brings them forward. Between pieces one of the original plucked lines plays alone.

The film's parts are written to the times in `formation_film.gd`. If those change, change `the_formation` in `tools/score.py` with them. The music of the journey that follows worldbuilding is described in [the age of life](age-of-life.md#sound).
