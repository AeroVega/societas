"""The Dawn of Peoples: declare, run and check its panels, and judge them by the declared rules. Phase 7's study is
campaigns/dawn-7.txt; that of its refined ecology, with the confirmation on the reserved seeds, campaigns/dawn-8.txt.
Level 8, on Laconia alone. A panel is split into lanes, each a campaign with a queue of its own, so that a few can run
at once; no lane runs more than one job.

    dawn_study.py keep                         keep this checkout's own build in every lane of the newest study
    dawn_study.py declare|dispatch|verify <lane or panel>...
    dawn_study.py judge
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

BUILD = "2c16f44b8fcf75db90a582b9798b7a2d35286dbf"
BASE = "f77eeb648cfdc4dfb262c01ec4b21c8a018b3c61"
PLATFORM = "windows-x86_64"
ARMS = {"control": "none", "ground": "ground", "branch": "ground+branch", "gradual": "ground+gradual", "all": "all"}
RULES = {**ARMS, "refined": "refined"}
FAMILIAR = list(range(101, 125))
# lane: (panel, seeds, arms, horizon, years between samples, seconds it may take)
LANES = {
    "guard": ("guard", [1], ("control", "all"), 500, 10, 840),
    "main-a": ("main", [1, 3], tuple(ARMS), 500, 10, 840),
    "main-b": ("main", [7, 9], tuple(ARMS), 500, 10, 840),
    "main-c": ("main", [13, 22], tuple(ARMS), 500, 10, 840),
    "wide-a": ("wide", FAMILIAR[:8], ("control", "all"), 500, 10, 840),
    "wide-b": ("wide", FAMILIAR[8:16], ("control", "all"), 500, 10, 840),
    "wide-c": ("wide", FAMILIAR[16:], ("control", "all"), 500, 10, 840),
    "long-a": ("long", [1], ("control", "all"), 1800, 50, 3500),
    "long-b": ("long", [7], ("control", "all"), 1800, 50, 3500),
    "long-c": ("long", [9], ("control", "all"), 1800, 50, 3500),
}
# The refined ecology (campaigns/dawn-8.txt).
BUILD8 = "5dd76c07ace6a812a33728ad1e3b3c6eb6b631dc"
CONFIRM = list(campaign.RESERVED)
LANES8 = {
    "refined-guard": ("refined-guard", [3], ("control", "all", "refined"), 500, 10, 840),
    "refined-dev-a": ("refined-dev", [1, 3], ("control", "all", "refined"), 500, 10, 840),
    "refined-dev-b": ("refined-dev", [7, 9], ("control", "all", "refined"), 500, 10, 840),
    "refined-dev-c": ("refined-dev", [13, 22], ("control", "all", "refined"), 500, 10, 840),
    "refined-wide-a": ("refined-wide", FAMILIAR[:8], ("control", "refined"), 500, 10, 840),
    "refined-wide-b": ("refined-wide", FAMILIAR[8:16], ("control", "refined"), 500, 10, 840),
    "refined-wide-c": ("refined-wide", FAMILIAR[16:], ("control", "refined"), 500, 10, 840),
    "confirm-a": ("confirm", CONFIRM[:4], ("control", "refined"), 500, 10, 840),
    "confirm-b": ("confirm", CONFIRM[4:8], ("control", "refined"), 500, 10, 840),
    "confirm-c": ("confirm", CONFIRM[8:], ("control", "refined"), 500, 10, 840),
}
LANES.update(LANES8)
PANELS = tuple(dict.fromkeys(v[0] for v in LANES.values()))
# The game's own histories at year 500, from the build before this model existed.
BEFORE = {1: "01abdad464b89f9b", 3: "8436a9ca38f12b6e", 7: "bf4cc26e3c1cd35a", 9: "9e70cbb7f032a1bc",
          13: "e30c550f24c45482", 22: "74ea5c954512a900"}
QUEUE = Path(research.default_queue())
ROOT = QUEUE / "phase7"
ROOT8 = QUEUE / "phase7-refined"
HERE = Path(__file__).resolve().parent
QUESTION = {False: "Do people who live from the ground they can walk to, and may part for more reasons than hunger, "
                   "spread, settle and diversify by themselves?",
            True: "Does the refined ecology of the Dawn of Peoples keep what Phase 7 found, on worlds nobody has seen?"}


def build_of(lane):
    return BUILD8 if lane in LANES8 else BUILD


def known(lane):
    """{arm: {seed: the state at year 500 that an earlier build gave}}: the same rules must still give it."""
    out = {"control": dict(BEFORE)}
    if lane in LANES8:
        for arm, states in protocol.read(HERE / "dawn_known.json").items():
            out.setdefault(arm, {}).update({int(s): h for s, h in states.items()})
    return out


def plan(lane):
    panel, seeds, arms, horizon, every, seconds = LANES[lane]
    new, build = lane in LANES8, build_of(lane)
    campaign_id = "dawn8-" + lane.removeprefix("refined-") if new else "dawn-" + lane
    template = protocol.read(HERE / "campaigns" / "full-1.json")
    return dict(campaign_id=campaign_id, rules_commit=build, build_commit=build, platform=PLATFORM,
                question=QUESTION[new],
                world=template["world"],
                limits=dict(max_runtime_s=seconds + 60, stop_after_s=seconds, max_memory_mb=4096, stop_at_memory_mb=4000, threads=2),
                seeds={"panel": seeds}, design_direction=template["design_direction"], earlier_evidence="village-pilot",
                targets=[], notes=lane, stop_rules=template["stop_rules"],
                predeclared=dict(protocol=7, selection={"version": 2},
                                 criteria=(HERE / f"campaigns/dawn-{8 if new else 7}.txt").read_text(encoding="ascii").strip()),
                control_reference={"commit": BASE, "campaign": "village-pilot"},
                arms=[dict(name=name, purpose="The game's own rules." if name == "control" else f"--dawn {RULES[name]}",
                           seeds=["panel"], grid_level=8, horizon_years=horizon, sample_every_years=every,
                           repeat=2 if panel == "guard" else 1, overrides={**protocol.DAWN_CONTROL, "dawn": RULES[name]})
                      for name in arms])


def lanes_of(names):
    out = []
    for name in names:
        found = [name] if name in LANES else [k for k, v in LANES.items() if v[0] == name]
        if not found:
            raise campaign.Refused(f"no such lane or panel: {name}")
        out += found
    return out


def station(lane):
    return campaign.Station((ROOT8 if lane in LANES8 else ROOT) / lane)


def declared(lane):
    """The lane's station and manifest, refused unless it is this very design on this very build."""
    st, expected, build = station(lane), plan(lane), build_of(lane)
    c = st.campaign(expected["campaign_id"])
    record = st.kept(build, PLATFORM)
    identity = protocol.read(Path(st.build(build, PLATFORM)) / "identity.json")
    expected["arms"] = [{**arm, "seeds": LANES[lane][1]} for arm in expected["arms"]]
    for k in ("rules_commit", "build_commit", "platform"):
        del expected[k]
    if (any(c[k] != v for k, v in expected.items()) or c["rules"] != dict(commit=build, objects=campaign.rules_of(build))
            or c["build"] != dict(commit=build, platform=PLATFORM, compiler=identity["compiler"], files=record["files"],
                                  source=record["source"])
            or identity["commit"] != build or identity["dirty"] or identity["protocol_version"] != 7):
        raise campaign.Refused(f"{c['campaign_id']}: another design or build")
    return st, c


