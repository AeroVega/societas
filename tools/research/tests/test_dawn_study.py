"""Phase 7: the declared rules count what they say, and the experimental model cannot be mixed with other rules."""
import json
import os
import subprocess
import unittest
from concurrent.futures import ThreadPoolExecutor

from test_campaign import campaign, protocol
import dawn_report as report
import dawn_study as study
import measures
import worker

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
KEEP = ("state_hash", "samples", "state_hashes", "history", "rules", "screening", "journeys", "places", "dawn")


def world(**changes):
    v = {"before_grain": 2, "founders": 300, "worst_step": 0.0, "hunger_mean": 0.01, "worst_fall": 0.01, "undone": 0.05,
         "accounts": 1e-6, "cpu_s": 40, "memory_mb": 900, "regions_500": 15, "held_500": 12, "people_500": 200000,
         "practices_500": 25, "regions_200": 3, "held_200": 2, **{f"size_{y}": 60 for y in study.YEARS}}
    return {**v, **changes}


WIDE = dict(before_grain=8, regions_200=9, held_200=7, held_500=40)


class Judging(unittest.TestCase):
    def verdict(self, n=24, **odd):
        """All seeds wide, but the first few of them changed: odd = {name: (how many, changes)}."""
        runs = {s: world(**WIDE) for s in range(n)}
        for count, changes in odd.values():
            for s in range(count):
                runs[s] = world(**{**WIDE, **changes})
        return study.verdict(study.pairs_of({"control": {s: world() for s in range(n)}, "all": runs}, "all"))

    def test_the_signal_needs_two_thirds_of_the_seeds(self):
        self.assertTrue(self.verdict(some=(8, {"before_grain": 3}))["passes"])
        self.assertFalse(self.verdict(some=(9, {"before_grain": 3}))["passes"])

    def test_each_part_of_the_signal_is_needed(self):
        control = world()
        self.assertTrue(study.paired(world(**WIDE), control)["signal"])
        for short in ({"before_grain": 6}, {"regions_200": 4}, {"held_200": 3}):
            self.assertFalse(study.paired(world(**{**WIDE, **short}), control)["signal"], short)
        self.assertFalse(study.paired(world(**{**WIDE, "before_grain": 11}), world(before_grain=6))["signal"])  # not twice as many

    def test_health_and_what_vetoes(self):
        control = world()
        for name, sick in (("collapse", {"people_500": 599}), ("collapse", {"worst_step": 0.21}), ("hunger", {"hunger_mean": 0.07}),
                           ("losses", {"worst_fall": 0.07}), ("sizes", {"size_200": 24}), ("disposable", {"undone": 0.26}),
                           ("accounts", {"accounts": 0.002}), ("cost", {"cpu_s": 101}), ("cost", {"memory_mb": 1400})):
            self.assertEqual(study.paired(world(**{**WIDE, **sick}), control)["unhealthy"], [name], sick)
        self.assertEqual(study.paired(world(**WIDE, ), world(hunger_mean=0.2, worst_fall=0.3))["unhealthy"], [])
        self.assertEqual(study.paired(world(**WIDE, ) | {"hunger_mean": 0.12}, world(hunger_mean=0.2))["unhealthy"], ["hunger"])
        self.assertTrue(self.verdict(some=(4, {"cpu_s": 101}))["passes"])
        self.assertFalse(self.verdict(some=(5, {"cpu_s": 101}))["passes"])
        self.assertFalse(self.verdict(some=(1, {"people_500": 599}))["passes"])

    def test_fewer_people_are_reported_and_do_not_veto(self):
        v = self.verdict(some=(24, {"people_500": 40000}))
        self.assertTrue(v["passes"] and v["slower"] == 24)

    def test_land_won_early_and_lost_later_does_not_pass(self):
        self.assertFalse(self.verdict(some=(24, {"held_500": 5}))["passes"])

    def test_effects(self):
        panel = {arm: {1: {"x": v}} for arm, v in zip(study.ARMS, (10, 12, 20, 14, 30))}
        self.assertEqual(study.effects(panel, "x")[1], dict(ground=2, branch=12, gradual=6, together=8))
        panel["gradual"][1]["x"] = None
        self.assertIsNone(study.effects(panel, "x")[1])


