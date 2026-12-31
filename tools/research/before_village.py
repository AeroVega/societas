"""Phase 6, Before the Village: declare, run and check its panels, and judge them by the declared rules
(campaigns/village-6.txt). Tachi and Laconia have a queue each, so that they can work at the same time.

    before_village.py declare|dispatch|verify <panel>...
    before_village.py judge
"""
import argparse
import json
import time
from pathlib import Path

import campaign
import figures as f
import protocol
import research
import screening

BUILD = "ddd829ea750f8e982b095c20ef72eaba9b77f1d3"
BASE = "4c32aba22b33dc3fd388f52aec148f49950ff1a2"
ARMS = {"control": (0, 0), "rounds": (1, 0), "fission": (0, 1), "both": (1, 1)}
FAMILIAR = list(range(101, 125))
PANELS = {"guard": ("tachi", 6, [1]), "screen": ("tachi", 6, [1, 3, 7, 9, 13, 22]), "pilot": ("laconia", 8, [1, 7]),
          "retest": ("tachi", 6, FAMILIAR), "local": ("laconia", 6, FAMILIAR), "full": ("laconia", 8, FAMILIAR[:8])}
LATER = ("retest", "local", "full")
ROOT = Path(research.default_queue()) / "phase6"
HERE = Path(__file__).resolve().parent


def arms_of(stage):
    """The arms a panel runs: the later ones only those that advanced, with the control."""
    if stage == "guard":
        return ["control"]
    if stage not in LATER:
        return list(ARMS)
    advanced = [d["arm"] for d in judge({s: values_of(checked(s, set())[1]) for s in ("screen", "pilot")}) if d["advances"]]
    if not advanced:
        raise campaign.Refused("no arm advanced: nothing to retest")
    return ["control", *advanced]


def plan(stage):
    worker, level, seeds = PANELS[stage]
    template = protocol.read(HERE / "campaigns" / ("screen-1.json" if level == 6 else "full-1.json"))
    return dict(campaign_id="village-" + stage, rules_commit=BUILD, build_commit=BUILD,
                platform=campaign.LINUX if worker == "tachi" else "windows-x86_64",
                question="Is it early permanent settlement, and not farming itself, that keeps early peoples from living "
                         "across their worlds?",
                world=template["world"], limits=template["limits"], seeds={"panel": seeds},
                design_direction=template["design_direction"], earlier_evidence="plots-screen",
                targets=[], notes=stage, stop_rules=template["stop_rules"],
                predeclared=dict(protocol=6, selection={"version": 2},
                                 criteria=(HERE / "campaigns/village-6.txt").read_text(encoding="utf8").strip()),
                control_reference={"commit": BASE, "campaign": "plots-screen" if level == 6 else "plots-pilot"},
                arms=[dict(name=name, purpose=f"rounds {ARMS[name][0]}, fission {ARMS[name][1]}", seeds=["panel"],
                           grid_level=level, horizon_years=500, sample_every_years=25, repeat=1,
                           overrides={**protocol.MOBILE_CONTROL, "rounds": ARMS[name][0], "fission": ARMS[name][1]})
                      for name in arms_of(stage)])


def station(stage):
    return campaign.Station(ROOT / PANELS[stage][0])


def declared(stage):
    """The panel's station and manifest, refused unless it is this very design on this very build."""
    st, expected = station(stage), plan(stage)
    c = st.campaign(expected["campaign_id"])
    platform = expected["platform"]
    record = st.kept(BUILD, platform)
    identity = protocol.read(Path(st.build(BUILD, platform)) / "identity.json")
    expected["arms"] = [{**arm, "seeds": PANELS[stage][2]} for arm in expected["arms"]]
    for k in ("rules_commit", "build_commit", "platform"):
        del expected[k]
    if (any(c[k] != v for k, v in expected.items()) or c["rules"] != dict(commit=BUILD, objects=campaign.rules_of(BUILD))
            or c["build"] != dict(commit=BUILD, platform=platform, compiler=identity["compiler"], files=record["files"],
                                  source=record["source"])
            or identity["platform"] != platform or identity["commit"] != BUILD or identity["dirty"]
            or identity["protocol_version"] != 6 or record["commit"] != BUILD):
        raise campaign.Refused(f"{c['campaign_id']}: another design or build")
    return st, c


