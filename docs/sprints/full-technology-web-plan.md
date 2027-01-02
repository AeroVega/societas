# Expanding the technology web: stone tools to the modern age

**Historical planning reference (December 28, 2026).** Preserved for the simulation-first direction; this is not an active sprint or implementation authorization. The implementation state, mode split, player-agency model, prerequisites and proposed phase sequence below describe the earlier game. For current direction consult [the vision](../vision.md), [Simulation First](simulation-first.md) and [the roadmap](../../ROADMAP.md). For as-built technology and biomes consult [the technology web](../technology-web.md) and [Legendary biomes](legendary-biomes.md). The earlier proposals do not override those documents.

**Planning / brainstorm, December 28, 2026. No implementation is authorized yet.** Connie's intended horizon is the full arc from early stone-tool makers to the modern age. This supplements the [existing technology web](../technology-web.md), not a replacement for it or a claim that the simulation currently reaches modernity.

## Where we stand

The current implementation has eighteen practices (the original fourteen plus fish weirs, tended wild land, outrigger canoes and star paths), with multiple routes, hidden local discovery thresholds, differing knowledge/adoption, limited hands, reasons for refusal, permanent annals, off-screen learning and contact, geographically scarce and exhaustible minerals, and long-distance trade. Phases 1–4 are built but still await the owner's hands-on judgment. The wider 81-entry, 119-route data draft and 49-scenario catalogue are design resources, not 81 implemented practices. Phase 5 (food, sea and reunion) is partially built; phases 5–7 are the immediate continuation.

## Player promise

Let people begin by shaping stone and learning from the world they inhabit; over many generations some may reach modern engineering, science, communication and public health. Others may remain mobile, pastoral, maritime or agrarian for long periods, thrive without particular industrial practices, lose capabilities, or learn through late contact. No mandatory progression or universal age clock, no civilization-wide score, and no technology purchase tree. A region's technology is a history of problems, discoveries, contact, materials and choices.

A player should be able to watch a meaningful chain unfold, see it change the world, understand what made it possible, and make physical or social-environmental interventions consistent with the existing player-agency boundary (rather than directly grant an invention). In Sandbox the whole web can be inspected; in Chronicles it is gradually revealed by the world's actual experiences. Preserve causal annals and the distinction between knowledge, adoption, dependence and material/infrastructure access.

## Connected capability families (candidate catalogue)

The eras below organize planning; they are **not global unlock gates**. The examples are prompts to derive entries, alternative routes, capabilities, dependencies, trade-offs, and visible effects, not a requirement to create an entry for every named object.

| Family | Early roots | Intermediate possibilities | Modern possibilities |
| --- | --- | --- | --- |
| Tools, materials and manufacture | Stone flaking, fibers, wood, fire, hafting | Pottery, kilns, glass, metalworking, alloys, standardized parts | Machine tools, steelmaking, chemical processes, industrial materials, precision manufacture |
| Food, water and ecology | Gathering, hunting, fishing, fire, shelter | Weirs, gardens, herding, storage, irrigation, soil management, selective breeding | Mechanized agriculture, refrigeration, water treatment, resource-efficient farming, ecosystem protection |
| Travel, transport and logistics | Walking, carrying, rafts | Pack animals, wheels, roads, canals, seamanship, tides, star paths, compass | Rail, powered ships, motor transport, aviation, freight networks and containerization |
| Measurement, knowledge and education | Observation, teaching, oral records | Calendars, writing, numerical notation, weights, libraries, printing, optics | Scientific institutions, standardized measurement, laboratories, mass education, computing and data networks |
| Energy and infrastructure | Fire, manual labor | Watermills, windmills, animal power, pumps, furnaces | Steam, electrical generation and transmission, engines, renewable energy, safe civil energy systems |
| Communication and exchange | Speech, marks, barter, messengers | Recordkeeping, money, credit, postal relays, institutions and long trade | Telegraph, telephone, radio, digital communications and global trade networks |
| Health and public welfare | Care, botanical observation, cleanliness | Drainage, sanitation, quarantine, medical practice, hospitals | Germ theory, vaccination, pharmaceuticals, safe surgery, epidemiology and public-health systems |
| Housing, settlement and civic organization | Shelter, kinship, shared customs | Masonry, urban services, courts, councils, guilds, governance and finance | High-capacity infrastructure, diversified institutions, public works, administration and welfare systems |

### Legendary biome connection

