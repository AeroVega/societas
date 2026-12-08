# Knowledge Travels: a first cultural model

Peoples now differ in what they do, what they believe, how they speak and how they decide, and the differences come from their land, their history and their contact. What a village does shows on the ground: palisades, canals, plough teams, fish racks, raised stores, shrines, a chief's hall or the elders' ring. The people card and the record say why.

Kickoff: [knowledge-travels-kickoff.md](knowledge-travels-kickoff.md). Not done here: a technology tree, a research currency, player teaching, or a technology reward for victory.

## Source and setup

- Source: `main` at e64566e ("Inspiration images in assets (#30)"). Branch `t3/knowledge-travels-gameplay`.
- Build: Windows, MinGW (`scons platform=windows use_mingw=yes`), Godot 4.7; Blender 5.3 for the art (`game/assets/art/src/build.py`).
- Hardware: AMD Ryzen 7 7800X3D, AMD Radeon RX 9070 XT.
- World: the default world, seed 1, presets on. Scenario tests use the made-up land in `sim/tests/sim/made_up_land.h`.
- Saves: `build/sim_tests -tc="knowledge travels: write the walkthrough's saves*" --no-skip` writes `build/knowledge_travels_y400.societas`, `_y900` and `_y1500` (the default world watched from the start of Part 2, paused). Save version 14; older saves are refused with the usual message. The near-life fixture was rewritten.

## The four dimensions and how they relate

The model lives in `sim/core/include/societas/sim/culture.h` and `sim/core/src/sim/culture.cpp`. Its numbers are in the header, each with a comment; the technical design's decision log summarises them.

**Practices** are things a village does. There are five, each with a real effect in the existing rules:

| Practice | Effect | Where it comes from |
| --- | --- | --- |
| Granaries | Grain spoils 45% less; stores hold 30% more | Hungry years in a farming village |
| Canals | River farms only: 18% more land; 55% of flood and low-river losses kept | Harvests lost to floods or a low river; needs coordination to dig |
| The plough | 25% more land per farmer; 8% more fields | Unworked land, with oxen near (herding, livestock by trade, or a herding neighbour) |
| Palisades | Half a raid's take kept; 60% fewer raid dead; 35% fewer war dead; costs timber | Being raided, or a season on a war front |
| Fish racks | Fresh fish spoils 70% less | Spoiled fish where salt is short |

A village can know a practice without using it. Use moves toward how well the practice fits the land: canals fit a floodplain, granaries fit dry farming, the plough fits open fields. A practice that stops fitting fades within a generation or two. Where timber is short, palisades become drystone walls and granaries become clay stores. This is the same idea adapted to local materials, not a new idea.

**Beliefs** grow from what a people lives through, and fade over centuries if nothing renews them:

- "The river gives and takes" grows from floods.
- "The lean years are remembered" grows from hunger.
- "The guest is fed" grows from trade, and spreads along trade routes.
- "The dead of the war are owed" grows from deaths in war.

Beliefs change behaviour:

- A guest-right people is slower to raid a trading partner and presses a war longer before it starts.
- A people that owes its war dead goes to war sooner and builds palisades sooner.

No belief is about the player.

**Speech** parts with time apart. Two peoples drift from their common ancestor's speech and no longer understand each other after about 800 years. Trade makes them familiar, which partly offsets this, and the record notes when go-betweens appear. A people that hears of a practice keeps the giver's word for it when they understand each other well enough. Otherwise it coins its own word. Understanding also scales how readily practices travel between them.

**How a people decides** has three forms: bands, elders or a chief.

- Coordination grows from settled villages, food shared within the people, canals and trade.
- Hierarchy grows from war, a large village and canals.
- A chief has a seat in the largest village. The seat takes 6% of the harvest from villages within 12 days' walk and sends food back to the hungry.
- Taking too much from villages that get little back builds resentment. When the resentment breaks, they refuse the chief's share.
- A chief's hold outlasts what made it for a generation or so.

The dimensions feed each other through these causal links:

- Floods teach canals and the river belief.
- Canals need coordination and raise hierarchy.
- War breeds chiefs, palisades and the war-dead belief.
- Trade carries practices, words and the guest custom.
- Speech governs how much of a practice travels.

