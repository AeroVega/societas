"""Run with py -3.12 -m unittest discover -s tools -p test_scorecard.py."""
import argparse
import json
from pathlib import Path
import tempfile
import unittest

from scorecard import CONDITIONS, assess, change, compare, read_runs


class ScorecardTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.baseline = Path(temp.name) / "baseline"
        self.latest = Path(temp.name) / "latest"
        self.args = argparse.Namespace(baseline=self.baseline, latest=self.latest, play=False)
        self.frames = {key: "same" for key in CONDITIONS}
        self.frames.update(renderer={"graphics_quality": "High"}, date="test", wall_seconds=209,
                           part2_sha256="a" * 64, segments=[])
        for i in range(24):
            hitches = {str(k): dict(count=1, durations_ms=[101], total_ms=101) for k in (33, 50, 100)}
            self.frames["segments"].append(dict(label=str(i), frames=1000, measured_ms=7000,
                                               avg_frame_ms=7, avg_fps=1000/7, p95_frame_ms=9, p99_frame_ms=11,
                                               max_frame_ms=101, hitches=hitches, snapshots_received=0,
                                               drags=0, undos=0, events=0, speed_index=1))
        self.native = dict(scenarios=[dict(label=f"seed1_y{year} full", years=15, merged=0, state=1, people=5,
                                           groups=1, annals=3, records=4, input_sha256="a"*64, output_sha256="b"*64,
                                           ms_per_year=200, years_per_second=5, snapshot_ms=3)
                                      for year in (550, 950, 1300)])
        self.views = dict.fromkeys(["unobserved", "home", "away", "orbit"], "b"*64)
        self.save(self.baseline)

    def save(self, dest):
        dest.mkdir(exist_ok=True)
        for i in range(3):
            (dest / f"frames-{i}.json").write_text(json.dumps(self.frames))
            (dest / f"native-{i}.json").write_text(json.dumps(self.native))
        (dest / "observation.json").write_text(json.dumps(self.views))

    def test_guard_workload_and_hitches(self):
        self.frames["viewport"] = "changed"
        self.save(self.latest)
        with self.assertRaisesRegex(ValueError, "viewport"):
            compare(self.args)
        self.frames["segments"][0]["hitches"]["100"]["count"] = 0
        self.save(self.latest)
        with self.assertRaisesRegex(ValueError, "hitches"):
            read_runs(self.latest)

    def test_incomplete(self):
        self.frames["segments"].pop()
        self.save(self.latest)
        with self.assertRaisesRegex(ValueError, "Incomplete"):
            read_runs(self.latest)

    def test_play_rejects_dialog(self):
        self.frames.update(dismiss_naming=True, segments=self.frames["segments"][:13])
        for segment in self.frames["segments"]:
            segment["naming_dialog"] = False
        self.save(self.latest)
        self.assertEqual(len(read_runs(self.latest, play=True)), 3)
        self.frames["segments"][0]["naming_dialog"] = True
        self.save(self.latest)
        with self.assertRaisesRegex(ValueError, "Obstructed"):
            read_runs(self.latest, play=True)

    def test_extension_must_match_native(self):
        self.views = dict.fromkeys(self.views, "e" * 64)
        self.save(self.baseline)
        self.save(self.latest)
        with self.assertRaises(SystemExit):
            compare(self.args)

    def test_history_and_view_fail_even_if_fast(self):
        self.native["scenarios"][1]["output_sha256"] = "c" * 64
        self.views["away"] = "d" * 64
        self.frames["segments"][2].update(terrain_requested=True, terrain_visible=False)
        self.save(self.latest)
        with self.assertRaises(SystemExit):
            compare(self.args)
        results = json.loads((self.latest / "scorecard.json").read_text())["scenarios"]
        for name in ("seed1_y950 full", "seed1_y1300 full", "2"):
            self.assertEqual(results[name]["status"], "FAIL")
        self.assertEqual(results["0"]["status"], "PASS")
        self.assertIsNone(results["0"]["metrics"]["gpu_ms"])

    def test_variance_overlap_and_missing_data(self):
        self.assertIsNone(change([None], [1]))
        self.assertIsNone(change([0], [1])["pct"])
        for runs, expected in (([90, 90, 90], "PASS"), ([101, 150, 150], "REVIEW"),
                               ([130, 150, 150], "FAIL"), ([90], "REVIEW")):
            m = dict(ms_per_year=change([99, 100, 101], runs), snapshot_ms=change([3]*3, [3]*3))
            self.assertEqual(assess(m, False)[0], expected)
