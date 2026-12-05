# Societas: world history and long-term direction

**Reviewed:** December 5, 2026  
**Purpose:** Consolidate the design direction established in the brainstorming session and translate it into guidance for future design, art, simulation and roadmap work.  
**Status:** Directional review. Confirmed principles are distinguished from proposals that still need prototypes. This document does not change Sprint Six or authorize implementation scope for the active sprint.

## The central direction

Societas should become a **world-history generator disguised as a planetary sandbox**. The defining experience is emergent storytelling: the player becomes attached to a civilization and wants to watch its history unfold. Creation, stewardship and discovery support that experience.

The player should feel like a god watching over an entire world, and take pride in creating a beautiful planet. The game should not achieve those feelings through a wall of dashboards. Its world should visibly carry the evidence of its own past.

A world with memory is foundational. Events do not merely appear in a log and disappear; they change places, habits, settlement patterns, architecture and the opportunities inherited by later generations.

## 1. Confirmed design direction

The following points were explicitly agreed during the session:

1. **Emergent storytelling is the defining experience.** Creation, stewardship and discovery support it, in that order of emphasis.
2. **The world remembers.** History must persist in the state and appearance of places, not only in text entries or numerical summaries.
3. **Civilizations may disappear.** Societas should reward worlds that develop over very long periods even when individual civilizations eventually decline or vanish. Survival of one civilization is not the universal objective.
4. **The player is an indirect force.** The player shapes conditions and intervenes through the physical world; inhabitants learn from their own experiences. The player does not directly teach them or control their decisions.
5. **Consequences need meaningful trade-offs.** Mana cost alone is insufficient. An intervention can solve one problem while creating another, potentially much later.
6. **Long-term play should be sandbox-like.** Players should choose their own aspirations rather than race toward one mandatory technological endpoint.
7. **The shared measure across playstyles should value deep and diverse history**, not the speed at which one civilization reaches a milestone.
8. **Visual storytelling should carry more of the narrative burden than dashboard prose.** Data and text explain what the world shows; they should not replace the world as the primary storytelling surface.

## 2. The player experience to design toward

The three strongest intended feelings are:

- “I became attached to this civilization and couldn't stop watching its history unfold.”
- “I feel like an actual god watching over an entire world.”
- “I created the most beautiful planet I've ever seen.”

These are experience goals, not acceptance criteria by themselves. Every proposed system should be tested against whether it gives the player another reason to care, understand, decide or discover.

A useful design priority test:

- Does this create a story that could only have happened on this world?
- Can the player understand why it happened?
- Does it change what a place or later generation is like?
- Can the player see or discover the consequence without reading a long explanation?
- Does it create a new reason to watch, investigate or intervene?

If a feature only adds another dashboard number, it needs a stronger justification.

## 3. World memory: history must change places

A persistent world history should connect simulation events to lasting physical and social consequences.

### Example: the Great Flood

1. A harvest is failing, so the player brings rain to the region.
2. The rain saves the harvest but is too intense and causes a flood.
3. The flood damages settlements and becomes a consequential event in the society's history.
4. Later generations remember the flood through stories, local customs or practical knowledge.
5. Settlements move to higher ground; new buildings use raised foundations; low-lying land may be used differently.
6. Centuries later, the region still looks different because of what happened there.

The event emerges from the interaction of intervention, weather, geography and society. The inhabitants adapt through their own experience; the player never issues an instruction to build on high ground.

A reusable pattern is:

**player intervention or world event → immediate consequence → collective experience and memory → learned adaptation → persistent change to the world → new opportunity or vulnerability.**

The same principle can apply to drought, fire, disease, conflict, migration, trade, resource discovery and environmental change.

### Historical traces

Candidate traces include:

- Abandoned settlements, ruins and old settlement footprints.
- Roads and trade routes worn into the landscape, including routes that later fall out of use.
- Agricultural terraces, irrigation works, field patterns and changed land use.
- Settlements relocated away from floodplains, coasts, unstable slopes or other remembered hazards.
- Architecture adapted to local climate, materials and remembered disasters.
- Burned forests, recovering vegetation, altered river channels, eroded coasts and reclaimed infrastructure.
- Cultural practices or myths whose geographic origin can still be found.

These should not be random decorations. A trace should be generated by an event, a long-running condition or an accumulated behavior, and ideally be inspectable through its history.

A civilization's disappearance should not erase its contribution. Later peoples may inherit its roads, reuse its buildings, settle around its ruins, adopt its techniques, or tell stories about it.

## 4. Civilizations, time and legacy

