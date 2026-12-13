# Standard Controls

Part of [the next level](the-next-level.md), View track, assignment 1. Playtest finding 8: "Controls should follow standard game layouts."

Source commit: `26751e2` (main). Built on Windows with Godot 4.7.2.

## The player experience

A player who has played a strategy game can move, zoom, select, pause and change speed without reading the help. The same key means the same kind of thing before and after the age of life, and any key can be rebound in **Options > Controls**.

## Decision

Connie chose the 4X layout as the default (Dec 13): a mouse-led camera, with panels on the F keys. The other layout the kickoff described, RTS (WASD camera, screen-edge panning), is a choice in **Options > Controls** and resets every key to it. Both layouts put tools on the same numbered slots.

## The layout

The full list is generated from `game/scripts/controls.gd` and shown in the help (`F1` or `H`) and on the Controls page. The default (Strategy) layout:

| Action | Keys | Notes |
| --- | --- | --- |
| Move the view | Left-drag; arrow keys | RTS adds WASD and screen-edge panning (the edge setting is off by default) |
| Turn and tilt | Right- or middle-drag; `Q` and `E` turn; `Ctrl`+up and down tilt | On the globe, turning spins it, as moving does |
| Zoom | Wheel; `Page Up`, `Page Down` | |
| Select, inspect | Click; double-click centres the view there | |
| Cancel | Right-click (no drag), or `Esc` | Right-click puts the tool down or deselects; `Esc` also closes a panel, then opens the menu |
| Pause, speed | `Space`; `+` (or `=`) and `−`, the keypad's too | `.` and `,` no longer change speed |
| Tools | `1` to `0`: ten slots | See below |
| Tool options | `[` `]` less or more; `X` flips | Same keys in both parts |
| Map views | `Shift`+`1` to `9`; `V` and `Shift+V` step | |
| Panels | `F1`/`H` help, `F2`/`Y` record, `F3`/`L` chronicles, `F4`/`B` Carry the Flame, `F6` the column of maps, `F10` the interface | The old letters stay as second keys |
| Undo, redo | `Ctrl+Z`; `Ctrl+Y` or `Ctrl+Shift+Z` | Before the age of life |
| Home, close up | `Home` (the homeland); `G` (close up or the planet) | Before the age of life, `Home` turns back to the place last clicked |
| Fast-forward | `F` | To the next event the bell settings allow |
| Quicksave, quickload | `F5`, `F9` | |
| Developer mode | `F7` | Was `F3`, which the chronicles now use |
| Sun, moon, clouds | `Shift+S`, `Shift+M`, `Shift+C` | Unchanged |

### Why

- **Tools on the number keys, map views behind `Shift`.** A hotbar is what strategy players reach for, and the number keys were the only keys free in both parts once the letters stopped carrying different tools in each. Map views moved to `Shift` and a number, with `V` to step through them. `Tab` was the kickoff's suggestion for cycling views, but `Tab` already moves the keyboard focus between Part 2's badges (the README's "Use Tab and Enter to inspect badges"); binding it would have taken that from keyboard players. Nothing is bound to `Tab`.
- **Panels on the F keys** (the 4X decision), with the old letters kept as second keys so Connie's habits (`Y`, `L`, `B`, `H`) still work. Developer mode moved from `F3` to `F7` so the panels sit together on `F1` to `F4`.
- **Arrow keys move instead of turn.** In strategy games the arrows pan. Turning moved to `Q` and `E`, and tilting to `Ctrl` with the arrows. In the close-up view the arrows used to turn the camera; that moved too.
- **The mouse divides by button.** With no tool, left-drag moves the view; with a tool, the left button is the tool's (Sprint 11's rule, kept). Right- and middle-drag always turn the view, except that a Part 1 brush keeps its right-drag opposite (raise and lower), which players already use. A right-click without a drag puts the tool down, which answers the kickoff's "how does a player get out of a tool": right-click or `Esc`.
- **Close up, left-drag slides over the land.** It used to turn the camera, and middle-drag used to slide. The kickoff's table asks for middle-drag to turn and tilt, and dragging the map is what left-drag does in 4X games and map apps.
- **`Shift` and `=` still speed time up.** A key event is matched exactly first (`Shift+1` is a map view, not tool 1), then with extra modifiers ignored, so `+` (`Shift` and `=` on many keyboards) still finds "Faster".

## The tool slots

The same slot holds the same kind of power in both parts.

| Slot | Before the age of life | After |
| --- | --- | --- |
| 1 | Sculpt | Shape the land |
| 2 | Smooth | Lay bare salt |
| 3 | Roughen | Ease the ground |
| 4 | Drag | Move a river |
| 5 | Icy comet | Rain |
| 6 | Volcanic age | Clear skies |
| 7 | Moon-forming impact | Early thaw |
| 8 | Plate push | Sea mist |
| 9 | Plate split | Monsoon |
| 0 | Plume | (empty) |

