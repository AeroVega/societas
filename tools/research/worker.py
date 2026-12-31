#!/usr/bin/env python3
"""Runs one work unit and keeps its result until the coordinator has it (docs/research-station.md).

    worker.py --home <folder> run      stdin: {"manifest": ..., "attempt": n}
    worker.py --home <folder> fetch    stdin: {"work_unit_id": ..., "attempt": n}

It prints JSON lines: progress while a job runs, then one of {"result": ...}, {"busy": true},
{"running": true}, {"none": true} or {"error": ...}. A work unit holds numbers and names only; the
one program run is the research runner. The thermal guard is on unless --unguarded (local runs, CI).
"""
import argparse
import hashlib
import os
import platform
import queue
import signal
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protocol
from guard import Guard


class Gone(Exception):
    """The coordinator stopped listening."""


def say(value):
    try:
        print(protocol.json.dumps(value, allow_nan=False), flush=True)
    except OSError:
        raise Gone from None


def program(path):
    return [sys.executable, path] if path.endswith(".py") else [path]


def identity(runner):
    """The runner's build, as it tells it, with the checksum of the file itself."""
    with open(runner, "rb") as f:
        sha = hashlib.sha256(f.read()).hexdigest()
    done = subprocess.run([*program(runner), "--identity"], capture_output=True, timeout=30, check=True)
    said = protocol.parse(done.stdout)
    if not isinstance(said, dict) or set(said) != {"protocol_version", "commit", "dirty", "platform", "compiler"}:
        raise protocol.Invalid("the runner does not say what it is")
    return said.pop("protocol_version"), {**said, "runner_sha256": sha}