The world should be allowed to have a long history, not merely a long-lived winner.

Civilizations can rise, flourish, divide, migrate, merge, compete, recover, decline and disappear. These are possible chapters in a world, not automatically success or failure states. The player is not obliged to save every society, and a civilization surviving indefinitely should not be the only path to a satisfying result.

This does **not** mean collapse should be directly rewarded. The reward is meaningful history: adaptation, divergence, relationships, transformation, accumulated knowledge, visible legacy and consequential change. A world full of arbitrary catastrophes or dozens of tiny, meaningless societies should not score well merely because it has many events or entities.

The game should make it possible to follow one civilization closely while also appreciating the larger planetary history around it.

## 5. Visual direction: detailed, varied, economical

The planet should be beautiful and varied without requiring every location and every historical state to be a unique, expensive asset.

A useful asset-family model combines four dimensions:

| Dimension | Examples |
| --- | --- |
| Biome identity | Tropical forest, temperate woodland, grassland, desert, tundra, wetland, coast |
| Environmental condition | Wet/dry, lush/sparse, seasonal, snowy, burned/recovering |
| Historical state | New settlement, mature settlement, abandoned place, ruin, reclaimed ruin |
| Cultural adaptation | Local materials, roof and wall forms, elevated foundations, farming patterns, infrastructure |

Two settlements with similar population and age should still look different if one is in a tropical wetland and the other in an arid basin. A settlement with a history of flooding should gradually express that history in its siting and architecture.

### Technical-art principles to explore

- Reuse base mesh families with material, texture, geometry and placement variants.
- Select variants deterministically from the world seed, location, biome, environment, age, culture and historical state.
- Use overlays and compositing where they can express change more cheaply than entirely separate assets.
- Let detail follow zoom: broad recognizable patterns at planetary scale, individual terrain and vegetation at regional scale, settlement layout and architecture at close range.
- Preserve visual continuity: revisiting an unchanged location should show the same seeded arrangement; changes should reflect changes in the simulation.
- Keep the existing performance budget as a hard constraint. Visual richness must not quietly become a forest of unique, expensive objects.

This is a direction for a future technical-art review and prototype, not a final asset pipeline specification.

## 6. Three presentation lenses

A promising model is three ways of looking at the same simulation. These are proposals, not finalized mode boundaries.

### Observer — experience

- Minimal interface and data overlays.
- Cinematic camera movement, environmental motion, lighting and optional camera tours.
- Easy pause and time-speed controls.
- Small contextual identity when selecting a place, without turning the view into an instrument panel.

The purpose is to enjoy the planet and follow the lives and history unfolding on it.

### Strategist — understand and intervene

- Full simulation information: climate, biomes, population, resources, settlements, routes, migration and warnings.
- Inspection of places and societies.
- Intervention tools and clear explanations of costs, trade-offs and possible consequences.
- Tools to find the causes of a problem and judge where an intervention may help or harm.

The purpose is to make informed indirect decisions without implying direct control over inhabitants.

### Historical — reflect

- A timeline that can revisit earlier periods.
- Before-and-after comparisons and historical map states.
- Migration, trade and settlement histories.
- Civilization lineages, splits, mergers, decline and disappearance.
- Inspection of landmarks, ruins, scars and cultural adaptations through their origins.

Historical inspection should not silently mutate the live simulation. It should make the causal chain of the world's history easier to understand.

The modes should be lenses, not three independent games. They should share the same world and simulation, and should not hide essential information arbitrarily. The existing cinematic-mode idea and living chronicles should be reconciled with this model rather than built as disconnected parallel features.

## 7. Sandbox aspirations and player-authored stories

The long-term experience should support choose-your-own-adventure play. There should be no mandatory race to multiplanetary development and no single required definition of a successful world.

Possible aspirations include:

- Create a beautiful, geographically diverse habitable planet across multiple continents.
- Support several civilizations living peacefully alongside one another.
- Watch civilizations compete, trade, fight, fracture or reunite.
- Guide a society toward important technological milestones without directly controlling it.
- See isolated societies develop independently behind geographic barriers.
- Watch a civilization spread beyond its original homeland or eventually become multiplanetary.
- Allow a world to run for immense spans of time and discover what history leaves behind.

These are examples, not a fixed checklist or a promise that each requires a separate quest system. The player may pursue one, several, or none. The world should remain interesting when the player simply watches.

## 8. Scoring: living world versus world legacy

The existing population, prosperity of the poorest and happiness measures answer a present-tense question: **how are the inhabitants doing now?** They should not also be forced to represent the quality of the world's entire history.