class Version7(unittest.TestCase):
    def test_the_model_and_nothing_else(self):
        ok = protocol.DAWN_CONTROL
        for dawn in protocol.DAWN:
            protocol.check_overrides({**ok, "dawn": dawn}, 7)
        for bad in ({"dawn": "branch"}, {"dawn": True}, {"dawn": None}, {"rounds": 1}, {"plots": 0.005}, {"sow_people": 6}):
            with self.subTest(bad=bad), self.assertRaises(protocol.Invalid):
                protocol.check_overrides({**ok, **bad}, 7)
        with self.assertRaises(protocol.Invalid):
            protocol.check_overrides({**ok, "dawn": "all"}, 6)

    def test_only_the_games_own_planet(self):
        unit = campaign.units({
            "campaign_version": 2, "campaign_id": "abc", "predeclared": {"protocol": 7}, "build": {"commit": "a" * 40},
            "limits": dict(max_runtime_s=900, stop_after_s=840, max_memory_mb=4096, stop_at_memory_mb=4000, threads=2),
            "arms": [dict(name="control", seeds=[1], grid_level=8, horizon_years=500, sample_every_years=10, repeat=1,
                          overrides=dict(protocol.DAWN_CONTROL))]})[0]
        protocol.check_manifest(unit)
        for level in (6, 7):
            with self.assertRaises(protocol.Invalid):
                protocol.check_manifest({**unit, "config": {"grid_level": level}})

    def test_tables_hold_only_rows(self):
        protocol._check_table("1.00,-2.50,30,0,0.00,1,0;1,2,3,4,5,6,-7", (7,), "x")
        for bad in ("1,2", "1,2,3,4,5,6,7;", "1,2,3,4,5,6,<b>", None, ["1"]):
            with self.subTest(bad=bad), self.assertRaises(protocol.Invalid):
                protocol._check_table(bad, (7,), "x")

    def test_only_the_confirmation_has_the_reserved_seeds_and_each_panel_runs_a_world_once(self):
        for panel in study.PANELS:
            seeds = [s for lane in study.lanes_of([panel]) for s in study.LANES[lane][1]]
            self.assertEqual(len(set(seeds)), len(seeds))
            self.assertEqual(set(seeds) & set(campaign.RESERVED), set(campaign.RESERVED) if panel == "confirm" else set())
        for panel in ("wide", "refined-wide"):
            self.assertEqual(sorted(s for lane in study.lanes_of([panel]) for s in study.LANES[lane][1]), study.FAMILIAR)

    def test_the_reserved_seeds_are_open_to_that_campaign_alone(self):
        def manifest(lane, **changes):
            c = {**study.plan(lane), "campaign_version": 2, "declared": "2026-12-31T00:00:00Z", "metrics": campaign.metric_names(7),
                 "definitions": {}, "rules": {"commit": "a" * 40, "objects": dict.fromkeys(campaign.RULES, "b" * 40)},
                 "build": dict(commit="a" * 40, platform=study.PLATFORM, compiler="x", files=dict.fromkeys(campaign.BUNDLE, "c" * 64), source="x"), **changes}
            for k in ("rules_commit", "build_commit", "platform"):
                del c[k]
            c["arms"] = [{**arm, "seeds": study.LANES[lane][1]} for arm in c["arms"]]
            return c
        c = manifest("confirm-a")
        campaign.check_campaign(c)
        with self.assertRaisesRegex(Exception, "held back"):
            campaign.check_campaign({**c, "campaign_id": "dawn-other"})

    def test_the_declarations_are_plain_ascii_and_the_rule_of_the_twelve_is_the_one_declared(self):
        for n in (7, 8):
            (study.HERE / f"campaigns/dawn-{n}.txt").read_text(encoding="ascii")
        def twelve(signals, healthy, collapse=0, held=40):
            runs = {s: world(**{**WIDE, "held_500": held, **({} if s < signals else {"before_grain": 3}), **({} if s < healthy else {"cpu_s": 101}),
                                **({"people_500": 599} if s < collapse else {})}) for s in range(12)}
            return study.verdict(study.pairs_of({"control": {s: world() for s in range(12)}, "refined": runs}, "refined"))["passes"]
        self.assertTrue(twelve(8, 10))
        self.assertFalse(twelve(7, 12) or twelve(12, 9) or twelve(12, 12, collapse=1) or twelve(12, 12, held=11))