class Job:
    def __init__(self, home, manifest, attempt, runner, data, guard):
        self.manifest, self.attempt, self.runner, self.data, self.guard = manifest, attempt, runner, data, guard
        self.guarded = guard is not None
        folder = os.path.join(home, "jobs", manifest["work_unit_id"])
        self.folder = folder
        self.result_path = os.path.join(folder, f"result-{attempt}.json")
        self.started_path = os.path.join(folder, f"started-{attempt}.json")
        self.began = time.monotonic()
        self.build = None
        self.progress = 0

    def result(self, outcome, reason, done=None):
        m, done = self.manifest, done or {}
        metrics = None
        if outcome in protocol.MEASURED:
            names = {1: ("state_hash", "samples"), 2: ("state_hash", "samples", "state_hashes", "history"),
                     3: ("state_hash", "samples", "state_hashes", "history", "rules", "screening"),
                     4: ("state_hash", "samples", "state_hashes", "history", "rules", "screening"),
                     5: ("state_hash", "samples", "state_hashes", "history", "rules", "screening"),
                     6: ("state_hash", "samples", "state_hashes", "history", "rules", "screening", "journeys"),
                     7: ("state_hash", "samples", "state_hashes", "history", "rules", "screening", "journeys", "places", "dawn")}[m["protocol_version"]]
            metrics = {name: done[name] for name in names}
        campaign = {} if m["protocol_version"] == 1 else {"campaign": m["campaign"]}
        figures = {} if m["protocol_version"] == 1 else {name: done.get(name) for name in protocol.RUN_FIGURES}
        if m["protocol_version"] in protocol.SCREENING:
            campaign["overrides"] = m["overrides"]
        return protocol.seal({
            **campaign, "protocol_version": m["protocol_version"], "work_unit_id": m["work_unit_id"], "attempt": self.attempt,
            "manifest_sha256": protocol.digest(m), "build": self.build, "experiment": m["experiment"],
            "seed": m["seed"], "config": m["config"], "horizon_years": m["horizon_years"],
            "sample_every_years": m["sample_every_years"], "requested_metrics": m["metrics"],
            "outcome": outcome, "reason": reason, "progress_years": done.get("years_completed", self.progress),
            "duration_s": round(time.monotonic() - self.began, 3),
            "resources": {"peak_memory_mb": done.get("peak_memory_mb"), "cpu_s": done.get("cpu_s"),
                          "threads": m["limits"]["threads"],
                          "max_temperature_c": self.guard.hottest if self.guard else None, **figures},
            "worker": {"host": platform.node() or "unknown", "guarded": self.guarded},
            "metrics": metrics,
        })

    def publish(self, result):
        protocol.write_atomic(self.result_path, result, replace=False)
        return protocol.read(self.result_path)  # the one that was there first stands

    def refusal(self):
        """Why this job may not run here, or None."""
        if not os.path.isfile(self.runner):
            return "the worker has no research runner"
        try:
            version, self.build = identity(self.runner)
        except (OSError, subprocess.SubprocessError, protocol.Invalid) as error:
            return f"the runner cannot be identified: {error}"
        if type(version) is not int or version < self.manifest["protocol_version"]:
            return f"the runner speaks protocol {version}, not {self.manifest['protocol_version']}"
        if self.build["commit"] != self.manifest["build"]["commit"]:
            return f"the runner is built from {self.build['commit']}, not {self.manifest['build']['commit']}"
        if self.build["dirty"] is not False:
            return "the runner is built from uncommitted source"
        if self.guard and self.manifest["protocol_version"] >= 5:
            limits = self.manifest["limits"]
            if (self.manifest["config"]["grid_level"] != 6 or limits["threads"] != 2
                    or limits["max_runtime_s"] > 120 or limits["max_memory_mb"] > 1024):
                return "outside Tachi's commissioned envelope"
        return self.guard.before() if self.guard else None

    def run(self):
        why = self.refusal()
        if why:
            # Not kept: once the cause is gone, the same attempt may be tried.
            return self.result("rejected", why)
        m, limits = self.manifest, self.manifest["limits"]
        command = [*program(self.runner), "--seed", str(m["seed"]), "--years", str(m["horizon_years"]),
                   "--sample-every", str(m["sample_every_years"]), "--grid-level", str(m["config"]["grid_level"]),
                   "--metrics", ",".join(m["metrics"]), "--threads", str(limits["threads"]),
                   "--max-seconds", str(limits["max_runtime_s"]), "--max-memory-mb", str(limits["max_memory_mb"]),
                   "--data", self.data, "--heartbeat"]
        if m["protocol_version"] >= 2:
            command += ["--stop-after-s", str(limits["stop_after_s"]), "--stop-at-memory-mb", str(limits["stop_at_memory_mb"])]
        if m["protocol_version"] in protocol.SCREENING:  # (a runner is one process for one work unit: nothing outlives it)
            command += ["--sow-people", str(m["overrides"]["sow_people"]), "--split-crowding", str(m["overrides"]["split_crowding"])]
        if m["protocol_version"] >= 5:
            command += ["--plots", str(m["overrides"]["plots"])]
        if m["protocol_version"] >= 7 and m["overrides"]["dawn"] != "none":
            command += ["--dawn", m["overrides"]["dawn"]]
        if m["protocol_version"] >= 6:
            command += ["--rounds", str(m["overrides"]["rounds"]), "--fission", str(m["overrides"]["fission"])]
        if self.guard:
            command = self.guard.wrap(command, limits)
        # The verified identity is kept now: if this process dies, its record must still name the build.
        protocol.write_atomic(self.started_path, {"build": self.build, "guarded": self.guarded})
        try:
            return self.publish(self.supervise(command, limits))
        except (Gone, KeyboardInterrupt):
            self.publish(self.result("interrupted", "the connection or the worker was stopped during the run"))
            raise

    def supervise(self, command, limits):
        own_group = {"start_new_session": True} if os.name != "nt" else {}
        child = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                 **own_group)
        lines, errors = queue.Queue(), []

        def read_output():
            for line in child.stdout:
                lines.put(line)
            lines.put(None)

        readers = [threading.Thread(target=read_output, daemon=True),
                   threading.Thread(target=lambda: errors.extend(child.stderr.read()[-2000:].decode(errors="replace")),
                                    daemon=True)]
        for t in readers:
            t.start()
        done, stopped, tick = None, None, 0.0
        try:
            while True:
                try:
                    line = lines.get(timeout=0.2)
                except queue.Empty:
                    line = b""
                if line is None:
                    break
                if line:
                    try:
                        said = protocol.parse(line)
                        if "progress_years" in said:
                            self.progress = said["progress_years"]
                        else:
                            done = said
                    except (protocol.Invalid, TypeError):
                        stopped = ("failed", "the runner printed something that is not its output")
                        break
                if time.monotonic() - tick >= 1.0:
                    tick = time.monotonic()
                    why = self.guard.during() if self.guard else None
                    if why:
                        stopped = ("interrupted", why)
                        break
                    if tick - self.began > limits["max_runtime_s"] + 5:
                        stopped = ("failed", "over the time limit")
                        break
                    try:
                        child.stdin.write(b"\n")
                        child.stdin.flush()
                    except OSError:
                        pass  # it has ended
                    say({"progress_years": self.progress})
        finally:
            if child.poll() is None and (done is None or stopped):
                self.kill(child)
            try:
                child.wait(timeout=15)
            except subprocess.TimeoutExpired:
                self.kill(child)
                child.wait()
            for t in readers:
                t.join(timeout=5)
            for pipe in (child.stdin, child.stdout, child.stderr):
                try:
                    pipe.close()
                except OSError:
                    pass  # unsent heartbeats

        if stopped:
            return self.result(*stopped)
        code = child.returncode
        if code == 0 and done is not None:
            try:
                result = self.result(*self.ending(done), done)
                protocol.check_result(result, self.manifest, self.attempt)
                return result
            except (protocol.Invalid, KeyError, TypeError) as error:
                return self.result("failed", f"the runner's output is not valid: {error}")
        said = "".join(errors).strip() or "no message"
        if code < 0:
            return self.result("interrupted", f"the runner was killed by signal {-code}: {said}")
        return self.result("failed", f"the runner exited with code {code}: {said}")

    def ending(self, done):
        """The outcome and reason of a run that ended by itself."""
        stopped = done.get("stopped")
        if stopped is None:
            return "completed", None
        limit = protocol.STOPS[stopped]
        return "censored", (f"stopped at its {stopped} budget ({limit} {self.manifest['limits'][limit]}) in year "
                            f"{done['reached_years']}; measured to year {done['years_completed']}")

    @staticmethod
    def kill(child):
        try:
            if os.name == "nt":
                child.kill()
            else:
                os.killpg(child.pid, signal.SIGKILL)
        except OSError:
            pass


