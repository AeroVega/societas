# Whole-Game UI Redesign Direction & Chronicles Vertical Slice

December 28, 2026. Resumed from the whole-game UI/UX audit on `connie/dec27-ui-audit` (rebased onto `main` at `3954ba09`, after PRs `#131`–`#134`).

## 1. Design Direction

**What stays sacred (Visual Authority):**
- Deep warm obsidian surfaces, burnished gold-leaf accents, warm ivory ink, muted parchment secondary text, Alegreya serif headings paired with Alegreya Sans tabular figures, engraved custom `UiIcons`, and Societas's honest invisible-god tone.
- Full simulation depth, truthful forecasts, immutable receipts, and player agency—nothing is simplified by removing mechanics or faking outcomes.

**What changes structurally (The Redesign Thesis — "An Illuminated Atlas, Not a Cockpit"):**
The incumbent UI accumulated sprint by sprint into a dense dashboard: 12+ identical bordered boxes on `World`, 23 preset buttons on `New Game`, 52 unfiltered choices on `Acumen`, 19 layers in `Map layers`, 6 overlapping history surfaces, a top-bar clock that truncates at 1080p and 130% text scale, icon-only top-bar collapse below 1700px, and two competing gold primary buttons after applying an intervention (`TimeNote.Continue` vs. `Generations.Let time run until it shows`).

The redesign restructures the interface around four player-first principles:
1. **The world is the centerpiece:** Keep the workspace compact and calm. Replace repetitive full-height stacks of identical bordered rectangles with clear typographic hierarchy: a highlighted attention card for what needs action now, compact side-by-side metric strips for key numbers, and clean hairline rows for secondary navigation.
2. **One clear next action:** Enforce strictly **one** burnished gold `PrimaryButton` on screen at any decision point. Demote secondary or duplicate continuation controls so a new player never wonders which gold button to click.
3. **Contextual decisions with progressive disclosure:** Put the current situation and affordable relevant interventions above the fold; move deep context (`Needs`, `Trade`, `What they know`, `Animals`, `People`) onto an explicit `Details` tab rather than burying actions or stretching a single endless scroll.
4. **One consistent place for time, mode, and history:** Stop duplicating destinations across the top bar and workspace, keep top-bar labels legible down to 1600×900 and 130% text scale, and make every core control reachable by keyboard (`Tab` + `Enter` + `Esc`).

---

## 2. Whole-Game Information Architecture