Slots 1 to 4 shape the ground, 5 and 6 come from the sky, and 7 to 0 reach deeper (the moon and the plates) or change the climate. Plate weld has no slot (it is still on its button). The Part 2 dock keeps its tabs; each tool's tip names its slot key.

Tool options use the same keys in both parts: `[` and `]` size a Part 1 brush, set the land tool's depth, or turn the wind; `X` flips the land tool between raising and lowering, sets the wind back, and (new) swaps a Part 1 brush's buttons so the left button lowers (Sculpt), roughens (Smooth) or smooths (Roughen). `Ctrl`-scroll sets a brush's strength and, new, the land tool's depth.

## How it works

- `game/scripts/controls.gd` defines every action once: its group, its label, and its keys in each layout. `Controls.apply` puts them into Godot's `InputMap` at start-up (the `Game` autoload), so `project.godot` still has no `[input]` section. Bindings are strings (`Ctrl+Shift+Z`, `phys:W` for the movement keys, which follow the key's place on the keyboard, and `Mouse 4` and `Mouse 5`), saved in `user://settings.cfg` under `[controls]` and `[bindings]`; anything unreadable falls back to the layout's default.
- `main.gd` asks `Controls.matched` which action an event is and runs it in `do_action`. Camera movement, turning, tilting and zooming are held actions read each frame (`_poll_camera`), paused while a menu, the film or a text field has the keys.
- The help overlay is rebuilt from the bindings whenever they change, in two columns, with the tool slots listed for both parts. Tool tips, captions and hints that name keys (`"Help ({help})"`) are filled by `Controls.tip`, `Controls.caption` and `Controls.text`, and refresh when a key is rebound.
- **Options > Controls** (`ui/controls_panel.gd`) lists every action with two keys each, in compact rows laid out in columns (three on a wide screen, two or one on narrower ones), so the whole list fits on a 2560 × 1440 screen without scrolling; the mouse controls sit in a strip below. A search box, focused when the page opens, narrows the list to the actions whose name, group or key holds every word typed (`zoom`, `map`, `F2`); `Esc` clears it first. Click a key and press the new one (a click elsewhere stops listening; `Esc` can be bound); right-click a key to clear it. A key another action had moves to the new action, and the page says which action lost it. The layout list and **Reset to defaults** put every key back to a layout.

## Checks

- `tools/smoke-test.ps1 -NoBuild` (smoke test and flow test) passes after rebuilding the extension in this worktree. New flow-test checks: every action (56) is in the input map with a key; neither layout gives one key to two actions; real key events find their actions (`1` a tool, `Shift+1` a view, `Shift` and `=` faster, `Ctrl+Up` a tilt); no script under `game/scripts` other than `controls.gd` mentions a key code; held move keys turn the globe and slide the close-up view; left-drag close up slides and does not turn; a right-click puts the tool down; a flipped Sculpt lowers with the left button; a key bound twice moves; a rebound key acts at once, and the help and the help button's tip name it; the binding is saved and restored from the settings file; **Options > Controls** lists all 56 actions, and its search finds actions by name and by key and says when nothing matches; the RTS layout moves with WASD and turns on edge panning, and the default comes back.
- The walkthrough's existing input checks now send actions instead of key codes (`_act("tool_1")` for `R`, and so on). The checks that used real keys for `+` (`Shift` and `=`) still send a real key.
- Captures (windowed, 2560 × 1440): the help overlay and the Controls page, reviewed for layout and wording. Nothing in the tool runs sent keys, so no capture driver changed.
- The first headless run logged `keyboard_get_keycode_from_physical` as unsupported by the headless display server; the layout lookup now skips it there.
- No performance check: the per-frame cost is ten `Input.is_action_pressed` calls.

## Not done

- **The play session with a new player** (the kickoff's "Prove it"). It needs someone who hasn't played; it hasn't happened. What to watch: what they reach for to move (arrows, WASD, drag), whether they find a tool by its number or by the dock, and how they put a tool down.
- **`F` follows the selection.** `F` still fast-forwards. Following a selection is camera behaviour, which One Continuous Zoom owns.
- **Speeds on `1` to `5`.** The number keys hold tools.
- **Mouse rebinding.** The mouse buttons are listed in the help and on the Controls page but are fixed; only the side buttons can be bound to actions.
- **Gamepad.** Out of scope.
- **Plate weld** has no slot.
- The column of mini maps still numbers its cards (`1 True colour`); the numbers pair the cards with the chips above them and are not key hints.
