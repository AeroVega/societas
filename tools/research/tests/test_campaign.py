"""Version 2 work units and campaigns (docs/research-station.md). Runs with test_research.py."""
import copy
import csv
import io
import json
import os
import subprocess
import sys
import tarfile
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import campaign
import measures
import protocol
import research
from test_research import FAKE, Folder

COMMIT = "a" * 40


def baseline(wid="unit-1", **changes):
    m = {"protocol_version": 2, "work_unit_id": wid, "campaign": {"id": "camp", "sha256": "c" * 64},
         "build": {"commit": COMMIT}, "experiment": "civilization_baseline", "seed": 7, "config": {"grid_level": 8},
         "horizon_years": 50, "sample_every_years": 20, "metrics": list(protocol.BASELINE_METRICS),
         "limits": {"max_runtime_s": 30, "stop_after_s": 25, "max_memory_mb": 256, "stop_at_memory_mb": 240, "threads": 1}}
    m.update(changes)
    return m


class Version2(Folder):
    def ask(self, m=None, mode="ok", **env):
        with mock.patch.dict(os.environ, {"FAKE_MODE": mode, **env}):
            transport = research.local_transport(os.path.join(self.dir, "worker"), FAKE, FAKE)
            return transport.ask("run", {"manifest": m or baseline(), "attempt": 1}, 60)["result"]

    def test_manifests(self):
        protocol.check_manifest(baseline())
        no_campaign = baseline()
        del no_campaign["campaign"]
        limits = baseline()["limits"]
        for bad in (no_campaign, baseline(experiment="settlement_growth"), baseline(metrics=["population"]),
                    baseline(config={"grid_level": 9}), baseline(protocol_version=3), baseline(campaign={"id": "camp"}),
                    baseline(limits={**limits, "stop_after_s": 31}), baseline(limits={**limits, "stop_at_memory_mb": 257}),
                    baseline(limits={k: v for k, v in limits.items() if k != "stop_after_s"})):
            with self.subTest(bad=bad), self.assertRaises(protocol.Invalid):
                protocol.check_manifest(bad)

    def test_a_whole_run(self):
        result = self.ask()
        protocol.check_result(result, baseline(), 1)
        self.assertEqual(result["outcome"], "completed")
        self.assertEqual(result["metrics"]["history"]["milestones"]["farming"], 2)

    def test_a_run_cut_short_keeps_its_samples_and_says_so(self):
        result = self.ask(mode="censor")
        protocol.check_result(result, baseline(), 1)
        self.assertEqual((result["outcome"], result["progress_years"]), ("censored", 40))
        self.assertEqual([s["year"] for s in result["metrics"]["samples"]], [0, 20, 40])
        self.assertIn("time budget", result["reason"])
        # It cannot pass for a whole one, nor claim more than it measured.
        for change in ({"outcome": "completed", "reason": None}, {"progress_years": 20}, {"progress_years": 50}, {"reason": None}):
            with self.subTest(change=change), self.assertRaises(protocol.Invalid):
                protocol.check_result(protocol.seal({**copy.deepcopy(result), **change}), baseline(), 1)

    def test_every_figure_is_a_defined_one(self):
        good = self.ask()

        def broken(change):
            bad = copy.deepcopy(good)
            change(bad["metrics"])
            return protocol.seal(bad)

        for name, change in {
            "unknown": lambda m: m["samples"][1]["health"].update(luck=1),
            "missing": lambda m: m["samples"][1]["health"].pop("births"),
            "null where the engine has the figure": lambda m: m["samples"][1]["health"].update(births=None),
            "negative": lambda m: m["samples"][1]["health"].update(births=-1),
            "milestone": lambda m: m["history"]["milestones"].pop("coin"),
            "map": lambda m: m["history"]["regions"].append([1, 2]),
            "hashes": lambda m: m["state_hashes"].pop(),
            "last hash": lambda m: m["state_hashes"].__setitem__(-1, "1" * 16),
        }.items():
            with self.subTest(name), self.assertRaises(protocol.Invalid):
                protocol.check_result(broken(change), baseline(), 1)

    def test_an_older_runner_is_refused(self):
        self.assertIn("speaks protocol 1", self.ask(FAKE_VERSION="1")["reason"])

    def test_another_campaigns_result_is_refused(self):
        result = self.ask()
        with self.assertRaises(protocol.Invalid):
            protocol.check_result(result, baseline(campaign={"id": "camp", "sha256": "d" * 64}), 1)


