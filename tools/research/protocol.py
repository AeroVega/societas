"""The work-unit and result formats, versions 1 to 7 (docs/research-station.md).

Both ends use this file: the coordinator before it queues and before it accepts, the worker before it runs.
Every object has an exact set of keys, so nothing unknown gets through.
"""
import hashlib
import json
import os
import re
import tempfile

import measures

VERSION = 7  # the newest; older work units and their results keep their form and meaning
EXPERIMENTS = {1: "settlement_growth", 2: "civilization_baseline", 3: "farming_migration_screen", 4: "farming_migration_screen", 5: "gradual_agriculture",
               6: "before_the_village", 7: "dawn_of_peoples"}
METRICS = ("population", "settlements", "technology")
BASELINE_METRICS = (*METRICS, "exploration", "subsistence", "cultures", "supply", "health")
SCREEN_METRICS = (*BASELINE_METRICS, "expansion")
# Version 4 adds the established footholds: a settled place on a landmass, not a band or camp (measures.ESTABLISHED).
ESTABLISHED_METRICS = (*SCREEN_METRICS, "established")
# The versions whose work units set research rules and carry a screening.
ADOPTION_METRICS = (*ESTABLISHED_METRICS, "adoption")
MOBILITY_METRICS = (*ADOPTION_METRICS, "mobility")
EARLY_METRICS = (*MOBILITY_METRICS, "early")
SCREENING = (3, 4, 5, 6, 7)
# The only research rules a version 3 work unit may set, with the range that has been studied
# (people::ResearchRules; the game's own values are the first of one and the last of the other).
OVERRIDES = {"sow_people": (1.45, 12), "split_crowding": (0.1, 1)}
CONTROL = {"sow_people": 1.45, "split_crowding": 1.0}
# Version 6: two switches (sim/mobility.h), with everything else at the game's own.
SWITCHES = ("rounds", "fission")
MOBILE_CONTROL = {**CONTROL, "plots": 0, "rounds": 0, "fission": 0}
# Version 7: the experimental model of early peoples, whole or in part (sim/dawn.h), with everything else at the
# game's own. Only on the game's own planet: level 6 is retired as a basis for choosing (docs/research-station.md).
DAWN = ("none", "ground", "ground+branch", "ground+gradual", "all", "refined")
DAWN_CONTROL = {**MOBILE_CONTROL, "dawn": "none"}
# censored (version 2): stopped at its time or memory budget, with every sample up to `progress_years`.
OUTCOMES = {1: ("completed", "failed", "interrupted", "rejected"),
            2: ("completed", "censored", "failed", "interrupted", "rejected")}
OUTCOMES[3] = OUTCOMES[2]
OUTCOMES[7] = OUTCOMES[6] = OUTCOMES[5] = OUTCOMES[4] = OUTCOMES[2]
MEASURED = ("completed", "censored")
STOPS = {"time": "stop_after_s", "memory": "stop_at_memory_mb"}
MAX_BYTES = 16 * 1024 * 1024
MAX_SAMPLES = 201

_ID = re.compile(r"[a-z0-9][a-z0-9_-]{2,63}")
_COMMIT = re.compile(r"[0-9a-f]{40}")
_HASH64 = re.compile(r"[0-9a-f]{64}")
_HASH16 = re.compile(r"[0-9a-f]{16}")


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


def _version(value):
    version = value.get("protocol_version") if isinstance(value, dict) else None
    _need(type(version) is int and version in EXPERIMENTS, f"protocol_version must be one of {list(EXPERIMENTS)}")
    return version


