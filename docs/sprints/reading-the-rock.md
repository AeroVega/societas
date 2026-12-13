# Reading the Rock

In Part 2, follow a range down to a river in True colour. Look for a break in the ordinary rock bands, then move closer to see what repeats on individual stones. A colour that continues along a valley is worth a second look. The people can still pass it by. The record describes the mark they followed only after a find. A buried find has no such clue.

## Where to look and what changes

| Material | Visible evidence | Host | Use |
| --- | --- | --- | --- |
| Copper | Green wash | Volcanic margins and uplands | Cutting tools raise home timber output by up to 10%. |
| Iron | Rust-red band | Uplands in a different belt | Tool edges raise home timber output by up to 18%. |
| Guano | Chalky white cliff streak | Steep coast with under 1,200 mm of rain | Farmers fertilise crops, raising planted output by up to 8%. |
| Lead | Blue-grey vein | Steep upland veins | Fishing communities use net weights, increasing the fish contribution to gathering by up to 15%. |
| Silver | Pale, cool vein | Scarcer belts in the same uplands | Households work silver into ornaments. Small, durable cargo travels at salt's freight rate. |
| Gold | Ochre flecks | River gravel below high ground | Households consume gold for jewellery. Like silver it can travel far. Neither is money. |
| Coal | Dark seam | Sedimentary benches and dry basins | Fuel replaces up to a fifth of timber demand. |
| Sulfur | Yellow crust | Strong volcanic influence | Fumigation cuts grain spoilage by up to 12% for farmers and grain holders. |
| Salt | White crust in a hollow | Dry lake shores and exposed pans | Salt keeps food longer. Coastal evaporation and the existing salt tool still work. |

The percentages scale with the last full year's use, including imports. Off-season work supplies local needs and builds a two-year mineral stock target. Surplus above one year's normal need can travel on existing routes. A producer can export even without a local use. The original three village specialties remain unchanged.

## Ground and discovery

[Geology](../../sim/core/src/sim/geology.cpp) reads the original heights by subtracting accumulated brush changes. Relief divided by cell spacing gives slope in metres per kilometre. A crest over 850 m or a slope above 9 counts as upland. The layered rock rule uses benches below 950 m with higher neighbours and moderate slope, plus dry hollows. This is a proxy for ancient sedimentary ground. The simulation does not reconstruct a history of ocean outlines.

Each district has one dominant host. Vents, cliffs and river gravels take precedence over layered rock and upland veins. The seed defines regional belts at 155 km and richer or poorer patches at 75 km. Within a host, patch and local variation determine grade. A stain can form from 0.48, while workable material starts at 0.59. Cover varies independently. Lowering land strips cover and raising it adds cover. A strong river cuts steep banks and lays sediment over flat ones. Moving a river also changes which gravels are accessible. No brush sets grade, discovery or ownership.

Each season a group works its district and visits neighbours within known land. Stone construction, ploughs, canals and trade contact increase the chance of recognising a bed. Buried beds take more effort. Iron and coal are particularly slow without digging experience. A people shares the memory of a site among its groups. Losing access interrupts work without erasing the find. Other peoples can trade for the cargo without learning the source. The existing record and elder voices carry the news.

## Verification

Windows x86-64 MinGW build from 0b4feea with local changes, Godot 4.7.2, Ryzen 7 7800X3D and Radeon RX 9070 XT. Save version 28 stores finds and expanded ledgers. Versions 20 through 27 keep their original wild-food slot on import. Food caches keep their older seven-slot format. The version 20 near-life and year 1100 peoples fixtures both reopened and round-tripped.

The native diagnostic scans all cells on preset planets 1, 7 and 29 at normal flow. These are underlying signs before snow, camera distance or the known-land limit affect visibility. Salt follows the earlier salt rules and is excluded.

| Material | Signs | Beds | Both | Signs with a bed | Beds without a sign |
| --- | ---: | ---: | ---: | ---: | ---: |
| Copper | 20,816 | 24,927 | 13,254 | 63.7% | 46.8% |
| Iron | 20,990 | 24,500 | 13,273 | 63.2% | 45.8% |
| Guano | 5,721 | 6,784 | 3,617 | 63.2% | 46.7% |
| Lead | 6,634 | 7,717 | 4,243 | 64.0% | 45.0% |
| Silver | 3,784 | 4,326 | 2,395 | 63.3% | 44.6% |
| Gold | 21,057 | 14,434 | 13,365 | 63.5% | 7.4% |
| Coal | 12,189 | 14,123 | 7,704 | 63.2% | 45.5% |
| Sulfur | 495 | 551 | 305 | 61.6% | 44.6% |

Run `build/sim_tests.exe "-tc=geology:*" --no-skip` from the repository root. The ridge test follows a find through use, export, save, burial and reopening. The planet scan checks misleading stains, hidden beds, barren uplands and the two directions of river action.

The Part 2 native timing checks reported 2.69 ms at 30 years/s and 6.71 ms at one year/s for a tick plus half a snapshot. These include other simulation costs. They do not isolate GPU frame cost. A fresh-player test of recognition with labels off is still needed.
