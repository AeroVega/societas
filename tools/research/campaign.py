#!/usr/bin/env python3
"""Research campaigns: one question, one manifest written down before the first job, many work units
(docs/research-station.md). It adds nothing to how a job runs: every unit goes through the queue in research.py.

    campaign.py keep-build <tachi-worker.tar.gz> <commit> [--source ...]   keep a worker build, by commit and hash
    campaign.py keep-local <commit>                                        keep this machine's own build of the runner
    campaign.py deploy <commit>                                            put it on the worker, and check it there
    campaign.py declare <plan.json>                                        write the campaign down; it cannot be changed after
    campaign.py run <id> --worker ssh [--limit n]                          run what is left of it, one unit at a time
    campaign.py status <id>
    campaign.py verify <id>                                                re-check every manifest, result and checksum
    campaign.py export <id> [--out folder]                                 CSV and JSON of everything measured
    campaign.py seal <id>                                                  write down every result's hashes, once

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
# Held back for a later confirmation that the owner approves: no campaign may look at them before that.
RESERVED = range(2001, 2013)
CONFIRMATION = "dawn8-confirm-"  # the one campaign the owner has opened them to (campaigns/dawn-8.txt)
LINUX = "linux-x86_64"
_PLATFORM = re.compile(r"[a-z0-9_-]{3,30}")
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

def protocol_for(c):
    if "predeclared" not in c:
        return 2
    pre = c["predeclared"]
    protocol._need(isinstance(pre, dict) and pre.get("protocol", 3) in (3, 5, 6, 7), "unknown campaign protocol")
    return pre.get("protocol", 3)


def metric_names(version):
    return list({2: protocol.BASELINE_METRICS, 3: protocol.SCREEN_METRICS, 5: protocol.ADOPTION_METRICS,
                 6: protocol.MOBILITY_METRICS, 7: protocol.EARLY_METRICS}[version])


def check_campaign(c):
    """Raises unless `c` is a whole campaign manifest. Version 2 is a screening campaign: its arms set research
    rules, and it says beforehand how they will be judged."""
    need, keys = protocol._need, protocol._keys
    version = c.get("campaign_version") if isinstance(c, dict) else None
    need(version in (1, 2), "campaign_version must be 1 or 2")
    screening = version == 2
    keys(c, ("campaign_version", "campaign_id", "declared", "question", "design_direction", "rules", "build", "world",
             "limits", "metrics", "arms", "seeds", "definitions", "targets", "earlier_evidence", "stop_rules", "notes",
             *(("predeclared", "control_reference") if screening else ())), "campaign")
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
        keys(arm, ("name", "purpose", "grid_level", "horizon_years", "sample_every_years", "seeds", "repeat",
                   *(("overrides",) if screening else ())), "arm")
        protocol._text(arm["name"], _NAME, "arm.name")
        need(arm["name"] not in seen, f"two arms are named {arm['name']}")
        seen.add(arm["name"])
        need(isinstance(arm["seeds"], list) and arm["seeds"] and len(set(arm["seeds"])) == len(arm["seeds"]),
             f"{arm['name']}: seeds must be listed once each")
        protocol._whole(arm["repeat"], 1, 9, "arm.repeat")
        need(c["campaign_id"].startswith(CONFIRMATION) or not any(type(s) is int and s in RESERVED for s in arm["seeds"]),
             f"{arm['name']}: seeds {RESERVED.start} to {RESERVED.stop - 1} are held back for a confirmation the owner approves")
    if screening:
        control = protocol.CONTROL
        if protocol_for(c) == 5:
            need(c["predeclared"].get("selection") == {"version": 2}, "plots require selection 2")
            need(c["metrics"] == list(protocol.ADOPTION_METRICS), "plots require protocol 5 metrics")
            control = {**control, "plots": 0}
        elif protocol_for(c) >= 6:
            need(c["predeclared"].get("selection") == {"version": 2}, "protocols 6 and 7 require selection 2")
            need(c["metrics"] == metric_names(protocol_for(c)), "protocols 6 and 7 require their metrics")
            control = protocol.MOBILE_CONTROL if protocol_for(c) == 6 else protocol.DAWN_CONTROL
        need(any(arm["overrides"] == control for arm in c["arms"]), "a screening campaign needs its unchanged control")
        controls = {s for arm in c["arms"] if arm["overrides"] == control for s in arm["seeds"]}
        need(all(set(arm["seeds"]) <= controls for arm in c["arms"]), "every seed needs its control, to be compared with")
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


def laid_out(c):
    """(arm, seed) in the order the campaign runs them. A baseline goes arm by arm. A screening campaign goes
    seed by seed, its arms in the order listed (control first), so that a campaign cut short still holds whole
    comparisons."""
    if c["campaign_version"] == 1:
        return [(arm, seed) for arm in c["arms"] for seed in arm["seeds"]]
    seeds = dict.fromkeys(seed for arm in c["arms"] for seed in arm["seeds"])
    return [(arm, seed) for seed in seeds for arm in c["arms"] if seed in arm["seeds"]]


def figures_of(screening, version=3):
    return {**measures.SAMPLE, **(measures.SCREEN if screening else {}),
            **({**measures.ESTABLISHED, **measures.ADOPTION} if version >= 5 else {}), **(measures.MOBILITY if version >= 6 else {}), **(measures.EARLY if version >= 7 else {})}


def units(c):
    """The campaign's work units, always the same and in the same order."""
    sha = protocol.digest(c)
    screening = c["campaign_version"] == 2
    version = protocol_for(c)
    out = []
    for arm, seed in laid_out(c):
        tail = "" if arm["repeat"] == 1 else f"-r{arm['repeat']}"
        out.append({
            "protocol_version": version, "work_unit_id": f"{c['campaign_id']}-{arm['name']}-s{seed}{tail}",
            "campaign": {"id": c["campaign_id"], "sha256": sha}, "build": {"commit": c["build"]["commit"]},
            "experiment": protocol.EXPERIMENTS[version], "seed": seed, "config": {"grid_level": arm["grid_level"]},
            "horizon_years": arm["horizon_years"], "sample_every_years": arm["sample_every_years"],
            "metrics": metric_names(version), "limits": dict(c["limits"]),
            **({"overrides": dict(arm["overrides"])} if screening else {}),
        })
    return out


