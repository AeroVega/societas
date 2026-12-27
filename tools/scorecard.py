"""Collect native measurements and compare repeated Societas benchmark runs."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import re
import statistics as stats
import subprocess
import tempfile


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def native(exe, save, view, years):
    """Time only stepping. Serialize and verify outside the measured interval."""
    env = dict(os.environ, SOCIETAS_LOAD=str(save), SOCIETAS_YEARS=str(years), SOCIETAS_SNAPSHOTS="20")
    env.pop("SOCIETAS_COST_VIEW", None)
    if view != "full":
        env["SOCIETAS_COST_VIEW"] = view
    with tempfile.TemporaryDirectory(dir=save.parent) as temp:
        end = Path(temp) / "end.societas"
        env["SOCIETAS_COST_OUT"] = str(end)
        run = subprocess.run([exe.resolve(), "-tc=cost of a saved world*", "--no-skip"],
                             env=env, stdout=subprocess.PIPE, text=True, timeout=240)
        print(run.stdout, flush=True)
        run.check_returncode()
        row = next(line for line in run.stdout.splitlines() if line.startswith("COST "))
        fields = dict(pair.split("=") for pair in row.split()[1:])
        elapsed = float(fields["years"])
        if not math.isclose(elapsed, years) or (view == "full" and int(fields["merged"])):
            raise ValueError(f"Unexpected simulation work: {row}")
        ms = float(fields["ms"])
        return dict(label=f"{save.stem} {view}", input_sha256=digest(save), output_sha256=digest(end),
                    years=elapsed, ms_per_year=ms / elapsed, years_per_second=elapsed * 1000 / ms,
                    snapshot_ms=float(re.search(r"snapshot: median ([.\d]+)", run.stdout)[1]),
                    **{k: fields[k] for k in ("groups", "people", "records", "annals", "merged", "state")})


def measure(args):
    if args.out.exists():
        raise ValueError(f"Refusing to replace {args.out}")
    args.out.parent.mkdir(exist_ok=True, parents=True)
    rows = [native(args.exe, save, args.view, args.years) for save in args.saves]
    with args.out.open("x") as f:
        json.dump(dict(binary=digest(args.exe), scenarios=rows), f, indent=2)


# Comparison uses per-run summaries, never a pool in which fast runs get more votes.
CONDITIONS = ("godot", "cpu", "cpu_threads", "gpu", "gpu_driver", "renderer", "viewport",
              "window_mode", "vsync", "profile", "grid_level", "cells", "climate_level",
              "segment_seconds", "warmup_seconds", "street", "flight_stops", "part2_sha256")
FRAME = ("avg_frame_ms", "avg_fps", "low_1pct_fps", "p50_frame_ms", "p95_frame_ms", "p99_frame_ms",
         "max_frame_ms", "gpu_ms", "render_cpu_ms", "draw_calls", "primitives", "sim_tick_ms_avg",
         "sim_snapshot_build_ms_avg", "years_per_second", "static_memory_mb", "video_memory_mb",
         "measured_ms", "frames", "drags", "undos", "events", "start_year", "end_year", "groups")
LIMITS = ("33", "50", "100")


def read_runs(folder, play=False):
    reports = sorted(folder.glob("frames-*.json"))
    if not reports:
        raise ValueError(f"No frame reports in {folder}")
    result = []
    for path in reports:
        report = json.loads(path.read_text(encoding="utf-8-sig"))
        native_file = path.with_name(path.name.replace("frames-", "native-"))
        test = {"scenarios": []} if play else json.loads(native_file.read_text())
        rows = report["segments"]
        if play and (not report.get("dismiss_naming") or any(s.get("naming_dialog", True) for s in rows)):
            raise ValueError(f"Obstructed play in {path}")
        if len(rows) != (13 if play else 24) or len(test["scenarios"]) != (0 if play else 3):
            raise ValueError(f"Incomplete suite in {folder}")
        conditions = {k: report[k] for k in CONDITIONS}
        conditions["dismiss_naming"] = report.get("dismiss_naming", False)
        observations = {}
        detail = {}
        for s in rows:
            if s["frames"] <= 0 or s["measured_ms"] <= 0 or s["avg_frame_ms"] <= 0:
                raise ValueError(f"Empty segment in {path}")
            detail[s["label"]] = {k: s.get(k) for k in ("terrain_requested", "terrain_visible", "terrain_tiles",
                                                      "naming_dialog", "places")}
            # Keep the duration of every hitch once. The two higher thresholds
            # are exact subsets of this list.
            all_ms = s["hitches"]["33"]["durations_ms"]
            detail[s["label"]]["hitches_ms"] = all_ms
            r = {k: s.get(k) for k in FRAME}
            for key in ("gpu_ms", "render_cpu_ms", "static_memory_mb", "video_memory_mb"):
                if not r[key]:
                    r[key] = None
            if not s["snapshots_received"]:
                r["sim_tick_ms_avg"] = r["sim_snapshot_build_ms_avg"] = None
            for limit in LIMITS:
                h = s["hitches"][limit]
                if (h["durations_ms"] != [ms for ms in all_ms if ms > int(limit)]
                        or len(h["durations_ms"]) != h["count"]
                        or not math.isclose(sum(h["durations_ms"]), h["total_ms"], abs_tol=.001)):
                    raise ValueError(f"Inconsistent hitches in {path}")
                r["over_" + limit] = h["count"]
                r["ms_over_" + limit] = h["total_ms"]
            observations[s["label"]] = r
        conditions["speeds"] = [s["speed_index"] for s in rows]
        for year, s in zip((550, 950, 1300), test["scenarios"]):
            if (s["label"] != f"seed1_y{year} full" or s["years"] != 15 or int(s["merged"])
                    or s["ms_per_year"] <= 0 or not re.fullmatch("[a-f0-9]{64}", s["output_sha256"])):
                raise ValueError(f"Unexpected native workload in {native_file}")
            conditions[s["label"]] = [s["input_sha256"], s["years"]]
            observations[s["label"]] = {k: s[k] for k in ("ms_per_year", "years_per_second", "snapshot_ms")}
        if len(observations) != (13 if play else 27) or (
                not play and conditions["part2_sha256"] != test["scenarios"][1]["input_sha256"]):
            raise ValueError(f"Duplicate scenarios or mismatched world in {path}")
        result.append((conditions, observations, test, dict(date=report["date"], build=report.get("build"),
                                                              wall_seconds=report["wall_seconds"], details=detail)))
    return result


def change(a, b):
    if any(x is None for x in a + b):
        return None
    if not all(math.isfinite(x) for x in a + b):
        raise ValueError("Non-finite measurement")
    old, new = stats.median(a), stats.median(b)
    return dict(baseline=old, latest=new, delta=new-old, pct=100*(new-old)/old if old else None,
                sd_baseline=stats.stdev(a) if len(a) > 1 else None, sd_latest=stats.stdev(b) if len(b) > 1 else None,
                runs=[a, b])


def assess(metrics, baseline_only):
    # Absolute floors keep a tiny deviation on a 2 ms frame from dominating.
    budgets = ({"ms_per_year": (.10, 0), "snapshot_ms": (.20, 1)} if "ms_per_year" in metrics else
               {"avg_frame_ms": (.15, .5), "p95_frame_ms": (.20, 1), "p99_frame_ms": (.25, 2),
                "ms_over_33": (.30, 70), "ms_over_100": (.30, 100)})
    if "ms_per_year" not in metrics and metrics["years_per_second"] is not None:
        budgets["years_per_second"] = (.15, .05)
    flags, failures = [], []
    for key, (fraction, floor) in budgets.items():
        m = metrics[key]
        a, b = m["runs"]
        margin = max(floor, fraction * m["baseline"])
        direction = -1 if key == "years_per_second" else 1
        m["budget"] = m["baseline"] + direction * margin
        a, b = ([x * direction for x in runs] for runs in (a, b))
        if min(len(a), len(b)) < 3:
            flags.append("fewer than three runs")
        elif (m["latest"] - m["budget"]) * direction > 0:
            (failures if min(b) > max(a) else flags).append(key)
        elif max(b) > max(a) + margin or max(a) - min(a) > 2 * margin or max(b) - min(b) > 2 * margin:
            flags.append(key)
    if baseline_only:
        return "BASE", []
    return ("FAIL" if failures else "REVIEW" if flags else "PASS"), sorted(set(failures + flags))


def pair(metrics, key, decimals=2):
    m = metrics[key]
    if m is None:
        return "n/a"
    return f"{m['baseline']:.{decimals}f} → {m['latest']:.{decimals}f}"


def compare(args):
    a, b = read_runs(args.baseline, args.play), read_runs(args.latest, args.play)
    conditions, first = a[0][:2]
    for setup, rows, _, run in a + b:
        if conditions != setup or list(first) != list(rows):
            diff = [k for k in conditions if conditions[k] != setup.get(k)]
            raise ValueError(f"Workload mismatch at {run['date']}: {diff or 'scenario order'}")
    only = args.baseline.resolve() == args.latest.resolve()
    views = [] if args.play else [json.loads((d / "observation.json").read_text()) for d in (args.baseline, args.latest)]
    for row in views:
        if set(row) != {"unobserved", "home", "away", "orbit"} or not all(
                re.fullmatch("[a-f0-9]{64}", digest) for digest in row.values()):
            raise ValueError("Incomplete camera replay")
    data = dict(conditions=conditions, frames=[[r[3] for r in runs] for runs in (a, b)], observation=views,
                native=[[r[2] for r in runs] for runs in (a, b)], scenarios={})
    lines = ["# Societas performance scorecard", "",
             f"{len(a)} baseline and {len(b)} latest runs, {conditions['viewport']}, "
             f"{conditions['renderer']['graphics_quality']}, {conditions['cpu'].strip()}, {conditions['gpu']}.",
             "", "Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. "
             "Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. "
             "REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.", "",
             "| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |",
             "|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|"]
    for label, sample in first.items():
        metrics = {k: change(*[[r[1][label][k] for r in runs] for runs in (a, b)]) for k in sample}
        status, why = assess(metrics, only)
        sim = "ms_per_year" in sample
        if sim:
            outcomes = {(s["output_sha256"], s["state"], s["people"], s["groups"], s["annals"], s["records"])
                        for r in a+b for s in r[2]["scenarios"] if s["label"] == label}
            if len(outcomes) != 1:
                status = "FAIL"
                why.append("state or history")
            if label == "seed1_y1300 full" and (
                    set(views[1].values()) != {views[0]["unobserved"]}
                    or {outcome[0] for outcome in outcomes} != {views[1]["unobserved"]}):
                status = "FAIL"
                why.append("observation")
        else:
            if any(r[3]["details"][label]["terrain_requested"] and
                   not r[3]["details"][label]["terrain_visible"] for r in a):
                why.append("baseline terrain hidden")
                if status == "PASS":
                    status = "REVIEW"
            for r in b:
                view = r[3]["details"][label]
                if view["terrain_requested"] and not (view["terrain_visible"] and view["terrain_tiles"]):
                    status = "FAIL"
                    why.append("missing terrain")
                    break
            for key in ("drags", "undos", "events"):
                if len(set(sum(metrics[key]["runs"], []))) > 1:
                    why.append(f"variable {key}")
                    if status == "PASS":
                        status = "REVIEW"
        data["scenarios"][label] = dict(status=status, reasons=why, metrics=metrics)
        key = "ms_per_year" if sim else "avg_frame_ms"
        m = metrics[key]
        sd = " → ".join(f"{v:.2f}" if v is not None else "n/a" for v in (m["sd_baseline"], m["sd_latest"]))
        pct = f"{m['pct']:+.1f}" if m["pct"] is not None else "n/a"
        cells = [label, pair(metrics, key), f"{m['delta']:+.2f}", pct, sd]
        if sim:
            if not any(line.startswith("| Simulation") for line in lines):
                lines.extend(["", "| Simulation | ms/year | Δ ms | Δ % | SD ms | Years/s | Snapshot ms | Result |",
                              "|---|---:|---:|---:|---:|---:|---:|---|"])
            cells += [pair(metrics, "years_per_second"), pair(metrics, "snapshot_ms")]
        else:
            cells += [pair(metrics, k, 1) for k in ("avg_fps", "p95_frame_ms", "p99_frame_ms", "max_frame_ms")]
            cells.append(pair(metrics, "years_per_second"))
            for limit in LIMITS:
                cells.append(" → ".join(f"{metrics['over_'+limit][side]:g} / {metrics['ms_over_'+limit][side]:.0f}"
                                        for side in ("baseline", "latest")))
        lines.append("| " + " | ".join(cells + [status]) + " |")
    lines.extend(["", "## Checks needing attention", ""])
    lines.extend(f"- {label} — {row['status']} ({', '.join(row['reasons'])})"
                 for label, row in data["scenarios"].items() if row["reasons"])
    if views:
        lines.append(f"- Distinct late-game saves across four camera replays — {len(set(views[0].values()))} → "
                     f"{len(set(views[1].values()))}. Expected one per build.")
    out = args.latest / "scorecard"
    out.with_suffix(".json").write_text(json.dumps(data, indent=2, allow_nan=False) + "\n", newline="")
    out.with_suffix(".md").write_text("\n".join(lines) + "\n", encoding="utf8", newline="")
    print(out.with_suffix(".md"))
    if any(row["status"] == "FAIL" for row in data["scenarios"].values()):
        raise SystemExit(1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(required=True)
    collect = commands.add_parser("native")
    collect.add_argument("exe", type=Path)
    collect.add_argument("out", type=Path)
    collect.add_argument("saves", nargs="+", type=Path)
    collect.add_argument("--years", type=int, default=15, choices=range(1, 1001), metavar="YEARS")
    collect.add_argument("--view", choices=("full", "home", "away", "orbit"), default="full")
    collect.set_defaults(action=measure)
    report = commands.add_parser("compare")
    report.add_argument("baseline", type=Path)
    report.add_argument("latest", type=Path)
    report.add_argument("--play", action="store_true", help="compare the separate unobstructed Part 2 runs")
    report.set_defaults(action=compare)
    args = parser.parse_args()
    args.action(args)


if __name__ == "__main__":
    main()
