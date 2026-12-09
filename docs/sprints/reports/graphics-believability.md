# Graphics believability, quieter overlays, faster checks

Historical report. The original sprint was numbered 14.

Graphics and tooling only. No simulation change, no save-format change.

Source: the owner's captures of Sprint 13's build (f477aa4) on Dec 7, 2026: assets standing on rivers and in the sea, assets that grow against the land as the camera pulls back, event rings and trade lines that overpower the scenery, and CI and benchmark runs that take about an hour.

## What changed

**Assets on water.**
- Trees and stones (`scenery_view.gd`) test the ground as drawn: a sample is land only when the drawn ground stands 2 m above the sea, and the second tree beside a sample also needs dry neighbours. Before, the test read the core's height, which is not the surface the patch draws.
- Village models (`places_view.gd`, `_on_land`) are tested at their centre and four points on their edge, by the model's own reach, against the drawn ground and the rivers. Fields, huts and props that would stand in the sea or on a ribbon are dropped.
- A village whose district centre lies on a river (the core puts it there) moves to a bank, clear by its hall's reach. The pointer follows it (`SocietyView.village_sites`).
- `river_mask.gd` holds the drawn rivers as flat km with a coarse grid, built once with the courses and read by the scenery's worker threads. Scenery and places lay out again when it changes.

**Sizes at every zoom.**
- `scenery.gdshader` no longer scales buildings by the camera's height (up to 2.4 times from afar).
- Trade boats are the harbours' boat size at every zoom (they were three times larger regionally); the goods dots are one size.
- Still true: places draw 2.4 times the trees' diorama scale (`PlacesView.PLACE_SCALE`). The ratio is now constant. Whether 2.4 is the right ratio is the owner's call.

**Overlays at rest and under the pointer.**
- Trouble rings are thin and faint (`RING_REST`), without breathing or fill. The ring the pointer is inside is drawn firm with a soft fill. A mark's alpha above 1 asks the globe shader for that focus state.
- Contact routes, trade lines and raid lines are thinner and fainter. The pointer on one lights its whole path (`SocietyView.set_focus`, fed by `hover_info`'s `focus` entry). Traffic dots show only close up. The known land's compass ring is thinner and fainter.
- Pins where time stopped are icon-only; the tip says the rest.

**Checks.**
- GitHub CI runs two jobs side by side: the suite, and the bounds-checked native tests. `tools/ci.ps1` takes `-SkipChecked` and `-OnlyChecked`, and builds in one SCons run (`extension` is a new alias).
- godot-cpp's objects and SCons's record of them are cached, apart from the simulation's objects. The last CI run spent about 5.5 of 17 minutes archiving godot-cpp from the object cache alone.
- `tools/benchmark.ps1` takes `-Only <text>` and `-SegmentSeconds <n>`: one view in under a minute. The full run is unchanged (about 8 minutes) and is still the one to report.

## Checked

- `res://tests/smoke_test.gd` covers `RiverMask` (it caught an `acos` precision loss at small angles).
- The flow test and the smoke test pass.
- Captures of the homeland and the river valley at year 259 show no trees on the ribbons and no fields in the sea.
- `tools/benchmark.ps1 -Part2Only -Only close-up -SegmentSeconds 6`: 149 fps average, 56 fps 1% low.

## Not checked

- The CI changes run only on GitHub: the first run after the merge rebuilds godot-cpp and saves the new cache; read the second run's time. The workflow's cache paths are untested elsewhere.
- No capture shows a ring or a route under the pointer; the trade capture driver fails on the older saves in `build/`.
- No full before-and-after benchmark. Place layout now runs `surface_points` twice for each village item (the test, then the placing).