## State: groups, peoples and places

- **Each village** (`Group::culture`, `GroupCulture`) holds:
  - use, heard and need for each practice;
  - which practices it knows and who it learned them from;
  - which are built of stone;
  - its hands at war this season and the food lost to war;
  - tribute paid and food received;
  - days to its chief's seat.
- **Each people** (`People::culture`, `PeopleCulture`) holds:
  - belief strengths and their record entries;
  - its word for each practice and whose word it is;
  - when each practice was first used and when it faded;
  - coordination, hierarchy, polity, seat and tension;
  - the reason for its current polity;
  - war losses.
- **Each contact** (`Contact::culture`, `ContactCulture`) holds familiarity, both sides' grudges, the food each side lost to war, and the record entries for parted speech and go-betweens.
- **Places:** works stay where they were built. When a village moves, it leaves its canals and palisades behind. Migrants carry 70% of their habits (granaries, the plough, racks) and none of the works. A new people keeps 80% of its parent's beliefs, all of its words, half its coordination and a quarter of its hierarchy, and owes no chief.

## Causal rules

- **Independent development:** need comes from the village's own year (hunger, losses, raids, spoilage, unworked land). When it builds past a seeded threshold, the village works the practice out itself. No biome gets a bonus. The fit comes from the village's own land.
- **Contact:**
  - Each year, a village hears of what its neighbours use along open links. Links carrying goods carry more. Each side of a war front hears of the enemy's palisades and nothing else.
  - Exposure is not adoption: use only rises where the practice fits.
  - Links closed by war, raids, storms or lost reach (`link_closed`) carry nothing new.
- **Conflict:**
  - A front village sends 8 to 14% of its hands to war for the season, depending on coordination. Its fields lose those hands.
  - Coordination musters up to 30% more strength.
  - After a war, both sides change how they decide:
    - a beaten chief loses his hold;
    - a beaten council turns to war leaders;
    - the winner's war leaders gain;
    - a draw raises hierarchy a little.
  - Both sides keep grudges, and the record counts the food each side lost.
  - No practice passes to the victor.
- **Retention:** closing a route stops new hearing. Use stays as long as the practice fits, and fades at 2.5% a year once it no longer does. A practice taken up again within 150 years of fading is not reported a second time.

Every change writes a record entry of the new kind `Culture` (18). Each entry has a title, a text, a cause and an effect, for example: "The Dry build raised granaries" with "They saw it among the River people..."

## What the player sees

The models are four new families in `game/assets/art/culture/`, with two levels of detail (LOD0 and LOD1) each, built by the existing generator (`societas_art.py`). The colours come from the existing palette and the shapes follow the inspiration images.

- `defences`: a palisade run, a palisade gate, a drystone wall run.
- `works`: a canal run, a plough team (two oxen, the plough, the ploughman, furrows), a fish rack.
- `shrines`: river posts, ancestor stones, a feast ground, war poles.
- `seats`: a chief's hall, a council ring, a raised store, a clay store.

`places_view.gd` lays out each village from the snapshot's new fields (`practices`, `stone`, `beliefs`, `polity`, `seat`):

- A palisade ring with a gate surrounds the huts, or a drystone wall where timber is short.
- Canals run out through the fields of river farms.
- Plough teams work the fields.
- Racks stand by the huts.
- A row of raised or clay stores stands where the village keeps grain against the lean years.
- A shrine stands for each belief its people holds.
- The chief's seat has a great hall in place of the village hall.
- Each Elders village of some size has a council ring.

A village whose people know a practice but don't use it shows nothing for it.

The people card shows:

- how they decide, with the reason on hover;
- a row of practice glyphs: bright where villages use the practice, faint where it is only known. Hover shows the people's word for it, whose word that is, who they learned it from and what it does;
- held beliefs;
- for each neighbour, a speech glyph that fades as their speech parts, with the level of understanding on hover.

The record panel colours `Culture` entries green.

## Scenarios (automated, `sim/tests/sim/culture_test.cpp`)

Each scenario is a native test on the made-up land. All ten pass.

