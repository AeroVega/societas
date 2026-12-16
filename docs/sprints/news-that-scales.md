# News That Scales

Part of [the next level](the-next-level.md), Information track, assignment 9. Playtest finding 6: as a society grows from a few bands to millions across a planet, routine village events either drown the player in interruptions or force broad mutes that hide genuine milestones and followed places.

The brief this sprint started from is in the history of this file (`news-that-scales-kickoff.md` at `1cd86c4`). Source commit: `1cd86c4` (`main`), branch `t3/news-that-scales`. Built Dec 16, 2026 on Windows (MinGW), Godot 4.7.2. Saves measured: `sim/tests/data/near_life_level4.societas` (committed, early y0→y100), `peoples_apart_y600.societas` (middle y600→y700), and `planetwide_seed1_y1300.societas` (planetwide y1300→y1400, 7.5M→9.85M people, 2,200→2,238 places).

## The formula and thresholds

Every event reported through `news::report` / `detail::notify_event` (`sim/core/include/societas/sim/news.h`, `sim/core/src/sim/news.cpp`) is scored deterministically from four components:

$$\text{weight} = \text{share} + \text{first} + \text{severity} + \text{rarity}$$

- **Share of the world's people (`share`):** $45 \cdot \left(\operatorname{clamp}\left(\frac{\text{people}}{\max(\text{world\_pop}, 1)}, 0, 1\right)\right)^{0.45}$. For two-people contacts, `people` uses $2 \cdot \min(\text{pop}_a, \text{pop}_b)$ so a 7.5M empire meeting a small tribe does not score as 100% of the world.
- **First of its kind (`first`):** `World` +38 (first harvest, first town/city/great city, world-first capability, first contact/trade/seafaring, world-first mana milestones), `Landmass` +32 (voyagers landing on a new continent, first city on a new continent, great eruption/earthquake), `People` +12 (first for a people), `None` 0.
- **Severity (`severity`):** `War` 38, `Upheaval` 36, `Harvest` 36, `Crisis` 30, `People` 20, `Raid` 18, `Peace` 16, `Stirring` 15, `Warning` 14, `RaidWarning` 14, `Settled` 13, `Mana` 13, `Contact` 11, `Move` 10, `Culture` 9, `Myth` 8.
- **Rarity (`rarity`):** `World` and `Landmass` firsts always receive +8 (never dampened by routine bursts). Otherwise: +10 if first time this kind occurred, +8 after ≥30 years, +4 after ≥10 years, 0 after ≥3 years, and −6 within 3 years (burst dampening).

The **threshold** rises logarithmically with population and settlement count:

$$\text{threshold}(\text{pop}, \text{places}) = 24.0 + 5.2 \cdot \log_{10}\!\left(\max\!\left(1, \frac{\text{pop}}{200}\right)\right) + 1.5 \cdot \log_{10}(\max(1, \text{places}))$$

| World scale | Population | Places | Threshold |
| --- | --- | --- | --- |
| Early bands | 300 | 3 | 25.6 |
| Growing region | 200,000 | 200 | 43.1 |
| Continental | 1,000,000 | 800 | 47.6 |
| Planetwide | 7,500,000 | 2,200 | 52.8 |

**Always-report bypass:** any event touching a **followed** place or people (`Society::follows` from [A Ledger for a Growing World](a-ledger-for-a-growing-world.md)) or a place the player **recently acted on** (within 25 years of a player weather cast, river move, land edit, spring, pass, outbreak, or a problem caused by one) bypasses the threshold and always reports as a headline, unless the player explicitly overrode that kind to `Never`.

## Three tiers

1. **Headlines (`news::Tier::Headline`):** events that clear the threshold (or touch a followed/acted-on place, or are overridden to `Always`). Major kinds (`Crisis`, `War`, `Upheaval`, `Harvest`, `Raid`), followed/acted-on events, `Always` overrides, fast-forward stops (`F`), and events ≥10 points above the bar **pause** time; marginal headlines **slow** time. **The game never moves the camera on its own** (the legacy auto camera glide in `hud.gd` was removed); clicking the feed item, alert, outliner row, or map pin flies to the place.
2. **The Feed (`news::Tier::Feed`, `game/scripts/ui/news_feed.gd`):** sits at the bottom-left (collapsible, hides when full-screen/side panels open), showing up to 12 newest entries from a 60-item rolling buffer (`SimCore.get_news_feed()`, refreshed only when `society.news_key` changes). Sub-threshold events gather into summaries in place. Followed places/peoples with recent headlines also show a `★` marker in the outliner (`outliner.gd`).
3. **The Record (`Society::record`, `history_panel.gd`):** unchanged — keeps every crisis, intervention, milestone, and chronicle chain.

## Summaries

Sub-threshold events merge deterministically by `(decade, bucket, scope, subkind)` in `sim/core/src/sim/news.cpp`:

- **Food trouble** (by decade, region, and `ProblemKind`): e.g. *"A dry decade in the eastern hills: 40 villages short of food"*, *"High water in the great river's valley of Mahi: 2 villages flooded this decade"*.
- **Capabilities** (village-level spreads from `Society::first_uses`, summarized yearly by decade and practice): e.g. *"Twelve villages took up granaries this decade"*, *"32 villages took up terraces this decade"*.
- **Settlements & moves** (by decade and region): e.g. *"Three new villages settled in the river valley of Libilim this decade"*.
- **Raids, contacts, myths, tremors** (by decade): e.g. *"Two new contacts between peoples this decade"*.

