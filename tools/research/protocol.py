"""The work-unit and result formats, version 1 (docs/research-station.md).

Both ends use this file: the coordinator before it queues and before it accepts, the worker before it runs.
Every object has an exact set of keys, so nothing unknown gets through.
"""
import hashlib
import json
import os
import re
import tempfile

VERSION = 1
EXPERIMENTS = ("settlement_growth",)
METRICS = ("population", "settlements", "technology")
OUTCOMES = ("completed", "failed", "interrupted", "rejected")
MAX_BYTES = 4 * 1024 * 1024
MAX_SAMPLES = 201

_ID = re.compile(r"[a-z0-9][a-z0-9_-]{2,63}")
_COMMIT = re.compile(r"[0-9a-f]{40}")
_HASH64 = re.compile(r"[0-9a-f]{64}")


class Invalid(ValueError):
    pass


def _need(ok, what):
    if not ok:
        raise Invalid(what)


def _keys(value, names, what):
    _need(isinstance(value, dict), f"{what} must be an object")
    missing, extra = set(names) - set(value), set(value) - set(names)
    _need(not missing and not extra, f"{what}: missing {sorted(missing)}, unknown {sorted(extra)}")


def _whole(value, least, most, what):
    _need(type(value) is int and least <= value <= most, f"{what} must be a whole number from {least} to {most}")


def _amount(value, what):
    _need(type(value) in (int, float) and 0 <= value < 1e15, f"{what} must be a number, 0 or more")


def _text(value, pattern, what):
    _need(isinstance(value, str) and pattern.fullmatch(value) is not None, f"{what} is malformed: {value!r:.80}")


def _pairs(pairs):
    out = {}
    for key, value in pairs:
        _need(key not in out, f"duplicate key {key!r}")
        out[key] = value
    return out


def _no_constant(name):
    raise Invalid(f"{name} is not JSON")


def parse(data):
    """JSON from untrusted bytes or text: bounded, no duplicate keys, no NaN."""
    _need(len(data) <= MAX_BYTES, "too large")
    try:
        return json.loads(data, object_pairs_hook=_pairs, parse_constant=_no_constant)
    except (UnicodeDecodeError, json.JSONDecodeError, RecursionError) as error:
        raise Invalid(f"not JSON: {error}") from None


def digest(value):
    """SHA-256 of the canonical form, so that spacing and key order do not count."""
    text = json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=True, allow_nan=False)
    return hashlib.sha256(text.encode("ascii")).hexdigest()


def write_atomic(path, value, replace=True):
    """Writes JSON so that a reader sees the whole file or none of it.
    With replace=False an existing file is kept and False returned."""
    folder = os.path.dirname(os.path.abspath(path))
    os.makedirs(folder, exist_ok=True)
    handle, temp = tempfile.mkstemp(dir=folder, prefix=".partial-")
    try:
        with os.fdopen(handle, "w", encoding="utf-8", newline="\n") as f:
            json.dump(value, f, indent=2, allow_nan=False)
            f.write("\n")
            f.flush()
            os.fsync(f.fileno())
        if replace:
            os.replace(temp, path)
            return True
        try:
            os.link(temp, path)  # fails if the name is taken, unlike a rename on Linux
            return True
        except FileExistsError:
            return False
    finally:
        if os.path.exists(temp):
            os.remove(temp)


def read(path):
    with open(path, "rb") as f:
        return parse(f.read(MAX_BYTES + 1))


def check_manifest(m):
    _keys(m, ("protocol_version", "work_unit_id", "build", "experiment", "seed", "config",
              "horizon_years", "sample_every_years", "metrics", "limits"), "manifest")
    _need(type(m["protocol_version"]) is int and m["protocol_version"] == VERSION, f"protocol_version must be {VERSION}")
    _text(m["work_unit_id"], _ID, "work_unit_id")
    _keys(m["build"], ("commit",), "build")
    _text(m["build"]["commit"], _COMMIT, "build.commit")
    _need(m["experiment"] in EXPERIMENTS, f"unknown experiment: {m['experiment']!r:.80}")
    _whole(m["seed"], 0, 2**53 - 1, "seed")
    _keys(m["config"], ("grid_level",), "config")
    _whole(m["config"]["grid_level"], 5, 7, "config.grid_level")
    _whole(m["horizon_years"], 1, 2000, "horizon_years")
    _whole(m["sample_every_years"], 1, m["horizon_years"], "sample_every_years")
    _need(m["horizon_years"] / m["sample_every_years"] <= MAX_SAMPLES - 1, "too many samples")
    wanted = m["metrics"]
    _need(isinstance(wanted, list) and wanted and all(x in METRICS for x in wanted) and len(set(wanted)) == len(wanted),
          f"metrics must list some of {METRICS}, once each")
    _keys(m["limits"], ("max_runtime_s", "max_memory_mb", "threads"), "limits")
    _whole(m["limits"]["max_runtime_s"], 1, 3600, "limits.max_runtime_s")
    _whole(m["limits"]["max_memory_mb"], 64, 4096, "limits.max_memory_mb")
    _whole(m["limits"]["threads"], 1, 2, "limits.threads")
    return m


def sample_years(horizon, every):
    """The years a finished run measures: 0, each step of `every`, and the horizon."""
    return [0, *range(every, horizon, every), horizon]


