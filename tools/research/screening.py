#!/usr/bin/env python3
"""The screening funnel: what each arm did against its own control, what goes on by the predeclared rules, and
the report (docs/research-station.md).

    screening.py choose <screen>                                   judge the screen; print the shortlist
    screening.py plan <screen> retest|laconia|full --build <commit> [--retest id] [--laconia id]
    screening.py report <screen> [--retest id] [--laconia id] [--full id] --findings <findings.json> [--out folder]

The rules come from the screen's own manifest, written before any result. No measure is weighed against
another, and nothing here recommends a value: it says which arms the rules pick to be looked at again.
"""
import argparse
import csv
import io
import json
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import campaign
import figures as f
import parameters
import protocol
import research
from figures import Raw, esc

# --- What is compared ---------------------------------------------------------------------------------

# id: (what it is, unit, the direction wanted or None where no direction is claimed)
MEASURES = {
    "half_farm": ("Year half of all people farm", "years", "higher"),
    "reach_200": ("Land within early reach lived in by year 200", "share", "higher"),
    "reach_500": ("Land within early reach lived in by year 500", "share", "higher"),
    "first_farm": ("Year of the first farming", "years", None),
    "farm_tenth": ("Year a tenth farm", "years", None),
    "farm_nine_tenths": ("Year nine tenths farm", "years", None),
    "transition": ("Years from a tenth to nine tenths farming", "years", None),
    "reach_before_farm": ("Land within early reach lived in by the half-farming year", "share", None),
    "mobile_100": ("People in bands and camps, year 100", "share", None),
    "mobile_200": ("People in bands and camps, year 200", "share", None),
    "mobile_500": ("People in bands and camps, year 500", "share", None),
    "settled_wild_200": ("People settled without farming, year 200", "share", None),
    "settled_wild_500": ("People settled without farming, year 500", "share", None),
    "farming_200": ("People in farming groups, year 200", "share", None),
    "farming_500": ("People in farming groups, year 500", "share", None),
    "inhabited_200": ("Regions lived in anywhere, year 200", "regions", None),
    "inhabited_500": ("Regions lived in anywhere, year 500", "regions", None),
    "landmasses_500": ("Landmasses ever lived on, year 500", "landmasses", None),
    "frontier_500": ("All regions open to footholds held, year 500", "share", None),
    "farthest_500": ("Farthest group from the homeland, year 500", "km", None),
    "peoples_500": ("Peoples, year 500", "peoples", None),
    "unlike_500": ("How unlike the peoples are, year 500", "share", None),
    "villages_500": ("Settled places, year 500", "places", None),
    "size_median_500": ("Median settled place, year 500", "people", None),
    "largest_share_500": ("Share of everyone in the largest place, year 500", "share", None),
    "population_500": ("People, year 500", "people", None),
    "hunger": ("Share hungry, mean of the samples from year 100", "share", None),
    "worst_fall": ("Worst single year's loss of people", "share", None),
    "water_short_500": ("People in places short of water, year 500", "share", None),
    "fed_500": ("Settled places fed all year, year 500", "share", None),
    "cpu_s": ("Processor seconds", "seconds", None),
    "memory_mb": ("Peak memory", "MB", None),
}
PRIMARY = ("half_farm", "reach_200", "reach_500")
# What the trajectory panels can show: id: (what it is, unit, from a flat sample)
WAYS = ("foraging", "farming", "herding")


def _sum(s, *paths):
    return sum(s.get(p, 0) for p in paths)  # (a way of life nobody follows has no figure)


def _over(top, under):
    return top / under if under else None


def _people(s, homes, ways):
    return _sum(s, *(f"subsistence.{h}.{w}.people" for h in homes for w in ways))


TRACKS = {
    "farming": ("Share of people in farming groups", "share", lambda s: _over(_people(s, ("band", "camp", "village"), ("farming",)), s["population.total"])),
    "mobile": ("Share of people in bands and camps", "share", lambda s: _over(_people(s, ("band", "camp"), WAYS), s["population.total"])),
    "reach": ("Land within early reach ever lived in", "share", lambda s: _over(s["expansion.fixed.ever"], s["expansion.fixed.regions"])),
    "inhabited": ("Regions lived in anywhere", "", lambda s: s["expansion.inhabited.regions_now"]),
    "frontier": ("All regions open to footholds held", "share", lambda s: _over(s["expansion.current.regions"], s["expansion.global.regions"])),
    "population": ("People", "", lambda s: s["population.total"]),
    "villages": ("Settled places", "", lambda s: s["settlements.villages"]),
    "size": ("Median settled place", "", lambda s: s.get("subsistence.sizes.median")),
    "peoples": ("Peoples", "", lambda s: s["cultures.peoples"]),
    "hunger": ("Share hungry", "share", lambda s: s["health.hunger.people_share"]),
}


def flat_samples(metrics):
    import measures
    return {s["year"]: dict(measures.flat(s)) for s in metrics["samples"]}


def measured(result, never_half_farm):
    """One run's measures. None where the run did not get far enough, or the world has no such figure."""
    out = dict.fromkeys(MEASURES)
    metrics = (result or {}).get("metrics")
    if not metrics:
        return {**out, "measured_years": -1, "hash": None}
    years = result["progress_years"]
    samples = flat_samples(metrics)
    stones, screen, history = metrics["history"]["milestones"], metrics["screening"], metrics["history"]
    out.update(measured_years=years, hash=metrics["state_hash"])
    out["first_farm"], out["farm_tenth"], out["farm_nine_tenths"] = stones["farming"], screen["farm_tenth"], screen["farm_nine_tenths"]
    half = stones["half_farm"]
    out["half_farm"] = half if half is not None else never_half_farm if years >= 500 else None
    if screen["farm_tenth"] is not None and screen["farm_nine_tenths"] is not None:
        out["transition"] = screen["farm_nine_tenths"] - screen["farm_tenth"]
    if half is not None:
        near = [r for r in history["regions"] if r[2] in (0, 1) and r[3]]
        out["reach_before_farm"] = _over(sum(1 for r in near if r[4] is not None and r[4] <= half), len(near))

    def at(year, fn):
        return fn(samples[year]) if year in samples else None
    for year in (200, 500):
        out[f"reach_{year}"] = at(year, TRACKS["reach"][2])
        out[f"settled_wild_{year}"] = at(year, lambda s: _over(_people(s, ("village",), ("foraging", "herding")), s["population.total"]))
        out[f"farming_{year}"] = at(year, TRACKS["farming"][2])
        out[f"inhabited_{year}"] = at(year, TRACKS["inhabited"][2])
    for year in (100, 200, 500):
        out[f"mobile_{year}"] = at(year, TRACKS["mobile"][2])
    out["landmasses_500"] = at(500, lambda s: s["expansion.inhabited.landmasses_ever"])
    out["frontier_500"] = at(500, TRACKS["frontier"][2])
    for name, path in (("farthest_500", "exploration.farthest_km"), ("peoples_500", "cultures.peoples"), ("unlike_500", "cultures.unlikeness"),
                       ("villages_500", "settlements.villages"), ("size_median_500", "subsistence.sizes.median"),
                       ("largest_share_500", "subsistence.sizes.largest_share"), ("population_500", "population.total"),
                       ("worst_fall", "health.worst_yearly_fall"), ("water_short_500", "health.water.short_people_share")):
        out[name] = at(500, lambda s, p=path: s.get(p))
    out["fed_500"] = at(500, lambda s: _over(s.get("supply.food.stops.fed", 0), s["supply.settled"]))
    hungry = [s["health.hunger.people_share"] for y, s in samples.items() if y >= 100]
    out["hunger"] = sum(hungry) / len(hungry) if hungry else None
    res = result["resources"]
    out["cpu_s"], out["memory_mb"] = res["cpu_s"], res["peak_memory_mb"]
    return out


