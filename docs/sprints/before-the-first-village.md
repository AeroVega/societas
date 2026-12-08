# Before the First Village

The eon handoff opens on mobile bands with portable shelters. They work out whether they can afford a hearth, a seasonal camp or a permanent village by feeding themselves through the seasons. The first crop comes from a village that can support sowing, workers and storage. Fishing, gathering and herding can support permanent villages too.

## Rules

- Wild food, fish and herds yield at different times of year. Rain affects wild food, high water cuts into the catch, and cold raises food needs and reduces the food a band can bring in. Hides, insulation and a hearth reduce exposure. Fuel comes from local timber, scrub, grass or dung.
- Bands invest surplus food and labour in shelter, fire and storage. Portable food is limited to about two months. A dry camp can hold about half a year's food. A hearth lets the band smoke surplus fish and game, slowing spoilage while the fire is kept. The camp has to withstand a lean season before later surpluses can pay for durable foundations. Colder sites need larger reserves and more work.
- A band weighs the coming season's food and risk against its supplies, shelter, travel cost and any supplies it can come back for. It can leave one cache off-site. The food keeps its grain, fish, livestock or wild-food identity through the transfer, decays while the band is away and can be lost to flooding. A returning band takes back the supplies that remain.
- Permanent villages keep larger stores and can take part in the existing trade network. The local soil, water and standing reserves determine whether sowing is viable. The first successful crop earns the existing harvest mana award. Other groups continue choosing livelihoods based on their own conditions.

Save version 14 persists the home stage, hearth, insulation, preservation, winter outcome, work invested, location and contents of a cache, and most recent provisioning action. Version 13 loads with its existing villages and early rules. The same settlement, weather, food ledger, contact and trade systems continue to serve the later game.

## What the world shows

| In the world | Simulation fact |
| --- | --- |
| Two hide shelters or a low banked shelter | Mobile band with portable shelters, or a site where the people invested in insulation |
| Lit stone-ring hearth | The band built a hearth from available fuel |
| Anchored shelters around a raised store, with or without baskets | The group built a camp. Baskets reflect the store's supply |
| Stocked cache away from an occupied camp | The band has food left at its former camp |
| A person with a basket, a fish, an animal or a load for storage | The most recent season recorded gathering, a catch, herding, storage or recovery |
| Durable homes and granaries, with plots where a village sows | A band survived a lean season and funded village construction. Fields follow actual farming |

Blender source and exported meshes live in `game/assets/art/early/`. The hide and banked silhouettes, stone hearth, raised basket store and faceted people draw on the camp, food-basket and people references in `game/assets/inspiration/`. The meshes use the existing biome palette, dry-footprint checks, instancing and distance bands. Close and regional models range from 44–252 and 8–140 triangles per asset respectively. Distant band and camp marks use the globe's settlement batch with distinct shapes.

## Matched openings

The native scenario uses seed 7, grid level 6 and one valley/coast terrain. Only rainfall changes when rerunning the valley. The values below are elapsed planet years, with each cell reporting mobile bands, camps and villages in that order.

| Year | Valley at 16 °C, 890 mm | Tundra at −3 °C, 890 mm | Drier valley at 16 °C, 95 mm |
| --- | --- | --- | --- |
| 0 | 3 / 0 / 0 | 3 / 0 / 0 | 3 / 0 / 0 |
| 1 | 0 / 3 / 0 | 0 / 3 / 0 | 0 / 3 / 0 |
| 3 | 0 / 0 / 3 | 0 / 2 / 1 | 0 / 0 / 3 |
| 6 | 0 / 0 / 3 | 0 / 1 / 2 | 0 / 0 / 3 |
| 12 | 0 / 0 / 3 | 0 / 0 / 3 | 0 / 0 / 3 |

The valley harvested its first crop at year 2.75 and had about 374 people at year 12. The tundra camps insulated their shelters and relied on fish. Their last seasonal camp became permanent between years 6 and 12. The drier valley also harvested at year 2.75. Its river supported grain at one site, and the other two relied mostly on fishing. It had about 314 people at year 12. A dry-grass fixture supported a herding village by year 6. A separate local-frost scenario exercises leaving a stocked cache, reopening the save and returning for the remaining food.

On the standard level-8 planet, seed 1 reached 97 groups with trade links by year 600, still connected as one people. The mountain-barrier scenario checks that groups can part under geographic isolation. The trade scenarios exercise goods accounting, demand-driven routes and sea closures.

## Reproduce

The branch started at `e64566e31d2338144dbe777e16732351027de70c` on `main`. Windows checks use Godot 4.7.2, the MinGW x86-64 extension, Windows 11 build 26300, an AMD Ryzen 7 7800X3D and an AMD Radeon RX 9070 XT.

