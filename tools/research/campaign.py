#!/usr/bin/env python3
"""Research campaigns: one question, one manifest written down before the first job, many work units
(docs/research-station.md). It adds nothing to how a job runs: every unit goes through the queue in research.py.

    campaign.py keep-build <tachi-worker.tar.gz> <commit> [--source ...]   keep a worker build, by commit and hash
    campaign.py deploy <commit>                                            put it on the worker, and check it there
    campaign.py declare <plan.json>                                        write the campaign down; it cannot be changed after
    campaign.py run <id> --worker ssh [--limit n]                          run what is left of it, one unit at a time
    campaign.py status <id>
    campaign.py verify <id>                                                re-check every manifest, result and checksum
    campaign.py export <id> [--out folder]                                 CSV and JSON of everything measured

`run` picks up where it was left. It goes on past a unit that completed, was censored at its budget, or
failed at its own time or memory limit: those are findings. Anything else stops the campaign for a person to
look at: a thermal stop, a refusal, a lost worker, a crash, a result that does not check out. It never retries.
"""
import argparse
import csv
import hashlib
import io
import os
import re
import subprocess
import sys
import tarfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import measures
import protocol
import research
from research import ROOT, Queue, Refused

BUNDLE = ("societas_research", "worn_land.bin", "worker.py", "protocol.py", "guard.py", "measures.py")
# What the simulation is made of. A campaign on `rules` may use a later commit whose measuring differs, if
# all of this is the same.
RULES = ("sim/core", "extern", "tools/webgen.py", "game/assets/terrain/worn_land.bin")
_NAME = re.compile(r"[a-z0-9][a-z0-9-]{0,15}")
GOES_ON = ("over the time limit", "over the memory limit")


def git(*args):
    return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, check=True).stdout.strip()


def rules_of(commit):
    """The Git object of every part of the simulation at a commit."""
    return {path: git("rev-parse", f"{commit}:{path}") for path in RULES}