def check_overrides(o, version=3):
    if version == 7:
        _keys(o, DAWN_CONTROL, "overrides")
        _need(isinstance(o["dawn"], str) and o["dawn"] in DAWN
              and all(type(o[k]) in (int, float) and o[k] == v for k, v in MOBILE_CONTROL.items()),
              f"only the experimental model may be asked for, as one of {DAWN}, with every other rule the game's own")
        return o
    if version == 6:
        _keys(o, MOBILE_CONTROL, "overrides")
        _need(all(type(o[k]) is int and o[k] in (0, 1) for k in SWITCHES)
              and all(type(o[k]) in (int, float) and o[k] == MOBILE_CONTROL[k] for k in ("sow_people", "split_crowding", "plots")),
              "only rounds and fission may be switched on, with the original bars and no plots")
        return o
    if version == 5:
        _keys(o, (*CONTROL, "plots"), "overrides")
        _need(type(o["plots"]) in (int, float) and o["plots"] in (0, 0.001, 0.005, 0.02)
              and all(type(o[k]) in (int, float) and o[k] == v for k, v in CONTROL.items()),
              "only the declared plot rates with both original bars are allowed")
        return o
    _keys(o, OVERRIDES, "overrides")
    for name, (least, most) in OVERRIDES.items():
        _need(type(o[name]) in (int, float) and least <= o[name] <= most,
              f"overrides.{name} must be from {least} to {most}: nothing else has been studied")
    return o


def check_manifest(m):
    version = _version(m)
    _keys(m, ("protocol_version", "work_unit_id", "build", "experiment", "seed", "config",
              "horizon_years", "sample_every_years", "metrics", "limits",
              *(("campaign",) if version >= 2 else ()), *(("overrides",) if version in SCREENING else ())), "manifest")
    _text(m["work_unit_id"], _ID, "work_unit_id")
    _keys(m["build"], ("commit",), "build")
    _text(m["build"]["commit"], _COMMIT, "build.commit")
    _need(m["experiment"] == EXPERIMENTS[version], f"unknown experiment: {m['experiment']!r:.80}")
    _whole(m["seed"], 0, 2**53 - 1, "seed")
    _keys(m["config"], ("grid_level",), "config")
    _whole(m["config"]["grid_level"], 8 if version >= 7 else 5, 7 if version == 1 else 8, "config.grid_level")
    _whole(m["horizon_years"], 1, 2000, "horizon_years")
    _whole(m["sample_every_years"], 1, m["horizon_years"], "sample_every_years")
    _need(m["horizon_years"] / m["sample_every_years"] <= MAX_SAMPLES - 1, "too many samples")
    wanted = m["metrics"]
    if version == 1:
        _need(isinstance(wanted, list) and wanted and all(x in METRICS for x in wanted) and len(set(wanted)) == len(wanted),
              f"metrics must list some of {METRICS}, once each")
    if version >= 2:
        measured = {2: BASELINE_METRICS, 3: SCREEN_METRICS, 4: ESTABLISHED_METRICS, 5: ADOPTION_METRICS, 6: MOBILITY_METRICS, 7: EARLY_METRICS}[version]
        _need(wanted == list(measured), f"metrics must be {measured}")
        _keys(m["campaign"], ("id", "sha256"), "campaign")
        _text(m["campaign"]["id"], _ID, "campaign.id")
        _text(m["campaign"]["sha256"], _HASH64, "campaign.sha256")
    if version in SCREENING:
        check_overrides(m["overrides"], version)
    _keys(m["limits"], ("max_runtime_s", "max_memory_mb", "threads",
                        *(("stop_after_s", "stop_at_memory_mb") if version >= 2 else ())), "limits")
    _whole(m["limits"]["max_runtime_s"], 1, 3600, "limits.max_runtime_s")
    _whole(m["limits"]["max_memory_mb"], 64, 4096, "limits.max_memory_mb")
    _whole(m["limits"]["threads"], 1, 2, "limits.threads")
    if version >= 2:
        _whole(m["limits"]["stop_after_s"], 1, m["limits"]["max_runtime_s"], "limits.stop_after_s")
        _whole(m["limits"]["stop_at_memory_mb"], 64, m["limits"]["max_memory_mb"], "limits.stop_at_memory_mb")
    return m


