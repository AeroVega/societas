# Rivers That Matter

Societas now uses drainage to decide where shallow-draft boats can carry goods. Water that turns white over rapids or exposes a pale bed can still be part of the river the player sees. Boats use the stretches that can carry a load. Where a water leg ends at a village with an onward land leg, a stepped timber landing and staged bundles mark the handoff.

## Navigation and trade

- Each reach follows an actual drainage receiver edge, including at tributary junctions. The rules use the downhill change in land or lake surface height, the length of the reach and the season's catchment discharge. The channel-depth estimate requires 0.8 m of draft and clearance. A grade above 2 m/km, an uphill diversion above 0.5 m or effectively dry flow closes a channel. The seasonal rule runs in both directions so the same loaded craft can return upstream.
- A mapped lake can carry boats along connected receiver edges where both cells have water at approximately the same level. The model estimates district-scale depth and uses the lake's normal surface. Local channel cross sections, seasonal lake levels, ice passage and tidal bars remain unresolved. Navigation stops at the river mouth. Ocean legs use existing seafaring links and their upkeep, weather and contact rules.
- A village with at least 150 people and enough timber and fiber can supply skiffs for a river link. Links use the existing contact rules and travel budget. Independent land, river and sea links let each good choose a route by travel cost and handling losses. Livestock can take a short road even where a skiff could pass.
- Transfers happen at existing villages where active route legs meet. A blocked reach can send goods to a different supplier or along a real land detour, and can close a route when neither works. Land travel is resolved at district scale. Exact foot crossings and engineered bridges remain outside that model.
- Terrain shaping and diversions rebuild the drainage and the trade links. Routes cut by an edit close immediately. New paths begin with the next actual seasonal shipment. Saves record the mode of each path edge. Version 13 saves reopen with their land and sea history intact, and the river graph takes effect as the simulation advances.

## Art and presentation

The skiff, stepped landing and basket sledge use the low silhouettes, faceted edges and warm timber tones in the inspiration images. The sailing hull remains distinct. Both distance bands use the same model scale. The close and regional LODs contain 300/192 triangles for the skiff, 148/72 for the landing and 144/72 for the transfer sledge. Orbit hides the craft and props.

Editable Blender source and the GLB are in [the river assets](../../../game/assets/art/rivers). Use this command to rebuild them with Blender 5.0.1.

```powershell
blender --background --factory-startup --python game/assets/art/src/build.py -- river_craft
```

Blender MCP could not locate its executable. The assets were exported using the same project generator in local Blender. The water mesh and moving skiffs sample the same anchored channel bends. Foam travels downstream, shallow reaches expose silt and a dry reach loses its ribbon. Cargo still settles in the seasonal trade ledger. The moving craft represent shipments recorded there.

## Verification

Source commit `e64566e31d2338144dbe777e16732351027de70c`. Windows, Godot 4.7.2, MinGW UCRT64, AMD Ryzen 7 7800X3D and Radeon RX 9070 XT.

The native river scenarios use two wet valleys with up to six villages. They cover uninterrupted cargo, a steepened reach that redirects cargo across an existing road, a separate river that keeps operating, a blocked river with no viable land leg, a cheaper road for livestock, a turn at a tributary junction and the passage rules for drought and lake water. The mixed route survives society serialization with its land edge intact.

The Windows Godot run opened the version 13 save `world_remembers_y620.societas` and advanced to displayed year 622. Route 61 used two land edges, three river edges and three more land edges. The version 14 save reopened with the same nine cells, edge modes and delivered total. Raising the valley of Vataivei by 200 m with the live land tool then closed route 61 immediately, with its delivered total unchanged. The labels-off captures cover the open route at both zoom bands and the changed ground. They use fixed-step boat motion. An independent player has yet to try predicting a stop or identifying a transfer and a subsequent change in geography.

All five river tests and 60 river assertions passed. The full native run passed 275 of 276 tests. Its sole failure was the Part 1 climate timing assertion while other jobs shared the machine. All three timing tests passed on retry, including a 5.69 ms combined tick and snapshot budget result at 30 years per second in Part 2 and 7.91 ms at 1 year per second.

The Godot smoke and scripted flow checks passed. Go launcher vet and tests passed.

## Matched Windows benchmark

Both ten-segment Part 2 runs used the same year 620 save and the stock camera and speed sequence, with 15 seconds per segment at 2560×1440 fullscreen, High, Vulkan 1.4.359 and VSync disabled. The save's SHA-256 is `14FC673130AD02EAFB7E7649D0377BF9EC6463DDB7131C8EF619C1A28B3DC549`. The baseline extension reports `525ec3d`, whose simulation, bindings, game scripts, shader and project settings match the source commit above. The candidate used the Windows MinGW UCRT64 GDExtension build from the working tree at `e64566e`.

| Measure | Baseline | River branch |
| --- | ---: | ---: |
| Overall average fps | 111.15 | 122.21 |
| Overall 1% low fps | 31.75 | 36.99 |
| Overall p99 frame time | 25.96 ms | 22.00 ms |
| Maximum frame time | 54.99 ms | 62.84 ms |
| Close-up 1% low fps | 22.99 | 35.00 |
| Regional 1% low fps | 31.65 | 68.09 |
| Highest segment average simulation tick | 13.31 ms | 10.81 ms |

The baseline already had visible frame spikes. Four homeland segments fell outside the 2 fps allowance in the first pair. A repeat improved both slower segments and reproduced weaker fast segments. Other Godot processes overlapped both candidate runs.

The final rendering change checks the reaches used by displayed boats when passage changes and keeps the existing two-second limit on rebuilding route overlays. The faster homeland repeats used the same save and settings in reverse build order.

| Homeland speed | Baseline 1% low | Final 1% low | Change |
| --- | ---: | ---: | ---: |
| 3 years/s | 38.38 fps | 40.97 fps | +2.59 fps |
| 10 years/s | 34.32 fps | 31.67 fps | −2.65 fps |
| 30 years/s | 36.21 fps | 41.51 fps | +5.30 fps |
| Combined | 35.43 fps | 37.05 fps | +1.62 fps |

A separate 22-second run of the 10-years/s homeland segment measured 62.19 fps baseline and 51.82 fps on the branch at the 1% low. Both used the same starting save and camera path. Average simulation tick time was 3.50 ms baseline and 3.95 ms on the branch. Results varied across shared-machine runs, and the 10-years/s segment missed the 2 fps bar in both final comparisons. The overall result cleared the bar in the full run and the faster homeland subset.

## After the merge

Merged into `main` second (Dec 8, 2026), on top of A Living Town:

- Version 13 saves no longer reopen: the four sprints share save version 14, and older saves are refused with a message. The paragraph above on version 13 describes the branch before the merge.
- River cargo is counted in `TownFlow` as river: the first edge for what left, the last for what arrived. A transfer village counts nothing, and a route with a sea leg counts as sea.
- Roads are laid only on land edges and kept off the river ribbons, and wagons and route dots appear only on land edges.
- Close up, the river courses are rebuilt whenever the known land's count of reaches changes. Before, the courses could keep an old count when the known land grew, and every Part 2 benchmark logged script errors from `_sync_rivers`.