def checked(lane):
    """The lane's manifest and rows: whole, sealed, each run once on the build it was declared for."""
    st, c = declared(lane)
    cid = c["campaign_id"]
    counts, errors = st.verify(c)
    if errors or sum(counts.values()) != len(campaign.units(c)) or not (Path(st.folder(cid)) / "seal.json").is_file():
        raise campaign.Refused(f"{cid}: incomplete or unsealed {counts} {errors[:1]}")
    if set(counts) - {"completed", *(("censored",) if LANES[lane][0] == "long" else ())}:
        raise campaign.Refused(f"{cid}: only the long panel may stop at its budget {counts}")
    rows, build, before = st.rows(c), build_of(lane), known(lane)
    for row in rows:
        r = row["result"]
        if r["build"]["commit"] != build or r["build"]["dirty"] or r["metrics"]["rules"] != row["unit"]["overrides"]:
            raise campaign.Refused(f"{r['work_unit_id']}: on another build or rule")
        # The game's own worlds are what they were before the model existed, and Phase 7's model what it was then.
        state = r["metrics"]["state_hash"]
        if r["horizon_years"] == 500 and before.get(row["arm"], {}).get(r["seed"], state) != state:
            raise campaign.Refused(f"{r['work_unit_id']}: {row['arm']} is not the history it was")
    return c, rows