| Scenario | What it shows |
| --- | --- |
| A raided village works out palisades for itself; the raiders, never raided, build none | Independent development from a village's own history |
| Unused, palisades rot once no raid or war has come for generations; they still know how | Retention and loss: the practice falls out of use and stays known |
| Farmers beside herders work out the plough; farmers with no herds near never do | Development from geography (oxen near) |
| Contact carries several practices; each people takes up only what fits its land | Exposure is not adoption: herders know the plough and don't use it; dry-land farmers take granaries and the plough, know canals and dig none; canals only on rivers; the word is borrowed; the record says "They saw it among" |
| A closed way carries nothing new; what a village already uses stays | Route interruption and retention |
| Speech drifts apart with the generations since peoples parted; trade breeds go-betweens | Language change without merging |
| A belief grows from what a people lives through, shapes what they do, and fades when nothing renews it | Belief from experience; fades after about 250 years |
| War takes hands from the fields on both sides, and changes how both decide; victory teaches nothing | Conflict costs both sides; institutions change on both sides; only palisades pass between enemies (seen on the front), and not as a reward |
| Migrants carry their habits, not their works | Migration carries some traits; works stay with the place |
| Culture saves and loads exactly, and a loaded society goes on the same | Determinism and save/reopen |

## The default world (seed 1, watching, no player acts)

From the save generator's printout:

| Year | The people (homeland) | The Dadeim | The Vidada |
| --- | --- | --- | --- |
| 400 | 142,504 in 127 villages; elders; granaries in 61, plough in 108; "the guest is fed" held | 2,184 in 24; elders; granaries in 16, plough in 16 | not a people yet |
| 900 | 733,667 in 170; elders; granaries in 95, plough in 150, first canals (3); the guest belief held | 94,760 in 22; elders; the guest and war-dead beliefs held | not a people yet |
| 1500 | 745,940 in 170; a chief, seat on the river; canals in 46 river villages | 99,852 in 20; a chief; three beliefs held (lean years, guest, war dead) | 6,392 in 2; a chief; a drystone wall and clay stores (short of timber); three beliefs held |

- Speech: by year 900 the people and the Dadeim no longer share a tongue (apart 1.0). Trade keeps them at 0.6 understanding (go-betweens). All three peoples still say "paikein" for the plough, the homeland's word, borrowed before the tongues parted. The Dadeim and the Vidada call palisades "vikei".
- The practices differ by land, not by name. The homeland's river villages dig canals. The dry-coast Vidada build in stone.

## Labels-off views

The captures come from `--culture-shots` (`game/scripts/culture_shots.gd`) on the year-900 and year-1500 saves, with the interface hidden. The village and people labels drawn on the globe still show.

- [chief-seat.png](knowledge-travels/chief-seat.png): the homeland's seat. A great hall with a red-painted ridge, crossed finials and banners stands where a village hall would. Around it are raised stores on posts, the feast ground (the guest belief) and canal runs leading out through the fields.
- [walled-chief-seat.png](knowledge-travels/walled-chief-seat.png): the Vidada seat on a dry coast. A drystone ring wall (open where it meets the shore), clay beehive stores, ancestor stones, war poles, the feast ground and the chief's hall.
- [elders-village.png](knowledge-travels/elders-village.png): a village of an Elders people (year 900). The council ring of log benches about a fire stands beside the ordinary hall; a plough team is in the fields.
- [canals.png](knowledge-travels/canals.png): canal runs with sluices across the fields beside the river.
- [people-card.png](knowledge-travels/people-card.png): the people card. It shows how they decide, the practice glyphs (granaries, canals and the plough bright; palisades and racks faint, known but unused), the held belief, and speech glyphs beside each neighbour.

Observations are my own. No unfamiliar viewers were asked. From these views:
- A chief's seat is recognisable from afar.
- A walled village is unmistakable.
- Raised stores and a council ring are readable close up.
- Canals are the weakest signal. They read as thin lines at the regional zoom.

## Checks