## Map signs that scale

In `game/scripts/society_view.gd`, trouble badges stay individual at close-up zoom (`region_view.close` or `rig.dist < 0.08`). When zoomed out, nearby troubled places merge within a great-circle angle proportional to `rig.dist` (`clamp(dist * 0.14, 0.012, 0.22)`) into pooled **regional trouble signs** showing the dominant trouble icon, worst severity colour (red if any place is in hunger, amber if warnings only), and the place count. Hovering or clicking a regional sign opens the trouble card with the breakdown, total people affected, worst cause, and sample places. **Followed places** are never merged into clusters so their individual badges always stand out.

## Counts before and after (100 simulated years)

Measured via `build/sim_tests.exe -tc="measure news*" --no-skip` at `kLastSpeedIndex` (unpausing after each pause). Simulation outcomes (end population, place count, and record entries added) were bit-for-bit identical before and after.

| Save (100 years) | Before: Old UI (`War+Upheaval`) | Before: Core `Problems` | Before: All 16 kinds | **After: Scaled default** |
| --- | --- | --- | --- | --- |
| **Early** (`near_life_level4`, y0→y100, pop 300→1,565, 3 places) | 0 (0p / 0s) | 1 (1p / 0s) | 9 (9p / 0s) | **9 (6p / 3s)** |
| **Middle** (`peoples_apart_y600`, y600→y700, pop 1.03M→2.25M, 792→1,085 places) | 7 (7p / 0s) | 12 (12p / 0s) | 32 (32p / 0s) | **8 (7p / 1s)** |
| **Planetwide** (`planetwide_seed1_y1300`, y1300→y1400, pop 7.50M→9.85M, 2,200→2,238 places) | 7 (7p / 0s) | 12 (12p / 0s) | 35 (35p / 0s) | **7 (3p / 4s)** |

### Planetwide century review (`planetwide_seed1_y1300`, y1300→y1400)

All 7 interruptions under the scaled default (bar ≈ 52.8–53.5):

1. `y1300.8` **[Mana PAUSE, w=104.0]** Mana +15: The first town *(world-first)*
2. `y1304.8` **[Culture slow, w=55.3]** The people build carts *(world-first wheel)*
3. `y1307.8` **[Culture slow, w=56.5]** The people terrace the hills *(world-first terraces)*
4. `y1312.8` **[Settled slow, w=53.8]** Voyagers find new land at the river valley of Kadei *(new continent)*
5. `y1325.8` **[Culture slow, w=55.2]** The people cast bronze *(world-first bronze)*
6. `y1333.5` **[War PAUSE, w=54.6]** War: the people and the Dadeim *(major war)*
7. `y1366.8` **[Settled PAUSE, w=65.0]** Vili becomes a great city *(first great city)*

Routine settlements (23 pauses in `AllBits`), local bridges, small border contacts, and individual village lean seasons dropped cleanly into the feed summaries (26 decade summaries active in the feed; `record+5532` unchanged).

**Followed village proof on planetwide:** following village `id=2201` (*the river valley of Kidin*) on `planetwide_seed1_y1300` produced 2 followed-place pauses (`y1300.2 [Crisis PAUSE w=25.0 FOLLOWED] Hunger at the river valley of Kidin...` and `y1308.2 [Settled PAUSE w=7.4 FOLLOWED] A permanent village at the river valley of Patadai`), despite both having weights far below the 52.8 global bar.

## What the player's settings now mean

- **Default:** Scaled mode (`Attention::Problems = 2`, upgraded automatically from the old `War+Upheaval` default on load in `game.gd`).
- **Bell menu (`hud.gd`, `game.gd`):** toggles **Scaled to world (default)** vs **Mute all pauses** (`Attention::Never = 0`), and lists all 16 event kinds as per-kind **overrides** (`CommandType::NewsOverride`, saved in save version 35). Clicking any kind cycles `Auto` (scaled) → `Always` (always pauses) → `Never` (never interrupts, feed/record only) → `Auto`, with a **Reset overrides to Auto** option. Legacy `kAttentionMask` bitmasks remain supported in core for replay compatibility.

## What was left for Omens

Omens (a weak foresight ability with confidence levels and possible false positives) was deliberately left for a later sprint so this sprint stays strictly observational and deterministic without adding a new player ability or uncertainty model. `news::FeedItem` and the three-tier feed/headline UI have clean room for an Omen tier or confidence tag when that sprint is picked up.

## Checks

- **Native tests:** `build/sim_tests.exe` — 424 passed on full run + 3 fixed (`society_loop_test.cpp` superseded preset test updated for News That Scales; `society_test.cpp` two save-tail corruption offsets updated for `follows`/`powers`/`news` sections); targeted re-run of all 10 affected/new test cases passed (206 assertions, 0 failed), plus 5/5 in `news_test.cpp` (32 assertions, 0 failed) including the three-save + followed-village measurement.
- **Save version:** `kSaveVersion` is 35 (`Society::save_news` / `load_news` in the appendix); versions 20–34 load cleanly with empty news state.
- **Godot import / GDScript:** `godot --headless --path game --import --quit` exited with 0 script errors across the entire project.
- **Doc links:** `tools/check-doc-links.ps1` passed.