@unittest.skipUnless(os.environ.get("SOCIETAS_RUNNER"), "set SOCIETAS_RUNNER to a built societas_research")
class RealRuns(unittest.TestCase):
    def run_one(self, *rules, metrics=protocol.EARLY_METRICS, level="8"):
        done = subprocess.run([os.path.abspath(os.environ["SOCIETAS_RUNNER"]), "--data",
                               os.path.join(ROOT, "game", "assets", "terrain", "worn_land.bin"), "--seed", "5", "--years", "100",
                               "--sample-every", "50", "--grid-level", level, "--metrics", ",".join(metrics), *rules],
                              capture_output=True, timeout=600)
        lines = [json.loads(x) for x in done.stdout.splitlines() if not x.startswith(b'{"progress_years"')]
        return done.returncode, lines[-1] if lines else None

    def test_repeatable_whole_and_the_control_is_the_game(self):
        asked = [((), protocol.MOBILITY_METRICS), ((), protocol.EARLY_METRICS),
                 *((("--dawn", d), protocol.EARLY_METRICS) for d in ("ground", "ground+branch", "refined", "refined"))]
        with ThreadPoolExecutor(2) as pool:
            done = list(pool.map(lambda x: self.run_one(*x[0], metrics=x[1]), asked))
        self.assertEqual({r[0] for r in done}, {0})
        game, control, ground, branch, whole, again = (r[1] for r in done)
        self.assertEqual(game["state_hashes"], control["state_hashes"])
        self.assertEqual([whole[k] for k in KEEP], [again[k] for k in KEEP])
        self.assertEqual(len({r["state_hash"] for r in (control, ground, branch, whole)}), 4)
        for out, dawn in ((control, "none"), (ground, "ground"), (branch, "ground+branch"), (whole, "refined")):
            unit = dict(protocol_version=7, metrics=list(protocol.EARLY_METRICS), horizon_years=100, sample_every_years=50,
                        overrides={**protocol.DAWN_CONTROL, "dawn": dawn})
            protocol.check_metrics({k: out[k] for k in KEEP}, unit)
            samples = {s["year"]: dict(measures.flat(s)) for s in out["samples"]}
            wrong = study.accounts(samples)
            self.assertTrue(wrong is None if dawn == "none" else wrong < 1e-3, wrong)
            last = samples[100]
            self.assertEqual(sum(last[f"early.homes.{h}.communities"] for h in ("bands", "camps", "settled_camps", "villages")),
                             last["early.communities"])
            self.assertEqual(len(protocol.rows(out["places"][-1][1])), last["early.communities"])
        # And the worker makes a record of it that the coordinator accepts.
        manifest = campaign.units({
            "campaign_version": 2, "campaign_id": "abc", "predeclared": {"protocol": 7}, "build": {"commit": "a" * 40},
            "limits": dict(max_runtime_s=900, stop_after_s=840, max_memory_mb=4096, stop_at_memory_mb=4000, threads=2),
            "arms": [dict(name="all", seeds=[5], grid_level=8, horizon_years=100, sample_every_years=50, repeat=1,
                          overrides={**protocol.DAWN_CONTROL, "dawn": "refined"})]})[0]
        job = worker.Job("nowhere", manifest, 1, "runner", "data", None)
        job.build = {"commit": "a" * 40, "dirty": False, "platform": "x", "compiler": "y", "runner_sha256": "0" * 64}
        protocol.check_result(json.loads(json.dumps(job.result("completed", None, whole))), manifest, 1)
        founded = [r for r in protocol.rows(whole["dawn"]["events"]) if r[1] == "founded"]
        self.assertEqual(len(founded), last["early.model.events.founded"])
        self.assertGreater(len(founded), 0)
        # The report reads both tables whole.
        read = {"metrics": whole}
        self.assertEqual(sum(e["what"] == "founded" for e in report.told(read)), len(founded))
        self.assertAlmostEqual(sum(p[2] for p in report.places(read, 100)), last["population.total"], delta=last["early.communities"])
        self.assertEqual(report.Atlas([read], (100,)).draw(read, 100, "", True).count("<circle"), last["early.communities"])
        del out["samples"][0]["early"]["model"]
        with self.assertRaises(protocol.Invalid):
            protocol.check_metrics({k: out[k] for k in KEEP}, unit)

    def test_the_runner_refuses_a_mixture(self):
        for rules in (("--dawn", "branch"), ("--dawn", "all", "--sow-people", "6"), ("--dawn", "all", "--rounds", "1")):
            with self.subTest(rules=rules):
                self.assertEqual(self.run_one(*rules)[0], 2)
        self.assertEqual(self.run_one("--dawn", "all", metrics=protocol.MOBILITY_METRICS)[0], 2)
        self.assertEqual(self.run_one("--dawn", "all", level="6")[0], 2)


if __name__ == "__main__":
    unittest.main()
