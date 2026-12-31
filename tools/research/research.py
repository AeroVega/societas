#!/usr/bin/env python3
"""The coordinator: a durable queue on Laconia, one worker, one job in flight (docs/research-station.md).

    research.py new --id <id> --seed 1 --years 200     print a manifest for this checkout's commit
    research.py submit <manifest.json>
    research.py run --worker local                     the next job, on this machine (no thermal guard)
    research.py run --worker ssh                       the next job, on Tachi over `ssh tachi`
    research.py status
    research.py show <id>
    research.py retry <id>                             queue a failed, interrupted or rejected job again

The queue is --queue, else SOCIETAS_RESEARCH_QUEUE, else a folder in the user's data folder. It holds the
authoritative manifests and results; the worker's copies are disposable.
"""
import argparse
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import protocol


class Refused(Exception):
    pass


class Unreachable(Exception):
    """The worker could not be asked, or its answer was cut short: nothing is known about the job."""


class Transport:
    """Talks to worker.py: the request on stdin, JSON lines back. The command line never holds job data."""

    def __init__(self, name, command):
        self.name, self.command = name, command

    def ask(self, verb, request, timeout):
        try:
            done = subprocess.run([*self.command, verb], input=protocol.json.dumps(request).encode(),
                                  stdout=subprocess.PIPE, timeout=timeout)
        except subprocess.TimeoutExpired:
            raise Unreachable("the worker did not answer in time") from None
        except OSError as error:
            raise Unreachable(str(error)) from None
        answer = None
        for line in done.stdout.splitlines():
            try:
                said = protocol.parse(line)
            except protocol.Invalid:
                raise Unreachable("the worker's answer is corrupt or cut short") from None
            if isinstance(said, dict) and "progress_years" not in said:
                answer = said
        if answer is None:
            raise Unreachable(f"the worker gave no answer (exit code {done.returncode})")
        return answer


def local_transport(home, runner, data):
    return Transport("local", [sys.executable, os.path.join(HERE, "worker.py"), "--home", home, "--runner", runner,
                               "--data", data, "--unguarded"])


def ssh_transport(host, folder, commit=None):
    """`commit`: a build kept in the worker's builds/<commit> (campaign.py deploy); None: the one at its top.
    Jobs, lock and thermal latch are the worker's own either way."""
    # All of it reaches the remote shell, so only plain names get through.
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._@-]*", host) or not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_./-]*", folder):
        raise Refused("the host or remote folder has characters a shell would read")
    home, more = folder, ""
    if commit is not None:
        protocol._text(commit, protocol._COMMIT, "commit")
        home = f"{folder}/builds/{commit}"
        more = f" --runner {home}/societas_research --data {home}/worn_land.bin"
    return Transport(f"ssh {host}", [
        "ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=10", "-o", "ServerAliveInterval=10",
        "-o", "ServerAliveCountMax=3", host, f"python3 {home}/worker.py --home {folder}{more}"])