def check_metrics(metrics, manifest):
    _keys(metrics, ("state_hash", "samples"), "metrics")
    _text(metrics["state_hash"], re.compile(r"[0-9a-f]{16}"), "metrics.state_hash")
    samples = metrics["samples"]
    _need(isinstance(samples, list) and len(samples) <= MAX_SAMPLES, "metrics.samples: wrong count")
    for s in samples:
        _keys(s, ["year", *manifest["metrics"]], "sample")
        _amount(s["year"], "year")
        if "population" in s:
            _keys(s["population"], ("total",), "population")
            _amount(s["population"]["total"], "population.total")
        if "settlements" in s:
            _keys(s["settlements"], ("villages", "bands", "peoples", "largest"), "settlements")
            for name, value in s["settlements"].items():
                _amount(value, f"settlements.{name}")
        if "technology" in s:
            t = s["technology"]
            _keys(t, ("practices", "settlements_by_practice"), "technology")
            _need(isinstance(t["settlements_by_practice"], dict), "settlements_by_practice must be an object")
            _need(t["practices"] == len(t["settlements_by_practice"]), "technology.practices does not match its list")
            for counts in t["settlements_by_practice"].values():
                _keys(counts, ("known", "used"), "practice")
                _whole(counts["known"], 0, 10**7, "known")
                _whole(counts["used"], 0, 10**7, "used")
    wanted = sample_years(manifest["horizon_years"], manifest["sample_every_years"])
    _need([s["year"] for s in samples] == wanted, "the samples are not of the scheduled years: some are missing or extra")


def seal(result):
    """Adds the checksum of everything else."""
    result["checksum"] = digest({k: v for k, v in result.items() if k != "checksum"})
    return result


def check_record(r):
    """Raises unless `r` is a whole, untouched result that agrees with itself. Needs no manifest."""
    _keys(r, ("protocol_version", "work_unit_id", "attempt", "manifest_sha256", "build", "experiment", "seed",
              "config", "horizon_years", "sample_every_years", "requested_metrics", "outcome", "reason",
              "progress_years", "duration_s", "resources", "worker", "metrics", "checksum"), "result")
    _text(r["checksum"], _HASH64, "checksum")
    _need(r["checksum"] == digest({k: v for k, v in r.items() if k != "checksum"}), "checksum does not match: corrupt result")
    _keys(r["resources"], ("peak_memory_mb", "cpu_s", "threads", "max_temperature_c"), "resources")
    for name, value in r["resources"].items():
        if value is not None:
            _amount(value, f"resources.{name}")
    # What the result says was asked must itself be a work unit. (The limits are not repeated in it.)
    asked = check_manifest({
        "protocol_version": r["protocol_version"], "work_unit_id": r["work_unit_id"], "build": {"commit": "0" * 40},
        "experiment": r["experiment"], "seed": r["seed"], "config": r["config"], "horizon_years": r["horizon_years"],
        "sample_every_years": r["sample_every_years"], "metrics": r["requested_metrics"],
        "limits": {"max_runtime_s": 1, "max_memory_mb": 64, "threads": r["resources"]["threads"]},
    })
    _whole(r["attempt"], 1, 10**6, "attempt")
    _text(r["manifest_sha256"], _HASH64, "manifest_sha256")
    _need(r["outcome"] in OUTCOMES, "unknown outcome")
    _amount(r["progress_years"], "progress_years")
    _amount(r["duration_s"], "duration_s")
    _keys(r["worker"], ("host", "guarded"), "worker")
    _need(isinstance(r["worker"]["host"], str) and isinstance(r["worker"]["guarded"], bool), "worker is malformed")
    build = r["build"]
    if build is not None:
        _keys(build, ("commit", "dirty", "platform", "compiler", "runner_sha256"), "build")
        _text(build["runner_sha256"], _HASH64, "build.runner_sha256")
    if r["outcome"] != "rejected":
        _need(build is not None and isinstance(build["commit"], str) and _COMMIT.fullmatch(build["commit"]) is not None
              and build["dirty"] is False, "no verified build identity")
    if r["outcome"] == "completed":
        _need(r["reason"] is None, "a completed result gives no reason")
        _need(r["progress_years"] == r["horizon_years"], "completed short of or past the horizon")
        check_metrics(r["metrics"], asked)
    else:
        _need(isinstance(r["reason"], str) and r["reason"] != "", "an unfinished result must say why")
        _need(r["metrics"] is None, "an unfinished result carries no metrics")
    return r


def check_result(r, manifest, attempt):
    """Raises unless `r` is a sound answer to this very attempt at this very manifest."""
    check_record(r)
    for key, asked in (("work_unit_id", "work_unit_id"), ("experiment", "experiment"), ("seed", "seed"),
                       ("config", "config"), ("horizon_years", "horizon_years"),
                       ("sample_every_years", "sample_every_years"), ("requested_metrics", "metrics")):
        _need(r[key] == manifest[asked], f"{key} is not the manifest's: a result of another experiment")
    _need(r["manifest_sha256"] == digest(manifest), "manifest_sha256 differs: a result of another experiment")
    _need(r["attempt"] == attempt, "a result of another attempt")
    if r["outcome"] != "rejected":
        _need(r["build"]["commit"] == manifest["build"]["commit"], "built from other source than the manifest names")
    return r


class Lock:
    """An operating-system file lock: it goes with the process, however that ends."""

    def __init__(self, path):
        self.path, self.file = path, None

    def acquire(self):
        os.makedirs(os.path.dirname(os.path.abspath(self.path)), exist_ok=True)
        f = open(self.path, "a+b")
        try:
            if os.name == "nt":
                import msvcrt
                f.seek(0)
                msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            f.close()
            return False
        self.file = f
        return True

    def release(self):
        if self.file:
            if os.name == "nt":
                import msvcrt
                self.file.seek(0)
                msvcrt.locking(self.file.fileno(), msvcrt.LK_UNLCK, 1)
            self.file.close()
            self.file = None