# --- A stage ------------------------------------------------------------------------------------------

class Stage:
    """One campaign's checked results: values[arm][seed] is a run's measures."""

    def __init__(self, station, campaign_id, never_half_farm=501):
        self.station, self.c = station, station.campaign(campaign_id)
        if self.c["campaign_version"] != 2:
            raise research.Refused(f"{campaign_id} is not a screening campaign")
        self.id = campaign_id
        self.counts, wrong = station.verify(self.c)
        if wrong:
            raise research.Refused("the evidence does not check out: " + "; ".join(wrong[:5]))
        if not os.path.exists(os.path.join(station.folder(campaign_id), "seal.json")):
            raise research.Refused(f"{campaign_id} is not sealed: its results are not judged until they are")
        self.rows = station.rows(self.c)
        self.grid, self.platform = self.c["arms"][0]["grid_level"], self.c["build"]["platform"]
        if any(a["grid_level"] != self.grid for a in self.c["arms"]):
            raise research.Refused(f"{campaign_id} mixes resolutions: its arms cannot be compared")
        self.overrides = {a["name"]: a["overrides"] for a in self.c["arms"]}
        controls = [n for n, o in self.overrides.items() if o == protocol.CONTROL]
        if len(controls) != 1:
            raise research.Refused(f"{campaign_id} needs exactly one arm with the game's own rules, not {len(controls)}")
        self.control = controls[0]
        self.results = {(r["arm"], r["unit"]["seed"]): r for r in self.rows}
        self.values = {name: {} for name in self.overrides}
        for (arm, seed), row in self.results.items():
            self.values[arm][seed] = measured(row["result"], never_half_farm)
            said = ((row["result"] or {}).get("metrics") or {}).get("rules")
            if said is not None and said != self.overrides[arm]:
                raise research.Refused(f"{row['unit']['work_unit_id']} ran other rules than declared")
        self.seeds = sorted({seed for _, seed in self.results})

    def pairs(self, arm, measure):
        """{seed: (arm's value, its control's)} where both have one."""
        out = {}
        for seed, v in self.values[arm].items():
            a, b = v[measure], self.values[self.control].get(seed, {}).get(measure)
            if a is not None and b is not None:
                out[seed] = (a, b)
        return out

    def diffs(self, arm, measure):
        return {seed: a - b for seed, (a, b) in self.pairs(arm, measure).items()}

    def summary(self, arm, measure):
        """Median of the arm, of its control on the same seeds, of the paired differences, and the count better."""
        pairs, diffs = self.pairs(arm, measure), list(self.diffs(arm, measure).values())
        better = MEASURES[measure][2]
        sign = -1 if better == "lower" else 1
        return {"n": len(diffs), "of": len(self.values[arm]),
                "arm": f.median([a for a, _ in pairs.values()]), "control": f.median([b for _, b in pairs.values()]),
                "diff": f.median(diffs), "low": min(diffs, default=None), "high": max(diffs, default=None),
                "better": sum(sign * d > 0 for d in diffs), "worse": sum(sign * d < 0 for d in diffs)}


# --- The predeclared rules ----------------------------------------------------------------------------

def guard_limits(predeclared):
    """{id: (ratio or difference, >= or <=, value)} from the guardrails as declared."""
    out = {}
    for g in predeclared["guardrails"]:
        m = re.fullmatch(r"(ratio|difference|measured_years) (>=|<=) ([\d.]+)", g["rule"])
        if not m:
            raise protocol.Invalid(f"guardrail {g['id']}: {g['rule']!r} is not a rule this can apply")
        out[g["id"]] = (m[1], m[2], float(m[3]))
    return out


GUARD_ON = {"horizon": "measured_years", "population": "population_500", "hunger": "hunger", "worst_fall": "worst_fall", "cost": "cpu_s"}


def guardrails(stage, arm, limits, collapse):
    """{seed: [ids it fails]}, and the seeds where almost everyone is gone."""
    failed, collapsed = {}, []
    for seed, v in stage.values[arm].items():
        control = stage.values[stage.control][seed]
        out = []
        for name, (kind, op, limit) in limits.items():
            a, b = v[GUARD_ON[name]], control[GUARD_ON[name]]
            if kind == "measured_years":
                got = a
            elif a is None or b is None or (kind == "ratio" and not b):
                got = None
            else:
                got = a / b if kind == "ratio" else a - b
            if got is None or not (got >= limit - 1e-12 if op == ">=" else got <= limit + 1e-12):
                out.append(name)
        failed[seed] = out
        a, b = v["population_500"], control["population_500"]
        if a is not None and b and a / b < collapse:
            collapsed.append(seed)
    return failed, collapsed


def nearness(overrides):
    """Sorts arms by how little they change: fewer factors, then the smaller ratio to the game's values."""
    sow, split = overrides["sow_people"] / protocol.CONTROL["sow_people"], protocol.CONTROL["split_crowding"] / overrides["split_crowding"]
    return (sum(overrides[k] != protocol.CONTROL[k] for k in overrides), sow * split)


def judge(stage, predeclared):
    """Every arm but the control against its control, by the declared rules."""
    th, limits = predeclared["thresholds"], guard_limits(predeclared)
    out = {}
    for arm in stage.overrides:
        primary = {}
        for rule in predeclared["primary"]:
            s = stage.summary(arm, rule["id"])
            sign = -1 if rule["better"] == "lower" else 1
            gain = None if s["diff"] is None else sign * s["diff"]
            s.update(gain=gain,
                     improves=gain is not None and gain >= rule["threshold"] - 1e-12 and s["better"] >= th["seeds_improved"],
                     worsens=gain is not None and gain <= -rule["threshold"] + 1e-12)
            primary[rule["id"]] = s
        failed, collapsed = guardrails(stage, arm, limits, th["collapse_population_ratio"])
        passed = sum(not v for v in failed.values())
        out[arm] = {"arm": arm, "overrides": stage.overrides[arm], "primary": primary, "failed": failed, "collapsed": collapsed,
                    "guard_passed": passed, "guard_of": len(failed), "guarded": passed >= th["guardrail_seeds"] and not collapsed,
                    "improves": [k for k, v in primary.items() if v["improves"]], "worsens": [k for k, v in primary.items() if v["worsens"]],
                    "hashes": tuple(stage.values[arm][s]["hash"] for s in sorted(stage.values[arm]))}
        out[arm]["promising"] = arm != stage.control and bool(out[arm]["improves"]) and not out[arm]["worsens"] and out[arm]["guarded"]
    return out


def configurations(judged, control):
    """{arm: the arm that stands for its configuration}: arms that repeat each other's state hashes on every seed."""
    stands = {}
    for name in sorted(judged, key=lambda n: (n != control, nearness(judged[n]["overrides"]))):
        same = next((other for other in stands.values() if None not in judged[name]["hashes"]
                     and judged[other]["hashes"] == judged[name]["hashes"]), None)
        stands[name] = same or name
    return stands


