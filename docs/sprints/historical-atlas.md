# Historical Atlas — A World With a Memory

Branch `historical-atlas` on `main` (`4c32aba2`, after #165). Read-only presentation layer over existing simulation history: no simulation rules, balance parameters, population/migration/farming/technology behavior, or save format changed.

## What was built

1. **Read-only C++ atlas query layer ([sim_atlas.cpp](../../sim/bindings/sim_atlas.cpp)):**
   - `SimCore::get_historical_atlas_index()` builds a snapshot-cached index of all living settlements, living and extinct peoples, surviving ruins/old village sites (`Society::marks`), and recorded chronicle events (`Society::record`), keyed off the immutable `Snapshot` under `state_cache_mu_`.
   - `SimCore::get_historical_atlas_subject(kind, id)` returns a grounded dossier for `"settlement"`, `"people"`, `"ruin"`, or `"event"` with factual summaries, ancestors/descendants, chronological milestones, explicit causal links where recorded, and strict route-provenance flags (`recorded_route: true` only for cell-by-cell `Contact::path`; `false` for origin/daughter/branch endpoint arcs).
   - Handles mobile bands that relocated before settling at their current site (`survival_relocate` updates `Group::founded_years` while keeping `Group::id`), labeling earlier exact-group annals honestly as `Earlier camp: ...` rather than misattributing them after founding.
2. **Planet-first map overlay ([atlas_overlay.gd](../../game/scripts/ui/atlas_overlay.gd)):**
   - Mounted on `SocietyView`'s `Labels` layer; completely inactive (`visible = false`, zero per-frame work) outside Atlas mode.
   - Visually distinguishes **solid recorded routes** from **dashed curved endpoint arcs** so illustrative connections never imply an exact travel path was recorded.
   - Adapts density across planetary (`dist > 0.35`), regional (`0.04 < dist <= 0.35`), and settlement (`dist <= 0.04`) scales, reserving a quiet directional origin pill (`Origin: Skartuk · 111 km S · 21 daughter settlements`) at settlement scale instead of cluttering local valleys with long overseas arcs.
3. **Chronicles Historical Atlas workspace ([atlas_page.gd](../../game/scripts/ui/shell/atlas_page.gd)):**
   - Accessible from the Chronicles top bar (`Atlas`), shortcut `M`, and directly from Place, People, and World pages.
   - Progressive disclosure: concise factual summary, key metrics, compact year scrubber (`HSlider` + `‹`/`›` milestone steppers + `Present` reset + explicit historical-vs-present notice), inline route/marker legend, 5 key milestones with on-demand `"Show full chronology"`, immediate origins/descendants/branches with optional deeper lineage, and an honest `"Show what this record can and cannot show"` disclosure.
   - Clicking settlements, ruins, or peoples on the map while Atlas is open switches the Atlas subject directly; exiting Atlas restores ordinary Chronicles play cleanly.
4. **Map icon hierarchy refinement ([far_mark.gdshader](../../game/assets/shaders/far_mark.gdshader), [society_view.gd](../../game/scripts/society_view.gd)):**
   - Replaced oversized world-space dashed gray ruin rings (13–35 km radius) with compact screen-sized weathered-stone broken-diamond marks (~8–10 px across, smaller than every living settlement), fading at orbital scale and elevating to an antique-gold highlight only when hovered, selected, or historically relevant.
   - Audited floating black status badges: added active trouble cause and advice directly to settlement hover tooltips (matching selection details), replaced chunky 38×36 px solid black trouble squares with compact 20×20 px shape-coded corner pips (soft circle for warning vs. crisp framed emblem for crisis + cause icon, never relying on color alone) tucked beside the settlement's upper-right shoulder, hid orbital-scale trouble boxes and cryptic cultural-drift pills so the planet and active cities dominate, gated floating speech-bubble marks to close valley/settlement zoom (`dist <= 0.055`), and stepped live HUD badges back while Historical Atlas is open.

## Audit of existing history data

| Claim | Source in `Society` | Status |
| --- | --- | --- |
| Settlement founding year & parent settlement | `Group::founded_years`, `Group::parent` | **Recorded fact** (note: `survival_relocate` updates `founded_years` to the current site while preserving `Group::id`; earlier exact-group annals are labeled `Earlier camp`) |
| Daughter settlements & living lineage | Reverse index of `Group::parent` | **Recorded fact** for living settlements |
| Flood relocation & old riverbank site | `Group::above_flood_years`, `MarkKind::OldVillage` | **Recorded fact** |
| Peoples ancestry, parting year, barrier, extinct peoples | `People::parent`, `founded_years`, `barrier`, `groups == 0` | **Recorded fact** (extinct peoples remain in `Society::peoples`) |
| Cultural/technological milestones & causes | `Society::annals` (up to 32,768 permanent entries) | **Recorded fact** with explicit `causes` and `from_cell` |
| Inter-people contact / trade / raid travel routes | `Contact::path` (cell-by-cell vector) | **Recorded route** (drawn as solid line) |
| Founder / daughter / branch travel paths | Only origin & destination cells exist | **Endpoints only** (drawn as dashed arc, explicitly labeled in legend and data-limits disclosure) |
| Abandoned sites / ruins | `Society::marks` (up to 384 sites, weathered by stage) | **Recorded fact** while mark persists |
| Recent chronicle events & causal chains | `Society::record` (capped at 240 entries, `cause_record`) | **Recorded fact** within retention cap |
| Historical borders, terrain, or full past populations | Not stored historically (only sparse `chart_slices` pop points) | **Unavailable** — never reconstructed; scrubber explicitly states terrain and borders reflect the present world |

## Before and after

Captured from an unmodified Level-8 Seed-7 Chronicles world at Year 921 (8 peoples, 1,765 settlements, 133 ruins, 240 daily record entries, 5,201 permanent annals).

### Planetary scale (orbital hierarchy & Atlas)

![Orbital before hierarchy pass](historical-atlas/01-before-planetary.jpg)
![Orbital after hierarchy pass](historical-atlas/02-after-planetary-clean.jpg)
![Orbital Historical Atlas for the Varathi](historical-atlas/03-after-planetary-atlas.jpg)

### Regional scale (crowded coast, settlement history, year scrubbing, and ruins)

![Regional coast before refinement](historical-atlas/04-before-regional-crowded.jpg)
![Regional coast after icon hierarchy refinement](historical-atlas/05-after-regional-clean.jpg)
![Regional Historical Atlas for Johanali](historical-atlas/06-after-regional-atlas.jpg)
![Timeline scrubbed to Year 190 of 921](historical-atlas/07-after-regional-scrubbed.jpg)
![Abandoned ruin dossier for Old site of Jaruja](historical-atlas/08-after-regional-ruin.jpg)

### Settlement scale & accessibility (1600×900 at 130% text size)

![Settlement scale before Atlas](historical-atlas/09-before-settlement.jpg)
![Settlement scale with Historical Atlas](historical-atlas/10-after-settlement-atlas.jpg)
![1600x900 at 130% text scale](historical-atlas/11-a11y-1600x900-130pct.jpg)

## Playable walkthrough

1. Load a mature Chronicles save (or start a new world to verify empty/Year 1 handling) and press **`M`** or click **`Atlas`** in the top bar.
2. Select an established settlement (either on the map or via **Browse → Places**, or click **`Explore history in Atlas`** from any Place dossier). Read its 2–3 sentence summary and observe the gold dashed origin arc back to its parent settlement and daughter arcs fanning out.
3. Click the parent settlement in **Origins & descendants** (or its map pin) to follow the founding chain back toward the homeland, then click a daughter settlement to trace outward migration.
4. Drag the **Timeline** slider (or step with `‹` / `›`) to an earlier century: later migrations and daughter arcs step back into faint traces while simulation time and world state remain untouched. Click **Present** to return to the current year.
5. Click the settlement's people (or **Browse → Peoples**) to view cultural ancestry, divergence branches, and solid recorded contact routes at planetary scale.
6. Switch to **Browse → Ruins** (or click any compact weathered-stone ruin diamond on the map) to inspect an abandoned settlement or flood-relocated old site.
7. Click **`Exit Atlas`** (or press `M` / `Esc`) to return directly to ordinary Chronicles play with camera controls and world state intact.

## Performance

Measured on Radeon RX 9070 XT (1920×1080, High, 60 Hz vsync) on the Year 921 Seed-7 save (1,765 settlements, 133 ruins, 5,201 annals), alternating A/B/B/A (90 frames × 2 passes each) with `Local\SocietasGpuLock`:

| Metric | Measurement |
| --- | --- |
| `get_historical_atlas_index()` cold build | **6.83 ms** (across 1,765 settlements & 5,201 annals) |
| `get_historical_atlas_index()` warm cache hit | **0.002 ms** |
| `get_historical_atlas_subject("settlement", ...)` | **0.83 ms** |
| `get_historical_atlas_subject("people", ...)` | **1.21 ms** |
| Regional frame time — Atlas closed | **16.66 ms** avg (`p95 = 19.66 ms`) |
| Regional frame time — Atlas open | **16.67 ms** avg (`p95 = 19.83 ms`), delta **+0.01 ms** |

## Limitations & future recording sprint candidates

Per sprint scope, no permanent simulation history or save-format changes were added. The following gaps would justify a dedicated future recording sprint:

- **Exact migration/founding paths:** Only `Group::parent` and settlement cell coordinates are stored; recording a compact waypoint list on founding would allow true migration paths instead of endpoint arcs.
- **Vanished settlement genealogies:** Once a settlement dies and its `Mark` ages out (or exceeds the 384-mark cap), its name, founding year, and parent link are lost, leaving living descendants with an unrecorded ancestor.
- **Daily record retention cap (`kMaxRecord = 240`):** Older narrative events (floods, famines, early splits) roll off after 240 entries, though permanent technology `annals` (up to 32,768) and living lineages persist.
- **Historical borders & settlement population snapshots:** Past territories and per-settlement populations outside `chart_slices` are not stored; scrubbing therefore filters recorded historical records and milestones against the present map terrain and borders.
- **Extinct-people test coverage in mature saves:** The C++ and UI layers retain and render extinct peoples (`groups == 0`, `alive: false`), though the Seed-7 Year 921 save had 0 extinct peoples out of 8.