def sample_years(horizon, every):
    """The years a finished run measures: 0, each step of `every`, and the horizon."""
    return [0, *range(every, horizon, every), horizon]


def _check_technology(t):
    _keys(t, ("practices", "settlements_by_practice"), "technology")
    _need(isinstance(t["settlements_by_practice"], dict), "settlements_by_practice must be an object")
    _need(t["practices"] == len(t["settlements_by_practice"]), "technology.practices does not match its list")
    for counts in t["settlements_by_practice"].values():
        _keys(counts, ("known", "used"), "practice")
        _whole(counts["known"], 0, 10**7, "known")
        _whole(counts["used"], 0, 10**7, "used")


def _check_baseline_sample(s, version):
    """Every figure measures.py names for the sections the sample has, and no other."""
    figures = dict(measures.flat(s))
    for path, value in figures.items():
        what = measures.definition(path)
        _need(what is not None or value == {}, f"unknown figure: {path:.80}")
        _need(version >= 4 or not path.startswith("established."), f"{path:.80} is a protocol 4 figure")
        _need(version >= 6 or not path.startswith("mobility."), f"{path:.80} is a protocol 6 figure")
        _need(version >= 7 or not path.startswith("early."), f"{path:.80} is a protocol 7 figure")
        if what is not None and not (value is None and what[0].endswith("?")):
            _amount(value, path)
    asked = (*(measures.ADOPTION if version >= 5 else ()), *(measures.MOBILITY if version >= 6 else ()), *(p for p in measures.EARLY if version >= 7 and (not p.startswith("early.model.") or "model" in s["early"])), *measures.SAMPLE, *(measures.SCREEN if "expansion" in s else ()), *(measures.ESTABLISHED if "established" in s else ()))
    missing = [path for path in asked if "*" not in path and path not in figures]
    _need(not missing, f"figures missing: {missing[:5]}")


def _check_history(h, regions=20000):
    """The history up to the last sample (sim/research/instruments.cpp, history())."""
    _keys(h, ("milestones", "practices", "landmasses", "regions"), "history")
    _keys(h["milestones"], measures.MILESTONES, "history.milestones")
    for name, year in h["milestones"].items():
        _need(year is None or (type(year) in (int, float) and 0 <= year <= 2001), f"milestones.{name} is not a year")
    _need(isinstance(h["practices"], dict) and len(h["practices"]) <= 255, "history.practices is malformed")
    for name, p in h["practices"].items():
        _keys(p, measures.PRACTICE, f"history.practices.{name:.40}")
        for key, value in p.items():
            if value is not None or key not in ("known", "used", "tenth", "half"):
                _amount(value, f"practices.{name:.40}.{key}")
    for name, width in (("landmasses", 6), ("regions", 8)):
        rows = h[name]
        _need(isinstance(rows, list) and len(rows) <= regions, f"history.{name} is malformed")
        for row in rows:
            _need(isinstance(row, list) and len(row) == width
                  and all(v is None or (type(v) in (int, float) and -180 <= v < 1e15) for v in row), f"history.{name}: bad row")


def _check_screening(screening, regions):
    """What a screening run adds to its history (sim/research/instruments.cpp, screening())."""
    _keys(screening, (*measures.SCREEN_MILESTONES, "sowing_margin", "opened"), "screening")
    year = lambda v: v is None or (type(v) in (int, float) and 0 <= v <= 2001)
    for name in measures.SCREEN_MILESTONES:
        _need(year(screening[name]), f"screening.{name} is not a year")
    _keys(screening["sowing_margin"], measures.MARGIN, "screening.sowing_margin")
    for name, value in screening["sowing_margin"].items():
        if value is not None or name == "sowings":
            _amount(value, f"screening.sowing_margin.{name}")
    opened = screening["opened"]
    _need(isinstance(opened, list) and len(opened) == regions and all(map(year, opened)),
          "screening.opened: one year or null for each region of the map")