# The selection rules, by version: predeclared as "selection": {"version": n} in the screen's own manifest, and
# version 1 when none is declared. Version 1 is the screen-1 rules, judged as written: it reads state hashes. Version
# 2 is for campaigns declared later. It reads measured outcomes, and no guardrail may waive a collapse.
OUTCOME_MEASURES = tuple(m for m in MEASURES if m not in ("cpu_s", "memory_mb"))


def selection_version(predeclared):
    version = (predeclared.get("selection") or {}).get("version", 1)
    if version not in (1, 2):
        raise protocol.Invalid(f"selection version {version!r} is not one this funnel knows")
    return version


def same_outcome(stage, a, b):
    """Whether two arms measure the same outcome on every seed of the panel, to the precision the page shows (a
    share to 0.05 points, anything else exactly). Their state hashes may differ."""
    if set(stage.values[a]) != set(stage.values[b]):
        return False
    for seed in stage.values[a]:
        for m in OUTCOME_MEASURES:
            x, y = stage.values[a][seed][m], stage.values[b][seed][m]
            if (x is None) != (y is None) or (x is not None and abs(x - y) > (0.0005 if MEASURES[m][1] == "share" else 0.0)):
                return False
    return True


def outcome_configurations(stage, judged):
    """{arm: the arm that stands for its outcome}. An arm that repeats an earlier arm's outcome on every seed is a
    duplicate of it and is reported as one. Nothing is dropped: each arm stays in the funnel's table."""
    stands, reps = {}, []
    for name in sorted(judged, key=lambda n: (n != stage.control, nearness(judged[n]["overrides"]))):
        rep = next((r for r in reps if same_outcome(stage, r, name)), None)
        if rep is None:
            reps.append(name)
        stands[name] = rep or name
    return stands


def choose(stage, predeclared):
    """The shortlist and the contrast, each with why."""
    judged = judge(stage, predeclared)
    stands = configurations(judged, stage.control) if selection_version(predeclared) == 1 else outcome_configurations(stage, judged)
    distinct = [n for n in judged if stands[n] == n and n != stage.control]
    th = predeclared["thresholds"]

    def gain(n, k):
        g = judged[n]["primary"][k]["gain"]
        return -math.inf if g is None else g

    def best(names, *keys):
        return sorted(names, key=lambda n: (*(-gain(n, k) for k in keys), nearness(judged[n]["overrides"])))

    promising = [n for n in distinct if judged[n]["promising"]]
    short, why = [], {}
    for k in ("half_farm", "reach_500", "reach_200"):
        top = next(iter(best([n for n in promising if gain(n, k) > 0], k)), None)
        if top and top not in short and len(short) < th["shortlist_most"]:
            short.append(top)
            why[top] = f"promising: the largest median gain in {MEASURES[k][0].lower()}"
    for n in best(promising, "reach_500", "reach_200", "half_farm"):
        if n not in short and len(short) < th["shortlist_most"]:
            short.append(n)
            why[n] = "promising: next in the order of the primary measures"
    if len(promising) < th["shortlist_least"]:
        for n in best([n for n in distinct if judged[n]["guarded"] and n not in short], "reach_500", "reach_200", "half_farm"):
            if len(short) >= th["shortlist_least"]:
                break
            short.append(n)
            why[n] = "exploratory: it did not meet the rule"
    rest = [n for n in distinct if n not in short]
    if rest:
        contrast = sorted(rest, key=lambda n: (gain(n, "reach_500"), gain(n, "reach_200"), nearness(judged[n]["overrides"])))[0]
    else:
        contrast = next((n for n, o in stage.overrides.items() if o == {"sow_people": 12, "split_crowding": 1.0}), None)
    return {"judged": judged, "stands": stands, "shortlist": short, "why": why, "contrast": contrast}


def repeats(screen, later, arm, measure, need_better, predeclared):
    """Whether a later stage saw what the screen saw: same sign, at least half the size, enough seeds better."""
    rule = next(r for r in predeclared["primary"] if r["id"] == measure)
    sign = -1 if rule["better"] == "lower" else 1
    first, then = screen.summary(arm, measure), later.summary(arm, measure)
    a = None if first["diff"] is None else sign * first["diff"]
    b = None if then["diff"] is None else sign * then["diff"]
    return {"screen": first["diff"], "diff": then["diff"], "better": then["better"], "n": then["n"],
            "repeats": a is not None and b is not None and a > 0 and b >= a / 2 - 1e-12 and then["better"] >= need_better}


def guard_share(stage, arm, predeclared):
    failed, _ = guardrails(stage, arm, guard_limits(predeclared), predeclared["thresholds"]["collapse_population_ratio"])
    return sum(not v for v in failed.values()), len(failed)


def moved(screen, predeclared, arm):
    """The primary measures the screen saw move the wanted way by at least the threshold."""
    judged = judge(screen, predeclared)[arm]["primary"]
    return [r["id"] for r in predeclared["primary"] if (judged[r["id"]]["gain"] or 0) >= r["threshold"] - 1e-12]


def collapsed(stage, arm, predeclared):
    """The seeds where an arm ends below the collapse ratio of its control's people."""
    return guardrails(stage, arm, guard_limits(predeclared), predeclared["thresholds"]["collapse_population_ratio"])[1]


def graduate(screen, retest, laconia, shortlist, predeclared):
    """Stage A and B per shortlisted arm: 80% and 5 of 6 seeds within the guardrails; 16 of 24 and 4 of 6 better.
    Under selection version 2, a collapse in either stage also fails the arm, whatever the guardrails' share."""
    out = {}
    for arm in shortlist:
        guard_a, guard_b = guard_share(retest, arm, predeclared), guard_share(laconia, arm, predeclared)
        by = {k: {"a": repeats(screen, retest, arm, k, 16, predeclared), "b": repeats(screen, laconia, arm, k, 4, predeclared)}
              for k in moved(screen, predeclared, arm)}
        passed = [k for k, v in by.items() if v["a"]["repeats"] and v["b"]["repeats"]]
        graduates = bool(passed) and guard_a[0] >= 0.8 * guard_a[1] and guard_b[0] >= 5
        if selection_version(predeclared) == 2:
            graduates = graduates and not collapsed(retest, arm, predeclared) and not collapsed(laconia, arm, predeclared)
        out[arm] = {"guard_a": guard_a, "guard_b": guard_b, "measures": by, "graduates_on": passed, "graduates": graduates}
    return out


def transfer(screen, full, graduated, predeclared):
    """Stage C: whether what an arm graduated on holds on the game's own planet. Under selection version 2, a
    collapse there fails every measure."""
    out = {}
    for arm, g in graduated.items():
        if not g["graduates"]:
            continue
        guard = guard_share(full, arm, predeclared)
        held = selection_version(predeclared) == 2 and bool(collapsed(full, arm, predeclared))
        by = {k: repeats(screen, full, arm, k, 4, predeclared) for k in g["graduates_on"]}
        out[arm] = {"guard": guard, "measures": by, "transfers": {k: v["repeats"] and guard[0] >= 5 and not held for k, v in by.items()}}
    return out


def funnel(stages, predeclared):
    screen = stages["screen"]
    out = choose(screen, predeclared)
    if "retest" in stages and "laconia" in stages:
        out["graduation"] = graduate(screen, stages["retest"], stages["laconia"], out["shortlist"], predeclared)
        if "full" in stages:
            out["transfer"] = transfer(screen, stages["full"], out["graduation"], predeclared)
    return out


# --- The controls against the baseline ----------------------------------------------------------------