def recover(home, work_unit_id, attempt):
    """The result of an attempt: the stored one, one written now for an attempt whose worker died before
    it could, or None if it never started. Call with the worker's lock held."""
    folder = os.path.join(home, "jobs", work_unit_id)
    path = os.path.join(folder, f"result-{attempt}.json")
    started = os.path.join(folder, f"started-{attempt}.json")
    if os.path.exists(path):
        return protocol.read(path)
    if not os.path.exists(started):
        return None
    job = Job(home, protocol.check_manifest(protocol.read(os.path.join(folder, "manifest.json"))), attempt,
              None, None, None)
    marker = protocol.read(started)
    protocol._keys(marker, ("build", "guarded"), "started marker")
    job.build, job.guarded = marker["build"], marker["guarded"]
    result = job.result("interrupted", "the worker died before it wrote a result")
    result["duration_s"] = 0  # unknown
    result = protocol.seal(result)
    protocol.check_record(result)
    return job.publish(result)


def handle(args, request):
    home = os.path.abspath(args.home)
    lock = protocol.Lock(os.path.join(home, "worker.lock"))
    if args.command == "fetch":
        if not isinstance(request, dict) or set(request) != {"work_unit_id", "attempt"}:
            raise protocol.Invalid("fetch takes work_unit_id and attempt")
        protocol._text(request["work_unit_id"], protocol._ID, "work_unit_id")
        protocol._whole(request["attempt"], 1, 10**6, "attempt")
        if not lock.acquire():
            return {"running": True}
        try:
            result = recover(home, request["work_unit_id"], request["attempt"])
            return {"none": True} if result is None else {"result": result}
        finally:
            lock.release()

    if not isinstance(request, dict) or set(request) != {"manifest", "attempt"}:
        raise protocol.Invalid("run takes manifest and attempt")
    manifest = protocol.check_manifest(request["manifest"])
    protocol._whole(request["attempt"], 1, 10**6, "attempt")
    runner = os.path.abspath(args.runner or os.path.join(home, "societas_research"))
    data = os.path.abspath(args.data or os.path.join(home, "worn_land.bin"))
    guard = None if args.unguarded else Guard(home)
    job = Job(home, manifest, request["attempt"], runner, data, guard)
    if not lock.acquire():
        return {"busy": True}
    try:
        # One ID names one manifest, for ever.
        named = os.path.join(job.folder, "manifest.json")
        protocol.write_atomic(named, manifest, replace=False)
        if protocol.digest(protocol.read(named)) != protocol.digest(manifest):
            return {"error": "this work_unit_id already names another manifest on the worker"}
        stored = recover(home, manifest["work_unit_id"], request["attempt"])
        if stored is not None:
            return {"result": stored}  # asked twice, or the worker died: never run again
        return {"result": job.run()}
    finally:
        lock.release()


def stop(signum, frame):
    raise KeyboardInterrupt


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--home", required=True)
    parser.add_argument("--runner", help="default: <home>/societas_research")
    parser.add_argument("--data", help="default: <home>/worn_land.bin")
    parser.add_argument("--unguarded", action="store_true", help="no thermal guard: never on Tachi")
    parser.add_argument("command", choices=("run", "fetch"))
    args = parser.parse_args()
    for name in ("SIGTERM", "SIGHUP"):
        if hasattr(signal, name):
            signal.signal(getattr(signal, name), stop)
    try:
        say(handle(args, protocol.parse(sys.stdin.buffer.read(protocol.MAX_BYTES + 1))))
        return 0
    except (protocol.Invalid, OSError) as error:
        say({"error": str(error)})
        return 2
    except (Gone, KeyboardInterrupt):
        os.dup2(os.open(os.devnull, os.O_WRONLY), sys.stdout.fileno())  # nothing left to flush to
        return 1


if __name__ == "__main__":
    sys.exit(main())