class Station:
    """The queue with its kept builds and campaigns."""

    def __init__(self, root):
        self.queue = Queue(os.path.abspath(root))
        self.root = self.queue.root

    def build(self, commit, platform=LINUX):
        protocol._text(commit, protocol._COMMIT, "commit")
        protocol._text(platform, _PLATFORM, "platform")
        return os.path.join(self.root, "builds", commit if platform == LINUX else f"{commit}.{platform}")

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
        return self._keep(self.build(commit), files, {"commit": commit, "archive_sha256": file_sha(archive), "source": source})

    def keep_local(self, commit, runner, source):
        """Files this machine's own build of the runner under its commit and platform, once the runner itself
        says it is built from that commit with nothing uncommitted."""
        protocol._text(commit, protocol._COMMIT, "commit")
        said = protocol.parse(subprocess.run([runner, "--identity"], capture_output=True, timeout=60, check=True).stdout)
        if said["commit"] != commit or said["dirty"] is not False:
            raise Refused(f"the runner says it is built from {said['commit']}, dirty {said['dirty']}")
        paths = {"societas_research": runner, "worn_land.bin": os.path.join(ROOT, "game", "assets", "terrain", "worn_land.bin"),
                 **{name: os.path.join(HERE, name) for name in ("worker.py", "protocol.py", "guard.py", "measures.py")}}
        files = {}
        for name, path in paths.items():
            with open(path, "rb") as f:
                files[name] = f.read()
        folder = self.build(commit, said["platform"])
        record = self._keep(folder, files, {"commit": commit, "archive_sha256": None, "source": source})
        os.chmod(os.path.join(folder, "societas_research"), 0o700)
        protocol.write_atomic(os.path.join(folder, "identity.json"), said)
        return record, said

    def _keep(self, folder, files, record):
        shas = {name: hashlib.sha256(data).hexdigest() for name, data in sorted(files.items())}
        record = {"commit": record["commit"], "files": shas, "archive_sha256": record["archive_sha256"], "source": record["source"]}
        if os.path.exists(os.path.join(folder, "build.json")):
            if protocol.read(os.path.join(folder, "build.json"))["files"] != shas:
                raise Refused(f"another build of {record['commit']} is kept already")
            return record
        os.makedirs(folder, exist_ok=True)
        for name, data in files.items():
            with open(os.path.join(folder, name), "wb") as f:
                f.write(data)
        protocol.write_atomic(os.path.join(folder, "build.json"), record)
        return record

    def kept(self, commit, platform=LINUX):
        """A kept build's record, once its files are checked against it."""
        folder = self.build(commit, platform)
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
        screening = "predeclared" in plan
        version = protocol_for(plan)
        protocol._keys(plan, ("campaign_id", "question", "design_direction", "rules_commit", "build_commit", "world", "limits",
                              "arms", "seeds", "targets", "earlier_evidence", "stop_rules", "notes",
                              *(("predeclared", "control_reference") if screening else ()),
                              *(("platform",) if "platform" in plan else ())), "plan")
        platform = plan.get("platform", LINUX)
        folder = self.folder(plan["campaign_id"])
        if os.path.exists(os.path.join(folder, "campaign.json")):
            raise Refused(f"{plan['campaign_id']} is declared already; a changed plan is a new campaign")
        rules, build = rules_of(plan["rules_commit"]), rules_of(plan["build_commit"])
        changed = [path for path in RULES if rules[path] != build[path]]
        if changed:
            raise Refused(f"the build's rules are not {plan['rules_commit']}'s: {changed} differ")
        record = self.kept(plan["build_commit"], platform)
        said = protocol.read(os.path.join(self.build(plan["build_commit"], platform), "identity.json"))
        if "platform" in plan and said["platform"] != platform:
            raise Refused(f"the kept build is for {said['platform']}, not {platform}")
        seeds = {name: list(range(v["from"], v["from"] + v["count"])) if isinstance(v, dict) else v
                 for name, v in plan["seeds"].items()}
        arms = [{**arm, "repeat": arm.get("repeat", 1), "seeds": [s for name in arm["seeds"] for s in
                                                                 (seeds[name] if isinstance(name, str) else [name])]}
                for arm in plan["arms"]]
        c = {
            "campaign_version": 2 if screening else 1, "campaign_id": plan["campaign_id"],
            "declared": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "question": plan["question"], "design_direction": plan["design_direction"],
            "rules": {"commit": git("rev-parse", plan["rules_commit"]), "objects": rules},
            "build": {"commit": plan["build_commit"], "platform": said["platform"], "compiler": said["compiler"],
                      "files": record["files"], "source": record["source"]},
            "world": plan["world"], "limits": plan["limits"],
            "metrics": metric_names(version),
            "arms": arms, "seeds": seeds,
            "definitions": {"reach": measures.REACH, "broken_links": measures.BROKEN,
                            "milestones": {**measures.MILESTONES, **(measures.SCREEN_MILESTONES if screening else {})},
                            "figures": {path: {"unit": u, "is": w} for path, (u, w) in figures_of(screening, version).items()}},
            **({"predeclared": plan["predeclared"], "control_reference": plan["control_reference"]} if screening else {}),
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
            if result["build"]["platform"] != c["build"]["platform"]:
                return f"{wid} was run on {result['build']['platform']}, not the {c['build']['platform']} its campaign declares"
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
        path = os.path.join(self.folder(c["campaign_id"]), "seal.json")
        if not wrong and os.path.exists(path):
            try:
                if protocol.read(path) != self.record(c):
                    wrong.append("seal.json: the results are not the ones that were sealed")
            except (Refused, protocol.Invalid, KeyError, TypeError, OSError) as error:
                wrong.append(f"seal.json: {error}")
        return counts, wrong

    # The record of what came back

    def record(self, c):
        """Each unit's outcome and hashes, and the rules that were in effect. Refused while any is unsettled."""
        out = []
        for unit, state in self.states(c):
            if not state or state["state"] in ("queued", "running"):
                raise Refused(f"{unit['work_unit_id']} is not settled")
            result = self.result(unit, state)
            metrics = (result or {}).get("metrics") or {}
            out.append({"unit": unit["work_unit_id"], "attempt": state["attempt"], "outcome": state["state"],
                        "checksum": (result or {}).get("checksum"), "state_hash": metrics.get("state_hash"),
                        "rules": metrics.get("rules")})
        return {"campaign_id": c["campaign_id"], "manifest_sha256": protocol.digest(c), "units": out}

    def seal(self, c):
        """Writes the record once, beside the manifest. It is never written over: verify holds the results to it."""
        counts, wrong = self.verify(c)
        if wrong:
            raise Refused(f"not sealed: {wrong[0]}")
        record = self.record(c)
        path = os.path.join(self.folder(c["campaign_id"]), "seal.json")
        if not protocol.write_atomic(path, record, replace=False) and protocol.read(path) != record:
            raise Refused(f"{c['campaign_id']} is sealed already, with other results")
        self.log(c["campaign_id"], event="sealed", sha256=protocol.digest(record))
        return protocol.digest(record)

    # Exports

    def rows(self, c):
        """Per unit: its arm, manifest, state and result (None if it has none)."""
        return [{"arm": arm["name"], "unit": unit, "state": state, "result": self.result(unit, state) if state else None}
                for (arm, _), (unit, state) in zip(laid_out(c), self.states(c))]

    def export(self, c, out):
        """units.csv, samples.csv, milestones.csv, practices.csv, regions.csv, figures.csv and results.json."""
        os.makedirs(out, exist_ok=True)
        rows = self.rows(c)
        screening = c["campaign_version"] == 2
        version = protocol_for(c)
        overrides = protocol.DAWN_CONTROL if version == 7 else protocol.MOBILE_CONTROL if version == 6 else (*protocol.OVERRIDES, "plots") if version == 5 else protocol.OVERRIDES
        stones = [*measures.MILESTONES, *(measures.SCREEN_MILESTONES if screening else ())]
        tables = {"units.csv": [["unit", "arm", "seed", "grid_level", "horizon_years", "outcome", "measured_years", "reached_years",
                                 "reason", "attempt", "wall_s", "cpu_s", "world_s", "measuring_s", "peak_memory_mb",
                                 "max_temperature_c", "state_hash", "checksum",
                                 *(("platform", *(f"declared_{k}" for k in overrides),
                                    *(f"effective_{k}" for k in overrides), *measures.MARGIN) if screening else ())]],
                  "milestones.csv": [["unit", "arm", "seed", "grid_level", "measured_years", *stones]],
                  "practices.csv": [["unit", "arm", "seed", "practice", *measures.PRACTICE]],
                  "regions.csv": [["unit", "arm", "seed", "latitude", "longitude", "reach", "counts", "first_year", "people",
                                   "groups", "farming_people", *(("opened_year",) if screening else ())]]}
        flat, paths = [], {}
        for row in rows:
            unit, state, result = row["unit"], row["state"], row["result"]
            head = [unit["work_unit_id"], row["arm"], unit["seed"]]
            res = (result or {}).get("resources") or {}
            metrics = (result or {}).get("metrics")
            screen = (metrics or {}).get("screening") or {}
            tables["units.csv"].append([*head, unit["config"]["grid_level"], unit["horizon_years"],
                                        state["state"] if state else "not run", result["progress_years"] if metrics else None,
                                        res.get("reached_years"), state["reason"] if state else None,
                                        state["attempt"] if state else None, result["duration_s"] if result else None,
                                        *(res.get(k) for k in ("cpu_s", "world_s", "measuring_s", "peak_memory_mb", "max_temperature_c")),
                                        metrics["state_hash"] if metrics else None, result["checksum"] if result else None,
                                        *((c["build"]["platform"], *(unit["overrides"][k] for k in overrides),
                                           *((metrics or {}).get("rules", {}).get(k) for k in overrides),
                                           *(screen.get("sowing_margin", {}).get(k) for k in measures.MARGIN)) if screening else ())])
            if not metrics:
                continue
            every = {**metrics["history"]["milestones"], **{k: screen.get(k) for k in measures.SCREEN_MILESTONES}}
            tables["milestones.csv"].append([*head, unit["config"]["grid_level"], result["progress_years"],
                                             *(every[m] for m in stones)])
            for name, p in metrics["history"]["practices"].items():
                tables["practices.csv"].append([*head, name, *(p[k] for k in measures.PRACTICE)])
            for i, region in enumerate(metrics["history"]["regions"]):
                tables["regions.csv"].append([*head, *region, *((screen["opened"][i],) if screening else ())])
            for sample in metrics["samples"]:
                figures = dict(measures.flat(sample))
                paths.update(dict.fromkeys(figures))
                flat.append((head, unit["config"]["grid_level"], figures))
        paths = ["year", *sorted(p for p in paths if p != "year" and "settlements_by_practice" not in p)]
        tables["samples.csv"] = [["unit", "arm", "seed", "grid_level", *paths],
                                 *([*head, grid, *(figures.get(p) for p in paths)] for head, grid, figures in flat)]
        tables["figures.csv"] = [["figure", "unit", "what it is"], *([p, u, w] for p, (u, w) in figures_of(screening, version).items())]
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
    local = verbs.add_parser("keep-local")
    local.add_argument("commit")
    local.add_argument("--runner", default=os.path.join(ROOT, "build", "societas_research" + (".exe" if os.name == "nt" else "")))
    local.add_argument("--source", default="built on this machine")
    verbs.add_parser("seal").add_argument("id")
    deploy = verbs.add_parser("deploy")
    deploy.add_argument("commit")
    verbs.add_parser("declare").add_argument("plan")
    run = verbs.add_parser("run")
    run.add_argument("id")
    run.add_argument("--worker", choices=("local", "ssh"), required=True, help="local is for tests: no thermal guard")
    run.add_argument("--runner", help="the local worker's runner; default: the campaign's kept build")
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
        elif args.verb == "keep-local":
            record, said = station.keep_local(args.commit, args.runner, args.source)
            print(f"kept {record['commit']} ({said['platform']}, {said['compiler']}) in {station.build(args.commit, said['platform'])}")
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
                if args.worker == "ssh":
                    if c["build"]["platform"] != LINUX:
                        raise Refused(f"this campaign's build is for {c['build']['platform']}: it does not run over ssh")
                    transport = research.ssh_transport(args.host, args.remote_dir, c["build"]["commit"])
                else:
                    kept = station.build(c["build"]["commit"], c["build"]["platform"])
                    if not args.runner:
                        station.kept(c["build"]["commit"], c["build"]["platform"])  # (checked before it is run)
                    transport = research.local_transport(
                        os.path.join(station.root, "local-worker"), args.runner or os.path.join(kept, "societas_research"),
                        os.path.join(ROOT, "game", "assets", "terrain", "worn_land.bin"))
                ran, why = station.run(c, transport, args.limit, lambda line: print(line, flush=True))
                print(f"{ran} units run" + (f"; STOPPED: {why}" if why else ""))
                return 1 if why else 0
            elif args.verb == "seal":
                print(f"sealed {c['campaign_id']}: {station.seal(c)}")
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