def _check_journeys(j, regions):
    """Who founded what from where, and each region's stays (sim/research/instruments.cpp, journeys())."""
    _keys(j, ("founded", "foundings", "stays"), "journeys")
    _whole(j["founded"], 0, 10**7, "journeys.founded")
    for name, width, most in (("foundings", 7, 4000), ("stays", 3, regions)):
        rows = j[name]
        _need(isinstance(rows, list) and len(rows) <= most, f"journeys.{name} is malformed")
        for row in rows:
            _need(isinstance(row, list) and len(row) == width and all(type(v) in (int, float) and -180 <= v < 1e9 for v in row),
                  f"journeys.{name}: bad row")
    _need(len(j["foundings"]) == min(j["founded"], 4000), "journeys.foundings: not as many as were founded")
    _need(len(j["stays"]) == regions, "journeys.stays: one row for each region of the map")


def rows(text):
    """The rows of a table told as one string (sim/research/early.h)."""
    return [row.split(",") for row in text.split(";")] if text else []


_ROWS = re.compile(r"[a-z0-9_.,;-]*")


def _check_table(text, widths, what):
    _need(isinstance(text, str) and _ROWS.fullmatch(text) is not None, f"{what} is malformed")
    _need(all(len(row) in widths for row in rows(text)), f"{what}: bad row")


def _check_early(metrics, samples, on):
    """Where everyone lived at each sample, and an experimental world's own events (sim/research/early.h)."""
    places = metrics["places"]
    _need(isinstance(places, list) and all(isinstance(p, list) and len(p) == 2 for p in places)
          and [p[0] for p in places] == [s["year"] for s in samples], "metrics.places: one table for each sample")
    for _, text in places:
        _check_table(text, (7,), "metrics.places")
    _keys(metrics["dawn"], ("unkept", "events"), "metrics.dawn")
    _amount(metrics["dawn"]["unkept"], "metrics.dawn.unkept")
    _check_table(metrics["dawn"]["events"], (11, 22), "metrics.dawn.events")
    _need(on or not metrics["dawn"]["events"], "the game's own world has events of the experimental model")
    _need(all(("model" in s["early"]) == on for s in samples), "the experimental model's figures go with the model")


def check_metrics(metrics, manifest, reached=None):
    """`reached`: the last sample of a run cut short; None for a whole one."""
    version = manifest["protocol_version"]
    _keys(metrics, ("state_hash", "samples", *(("state_hashes", "history") if version >= 2 else ()),
                    *(("rules", "screening") if version in SCREENING else ()), *(("journeys",) if version >= 6 else ()),
                    *(("places", "dawn") if version >= 7 else ())), "metrics")
    _text(metrics["state_hash"], _HASH16, "metrics.state_hash")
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
            _check_technology(s["technology"])
        if version >= 2:
            _check_baseline_sample(s, version)
    wanted = sample_years(manifest["horizon_years"], manifest["sample_every_years"])
    if reached is not None:
        wanted = [y for y in wanted if y <= reached]
        _need(wanted[-1] == reached, "a run cut short ends at a scheduled sample")
    _need([s["year"] for s in samples] == wanted, "the samples are not of the scheduled years: some are missing or extra")
    if version >= 2:
        hashes = metrics["state_hashes"]
        _need(isinstance(hashes, list) and len(hashes) == len(samples), "metrics.state_hashes: one for each sample")
        for h in hashes:
            _text(h, _HASH16, "metrics.state_hashes")
        _need(hashes[-1] == metrics["state_hash"], "the state hash is not the last sample's")
        _check_history(metrics["history"])
    if version in SCREENING:
        _need(check_overrides(metrics["rules"], version) == manifest["overrides"], "the rules in effect are not the rules asked for")
        _check_screening(metrics["screening"], len(metrics["history"]["regions"]))
    if version >= 6:
        _check_journeys(metrics["journeys"], len(metrics["history"]["regions"]))
    if version >= 7:
        _check_early(metrics, samples, manifest["overrides"]["dawn"] != "none")