The leading proposal is to distinguish:

- **Living world:** current wellbeing and conditions.
- **World legacy:** the depth, diversity and consequence of the history that has unfolded.

Potential legacy dimensions:

- **Longevity:** meaningful history across long spans, not simply an old clock.
- **Diversity:** distinct environments, societies and ways of life.
- **Complexity:** meaningful relationships, trade, migration, divergence and interaction.
- **Transformation:** consequential change over time.
- **Adaptation and resilience:** societies responding to pressures, disasters and changing conditions.
- **Legacy:** visible or documented traces that remain and influence later history.

These are candidate dimensions, not an approved formula. Avoid rewarding raw civilization counts, event spam, arbitrary conflict or collapse for its own sake. A peaceful world should be able to develop a rich legacy; a world shaped by conflict should also be able to develop a rich legacy if its events and consequences are meaningful.

A young, prosperous world may have high present wellbeing and a modest legacy. An ancient world whose societies have disappeared may have a rich legacy and low present wellbeing. These scores can diverge without contradiction.

Prototype the dimensions against deliberately different histories before deciding whether they should be separate measures, a composite, or a set of player-facing achievements.

## 9. Consequences and design guardrails

The existing geography pillar remains binding: the player shapes the stage, never the actors. New systems should preserve that identity.

- Interventions should have trade-offs beyond mana cost where the simulation supports them.
- Immediate benefit and delayed harm should both be possible and legible.
- People adapt through their own experience; the player does not directly teach, command or place their decisions.
- The world should preserve evidence of meaningful events.
- Historical effects should be causally grounded and inspectable.
- A system should create a reason to care, understand, decide or discover—not merely another number.
- A feature should contribute to a story the player can understand and retell.
- Do not make civilization survival the default definition of success.
- Do not make collapse, war or disaster the default way to accumulate legacy.
- Keep visual richness within the measured performance budget.

## 10. Roadmap implications

The roadmap should treat this direction as cross-cutting work after the active Sprint Six, not as an instruction to expand that sprint.

Recommended sequence for future planning:

1. Finish and evaluate the first repeatable society loop. Do not disrupt Sprint Six; use its playtest and report to understand whether the player has a reason to care about a society over time.
2. Build on geography-driven peoples and interaction. Sprint Seven's planned divergence, contact, chronicles, river intervention and myths are natural foundations for persistent memory.
3. Prototype one complete historical-memory chain. The flood example is a strong vertical slice because it links player intervention, physical consequence, collective memory, adaptation and visible architecture.
4. Define the minimum persistent-history model. Decide which events, place states and inherited adaptations must be retained to reproduce a meaningful history without storing every transient detail.
5. Prototype historical visual layers and asset families. Start with a few biomes and a small number of settlement states; measure rendering cost before broadening.
6. Prototype the three presentation lenses. Test whether they help players shift naturally between watching, acting and understanding the past.
7. Prototype legacy scoring against contrasting worlds, including long-lived societies, peaceful multi-civilization worlds, worlds with migration and mergers, and worlds where earlier civilizations disappear.
8. Add optional aspirations only after the sandbox loop is compelling. They should help players articulate what they want to see, not prescribe a single correct playthrough.

## 11. Questions that remain open

- What is the minimum history the simulation must retain for places to remember their past?
- Which events are important enough to change settlement patterns, architecture or land use?
- How do collective memories persist, fade, conflict or get reinterpreted across generations?
- How can the game represent cultural inheritance without placing culture or ideology directly?
- Which asset variants can be generated or combined cheaply while still making biomes and histories visibly distinct?
- What are the actual boundaries and shared tools of Observer, Strategist and Historical?
- How should historical inspection interact with save/load, time controls and the live simulation?
- Which dimensions of legacy feel meaningful to players, and how should they be measured?
- How can player-defined aspirations remain open-ended rather than becoming a rigid checklist?
- What happens when a civilization disappears but its descendants, neighbors or landscape preserve parts of its history?

## 12. What this review does not decide

- It does not change Sprint Six's scope, branch or active work.
- It does not prescribe a particular civilization model, memory data structure or asset pipeline.
- It does not finalize the three presentation modes.
- It does not finalize legacy metrics, weights or a composite score.
- It does not make every example aspiration a required feature.
- It does not reward extinction, war or collapse as goals in themselves.
- It does not remove the geography pillar or authorize direct control of inhabitants.

The intended result is a world whose history becomes visible, consequential and worth caring about—whether its civilizations endure for millennia or leave behind ruins for someone else to discover.
