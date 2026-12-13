# Kickoff: Standard Controls

Part of [the next level](the-next-level.md), View track, assignment 1. Playtest finding 8.

## Vision

A player who has played any strategy game should be able to move, zoom, select, pause and change speed in Societas without reading the help. The same key should mean the same kind of thing in Part 1 and Part 2, and any key can be rebound.

## When to start

Now. Nothing blocks it. One Continuous Zoom builds on it.

## Start from the current game

- `game/scripts/main.gd`: `_input` and `_unhandled_input` (about line 1587 onward) check `KEY_*` codes directly. Part 1 and Part 2 share letters with different meanings: `R` raises land or brings rain, `C` drops a comet or clears the sky, `T` roughens land or lays bare salt, `M` smooths land while `Shift+M` hides the moon. The arrow keys turn the view; there is no WASD movement.
- `game/project.godot` has no `[input]` section: nothing uses Godot's `InputMap`.
- `camera_rig.gd` (the globe camera) and `region_view.gd` (the close-up camera) each read the mouse in their own way.
- The help overlay (`hud.gd`, `toggle_help`), the tool dock in `part2_hud.gd`, Part 1's left panel in `hud.gd`, and the README's control paragraphs all list keys.
- `options_panel.gd` and the `Game` autoload (`game.gd`, `user://settings.cfg`) hold settings.

## Build

- **One input map.** Define every action in Godot's `InputMap` (in `project.godot` or registered at start-up) and read actions, never key codes. Tool scripts and tests that send keys should send actions.
- **A standard layout.** A starting point, after strategy games:

| Action | Keys |
| --- | --- |
| Move the camera | WASD and the arrow keys; screen-edge panning as an option, off by default |
| Rotate and tilt | Q and E to rotate; hold the middle mouse button and drag to rotate and tilt |
| Zoom | Scroll wheel |
| Select, inspect | Left click; double-click focuses the camera on the place |
| Cancel, deselect, close | Right click, or Esc |
| Pause, speed | Space; 1 to 5 for speeds, or + and − |
| Tools | A hotbar of numbered slots; the same slot holds the same kind of power in both parts |
| Map views | A view bar; Tab cycles; a modifier with the number keys picks one |
| Undo, redo | Ctrl+Z, Ctrl+Y (Part 1) |
| Menu, help | Esc; F1 |
| Focus home, follow | Home; F follows the selection |
| Quicksave, quickload | F5, F9 |

- **Consistent tools.** Give each tool a slot by its kind, so the weather slot in Part 2 sits where the climate acts sit in Part 1, and the land slot where the brushes are. Brush options (size, strength, raise or lower) use the same modifiers in both parts.
- **Rebinding.** A Controls page in Options lists every action and lets the player rebind it, detects conflicts, and resets to the defaults. Saved in `user://settings.cfg`.
- **Generated help.** The help overlay and the tool tips read the current bindings, so they never go stale.

## Left to you

- The final layout. The table is a starting point. Where it conflicts with something the game needs (number keys for map views today, for example), choose and explain.
- Whether tools use number keys, letters near the left hand (Z, X, C, V, B) or F-keys, and how many slots each part needs.
- How the mouse divides between the globe camera's drag-to-spin and painting with a brush. Brush mode today takes the left button; decide how a player gets out of a tool and back to moving.
- Whether to offer alternative presets (an RTS layout and a 4X, mouse-led layout).
- Gamepad support: out of scope unless it falls out cheaply.

## Decisions for Connie

- RTS layout (WASD camera, hotbar tools) or a 4X layout (mouse camera, F-key panels) as the default. Assume the RTS layout.

## Scope and boundaries

Input, bindings, the help and the docs. Do not change what tools do or the camera's behaviour beyond what the new keys need; One Continuous Zoom owns the camera. Keep the walkthrough tests (`flow_test.gd`) and tool runs working.

## Prove it

- Every action listed in Options, rebindable, saved and restored.
- No `KEY_*` checks left for gameplay actions (`grep` the scripts).
- The smoke test and flow test pass; the tool runs that send input still work.
- A short play session by someone new: can they move, zoom, pause, change speed and use one tool in each part without the help? Record what they reached for.

## Handoff

The final layout and why, the actions list, what changed in each part's tools, the help and README updates, the playtest notes and any bindings left for later.
