# Sprint 9: Peoples in motion

Implement Sprint 9 of **Societas**, a Windows-native god game in which the player shapes the physical world and societies respond on their own. This sprint turns Part 2 into a living map: the player can see where peoples live, watch them grow apart, and recognize one war as it unfolds. The map and its motion should replace much of the persistent text, not compete with it.

**Start after Sprint 8 lands on main.** Start a new branch from the merged main: `t3/sprint-9-peoples-in-motion`. Never implement on the design discussion branch or on main. Write the phased plan in `docs/sprints/09-peoples-in-motion-plan.md` and the handoff in `docs/sprints/09-peoples-in-motion/REPORT.md`. Open a PR for review; leave merge and release to Connie.

## Read and establish the baseline

1. Read `AGENTS.md`, the repository's current instructions, [technical design](../technical-design.md), and [architecture](../architecture.md).
2. Read the final Sprint 8 report, the [Sprint 7 report](07-peoples-apart/REPORT.md), the [December 5 direction review](../reviews/game-direction-review-2026-12-05.md), and the [design follow-up](../reviews/game-direction-follow-up.md). Reports and the current build win where they differ from earlier plans. The follow-up is context, not an instruction to implement everything in it.
3. Run the Windows build and capture one comparable Part 1 view and one Part 2 view. Identify persistent text, notices and panels on the Part 2 screen, existing route and settlement signals, and the live conflict behavior already supported. Measure the current close-up frame time and simulation tick on the same scenario you will use after edits. Record the commit, seed, zoom, viewport and time speed. Sprint 7 reported a 55 fps 1% low at its fastest close-up speed; treat that as prior evidence, not a measurement of your new baseline.
4. Plan and work through these four phases. End each phase with a playable checkpoint, focused checks and a short record of what changed. Preserve Sprint 8's trace and inspectable artifact; if it is broken at baseline, record it and fix only what blocks the Sprint 9 path.

## Phase 1: Give Part 2 its own interface

- Keep the right-hand planetary mini-map drawer in Part 1. Do not carry it into Part 2: the default Part 2 view is about societies, not worldbuilding layers. Verify entry into Part 2 and loading a Part 2 save produce the same layout, while Part 1 keeps its tools.
- Cut persistent on-screen text substantially. Replace repeated paragraphs and event pop-ups with meaningful icons, short labels, or on-map changes. Preserve only essential immediately visible information. Keep the existing chronicle and event record available when the player wants more.
- Use hover for quick explanations and click or keyboard focus for information a player needs to retain or cannot reach by hovering. Do not rely on color alone for essentials. Do not replace one wall of text with another one behind a new mandatory panel.
- Deliver a before-and-after at the same viewport and game state. Identify which persistent items were removed or moved on demand, and demonstrate that the player's essential controls and alerts remain discoverable.

## Phase 2: Draw readable borders and visible activity

- Show the land each people actually uses at regional zoom. Keep settlement halos where they identify individual settlements. Derive outlines from existing settlement and land-use evidence; don't grant ownership to every empty cell or turn the outline into a new claim system. Make mixed areas visibly mixed and leave unclaimed land unclaimed. Maintain legibility when adjacent peoples share similar colors.
- Put small moving dots on active trade routes. **The dots represent aggregate activity, not individual people.** Use actual route and volume data: show more movement on busy routes, less when traffic thins, and none when a route closes. Show a detour only when the simulation actually uses one. Do not track individual journeys, add resident agents, or imply that one dot equals a person or a shipment.
- Cap and batch the markers, limit detail by zoom, and honor existing time controls. Use concise inspection for details rather than persistent copy. Preserve a readable non-motion cue for route status when the game is paused or motion is reduced.
- Deliver a scenario where a player can distinguish settled, mixed and unclaimed land at a glance, and where a busy and a quiet route read differently without text.

## Phase 3: Make a split understandable

- Inspect and rework Sprint 7's split logic where needed. Distance and terrain can affect contact; neither should define a people on its own. Require sustained loss of meaningful contact and divergence in an observable local practice. Reuse existing routes, livelihoods and remembered adaptations where they suffice. Trade can be evidence of contact, but identical livelihoods or a single season with no trade must not decide cultural identity.
- Compare two deterministic cases: a long, well-connected river corridor remains one people; a shorter mountain crossing loses contact and the separated settlements develop different habits before splitting. Include a brief interruption counterexample. Make the reason readable in the map and observable behavior; use the chronicle to confirm it.
- Avoid arbitrary splits based on one distance cutoff or random labels. Record the thresholds and rationale, and test save/load if new persistent state is needed. Reunification is a later design question, not part of this phase.

## Phase 4: Make one war worth watching

- Distinguish a raid, which is an incident, from war, which is a continuing relationship that the player can recognize **as soon as it begins**. Do not retroactively label a pile of raids a war. Use a short onset notice, then show the ongoing state, participants and changing stakes through the map. No wall of recurring alerts.
- Implement one coherent conflict that follows from simulated conditions, such as two peoples contesting a valuable river crossing. Use borders and route activity to show consequences such as trade drying up, taking a real detour, or resuming. The point is not a guaranteed winner: make the outcome follow from conditions and choices, with a plausible alternative under a different world state or indirect intervention. Include a comparison where raids do not become war.
- Let the player watch or alter physical conditions; never give them military orders or let them pick the victor. Do not add tactical combat, a full diplomacy system, a broad war taxonomy, or a war score. Leave homeland return, reunification, disease, population redesign and general historical interfaces for later.
- End with one integrated seeded Part 2 run that shows boundaries, a legible split, and a war unfolding live. A prepared start or checkpoint is fine for the walkthrough; outcomes must still come from the simulation rather than a scripted reveal.

## Verification and handoff

- Keep authoritative rules in pure C++17 under `sim/core`, bindings thin, and Godot rendering driven by simulation snapshots. Preserve determinism for the same seed and recorded commands. Keep tool saves separate from player saves; if a save format changes, bump it and refuse unsupported older saves clearly rather than building a migration.
- Run the repository's applicable Windows build, native tests, smoke test and benchmark from a clean checkout. Verify the Part 1-to-Part 2 transition and independent save/reopen. Cover route on/off or true detour, the two split cases and transient interruption, raid versus war onset and resolution, and Sprint 8 artifact regression. Review the complete diff for misleading visuals, state duplication, tests that pass without the actual behavior, and performance regressions.
- Compare 1% low fps at 2560 × 1440 and simulation tick time to the baseline and the project targets (60 fps and 30 Hz within 33 ms). Use representative late-game map density, close-up and regional views, and fast time. If the baseline already misses target, don't worsen it; reduce presentation overhead and state any remaining shortfall with measurements.
- Capture the same story in motion, not just screenshots: a route changing, the split becoming understandable and the war visibly entering and leaving its active state. If a player unfamiliar with the design is available, give them the starting save or seed without coaching and ask: “Who lives where? Why did they split? How did you know a war had started, and what made you want to keep watching?” Record their observations separately from your interpretation. If nobody played, say so; don't present a script or screenshot as human testing.
- Report the exact commit, seed, steps, evidence for each phase, measured performance, outstanding decisions and a brief **For Connie to try** walkthrough. Call out verification gaps. Update only docs made inaccurate by the delivered behavior.

**Definition of done:** A player can read the Part 2 map without opening a panel or reading a paragraph to learn who lives where or whether war is underway. They can see trade change, explain why one people became two, and follow one live conflict driven by the simulation. On-demand details explain why. The planet still has its Part 1 tools, and the game still builds, tests and launches on Windows.