| Check | Result |
| --- | --- |
| Native suite (`build/sim_tests`), run alone, after the last core change | 281 passed, 0 failed (40 skipped are tools and diagnostics), including the tick-budget timing tests |
| `res://tests/smoke_test.gd` | PASS |
| Flow test (`--flow --settle=10`) | PASS |
| Save version | 14; the near-life fixture rewritten; Part 1's tests that load it pass |
| Determinism, save/reopen | The scenario test saves mid-history and runs both copies on, comparing states exactly |

Existing tests changed by the new rules:
- `memory_test.cpp`: villages in the flood scenarios are held to no granaries. A hungry village now learns granaries, and those stores saved the very lives the flood stories count (base: 462 deaths; with granaries: none).
- The default world's moved-river flood still becomes a story, but ends about year 550 instead of 446. The horizon moved from 480 to 580.

## Performance

`--part2-only` benchmark, 2560 x 1440 fullscreen, the same DLL build settings for both. Base is e64566e built in a scratch worktree. Runs alternated base and new, each with `--profile`. Overall 1% low:

| Run | Base | New |
| --- | --- | --- |
| 1 | 52.3 fps | 53.8 fps |
| 2 | 50.8 fps | 53.9 fps |
| 3 | 57.3 fps | 57.9 fps |

Sim tick times are equal. The bar (no more than 2 fps lower) holds.

A first matched pair, before the fix, read 42.9 and 42.7 fps against 49.9 and 53.3. The main-thread profile traced it to the snapshot:
- each people's culture (practices, beliefs and speech, with label strings) went into every state;
- each village's culture signature was formatted as a string.

After the fix:
- the people card fetches culture on demand (`SimCore.get_culture`, like `get_economy`);
- a village sends only five small fields, and its layout signature packs them into one integer;
- `get_state` costs 0.1 ms more per snapshot than base, and the places check 0.2 ms more.

Inherited and unchanged: the 1% lows of 37 to 55 fps in the rain-armed, river-tool and close-up segments occur on base too.

## Limits and known issues

- Five practices, four beliefs and three forms of rule. The rules generalise: need, hearing, fit, gates and fading per practice. But each new practice needs its own effect wired into the existing rules.
- Fish racks never appear on the default world: its fishing villages have salt, so fish do not spoil. They are covered by the rules and the models, not by a capture.
- Canals are hard to read at the regional zoom.
- Palisades appear only in border villages linked to a hostile people. On the default world that means few palisaded villages in 1,500 years.
- Words are coined from the world's name generator. There is no real phonology, and a word is either borrowed whole or coined anew.
- One belief per kind of experience. Beliefs do not split or compete within a people.
- Elders have no single seat: each Elders village of some size shows its own council ring.
- No unfamiliar viewers were asked (the kickoff asks for this). These captures are a first pass for that.
- The Godot import added `.import` files for the inspiration images (`game/assets/inspiration/`). They are not part of this change.

## Open design questions

- Should practices form a small graph of prerequisites learned from experience (the plough needs oxen, canals need coordination), without becoming a technology tree?
- How should speech grow into language families the player can see, such as sounds shared across peoples on a map layer?
- Can a people hold contradictory beliefs, and can belief divide a people as distance does now?
- Should chiefs grow into larger polities (paramount chiefs, tribute between peoples), and what keeps them from ruling everything?
- Should practices change the land itself: canals redrawing fields, terraces, fallow rotations visible from orbit?
- What is the smallest set of new visual states (village plan, roof style, colours) that makes two peoples distinguishable at the regional zoom, where the culture models are too small to read?
- How should the player's acts (a moved river, a salt flat) feed culture directly beyond hardship, without people ever learning a god exists?

## After the merge

Merged into `main` last (Dec 8, 2026), on top of the other three:

- A village saves its economy, then its survival, then its culture, in save version 14. Culture records are kind 19 (survival records took 18).
- Bands and camps gain no need, learn and give up no practice, build no works, pay no tribute and receive no gifts. A seat that becomes a camp is replaced, and a village that moves leaves its works before it becomes a band.
- Practices travel along every open trade link, navigable rivers included. A test checks that a river carries a practice between two peoples and that a river blocked by rapids carries nothing.
- The legacy memory test watches until the record tells of granaries kept dry, about year 720 with river trade.
- On the default world (seed 1) at year 900 the people has a chief with a seat, granaries in 46 villages and canals in 124.