```powershell
scons platform=windows use_mingw=yes extension tests
build/sim_tests.exe '-tc=opening survival*,a band can leave*,the first harvest follows*,watching alone*'
build/sim_tests.exe --no-skip '--test-case=opening survival: write normal-game checkpoint saves'
tools/smoke-test.ps1 -NoBuild
```

The save writer starts seed 1 with Earth-like presets and grid and climate levels 6 and 4. It writes `build/opening_band.societas`, `build/opening_camp.societas` and `build/opening_village.societas` at years 0, 0.25 and 2 and checks that the reopened camp reaches the same state as uninterrupted play. Fresh openings default to one season a second. The matching views can be captured with these options after the Godot engine options.

```text
-- --visual-shots=<output directory> --save=<absolute checkpoint path> --stage=opening --tag=<checkpoint>
```

At close zoom the compact camp reads as hides around a central fire. The first village replaces those silhouettes with solid walls, pitched roofs and round stores. Individual workers and baskets are easiest to read close up. A long move changes the site and can leave the stocked cache behind. The moving figures show work within the occupied site. These are author observations from captures. An unfamiliar viewer's interpretation is still outstanding.

## Verification

All 274 active native tests passed across two invocations. The 273 other tests ran together, and the runner timing test passed in isolation after a timing miss during concurrent work. The save writer passed its additional 12 assertions. The Godot smoke and scripted play-through both passed. Godot reported resource cleanup warnings at shutdown, and some visual capture runs exited with the known Windows access violation after writing their frames.

### Frame timing

The comparison loads the same version-13 `peoples_in_motion_y100.societas` on both builds, SHA-256 `971f7999f94848b24087864a69bce3e3cd5d5f32b27b7d8352c1f9681d3379bf`. The baseline DLL is stamped `525ec3d`, which has the same simulation and runtime rendering code as the source commit for this workload. Each pair uses the close-up camera, one planet year per second, High graphics, Vulkan Forward+, VSync off and a 2560 × 1417 viewport. The harness warms each view for a second and samples for 15 seconds.

| Run | Baseline average / 1% low FPS | Sprint average / 1% low FPS |
| --- | --- | --- |
| 1 | 188.8 / 89.6 | 181.2 / 69.0 |
| 2 | 141.2 / 48.8 | 94.6 / 45.1 |
| 3 | 132.7 / 43.3 | 95.3 / 46.4 |
| Median | 141.2 / 48.8 | 95.3 / 46.4 |

The median drop was 2.4 FPS at the 1% low. Another benchmark overlapped the sequence, and the baseline itself varied by 46.3 FPS. The longest baseline frame ranged from 21.0 to 55.3 ms. These runs establish that slow frames were already present. The GPU stayed in use during the follow-up window for a quiet pair. The 2 FPS non-regression bar and the sprint's incremental render cost remain unverified.

The live opening save, which exercises the new meshes, ran at 251.7 FPS average and 73.1 FPS at the 1% low in a separate close-up segment. Its level-6 world and opening state differ from the shared level-8 save. To reproduce the shared comparison, generate the old save at the source commit with `build/sim_tests.exe --no-skip '--test-case=peoples in motion: write the walkthrough*'` and pass that same file to `tools/benchmark.ps1 -NoBuild -Windowed -Part2Only -Only close-up -Part2Save <path>` on each build.

## Follow-on work

The cultural sprint can build on local experiences with fire, insulation, preservation, herds and sowing, and on the record of what let a group stay or drove it away. Decisions still open include how those practices spread, whether bands keep several caches and how much of camp work the player should see at ordinary camera distances.

## After the merge

Merged into `main` third (Dec 8, 2026), on top of A Living Town and Rivers That Matter:

- Version 13 saves are refused, as on `main`; the sentence above on loading version 13 describes the branch before the merge.
- Bands and camps take no part in trade: no links, river links, `TownFlow` or town activity. A route closes while one end is a camp and reopens when it is a village again.
- The opening's groups settle, flee, send pioneers and move camp only within the known land's farthest reach (1,500 km), where the weather tools can answer their troubles. In the merged history a camp of 26,000 had reached 1,645 km by year 400.
- The first village is drawn with A Living Town's layout, so it can show houses and a market stall from its first year.
- A matched benchmark from one year-900 save (192 villages), with the same DLL for both builds, put this sprint's views within the 2 fps bar of `main`'s: overall 1% low 68.4 against 68.5 fps, close-up 70.1 against 71.8 fps. That answers the frame-timing question left open above.
