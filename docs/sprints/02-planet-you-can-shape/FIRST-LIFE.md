# First life: the odds, shown live

A first slice of roadmap milestone 3, built after the sprint 2 review at the author's request. The question was: "What metrics and indicators are available to the player to help them determine what tweaks they need to apply to the planet to nudge it towards a higher likelihood of basic first life spawning?"

Before this, the answer was none. The player saw temperature, ice, rain and CO2, but nothing said which of them mattered for life, or whether a change had helped. Now the game measures the odds, shows them as a pace with the factors behind it, names what holds them back most, and marks the moment life appears.

## What the player sees

![The First life panel on the default planet at 1 million years per second](screen_life_panel.png)

The **First life** section leads the left panel:

- **Prebiotic chemistry**, a bar from 0 to 100%. It builds while time runs, at the pace below. At 100%, life appears.
- **Pace** against an Earth-like planet's (1.13 × on the default planet), with a trend arrow for the last two seconds ("▲ rising", "▼ falling"), so a change shows its effect at once. Below it is the time left: "At this pace, first cells in about 80 million years."
- **Five factors**, each a bar with its reason:

  | Factor | What it reads | What moves it |
  | --- | --- | --- |
  | Liquid water | share of the sea that stays liquid | orbit, or letting CO2 build up |
  | Mild seas | mean temperature of the liquid sea (best 15 to 32 °C) | orbit, CO2 |
  | Cradle coasts | km of low coast beside open, wet, mild sea | sculpting, the ocean level, where land sits |
  | Deep-sea vents | the planet's inner heat and its sea floor | planet size (set at New game) |
  | Steady climate | how much the global mean swung in the last 5 million years | not fiddling; letting it settle |

- **"Holding it back"**: the factor whose improvement would raise the pace most, and what to do about it. On the default planet that is cradle coasts. On a frozen planet it is ice, which comes first.
- **Cradle coasts in kilometres**, with the change an edit made ("212,488 km (+850)") for a few seconds after a stroke or a setting. On an Earth-sized planet, one island moves the pace very little, but the player still sees that it counted.
- **Run to first life:** top speed until life appears, then pause.

![The cradles overlay: coasts glow by how good a cradle their region is](screen_life_cradles.png)

**Overlay 7, Cradles**, dims the planet and lights its low coasts from purple (poor) through amber to pale green (the best cradles). The glow combines how much coast a region has with how warm, wet and open its sea is. It shows where sculpting helps: low islands and shallow bays in warm, rainy seas.

![The moment of first life on the default planet, 88.5 million years in](screen_first_life.png)

**The moment:** the game pauses, the view glides to the place, a breathing green ring marks it, and a banner says when and where. On the default planet that is 88.5 million years in, on a warm, low shore near 18°N 29°E. The ring stays, and the panel keeps the record. True colour stays green-free: single cells are far too small to see from orbit. A saved planet that already has life loads with the ring and no fanfare.

## How it works

The odds live in the C++ core (`sim/core/*/sim/life.h`) and in the save (version 3). The Godot side only displays them. Facts first:

- **Liquid water** is the one thing every origin-of-life hypothesis needs.
- **Two settings lead the field,** and the game keeps both, as two routes that add:
  - wet-dry pools on low coasts, which the player can sculpt (Darwin's warm little pond; Deamer and Damer; Pearce et al. 2017);
  - hydrothermal vents on the sea floor, set by the planet's size (Russell, Martin and Lane).
- **Temperature:** warmer water speeds the chemistry, but hot water breaks its long molecules apart.
- **Timing:** on Earth, life came within a few hundred million years of the first oceans.

The pace is steady × (water × warmth × coasts + 0.35 × vents), scaled so the Earth-like seeds average 1. Because the vents add, a water world or an iced-over planet is slow but never a dead end.

The two distortions are in the decision log, with their real values:

1. **Faster than Earth:** life comes in about 100 million years at pace 1, against a few hundred million on Earth. At the top speed that is a minute or two.
2. **No dice:** the chemistry builds deterministically, so tuning reads as a pace and not as luck.

"Steady climate" is a game rule, not a measured rate. Every number and its source is in the decision log in [`docs/technical-design.md`](../../technical-design.md).

## Design choices worth your eyes

- **Total coast, not the best few cradles.** Scoring only the planet's best 16 or 32 cradle regions would make one archipelago matter a lot. Measured, it saturated at 0.87 to 0.98 on every planet, even a water world, because generated terrain already has warm, dense coastal pockets. Total coast is the honest measure: more good shore, more chances. The cost is that sculpting is a weak lever on an Earth-sized planet with Earth-like coasts. It matters most on water worlds, dry worlds and cold planets, and the coast's kilometre readout keeps every edit visible.
- **A steady climate is rewarded.** Big orbit nudges halve the pace for a few million years. This makes the player commit to a planet rather than flail, and the hint says why.
- **The game pauses on first life.** It is the first milestone the player earns, so the game stops and shows it.
- **Life is permanent.** It cannot yet die out in a snowball or a hothouse. That belongs with what first cells lead to.

## Proof

- **Native tests** (`sim/tests/sim/life_test.cpp`):
  - coasts found only where land meets sea;
  - Earth-like odds, with coasts the weakest factor;
  - a low island adds coast and raises the pace;
  - a frozen planet falls to the vents' floor, with ice named first;
  - a nudge lowers the steady factor and settling restores it;
  - the chemistry builds at the stated pace, and life starts at the leading route's place;
  - saves keep the chemistry, a version 2 save loads with none, and a corrupt life state is refused.
- **Every preset combination can reach first life.** The habitability sweep now requires every one of the 3,072 combinations to settle at a pace of at least 0.25 (first life within 400 million years before the player shapes anything). All pass. The slowest is a small, tidally locked water world with a very long year, at 0.35 on the test grid; the test grid finds less coast than the play grid, so this is the cautious side.
- **Smoke test:** the life state, its five factors and the cradles in texture C.
- **Flow test**, through the real play scene:
  - the panel shows the pace and a hint, and overlay 7 works;
  - a planet saved at 99% runs to first life;
  - the game pauses, the banner and panel say when and where, and the globe marks the place;
  - reloading that planet shows its life without the banner.
- **Cost at level 8:** 0.3 ms a tick, 1.5 ms a terrain refresh, 0.2 ms a snapshot. A sculpting tick goes from about 31 to 33 ms, so simulated time runs a little slower while sculpting, as before.

## Questions for Connie

1. **The timescale:** 100 million years at Earth-like pace is about 90 seconds at the top speed. Faster or slower?
2. **Chance:** should a little luck come back, for example a threshold drawn from the seed, so that two identical planets differ?
3. **The lever:** is sculpting's weak effect on Earth-like planets right, or should cradle quality reward deliberate archipelagos more, at the cost of realism?
4. **The vents' floor:** should a frozen planet really be able to start life, slowly, at its vents?
5. **After first life:** what should the cells do next: spread, show up in the oceans' colour, or die out if the planet freezes?
