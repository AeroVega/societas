"""Join matched PR 171 reference runs to fresh core samples. No simulated outcomes."""
import csv
import json
from collections import Counter
from pathlib import Path
import sys


def opportunities(folder):
    # Rows represent actual weighings, not all group-years. "places" is
    # downstream of occupied ground, provisioning and field-space tests.
    windows = {500: Counter(), 1000: Counter(), 1500: Counter()}
    with (folder / "audit-looks.csv").open(newline="") as f:
        for row in csv.DictReader(f):
            year = float(row["year"])
            c = windows[500 if year <= 500 else 1000 if year <= 1000 else 1500]
            c["looks"] += 1
            places = int(row["places"])
            if not places:
                c["empty"] += 1
            elif places == int(row["poor"]):
                c["poor"] += 1
            else:
                c["viable"] += 1
                went = row["outcome"] == "went"
                c["went"] += went
                c["zero_pressure"] += went and float(row["best_pressure"]) == 0
                far = float(row["best_days"]) > 9
                c["far_best"] += far
                c["far_went"] += far and went
                c["sea_went"] += went and int(row["best_sea"])
            c["sea_seen"] += int(row["shores"]) > 0
            c["sea_viable"] += int(row["shores"]) > int(row["poor_shores"])
    return windows


def join(seed, previous, fresh):
    folder = previous / f"refined_s{seed}_y1500_ref"
    result = json.loads((folder / "result.json").read_text())
    with (fresh / f"s{seed}.csv").open(newline="") as f:
        core = list(csv.DictReader(f))
    if len(core) != 21 or len(result["samples"]) != 31 or result["years_completed"] != 1500:
        raise ValueError("incomplete run")
    last_cpu = 0
    founders = result["samples"][0]["population"]["total"]
    for i, (sample, h, time) in enumerate(zip(result["samples"], result["state_hashes"], result["timeline"], strict=True)):
        year, _, cpu, peak = time
        if year != i * 50 or year != sample["year"]:
            raise ValueError("wrong sample interval")
        n = sample["population"]["total"]
        early = sample["early"]
        m = early["model"]
        a = m["accounts"]
        lost = a["deaths"] + m["people"]["scouts_lost"] + m["people"]["ended"]
        if abs(founders + a["born"] - lost - n) > 1:
            raise ValueError(f"population ledger failed at {seed}/{year}")
        core_cpu = core_peak = ""
        if year <= 1000:
            row = core[i]
            if (int(row["year"]), row["hash"], int(row["pop"]), int(row["groups"])) != (year, h, n, early["communities"]):
                raise ValueError(f"unmatched core at {seed}/{year}")
            core_cpu, core_peak = round(float(row["cpu_s"]) / 50, 5) if i else "", row["peak_mib"]
        x = sample["expansion"]
        e = sample["established"]["now"]
        c = sample["cultures"]
        yield dict(seed=seed, year=year, state=h, population=n, groups=early["communities"],
                   now=x["inhabited"]["regions_now"], ever=x["inhabited"]["regions_ever"],
                   global_regions=x["global"]["regions"], present_reach=x["current"]["regions"],
                   settled_footholds=e["footholds"], settled_reach=e["regions"], within=e["lived_in"],
                   first_plots=sample["adoption"]["first"], half_grain=sample["adoption"]["majority"],
                   **early["food"], hungry=early["hungry"], losses=round(lost, 1), hunger_deaths=a["hunger_deaths"],
                   worst_fall=sample["health"]["worst_yearly_fall"], peoples=c["peoples"], unlike=c["unlikeness"],
                   practices=sample["technology"]["practices"], contacts=c["contacts"]["current"],
                   links=c["contacts"]["trade_links"], open_routes=c["contacts"]["open_routes"],
                   audit_cpu_per_year=round((cpu - last_cpu) / 50, 5) if i else "", audit_peak_mib=peak,
                   core_cpu_per_year=core_cpu, core_peak_mib=core_peak)
        last_cpu = cpu


def fields(line):
    words = line.split()
    return dict(zip(words[::2], words[1::2], strict=True))


def profiles(root):
    for seed in (7, 9):
        for age in (500, 750, 1000):
            folder = root / f"replay-{seed}-{age}"
            logs = sorted(folder.glob("*.log"))
            checks = dict(line.split() for line in (folder / "checks.txt").read_text().splitlines())
            if len(logs) != 8 or len(checks) != 9 or len({checks[log.stem] for log in logs[1:]}) != 1:
                raise ValueError(f"incomplete replay: {folder}")
            states = set()
            for log in logs[1:]:
                lines = log.read_text().splitlines()
                start, end = fields(lines[0]), fields(lines[2])
                if start["years"] != "6" or start["mode"] != log.stem.split("-")[1]:
                    raise ValueError(f"wrong replay settings: {log}")
                states.add((start["start"], end["end"]))
                row = dict(seed=seed, year=age, run=log.stem, start=start["start"], end=end["end"],
                           groups=end["groups"], population=end["pop"], cpu_s=end["cpu_s"], peak_mib=end["peak_mib"],
                           calls=0, requested_bytes=0)
                for line in lines[4:]:
                    if line.startswith("looks "):
                        print(seed, age, line)
                        continue
                    name, wall, calls, size = line.split()
                    row[name + "_ms"] = wall
                    row["calls"] += int(calls)
                    row["requested_bytes"] += int(size)
                yield row
            if len(states) != 1:
                raise ValueError(f"state changed between arms: {folder}")


def table(path, rows):
    rows = list(rows)
    with path.open("x", newline="") as output:
        writer = csv.DictWriter(output, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    prior, current = map(Path, sys.argv[1:])
    table(current / "history.csv", (row for s in (7, 9) for row in join(s, prior, current)))
    table(current / "profiles.csv", profiles(current))
    for s in (7, 9):
        print(s, opportunities(prior / f"refined_s{s}_y1500_ref"))