If the [legendary biomes plan (PR #135)](https://github.com/AeroVega/societas/pull/135) is approved, exceptional habitats, endemic organisms and materials can open alternative discovery pathways. A lineage adapted to glowing marshes, for example, may inspire distinct approaches to illumination or observation. Others may learn an idea through contact but lack the originating material. These rare places should add variety, not be mandatory prerequisites for technological progress.

## How to expand without creating a brittle tree

1. Start from present native-data schema and the wider catalogue; inspect actual implementation and use its validator. Identify existing signals, means and capabilities before adding new ones. Avoid redundant entries that merely change a name.
2. Annotate each candidate with the problem it solves, observable driving conditions, possible routes, means it supplies, strict prerequisites only where necessary, materials/living kinds, reasons why it might not be adopted, upkeep and consequences, and how it is learned or lost. Many routes can satisfy an ability. Do not add invented resources or global locks simply to force an Earth chronology.
3. Design chains across families. Food preservation, spare hands and urbanization influence education and craft; improved measurement and recordkeeping enable coordination; cheap power makes manufacturing viable; transport and communication change how quickly goods, news, people and knowledge travel. Population, labor and energy are finite, not free rewards.
4. Make meaningful dependencies physical. Knowing a technique is different from access to the material, skilled people, infrastructure and market required. Let material scarcity and replacement technologies shift economic centers. An invention that becomes obsolete can leave physical traces and knowledge; a society need not retain everything forever.
5. New entries should have distinct, observable consequences; avoid a catalogue of hundreds of nearly identical percentage modifiers. New assets, world simulation and game UI should keep pace rather than wait until all entries are added. Do not claim generalized modern society is supported until its dependencies are actually modeled.
6. Reuse current simulation determinism, off-screen parity, causal annals and bounded performance verification; do not grow one expensive per-place search for every possible node. Profile with representative inhabited worlds and track the cost of expansion.

## Proposed implementation sequence (future authorization required)

- **Phase 5 — food, sea and reunion:** finish the existing foundations for diverse ways of living (preservation, viable non-farming paths, herding, gardens, maritime navigation, intercontinental contact, cultural reunion). Test successful pastoral, coastal and non-farming societies rather than every group converging on grain.
- **Phase 6 — counting, credit and rule:** calendars, writing, measurement, education, money, credit, administration, different institutions and knowledge transmission. Follow the emergence of one invention and its uneven diffusion between peoples, rather than assigning a global unlock.
- **Phase 7 — towns, health and power:** sanitation, contagion, medical institutions, water and wind power, furnaces, pumps, denser settlements. Connect public health and infrastructure to visible consequences.
- **Phase 8 — industry and networks:** industrial materials, machine tools, steam and mechanical power, rail/ships, specialized manufacture and labor, resource supply chains, cities and changing trade. First demonstrate a resource-dependent industrial network that can rise, become overdependent or lose its advantage.
- **Phase 9 — electricity, scientific medicine and communications:** electrical systems and utilities, precision instruments, mass knowledge, public health, power-dependent production, communications and transport networks. Verify alternative energy pathways and the benefits and costs of infrastructure, including uneven access.
- **Phase 10 — modern civilization:** contemporary computing, global logistics and information networks, modern agriculture and other complex services. Build the required institutional, supply, energy and population dynamics first. Spaceflight or speculative future technologies are outside the agreed horizon unless separately discussed.

These phases are proposed groupings, not deadlines. Review each through playable world history and meaningful cause/effect. The later phases may need splits or reordering once the foundations are inspected.

## Evidence that this is fun, not just a large database

- Run multiple fixed seeds and varied starting conditions: isolated coast, inland pastoral/boreal setting, river valley, separate continents with uneven minerals, dense trading archipelago, and a world missing a key material.
- Choose at least one plausible divergent chain in each phase. Can a non-farming settlement thrive? Can separate peoples solve navigation differently? Can a mineral-poor society acquire a capability through trade or substitution? Can an industrial center rise and lose its advantage? Can a distant community gain knowledge without the means to use it?
- Compare which capabilities are known, adopted, sustained, refused or lost, the distribution of invention dates, contact routes, material/infrastructure dependencies, and impacts on people, the land and player-facing history. Do not force a score target or require all technologies to arise on each planet.
- Watch the resulting places and travel routes. Verify that the player can answer why this happened here, why not elsewhere, how it spread and what followed. An event or change that matters should be visible in the world and in truthful local memory.
- Measure simulation speed and responsiveness with larger catalogues; cap tuning at the project's existing three rounds per goal, with matched conditions and honest reporting. Use bounded tests, selected captures, and owner playtest gates; full modern implementation is not an unbounded single sprint.

## Open questions for the brainstorm

- How much real historical specificity should the game use versus broader capability categories? How many entries are enough to make regional differences visible without overwhelming the player?
- What is the desired pace from first tool users to contemporary civilization in Chronicles and Sandbox? No automatic global age advances.
- Which modern systems need detailed simulation versus aggregate representation? What player actions and local stories make each worth building?
- How far should societies diverge in technology, institutions and lifeways before and after sustained long-distance contact? How can less industrialized societies stay viable without flattening actual constraints?

This document is a starting point for discussion. Do not change the game, run agents to implement the web, or treat illustrative technologies as accepted final specifications without Connie's direction.
