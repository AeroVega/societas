"""A stand-in for societas_research, so the loop can be tested without building it.
FAKE_MODE: ok, crash, hang, garbage or, for a version 2 work unit, censor. FAKE_COMMIT, FAKE_DIRTY and
FAKE_VERSION set what it says it is.
FAKE_RUNS names a file that gets one line per experiment run."""
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import measures

args = sys.argv[1:]
if "--identity" in args:
    print(json.dumps({"protocol_version": int(os.environ.get("FAKE_VERSION", "2")), "commit": os.environ.get("FAKE_COMMIT", "a" * 40),
                      "dirty": os.environ.get("FAKE_DIRTY") == "1", "platform": "fake", "compiler": "none"}))
    sys.exit(0)

if os.environ.get("FAKE_RUNS"):
    with open(os.environ["FAKE_RUNS"], "a") as f:
        f.write("run\n")
value = {flag: args[i + 1] for i, flag in enumerate(args) if flag.startswith("--") and i + 1 < len(args)}
mode = os.environ.get("FAKE_MODE", "ok")
if mode == "crash":
    sys.exit("boom")
if mode == "hang":
    while True:
        print(json.dumps({"progress_years": 3}), flush=True)
        time.sleep(0.2)
if mode == "garbage":
    print("not json", flush=True)
    time.sleep(30)

years, every = int(value["--years"]), int(value["--sample-every"])
sample = lambda year: {"year": year, "population": {"total": 300 + year},
                       "settlements": {"villages": 1, "bands": 0, "peoples": 1, "largest": 300},
                       "technology": {"practices": 0, "settlements_by_practice": {}}}
scheduled = [0, *range(every, years, every), years]
done = {"peak_memory_mb": 10, "cpu_s": 0.1, "state_hash": "0" * 16}


def baseline(year):
    """Every figure of a version 2 sample, at 0."""
    out = {}
    for path, (unit, _) in measures.SAMPLE.items():
        at, parts = out, path.replace("*", "iron").split(".")
        for part in parts[:-1]:
            at = at.setdefault(part, {})
        at[parts[-1]] = None if unit.endswith("?") else 0
    return {**out, **sample(year)}


if "--stop-after-s" in value:
    if mode == "censor":
        scheduled = scheduled[:-1]
        done.update(stopped="time", reached_years=years - 1)
    craft = {key: None if key in ("known", "used", "tenth", "half") else 0 for key in measures.PRACTICE}
    done.update(samples=[baseline(y) for y in scheduled], state_hashes=["0" * 16] * len(scheduled),
                history={"milestones": {**dict.fromkeys(measures.MILESTONES), "farming": 2}, "practices": {"iron": craft},
                         "landmasses": [[0, 0, 50000, 50000, 0, 300]], "regions": [[10.5, -20, 0, 1, 0, 300, 1, 0]]},
                timeline=[[y, 0.1, 0.1, 10] for y in scheduled], world_s=0.1, world_cpu_s=0.1, measuring_s=0.01)
else:
    done["samples"] = [sample(y) for y in scheduled]
print(json.dumps({"years_completed": scheduled[-1], **done}))