| Surface | Incumbent Friction | Redesigned Architecture | Status in This PR |
| --- | --- | --- | --- |
| **Top Bar (Global)** | Clock truncates at 1080p & 130% text (`lean seas…`, `day, sea…`); labels collapse to mystery icons below `1700px`; 29 controls use `FOCUS_NONE`. | Concise adaptive clock (full calendar/species details in tooltip); labels preserved down to `1360px` (covers `1600×900` and `130%` text); `UiIcons.button` and time/layer controls focusable via `FOCUS_ALL` + `ShellTheme.let_go()`; single primary-action rule across bar, `TimeNote`, and workspace. | **Implemented** |
| **Chronicles: `World`** | 12–14 equal-weight bordered boxes mixing crises, peoples, duplicated `Powers`/`Record`, and 6 archival views in one tall scroll. | Two workspace tabs: **`Overview`** (Needs attention now, Active watches, Peoples, and distinct Stewardship options without duplicating top-bar `Powers`/`Record`) and **`Chronicle`** (one unified home for `Generations`, `Record`, `Voices`, `Charts`, `Ledger`, `Weather history`, `Animals`, and `Spare bowl`). | **Implemented** |
| **Chronicles: `Place` (Settlement)** | 5+ stacked prose paragraphs before actions; details still clip or crowd the footer at 1080p and 130% text. | Two workspace tabs: **`Overview`** (concise situation banner, side-by-side `Food in store` / `Year ahead` / `Last harvest` food strip, village voice, prioritized affordable interventions with inline balance, and active/settled changes) and **`Details`** (`What they need`, `Their people`, `What they know`, `Who they trade with`, `Animals they keep`). Steady footer (`Follow this place` / `Look closer`) preserved. | **Implemented** |
| **Chronicles: `Plan` (Intervention Preview)** | 5–6 stacked sections (3 separate rows just for Cost/Have/Left, curt `"Don't"` button, long prose block). | Scannable 3-zone decision sheet: compact **Before → After** shift well, single horizontal **Cost · Have · Left** ledger strip, concise expected outcome & affected places, and collapsible/clean goal & caveat. Footer: `Cancel` and **`Spend X Mana`** (all `#131` freeze/price/refusal invariants preserved). | **Implemented** |
| **Chronicles: `Generations` (Immediate Response & Outcomes)** | Repeating the just-applied deed twice (under `Done:` and immediately again under `Being followed`), 300-word wall of older settled outcomes, competing gold `Continue` button in `TimeNote`. | Unified **Done & Following** receipt card at top (change, paid, remaining balance, live countdown, progress bar, goal, and quick `"Return to <Place>"` button—zero repetition), compact 1-line 30-year skip note, older settled items folded cleanly unless newly judged, and `TimeNote.Continue` demoted when the workspace holds the gold primary action. | **Implemented** |
| **Chronicles: `Acumen` ("Help its people")** | Flat 52-item scrolling catalog behind `"Choose another"` with no filter or search. | Filterable catalog: **`Available here (N)` / `All (52)`** toggle, compact **category filter tabs** (`All`, `Great People`, `Rites`, `Peace & Trade`, `Works`, `Tools`), and live **search box**—preserving exact prices, balance display, and unaffordable states. | **Implemented** |
| **Map Layers (`LayerPanel`)** | 19 layer buttons + 5 toggles dumped in one tall list in Part 2. | **6 everyday views** (`True colour`, `Peoples`, `Food`, `Settlements`, `Trade`, `Population`) + direct **`Climate & weather`** toggle at top; remaining 13 specialist planet/culture layers tucked under a collapsible **`More layers`** disclosure. Full keyboard focus and `ShellTheme.set_font_size` scaling. | **Implemented** |
| **New Game** | 23 preset buttons + 23 difficulty tags + premature `"Bodies from the sky"` jargon. | 4 curated world cards (`Earth-like`, `Dry Frontier`, `Water World`, `Extreme Tilt`) + `Seed` + collapsible `"Customize all 6 axes"` drawer. | Planned (post-review) |
| **Part 1: Worldbuilding** | 7 cramped tabs in 432px; 130px pinned hardship block with blank `Start difficulty —`; dense physics telemetry dump. | 5 tabs (`Planet`, `Land & Water`, `Climate`, `Geology`, `Riches & Sky`), 1-line hardship bar, collapsible `"Planet physics & history"` disclosure. | Planned (post-review) |
| **Age of Life & Handoff** | Part 2 HUD & continent map leak behind undimmed `NameDialog`; unstyled `"The world they inherit"` button; raw `µbar` / lat-lon in captions. | Dimmed handoff modal with Part 2 HUD hidden until mode is chosen; explicit `"Chronicles (Recommended)"` cue; styled inheritance link; plain-language captions. | Planned (post-review) |
| **Sandbox & Archival Polish** | `Ledger` opens to 1-row `Peoples` tab when 1 people exists; `"Next season ›"` duplicated in 3 panels; `Powers` lists all 18 powers flat. | Default `Ledger` to `Settlements` when `peoples <= 1`; move `Next season` into the time bar; group `Powers` by common/affordable vs. long-term; full Sandbox parity pass. | Planned (post-review) |

---

## 3. Chronicles Vertical Slice Journey (Playable in This Draft PR)