def repeats(guard, panel):
    """The guard's runs against the same worlds in a panel: equal in every figure of every sample."""
    again = {(r["arm"], r["result"]["seed"]): r["result"]["metrics"] for lane in lanes_of([panel]) for r in checked(lane)[1]}
    rows = [r for lane in lanes_of([guard]) for r in checked(lane)[1]]
    for r in rows:
        if r["result"]["metrics"] != again[r["arm"], r["result"]["seed"]]:
            raise campaign.Refused(f"{r['result']['work_unit_id']}: run twice, it differs")
    return len(rows)


def dispatch(lane):
    """Runs a lane once, then seals it. Taking it up again after a stop is a person's decision."""
    st, c = declared(lane)
    cid, build = c["campaign_id"], build_of(lane)
    if LANES[lane][0] == "confirm":  # the reserved seeds are opened once, and only for a candidate that got this far
        repeats("refined-guard", "refined-dev")
        if not verdict(pairs_of(panel_values("refined-wide"), "refined"))["passes"]:
            raise campaign.Refused("the wide panel did not pass: the reserved seeds stay closed")
    folder = Path(st.build(build, PLATFORM))
    for name in ("worker.py", "guard.py", "protocol.py", "measures.py"):
        if campaign.file_sha(HERE / name) != c["build"]["files"][name]:
            raise campaign.Refused(f"{name} differs from the kept worker")
    transport = research.local_transport(str(Path(st.root) / "local-worker"), str(folder / "societas_research"),
                                         str(folder / "worn_land.bin"))
    if any(state for _, state in st.states(c)):
        raise campaign.Refused("already dispatched, inspect before resuming manually")
    start = time.time()
    count, why = st.run(c, transport, say=lambda s: print(s, flush=True))
    end = time.time()
    st.log(cid, event="dispatch", start=start, end=end, count=count, stopped=why)
    if why or count != len(campaign.units(c)):
        raise campaign.Refused(why or "incomplete dispatch")
    st.seal(c)
    checked(lane)
    st.export(c, Path(st.folder(cid)) / "export")
    print(f"{cid}: verified and sealed, {count} jobs in {end - start:.1f} wall seconds", flush=True)
    return c


# --- The declared rules -------------------------------------------------------------------------------

YEARS = (50, 100, 200, 300, 500)
LIVINGS = ("gathering", "fishing", "herding", "mixed", "farming")


def accounts(samples):
    """The largest share of anyone unaccounted for: people now, against the founders with every birth and death. The
    figures are told in whole people, so one person is not counted."""
    first, worst = samples[0]["population.total"], 0.0
    for s in samples.values():
        if "early.model.accounts.born" not in s:
            return None
        people = (first + s["early.model.accounts.born"] - s["early.model.accounts.deaths"]
                  - s["early.model.people.scouts_lost"] - s["early.model.people.ended"])
        worst = max(worst, max(0.0, abs(people - s["population.total"]) - 1) / max(s["population.total"], 1))
    return worst