class Stationed(Folder):
    """A station with a small campaign, a stand-in runner and no Git."""

    def setUp(self):
        super().setUp()
        self.station = campaign.Station(os.path.join(self.dir, "queue"))
        rules = mock.patch.object(campaign, "rules_of", lambda commit: dict.fromkeys(campaign.RULES, "f" * 40))
        head = mock.patch.object(campaign, "git", lambda *a: COMMIT)
        for patch in (rules, head):
            patch.start()
            self.addCleanup(patch.stop)
        self.transport = research.local_transport(os.path.join(self.dir, "worker"), FAKE, FAKE)

    def bundle(self, **changes):
        with open(FAKE, "rb") as f:
            files = {**{name: name.encode() for name in campaign.BUNDLE}, "societas_research": f.read() + b"\n# " + COMMIT.encode()}
        files.update(changes)
        path = os.path.join(self.dir, "bundle.tar.gz")
        with tarfile.open(path, "w:gz") as tar:
            for name, data in files.items():
                info = tarfile.TarInfo("./" + name)
                info.size = len(data)
                tar.addfile(info, io.BytesIO(data))
        return path

    def declare(self, **changes):
        self.station.keep_build(self.bundle(), COMMIT, "a test")
        protocol.write_atomic(os.path.join(self.station.build(COMMIT), "identity.json"),
                              {"protocol_version": 2, "commit": COMMIT, "dirty": False, "platform": "fake", "compiler": "none"})
        plan = {"campaign_id": "camp", "question": "?", "design_direction": [], "rules_commit": COMMIT, "build_commit": COMMIT,
                "world": {}, "limits": baseline()["limits"], "seeds": {"old": [1, 3], "new": {"from": 100, "count": 2}},
                "arms": [{"name": "full", "purpose": "", "grid_level": 8, "horizon_years": 50, "sample_every_years": 20, "seeds": ["old", "new"]},
                         {"name": "again", "purpose": "", "grid_level": 8, "horizon_years": 50, "sample_every_years": 20, "seeds": [3],
                          "repeat": 2}],
                "targets": [], "earlier_evidence": {}, "stop_rules": [], "notes": []}
        c = self.station.declare({**plan, **changes})
        # The stand-in runner is not the file in the bundle: let its hash stand for the build's.
        with open(FAKE, "rb") as f:
            self.sha = campaign.hashlib.sha256(f.read()).hexdigest()
        c["build"]["files"]["societas_research"] = self.sha
        folder = self.station.folder("camp")
        protocol.write_atomic(os.path.join(folder, "campaign.json"), c)
        with open(os.path.join(folder, "campaign.sha256"), "w") as f:
            f.write(protocol.digest(c))
        return self.station.campaign("camp")

    def run_it(self, c, mode="ok", **options):
        with mock.patch.dict(os.environ, {"FAKE_MODE": mode}):
            return self.station.run(c, self.transport, say=lambda line: None, **options)