def checked(stage, seen):
    """The panel's manifest and rows: whole, sealed, each run once, on the worker and build it was declared for."""
    st, c = declared(stage)
    worker, cid = PANELS[stage][0], c["campaign_id"]
    counts, errors = st.verify(c)
    if errors or counts != {"completed": len(campaign.units(c))} or not (Path(st.folder(cid)) / "seal.json").is_file():
        raise campaign.Refused(f"{cid}: incomplete or unsealed {counts} {errors[:1]}")
    rows = st.rows(c)
    for row in rows:
        r = row["result"]
        wid = r["work_unit_id"]
        if (wid in seen or r["worker"]["host"].lower() != worker or r["worker"]["guarded"] != (worker == "tachi")
                or r["build"]["compiler"] != c["build"]["compiler"] or r["build"]["commit"] != BUILD or r["build"]["dirty"]
                or r["metrics"]["rules"] != row["unit"]["overrides"]
                or (worker == "tachi" and not 0 < (r["resources"]["max_temperature_c"] or 0) < 80)):
            raise campaign.Refused(f"{wid}: twice, or on another worker, build or rule")
        seen.add(wid)
    return c, rows


def dispatch(stage):
    """Runs a panel once, then seals it. Taking it up again after a stop is a person's decision."""
    if stage != "guard" and PANELS[stage][0] == "tachi":
        checked("guard", set())  # (Tachi's own guarded repeat; Laconia's panels do not wait for it)
    st, c = declared(stage)
    cid = c["campaign_id"]
    if PANELS[stage][0] == "laconia":
        folder = Path(st.build(BUILD, c["build"]["platform"]))
        for name in ("worker.py", "guard.py", "protocol.py", "measures.py"):
            if campaign.file_sha(HERE / name) != c["build"]["files"][name]:
                raise campaign.Refused(f"{name} differs from the kept worker")
        transport = research.local_transport(str(Path(st.root) / "local-worker"), str(folder / "societas_research"),
                                             str(folder / "worn_land.bin"))
    else:
        transport = research.ssh_transport("tachi", "tachi-research", BUILD)
    if any(state for _, state in st.states(c)):
        raise campaign.Refused("already dispatched, inspect before resuming manually")
    start = time.time()
    count, why = st.run(c, transport, say=lambda s: print(s, flush=True))
    end = time.time()
    st.log(cid, event="dispatch", start=start, end=end, count=count, stopped=why)
    if why or count != len(campaign.units(c)):
        raise campaign.Refused(why or "incomplete dispatch")
    st.seal(c)
    checked(stage, set())
    st.export(c, Path(st.folder(cid)) / "export")
    print(f"{cid}: verified and sealed, {count} jobs in {end - start:.1f} wall seconds", flush=True)
    return c


# --- The declared rules -------------------------------------------------------------------------------

YEARS = (25, 50, 100, 200, 500)


def values(result):
    """One run's measures. A grain year that never came is None, and `before_grain` then counts to year 500."""
    m = result["metrics"]
    samples = screening.flat_samples(m)
    out = {k: v for k, v in screening.measured(result, None).items() if k != "hash"}
    adoption, regions = m["samples"][-1]["adoption"], m["history"]["regions"]
    lived = sorted(r[4] for r in regions if r[3] and r[4] is not None)
    out.update(state=m["state_hash"], grain_year=adoption["majority"], tenth_grain_year=adoption["partial"],
               before_grain=sum(y <= (500 if adoption["majority"] is None else adoption["majority"]) for y in lived),
               founders=samples[0]["population.total"])
    people = [samples[y]["population.total"] for y in sorted(samples)]
    out["worst_quarter"] = max(1 - b / a for a, b in zip(people, people[1:]))
    for y in YEARS:
        s = samples[y]
        for name, path in (("regions", "expansion.inhabited.regions_ever"), ("now", "expansion.inhabited.regions_now"),
                           ("continents", "expansion.inhabited.landmasses_ever"), ("fixed", "expansion.fixed.ever"),
                           ("opened", "established.ever.regions"), ("lasting", "mobility.regions.lasting"),
                           ("recurring", "mobility.regions.recurring"), ("passing", "mobility.regions.passing"),
                           ("held", "mobility.regions.held"), ("people", "population.total")):
            out[f"{name}_{y}"] = s[path]
    last = samples[500]
    out.update({k.split("mobility.")[1].replace(".", "_"): v for k, v in last.items() if k.startswith("mobility.")})
    out.update(hungry=last["health.hunger.people_share"], births=last.get("health.births"),
               food_head=sum(adoption[k] for k in ("grain", "wild", "fish", "herd")) / out["people_500"])
    return out