def values(result):
    """One run's measures, up to year 500. A grain year that never came is None, and `before_grain` then counts to 500."""
    m = result["metrics"]
    samples = {y: s for y, s in screening.flat_samples(m).items() if y <= 500}
    adoption = m["samples"][-1]["adoption"]
    lived = sorted(r[4] for r in m["history"]["regions"] if r[3] and r[4] is not None and r[4] <= 500)
    half = adoption["majority"] if adoption["majority"] is not None and adoption["majority"] <= 500 else None
    out = dict(state=m["state_hash"], grain_year=half, tenth_grain_year=adoption["partial"],
               before_grain=sum(y <= (500 if half is None else half) for y in lived), founders=samples[0]["population.total"],
               cpu_s=result["resources"]["cpu_s"], memory_mb=result["resources"]["peak_memory_mb"], accounts=accounts(samples))
    people = [samples[y]["population.total"] for y in sorted(samples)]
    out["worst_step"] = max(1 - b / a for a, b in zip(people, people[1:]))
    out["hunger"] = f.median([samples[y]["early.hungry"] for y in samples if y >= 100])
    out["hunger_mean"] = sum(samples[y]["early.hungry"] for y in samples if y >= 100) / sum(y >= 100 for y in samples)
    out["worst_fall"] = samples[500]["health.worst_yearly_fall"]
    for y in YEARS:
        s = samples[y]
        total = max(s["population.total"], 1)
        for name, path in (("regions", "expansion.inhabited.regions_ever"), ("now", "expansion.inhabited.regions_now"),
                           ("held", "mobility.regions.held"), ("landmasses", "expansion.inhabited.landmasses_now"),
                           ("people", "population.total"), ("communities", "early.communities"), ("size", "early.size.median"),
                           ("practices", "technology.practices"), ("peoples", "cultures.peoples")):
            out[f"{name}_{y}"] = s[path]
        food = {k: s[f"early.food.{k}"] for k in ("grain", "wild", "fish", "herd")}
        out[f"grain_{y}"] = food["grain"] / max(sum(food.values()), 1e-9)
        out[f"mobile_{y}"] = sum(s[f"early.homes.{h}.people"] for h in ("bands", "camps")) / total
        out[f"unfarmed_villages_{y}"] = s["early.villages_unfarmed"] / total
        out[f"ways_{y}"] = sum(s[f"early.living.{k}.people"] >= 0.1 * total for k in LIVINGS)
    s = samples[500]
    out["trade_500"] = s["cultures.contacts.open_routes"]
    if "early.model.events.founded" in s:
        ended = sum(s[f"early.model.events.{k}"] for k in ("rejoined", "ended", "gave_up"))
        out["undone"] = ended / max(s["early.model.events.founded"], 1)
    return out


def values_of(rows):
    out = {}
    for row in rows:
        out.setdefault(row["arm"], {})[row["result"]["seed"]] = values(row["result"])
    return out


def panel_values(panel):
    out = {}
    for lane in lanes_of([panel]):
        for arm, seeds in values_of(checked(lane)[1]).items():
            out.setdefault(arm, {}).update(seeds)
    return out