class Campaigns(Stationed):
    def test_units_follow_from_the_manifest(self):
        c = self.declare()
        ids = [u["work_unit_id"] for u in campaign.units(c)]
        self.assertEqual(ids, ["camp-full-s1", "camp-full-s3", "camp-full-s100", "camp-full-s101", "camp-again-s3-r2"])
        self.assertEqual(campaign.units(c), campaign.units(json.loads(json.dumps(c))))
        self.assertEqual({u["campaign"]["sha256"] for u in campaign.units(c)}, {protocol.digest(c)})

    def test_it_drains_in_order_and_resumes(self):
        c = self.declare()
        self.assertEqual(self.run_it(c, limit=2), (2, None))
        self.assertEqual(self.times_run(), 2)
        self.assertEqual(self.run_it(c, mode="censor"), (3, None))
        self.assertEqual(self.run_it(c), (0, None))
        self.assertEqual(self.times_run(), 5)
        self.assertEqual(self.station.verify(c), ({"completed": 2, "censored": 3}, []))

    def test_other_jobs_in_the_queue_are_left_alone(self):
        c = self.declare()
        self.station.queue.submit(baseline("somebody-elses"))
        self.run_it(c)
        self.assertEqual(self.station.queue.state("somebody-elses")["state"], "queued")

    def test_it_stops_for_what_a_person_must_see_and_never_retries(self):
        c = self.declare()
        ran, why = self.run_it(c, mode="crash")
        self.assertEqual(ran, 1)
        self.assertIn("camp-full-s1 is failed", why)
        ran, why = self.run_it(c)
        self.assertEqual((ran, self.times_run()), (0, 1))
        self.assertIsNotNone(why)
        with self.station.queue as q:  # only by hand, and the first attempt stays
            q.retry("camp-full-s1")
        self.assertEqual(self.run_it(c), (5, None))
        self.assertTrue(os.path.exists(self.station.queue.path("camp-full-s1", "result-1.json")))

    def test_it_stops_when_the_worker_is_lost_or_refuses(self):
        c = self.declare()

        class Gone:
            name = "local"

            def ask(self, *_, **__):
                raise research.Unreachable("no route")

        ran, why = self.station.run(c, Gone(), say=lambda line: None)
        self.assertIn("camp-full-s1 is running", why)
        self.assertEqual(self.station.queue.state("camp-full-s1")["state"], "running")
        with mock.patch.dict(os.environ, {"FAKE_DIRTY": "1"}):  # settles it (never started), and stops again
            ran, why = self.run_it(c)
        self.assertIn("interrupted", why)
        with self.station.queue as q:
            q.retry("camp-full-s1")
        with mock.patch.dict(os.environ, {"FAKE_DIRTY": "1"}):
            ran, why = self.run_it(c)
        self.assertIn("rejected", why)
        self.assertEqual(self.times_run(), 0)

    def test_a_units_own_limit_is_a_finding_and_does_not_stop_it(self):
        c = self.declare()
        built = {"build": {"runner_sha256": self.sha, "platform": "fake"}}
        with mock.patch.object(self.station, "result", lambda unit, state: built):
            for reason, goes_on in (("the runner exited with code 5: societas_research: over the time limit", True),
                                    ("the runner exited with code 6: societas_research: over the memory limit", True),
                                    ("the runner exited with code 1: boom", False)):
                why = self.station.stops(c, campaign.units(c)[0], {"state": "failed", "reason": reason})
                self.assertEqual(why is None, goes_on, reason)

    def test_another_runner_file_stops_it(self):
        c = self.declare()
        c["build"]["files"]["societas_research"] = "0" * 64
        ran, why = self.run_it(c)
        self.assertEqual(ran, 1)
        self.assertIn("another build", why)

    def test_a_declared_campaign_cannot_change(self):
        c = self.declare()
        with self.assertRaises(research.Refused):
            self.declare()
        c["question"] = "something easier"
        protocol.write_atomic(os.path.join(self.station.folder("camp"), "campaign.json"), c)
        with self.assertRaises(research.Refused):
            self.station.campaign("camp")

    def test_a_build_with_other_rules_is_refused(self):
        rules = iter([dict.fromkeys(campaign.RULES, "f" * 40), {**dict.fromkeys(campaign.RULES, "f" * 40), "sim/core": "e" * 40}])
        with mock.patch.object(campaign, "rules_of", lambda commit: next(rules)):
            with self.assertRaisesRegex(research.Refused, "sim/core"):
                self.declare()

    def test_bundles(self):
        record = self.station.keep_build(self.bundle(), COMMIT, "a test")
        self.assertEqual(self.station.keep_build(self.bundle(), COMMIT, "again"), {**record, "source": "again",
                         "archive_sha256": campaign.file_sha(os.path.join(self.dir, "bundle.tar.gz"))})
        for bad in ({"guard.py": b"another"}, {"extra.sh": b""}, {"../up": b""}, {"societas_research": b"no commit"}):
            with self.subTest(bad=bad), self.assertRaises(research.Refused):
                self.station.keep_build(self.bundle(**bad), COMMIT, "")
        with open(os.path.join(self.station.build(COMMIT), "guard.py"), "ab") as f:
            f.write(b"#")
        with self.assertRaisesRegex(research.Refused, "damaged"):
            self.station.kept(COMMIT)

    def test_a_tampered_result_is_found(self):
        c = self.declare()
        self.run_it(c)
        path = self.station.queue.path("camp-full-s3", "result-1.json")
        result = protocol.read(path)
        result["metrics"]["samples"][1]["population"]["total"] += 1
        protocol.write_atomic(path, result)
        counts, wrong = self.station.verify(c)
        self.assertEqual(len(wrong), 1)
        self.assertIn("camp-full-s3", wrong[0])

    def test_exports_hold_every_unit_measured_or_not(self):
        c = self.declare()
        self.run_it(c, mode="censor", limit=1)
        self.run_it(c, limit=1)
        out = os.path.join(self.dir, "out")
        self.station.export(c, out)
        with open(os.path.join(out, "units.csv"), newline="") as f:
            rows = list(csv.DictReader(f))
        self.assertEqual([r["outcome"] for r in rows], ["censored", "completed", "queued", "not run", "not run"])
        self.assertEqual(rows[0]["measured_years"], "40")
        with open(os.path.join(out, "samples.csv"), newline="") as f:
            samples = list(csv.DictReader(f))
        self.assertEqual(len(samples), 3 + 4)
        self.assertEqual(samples[0]["supply.copper.facts.beds"] if "supply.copper.facts.beds" in samples[0] else "0", "0")

    def test_the_kept_build_is_what_the_worker_is_told_to_run(self):
        command = research.ssh_transport("tachi", "tachi-research", COMMIT).command[-1]
        home = f"tachi-research/builds/{COMMIT}"
        self.assertEqual(command, f"python3 {home}/worker.py --home tachi-research --runner {home}/societas_research "
                                  f"--data {home}/worn_land.bin")
        with self.assertRaises(protocol.Invalid):
            research.ssh_transport("tachi", "tachi-research", "x; reboot")


