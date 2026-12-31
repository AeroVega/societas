"""A stand-in for societas_research, so the loop can be tested without building it.
FAKE_MODE: ok, crash, hang or garbage. FAKE_COMMIT, FAKE_DIRTY set what it says it is.
FAKE_RUNS names a file that gets one line per experiment run."""
import json
import os
import sys
import time

args = sys.argv[1:]
if "--identity" in args:
    print(json.dumps({"protocol_version": 1, "commit": os.environ.get("FAKE_COMMIT", "a" * 40),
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
print(json.dumps({"years_completed": years, "peak_memory_mb": 10, "cpu_s": 0.1, "state_hash": "0" * 16,
                  "samples": [sample(y) for y in [0, *range(every, years, every), years]]}))