class Queue:
    def __init__(self, root):
        self.root = root
        self.jobs = os.path.join(root, "jobs")
        self.lock = protocol.Lock(os.path.join(root, "coordinator.lock"))

    def __enter__(self):
        if not self.lock.acquire():
            raise Refused("another coordinator command is working on this queue")
        return self

    def __exit__(self, *exc):
        self.lock.release()

    def path(self, work_unit_id, name):
        protocol._text(work_unit_id, protocol._ID, "work_unit_id")
        return os.path.join(self.jobs, work_unit_id, name)

    def manifest(self, work_unit_id):
        return protocol.check_manifest(protocol.read(self.path(work_unit_id, "manifest.json")))

    def state(self, work_unit_id):
        return protocol.read(self.path(work_unit_id, "state.json"))

    def set_state(self, work_unit_id, state, **changes):
        old = self.state(work_unit_id)
        protocol.write_atomic(self.path(work_unit_id, "state.json"), {**old, "state": state, "reason": None,
                                                                     "updated": int(time.time()), **changes})

    def all(self):
        """(id, state) in the order submitted."""
        if not os.path.isdir(self.jobs):
            return []
        found = [(name, self.state(name)) for name in os.listdir(self.jobs)
                 if os.path.exists(os.path.join(self.jobs, name, "state.json"))]
        return sorted(found, key=lambda pair: (pair[1]["seq"], pair[0]))

    def submit(self, manifest):
        protocol.check_manifest(manifest)
        wid = manifest["work_unit_id"]
        if os.path.exists(self.path(wid, "state.json")):
            if protocol.digest(self.manifest(wid)) != protocol.digest(manifest):
                raise Refused(f"{wid} is already queued with another manifest; give this one a new work_unit_id")
            return f"{wid} was already submitted; it is {self.state(wid)['state']}"
        seq = 1 + max((s["seq"] for _, s in self.all()), default=0)
        protocol.write_atomic(self.path(wid, "manifest.json"), manifest)
        # The state goes last: a job exists once it has one.
        protocol.write_atomic(self.path(wid, "state.json"), {"state": "queued", "attempt": 1, "seq": seq, "worker": None,
                                                             "reason": None, "updated": int(time.time())})
        return f"queued {wid}"

    def retry(self, work_unit_id):
        state = self.state(work_unit_id)
        if state["state"] not in ("failed", "interrupted", "rejected"):
            raise Refused(f"{work_unit_id} is {state['state']}; only failed, interrupted or rejected jobs are retried")
        self.set_state(work_unit_id, "queued", attempt=state["attempt"] + 1, worker=None)
        return f"queued {work_unit_id}, attempt {state['attempt'] + 1}"

    def accept(self, work_unit_id, answer):
        """Takes the worker's answer for the attempt in flight. Returns a line for the user."""
        manifest, state = self.manifest(work_unit_id), self.state(work_unit_id)
        attempt = state["attempt"]
        if set(answer) == {"result"}:
            result = answer["result"]
            try:
                protocol.check_result(result, manifest, attempt)
            except (protocol.Invalid, KeyError, TypeError) as error:
                protocol.write_atomic(self.path(work_unit_id, f"refused-{attempt}.json"), {"answer": answer, "why": str(error)})
                self.set_state(work_unit_id, "interrupted", reason=f"the result was refused: {error}")
                return f"{work_unit_id}: result refused: {error}"
            protocol.write_atomic(self.path(work_unit_id, f"result-{attempt}.json"), result, replace=False)
            if result["outcome"] == "completed":
                protocol.write_atomic(self.path(work_unit_id, "result.json"), result, replace=False)
            self.set_state(work_unit_id, result["outcome"], reason=result["reason"])
            return f"{work_unit_id}: {result['outcome']}" + (f": {result['reason']}" if result["reason"] else "")
        if answer.get("busy"):
            self.set_state(work_unit_id, "queued", worker=None)
            return f"{work_unit_id}: the worker is busy; still queued"
        if answer.get("running"):
            return f"{work_unit_id}: still running on the worker"
        why = str(answer.get("error") or "the worker has no result for this attempt")
        self.set_state(work_unit_id, "interrupted", reason=why)
        return f"{work_unit_id}: interrupted: {why}"

    def run(self, transport, only=None):
        """Settles the job left in flight, or else runs the oldest queued one. Never two.
        `only`: the one queued job it may start."""
        jobs = self.all()
        in_flight = [(w, s) for w, s in jobs if s["state"] == "running"]
        if in_flight:
            wid, state = in_flight[0]
            if state["worker"] != transport.name:
                raise Refused(f"{wid} is in flight on the worker '{state['worker']}': settle it with that worker first")
            try:
                answer = transport.ask("fetch", {"work_unit_id": wid, "attempt": state["attempt"]}, timeout=60)
            except Unreachable as error:
                return f"{wid}: still in flight; the worker cannot be asked ({error})"
            return self.accept(wid, answer)
        waiting = [w for w, s in jobs if s["state"] == "queued" and only in (None, w)]
        if not waiting:
            return "nothing is queued"
        wid = waiting[0]
        manifest, attempt = self.manifest(wid), self.state(wid)["attempt"]
        self.set_state(wid, "running", worker=transport.name)
        try:
            answer = transport.ask("run", {"manifest": manifest, "attempt": attempt},
                                   timeout=manifest["limits"]["max_runtime_s"] + 90)
        except Unreachable as error:
            # It may have finished, be running still, or never have started. Ask before deciding.
            try:
                answer = transport.ask("fetch", {"work_unit_id": wid, "attempt": attempt}, timeout=60)
            except Unreachable:
                return f"{wid}: in flight, outcome unknown ({error}); run again to ask the worker"
        return self.accept(wid, answer)


