# Tachi research station

A private system that runs reproducible Societas experiments away from the desk and brings the measurements back. **Laconia** (the Windows development machine) keeps the queue, the manifests and the results. **Tachi** (an Ubuntu x86-64 laptop, reached with `ssh tachi`) is disposable compute. Each queue has one worker and one job in flight. Phases 5 and 6 run one queue per machine.

**State since Phase 7 (December 31, 2026).** Connie's rules for all research on civilizations:

- **Level 8 only,** the game's own planet, on Laconia. Level 6 screens no longer choose candidates: they exaggerated how far people spread and hid what it cost them. Earlier Level 6 results stay as a record of what was tried.
- **Tachi is out of this work.** Its tools stay as they are for other use, and what runs on it is its own business. Nothing below that names Tachi is part of the current way of working.
- **Seeds 2001 to 2012 are held back** for a final confirmation that Connie approves by name.

Tachi was commissioned on December 30, 2026 ([record](#commissioning-record)), and ran [the baseline](sprints/research-baseline.md), [the farming and migration screen](sprints/farming-migration-screening.md) and parts of Phases 5 and 6.

## Parts

| Part | Where | What it does |
| --- | --- | --- |
| Research runner | `sim/research/main.cpp` (`scons research` writes `build/societas_research`) | Runs one experiment on `sim/core`, the same code the game uses. No Godot, display or GPU. Linked statically. |
| Protocol | `tools/research/protocol.py` | The manifest and result formats and their validation, used by both ends. |
| Coordinator | `tools/research/research.py` | The queue on Laconia. |
| Worker | `tools/research/worker.py` | Checks a work unit, runs the runner under limits and keeps the result until it is fetched. |
| Campaigns | `tools/research/campaign.py` | One question, one manifest, many work units through the same queue; kept worker builds; exports. |
| Measurements | `sim/research/instruments.cpp`, `tools/research/measures.py` | What a history is measured by, and what each figure means. |
| Report | `tools/research/report.py` | One HTML page from a campaign's checked results. |
| Guard | `tools/research/guard.py` | The thermal stop and the exclusion with Folding@home. |

The Python uses the standard library only. There is no service, port or firewall rule: the coordinator runs `ssh tachi "python3 tachi-research/worker.py --home tachi-research run"`, writes the request to its input and reads JSON lines back. Nothing from a manifest reaches a command line on the way.

## Building on Linux

On Ubuntu x86-64 the core, its tests and the runner need `g++` (C++17), Python 3 with SCons, Git and Git LFS:

```bash
sudo apt install g++ git git-lfs python3 scons        # not needed on a machine that only runs the CI-built worker
git submodule update --init                           # SConstruct reads godot-cpp's build settings
git lfs pull                                          # worn_land.bin, templates and save fixtures
scons tests research platform=linux -j"$(nproc)"
pwsh tools/native-tests.ps1 -Exe build/sim_tests      # or build/sim_tests alone, which is several times slower
```

Leave out the tests in [linux-skipped-tests.txt](../tools/linux-skipped-tests.txt), as CI does ([why](#measured-differences)).

The CI job **Linux core and research runner** does this on every pull request that changes code, runs the research tests and one work unit, and uploads the worker bundle (`tachi-worker`). **Research station (Windows)** runs the same tests and work unit from the same commit, and **Windows and Linux measurements agree** compares the two results. Neither compares with a stored result, so a deliberate change to the game's balance moves both and fails nothing.

## Commands

On Laconia, from the repository root (`py -3.12 tools/research/research.py <command>`):

| Command | Does |
| --- | --- |
| `new --id <id> --seed 1 --years 200` | Prints a manifest naming this checkout's commit. Also `--grid-level`, `--sample-every`, `--max-runtime`, `--max-memory`, `--threads`, `--commit`. |
| `submit <manifest.json>` | Queues it. |
| `run --worker local` | Runs the next job on this machine, with no thermal guard. `--runner` names another build of the runner. |
| `run --worker ssh` | Runs the next job on Tachi. `--build` names a kept build; without it, the worker's top one runs. |
| `status`, `show <id>` | The queue; one job's manifest, state and result. |
| `retry <id>` | Queues a failed, interrupted or rejected job again, as a new attempt. |

The queue is in `%LOCALAPPDATA%\societas\research-queue` (`--queue` or `SOCIETAS_RESEARCH_QUEUE` to change it), outside the repository. Each job is a folder holding `manifest.json`, `state.json`, every attempt's `result-<n>.json` and, once completed, `result.json`. Back it up if the results matter.

A campaign has its own commands (`py -3.12 tools/research/campaign.py <command>`), over the same queue:

| Command | Does |
| --- | --- |
| `keep-build <tachi-worker.tar.gz> <commit> --source "<CI run>"` | Files a CI-built worker bundle under its commit, with the hash of every file. A kept build is never overwritten. |
| `keep-local <commit>` | The same for this machine's own build of the runner, in `builds/<commit>.<platform>`, once the runner says it is built from that commit with nothing uncommitted. |
| `deploy <commit>` | Copies a kept build to `tachi-research/builds/<commit>/`, compares every hash there and asks the runner who it is. |
| `declare <plan.json>` | Writes the campaign's manifest. It cannot be changed afterwards: a changed plan is a new campaign. |
| `run <id> --worker ssh` | Runs what is left of it. Run it again to go on where it stopped. |
| `status <id>`, `verify <id>` | Each unit's state; every manifest, result and checksum checked again from disk. |
| `seal <id>` | Once every unit is settled, writes `seal.json`: each result's outcome, checksum, state hash and effective rules. Never written over; `verify` holds the results to it. |
| `export <id>` | `units.csv`, `samples.csv`, `milestones.csv`, `practices.csv`, `regions.csv`, `figures.csv` (what each figure is) and `results.json`. |

`py -3.12 tools/research/report.py <id> --findings <findings.json>` writes the page and the exports beside it.

To run one experiment without the queue, for debugging:

```
scons research platform=windows use_mingw=yes
build/societas_research --seed 1 --years 200
```

## The work unit (protocol version 1)

[Example manifest](../tools/research/examples/manifest.json) and [its real result](../tools/research/examples/result.json) (Windows, 200 years, about 3 s: 300 people in three bands became 28,221 in three villages).

Every object takes exactly these keys. Anything unknown is refused, as are duplicate keys and `NaN`. A work unit cannot carry a command, a path or a program.

| Manifest field | Accepts |
| --- | --- |
| `protocol_version` | `1` |
| `work_unit_id` | 3 to 64 of `a-z 0-9 _ -`. One ID names one manifest for ever, in the queue and on the worker. |
| `build.commit` | The full 40-character commit the runner must be built from, with no uncommitted source. |
| `experiment` | `settlement_growth` |
| `seed` | 0 to 2^53 − 1 |
| `config.grid_level` | 5, 6 or 7 (the climate grid is two levels coarser) |
| `horizon_years`, `sample_every_years` | 1 to 2,000; at most 200 samples after year 0 |
| `metrics` | Any of `population`, `settlements`, `technology` |
| `limits` | `max_runtime_s` 1–3,600, `max_memory_mb` 64–4,096, `threads` 1–2 |

A result repeats the ID, experiment, seed, config and horizon, and adds:

- `sample_every_years` and `requested_metrics`, so that a result can be checked without its manifest;
- `attempt`, and `manifest_sha256` over the manifest's canonical JSON;
- `build`: commit, dirty flag, platform, compiler and the runner file's SHA-256;
- `outcome`: `completed`, `failed`, `interrupted` or `rejected`, with a `reason` unless completed;
- `progress_years`, `duration_s`, `resources` (peak memory, CPU seconds, threads, hottest sensor reading) and `worker` (host, whether guarded);
- `metrics`, only when completed: one sample for each scheduled year and no other (year 0, every multiple of `sample_every_years` below the horizon, and the horizon), plus `state_hash`, a digest of the whole simulation state;
- `checksum`, SHA-256 over everything else.

No files or saves are transferred in version 1, so the checksum covers the result itself. The data file the simulation reads (`worn_land.bin`) must match the one the runner was built with, or it exits.

### The first experiment

`settlement_growth` makes an Earth-like seeded world, commits it (the age of life runs and the first people appear), then lets time run at the top speed with no player and no stops. `year` counts the planet's years since the people appeared.

- `population.total`: people in living groups.
- `settlements`: `villages`, `bands` (not yet settled), `peoples`, and `largest`, the biggest group. A "village" is a district and can hold thousands.
- `technology`: `practices` (how many practices anyone knows or uses) and, for each, the number of groups that `known` and `used` it.

## Protocol version 2 and campaigns

Version 1 still works and is unchanged. A version 2 work unit runs `civilization_baseline`: the same world and clock, measured far more widely. It differs in these ways:

- `config.grid_level` goes to 8, the game's own planet (cells about 28 km across). 7 is 56 km, 6 is 112 km. **A coarser grid is a different world for the same seed, not a cheaper copy of it.** Never pool them.
- `campaign` names the campaign and the SHA-256 of its manifest, so a result cannot be moved to another question.
- `limits` adds `stop_after_s` and `stop_at_memory_mb`, below the hard limits. A run that uses them up ends at its last sample with the outcome `censored`: every figure up to that year, and no word about later. A censored run's samples are the start of the longer run, to the last bit.
- Every sample has its own `state_hashes` entry. `history` holds the milestones, the practices and the map of regions. `resources.timeline` holds the cost by year.

A **campaign** is a plan (`tools/research/campaigns/*.json`) that `declare` turns into a manifest in the queue's `campaigns/<id>/`. The manifest pins the question, the owner's design direction, the rules commit, the build and the hash of each of its files, the world settings, limits, seeds, arms, the definition of every figure, the proposed targets, the earlier evidence and the stop rules. `declare` refuses a build whose simulation (`sim/core`, `extern`, `tools/webgen.py`, the land data) differs from the rules commit's. The work units follow from the manifest, always the same and in the same order.

`run` goes on past a unit that completed, was censored, or failed at its own time or memory limit: those are findings, and all are reported. **Anything else stops the campaign**: a thermal stop, a refusal, a lost worker, a crash, a result that does not check out, another runner file. It never retries and never clears a latch. `log.jsonl` beside the manifest keeps what happened when.

## Protocol version 3 and screening campaigns

A version 3 work unit runs `farming_migration_screen`: a version 2 run with two of the game's numbers changed for that run alone, and more measured. It adds:

- `overrides`, with exactly these two keys. Anything else is refused by the protocol and again by the runner:

| Override | The game's value | Allowed | What it is in the code |
| --- | --- | --- | --- |
| `sow_people` | 1.45 | 1.45 to 12 | The sowing rule in `survival.cpp`: a village sows only if its fields would feed this many times its people (and it passes the rule's other tests). |
| `split_crowding` | 1.0 | 0.1 to 1.0 | `people::kSplitCrowding` in the three places that send settlers out: an ordinary split, a pioneer party and a boat. **Not** the fourth place that reads the constant, field take-up in `yearly_settlements`, which is not migration and stays at 1.0. |

- The values live in the world (`SocietyWorld::set_research_rules`), start at the game's own for every new or loaded world, are never saved or hashed, and nothing in the game or its bindings sets them. The runner reports the rules it read back from the world, and a result whose rules differ from the manifest's is refused.
- The metric `expansion`, and a `screening` block: the years a tenth and nine tenths of people farm, how far above the sowing bar each first sowing was, and the year each region of the history came within reach.

**Reach, three ways.** `exploration` keeps the baseline's *static* reach: from the first people's landmass, over straits of at most 100 km. `expansion` adds, and never changes a movement rule:

- *fixed*: that same static reach, with who lives there now and who ever has;
- *current*: the frontier with present groups as footholds. Every landmass with anyone living on it now, a band or a camp included, opens itself and every landmass that chains of straits join to it, besides the fixed reach;
- *historical*: the same for every landmass anyone has ever lived on: habitation, not settlement;
- *inhabited* (where people are) and *global* (all habitable land, however it is reached).

At 112 km cells a strait of 100 km or less only partly resolves: two shores show as apart only if whole cells of sea lie between them.

`screening.py` (`choose`, `plan`, `report`) judges each arm against its own control by the screen's declared rules, writes the next stages' plans from them and builds the report.

**Which campaign is which stage.** A campaign fills stage A, B or C only as the screen's own rules declare that stage: its manifest must be the plan those rules produce for it (question, arms and their overrides, grid level, seed panel, horizon, sample schedule, limits and predeclared text), run on the platform that stage names, built from the screen's simulation rules, and sealed. Each campaign may fill one stage, and stage C follows A and B. The argument a campaign is given says nothing about its stage.

**Selection versions.** The screen's `predeclared` may say `"selection": {"version": n}`; none means version 1.

- *Version 1* is the screen-1 rules as judged. Arms are one configuration when their state hashes repeat on every seed.
- *Version 2*, for campaigns declared later, reads measured outcomes. Arms are one configuration when every outcome repeats on every matched seed (a share to 0.05 points, anything else exactly), even if their state hashes differ. Duplicates are reported beside the arm they repeat, and none is dropped from the table. A collapse (an arm ending below a quarter of its control's people on any seed) fails a stage whatever the share of guardrails passed; version 1 let the share waive it.

A **screening campaign** is a plan with `predeclared` (factors, measures, guardrails and the rules for choosing what to look at again, written before any result) and `control_reference`. It must hold the unchanged control for every seed, and runs seed by seed with the control first. Seeds 2001 to 2012 are refused in any campaign. [The first one](sprints/farming-migration-screening.md) studied farming and migration.

## Protocol version 4: established footholds

A version 4 work unit is a version 3 unit that also lists the metric `established`. It adds a section of its own to each sample, measured beside the frontier and with the same land counted:

- *established now*: landmasses with a settled place (a village, not a band or a camp) on them now, the frontier they open, the habitable land in it, and how much of it anyone lives on;
- *established ever*: landmasses a settled place has ever stood on, and the frontier and regions they have opened.

A band that walks over the water and moves on is present and has lived there, so it is in `current` and `historical`; it opens none of the land beyond. A daughter village across the water is established, and opens it. Protocol 3's figures, and any protocol 3 result, are unchanged: a version 3 result that carries `established` is refused. Phase 5 retains these figures under protocol 5.

[`measures.py`](../tools/research/measures.py) defines all of them in one table: path, unit, meaning. The worker refuses a sample that lacks one or has another. The exports and the manifest carry the same table. What they rest on:

- **They only read.** The same seed gives the same state hash with and without them; a native test and the campaign's own checks hold that. Measuring takes about 1% of a full-resolution run.
- **Reachable land** is worked out from the land alone, before anyone moves: the widest water that must be crossed on the way from the first people's landmass, going by any land people can live on. *Home* needs none, *strait* at most 100 km, *near shore* 320 km (the engine's own limit for land that shows its signs), *ocean* more. A region (about 220 km) counts if a quarter of it can feed 0.04 people a km².
- **Bands, camps and villages** are the engine's own three states, crossed with its three ways of getting food. A seasonal round is not a state in the engine; returns to a cache and camp moves are counted instead, from the Record.
- **Known, used and adopted** are kept apart: first known, first used at a quarter of full use, used by a tenth and by half of the settled places.
- **A broken chain** is charged to its first broken link, for each settled place: no bed in reach and no trading partner who digs; a partner digs and nothing comes; too deep; not found; worked out; not dug; less than a smith needs; nobody knows the craft; known, and the engine's own reason for not using it.
- **Null is not 0.** Null means that the simulation has no such state or there is nothing to take the figure over.

Not measured, because the engine does not hold it: ordinary deaths apart from births, ages, households, why a craft was forgotten, trade by distance.

## Protocol version 5

[Gradual agriculture](sprints/gradual-agriculture.md) adds annual local food and worker
assignments, adoption milestones and land at majority. Only the four declared plot rates
are accepted. Older protocols keep their original metrics and overrides. The new plans
use selection 2 and name protocol 5 in the predeclaration. The report checks both
queues against their exact designs, worker identities, kept files and seals.

## Protocol version 6

[Before the Village](sprints/before-the-village.md) adds two switches, `rounds` and `fission`, each 0 or 1 with the
game's own bars and no plots, the metric `mobility` (how people move, settle and part, from the ledger in
`sim/mobility.h`) and a `journeys` section with every founding and each region's stays. The ledger only reads: the
state hashes are the same with and without it. [`before_village.py`](../tools/research/before_village.py) declares,
runs, checks and judges its panels.

## Protocol version 7

[The Dawn of Peoples](sprints/dawn-of-peoples.md) adds the experimental model of early peoples. Level 8 only; a manifest
for another level is refused.

- `overrides.dawn`: `none`, `ground`, `ground+branch`, `ground+gradual`, `all` (Phase 7's model) or `refined` (the same
  with its ecology put right). Every other override must be at the
  game's own value. The runner's flag is `--dawn`.
- The metric `early` (`sim/research/early.cpp`): communities by size, home and living, the year's real food and work,
  and, in an experimental world, the model's own counts of events, reasons, person-years, births, deaths and food.
- Two tables beside the samples, as strings of rows to keep a result small: `places`, every community at every sample
  (past 2,000, one row a region), and `dawn.events`, the history with what weighed for and against each founding.
- `--save-start` and `--save-end <path>` write a save the game can open, at the first season or the last. They do not
  change the history. `tools/dawn-demo.ps1` uses them.
- `--audit <prefix>` writes four tables beside the result: every community at every sample with its food and its land,
  every yearly look for a new home with what was weighed, every year's food by season, and the land round the first home.
  It does not change the history either. [`dawn_audit.py`](../tools/research/dawn_audit.py) makes such runs and digests them.

[`dawn_study.py`](../tools/research/dawn_study.py) keeps the build, declares, runs, checks and judges the panels. Each
lane has a queue of its own under `phase7`, so three can run side by side on Laconia.
[`dawn_report.py`](../tools/research/dawn_report.py) writes the report. The control of every familiar seed must have
the state hash that the game had before the model was written, or the study stops.

**The confirmation** ([dawn-8.txt](../tools/research/campaigns/dawn-8.txt)) has lanes of its own under `phase7-refined`.
`confirm` is the only panel the station lets use seeds 2001 to 2012, and `dispatch` opens it only when the other panels
are whole and the wide one has passed. It was run once and passed. Those seeds are spent: do not run them again, and take
new ones for any later version. [`dawn_refined_report.py`](../tools/research/dawn_refined_report.py) writes its report.

## States and retries

`queued` → `running` → `completed`, `failed`, `rejected` or `interrupted`. Completed is final. The others go back to `queued` only by `retry`.

| Event | Result |
| --- | --- |
| Wrong commit, uncommitted source, guard refusal | `rejected`; the runner is not started |
| Crash, time or memory limit, unreadable output | `failed` |
| Killed, thermal stop, Folding@home started, connection lost mid-run | `interrupted` |
| A result that is damaged, partial, or for another job, build or attempt | refused and kept as `refused-<n>.json`; the job is `interrupted` |
| Connection lost and the worker unreachable | stays `running`. The next `run` asks the worker for that attempt and starts nothing else until it is settled. |
| The same attempt asked twice | the stored result is returned; it does not run again |
| The worker process died during a job | the next `run` or `fetch` writes an `interrupted` result for that attempt, naming the build verified when it started; it does not run again |
| The worker is busy | stays `queued` |

Results and state files are written to a temporary file and renamed, and `result.json` is never overwritten.

## Reproducibility

- **Same build, same machine type:** identical measurements and `state_hash` on every run, with 1 or 2 threads (tested).
- **Across platforms:** see [measured differences](#measured-differences). `tools/research/compare.py a.json b.json --tolerance 0.05` first verifies both results' checksums and schedules, then compares them (`--same-commit` also refuses different source): each number may differ by 5% of the larger one, or by 1. Do not mix platforms inside one comparison of game rules; run both arms of an experiment on the same machine and build.

### Measured differences

The example work unit on December 30, 2026, Windows (GCC 16.1) against Linux (GCC 15.2), both x86-64:

| Year | Population, Windows / Linux | Largest village, Windows / Linux |
| --- | --- | --- |
| 0 and 50 | equal | equal |
| 100 | 2,808 / 2,802 | 1,324 / 1,318 |
| 150 | 9,086 / 9,063 | 4,183 / 4,162 |
| 200 | 28,221 / 28,123 | 12,102 / 12,008 |

Villages, bands, peoples and every technology count were equal. The state hashes differ. The largest gap was 0.8%, well inside the 5% `compare.py` allows, but it grows with the horizon and a rare event can then fall on one side only.

CI repeats this comparison on every change, at 5%. A change that made a rare event fall on one platform only could fail it without a fault in the research station; read the differences before raising the tolerance.

The likely cause is that the two C libraries round `sin`, `exp`, `pow` and the like differently in the last bit; this was not isolated. Six native tests that follow one seed's exact history fail on Linux for the same reason and are skipped there, by name, in [linux-skipped-tests.txt](../tools/linux-skipped-tests.txt). Windows still runs them. The rules those six exercise are held on both platforms by [flame_rules_test.cpp](../sim/tests/sim/flame_rules_test.cpp), which looks through several worlds for one where each rule is in play and names no village, season or count. The list is closed: CI refuses a seventh name. Nothing in the simulation was changed for Linux.

## Protecting Tachi

The Folding@home guard on Tachi stops `fah-client` only. It does not protect research processes, so the worker has its own guard, on by default. The coordinator's SSH command never turns it off.

| Protection | Value |
| --- | --- |
| Start | All five commissioned sensors present (package and four cores), CPU below 70 °C, turbo off, `fah-client` stopped, no `FahCore` process, no thermal latch |
| Watch, every second | Any `coretemp` sensor at 80 °C or more kills the job. So does any one sensor that goes missing or unreadable, or that has a label and no reading, whatever the others say. |
| Thermal latch | A heat or sensor stop writes `tachi-research/thermal-latch`. Every later job is rejected until the owner deletes it. Nothing restarts by itself. |
| Folding@home | If it starts during a job, the job is killed. Restarting folding afterwards is manual. |
| Limits | A systemd user scope: `CPUQuota=100%`, `MemoryMax` from the manifest, no swap, lowest CPU weight and `nice 19`, `RuntimeMaxSec` as a backstop. At most 2 threads. |
| Dead man's switch | The runner exits when the worker's once-a-second line stops for 10 s or its pipe closes. |

It reads sensors and settings. It changes no fan, turbo, firmware, firewall or Folding@home setting, and nothing needs `sudo`.

## Running on Tachi

The owner approves every Folding@home stop and start, and runs it on Tachi: `sudo systemctl stop fah-client`, later `sudo systemctl start fah-client`. A job is rejected while folding is active. Leave Tachi idle afterwards unless the owner says to resume folding.

To deploy a new build (user space only, no packages, no service, port or firewall rule):

1. Download the bundle that a successful CI run built, and note its commit: `gh run download <run-id> -n tachi-worker -D <empty folder>`. For a branch, start the run by hand (`gh workflow run ci.yml --ref <branch>`).
2. `campaign.py keep-build <archive> <commit> --source "<run>"`, then `campaign.py deploy <commit>`. Each build has its own folder on both machines, so an old one can always be run again.
3. `ssh tachi "cd tachi-research && python3 -c 'from guard import Guard; print(Guard(\".\").before())'"` prints `None` when a job may start.

Then queue a job with `--commit` naming that build and `run --worker ssh --build <commit>`, or declare a campaign. Keep the limits at or below those used to commission it: `--max-runtime 120 --max-memory 1024 --threads 2`.

To remove everything: `ssh tachi "rm -rf tachi-research"`.

The thermal stop and the missing-sensor paths are tested with stand-in sensors (`tools/research/tests`). Do not heat the machine to try them.

## Commissioning record

December 30, 2026. Tachi: MacBookPro11,5, Ubuntu x86-64, Linux 7.0.0-56, glibc 2.43, Python 3.14.4, 8 logical processors, 15 GB of memory (about 11.8 GB free for use), 411–441 GB of disk free.

| Identity | Value |
| --- | --- |
| Source commit | `3205fa4d532b931e2d2618d8f4cd7fd626745616` (PR #160 merged) |
| CI run | [52874493419](https://github.com/AeroVega/societas/actions/runs/52874493419), push to `main`, all jobs passed |
| `tachi-worker` artifact | 18292477556, `sha256:4d64c11ef57e83f452020db48a4375fa0fd04c7680aee36f0d4b3a87334ff5f0` |
| Archive inside | `sha256:dd790cd04160d45f9b1bb80b322c7e6ff9724acd0b55754061154bf245962653` |
| Runner | `linux-x86_64`, gcc 15.2.0, `sha256:7b744c1fd7c95c891287bacac67b4da7239be1ed33cbb9279ee5cbf7e4da6330` |

All five files matched their Laconia hashes on Tachi. This bundle predates the five-sensor check, so during commissioning a read-only script checked the inventory, turbo, fans, memory, disk, cgroup controllers and leftover processes before and after each of the three work units below. The refusal and interruption jobs were not each preceded by it.

**The machine.** Before, between and after jobs the five sensors read 37–50 °C, turbo was off (`no_turbo` 1), both fans ran at their 3,000 RPM floor under automatic control (`fan*_manual` 0), and `cpu`, `memory` and `pids` were delegated to the user's systemd. The hottest reading during any job was 51 °C. No thermal latch was written, and no fan, turbo, firmware, firewall or Folding@home setting changed.

**Scope.** Read from the kernel, for a no-load command and again for running jobs: `memory.max` 1,073,741,824, `memory.swap.max` 0, `cpu.max` 100000 100000 (one processor), `cpu.weight` 1, nice 19, `RuntimeMaxUSec` 2 min 10 s. The kernel throttled the jobs in about 95% of CPU periods, so the quota binds.

**Work units.** Seed 1, all guarded, all `completed`:

| Job | Grid, years | Wall time | CPU time | Peak memory | Hottest | State hash |
| --- | --- | --- | --- | --- | --- | --- |
| `tachi-first` | 5, 50 | 2.8 s | 2.7 s | 104 MB | 47 °C | `3d5087fcc4591eef` |
| `tachi-example` | 6, 200 | 11.3 s | 11.3 s | 168 MB | 49 °C | `3060917c7a0d0cf5` |
| `tachi-example-repeat` | 6, 200 | 11.4 s | 11.3 s | 168 MB | 51 °C | `3060917c7a0d0cf5` |

The two 200-year runs gave identical measurements. So did the same commit's Linux CI output, state hash included (the runner file is the same). Against the Windows CI output the state hash differs and the largest gap is 0.8% (largest village at year 200: 12,008 against 12,102), inside the 5% tolerance.

**Refusals and repeats**, at the real coordinator–worker boundary:

| Tried | Happened |
| --- | --- |
| Folding@home active | The guard refused directly, and a dispatched job came back `rejected` without starting the runner |
| Submitting the same manifest again | "already submitted" |
| The same ID with another seed | Refused by the queue, and by the worker when sent straight to it |
| Sending a completed attempt again (`run`, then `fetch`) | The stored result, in 0.3 s; the worker's files did not change |
| A manifest naming another commit | `rejected`; the runner was not started |

**Interruptions**, each two seconds into an 11-second job:

| Cut | Attempt 1 | Attempt 2, after `retry` |
| --- | --- | --- |
| The `ssh` process on Laconia killed | The coordinator's `fetch` found the worker still stopping and left the job `running`; the next `run` recorded `interrupted` | `completed`, identical to the reference |
| The coordinator and its `ssh` killed | Left `running`; the next `run` recorded `interrupted` | `completed`, identical |
| The worker process on Tachi killed with `SIGKILL` | `interrupted`: the worker died before it wrote a result | `completed`, identical |

Three seconds after each cut there was no runner, worker or scope left on Tachi. No interrupted attempt has a `result.json` or metrics.

**Where the evidence is**, on Laconia: the queue in `%LOCALAPPDATA%\societas\research-queue\jobs`, and `commissioning\` beside it with the downloaded artifacts and hashes, the scripts used, the per-job sensor and scope observations, the recovery log, a copy of the worker's job folders and Tachi's journal lines. It is not in the repository and nothing backs it up.

## Tests

`python -m unittest discover -s tools/research/tests -v` (with `SOCIETAS_RUNNER` set to a built runner for the checks on the real simulation). They cover invalid manifests, duplicate submission and duplicate runs, wrong and dirty builds, corrupt, partial and foreign results, crashes, time limits, lost connections, a killed worker process, missing and extra samples, a busy worker, hostile host names, the guard's refusals and stops, and, on the real runner, exact repeats, refused arguments, the memory limit and the dead man's switch. For campaigns: exact expansion, resuming, stopping for each reason a person must see, tampered manifests and results, bundles with something else in them, targets that name nothing measured, the report's arithmetic and that its page needs nothing from outside. `sim/tests/sim/research_instruments_test.cpp` checks the measurements in known worlds.

CI runs them on Windows and Linux, with stand-in sensors. The guard and the systemd scope on real hardware were checked [by hand](#commissioning-record).

## Limits

- The experiments measure a world with no player, so they say nothing about powers, challenges or how a player plays.
- One job at a time per worker.
- 120 s a job is not enough for a whole history at full resolution. See [the baseline](sprints/research-baseline.md#longer-histories).
- Progress reaches the coordinator only when the job ends.
- The sensor inventory is Tachi's, named in `guard.py`. Another worker machine needs its own.
- No thermal stop has happened on real hardware, by design.
- Jobs have run for two minutes at most, so temperatures over longer runs are unknown.
- The user's systemd manager does not linger. A dropped connection stopped its job cleanly; a logout of every session during a job was not tried.
- Progress stays 0 for a job interrupted before its first sample.
- The data file's checksum in the runner is 64-bit FNV, a guard against the wrong file and not against tampering. The SSH account is trusted.
- The worker keeps every result; nothing prunes its folder.
- A job cannot start while folding is active, and nothing stops or restarts folding for you.

## Next

Connie reviews [Before the Village](sprints/before-the-village.md): settling later did not spread people, and no arm passed. No rule is adopted, seeds 2001 to 2012 are unused, and Phase 9 remains paused.
