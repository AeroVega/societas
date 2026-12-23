# The opening

From the first black frame to the first input in Part One, the player is in one place: the dust and rock a planet is made of. The mark comes to light, the field appears behind it, New Game moves a step nearer, and Create planet makes the field fall together into the planet they asked for.

## The parts

| Part | File | What it does |
| --- | --- | --- |
| The field | `game/scripts/opening/primordial.gd` | One 3D stage (star, disc, dust, rocks, great rocks, collisions, impact bursts) that the `Game` autoload keeps while the title, the new-game page and the film change over it. `Primordial.ensure()` makes it or returns it; `Primordial.dismiss()` frees it. Everything in it is placed in shaders from two clocks (`motion.gdshaderinc`), so the CPU does almost nothing each frame. |
| The title | `game/scripts/ui/title.gd` | The splash, the mark and the menu. The splash plays once a run; any key passes it. |
| New Game | `game/scripts/ui/new_game.gd` | The same choices as before. It makes no planet; it hands a config to `Game.form_planet`. |
| The film | `game/scripts/opening/formation_film.gd` | Every picture is a function of its time `t`: three great impacts at 10.0, 15.6 and 22.6 s, the crust clearing from 27.6 s, the end at 38.5 s. |
| Reading ahead | `game/scripts/opening/backstage.gd` | Loads the play scene's scripts, shaders and models one a frame behind the title, so confirming does not stop the picture. It also draws each thing the film brings on once, in a small viewport nobody sees (`DRAWN`), because the graphics driver builds what a thing needs when it is first drawn. A new material or mesh layout in the film belongs in that list. |
| Look | `game/scripts/opening/opening_look.gd` | The warm theme and the serif of the menu. |
| Sound | `Soundscape.opening(cue)` in `game/scripts/soundscape.gd` | The pad, the swells, the impacts and the arrival, made by `tools/compose.py`. |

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

`game/assets/branding/src/` holds the two supplied pictures. `tools/brand_assets.py` makes `emblem.png` (the title), `icon.png` (the window) and `icon.ico` (nine sizes, 16 to 256) from them. `tools/set-exe-icon.ps1` puts the icon into `Societas.exe` when the launcher or a playtest is built.

## Rebuilding the art

```powershell
blender --background --factory-startup --python game/assets/art/src/asteroids.py -- textures
blender --background --factory-startup --python game/assets/art/src/asteroids.py -- rocks
py -3.12 tools/brand_assets.py
py -3.12 tools/compose.py
```

## Reusing it

The arrival plays the fire's three notes (D, A, D) before there is a fire, then the ninth and the fifth above. The pad (`nebula.wav`) and the arrival chord (`arrival.wav`) are in the same key as the rest of the score, so a later cinematic can return to them. The film between worldbuilding and the age of life (`eon_film.gd`) is unchanged.