def paired(v, c):
    """One run against its own control: the signal, its health, and what is only reported."""
    more = v["before_grain"] - c["before_grain"]
    collapse = v["people_500"] < 2 * v["founders"] or v["worst_step"] > 0.2
    unhealthy = [name for name, bad in (
        ("collapse", collapse), ("hunger", v["hunger_mean"] > min(0.1, c["hunger_mean"] + 0.05)),
        ("losses", v["worst_fall"] > min(0.15, c["worst_fall"] + 0.05)),
        ("sizes", min(v[f"size_{y}"] for y in (100, 200, 500)) < 25), ("disposable", v.get("undone", 0) > 0.25),
        ("accounts", (v["accounts"] or 0) > 0.001),
        ("cost", v["cpu_s"] > 2.5 * c["cpu_s"] or v["memory_mb"] > 1.5 * c["memory_mb"])) if bad]
    ratio = v["people_500"] / c["people_500"]
    return dict(before_grain=more, regions_200=v["regions_200"] - c["regions_200"], held_200=v["held_200"] - c["held_200"],
                regions_500=v["regions_500"] - c["regions_500"], held_500=v["held_500"] - c["held_500"],
                signal=more >= 5 and v["before_grain"] >= 2 * c["before_grain"] and v["regions_200"] - c["regions_200"] >= 2
                and v["held_200"] - c["held_200"] >= 2,
                collapse=collapse, unhealthy=unhealthy, people_ratio=ratio, slower=ratio < 0.25,
                cpu_ratio=v["cpu_s"] / c["cpu_s"], practices_500=v["practices_500"] - c["practices_500"])


def pairs_of(panel, arm):
    return {seed: paired(v, panel["control"][seed]) for seed, v in panel[arm].items()}


def verdict(pairs):
    """The declared rule, over one panel's pairs of one arm."""
    p, n = list(pairs.values()), len(pairs)
    mid = {k: f.median([q[k] for q in p]) for k in ("before_grain", "regions_200", "held_200", "regions_500", "held_500",
                                                      "people_ratio", "cpu_ratio", "practices_500")}
    out = dict(seeds=n, signals=sum(q["signal"] for q in p), healthy=sum(not q["unhealthy"] for q in p),
               collapse=sum(q["collapse"] for q in p), slower=sum(q["slower"] for q in p), medians=mid)
    out["passes"] = (3 * out["signals"] >= 2 * n and 6 * out["healthy"] >= 5 * n and out["collapse"] == 0
                     and mid["held_500"] >= 0)
    return out


def effects(panel, measure):
    """{seed: what each part adds}, None where a value is missing. ground against the control; branch and gradual each
    averaged over the other being off and on, over ground; and their interaction."""
    out = {}
    for seed in panel["control"]:
        c, g, b, s, both = (panel[arm][seed][measure] for arm in ARMS)
        out[seed] = None if None in (c, g, b, s, both) else dict(
            ground=g - c, branch=((b - g) + (both - s)) / 2, gradual=((s - g) + (both - b)) / 2, together=both - b - s + g)
    return out


def judge(panels=("main", "wide")):
    out = {}
    for panel in panels:
        v = panel_values(panel)
        out[panel] = {arm: verdict(pairs_of(v, arm)) for arm in v if arm != "control"}
    if "wide" in panels:
        out["the whole model passes"] = out["wide"]["all"]["passes"]
    if "confirm" in panels:
        out["the refined model is confirmed"] = out["confirm"]["refined"]["passes"]
    return out


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("action", choices=["keep", "declare", "dispatch", "verify", "judge"])
    parser.add_argument("lanes", nargs="*", help="lanes or panels (judge: panels): " + ", ".join((*PANELS, *LANES)))
    args = parser.parse_args()
    if args.action == "judge":
        print(json.dumps(judge(args.lanes or ("main", "wide")), indent=1))
        raise SystemExit
    if args.action == "keep":
        for lane in LANES8:
            station(lane).keep_local(BUILD8, str(Path(research.ROOT) / "build" / "societas_research.exe"), "built on Laconia")
        print(f"kept {BUILD8} in {len(LANES8)} lanes")
    for lane in lanes_of(args.lanes):
        if args.action == "declare":
            c = station(lane).declare(plan(lane))
        elif args.action == "dispatch":
            c = dispatch(lane)
        else:
            c = checked(lane)[0]
        print(c["campaign_id"], len(campaign.units(c)), protocol.digest(c), flush=True)
