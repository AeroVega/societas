# Legendary biomes: rare places worth discovering

**Historical planning reference (December 28, 2026).** Preserved for the simulation-first direction; this is not an active sprint or implementation authorization. The implementation state, mode split, player-agency model, prerequisites and proposed phase sequence below describe the earlier game. For current direction consult [the vision](../vision.md), [Simulation First](simulation-first.md) and [the roadmap](../../ROADMAP.md). For as-built technology and biomes consult [the technology web](../technology-web.md) and [Legendary biomes](legendary-biomes.md). The earlier proposals do not override those documents.

**Owner direction, December 28, 2026. Planning only.** Wait until [PR #133, A world that reads](https://github.com/AeroVega/societas/pull/133), has merged before starting implementation. Reassess the resulting terrain and world-generation architecture then; no simulation, rendering, or creature-spawn changes are part of this document.

## The player promise

A planet should feel recognizably natural but worth exploring. Stretch real-world biology and geology into extraordinary, internally consistent places, even on Earth-like planets. Keep the ordinary biomes abundant enough that a legendary biome truly stands out. The player should discover it by exploring the world, not by following a quest marker, notification, rarity counter, or collection checklist. A glimpse from orbit, a strange coastline, or a landscape observed up close can invite further travel. A region should be worth visiting in its own right, not merely a source of bonus resources.

## Planet-level rarity (confirmed direction)

- On a habitable planet, guarantee the eventual emergence of **two or three legendary biome regions** selected from the initial catalogue of nine. Rarity is within each planet, not across playthroughs: most of the surface is ordinary, and the player may never find the extraordinary regions.
- Apply the same philosophy to the existing [nine legendary beasts](../legendary-beasts.md): guarantee the emergence of **two or three distinct legendary species** per habitable planet, rather than most suitable planets having none. This is an intended change to the existing rarity rule, not a statement about the current implementation.
- Guarantee emergence, not perpetual survival or discovery. Changing climate, geology, ecology or player interventions may alter a biome and may erase a beast lineage before any people encounter it. Do not forcibly respawn one just to maintain a count.
- Require an unusual conjunction of suitable conditions for each region or lineage. Choose and reconcile viable locations through world formation and evolution; don't scatter randomly painted exotic patches or place organisms in impossible habitat. Exact qualification thresholds, how to reconcile the target with extreme player-built worlds, extent and selection weights are implementation/design questions to resolve after PR #133.
- Keep the guarantee internal. No map labels, special location pins, global count, or initial announcement that reveals what is out there. Local observable evidence and people's own names, stories and knowledge can arise naturally.

## Initial catalogue of nine

These are working concepts, not final art specifications or implementation commitments. Treat the formation conditions as plausible hypotheses to investigate; retain scientific grounding while allowing imaginative extrapolation.

| Working name | Distinctive appearance | Rare conditions and ecological character to explore |
| --- | --- | --- |
| Glasswood | Pale, partly translucent, silica-rich woody plants in an otherworldly forest | Volcanic silica-rich soils, stable moisture and a specialized lineage that deposits mineral structures; treat translucence as an artistic/biological extrapolation, not ordinary glass trunks. |
| Lantern Marsh | A wetland whose shallow water, vegetation and organisms glow at night | Persistent warm, slow-moving water, stable nutrients and an evolved bioluminescent community; the glow is biological and especially apparent at night. |
| Crimson Expanse | Deep-red dunes and sculpted mineral towers | An arid basin, rich iron-bearing sediment, long weathering and persistent winds; hardy desert life and rare water sources remain part of the landscape. |
| Prism Reefs | Iridescent, vividly colored reef colonies in clear shallow seas | Warm, sunlit, stable tropical shelves and an exceptional reef-building lineage; color comes from structure and living organisms. |
| Skyroot Forest | Colossal rainforest trees and interwoven living root bridges spanning streams and gullies | Sustained heavy rainfall, sheltered terrain, old-growth continuity and specialized tree/root evolution; rich vertical habitat. |
| Singing Hollows | Wind-carved stone arches, hollows and resonant canyon walls | Suitable erodible rock, long-lived dry winds and unusually resonant cavities; use natural acoustic effects rather than supernatural sounds. |
| Frozen Bloom | Glacial surfaces streaked with vivid cold-adapted life | Persistent ice, seasonal light, meltwater and specialized cold-tolerant microorganisms; color and extent respond to season and climate. |
| Emerald Caldera | Exceptionally lush, isolated green basin within volcanic walls | An old protected caldera, fertile deposits, reliable water and a mild local microclimate that permits an isolated ecosystem. |
| Mirror Basin | Vast, shallow reflective mineral lake that floods seasonally | An unusually flat closed basin, mineral accumulation, seasonal inflow and evaporation; seasonal wetlands or salt-adapted life along its edges. |

All nine should look markedly different from ordinary neighboring terrain *and* from one another. Draw inspiration from remarkable natural landscapes, planetary geology and imaginative game biomes without copying a recognizable fictional setting. Distinct silhouettes, materials, color, movement, sound and scale matter more than high saturation alone.

## Endemic wildlife (confirmed addition)

Each legendary biome should support distinctive animal species that evolve to exploit its unusual conditions. Give each its own original visual identities, scale, behavior, diet, shelter, life cycle, ecological role and environmental limits. Their adaptations should tell the player why they belong in that place, rather than simply recoloring ordinary animals. For example, a prospective Lantern Marsh species might perceive or use bioluminescence, while animals in Glasswood might exploit unusual canopy food or mineral-rich soils. These examples are exploratory, not final creature designs.

Do not use ordinary wildlife as native resident species in legendary biomes. Ordinary animals may wander into compatible transitional margins and edges, but the biome's core should be inhabited by its own endemic wildlife, not a normal regional roster. Endemic species are separate from the two-to-three legendary giant species guarantee: a rare biome may contain multiple distinctive ordinary-scale organisms. Their populations, survival, migration, extinction and any cultural meaning should arise from the same ecological simulation as other wildlife. If conditions disappear, endemic life may decline or vanish. Final creature rosters, asset work and mechanics are deferred until after PR #133.

## Economy, culture and a world's memory (confirmed direction)

Legendary places should shape the lives and identity of nearby peoples, not provide automatic numerical bonuses or universal beliefs. Let societies discover places and learn their uses through actual encounters, local resources, practices, trade and historical events. Different societies may value the same place differently: as a sacred refuge, a livelihood, a source of prestige or a place to exploit. Local names and traditions should arise from experience, not developer names or a global discovery checklist.

Candidate examples to develop after PR #133:

- **Glasswood:** unusual sustainable materials might support distinctive crafts, architecture and trade; overharvesting threatens the forest and its inhabitants.
- **Lantern Marsh:** nighttime fishing, festivals and taboos might develop around the luminous ecosystem and its seasonal changes.
- **Singing Hollows:** resonant stone formations might inspire music, sacred gatherings and pilgrimage routes.
- **Mirror Basin:** seasonal salt harvests could shape trade routes, settlement patterns and movements with the water.

Treat these as possibilities, not predetermined outcomes. A society may never discover a region or develop its potential uses. Trade, migration, beliefs, conservation, extraction and ecological damage should track actual simulated conditions and knowledge. Conflicting cultural and economic interests can give the player reasons to act without a mandated quest or win condition. A vanished region can remain in local stories and records if people actually knew it. Preserve the geography-driven economy, existing player-agency boundary and historical truth.

## Technology web integration (confirmed direction)

Extend the existing [technology web](../technology-web.md) with optional, interconnected discoveries driven by actual contact with legendary biomes, their endemic organisms and unusual materials. Geographic opportunity, need, experimentation, existing knowledge, material access and infrastructure should determine whether people discover or adopt a practice. Model possible pathways, not mandatory unlocks: a specialized material might inspire a new craft, an endemic animal might suggest a technique, or an unusual acoustic landscape might lead to new instruments or knowledge of sound. Adaptations may be useful outside the originating biome; other peoples can learn through travel, contact, exchange or migration without necessarily having the original resources. Distinguish knowing a practice from being able or willing to use it locally.

No legendary biome should automatically grant an exclusive technology tree, confer guaranteed superiority, or prevent a world without that particular biome from developing through other viable pathways. The implementation sprint should add concrete scenarios to the technology-web catalogue alongside its ecology and economy work, and test divergent outcomes and transmission. This integration remains deferred until PR #133 merges and the owner authorizes implementation.

## Future sprint boundary

Once PR #133 is merged and the owner authorizes the sprint, inspect the revised landform, tectonic, hydrology, climate, ecology and presentation systems. Establish an initial catalogue and simulation rules that can be extended without adding nine disconnected rendering hacks. Design the regions to be visible and geographically coherent across zoom scales. Consider effects on flora, wildlife, settlement patterns, resources and how societies remember a place; avoid inventing a bonus or penalty for every region just because it is rare.

Before expanding, demonstrate a small representative slice with reproducible seeded worlds, near and distant views, normal neighboring biomes, and a world-building history that explains the region's existence. Validate the planet-level emergence distribution separately from habitat suitability, persistence and discovery; keep player freedom, ordinary world variety, performance and existing simulation truth. The owner will judge whether exploring the result is fun. Do not start this work now.
