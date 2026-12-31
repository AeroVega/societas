# Tachi research station

A private system that runs reproducible Societas experiments away from the desk and brings the measurements back. **Laconia** (the Windows development machine) keeps the queue, the manifests and the results. **Tachi** (an Ubuntu x86-64 laptop, reached with `ssh tachi`) is disposable compute. Phase 1 has one experiment, one worker and one job in flight.

**State:** the loop works with a local worker on Windows and, in CI, on Linux. It has not run on Tachi. That needs the owner's approval ([commissioning](#commissioning-tachi)).

## Parts

| Part | Where | What it does |
| --- | --- | --- |
| Research runner | `sim/research/main.cpp` (`scons research` writes `build/societas_research`) | Runs one experiment on `sim/core`, the same code the game uses. No Godot, display or GPU. Linked statically. |
| Protocol | `tools/research/protocol.py` | The manifest and result formats and their validation, used by both ends. |
| Coordinator | `tools/research/research.py` | The queue on Laconia. |
| Worker | `tools/research/worker.py` | Checks a work unit, runs the runner under limits and keeps the result until it is fetched. |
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
| `run --worker ssh` | Runs the next job on Tachi. |
| `status`, `show <id>` | The queue; one job's manifest, state and result. |
| `retry <id>` | Queues a failed, interrupted or rejected job again, as a new attempt. |

The queue is in `%LOCALAPPDATA%\societas\research-queue` (`--queue` or `SOCIETAS_RESEARCH_QUEUE` to change it), outside the repository. Each job is a folder holding `manifest.json`, `state.json`, every attempt's `result-<n>.json` and, once completed, `result.json`. Back it up if the results matter.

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

### The experiment

`settlement_growth` makes an Earth-like seeded world, commits it (the age of life runs and the first people appear), then lets time run at the top speed with no player and no stops. `year` counts the planet's years since the people appeared.

- `population.total`: people in living groups.
- `settlements`: `villages`, `bands` (not yet settled), `peoples`, and `largest`, the biggest group. A "village" is a district and can hold thousands.
- `technology`: `practices` (how many practices anyone knows or uses) and, for each, the number of groups that `known` and `used` it.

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
| Start | CPU below 70 °C, turbo off, `fah-client` stopped, no `FahCore` process, no thermal latch |
| Watch, every second | Any `coretemp` sensor at 80 °C or more kills the job. So does any one sensor that goes missing or unreadable, or that has a label and no reading, whatever the others say. |
| Thermal latch | A heat or sensor stop writes `tachi-research/thermal-latch`. Every later job is rejected until the owner deletes it. Nothing restarts by itself. |
| Folding@home | If it starts during a job, the job is killed. Restarting folding afterwards is manual. |
| Limits | A systemd user scope: `CPUQuota=100%`, `MemoryMax` from the manifest, no swap, lowest CPU weight and `nice 19`, `RuntimeMaxSec` as a backstop. At most 2 threads. |
| Dead man's switch | The runner exits when the worker's once-a-second line stops for 10 s or its pipe closes. |

It reads sensors and settings. It changes no fan, turbo, firmware, firewall or Folding@home setting, and nothing needs `sudo`.

## Commissioning Tachi

**Not yet done. Each step needs the owner's approval.** Read-only inspection on December 30, 2026 found: Ubuntu x86-64 with glibc 2.43, 8 logical processors, 16 GB; `python3` and `systemd-run` present; `g++` and SCons absent (not needed with the CI bundle); `coretemp` readable at 40–44 °C; fans at their 3,000 RPM floor; `no_turbo` 1; `fah-client` **active**; the T3 Code desktop app and GNOME Resources open. The cgroup controllers a user scope needs (`cpu`, `memory`) are delegated.

1. On Laconia, after the pull request is merged, fetch the bundle that `main` built and note its commit:
   ```
   gh run list --workflow ci.yml --branch main -L 3
   gh run download <run-id> -n tachi-worker -D build/tachi
   ```
2. Copy it (user space only, no packages):
   ```
   ssh tachi "mkdir -p tachi-research"
   scp build/tachi/tachi-worker.tar.gz tachi:tachi-research/
   ssh tachi "tar -xzf tachi-research/tachi-worker.tar.gz -C tachi-research && tachi-research/societas_research --identity"
   ```
3. On Tachi, close the desktop apps. The owner stops folding: `sudo systemctl stop fah-client`.
4. Check the guard and the scope without any load. The first line must print `None`:
   ```
   ssh tachi "cd tachi-research && python3 -c 'from guard import Guard; print(Guard(\".\").before())'"
   ssh tachi "systemd-run --user --scope --quiet -p MemoryMax=64M -p MemorySwapMax=0 -p CPUQuota=100% -- true && echo scope ok"
   ```
5. One small job (50 years, grid 5, a few seconds):
   ```
   py -3.12 tools/research/research.py new --id tachi-first --years 50 --grid-level 5 --max-runtime 120 --commit <commit> > build/tachi/first.json
   py -3.12 tools/research/research.py submit build/tachi/first.json
   py -3.12 tools/research/research.py run --worker ssh
   py -3.12 tools/research/research.py show tachi-first
   ```
   Expect `completed`, `"guarded": true`, and the commit from step 2.
6. The example job (the same, with `--id tachi-example --years 200`), then compare it with `tools/research/examples/result.json`.
7. Interruption, with a longer job (`--years 600`): press Ctrl+C on Laconia mid-run, run `run --worker ssh` again, and expect `interrupted`, or `completed` if the job outlived the connection. Never `completed` twice.
8. The owner restarts folding: `sudo systemctl start fah-client`.

To remove everything: `ssh tachi "rm -rf tachi-research"`.

The thermal stop itself is tested with a stand-in sensor (`tools/research/tests`). Do not heat the machine to try it.

## Tests

`python -m unittest discover -s tools/research/tests -v` (with `SOCIETAS_RUNNER` set to a built runner for the checks on the real simulation). They cover invalid manifests, duplicate submission and duplicate runs, wrong and dirty builds, corrupt, partial and foreign results, crashes, time limits, lost connections, a killed worker process, missing and extra samples, a busy worker, hostile host names, the guard's refusals and stops, and, on the real runner, exact repeats, refused arguments, the memory limit and the dead man's switch.

CI runs them on Windows and Linux. No test has exercised the guard or the systemd scope on a real Linux machine with sensors.

## Limits

- One experiment. It measures a world with no player, so it says nothing about powers, challenges or how a player plays.
- One worker and one job; `run` takes one job and returns.
- Progress reaches the coordinator only when the job ends.
- A sensor that has vanished, label and all, before a job's first reading is not noticed; one that vanishes later is.
- The data file's checksum in the runner is 64-bit FNV, a guard against the wrong file and not against tampering. The SSH account is trusted.
- The worker keeps every result; nothing prunes its folder.
- A job cannot start while folding is active, and nothing stops or restarts folding for you.

## Next sprint

1. Commission Tachi with the steps above and record the measured temperature, time and memory here.
2. Choose the first research questions, then add experiments as named types with their own validated `config`, not as free parameters. Likely first: many seeds of one horizon, and a performance benchmark from a saved world (which needs file transfer with checksums).
3. A `run` that drains the queue, stopping at any thermal stop.
4. Only then consider automating the hand-over to and from Folding@home. That needs a narrow privileged rule for `systemctl stop`/`start` of `fah-client`, which the owner must approve.
