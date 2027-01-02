# Plan: answering the December 27 playtest

> **Not an active plan.** It was written for the earlier game. The direction since January 1, 2027 is in [the vision](../vision.md) and the next work in [Simulation First](simulation-first.md). Kept as evidence.

**Source:** Connie and Skydive's December 27, 2026 playtest feedback in the planning session, findings 1–65. The detailed observations and reproduction context remain in that session; the findings are grouped below. This is a plan, not a claim that the symptoms have been reproduced or their causes established. Start each sprint from current `main`, inspect current behavior, and follow the [shared sprint direction](README.md#shared-direction-for-future-sprints).

## What to change

The player should be able to look at a place, understand what needs attention, choose an affordable intervention, and see what happened over time. The game already has previews, records and charts, but this playtest suggests that their connections and meaning are not clear enough. Keep the ambition, the stone-tool finale, visible village activity and the added depth of shaded lighting. Judge progress in play, not by the amount of information added.

The earlier [December 24 plan](december-24-playtest-plan.md) reports its work complete, with some changes awaiting Connie's judgement. This playtest is new evidence, including for camera, weather, readability and pacing that were previously addressed. Reproduce against current code before assuming either a regression or an unfinished fix.

## Order

| Order | Sprint | Player outcome | Depends on |
| --- | --- | --- | --- |
| 1 | A decision that can be trusted | Understand one place, preview a useful affordable action, and see what was actually applied | Baseline and reproduction |
| 2 | A story of change | Understand what happened over 30 years and what can and cannot be attributed to an action | Sprint 1's result and existing recorded evidence |
| 3 | A reliable journey | Reach and inspect a settlement without unstable controls, misleading labels or clipping | Camera reproduction; can start in parallel if a separate effort is available |
| 4 | A world that reads | Read terrain, weather and map layers at the scale being played | Controlled visual diagnosis; prioritize the worst reproduced artifacts |
| 5 | A better-paced beginning and passage of time | Reach play without unwanted interruptions and follow the story at a satisfying pace | Pacing trial informed by the first four sprints |

These are proposed slices, not deadlines. Reorder if a reproduced camera or rendering defect blocks the core loop. Small independent fixes can ship sooner when their cause and verification are clear. Do not hold a working slice for every item in its theme.

## Baseline and reproduction

- Preserve a copy of any available playtest save and its build, seed, settings and view; do not alter the original. The report describes fresh seed 1, Earth-like settings and a heavily edited world, not a clean baseline for all artifacts. If the save is unavailable, record that and recreate the sequence as closely as possible. Use F11 bundles and view lines for new observations.
- Reproduce Ollauto's moving controls, fish action and balance, Acumen prices, low-reserve rain recommendation, the report visit interruption and camera clipping (39–40, 45, 55, 65). Record input, displayed values, committed state and timing; test after save/load where relevant.
- For thin land, straight underwater features, faceting and hexagonal water, compare a fresh control with the edited sequence, at globe and close scales, with clouds and lighting settings recorded. Inspect underlying elevation, bathymetry and rendering layers before attributing the result to simulation or shaders (10–11, 14–16, 19, 21, 29). Include plate motion and the reported impact only as candidate conditions.
- Separate overlapping Rain and Clear skies in controlled runs and record forecasts, timing and measured outcomes. Treat the reported concurrent effects as a question, not proof of a faulty model (52, 54–55).
- Check undo after time, moon visibility and the worldbuilding-to-Chronicles lighting setting against both saved state and the rendered view (6, 13, 18). Record anything that cannot be reproduced.

## Sprint 1: A decision that can be trusted

**Status, December 27, 2026:** built and checked by machine; the owner and uncoached-player playtests are still to come. See the [report](a-decision-that-can-be-trusted.md).

**Goal:** at one settlement, a player can answer: what is happening, what can I do, what will it cost, when might it matter, and what actually happened?

- Use Ollauto's fish action as the first vertical slice. Give the place a short, plain-language current situation and recent change; show a relevant action, exact cost, available balance, affordability, expected effect and timing. Keep fuller detail available. This is a proposed presentation to test, not a commitment to a new UI layer.
- Keep controls in a stable position while details load or a flight completes. Freeze the submitted preview while applying; show the actual charged amount, remaining balance and resulting state together. Prevent duplicate or unintended submissions and preserve a clear result when the player returns or reloads as appropriate (39–40).
- Explain Acumen's entry price and individual choice prices; make unaffordable choices unmistakable before confirmation (45). Check that the same displayed cost is committed.
- Use Thothotur's low-reserve rain suggestion as a second case: recommend it only when its forecast supports it, or explain the limiting factor and offer a useful alternative when one exists. Do not invent a guaranteed solution or hide trade-offs (55). Clarify how weather forecasts and outcomes relate when evidence permits (52).
- Check the year-1 voice and the apparent food-reserve discrepancy against the underlying society, units and snapshot dates. Correct inaccurate content or label distinct measures; do not assume the numbers are the same (42).

**Done when:** in a fresh playthrough, a player can state the situation and cost before acting, click the intended stable control, and find the committed result and balance afterward. The fish case agrees with the underlying state through application and save/load; insufficient funds and repeated input are checked. The rain case gives a defensible next step or an honest explanation. An owner playtest checks whether the card helps rather than adds another dashboard.

## Sprint 2: A story of change

**Goal:** a 30-year report explains the interval as a sequence of events and makes its numbers meaningful without claiming unsupported causes.

