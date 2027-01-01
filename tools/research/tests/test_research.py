"""The work-unit protocol, the queue, the worker and the guard (docs/research-station.md).

    python -m unittest discover -s tools/research/tests -v
With SOCIETAS_RUNNER set to a built societas_research, the real runner is checked too.
"""
import copy
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import compare
import protocol
import research
import worker
from guard import INVENTORY, Guard

FAKE = os.path.join(HERE, "fake_runner.py")


def manifest(wid="job-1", **changes):
    m = {"protocol_version": 1, "work_unit_id": wid, "build": {"commit": "a" * 40},
         "experiment": "settlement_growth", "seed": 7, "config": {"grid_level": 6}, "horizon_years": 20,
         "sample_every_years": 20, "metrics": list(protocol.METRICS),
         "limits": {"max_runtime_s": 30, "max_memory_mb": 256, "threads": 1}}
    m.update(changes)
    return m


class Folder(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp(prefix="research-test-")
        self.addCleanup(shutil.rmtree, self.dir, True)
        self.runs = os.path.join(self.dir, "runs")
        env = mock.patch.dict(os.environ, {"FAKE_RUNS": self.runs, "FAKE_MODE": "ok", "FAKE_COMMIT": "a" * 40,
                                           "FAKE_DIRTY": "0"})
        env.start()
        self.addCleanup(env.stop)

    def times_run(self):
        if not os.path.exists(self.runs):
            return 0
        with open(self.runs) as f:
            return len(f.readlines())


class Manifests(unittest.TestCase):
    def test_valid(self):
        protocol.check_manifest(manifest())

    def test_invalid(self):
        bad = [
            manifest(command="rm -rf /"), manifest(protocol_version=2), manifest(protocol_version=3), manifest(protocol_version=True),
            manifest(wid="../escape"), manifest(wid="A b"), manifest(build={"commit": "HEAD"}),
            manifest(experiment="shell"), manifest(seed=-1), manifest(seed="7"), manifest(seed=True),
            manifest(config={"grid_level": 9}), manifest(config={"grid_level": 6, "extra": 1}),
            manifest(horizon_years=10**9), manifest(sample_every_years=21), manifest(metrics=[]),
            manifest(metrics=["population", "population"]), manifest(metrics=["files"]),
            manifest(limits={"max_runtime_s": 30, "max_memory_mb": 256, "threads": 8}),
        ]
        missing = manifest()
        del missing["limits"]
        for m in [*bad, missing, [], None]:
            with self.subTest(m=m), self.assertRaises(protocol.Invalid):
                protocol.check_manifest(m)

    def test_strict_json(self):
        for text in (b'{"a":1,"a":2}', b'{"a":NaN}', b'{"a":', b"\xff", b"[" * 100000):
            with self.subTest(text=text[:20]), self.assertRaises(protocol.Invalid):
                protocol.parse(text)


class Loop(Folder):
    def setUp(self):
        super().setUp()
        self.queue = research.Queue(os.path.join(self.dir, "queue"))
        self.home = os.path.join(self.dir, "worker")
        self.transport = research.local_transport(self.home, FAKE, FAKE)

    def state(self, wid="job-1"):
        return self.queue.state(wid)["state"]

    def test_round_trip_keeps_the_build(self):
        self.queue.submit(manifest())
        self.queue.run(self.transport)
        self.assertEqual(self.state(), "completed")
        result = protocol.read(self.queue.path("job-1", "result.json"))
        protocol.check_result(result, manifest(), 1)
        self.assertEqual(result["build"]["commit"], "a" * 40)
        self.assertEqual(self.queue.run(self.transport), "nothing is queued")
        self.assertEqual(self.times_run(), 1)

    def test_duplicate_submission(self):
        self.queue.submit(manifest())
        self.assertIn("already submitted", self.queue.submit(manifest()))
        with self.assertRaises(research.Refused):
            self.queue.submit(manifest(seed=8))
        self.queue.run(self.transport)
        self.assertIn("completed", self.queue.submit(manifest()))
        with self.assertRaises(research.Refused):
            self.queue.retry("job-1")

    def test_worker_runs_an_attempt_once(self):
        request = {"manifest": manifest(), "attempt": 1}
        first = self.transport.ask("run", request, 60)
        self.assertEqual(self.transport.ask("run", request, 60), first)
        self.assertEqual(self.times_run(), 1)
        other = self.transport.ask("run", {"manifest": manifest(seed=8), "attempt": 1}, 60)
        self.assertIn("another manifest", other["error"])

    def test_wrong_or_dirty_build_is_rejected(self):
        for i, env in enumerate(({"FAKE_COMMIT": "b" * 40}, {"FAKE_DIRTY": "1"})):
            wid = f"build-{i}"
            self.queue.submit(manifest(wid))
            with mock.patch.dict(os.environ, env):
                self.queue.run(self.transport)
            self.assertEqual(self.state(wid), "rejected")
            self.assertFalse(os.path.exists(self.queue.path(wid, "result.json")))
        self.assertEqual(self.times_run(), 0)
        self.queue.retry("build-0")
        self.queue.run(self.transport)
        self.assertEqual(self.state("build-0"), "completed")

    def test_failures_are_not_success_and_can_be_retried(self):
        for i, (mode, expected) in enumerate((("crash", "failed"), ("garbage", "failed"), ("hang", "failed"))):
            wid = f"fail-{i}"
            self.queue.submit(manifest(wid, limits={"max_runtime_s": 1, "max_memory_mb": 256, "threads": 1}))
            with mock.patch.dict(os.environ, {"FAKE_MODE": mode}):
                self.queue.run(self.transport)
            self.assertEqual(self.state(wid), expected, mode)
            self.assertFalse(os.path.exists(self.queue.path(wid, "result.json")))
        self.queue.retry("fail-0")
        self.queue.run(self.transport)
        self.assertEqual(self.state("fail-0"), "completed")
        self.assertEqual(self.queue.state("fail-0")["attempt"], 2)

    def answers(self, *replies):
        """A transport that gives these replies in turn; an exception class is raised."""
        replies = list(replies)

        class Scripted:
            name = "local"

            def ask(_, verb, request, timeout):
                reply = replies.pop(0)
                if isinstance(reply, type) or isinstance(reply, Exception):
                    raise reply
                return reply(verb, request) if callable(reply) else reply

        return Scripted()

    def genuine(self):
        return self.transport.ask("run", {"manifest": manifest(), "attempt": 1}, 60)["result"]

    def test_damaged_or_foreign_results_are_refused(self):
        good = self.genuine()
        flipped = copy.deepcopy(good)
        flipped["metrics"]["samples"][1]["population"]["total"] += 1
        cases = {"corrupt": flipped}
        for name, change in (("seed", {"seed": 8}), ("build", {"build": {**good["build"], "commit": "b" * 40}}),
                             ("attempt", {"attempt": 2}), ("id", {"work_unit_id": "job-9"}),
                             ("short", {"progress_years": 5}), ("manifest", {"manifest_sha256": "0" * 64})):
            cases[name] = protocol.seal({**copy.deepcopy(good), **change})  # sealed again: only the check can tell
        cases["partial"] = {k: v for k, v in good.items() if k != "metrics"}
        for name, bad in cases.items():
            with self.subTest(name):
                queue = research.Queue(os.path.join(self.dir, "q-" + name))
                queue.submit(manifest())
                queue.run(self.answers({"result": bad}))
                self.assertEqual(queue.state("job-1")["state"], "interrupted")
                self.assertFalse(os.path.exists(queue.path("job-1", "result.json")))

    def test_lost_connection_recovers_the_result_without_running_again(self):
        def lose_the_answer(verb, request):
            self.transport.ask(verb, request, 60)
            raise research.Unreachable("cut")

        self.queue.submit(manifest())
        self.queue.submit(manifest("job-2"))
        self.queue.run(self.answers(lose_the_answer, research.Unreachable("still cut")))
        self.assertEqual(self.state(), "running")
        # The next command settles the job in flight and starts nothing else.
        self.queue.run(self.transport)
        self.assertEqual(self.state(), "completed")
        self.assertEqual(self.state("job-2"), "queued")
        self.assertEqual(self.times_run(), 1)

    def test_never_started_is_interrupted(self):
        self.queue.submit(manifest())
        self.queue.run(self.answers(research.Unreachable("no route"), {"none": True}))
        self.assertEqual(self.state(), "interrupted")

    def test_busy_worker_leaves_the_job_queued(self):
        lock = protocol.Lock(os.path.join(self.home, "worker.lock"))
        self.assertTrue(lock.acquire())
        self.addCleanup(lock.release)
        self.queue.submit(manifest())
        self.queue.run(self.transport)
        self.assertEqual(self.state(), "queued")

    def test_one_coordinator_at_a_time(self):
        with self.queue:
            with self.assertRaises(research.Refused):
                with research.Queue(self.queue.root):
                    pass

    def kill_a_worker_mid_run(self):
        """Starts a real worker process on job-1 and kills it while the runner is at work."""
        command = [*self.transport.command, "run"]
        with mock.patch.dict(os.environ, {"FAKE_MODE": "hang"}):
            process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
            process.stdin.write(json.dumps({"manifest": manifest(), "attempt": 1}).encode())
            process.stdin.close()
            self.assertIn(b"progress_years", process.stdout.readline())  # the runner is going
            process.kill()
            process.wait()
            process.stdout.close()
        time.sleep(0.5)  # the orphan finds its pipe closed and ends

    def check_recovery(self, settle):
        self.queue.submit(manifest())
        self.queue.set_state("job-1", "running", worker="local")
        self.kill_a_worker_mid_run()
        settle()
        self.assertEqual(self.state(), "interrupted")
        self.assertFalse(os.path.exists(self.queue.path("job-1", "refused-1.json")), "the recovery record was refused")
        record = protocol.read(self.queue.path("job-1", "result-1.json"))
        protocol.check_result(record, manifest(), 1)
        self.assertEqual(record["build"]["commit"], "a" * 40)
        self.assertIn("died", record["reason"])
        self.assertEqual(self.times_run(), 1)

    def test_a_killed_worker_leaves_a_record_naming_its_build(self):
        self.check_recovery(lambda: self.queue.run(self.transport))

    def test_asking_a_killed_worker_to_run_again_records_and_does_not_rerun(self):
        def run_again():
            answer = self.transport.ask("run", {"manifest": manifest(), "attempt": 1}, 60)
            self.queue.accept("job-1", answer)

        self.check_recovery(run_again)

    def test_missing_or_extra_samples_are_refused(self):
        wanted = manifest(horizon_years=50, sample_every_years=20)  # years 0, 20, 40, 50
        good = self.transport.ask("run", {"manifest": wanted, "attempt": 1}, 60)["result"]
        self.assertEqual([s["year"] for s in good["metrics"]["samples"]], [0, 20, 40, 50])
        samples = good["metrics"]["samples"]
        changed = {"one missing": [samples[0], samples[1], samples[3]], "ends only": [samples[0], samples[3]],
                   "extra": [*samples, {**samples[3], "year": 60}], "off schedule": [samples[0], {**samples[1], "year": 21},
                                                                                     samples[2], samples[3]]}
        for name, altered in changed.items():
            with self.subTest(name):
                bad = copy.deepcopy(good)
                bad["metrics"]["samples"] = altered
                protocol.seal(bad)
                with self.assertRaises(protocol.Invalid):
                    protocol.check_result(bad, wanted, 1)
                with self.assertRaises(protocol.Invalid):
                    compare.differences(bad, bad, 0.05)

    def test_compare_verifies_what_it_reads(self):
        good = self.genuine()
        self.assertEqual(compare.differences(good, good, 0.05), [])
        flipped = copy.deepcopy(good)
        flipped["metrics"]["samples"][1]["population"]["total"] += 1  # the checksum no longer matches
        for pair in ((flipped, good), (good, flipped)):
            with self.assertRaisesRegex(protocol.Invalid, "checksum"):
                compare.differences(*pair, 0.05)

    def test_the_checked_in_example_is_sound(self):
        folder = os.path.join(os.path.dirname(HERE), "examples")
        asked = protocol.check_manifest(protocol.read(os.path.join(folder, "manifest.json")))
        answer = protocol.check_result(protocol.read(os.path.join(folder, "result.json")), asked, 1)
        self.assertEqual(answer["outcome"], "completed")

    def test_exit_code_is_about_the_job_just_run(self):
        self.queue.submit(manifest("job-1"))
        self.queue.submit(manifest("job-2"))
        argv = ["--queue", self.queue.root, "run", "--worker", "local", "--runner", FAKE]
        with mock.patch("builtins.print"):
            with mock.patch.dict(os.environ, {"FAKE_MODE": "crash"}):
                self.assertEqual(research.main(argv), 1)
            self.assertEqual(research.main(argv), 0)

    def test_hostile_ssh_names(self):
        for host, folder in (("tachi; reboot", "d"), ("-oProxyCommand=x", "d"), ("tachi", "d; rm -rf ~"), ("tachi", "$(x)")):
            with self.subTest(host=host, folder=folder), self.assertRaises(research.Refused):
                research.ssh_transport(host, folder)


class Guarding(Folder):
    def setUp(self):
        super().setUp()
        self.sys = os.path.join(self.dir, "sys")
        self.proc = os.path.join(self.dir, "proc")
        self.put("class/hwmon/hwmon4/name", "coretemp")
        for n, label in enumerate(INVENTORY, 1):
            self.put(f"class/hwmon/hwmon4/temp{n}_label", label)
            self.put(f"class/hwmon/hwmon4/temp{n}_input", "45000")
        self.put("devices/system/cpu/intel_pstate/no_turbo", "1")
        os.makedirs(self.proc)
        self.fah = "inactive"
        self.guard = Guard(self.dir, self.sys, self.proc, lambda: self.fah)
        self.guard.wrap = lambda command, limits: command  # no systemd here

    def put(self, name, text):
        path = os.path.join(self.sys, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as f:
            f.write(text + "\n")

    def test_clear_to_start(self):
        self.assertIsNone(self.guard.before())
        self.assertIsNone(self.guard.during())

    def test_refuses_to_start(self):
        for name, value, word in (("class/hwmon/hwmon4/temp1_input", "71000", "starts only below"),
                                  ("class/hwmon/hwmon4/temp1_input", "junk", "temperature"),
                                  ("class/hwmon/hwmon4/name", "acpi", "sensor"),
                                  ("devices/system/cpu/intel_pstate/no_turbo", "0", "turbo")):
            with self.subTest(name=name, value=value):
                with open(os.path.join(self.sys, name)) as f:
                    before = f.read().strip()
                self.put(name, value)
                self.assertIn(word, self.guard.before())
                self.put(name, before)
        for self.fah in ("active", "unknown", "activating", ""):
            self.assertIn("not stopped", self.guard.before())
        self.fah = "inactive"
        os.makedirs(os.path.join(self.proc, "41"))
        with open(os.path.join(self.proc, "41", "comm"), "w") as f:
            f.write("FahCore_a9\n")
        self.assertIn("core is running", self.guard.before())

    def job(self):
        return worker.Job(os.path.join(self.dir, "worker"), manifest(), 1, FAKE, FAKE, self.guard)

    def run_and_then(self, change):
        def later(said):
            change()

        with mock.patch.dict(os.environ, {"FAKE_MODE": "hang"}), mock.patch.object(worker, "say", later):
            return self.job().run()

    def test_heat_kills_the_job_and_latches(self):
        result = self.run_and_then(lambda: self.put("class/hwmon/hwmon4/temp1_input", "80000"))
        self.assertEqual(result["outcome"], "interrupted")
        self.assertIn("thermal stop", result["reason"])
        self.put("class/hwmon/hwmon4/temp1_input", "40000")
        self.assertIn("latched", self.guard.before())  # no automatic restart

    def test_lost_sensor_kills_the_job(self):
        result = self.run_and_then(lambda: self.put("class/hwmon/hwmon4/name", "gone"))
        self.assertIn("thermal stop", result["reason"])
        self.assertTrue(os.path.exists(self.guard.latch))

    def test_one_vanished_sensor_of_several_kills_the_job(self):
        self.assertIsNone(self.guard.before())
        result = self.run_and_then(lambda: os.remove(os.path.join(self.sys, "class/hwmon/hwmon4/temp2_input")))
        self.assertEqual(result["outcome"], "interrupted")
        self.assertIn("temp2_input", result["reason"])
        self.assertTrue(os.path.exists(self.guard.latch))

    def test_a_sensor_gone_between_jobs_refuses_the_start(self):
        for name in ("temp3_label", "temp3_input"):
            os.remove(os.path.join(self.sys, "class/hwmon/hwmon4", name))
        self.assertIn("absent: Core 1", self.guard.before())  # a new Guard has nothing else to go by
        self.assertFalse(os.path.exists(self.guard.latch))

    def test_a_named_sensor_with_no_reading_refuses_the_start(self):
        os.remove(os.path.join(self.sys, "class/hwmon/hwmon4/temp3_input"))
        self.assertIn("temp3_input", self.guard.before())

    def test_folding_starting_kills_the_job(self):
        result = self.run_and_then(lambda: setattr(self, "fah", "active"))
        self.assertEqual(result["outcome"], "interrupted")
        self.assertIn("not stopped", result["reason"])
        self.assertFalse(os.path.exists(self.guard.latch))

    def test_a_lost_coordinator_stops_the_job(self):
        def gone(said):
            raise worker.Gone

        with mock.patch.dict(os.environ, {"FAKE_MODE": "hang"}), mock.patch.object(worker, "say", gone):
            job = self.job()
            with self.assertRaises(worker.Gone):
                job.run()
        self.assertEqual(protocol.read(job.result_path)["outcome"], "interrupted")

    def test_scope_carries_the_limits(self):
        command = Guard(self.dir).wrap(["runner"], manifest()["limits"])
        for part in ("MemoryMax=256M", "CPUQuota=100%", "MemorySwapMax=0", "RuntimeMaxSec=40"):
            self.assertIn(part, command)


@unittest.skipUnless(os.environ.get("SOCIETAS_RUNNER"), "SOCIETAS_RUNNER names no built runner")
class RealRunner(unittest.TestCase):
    ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))

    def run_it(self, *extra, **options):
        runner = os.path.abspath(os.path.join(self.ROOT, os.environ["SOCIETAS_RUNNER"]))
        return subprocess.run([runner, *extra], cwd=self.ROOT, capture_output=True, timeout=300, **options)

    def measure(self, seed=1, threads=2):
        done = self.run_it("--seed", str(seed), "--years", "60", "--sample-every", "20", "--threads", str(threads))
        self.assertEqual(done.returncode, 0, done.stderr)
        said = protocol.parse(done.stdout.splitlines()[-1])
        protocol.check_metrics({"state_hash": said["state_hash"], "samples": said["samples"]},
                               manifest(horizon_years=60, sample_every_years=20))
        return said["state_hash"], said["samples"]

    def test_repeats_exactly_whatever_the_threads(self):
        first = self.measure()
        self.assertEqual(self.measure(), first)
        self.assertEqual(self.measure(threads=1), first)
        self.assertNotEqual(self.measure(seed=2)[0], first[0])
        self.assertGreater(first[1][-1]["population"]["total"], first[1][0]["population"]["total"])

    def test_refuses_what_it_does_not_know(self):
        for args in (["--seed", "1"], ["--seed", "x", "--years", "1"], ["--seed", "1", "--years", "1", "--exec", "x"]):
            self.assertEqual(self.run_it(*args).returncode, 2, args)
        self.assertEqual(self.run_it("--seed", "1", "--years", "1", "--data", "LICENSE").returncode, 3)

    def test_memory_limit(self):
        done = self.run_it("--seed", "1", "--years", "2000", "--max-memory-mb", "64")
        self.assertEqual(done.returncode, 6, done.stderr)

    def test_dead_mans_switch(self):
        done = self.run_it("--seed", "1", "--years", "2000", "--heartbeat", input=b"")
        self.assertEqual(done.returncode, 4, done.stderr)


if __name__ == "__main__":
    unittest.main()