def file_sha(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


# --- The campaign's manifest --------------------------------------------------------------------------

def check_campaign(c):
    """Raises unless `c` is a whole campaign manifest."""
    need, keys = protocol._need, protocol._keys
    keys(c, ("campaign_version", "campaign_id", "declared", "question", "design_direction", "rules", "build", "world",
             "limits", "metrics", "arms", "seeds", "definitions", "targets", "earlier_evidence", "stop_rules", "notes"), "campaign")
    need(c["campaign_version"] == 1, "campaign_version must be 1")
    protocol._text(c["campaign_id"], re.compile(r"[a-z0-9][a-z0-9-]{2,30}"), "campaign_id")
    protocol._text(c["declared"], re.compile(r"\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ"), "declared")
    keys(c["rules"], ("commit", "objects"), "rules")
    protocol._text(c["rules"]["commit"], protocol._COMMIT, "rules.commit")
    keys(c["rules"]["objects"], RULES, "rules.objects")
    keys(c["build"], ("commit", "platform", "compiler", "files", "source"), "build")
    protocol._text(c["build"]["commit"], protocol._COMMIT, "build.commit")
    keys(c["build"]["files"], BUNDLE, "build.files")
    for sha in c["build"]["files"].values():
        protocol._text(sha, protocol._HASH64, "build.files")
    seen = set()
    need(isinstance(c["arms"], list) and c["arms"], "arms must list at least one")
    for arm in c["arms"]:
        keys(arm, ("name", "purpose", "grid_level", "horizon_years", "sample_every_years", "seeds", "repeat"), "arm")
        protocol._text(arm["name"], _NAME, "arm.name")
        need(arm["name"] not in seen, f"two arms are named {arm['name']}")
        seen.add(arm["name"])
        need(isinstance(arm["seeds"], list) and arm["seeds"] and len(set(arm["seeds"])) == len(arm["seeds"]),
             f"{arm['name']}: seeds must be listed once each")
        protocol._whole(arm["repeat"], 1, 9, "arm.repeat")
    for unit in units(c):
        protocol.check_manifest(unit)
    return c


TARGET = ("id", "group", "says", "how", "arm", "measure", "unit", "low", "high", "status")


def check_targets(c):
    """Raises unless every target asks for something the campaign will measure, so that none can be found wanting
    (or bent to fit) after the runs. They are checked when declared; check_campaign leaves them alone."""
    need, arms = protocol._need, {arm["name"]: arm for arm in c["arms"]}
    ids = [t.get("id") for t in c["targets"]]
    need(len(set(ids)) == len(ids), "two targets have one id")
    for t in c["targets"]:
        protocol._keys(t, TARGET, "target")
        name, m = f"target {t['id']}", dict(t["measure"])
        need(t["status"] == "proposed", f"{name}: a campaign can only propose; approving is the owner's")
        need(t["arm"] in arms, f"{name}: no arm {t['arm']!r}")
        need(t["low"] is not None or t["high"] is not None, f"{name}: it asks for nothing")
        years = protocol.sample_years(arms[t["arm"]]["horizon_years"], arms[t["arm"]]["sample_every_years"])
        kinds = {"figure": ("over", "year"), "milestone": (), "worlds": ("by",), "regions_at": ()}
        kind = [k for k in kinds if k in m]
        need(len(kind) == 1 and set(m) <= {kind[0], *kinds[kind[0]], "where"}, f"{name}: measure is not one kind")
        asked = [m] + ([m["where"]] if "where" in m else [])
        for a in asked:
            for path in [*a.get("figure", ()), *a.get("over", ())]:
                need(measures.definition(path) is not None, f"{name}: {path} is not measured")
            need("figure" not in a or a.get("year") in years, f"{name}: no sample is taken in year {a.get('year')}")
        need(kind[0] == "figure" or m[kind[0]] in measures.MILESTONES, f"{name}: no such milestone")
        need(kind[0] != "worlds" or type(m.get("by")) is int, f"{name}: by which year?")


def units(c):
    """The campaign's work units, always the same and in the same order."""
    sha = protocol.digest(c)
    out = []
    for arm in c["arms"]:
        for seed in arm["seeds"]:
            tail = "" if arm["repeat"] == 1 else f"-r{arm['repeat']}"
            out.append({
                "protocol_version": 2, "work_unit_id": f"{c['campaign_id']}-{arm['name']}-s{seed}{tail}",
                "campaign": {"id": c["campaign_id"], "sha256": sha}, "build": {"commit": c["build"]["commit"]},
                "experiment": protocol.EXPERIMENTS[2], "seed": seed, "config": {"grid_level": arm["grid_level"]},
                "horizon_years": arm["horizon_years"], "sample_every_years": arm["sample_every_years"],
                "metrics": list(protocol.BASELINE_METRICS), "limits": dict(c["limits"]),
            })
    return out


class Station:
    """The queue with its kept builds and campaigns."""

    def __init__(self, root):
        self.queue = Queue(os.path.abspath(root))
        self.root = self.queue.root

    def build(self, commit):
        protocol._text(commit, protocol._COMMIT, "commit")
        return os.path.join(self.root, "builds", commit)

    def folder(self, campaign_id):
        protocol._text(campaign_id, protocol._ID, "campaign_id")
        return os.path.join(self.root, "campaigns", campaign_id)

    def campaign(self, campaign_id):
        """The manifest as declared: refused if it is no longer what was declared."""
        folder = self.folder(campaign_id)
        c = check_campaign(protocol.read(os.path.join(folder, "campaign.json")))
        with open(os.path.join(folder, "campaign.sha256"), encoding="ascii") as f:
            if f.read().strip() != protocol.digest(c):
                raise Refused(f"{campaign_id}'s manifest is not the one that was declared")
        return c

    def log(self, campaign_id, **event):
        path = os.path.join(self.folder(campaign_id), "log.jsonl")
        with open(path, "a", encoding="utf-8", newline="\n") as f:
            f.write(protocol.json.dumps({"at": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()), **event}) + "\n")

    # Builds

    def keep_build(self, archive, commit, source):
        """Files a worker bundle under its commit. A kept build is never overwritten."""
        protocol._text(commit, protocol._COMMIT, "commit")
        files = {}
        with tarfile.open(archive, "r:gz") as tar:
            for member in tar.getmembers():
                name = member.name[2:] if member.name.startswith("./") else member.name
                if member.isdir() and name in ("", "."):
                    continue
                if not member.isfile() or name not in BUNDLE or member.size > 64 * 1024 * 1024:
                    raise Refused(f"the bundle holds something else: {member.name!r:.80}")
                files[name] = tar.extractfile(member).read()
        lacks = sorted(set(BUNDLE) - set(files) - {"measures.py"})  # (which came with version 2)
        if lacks:
            raise Refused(f"the bundle lacks {lacks}")
        if commit.encode() not in files["societas_research"]:  # (deploy asks the runner itself)
            raise Refused(f"the runner in the bundle is not built from {commit}")
        folder = self.build(commit)
        shas = {name: hashlib.sha256(data).hexdigest() for name, data in sorted(files.items())}
        record = {"commit": commit, "files": shas, "archive_sha256": file_sha(archive), "source": source}
        if os.path.exists(os.path.join(folder, "build.json")):
            if protocol.read(os.path.join(folder, "build.json"))["files"] != shas:
                raise Refused(f"another build of {commit} is kept already")
            return record
        os.makedirs(folder, exist_ok=True)
        for name, data in files.items():
            with open(os.path.join(folder, name), "wb") as f:
                f.write(data)
        protocol.write_atomic(os.path.join(folder, "build.json"), record)
        return record

    def kept(self, commit):
        """A kept build's record, once its files are checked against it."""
        folder = self.build(commit)
        record = protocol.read(os.path.join(folder, "build.json"))
        for name, sha in record["files"].items():
            if file_sha(os.path.join(folder, name)) != sha:
                raise Refused(f"the kept build of {commit} is damaged: {name}")
        return record

    def deploy(self, commit, host, folder):
        """Copies a kept build beside whatever the worker has, compares every hash there, and asks it who it is."""
        research.ssh_transport(host, folder, commit)  # refuses a host or folder a shell would read
        record = self.kept(commit)
        there = f"{folder}/builds/{commit}"
        ssh = ["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=10", host]
        names = [name for name in BUNDLE if name in record["files"]]
        check = f"cd {there} && sha256sum {' '.join(names)}"
        had = subprocess.run([*ssh, check], capture_output=True, text=True, timeout=60)
        if had.returncode != 0:
            subprocess.run([*ssh, f"mkdir -p -m 700 {folder}/builds {there}"], check=True, timeout=60)
            subprocess.run(["scp", "-q", "-B", *(os.path.join(self.build(commit), n) for n in names), f"{host}:{there}/"],
                           check=True, timeout=600)
            subprocess.run([*ssh, f"chmod 700 {there}/societas_research"], check=True, timeout=60)
            had = subprocess.run([*ssh, check], capture_output=True, text=True, timeout=60, check=True)
        found = {line.split()[1].lstrip("*"): line.split()[0] for line in had.stdout.splitlines()}
        if found != {n: record["files"][n] for n in names}:
            raise Refused("the worker's copy differs from the kept build: nothing was run")
        said = subprocess.run([*ssh, f"{there}/societas_research --identity"], capture_output=True, timeout=60, check=True).stdout
        said = protocol.parse(said)
        if said["commit"] != commit or said["dirty"] is not False:
            raise Refused(f"the runner says it is built from {said['commit']}, dirty {said['dirty']}")
        protocol.write_atomic(os.path.join(self.build(commit), "identity.json"), said)
        return said

    # Campaigns

    def declare(self, plan):
        """Writes the campaign's manifest: the plan, with the build and rules it names looked up and pinned."""
        protocol._keys(plan, ("campaign_id", "question", "design_direction", "rules_commit", "build_commit", "world", "limits",
                              "arms", "seeds", "targets", "earlier_evidence", "stop_rules", "notes"), "plan")
        folder = self.folder(plan["campaign_id"])
        if os.path.exists(os.path.join(folder, "campaign.json")):
            raise Refused(f"{plan['campaign_id']} is declared already; a changed plan is a new campaign")
        rules, build = rules_of(plan["rules_commit"]), rules_of(plan["build_commit"])
        changed = [path for path in RULES if rules[path] != build[path]]
        if changed:
            raise Refused(f"the build's rules are not {plan['rules_commit']}'s: {changed} differ")
        record = self.kept(plan["build_commit"])
        said = protocol.read(os.path.join(self.build(plan["build_commit"]), "identity.json"))
        seeds = {name: list(range(v["from"], v["from"] + v["count"])) if isinstance(v, dict) else v
                 for name, v in plan["seeds"].items()}
        arms = [{**arm, "repeat": arm.get("repeat", 1), "seeds": [s for name in arm["seeds"] for s in
                                                                 (seeds[name] if isinstance(name, str) else [name])]}
                for arm in plan["arms"]]
        c = {
            "campaign_version": 1, "campaign_id": plan["campaign_id"],
            "declared": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "question": plan["question"], "design_direction": plan["design_direction"],
            "rules": {"commit": git("rev-parse", plan["rules_commit"]), "objects": rules},
            "build": {"commit": plan["build_commit"], "platform": said["platform"], "compiler": said["compiler"],
                      "files": record["files"], "source": record["source"]},
            "world": plan["world"], "limits": plan["limits"], "metrics": list(protocol.BASELINE_METRICS),
            "arms": arms, "seeds": seeds,
            "definitions": {"reach": measures.REACH, "broken_links": measures.BROKEN, "milestones": measures.MILESTONES,
                            "figures": {path: {"unit": u, "is": w} for path, (u, w) in measures.SAMPLE.items()}},
            "targets": plan["targets"], "earlier_evidence": plan["earlier_evidence"],
            "stop_rules": plan["stop_rules"], "notes": plan["notes"],
        }
        check_campaign(c)
        check_targets(c)
        os.makedirs(folder, exist_ok=True)
        with open(os.path.join(folder, "campaign.sha256"), "w", encoding="ascii", newline="\n") as f:
            f.write(protocol.digest(c) + "\n")
        protocol.write_atomic(os.path.join(folder, "campaign.json"), c, replace=False)
        self.log(plan["campaign_id"], event="declared", sha256=protocol.digest(c), units=len(units(c)))
        return c

    def states(self, c):
        """(unit, its queue state or None) in order."""
        out = []
        for unit in units(c):
            path = self.queue.path(unit["work_unit_id"], "state.json")
            out.append((unit, protocol.read(path) if os.path.exists(path) else None))
        return out

    def result(self, unit, state):
        path = self.queue.path(unit["work_unit_id"], f"result-{state['attempt']}.json")
        return protocol.read(path) if os.path.exists(path) else None

    def run(self, c, transport, limit=None, say=print):
        """Runs what is left. Returns (units run, None or why it stopped)."""
        cid, ran = c["campaign_id"], 0
        for unit, _ in self.states(c):
            wid = unit["work_unit_id"]
            with self.queue as q:
                if not os.path.exists(q.path(wid, "state.json")):
                    q.submit(unit)
                elif protocol.digest(q.manifest(wid)) != protocol.digest(unit):
                    return ran, f"{wid} is queued with a manifest that is not this campaign's"
            state = self.queue.state(wid)
            if state["state"] in ("queued", "running"):
                if limit is not None and ran >= limit:
                    return ran, None
                with self.queue as q:
                    line = q.run(transport, only=wid)
                state = self.queue.state(wid)
                self.log(cid, event="unit", unit=wid, attempt=state["attempt"], state=state["state"], said=line)
                say(line)
                ran += 1
            why = self.stops(c, unit, state)
            if why:
                self.log(cid, event="stopped", unit=wid, why=why)
                return ran, why
        self.log(cid, event="finished", ran=ran)
        return ran, None

    def stops(self, c, unit, state):
        """Why the campaign may not go on past this unit, or None."""
        wid, reason = unit["work_unit_id"], state["reason"] or ""
        if state["state"] in ("completed", "censored") or (state["state"] == "failed" and any(x in reason for x in GOES_ON)):
            result = self.result(unit, state)
            sha = result["build"]["runner_sha256"]
            if sha != c["build"]["files"]["societas_research"]:
                return f"{wid} was run by another build of the runner ({sha})"
            return None
        return f"{wid} is {state['state']}: {reason or 'the worker did not settle it'}"

    def verify(self, c):
        """Every unit checked again from the files on disk. Returns (counts by state, problems)."""
        counts, wrong = {}, []
        for unit, state in self.states(c):
            wid = unit["work_unit_id"]
            name = state["state"] if state else "not run"
            counts[name] = counts.get(name, 0) + 1
            if not state:
                continue
            try:
                if protocol.digest(self.queue.manifest(wid)) != protocol.digest(unit):
                    raise protocol.Invalid("its manifest is not the campaign's")
                result = self.result(unit, state)
                if result is not None:
                    protocol.check_result(result, unit, state["attempt"])
                    if result["outcome"] != state["state"]:
                        raise protocol.Invalid("its state and its result disagree")
                elif name in protocol.MEASURED:
                    raise protocol.Invalid("its result is missing")
                why = self.stops(c, unit, state) if name in protocol.MEASURED else None
                if why:
                    raise protocol.Invalid(why)
            except (protocol.Invalid, KeyError, TypeError, OSError) as error:
                wrong.append(f"{wid}: {error}")
        return counts, wrong

    # Exports

    def rows(self, c):
        """Per unit: its arm, manifest, state and result (None if it has none)."""
        arms = [arm["name"] for arm in c["arms"] for _ in arm["seeds"]]
        return [{"arm": arm, "unit": unit, "state": state, "result": self.result(unit, state) if state else None}
                for arm, (unit, state) in zip(arms, self.states(c))]

    def export(self, c, out):
        """units.csv, samples.csv, milestones.csv, practices.csv, regions.csv, figures.csv and results.json."""
        os.makedirs(out, exist_ok=True)
        rows = self.rows(c)
        tables = {"units.csv": [["unit", "arm", "seed", "grid_level", "horizon_years", "outcome", "measured_years", "reached_years",
                                 "reason", "attempt", "wall_s", "cpu_s", "world_s", "measuring_s", "peak_memory_mb",
                                 "max_temperature_c", "state_hash", "checksum"]],
                  "milestones.csv": [["unit", "arm", "seed", "grid_level", "measured_years", *measures.MILESTONES]],
                  "practices.csv": [["unit", "arm", "seed", "practice", *measures.PRACTICE]],
                  "regions.csv": [["unit", "arm", "seed", "latitude", "longitude", "reach", "counts", "first_year", "people",
                                   "groups", "farming_people"]]}
        flat, paths = [], {}
        for row in rows:
            unit, state, result = row["unit"], row["state"], row["result"]
            head = [unit["work_unit_id"], row["arm"], unit["seed"]]
            res = (result or {}).get("resources") or {}
            metrics = (result or {}).get("metrics")
            tables["units.csv"].append([*head, unit["config"]["grid_level"], unit["horizon_years"],
                                        state["state"] if state else "not run", result["progress_years"] if metrics else None,
                                        res.get("reached_years"), state["reason"] if state else None,
                                        state["attempt"] if state else None, result["duration_s"] if result else None,
                                        *(res.get(k) for k in ("cpu_s", "world_s", "measuring_s", "peak_memory_mb", "max_temperature_c")),
                                        metrics["state_hash"] if metrics else None, result["checksum"] if result else None])
            if not metrics:
                continue
            tables["milestones.csv"].append([*head, unit["config"]["grid_level"], result["progress_years"],
                                             *(metrics["history"]["milestones"][m] for m in measures.MILESTONES)])
            for name, p in metrics["history"]["practices"].items():
                tables["practices.csv"].append([*head, name, *(p[k] for k in measures.PRACTICE)])
            for region in metrics["history"]["regions"]:
                tables["regions.csv"].append([*head, *region])
            for sample in metrics["samples"]:
                figures = dict(measures.flat(sample))
                paths.update(dict.fromkeys(figures))
                flat.append((head, unit["config"]["grid_level"], figures))
        paths = ["year", *sorted(p for p in paths if p != "year" and "settlements_by_practice" not in p)]
        tables["samples.csv"] = [["unit", "arm", "seed", "grid_level", *paths],
                                 *([*head, grid, *(figures.get(p) for p in paths)] for head, grid, figures in flat)]
        tables["figures.csv"] = [["figure", "unit", "what it is"], *([p, u, w] for p, (u, w) in measures.SAMPLE.items())]
        for name, table in tables.items():
            text = io.StringIO()
            csv.writer(text, lineterminator="\n").writerows(table)
            with open(os.path.join(out, name), "w", encoding="utf-8", newline="") as f:
                f.write(text.getvalue())
        with open(os.path.join(out, "results.json"), "w", encoding="utf-8", newline="\n") as f:
            protocol.json.dump({"campaign": c, "sha256": protocol.digest(c), "results": [r["result"] for r in rows if r["result"]]}, f)
        return sorted([*tables, "results.json"])


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--queue", default=research.default_queue())
    verbs = parser.add_subparsers(dest="verb", required=True)
    keep = verbs.add_parser("keep-build")
    keep.add_argument("archive")
    keep.add_argument("commit")
    keep.add_argument("--source", default="", help="where it came from, for the record")
    deploy = verbs.add_parser("deploy")
    deploy.add_argument("commit")
    verbs.add_parser("declare").add_argument("plan")
    run = verbs.add_parser("run")
    run.add_argument("id")
    run.add_argument("--worker", choices=("local", "ssh"), required=True, help="local is for tests: no thermal guard")
    run.add_argument("--runner", help="the local worker's runner")
    run.add_argument("--limit", type=int, help="stop after so many units")
    for verb in (deploy, run):
        verb.add_argument("--host", default="tachi")
        verb.add_argument("--remote-dir", default="tachi-research")
    for name in ("status", "verify"):
        verbs.add_parser(name).add_argument("id")
    export = verbs.add_parser("export")
    export.add_argument("id")
    export.add_argument("--out", help="default: the campaign's own folder, export/")
    args = parser.parse_args(argv)
    station = Station(args.queue)
    try:
        if args.verb == "keep-build":
            record = station.keep_build(args.archive, args.commit, args.source)
            print(f"kept {record['commit']} in {station.build(record['commit'])}")
            for name, sha in record["files"].items():
                print(f"  {sha}  {name}")
        elif args.verb == "deploy":
            said = station.deploy(args.commit, args.host, args.remote_dir)
            print(f"{args.host} has {said['commit']} ({said['platform']}, {said['compiler']}, protocol {said['protocol_version']}); every hash agrees")
        elif args.verb == "declare":
            c = station.declare(protocol.read(args.plan))
            print(f"declared {c['campaign_id']}: {len(units(c))} units, sha256 {protocol.digest(c)}")
        else:
            c = station.campaign(args.id)
            if args.verb == "status":
                for unit, state in station.states(c):
                    print(f"{unit['work_unit_id']:32} {state['state'] if state else 'not run':12} {(state or {}).get('reason') or ''}")
            elif args.verb == "run":
                transport = (research.ssh_transport(args.host, args.remote_dir, c["build"]["commit"]) if args.worker == "ssh" else
                             research.local_transport(os.path.join(station.root, "local-worker"), args.runner,
                                                      os.path.join(ROOT, "game", "assets", "terrain", "worn_land.bin")))
                ran, why = station.run(c, transport, args.limit, lambda line: print(line, flush=True))
                print(f"{ran} units run" + (f"; STOPPED: {why}" if why else ""))
                return 1 if why else 0
            elif args.verb == "verify":
                counts, wrong = station.verify(c)
                print(f"{c['campaign_id']} {protocol.digest(c)}: " + ", ".join(f"{n} {name}" for name, n in sorted(counts.items())))
                for line in wrong:
                    print(f"  WRONG {line}")
                return 1 if wrong else 0
            else:
                out = args.out or os.path.join(station.folder(args.id), "export")
                print(f"{out}: " + ", ".join(station.export(c, out)))
        return 0
    except (Refused, protocol.Invalid, OSError, subprocess.SubprocessError, tarfile.TarError, KeyError) as error:
        print(f"campaign: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