The tested end-to-end loop:
1. **Start at `World` (`Overview`):** Spot a settlement needing attention (e.g. *Crowding at Blagri*) without scanning 13 identical boxes. Switch to `Chronicle` anytime for `Record`, `Voices`, `Charts`, or `Ledger`.
2. **Visit a settlement (`Place` -> `Overview`):** Read its food stores vs. expected harvest side by side, hear a local voice, and immediately see affordable, relevant interventions above the fold (with `Details` one tab away).
3. **Preview an intervention (`Plan`):** Inspect the Before → After shift, the 1-line Cost / Have / Left Mana strip, the honest simulation forecast, and who is affected.
4. **Apply and read immediate response (`Generations`):** Confirm once; see a single unified receipt & live countdown card with updated Mana balance, zero duplicate cards, and one clear gold next action (`Let time run until it shows`).
5. **Return to the settlement or world:** Step back cleanly via `Back` (`Esc` / `‹ Blagri`) or top-bar `World`, seeing the saved receipt on the settlement and the live countdown in the top bar.

### Matched Before / After Captures (`the_varathi`, settlement Blagri)

- **World & Settlement (`1920×1080`)** — Overview/Chronicle split on `World`, Overview/Details split and `Food in store | Year ahead | Last harvest` strip on `Blagri`:

  ![World and Settlement before and after at 1920x1080](ui-redesign/01-world-and-place-1080.jpg)

- **Intervention Preview & Immediate Response (`1920×1080`)** — 3-zone `Plan` sheet (`Now → After`, horizontal `Cost | You have | Left after` strip) and unified post-action `Generations` card with strictly one burnished gold primary CTA:

  ![Intervention preview and immediate response before and after at 1920x1080](ui-redesign/02-plan-and-applied-1080.jpg)

- **Acumen Catalog & Map Layers (`1920×1080`)** — `Available here (7)` / `All (52)` toggle, live filter and category pills on `Help its people`; 6 everyday layers + `Climate & weather` with 13 specialist layers tucked under `Show more layers`:

  ![Acumen catalog and Map layers before and after at 1920x1080](ui-redesign/03-acumen-and-layers-1080.jpg)

- **1600×900 & 130% Text Scaling** — Top-bar text labels preserved at `1600×900`, untruncated adaptive clock, and primary interventions kept above the fold at both `1600×900` and `130%` text size:

  ![1600x900 and 130% text scaling before and after](ui-redesign/04-900p-and-130-scale.jpg)

---

## 4. Hands-On Playtest Guide (For Connie & Uncoached New Players)

Test on `the_varathi` (or a fresh Chronicles world from `"The first tool users"`), at both **1920×1080** and **1600×900**, and optionally at **Options → Text size → Larger (130%)**:

1. **First glance at `World`:** Without clicking anything, can you spot who needs attention right now and how to check history (`Chronicle` tab)? Does the world itself feel more open?
2. **Visit a settlement (e.g. Blagri or Ollauto):** Can you tell how much food is in store vs. expected for the year, and spot an affordable intervention without scrolling? Click **`Details`**—is all the deeper info (`Needs`, `Trade`, `What they know`, `Animals`) easy to find without cluttering the decision view?
3. **Preview & confirm an intervention:** Open a land intervention (e.g. *Plant forest* or *Bring fish to the waters*). Is the Before → After change, Mana cost/remaining balance, and honest forecast clear at a glance? Press **`Spend X Mana`**.
4. **Immediate response:** After confirming, do you see **one** clear receipt and **one** gold next action (no fighting `Continue` vs. `Let time run` gold buttons, and no repeated watch card)?
5. **Explore `Help its people` (Acumen) & `Map layers`:** Open `Help its people` from the settlement—try toggling **`Available here`** vs. **`All`** and filtering by category or typing a word. Open **`Map layers`**—are the 6 everyday views immediately scannable, with specialist layers tucked under **`More layers`**?
6. **Navigate back & test accessibility:** Press `Esc` / `Back` to return to the settlement and `World`. Try pressing `Tab` to move across the top bar (Pause, Speed, Map layers, World, Powers, Generations) and switch `Text size` to `130%`—verify the clock and top-bar buttons stay legible without clipping.

### Questions for Connie's Review
- Does the **Overview / Details** tab split on `Place` and **Overview / Chronicle** split on `World` feel calm and natural, or is anything hidden that you want always visible?
- Should the remaining screens (`New Game`, `Part 1 Build`, `Age of Life / NameDialog`, `Powers`, `Ledger`, `Sandbox`) follow this exact Folio + MetricStrip + Tabbed Disclosure grammar?