- Build on the existing Record, Ledger and charts: add a dated, selectable timeline of important available milestones, including news such as the Veyari voyage when retained. Link an event to the relevant place or existing record (59).
- Separate the action's measured result and its measurement window from later observed population, food and other trends. Explain uncertainty and missing history, including when no counterfactual or local snapshot exists (40, 52, 60).
- Explain population and food ahead in ordinary language, including their units and what a stable reserve alongside growing population does and does not establish (42, 61).
- Offer a local before/after comparison using evidence the game actually retained. If historic visuals or values were not saved, show the available comparison and label the gap; do not reconstruct a past village as fact. Make Visit and return behavior explicit and test the camera handoff (58, 62).

**Done when:** a player can find at least one intermediate event, distinguish a judged action from later trends, explain the food/population example, and see a truthful before/after or an explicit evidence gap. Check new and older saves without fabricating history.

## Sprint 3: A reliable journey

**Goal:** destinations, camera movement and navigation match what the player sees and intends.

- Reproduce the interrupted report-to-Ollauto visit, including switching to Red slinkers mid-flight. Make transitions safe to interrupt and keep the camera above local terrain on varied slopes, without assuming the reported cause (65).
- Align “On the ground” and Look closer with the actual destination and available zoom; make G's destination and purpose clear and shorten or permit skipping an unnecessary long flight. Explain whether returning from a visit restores the prior view (44, 51, 58).
- Smooth Age-of-Life descent, roll, overshoot and changes of direction, while retaining the reveal (31). Confirm stable interaction during movement alongside Sprint 1 (39).

**Done when:** the reported sequence and varied settlement terrain have been exercised, including interrupted and repeated visits; the village remains framed above ground, labels match actual camera state, and the return behavior is clear. Review a continuous flight as well as stills.

## Sprint 4: A world that reads

**Goal:** preserve landform detail, distinguish visual signals and make the inhabited world legible at globe, regional and village scales.

- First isolate the thin ocean land, straight streaks and hexagonal patterns; fix the demonstrated sources, then compare the same edited and control worlds at both scales (10–11, 14–16, 19, 21, 29). Separately inspect mountain silhouettes, river headwaters and lake transitions (22, 48). Do not smooth away important terrain or change simulation behavior solely to mask a rendering symptom.
- Tune exposure, clouds, ocean highlights and impact presentation so the landscape retains detail; inspect cloud-toggle behavior and identify persistent haze, steam or ash (1, 17, 23, 28, 53). Restore appropriate Chronicles lighting if the worldbuilding override persists; compare shaded and unshaded village views and preserve the depth Connie preferred (18, 63).
- Make population, food, settlement, trade, wind and rain layers readable at their intended zooms: stable controls, useful legends and local values, clear zero versus no data, and scale-appropriate flow cues. Investigate the close-view flashing and dark horizon separately (41, 49–50, 54).
- Improve the hierarchy of villages, people, paths and actual activity; soften bright repetitive fields and vary repeated forms without implying activity that the simulation does not support (46–47, 64).

**Done when:** matched views cover the reported artifacts and lighting modes, show whether each issue was fixed or remains unresolved, and retain readable terrain and signals at each relevant zoom. Review motion for clouds, activity and layer transitions; run focused performance and flash checks where changes warrant them. Connie judges the visual result.

## Sprint 5: A better-paced beginning and passage of time

**Goal:** the player can follow the opening and choose a satisfying pace without losing the unfolding story.

- Remove the post-first-people wildlife intervention prompts, including Hill flock, Cold-country herd and Room for one more lineage, as requested. Check that the handoff reaches ordinary play and that removing prompts does not remove unrelated ecology (30).
- Tighten quiet crossings and waits; show progress or transition cues where useful. Make captions readable and align them with first visible changes. Add scale and intermediate stages where they clarify life, and qualify chronology or explain divergence where appropriate. Preserve the effective refuge and stone-tool sequence; call the milestone stone-tool makers if that is what it depicts (32–38).
- Trial a faster ordinary top speed around one month per second and/or an optional advance to the next result. The December 24 decision capped ordinary play at one week/s to protect the earned 30-year skip; this new feedback asks to reconsider that balance, not to eliminate the reward. Compare time to a two-year result, missed events, story visibility, pauses and acceleration incentives before choosing a final rule. Keep slow seasonal watching available (43, 57).

**Done when:** the player enters Chronicles without the unwanted prompts, can follow key life transitions and their captions, and can reach an ordinary follow-up without an unexplained wait. An owner playtest compares pace and the value of the earned skip; record the chosen rule and trade-offs.

## Worldbuilding feedback to include as the slices mature

These findings cut across the sprints and should not disappear behind the Chronicles slice:

- **Edits and consequences:** make terrain and water before/after, river bed versus forecast, plate velocity and weld neighbor inspectable; retain clear site markers and selection, clarify climate-stamp strength, Riches direction, and undo after elapsed time. Distinguish recalculation from final terrain (2–4, 7–9, 12–13, 24–25).
- **Events and climate:** show immediate impact and moon progress, readable consequences and a durable site; synchronize moon undo; explain the volcanic-age pulse and end only after isolating the behavior (5–6, 26–28).
- **Climate explanation:** summarize the biggest understandable drivers in plain language with detailed contributions available (20).

Assign each item to an appropriate pull request after its behavior is checked; report remaining work at each sprint's end. Avoid adding a separate comparison mechanism where the existing history or preview can serve.

## Playtest and handoff

After Sprint 1, ask a player unfamiliar with the design to make and follow one settlement decision without coaching. After Sprints 2–3, revisit the same report and interrupt a visit. After Sprint 4, compare the recorded views with Connie. After Sprint 5, replay a fresh opening and two-year follow-up. Record where the player hesitates and what they can explain, alongside test results and known gaps. These checkpoints inform the next order; they are not gates on unrelated fixes.
