# The baseline: what Societas histories look like today

The [research station's](../research-station.md) first campaign, `baseline-1`, run on Tachi on December 30, 2026. It measured 30 worlds under the Phase 8 rules, with nothing changed and nobody playing. It awaits Connie's reading: they decide what a better history is, and this page only supplies evidence.

**The full report** is a page on Laconia, `%LOCALAPPDATA%\societas\research-queue\campaigns\baseline-1\report\report.html`, with charts, a map of every world, the whole scorecard, the parameters and the proposed experiments. The numbers below come from it.

## The answer

Farming and village life begin in year 2 in the typical world, and then people stay put. By year 500 the median world has lived in 13 of the 500 regions within reach (2.8%). The history Connie described, with wide habitation first and farming long after, happens in none of the 30 worlds.

## What was run

| Set | Worlds | Cells | Outcome | Measured to year |
| --- | --- | --- | --- | --- |
| Full resolution, the game's own planet | 30 | 28 km | 30 censored | 600 to 1,000, median 750 |
| Coarse screen | 30 | 112 km | 28 censored, 2 completed | 800 to 1,800, median 1,175 |
| Middle resolution | 6 | 56 km | 6 censored | 900 to 1,200 |
| Two full-resolution worlds again | 2 | 28 km | 2 censored | 700 and 650, identical to the first run |

- Seeds: 1, 3, 7, 9, 13 and 22, which Phase 8 used, and 101 to 124, named before the campaign.
- Every job asked for 1,800 years and had 110 of its 120 seconds. **Censored** means that the time ran out: everything up to a year is measured, and nothing is known about later. No job failed, and no slow world was left out. Crowded worlds are cut short first, so late figures lean towards the emptier ones.
- All 68 results and their checksums were checked again from disk before the report was written. The hottest reading was 61 °C, and the most memory was 934 MB of 1 GiB.
- A coarser grid is a different world for the same seed, so no figure pools two sets.

| Identity | Value |
| --- | --- |
| Campaign manifest | `sha256:3b64c3f5c8ff75dc475078f8bd1d6ff758d16c8c872bf63b9b8415fa4b60bcac` |
| Rules | `8ef1f565514090423eff8b52af7f9842068e7e8b` (Phase 8) |
| Runner | `bca3ba882a08a273b046914708f9dc98583520e6`, which adds measurements and leaves `sim/core` alone; `sha256:3f090f1a2791fba852bb861152f992151cd1506bfc6c7c699badc0ec1f4ecaa2` |
| Built by | [CI run 52888819850](https://github.com/AeroVega/societas/actions/runs/52888819850) |

**Measuring does not change a history.** A pilot of 12 jobs came first. On Tachi, world 1 gave the same state hash with the measuring build as with the plain Phase 8 build at years 50 and 200 (coarse) and 200 (middle). At full resolution the same was checked on Laconia at years 50, 200 and 500.

## Scorecard, in short

**Every range is proposed. Connie has approved none.** They were drafted from their design direction and fixed in the manifest before the runs. The page has all 25, with quartiles and uncertainty. Full resolution unless it says otherwise.

| Outcome | Proposed | Median world | Range |
| --- | --- | --- | --- |
| Reachable regions ever lived in, year 200 | 15 to 60% | 0.7% | 0.1 to 60% |
| The same, year 500 | 50 to 95% | 2.8% | 0.3 to 100% |
| The same, in the year half of all people farm | 50% or more | 0.4% | 0 to 33% |
| Year half of all people farm | 400 to 2,000 | 2 | 2 to 4 |
| People in bands and camps, year 200 | 30 to 90% | 7.1% | 0 to 22% |
| People in settled places without farming, year 500 | 10 to 40% | 0.1% | 0 to 1.2% |
| Living peoples, year 500 | 3 to 15 | 1 | 1 to 4 |
| Practices ever used, year 500 | 8 to 22 of 51 | 21 | 15 to 29 |
| Worlds with a town by year 500 | 10 to 60% | 100% | |
| Settled places using copper, year 1,000 (coarse) | 2 to 30% | 0% | 0 to 0.2% |
| Worlds with workshops by year 1,000 (coarse) | 20% or less | 100% | |
| Worlds with steam by year 1,000 (coarse) | 5% or less | 0% | |

## Bottlenecks, ranked

Ranked by how early each binds and how much waits on it. The order is a judgement; the numbers are measured.

1. **Farming begins almost at once** (nothing in the rules slows it). A village that has come through one lean season sows as soon as its fields would feed 1.45 times its people.
2. **A village waits about 150 years before anyone leaves** (works, but late). Only crowded villages send people out, and fields make room for some 50 times the first people. At year 500, 12% of settled places are crowded.
3. **Crowded villages rarely find land beside them** (works, but often blocked). 88% of the crowded places had looked and found none, with most of the reachable land empty. A party looks 3 cells out; at most 2 pioneer parties a year leave in the whole world.
4. **Bands move but never divide** (absent). Only settled groups can found others.
5. **Narrow water waits for ocean sailing** (works, but late). 15 worlds settled across a strait, none before year 320, and none before learning to sail the open sea.
6. **One people stays one people** (works, but late). A second appears by year 637 in half the worlds.
7. **Metal lies where nobody lives** (works, but rare). The median settled place is 1,619 km from copper and 562 km from iron. World 13 used copper in two or three places around year 500 and had stopped by 600, and world 3 used it in five at year 750. No sample at full resolution shows iron in use.
8. **Cloth workshops come early and nearly everywhere** (works, and common): 29 of 30 worlds. No world has steam, rail or steamers.

**No parameters were changed.** The page lists the numbers behind these rules, with their values, units and source lines.

## Longer histories

One planning run on Laconia, outside the campaign, took world 1 to year 1,800 at full resolution in 744 seconds of processor time and 1,435 MB. Tachi needs about 2.6 times the processor time, so about 33 minutes, and memory passes its 1 GiB limit at about year 1,300.

Checkpoints within today's limits would therefore reach about year 1,300 and no further. They would also need proof that a resumed world ends exactly like an unbroken one.

**Proposed, for Connie's approval:** commission longer jobs with the same threads, quota, sensors, thermal stop and guard, and 2 GiB of memory. Go through 5, 10, 20 and 40 minutes, and stop at the first length at which temperature or fans do not level off. Then run the six Phase 8 seeds to year 1,800, which is about 3.5 hours. No limit was raised for this campaign.

## Limits

- Full-resolution evidence ends between years 600 and 1,000. Later figures come from coarse worlds and may not hold at full resolution. The Phase 8 findings from six worlds at year 1,800 are older evidence and are not pooled here.
- Thirty worlds show what nearly always or never happens. None of 30 still allows about 1 world in 9.
- Nobody plays in these worlds.
- The 50 times and 150 years in the second bottleneck come from the rules and one world's log, not from every world.
- Parts of worlds 1 and 22 were known before the proposed ranges were drafted.
- After the runs, one measurement's description was corrected (`exploration.founded.by_bands`). Its number is unchanged; the manifest keeps the first wording.

## Evidence

Everything is on Laconia in `%LOCALAPPDATA%\societas\research-queue`: the manifest, log and report in `campaigns\baseline-1`, the pilot in `campaigns\pilot-dec30`, each job's attempts in `jobs`, and both runner builds in `builds`. **This is the only full copy.** Nothing backs it up, and no backup place has been approved. Tachi still holds its own copy of each result.

To check the evidence and write the page again:

```
py -3.12 tools/research/campaign.py verify baseline-1
py -3.12 tools/research/report.py baseline-1 --findings tools/research/campaigns/baseline-1.findings.json
```

The [plan](../../tools/research/campaigns/baseline-1.json) and the [findings](../../tools/research/campaigns/baseline-1.findings.json) are in the repository. The findings name their figures, and the script fills them in from the results.

## Questions for Connie

1. When should half the world be farming, and how much of a continent should be lived in before that?
2. Which proposed ranges do they approve, change or drop?
3. Should slow farming, dividing bands and short crossings get new rules, or should existing numbers be tried first? The page proposes seven experiments. They compare the same seeds world by world and keep other seeds back for a last check.
4. Are early cloth workshops the kind of industry that should be rare?
5. Do they approve the longer jobs, with 2 GiB?
6. Where should the evidence be backed up?