def reference(stage):
    """Each control's state hashes against baseline runs of the same seed, grid and platform: (matched, compared)."""
    ref = stage.c.get("control_reference")
    if not ref or not ref.get("campaign"):
        return None
    station = stage.station
    base = station.campaign(ref["campaign"])
    if protocol.digest(base) != ref["manifest_sha256"]:
        raise research.Refused(f"{ref['campaign']} is not the campaign the control reference names")
    if base["build"]["platform"] != stage.platform:
        return None
    theirs = {}
    for row in station.rows(base):
        metrics = (row["result"] or {}).get("metrics")
        if row["arm"] == ref["arm"] and metrics and row["unit"]["config"]["grid_level"] == stage.grid:
            theirs[row["unit"]["seed"]] = dict(zip((s["year"] for s in metrics["samples"]), metrics["state_hashes"]))
    matched = compared = 0
    for seed in stage.seeds:
        result = stage.results[stage.control, seed]["result"]
        metrics = (result or {}).get("metrics")
        if not metrics or seed not in theirs:
            continue
        mine = dict(zip((s["year"] for s in metrics["samples"]), metrics["state_hashes"]))
        shared = set(mine) & set(theirs[seed])
        compared += 1
        matched += bool(shared) and all(mine[y] == theirs[seed][y] for y in shared)
    return matched, compared


# --- The stages --------------------------------------------------------------------------------------

# Each stage after the screen, with what its own rules say of it. A campaign fills a stage only if its manifest is
# the plan those rules produce for that stage; the argument it was given says nothing.
STAGE_RULE = {"retest": "stage_a", "laconia": "stage_b", "full": "stage_c"}
STAGE_GRID = {"retest": 6, "laconia": 6, "full": 8}
STAGE_PLATFORM = {"retest": campaign.LINUX, "laconia": "windows-x86_64", "full": "windows-x86_64"}
HORIZON_YEARS, SAMPLE_EVERY_YEARS = 500, 25


def panel_of(seeds):
    """A seed panel as declared (a list, or {from, count}) and as a manifest holds it: the list."""
    return list(range(seeds["from"], seeds["from"] + seeds["count"])) if isinstance(seeds, dict) else list(seeds)


def declared_fields(plan):
    """What a stage's manifest holds of its plan, as declare writes it: seeds and arms expanded."""
    panel = panel_of(plan["seeds"]["panel"])
    out = {k: plan[k] for k in ("campaign_id", "question", "design_direction", "world", "limits", "predeclared",
                                "control_reference", "targets", "earlier_evidence", "stop_rules", "notes")}
    out["seeds"] = {"panel": panel}
    out["arms"] = [{**arm, "repeat": arm.get("repeat", 1), "seeds": panel} for arm in plan["arms"]]
    return out


def declared_as(stage, key, screen, plan):
    """Raises unless `stage` is the campaign the screen's rules declare for `key`: the same plan, arms, overrides,
    grid, seeds, horizon, limits and text, on the platform that stage runs on, and built from the screen's own
    simulation rules. (A platform may need its own binary; the source and the rules are the same.)"""
    if stage.c["build"]["platform"] != STAGE_PLATFORM[key]:
        raise research.Refused(f"{stage.id} runs on {stage.c['build']['platform']}; stage {key} runs on {STAGE_PLATFORM[key]}")
    frozen = ("commit", "objects")
    if {k: stage.c["rules"][k] for k in frozen} != {k: screen.c["rules"][k] for k in frozen} \
            or stage.c["build"]["commit"] != screen.c["build"]["commit"]:
        raise research.Refused(f"{stage.id} was built from other simulation rules than {screen.id}")
    want = declared_fields(plan)
    differ = [k for k in want if stage.c.get(k) != want[k]]
    if differ:
        raise research.Refused(f"{stage.id} is not stage {key} of {screen.id} as its rules declare it: differs in {', '.join(differ)}")


# --- The next stage's plan ----------------------------------------------------------------------------

def plan_next(stages, stage, build, predeclared):
    """The plan of stage A, B or C: the arms the rules picked, with their seeds, limits and why."""
    screen = stages["screen"]
    chosen = choose(screen, predeclared)
    names = [n for n in (*chosen["shortlist"], chosen["contrast"]) if n]
    why = {**chosen["why"], chosen["contrast"]: "contrast: the smallest gain in land lived in by year 500 of the rest"}
    if stage == "full":
        graduated = graduate(screen, stages["retest"], stages["laconia"], chosen["shortlist"], predeclared)
        names = [n for n, g in graduated.items() if g["graduates"]]
        if not names:
            return None
        why = {n: "graduated on " + ", ".join(graduated[n]["graduates_on"]) for n in names}
        names.append(chosen["contrast"])
        why[chosen["contrast"]] = "contrast"
    said = {"retest": predeclared["stage_a"], "laconia": predeclared["stage_b"], "full": predeclared["stage_c"]}[stage]
    seeds = said["seeds"]
    source = screen.c
    arms = [{"name": n, "purpose": "The game's own rules." if n == screen.control else why[n][0].upper() + why[n][1:] + ".",
             "grid_level": STAGE_GRID[stage], "horizon_years": HORIZON_YEARS, "sample_every_years": SAMPLE_EVERY_YEARS, "seeds": ["panel"],
             "overrides": screen.overrides[n]} for n in [screen.control, *names]]
    reference_to = {"retest": source["control_reference"], "laconia": {"campaign": None, "says":
                    "Laconia's controls are compared with Laconia's arms alone. The same runner without overrides repeated "
                    "the unchanged Windows runner's state hashes before the campaign was declared."},
                    "full": {"campaign": None, "says": "Laconia's full-resolution controls are compared with Laconia's arms alone."}}[stage]
    plan = {
        "campaign_id": {"retest": "retest-1", "laconia": "laconia-1", "full": "full-1"}[stage],
        "question": {"retest": "Do the screen's choices do the same on 24 other worlds?",
                     "laconia": "Do they do the same on another machine and platform, against its own controls?",
                     "full": "Do they do the same on the game's own planet?"}[stage],
        "design_direction": source["design_direction"], "rules_commit": build, "build_commit": build,
        "world": source["world"],
        "limits": said.get("limits") or source["limits"],
        "seeds": {"panel": seeds},
        "arms": arms,
        "predeclared": {"screen": screen.id, "screen_manifest_sha256": protocol.digest(source), "stage": said["says"],
                        "why": why, "rules": "The screen's manifest holds them; nothing here changes one."},
        "control_reference": reference_to,
        "targets": [], "earlier_evidence": {"screen": screen.id}, "stop_rules": source["stop_rules"],
        "notes": source["notes"],
    }
    if stage != "retest":
        plan["platform"] = STAGE_PLATFORM[stage]
    return plan


# --- The page -----------------------------------------------------------------------------------------

def show(v, unit, difference=False):
    if v is None:
        return "–"
    if unit == "share":
        if difference:
            return f"{'+' if v > 0 else ''}{v * 100:.1f} pts" if abs(v) >= 0.0005 else "0"
        return f.num(v, "share")
    text = f.num(v)
    return f"+{text}" if difference and v > 0 else "0" if difference and v == 0 else text


