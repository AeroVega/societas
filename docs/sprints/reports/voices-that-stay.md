# Voices That Stay

The chronicles can return to a river landing or a village's raised granary. A voice is keyed by the cell and role, not a person. An open route's river segments define its landings; a village's granary role follows its use of the existing granary practice. A selected seasonal utterance may become one of these voices, so the seasonal cap does not increase. Each role keeps up to 120 utterances, at least six years apart. The chronicle shows its words and recorded changes; the map shows up to three speech markers nearest the camera, with every role available in the chronicle list.

When a role disappears, the record states that the practice is no longer used or that no open river route ends at the landing. If a river route ending at the cell closed within the past year, its recorded reason is included. The same cell and role can return. Wrong voices use the existing chronicle rules and their explanations are retained with the role history. Save version 16 stores the histories; earlier versions are refused by the existing loader. The owner accepted dropping migration.

## Checks

The source was `292d9012a41c1a274dc7ef58cab2a1c836bdad2c`, on Windows 11 build 26300, Ryzen 7 7800X3D and Radeon RX 9070 XT, with Godot 4.7.2, Vulkan and the Windows MinGW build. Seed 1 ran for 400 years. The existing seasonal-volume test heard 1,604 voices, the same count as the baseline; 126 misled. The recurring histories contained 18 misleading words, 17 explained by the end of the run.

A controlled 200-year landing scenario keeps the same role through years 0–198 as the river changes from high to low, then raises the bed and refreshes trade geography. The route closes and the voice ends with a record entry. The simulation has no sediment model: the raised bed is a proxy for a silted reach, not a test of sediment accumulation. A separate constructed route uses the actual river-move operation and checks that the old landing ends. A practice test replaces granaries with drying and checks that the granary voice ends. Native tests also cover keys, serialization, deterministic simulation and the existing truth and seasonal-volume rules.

The local CI run passed its full native suite, Godot smoke and flow checks, repository hygiene, and Go launcher checks. After the final presentation changes, the Godot smoke test and the agent walkthrough were repeated. The Part 2 timing checks on this machine measured 2.44 ms for tick plus half a snapshot at 30 years/s and 7.88 ms at 1 year/s, both below the 33 ms budget. These are current-build measurements, not a matched baseline or an estimate of added cost. Map updates filter and rank roles in the binding, reuse marker controls and batch surface placement.

## Matched Windows benchmark

The full Part 2 comparison used the same version-16 year-400 save and simulation DLL in both builds. The baseline used the `main` chronicle and society-view scripts; the candidate used the changed scripts. Each run followed ten 15-second segments at 2560 x 1440, Vulkan and VSync off. The six-marker candidate averaged 213.16 fps with an 87.78 fps 1% low, versus 213.72 and 87.72 for the baseline. Eight of ten views were within the 2 fps 1% low bar; planet view was 4.74 fps lower and close-up 2.34 fps lower. The planet view does not draw recurring markers.

Focused repeats from the same starting save were noisy. With six markers, one-year homeland measured 129.68 versus 131.17 fps, then 132.57 versus 129.31 fps, candidate versus baseline. With the final three flat markers, close-up measured 138.01 versus 142.55 fps, then 145.13 versus 143.91 fps, candidate versus baseline. The first close-up pair misses the 2 fps bar; the reversed pair passes. The full comparison preceded the final three-marker rendering and history-query changes; the focused close-up repeats used the final marker rendering. These results do not establish a clean performance sign-off. Both full benchmark processes wrote complete reports and exited with `0xC0000005` afterward; most focused runs did the same. The existing smoke runner recognizes this shutdown failure when its test printed PASS.

## Walkthrough observations

The agent opened the seed-1 year-400 save at cell 30143, with no settlement names visible. The original circle glyph rendered as a question mark, and a text replacement made the view crowded. The final speech icon was legible and quieter. Clicking a marker opened the granary's history; one followed place showed entries from years 26 through 364, including changes in its grain stores. Some place labels are identical; the list's Show action locates each one. This is an agent walkthrough, not a new-player study; the owner removed the new-player requirement.

Recreate the ignored save with `build/sim_tests.exe "-tc=recurring voices: write walkthrough save" --no-skip`. It is written to `build/voices_y400.societas`; the observed file had SHA-256 `9e99843cf89d6c44ad445e7361009922c5dc54334d8153daf8999c808b4122a1`. It is a version 16 save. Open it with `--open=<absolute save path> --look-cell=30143`.

Open questions: whether the markers should guide attention toward a place in trouble, whether quiet roles and repeated storage observations are compelling enough over long play, and how sediment should affect navigation if the simulation gains a sediment model.