def values_of(rows):
    out = {}
    for row in rows:
        out.setdefault(row["arm"], {})[row["result"]["seed"]] = values(row["result"])
    return out


def paired(v, c):
    """One run against its own control: the signal, its health, and what is only reported."""
    more, by_200 = v["before_grain"] - c["before_grain"], v["regions_200"] - c["regions_200"]
    collapse = v["people_500"] < 2 * v["founders"] or v["worst_quarter"] > 0.2
    unhealthy = [name for name, bad in (("collapse", collapse), ("hunger", v["hunger"] > c["hunger"] + 0.05),
                                        ("losses", v["worst_fall"] > c["worst_fall"] + 0.05),
                                        ("cost", v["cpu_s"] > 2 * c["cpu_s"])) if bad]
    ratio = v["people_500"] / c["people_500"]
    return dict(before_grain=more, regions_200=by_200, regions_500=v["regions_500"] - c["regions_500"],
                lasting_500=v["lasting_500"] - c["lasting_500"],
                signal=more >= 5 and v["before_grain"] >= 2 * c["before_grain"] and by_200 >= 2,
                collapse=collapse, unhealthy=unhealthy, people_ratio=ratio, slower=ratio < 0.25)


SAME = ("grain_year", "before_grain", "founders", "worst_quarter", *(k for k in screening.OUTCOME_MEASURES),
        *(f"{n}_{y}" for n in ("regions", "now", "lasting", "people") for y in YEARS))


def passes(pairs, of_signal, of_healthy):
    n = len(pairs)
    return (sum(p["signal"] for p in pairs) >= of_signal * n and f.median([p["regions_500"] for p in pairs]) >= 0
            and f.median([p["lasting_500"] for p in pairs]) >= 0
            and sum(not p["unhealthy"] for p in pairs) >= of_healthy * n and not any(p["collapse"] for p in pairs))


def pairs_of(panel, arm):
    return {seed: paired(v, panel["control"][seed]) for seed, v in panel[arm].items()}


def judge(panels):
    """Each arm on the screen, with the pilot's collapses and its agreement."""
    screen, pilot, out, kept = panels["screen"], panels["pilot"], [], ["control"]
    for arm in [a for a in ARMS if a != "control"]:
        twin = next((k for k in kept if all(v[m] == screen[k][s][m] for s, v in screen[arm].items() for m in SAME)), None)
        if twin is None:
            kept.append(arm)
        on, off = list(pairs_of(screen, arm).values()), list(pairs_of(pilot, arm).values())
        sign = lambda v: (v > 0) - (v < 0)
        mid = {k: f.median([p[k] for p in on]) for k in ("before_grain", "regions_200", "regions_500", "lasting_500", "people_ratio")}
        good = passes(on, 4 / 6, 5 / 6) and not any(p["collapse"] for p in off)
        out.append(dict(arm=arm, same_as=twin, signals=sum(p["signal"] for p in on), healthy=sum(not p["unhealthy"] for p in on),
                        collapse=sum(p["collapse"] for p in on + off), slower=sum(p["slower"] for p in on + off), medians=mid,
                        transfers=all(sign(p[k]) == sign(mid[k]) for p in off for k in ("before_grain", "regions_200")),
                        phase5_veto=any(p["slower"] for p in on + off), advances=good and twin is None))
    return out


def holds(panel, arm):
    return passes(list(pairs_of(panel, arm).values()), 2 / 3, 5 / 6)


def effects(panel, measure):
    """{seed: (A's effect, B's, their interaction)} for a panel with all four arms. None where a value is missing."""
    out = {}
    for seed in panel["control"]:
        c, a, b, both = (panel[arm][seed][measure] for arm in ARMS)
        out[seed] = None if None in (c, a, b, both) else (((a - c) + (both - b)) / 2, ((b - c) + (both - a)) / 2, both - a - b + c)
    return out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("action", choices=["declare", "dispatch", "verify", "judge"])
    parser.add_argument("stages", nargs="*", metavar="panel", help=", ".join(PANELS))
    args = parser.parse_args()
    done = set()
    if args.action == "judge":
        print(json.dumps(judge({s: values_of(checked(s, done)[1]) for s in ("screen", "pilot")}), indent=1))
    for stage in args.stages:
        if args.action == "declare":
            c = station(stage).declare(plan(stage))
        elif args.action == "dispatch":
            c = dispatch(stage)
        elif args.action == "verify":
            c = checked(stage, done)[0]
        print(c["campaign_id"], len(campaign.units(c)), protocol.digest(c))