class Page:
    def __init__(self, stages, predeclared, params, words):
        self.stages, self.pre, self.params, self.words = stages, predeclared, params, words
        self.screen = stages["screen"]
        self.funnel = funnel(stages, predeclared)
        # The arms that went on (there is no contrast where every arm repeats the control).
        self.picked = [n for n in (*self.funnel["shortlist"], self.funnel["contrast"]) if n]

    # Numbers inside the findings' words: {{stage | arm | measure | what}}
    def look_up(self, asked):
        parts = [p.strip() for p in asked.split("|")]
        if len(parts) != 4 or parts[0] not in self.stages or parts[1] not in self.stages[parts[0]].values or parts[2] not in MEASURES:
            raise protocol.Invalid(f"a finding asks for {asked!r}")
        stage, arm, measure, what = self.stages[parts[0]], parts[1], parts[2], parts[3]
        s, unit = stage.summary(arm, measure), MEASURES[measure][1]
        if what == "better":
            return f"{s['better']} of {s['n']}"
        if what == "worse":
            return f"{s['worse']} of {s['n']}"
        if what in ("arm", "control"):
            return show(s[what], unit)
        if what == "diff":
            return show(s["diff"], unit, True)
        if what == "range":
            return f"{show(s['low'], unit, True)} to {show(s['high'], unit, True)}"
        raise protocol.Invalid(f"a finding asks for {asked!r}")

    def fill(self, words):
        words = re.sub(r"\{\{(.+?)\}\}", lambda m: self.look_up(m[1]), words)
        words = re.sub(r"`(.+?)`", r"<code>\1</code>", esc(words))
        return Raw(re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", words))

    def paras(self, key):
        return "".join(f"<p>{self.fill(p)}</p>" for p in self.words.get(key, ()))

    def bullets(self, key):
        return "<ul>" + "".join(f"<li>{self.fill(p)}</li>" for p in self.words.get(key, ())) + "</ul>"

    def name(self, arm):
        o = self.screen.overrides[arm]
        return f"sow {o['sow_people']:g} × · split {o['split_crowding']:g}"

    def parameters(self):
        rows = []
        for key, constant, why in (("sow_people", "kSowPeople", "Ask more of the fields before a village sows, so that farming waits until land is scarcer."),
                                   ("split_crowding", "kSplitCrowding", "Send settlers out before a place is full, so that people spread sooner.")):
            found = next(p for p in self.params if p["name"] == constant)
            original = protocol.CONTROL[key]
            tried = sorted({o[key] for o in self.screen.overrides.values()}, key=lambda v: abs(v - original))
            effective = set()
            for stage in self.stages.values():
                for row in stage.rows:
                    said = ((row["result"] or {}).get("metrics") or {}).get("rules")
                    if said:
                        effective.add(said[key])
            rows.append([Raw(f"<code>{key}</code><small>{esc(constant)}, {esc(found['file'].rsplit('/', 1)[-1])}:{found['line']}</small>"),
                         f"{original:g}", ", ".join(f"{v:g}" for v in tried),
                         ", ".join(f"{(v / original - 1) * 100:+.0f}%" if v != original else "0%" for v in tried),
                         ", ".join(f"{v:g}" for v in sorted(effective, key=lambda v: abs(v - original))), why])
        return f.table(["Parameter", "The game's value", "Tried", "Change", "Effective, as the runs reported it", "Why"], rows)

    def heat(self, measure, stage=None):
        """The 4 × 4 design: the median paired difference, seeds better, and the range over seeds."""
        stage = stage or self.screen
        label, unit, better = MEASURES[measure]
        sows = sorted({o["sow_people"] for o in stage.overrides.values()})
        splits = sorted({o["split_crowding"] for o in stage.overrides.values()}, reverse=True)
        summaries = {(o["sow_people"], o["split_crowding"]): (n, stage.summary(n, measure)) for n, o in stage.overrides.items()}
        most = max((abs(s["diff"]) for _, s in summaries.values() if s["diff"] is not None), default=0) or 1
        head = "".join(f"<th>split {v:g}</th>" for v in splits)
        body = []
        for sow in sows:
            cells = []
            for split in splits:
                if (sow, split) not in summaries:
                    cells.append('<td class="cell">not run</td>')
                    continue
                name, s = summaries[sow, split]
                if name == stage.control:
                    cells.append(f'<td class="cell control"><b>control</b><small>{esc(show(s["control"], unit))}</small></td>')
                    continue
                if s["diff"] is None:
                    cells.append('<td class="cell">–</td>')
                    continue
                strength = round(70 * abs(s["diff"]) / most)
                hue = "--plain" if better is None else "--better" if (s["diff"] > 0) == (better == "higher") else "--worse"
                count = f"{s['better']} of {s['n']} better" if better else f"{sum(d > 0 for d in stage.diffs(name, measure).values())} of {s['n']} higher"
                cells.append(f'<td class="cell" style="background:color-mix(in srgb, var({hue}) {strength if s["diff"] else 0}%, var(--card))">'
                             f'<b>{esc(show(s["diff"], unit, True))}</b><small>{esc(count)}</small>'
                             f'<small>{esc(show(s["low"], unit, True))} to {esc(show(s["high"], unit, True))}</small></td>')
            body.append(f"<tr><th>sow {sow:g} ×</th>{''.join(cells)}</tr>")
        return (f'<figure><figcaption><b>{esc(label)}</b><span>Median paired difference from the control, {len(stage.seeds)} seeds.</span></figcaption>'
                f'<div class="scroll"><table class="heat"><thead><tr><th></th>{head}</tr></thead><tbody>{"".join(body)}</tbody></table></div></figure>')

    def judged_table(self):
        judged, stands = self.funnel["judged"], self.funnel["stands"]
        rows = []
        for name, j in judged.items():
            if name == self.screen.control:
                continue
            if name in self.funnel["shortlist"]:
                status = self.funnel["why"][name]
            elif name == self.funnel["contrast"]:
                status = "contrast"
            elif stands[name] != name:
                status = "repeats the control" if stands[name] == self.screen.control else f"repeats {stands[name]}"
            else:
                status = "promising, not listed" if j["promising"] else "did not meet the rule"
            primary = [f"{show(j['primary'][k]['diff'], MEASURES[k][1], True)} ({j['primary'][k]['better']}/{j['primary'][k]['n']})" for k in PRIMARY]
            failed = sorted({x for v in j["failed"].values() for x in v})
            rows.append([Raw(f"<b>{esc(name)}</b><small>{esc(self.name(name))}</small>"), *primary,
                         f"{j['guard_passed']} of {j['guard_of']}" + (f" (fails: {', '.join(failed)})" if failed else ""), status])
        return f.table(["Arm", "Half farming, years later", "Reach at 200", "Reach at 500", "Within guardrails", "By the rules"], rows, (1, 2, 3))

    def stage_table(self, key):
        """The shortlist and the contrast on a later stage, beside the screen."""
        stage = self.stages[key]
        rows = []
        for name in stage.overrides:
            if name == stage.control:
                continue
            for k in PRIMARY:
                first, then = self.screen.summary(name, k), stage.summary(name, k)
                passed, of = guard_share(stage, name, self.pre)
                unit = MEASURES[k][1]
                rows.append([Raw(f"<b>{esc(name)}</b><small>{esc(self.name(name))}</small>"), MEASURES[k][0], show(first["diff"], unit, True),
                             show(then["diff"], unit, True), f"{show(then['low'], unit, True)} to {show(then['high'], unit, True)}",
                             f"{then['better']} of {then['n']}", f"{passed} of {of}"])
        return f.table(["Arm", "Measure", "Screen", "Here", "Range over seeds", "Seeds better", "Within guardrails"], rows, (2, 3))

    def verdicts(self):
        out = []
        g = self.funnel.get("graduation")
        if g:
            rows = []
            for name, v in g.items():
                by = "; ".join(f"{MEASURES[k][0]}: A {'holds' if m['a']['repeats'] else 'fails'} ({show(m['a']['diff'], MEASURES[k][1], True)}, {m['a']['better']}/{m['a']['n']}), "
                               f"B {'holds' if m['b']['repeats'] else 'fails'} ({show(m['b']['diff'], MEASURES[k][1], True)}, {m['b']['better']}/{m['b']['n']})"
                               for k, m in v["measures"].items()) or "no primary measure moved by the threshold in the screen"
                rows.append([name, by, f"{v['guard_a'][0]} of {v['guard_a'][1]}; {v['guard_b'][0]} of {v['guard_b'][1]}",
                             "goes to Level 8" if v["graduates"] else "stops here"])
            out.append("<h3>Who goes to the game's own planet</h3>" + f.table(["Arm", "Repeatability", "Within guardrails, A; B", "Verdict"], rows))
        t = self.funnel.get("transfer")
        if t:
            rows = [[name, MEASURES[k][0], show(m["screen"], MEASURES[k][1], True), show(m["diff"], MEASURES[k][1], True), f"{m['better']} of {m['n']}",
                     f"{v['guard'][0]} of {v['guard'][1]}", "transfers" if v["transfers"][k] else "does not transfer"]
                    for name, v in t.items() for k, m in v["measures"].items()]
            out.append("<h3>Whether it carries to Level 8</h3>" + f.table(["Arm", "Measure", "Level 6 screen", "Level 8", "Seeds better", "Within guardrails", "Verdict"], rows, (2, 3)))
        return "".join(out)

    def order_table(self):
        """The order of the arms by median difference, coarse against full."""
        if "full" not in self.stages:
            return ""
        full = self.stages["full"]
        names = [n for n in full.overrides if n != full.control]
        rows = []
        for k in PRIMARY:
            def order(stage, k=k):
                sign = -1 if MEASURES[k][2] == "lower" else 1
                tied = {}  # arms whose figure reads the same are not put in an order
                for n in names:
                    d = stage.summary(n, k)["diff"]
                    tied.setdefault((-math.inf if d is None else sign * d, show(d, MEASURES[k][1], True)), []).append(n)
                return " > ".join(f"{' = '.join(tied[key])} ({key[1]})" for key in sorted(tied, key=lambda key: -key[0]))
            rows.append([MEASURES[k][0], order(self.screen), order(full)])
        return "<h3>Order of the arms</h3>" + f.table(["Measure", "Level 6 screen", "Level 8"], rows)

    def shape_table(self):
        """Delay or a different history: when the transition begins, how long it takes, and what came before it."""
        out = []
        for key, stage in self.stages.items():
            names = [stage.control, *[n for n in self.picked if n in stage.overrides]]
            rows = []
            for name in names:
                v = stage.values[name].values()
                row = [name]
                for m in ("first_farm", "farm_tenth", "half_farm", "farm_nine_tenths", "transition", "reach_before_farm", "mobile_100", "settled_wild_200"):
                    values = [x[m] for x in v if x[m] is not None]
                    row.append(show(f.median(values), MEASURES[m][1]) if values else "–")
                rows.append(row)
            out.append(f"<h4>{esc(STAGE_NAMES[key])}</h4>" + f.table(
                ["Arm (medians over seeds)", "First farming", "A tenth farm", "Half farm", "Nine tenths", "Tenth to nine tenths",
                 "Reach by half farming", "Mobile, year 100", "Settled without farming, year 200"], rows, range(1, 9)))
        return "".join(out)

    def all_measures(self):
        out = []
        for key, stage in self.stages.items():
            names = [stage.control, *[n for n in self.picked if n in stage.overrides]]
            rows = []
            for m, (label, unit, _) in MEASURES.items():
                row = [label]
                for name in names:
                    values = [x[m] for x in stage.values[name].values() if x[m] is not None]
                    cell = show(f.median(values), unit) if values else "–"
                    if name != stage.control and values:
                        cell = f"{cell} ({show(stage.summary(name, m)['diff'], unit, True)})"
                    row.append(cell)
                rows.append(row)
            out.append(f"<h4>{esc(STAGE_NAMES[key])}</h4>" + f.table(["Median (paired difference)", *names], rows, range(1, len(names) + 1)))
        return "".join(out)

    def outliers(self):
        """For each arm that went on, the worlds it helped and hurt most."""
        rows = []
        for name in self.picked:
            for k in PRIMARY:
                d = self.screen.diffs(name, k)
                if not d or not any(d.values()):
                    continue
                sign = -1 if MEASURES[k][2] == "lower" else 1
                for words, seed in (("helped most", max(d, key=lambda s: sign * d[s])), ("helped least", min(d, key=lambda s: sign * d[s]))):
                    v, c = self.screen.values[name][seed], self.screen.values[self.screen.control][seed]
                    rows.append([name, MEASURES[k][0], words, Raw(f'<button class="pick" data-arm="{esc(name)}" data-seed="{seed}">World {seed}</button>'),
                                 show(d[seed], MEASURES[k][1], True), f"{show(c['population_500'], 'people')} → {show(v['population_500'], 'people')}",
                                 f"{show(c['inhabited_500'], 'regions')} → {show(v['inhabited_500'], 'regions')}",
                                 f"{show(c['peoples_500'], 'peoples')} → {show(v['peoples_500'], 'peoples')}"])
        return f.table(["Arm", "Measure", "", "World", "Difference", "People at 500", "Regions lived in", "Peoples"], rows, (4,))

    def platforms(self):
        if "laconia" not in self.stages:
            return ""
        a, b = self.screen, self.stages["laconia"]
        rows = []
        for m in ("half_farm", "reach_500", "population_500", "inhabited_500", "peoples_500", "villages_500"):
            label, unit, _ = MEASURES[m]
            gaps, shared = [], 0
            for name in b.overrides:
                for seed in b.seeds:
                    x, y = a.values[name].get(seed, {}).get(m), b.values[name][seed][m]
                    if x is None or y is None:
                        continue
                    shared += 1
                    gaps.append(abs(x - y) / max(abs(x), abs(y), 1e-9))
            same = sum(g == 0 for g in gaps)
            rows.append([label, shared, same, f.num(f.median(gaps), "share") if gaps else "–", f.num(max(gaps), "share") if gaps else "–"])
        hashes = sum(a.values[n].get(s, {}).get("hash") == b.values[n][s]["hash"] for n in b.overrides for s in b.seeds)
        total = sum(len(b.values[n]) for n in b.overrides)
        return (f.table(["Figure, the same arm and seed on Tachi and on Laconia", "Runs", "Equal", "Median gap", "Largest gap"], rows, (1, 2, 3, 4))
                + f'<p class="note">Final state hashes equal in {hashes} of {total} runs. Differences are never taken across platforms.</p>')

    def costs(self):
        rows = []
        for key, stage in self.stages.items():
            res = [r["result"]["resources"] for r in stage.rows if r["result"] and r["result"].get("metrics")]
            years = [r["result"]["progress_years"] for r in stage.rows if r["result"] and r["result"].get("metrics")]
            temps = [x["max_temperature_c"] for x in res if x.get("max_temperature_c") is not None]
            ref = reference(stage)
            rows.append([STAGE_NAMES[key], Raw(f"<code>{esc(stage.id)}</code>"), len(stage.rows),
                         ", ".join(f"{n} {s}" for s, n in sorted(stage.counts.items())), f"{min(years)}–{max(years)}" if years else "–",
                         f"{sum(x['cpu_s'] for x in res) / 60:.1f}", f"{max((x['cpu_s'] for x in res), default=0):.0f}",
                         f"{max((x['peak_memory_mb'] for x in res), default=0):.0f}", f"{max(temps):.0f}" if temps else "not read",
                         "–" if ref is None else f"{ref[0]} of {ref[1]}"])
        return f.table(["Stage", "Campaign", "Jobs", "Outcomes", "Years measured", "CPU minutes", "Longest job, CPU s", "Most memory, MB", "Hottest, °C",
                        "Controls equal to baseline-1"], rows, (2, 5, 6, 7, 8))

    def units(self):
        rows = []
        for key, stage in self.stages.items():
            for r in stage.rows:
                result, state = r["result"], r["state"]
                metrics = (result or {}).get("metrics") or {}
                rows.append([r["unit"]["work_unit_id"], state["state"] if state else "not run", result["progress_years"] if metrics else None,
                             (state or {}).get("reason"), Raw(f"<code>{esc(metrics.get('state_hash', '–'))}</code>"),
                             Raw(f"<code>{esc(result['checksum'][:16])}</code>") if result else "–"])
        return f.table(["Unit", "Outcome", "Measured to", "Reason", "State hash", "Checksum"], rows, (2,))

    def data(self):
        """What the page draws: trajectories and paired differences for every arm, maps for those that went on."""
        screen = self.screen
        tracks, diffs, places, index, maps = {}, {}, [], {}, {}
        for key, stage in self.stages.items():
            tracks[key] = {}
            for name in stage.overrides:
                tracks[key][name] = {}
                for seed in stage.seeds:
                    metrics = (stage.results[name, seed]["result"] or {}).get("metrics")
                    if not metrics:
                        continue
                    samples = flat_samples(metrics)
                    tracks[key][name][seed] = {"y": list(samples), **{t: [None if v is None else round(v, 4) for v in map(fn, samples.values())]
                                                                      for t, (_, _, fn) in TRACKS.items()}}
            diffs[key] = {name: {m: {s: round(d, 6) for s, d in stage.diffs(name, m).items()} for m in MEASURES}
                          for name in stage.overrides if name != stage.control}
        for key in ("screen", "full"):
            stage = self.stages.get(key)
            if not stage:
                continue
            for name in stage.overrides:
                if name not in (stage.control, *self.picked):
                    continue
                for seed in stage.seeds:
                    result = stage.results[name, seed]["result"]
                    metrics = (result or {}).get("metrics")
                    if not metrics:
                        continue
                    row = []
                    for r, opened in zip(metrics["history"]["regions"], metrics["screening"]["opened"]):
                        lat, lon, reach, counts, first = r[:5]
                        if (first is None and opened is None and reach > 1) or not (counts or first is not None):
                            continue
                        if (lat, lon) not in index:
                            index[lat, lon] = len(places)
                            places.append([lat, lon])
                        row += [index[lat, lon], reach, -1 if first is None else first, -1 if opened is None else opened]
                    maps[f"{key}|{name}|{seed}"] = {"r": row, "to": result["progress_years"]}
        return {"tracks": tracks, "diffs": diffs, "places": places, "maps": maps, "names": {n: self.name(n) for n in screen.overrides},
                "control": screen.control, "picked": self.picked,
                "arms": {n: [o["sow_people"], o["split_crowding"]] for n, o in screen.overrides.items()},
                "measures": {m: {"label": l, "unit": u, "better": b} for m, (l, u, b) in MEASURES.items()},
                "series": {t: {"label": l, "unit": u} for t, (l, u, _) in TRACKS.items()},
                "thresholds": {r["id"]: r["threshold"] for r in self.pre["primary"]}, "stages": {k: STAGE_NAMES[k] for k in self.stages}}

    def html(self):
        w, screen = self.words, self.screen
        tiles = "".join(f"<div><b>{self.fill(t['value'])}</b><span>{self.fill(t['says'])}</span></div>" for t in w.get("tiles", ()))
        secondary = ("farm_tenth", "transition", "reach_before_farm", "mobile_200", "settled_wild_500", "inhabited_500", "frontier_500",
                     "peoples_500", "unlike_500", "size_median_500", "largest_share_500", "population_500", "hunger", "worst_fall", "water_short_500", "cpu_s")
        heats = f'<div class="grid2">{"".join(self.heat(m) for m in PRIMARY)}</div>'
        more = f'<div class="grid2">{"".join(self.heat(m) for m in secondary)}</div>'
        pre = self.pre
        rules = ("<details><summary>The rules, as declared before any result</summary><h4>Primary measures</h4>"
                 + f.table(["Measure", "From", "Wanted", "Threshold"], [[r["says"], r["from"], r["better"], f"{r['threshold']:g} {r['unit']}"] for r in pre["primary"]])
                 + "<h4>Guardrails</h4>" + f.table(["Guardrail", "Rule"], [[g["says"], g["rule"]] for g in pre["guardrails"]])
                 + "<h4>Judging</h4>" + f.table(["Term", "Meaning"], [[k, v] for k, v in pre["judging"].items()])
                 + f"<p>{esc(pre['graduation'])}</p><p>{esc(pre['stage_c']['transfers'])}</p><h4>Expected, and already known</h4><ul>"
                 + "".join(f"<li>{esc(x)}</li>" for x in [*pre["expectations"], *pre["known_before_declaring"]]) + "</ul></details>")
        later = ""
        for key in ("retest", "laconia", "full"):
            if key in self.stages:
                later += f"<h3>{esc(STAGE_NAMES[key])}</h3>{self.paras(key)}{self.stage_table(key)}"
        sections = [
            ("Answer", "answer", f'<p class="lead">{self.fill(w["lead"])}</p><div class="tiles">{tiles}</div>{self.paras("answer")}'),
            ("Parameters", "parameters", self.paras("parameters") + self.parameters()),
            ("The screen", "screen", self.paras("screen") + heats + "<h3>Every arm, judged</h3>" + self.judged_table() + rules
             + "<h3>What else changed</h3>" + self.paras("tradeoffs") + more),
            ("Seed by seed", "pairs", self.paras("pairs") + '<div class="mapbar"><label>Measure <select id="dmeasure"></select></label>'
             '<label>Stage <select id="dstage"></select></label></div><div id="dots"></div>'),
            ("Trajectories", "trajectories", self.paras("trajectories") + '<div class="mapbar"><label>Figure <select id="tfigure"></select></label>'
             '<label>Stage <select id="tstage"></select></label></div><div id="panels" class="panels"></div>'),
            ("Delay or change", "shape", self.paras("shape") + self.shape_table()),
            ("Maps", "maps", self.paras("maps") + '<div class="mapbar"><label>Stage <select id="mstage"></select></label><label>World <select id="mseed"></select></label>'
             '<label>Arm <select id="marm"></select></label><label>Year <select id="myear"><option>200</option><option selected>500</option></select></label></div>'
             '<div class="pair"><div><h4 id="mleft"></h4><canvas id="map0"></canvas><p class="note" id="msay0"></p></div>'
             '<div><h4 id="mright"></h4><canvas id="map1"></canvas><p class="note" id="msay1"></p></div></div><div class="maplegend" id="maplegend"></div>'
             "<h3>Unusual worlds</h3>" + self.outliers()),
            ("The funnel", "funnel", self.paras("funnel") + later + self.verdicts() + self.order_table()),
            ("Platforms", "platforms", self.paras("platforms") + self.platforms()),
            ("Every measure", "measures", self.all_measures()),
            ("Coverage and cost", "cost", self.paras("cost") + self.costs()),
            ("Limits", "limits", self.bullets("limits")),
            ("What to try next", "next", self.paras("next") + self.bullets("next_list")),
            ("Evidence", "evidence", self.paras("evidence") + f.table(["Campaign", "Declared", "Manifest SHA-256", "Build"], [
                [Raw(f"<code>{esc(s.id)}</code>"), s.c["declared"], Raw(f"<code>{protocol.digest(s.c)}</code>"),
                 Raw(f"<code>{esc(s.c['build']['commit'])}</code><small>{esc(s.c['build']['platform'])}, {esc(s.c['build']['compiler'])}</small>")]
                for s in self.stages.values()]) + f"<details><summary>Every work unit</summary>{self.units()}</details>"),
        ]
        nav = "".join(f'<a href="#{i}">{esc(t)}</a>' for t, i, _ in sections)
        body = "".join(f'<section id="{i}"><h2>{esc(t)}</h2>{b}</section>' for t, i, b in sections)
        with open(os.path.join(HERE, "report.html"), encoding="utf-8") as file:
            style = re.search(r"<style>(.*?)</style>", file.read(), re.S)[1]  # one look for both reports
        with open(os.path.join(HERE, "screening.html"), encoding="utf-8") as file:
            page = file.read()
        total = sum(len(s.rows) for s in self.stages.values())
        data = json.dumps(self.data(), separators=(",", ":"))
        return (page.replace("@STYLE@", style).replace("@TITLE@", esc(w["title"])).replace("@UNDER@", esc(w["under"].format(total=total)))
                .replace("@NAV@", nav).replace("@BODY@", body).replace("@DATA@", data.replace("</", "<\\/")))


STAGE_NAMES = {"screen": "Screen: Tachi, Level 6, 6 seeds", "retest": "Stage A: Tachi, Level 6, 24 other seeds",
               "laconia": "Stage B: Laconia, Level 6, 6 seeds", "full": "Stage C: Laconia, Level 8, 6 seeds"}


def paired_csv(stages, out):
    text = io.StringIO()
    w = csv.writer(text, lineterminator="\n")
    w.writerow(["stage", "campaign", "arm", "sow_people", "split_crowding", "seed", "measure", "value", "control", "difference"])
    for key, stage in stages.items():
        for name, o in stage.overrides.items():
            for m in MEASURES:
                for seed, (a, b) in stage.pairs(name, m).items():
                    w.writerow([key, stage.id, name, o["sow_people"], o["split_crowding"], seed, m, a, b, a - b])
    with open(os.path.join(out, "paired.csv"), "w", encoding="utf-8", newline="") as file:
        file.write(text.getvalue())


def load(station, args):
    screen = Stage(station, args.id)
    pre = screen.c.get("predeclared") or {}
    if "primary" not in pre:
        raise research.Refused(f"{args.id} holds no rules to judge by")
    given = {key: getattr(args, key) for key in STAGE_RULE if getattr(args, key, None)}
    ids = [args.id, *given.values()]
    if len(set(ids)) != len(ids):
        raise research.Refused(f"each campaign fills one stage, and not the screen: {', '.join(ids)}")
    stages = {"screen": screen}
    for key, campaign_id in given.items():
        if key == "full" and not {"retest", "laconia"} <= stages.keys():
            raise research.Refused("stage C follows stages A and B: give both, or neither")
        stage = Stage(station, campaign_id)
        plan = plan_next(stages, key, screen.c["build"]["commit"], pre)
        if plan is None:
            raise research.Refused("nothing graduated, so no stage C is declared")
        declared_as(stage, key, screen, plan)
        stages[key] = stage
    return stages, pre


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--queue", default=research.default_queue())
    verbs = parser.add_subparsers(dest="verb", required=True)
    chosen = verbs.add_parser("choose")
    chosen.add_argument("id")
    plan = verbs.add_parser("plan")
    plan.add_argument("id")
    plan.add_argument("stage", choices=("retest", "laconia", "full"))
    plan.add_argument("--build", required=True)
    report = verbs.add_parser("report")
    report.add_argument("id")
    report.add_argument("--findings", required=True)
    report.add_argument("--out", help="default: the screen's own folder, report/")
    for verb in (chosen, plan, report):
        for key in ("retest", "laconia", "full"):
            verb.add_argument(f"--{key}")
    args = parser.parse_args(argv)
    station = campaign.Station(args.queue)
    try:
        stages, pre = load(station, args)
        if args.verb == "choose":
            out = funnel(stages, pre)
            for name, j in out["judged"].items():
                primary = " ".join(f"{k}={show(j['primary'][k]['diff'], MEASURES[k][1], True)}({j['primary'][k]['better']}/{j['primary'][k]['n']})" for k in PRIMARY)
                print(f"{name:10} {primary} guard {j['guard_passed']}/{j['guard_of']} {'promising' if j['promising'] else ''}"
                      + (f" = {out['stands'][name]}" if out["stands"][name] != name else ""))
            print("shortlist:", ", ".join(f"{n} ({out['why'][n]})" for n in out["shortlist"]))
            print("contrast:", out["contrast"])
            for name, g in out.get("graduation", {}).items():
                print(f"{name}: {'graduates on ' + ', '.join(g['graduates_on']) if g['graduates'] else 'stops'}")
            for name, t in out.get("transfer", {}).items():
                print(f"{name}: " + ", ".join(f"{k} {'transfers' if ok else 'does not transfer'}" for k, ok in t["transfers"].items()))
        elif args.verb == "plan":
            made = plan_next(stages, args.stage, args.build, pre)
            if made is None:
                print("nothing graduated: there is no stage C")
                return 0
            path = os.path.join(HERE, "campaigns", f"{made['campaign_id']}.json")
            with open(path, "x", encoding="utf-8", newline="\n") as file:
                file.write(json.dumps(made, indent=1) + "\n")
            print(f"{path}: {', '.join(a['name'] for a in made['arms'])}")
        else:
            for stage in stages.values():
                ref = reference(stage)
                if ref and ref[0] != ref[1]:
                    raise research.Refused(f"{stage.id}: {ref[1] - ref[0]} controls differ from the baseline: the unchanged rules did not repeat")
            out = args.out or os.path.join(station.folder(args.id), "report")
            os.makedirs(out, exist_ok=True)
            params = parameters.inventory(stages["screen"].c["rules"]["commit"], campaign.ROOT)
            page = Page(stages, pre, params, protocol.read(args.findings))
            text = page.html()
            with open(os.path.join(out, "report.html"), "w", encoding="utf-8", newline="\n") as file:
                file.write(text)
            paired_csv(stages, out)
            summary = {**page.funnel, "judged": {n: {k: v for k, v in j.items() if k != "hashes"} for n, j in page.funnel["judged"].items()}}
            with open(os.path.join(out, "funnel.json"), "w", encoding="utf-8", newline="\n") as file:
                json.dump(summary, file, indent=1)
            for key, stage in stages.items():
                station.export(stage.c, os.path.join(out, stage.id))
            print(f"{os.path.join(out, 'report.html')} ({len(text) / 1e6:.1f} MB), paired.csv, funnel.json, and each campaign's export")
        return 0
    except (research.Refused, protocol.Invalid, OSError, KeyError, ValueError) as error:
        print(f"screening: {type(error).__name__}: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