RUN_FIGURES = ("timeline", "world_s", "world_cpu_s", "measuring_s", "reached_years")


def seal(result):
    """Adds the checksum of everything else."""
    result["checksum"] = digest({k: v for k, v in result.items() if k != "checksum"})
    return result


def check_record(r):
    """Raises unless `r` is a whole, untouched result that agrees with itself. Needs no manifest."""
    version = _version(r)
    _keys(r, ("protocol_version", "work_unit_id", "attempt", "manifest_sha256", "build", "experiment", "seed",
              "config", "horizon_years", "sample_every_years", "requested_metrics", "outcome", "reason",
              "progress_years", "duration_s", "resources", "worker", "metrics", "checksum",
              *(("campaign",) if version >= 2 else ()), *(("overrides",) if version in SCREENING else ())), "result")
    _text(r["checksum"], _HASH64, "checksum")
    _need(r["checksum"] == digest({k: v for k, v in r.items() if k != "checksum"}), "checksum does not match: corrupt result")
    _keys(r["resources"], ("peak_memory_mb", "cpu_s", "threads", "max_temperature_c",
                           *(RUN_FIGURES if version >= 2 else ())), "resources")
    for name, value in r["resources"].items():
        if name == "timeline":  # [year, seconds, CPU seconds, peak MB] at each sample
            _need(value is None or (isinstance(value, list) and len(value) <= MAX_SAMPLES), "resources.timeline is malformed")
            for row in value or ():
                _need(isinstance(row, list) and len(row) == 4, "resources.timeline: bad row")
                for figure in row:
                    _amount(figure, "resources.timeline")
        elif value is not None:
            _amount(value, f"resources.{name}")
    # What the result says was asked must itself be a work unit. (The limits are not repeated in it.)
    more = {} if version == 1 else {"campaign": r["campaign"]}
    if version in SCREENING:
        more["overrides"] = r["overrides"]
    stops = {} if version == 1 else {"stop_after_s": 1, "stop_at_memory_mb": 64}
    asked = check_manifest({
        **more,
        "protocol_version": r["protocol_version"], "work_unit_id": r["work_unit_id"], "build": {"commit": "0" * 40},
        "experiment": r["experiment"], "seed": r["seed"], "config": r["config"], "horizon_years": r["horizon_years"],
        "sample_every_years": r["sample_every_years"], "metrics": r["requested_metrics"],
        "limits": {"max_runtime_s": 1, "max_memory_mb": 64, "threads": r["resources"]["threads"], **stops},
    })
    _whole(r["attempt"], 1, 10**6, "attempt")
    _text(r["manifest_sha256"], _HASH64, "manifest_sha256")
    _need(r["outcome"] in OUTCOMES[version], "unknown outcome")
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
    elif r["outcome"] == "censored":
        _need(isinstance(r["reason"], str) and r["reason"] != "", "a censored result must say what stopped it")
        _need(r["progress_years"] < r["horizon_years"], "censored at its horizon")
        check_metrics(r["metrics"], asked, r["progress_years"])
    else:
        _need(isinstance(r["reason"], str) and r["reason"] != "", "an unfinished result must say why")
        _need(r["metrics"] is None, "an unfinished result carries no metrics")
    return r


def check_result(r, manifest, attempt):
    """Raises unless `r` is a sound answer to this very attempt at this very manifest."""
    check_record(r)
    for key, asked in (("work_unit_id", "work_unit_id"), ("experiment", "experiment"), ("seed", "seed"),
                       ("config", "config"), ("horizon_years", "horizon_years"),
                       ("sample_every_years", "sample_every_years"), ("requested_metrics", "metrics"),
                       *((("campaign", "campaign"),) if "campaign" in manifest else ()),
                       *((("overrides", "overrides"),) if "overrides" in manifest else ())):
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