def default_queue():
    base = os.environ.get("LOCALAPPDATA") or os.environ.get("XDG_DATA_HOME") or os.path.expanduser("~/.local/share")
    return os.environ.get("SOCIETAS_RESEARCH_QUEUE") or os.path.join(base, "societas", "research-queue")


def new_manifest(args):
    commit = subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT, capture_output=True, text=True, check=True).stdout.strip()
    return protocol.check_manifest({
        "protocol_version": 1, "work_unit_id": args.id, "build": {"commit": args.commit or commit},
        "experiment": protocol.EXPERIMENTS[1], "seed": args.seed, "config": {"grid_level": args.grid_level},
        "horizon_years": args.years, "sample_every_years": min(args.sample_every, args.years),
        "metrics": list(protocol.METRICS),
        "limits": {"max_runtime_s": args.max_runtime, "max_memory_mb": args.max_memory, "threads": args.threads},
    })


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--queue", default=default_queue())
    verbs = parser.add_subparsers(dest="verb", required=True)
    new = verbs.add_parser("new")
    new.add_argument("--id", required=True)
    new.add_argument("--seed", type=int, default=1)
    new.add_argument("--years", type=int, default=200)
    new.add_argument("--sample-every", type=int, default=50)
    new.add_argument("--grid-level", type=int, default=6)
    new.add_argument("--max-runtime", type=int, default=600)
    new.add_argument("--max-memory", type=int, default=1024)
    new.add_argument("--threads", type=int, default=2)
    new.add_argument("--commit", help="default: HEAD")
    verbs.add_parser("submit").add_argument("manifest")
    run = verbs.add_parser("run")
    run.add_argument("--worker", choices=("local", "ssh"), required=True)
    exe = ".exe" if os.name == "nt" else ""
    run.add_argument("--runner", default=os.path.join(ROOT, "build", "societas_research" + exe), help="local worker's runner")
    run.add_argument("--host", default="tachi")
    run.add_argument("--remote-dir", default="tachi-research", help="the worker's folder, from the remote home")
    run.add_argument("--build", metavar="COMMIT", help="a build deployed with campaign.py; default: the worker's top one")
    verbs.add_parser("status")
    verbs.add_parser("show").add_argument("id")
    verbs.add_parser("retry").add_argument("id")
    args = parser.parse_args(argv)

    try:
        if args.verb == "new":
            print(protocol.json.dumps(new_manifest(args), indent=2))
            return 0
        queue = Queue(os.path.abspath(args.queue))
        if args.verb == "status":
            print(f"queue: {queue.root}")
            for wid, s in queue.all():
                print(f"{wid:32} {s['state']:12} attempt {s['attempt']}  {s['worker'] or '-':10} {s['reason'] or ''}")
            return 0
        if args.verb == "show":
            result = queue.path(args.id, f"result-{queue.state(args.id)['attempt']}.json")
            print(protocol.json.dumps({"manifest": queue.manifest(args.id), "state": queue.state(args.id),
                                       "result": protocol.read(result) if os.path.exists(result) else None}, indent=2))
            return 0
        with queue:
            if args.verb == "submit":
                print(queue.submit(protocol.read(args.manifest)))
            elif args.verb == "retry":
                print(queue.retry(args.id))
            else:
                transport = (ssh_transport(args.host, args.remote_dir, args.build) if args.worker == "ssh" else
                             local_transport(os.path.join(queue.root, "local-worker"), args.runner,
                                             os.path.join(ROOT, "game", "assets", "terrain", "worn_land.bin")))
                line = queue.run(transport)
                print(line)
                return 0 if line.endswith(": completed") or line == "nothing is queued" else 1
        return 0
    except (Refused, protocol.Invalid, OSError, subprocess.CalledProcessError) as error:
        print(f"research: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
