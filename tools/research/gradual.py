"""Declare and verify the Phase 5 panels in Laconia's two independent station queues."""
import argparse
import time
from pathlib import Path

import campaign
import protocol
import research

BUILD = "36e956534190652c0908f56f8a0c956f79b9fcd1"
BASE = "8f434b80425a809b48de990257d10b203c571d0b"
RATES = {"control": 0, "slow": .001, "moderate": .005, "fast": .02}
PANELS = {"guard": ("tachi", 6, [1]), "screen": ("tachi", 6, [1, 3, 7, 9, 13, 22]),
          "pilot": ("laconia", 8, [1, 7])}
ROOT = Path(research.default_queue()) / "phase5"
HERE = Path(__file__).resolve().parent


def plan(stage):
    worker, level, seeds = PANELS[stage]
    template = protocol.read(HERE / "campaigns" / ("screen-1.json" if level == 6 else "full-1.json"))
    declaration = (HERE.parents[1] / "docs/sprints/gradual-agriculture.md").read_text(encoding="utf8").split("## Mechanism")[0]
    return dict(campaign_id="plots-" + stage, rules_commit=BUILD, build_commit=BUILD,
                platform=campaign.LINUX if worker == "tachi" else "windows-x86_64",
                question="Do people spread before half of local production comes from crops?",
                world=template["world"], limits=template["limits"], seeds={"panel": seeds},
                design_direction=template["design_direction"], earlier_evidence="screen-1",
                targets=[], notes=stage, stop_rules=template["stop_rules"],
                predeclared=dict(protocol=5, selection={"version": 2}, criteria=declaration.strip()),
                control_reference={"commit": BASE, "campaign": "screen-1" if level == 6 else "full-1"},
                arms=[dict(name=name, purpose="annual fraction " + str(rate), seeds=["panel"],
                           grid_level=level, horizon_years=500, sample_every_years=25, repeat=1,
                           overrides={**protocol.CONTROL, "plots": rate})
                      for name, rate in RATES.items() if stage != "guard" or name == "control"])


def station(stage):
    return campaign.Station(ROOT / PANELS[stage][0])


def declared(stage):
    st, expected = station(stage), plan(stage)
    cid = expected["campaign_id"]
    c = st.campaign(cid)
    worker, _, seeds = PANELS[stage]
    build = c["build"]
    record = st.kept(BUILD, expected["platform"])
    identity = protocol.read(Path(st.build(BUILD, expected["platform"])) / "identity.json")
    expected["arms"] = [{**arm, "seeds": seeds} for arm in expected["arms"]]
    platform = expected["platform"]
    for k in ("rules_commit", "build_commit", "platform"):
        del expected[k]
    if (any(c[k] != v for k, v in expected.items()) or c["rules"] != dict(commit=BUILD, objects=campaign.rules_of(BUILD))
            or build != dict(commit=BUILD, platform=identity["platform"], compiler=identity["compiler"],
                             files=record["files"], source=record["source"])
            or identity["commit"] != BUILD or identity["dirty"] or identity["protocol_version"] != 5
            or build["platform"] != platform):
        raise campaign.Refused(f"{cid}: different design or build")
    if record["commit"] != BUILD:
        raise campaign.Refused("kept build names another commit")
    return st, c


def checked(stage, seen):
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
                or (worker == "tachi" and not 0 < (r["resources"]["max_temperature_c"] or 0) < 80)):
            raise campaign.Refused(f"{wid}: duplicate or wrong worker")
        seen.add(wid)
    return c, rows


def dispatch(stage):
    """Run once. Only the operator can initiate another dispatch."""
    if stage != "guard":
        checked("guard", set())
    st, c = declared(stage)
    cid = c["campaign_id"]
    if stage == "pilot":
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


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["declare", "verify", "dispatch"])
    parser.add_argument("stages", nargs="+", choices=PANELS)
    args = parser.parse_args()
    seen = set()
    for stage in args.stages:
        if args.action == "declare":
            c = station(stage).declare(plan(stage))
        elif args.action == "dispatch":
            c = dispatch(stage)
        else:
            c, rows = checked(stage, seen)
        print(c["campaign_id"], len(campaign.units(c)), protocol.digest(c))
