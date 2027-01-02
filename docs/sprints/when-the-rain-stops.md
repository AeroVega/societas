# When the rain stops

> **Not an active plan.** It was written for the earlier game. The direction since January 1, 2027 is in [the vision](../vision.md) and the next work in [Simulation First](simulation-first.md). Kept as evidence.

Proposed future sprint. The [December 27 playtest plan](december-27-playtest-plan.md) remains the current priority. Follow the [shared sprint direction](README.md#shared-direction-for-future-sprints).

The [original fun audit and expanded playtest direction](../reviews/fun-audit-2026-12-28.md) preserve the evidence behind this work and the goal of a continuous early Chronicles slice.

## The decision

For years you have brought rain to a dry valley. More families live there now. Their stores look healthy, but the next ordinary harvest may fall short. Downwind, another community has already lost food. Do you renew the rain, turn the wind or let the valley adjust?

The player should be able to predict who is exposed before choosing, then recognize what happened to those people a generation later.

## First sprint — prosperity and dependence

Start with one valley and one downwind neighbor. Use existing assets and systems. First establish how far the current simulation already takes this story.

- Follow the food from repeated rain into stores, births, deaths and movement. Check whether a sustained surplus lets more people live in the valley than ordinary production can feed. If growth stalls, identify which existing rule explains it before tuning anything.
- Use the weather calculation in `credit_events()` and the signed changes in `WeatherTrace` to distinguish added production from ordinary yields. Compare ordinary production with current mouths to feed. Account for reserves and trade before predicting a shortage. A seasonal production estimate alone cannot tell us how many people would have settled there without help.
- Let the existing food outlook, warnings and village speech reveal the risk while the player still has time to act. Show which neighbor bears a cost when the wind moves water away. A different wind direction may spare them.
- When the rain ends, let stores, trade, migration and local responses determine the outcome. A valley that has found another way to feed itself should thrive. Avoid a scripted collapse, a new dependency meter or a penalty for casting often.

Keep the immediate weather verdict separate from the long-term question. A cast can genuinely help this harvest and still create a harder choice years later.

## How to judge the sprint

Save before the first cast. Keep one hands-off history and grow another with repeated rain. Save the supported valley again just before renewal. From that second save, compare renewing, turning the wind and stopping. Follow the same communities through the next harvest, several lean seasons and a generation.

Record population, production with and without weather, reserves, food traded, rations and where departing families go. Check the downwind community in every run. Include a place where withdrawal is harmless. Reload at the decision and confirm that the same choices reproduce the same outcomes.

Give the decision save to someone who has not read this plan. Ask them to choose what to do and explain why. The sprint succeeds when they can identify who depends on the rain, name a cost of continuing it and point to a consequence of their choice in the world. If every branch looks alike, record where the causal chain broke.

## Follow-up work, in order

1. **Local memory.** Let repeated rescues become stories of unusually wet years. Let repeated floods influence where survivors settle. Trace grievances to real losses and contact between communities. Use chronicles, myths and practices to pass experience on. Inhabitants explain the world in their own terms and remain unaware of the player.
2. **Responsive time.** Follow an intervention from immediate contact through first food changes, harvest, migration and generational memory. Use existing time controls to pass quiet stretches and draw attention back when the player can still change an outcome. Respect pause and the player's chosen pace.
3. **Physical feedback.** Extend the paused Rain experiment to other powers. Try ground lifting and water retreating when land rises, water entering a lowered basin, a pulse following a redirected river, light breaking through cleared clouds and a brief stir at the birthplace of a Great Person. Test with the interface hidden and reduced motion enabled. Within one second the player should be able to tell where the action landed. Reserve signs of later success for consequences the simulation has actually produced.
