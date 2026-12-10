# Reading the World

The first river gauge watches the nearest river in the known land. It reports the last complete season's flow. After a full high-water season, it also shows the existing expected-weather reading for the current season. It keeps its experience at that place if the river moves away; while no river runs there, it shows no water reading.

## Checks

- The native comparison uses seed 1, grid level 6 and climate level 4. At river cell 19378, an ordinary rain action gave an expected flow of 321% of normal and a completed-season flow of 279%. The improved gauge signalled high water before the season ended; the basic gauge signalled it after the measured season. With no rain event, both stayed quiet.
- The native world save test earns the gauge through the rain action, serializes the world in memory and reloads it. The Godot flow test also saves and reopens its temporary `Flow test, Part 2` slot and checks the gauge's place and state. The slot is removed by the test.
- The flow test checks keyboard focus and that inspection leaves the clock and camera heading alone. A windowed capture on seed 1 showed the labelled gauge on the map. The capture used the working tree based on `6ef792d`, Godot 4.7.2 and the Windows debug extension; its capture process exited with code 1 after writing the images.
- This save format is version 15. As with earlier version changes in this project, version 14 and older saves are listed but cannot be opened by this build.

The uncoached new-player check was removed from the kickoff at the user's request. The automated flow check does not establish how a new player interprets the gauge, and the capture did not exercise the improved explanation visually.

Recheck at `9301386` (`main`, Dec 9, 2026; Windows debug extension built with SCons and MinGW, Godot 4.7.2 windowed): the flow test ran windowed and exited 0, with a windowed capture written after its gauge checks. The capture shows a river warning label on the map. A windowed screenshot set also exited 0. The exit code 1 in the original capture was not reproduced; the command that produced it is not recorded.