@unittest.skipUnless(os.environ.get("SOCIETAS_RUNNER"), "SOCIETAS_RUNNER names no built runner")
class RealBaseline(unittest.TestCase):
    ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
    ALL = ",".join(protocol.BASELINE_METRICS)

    def measure(self, *extra, years=120, metrics=ALL):
        runner = os.path.abspath(os.path.join(self.ROOT, os.environ["SOCIETAS_RUNNER"]))
        done = subprocess.run([runner, "--seed", "7", "--years", str(years), "--sample-every", "40", "--grid-level", "6",
                               "--metrics", metrics, *extra], cwd=self.ROOT, capture_output=True, timeout=300)
        self.assertEqual(done.returncode, 0, done.stderr)
        return protocol.parse(done.stdout.splitlines()[-1])

    def check(self, said, reached=None):
        metrics = {k: said[k] for k in ("state_hash", "samples", "state_hashes", "history")}
        protocol.check_metrics(metrics, baseline(horizon_years=120, sample_every_years=40, config={"grid_level": 6}), reached)

    def test_measuring_changes_nothing_and_a_shorter_run_is_the_start_of_a_longer_one(self):
        whole = self.measure("--threads", "2")
        self.check(whole)
        plain = self.measure(metrics="population")
        self.assertEqual(whole["state_hash"], plain["state_hash"])
        short = self.measure(years=80)
        self.assertEqual(short["samples"], whole["samples"][:3])
        self.assertEqual(short["state_hashes"], whole["state_hashes"][:3])
        self.assertGreater(whole["samples"][-1]["subsistence"]["camps"]["camp_moves"], 0)  # the Record's own words are matched

    def test_a_budget_ends_a_run_at_its_last_sample(self):
        cut = self.measure("--stop-at-memory-mb", "64")
        self.assertEqual((cut["stopped"], cut["years_completed"], len(cut["samples"])), ("memory", 0, 1))
        self.check(cut, 0)


if __name__ == "__main__":
    unittest.main()
