"""Screening work units and campaigns, version 3 (docs/research-station.md). Runs with test_research.py."""
import copy
import csv
import json
import os
import re
import shutil
import unittest
from unittest import mock

import campaign
import parameters
import protocol
import research
import screening
from test_campaign import COMMIT, Stationed, baseline
from test_research import FAKE, Folder, manifest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))


def screen(wid="unit-1", sow=1.45, split=1.0, **changes):
    return baseline(wid, **{"protocol_version": 3, "experiment": "farming_migration_screen",
                            "metrics": list(protocol.SCREEN_METRICS), "overrides": {"sow_people": sow, "split_crowding": split},
                            **changes})


class Version3(Folder):
    def ask(self, m, attempt=1, **env):
        with mock.patch.dict(os.environ, env):
            transport = research.local_transport(os.path.join(self.dir, "worker"), FAKE, FAKE)
            return transport.ask("run", {"manifest": m, "attempt": attempt}, 60)["result"]

    def test_only_the_two_rules_and_only_as_far_as_studied(self):
        protocol.check_manifest(screen())
        protocol.check_manifest(screen(sow=12, split=0.1))
        no_overrides = screen()
        del no_overrides["overrides"]
        good = {"sow_people": 3, "split_crowding": 0.5}
        for bad in (no_overrides, screen(overrides={"sow_people": 3}), screen(overrides={**good, "growth": 2}),
                    screen(overrides={**good, "kSplitCooldownYears": 1}), screen(sow=1.4), screen(sow=13), screen(split=0.05),
                    screen(split=1.5), screen(sow="3"), screen(sow=True), screen(sow=None), screen(overrides=[3, 0.5]),
                    screen(metrics=list(protocol.BASELINE_METRICS)), screen(experiment="civilization_baseline"),
                    # An older work unit cannot carry rules at all.
                    manifest(overrides=good), baseline(overrides=good)):
            with self.subTest(bad=bad), self.assertRaises(protocol.Invalid):
                protocol.check_manifest(bad)

    def test_a_result_says_what_was_asked_and_what_was_in_effect(self):
        unit = screen(sow=6, split=0.25)
        result = self.ask(unit)
        protocol.check_result(result, unit, 1)
        self.assertEqual(result["overrides"], unit["overrides"])
        self.assertEqual(result["metrics"]["rules"], unit["overrides"])
        with self.assertRaises(protocol.Invalid):
            protocol.check_result(result, screen(sow=3, split=0.25), 1)

        def broken(change):
            bad = copy.deepcopy(result)
            change(bad)
            return protocol.seal(bad)

        for name, change in {
            "other rules in effect": lambda r: r["metrics"]["rules"].update(sow_people=1.45),
            "no rules": lambda r: r["metrics"].pop("rules"),
            "a figure of the frontier missing": lambda r: r["metrics"]["samples"][1]["expansion"]["current"].pop("regions"),
            "a region with no opening year": lambda r: r["metrics"]["screening"]["opened"].pop(),
        }.items():
            with self.subTest(name), self.assertRaises(protocol.Invalid):
                protocol.check_result(broken(change), unit, 1)

    def test_a_runner_that_ran_other_rules_is_not_believed(self):
        result = self.ask(screen(sow=6), FAKE_SOW="1.45")
        self.assertEqual(result["outcome"], "failed")
        self.assertIn("rules in effect", result["reason"])

    def test_one_work_units_rules_reach_no_other(self):
        """The same worker, one job after another: each runner is told its own rules and nothing else."""
        for m in (screen("unit-a", sow=12, split=0.1), manifest("unit-b"), baseline("unit-c"), screen("unit-d")):
            self.assertEqual(self.ask(m)["outcome"], "completed")
        with open(self.runs) as f:
            self.assertEqual(f.read().splitlines(), ["run --sow-people=12 --split-crowding=0.1", "run", "run",
                                                     "run --sow-people=1.45 --split-crowding=1.0"])

    def test_nothing_in_the_game_can_set_a_research_rule(self):
        found = []
        for top in ("sim/bindings", "game"):
            for folder, dirs, names in os.walk(os.path.join(ROOT, *top.split("/"))):
                dirs[:] = [d for d in dirs if d not in (".godot", "assets", "bin")]
                for name in names:
                    if name.endswith((".cpp", ".h", ".gd")):
                        with open(os.path.join(folder, name), encoding="utf-8", errors="replace") as f:
                            text = f.read()
                        found += [name] if "research_rules" in text or "ResearchRules" in text else []
        self.assertEqual(found, [])


class Screenings(Stationed):
    """A station with a small screening campaign: a control and two arms on two seeds."""

    def plan(self, **changes):
        arm = lambda name, sow, split: {"name": name, "purpose": "", "grid_level": 6, "horizon_years": 50,
                                        "sample_every_years": 20, "seeds": ["s"],
                                        "overrides": {"sow_people": sow, "split_crowding": split}}
        return {"campaign_id": "camp", "question": "?", "design_direction": [], "rules_commit": COMMIT, "build_commit": COMMIT,
                "platform": "fake", "world": {}, "limits": baseline()["limits"], "seeds": {"s": [1, 3]},
                "arms": [arm("control", 1.45, 1.0), arm("late", 6, 1.0), arm("apart", 1.45, 0.25)], "targets": [],
                "earlier_evidence": {}, "stop_rules": [], "notes": [], "predeclared": {}, "control_reference": None, **changes}

    def declare(self, **changes):
        self.station.keep_build(self.bundle(), COMMIT, "a test")
        kept = self.station.build(COMMIT, "fake")
        shutil.copytree(self.station.build(COMMIT), kept, dirs_exist_ok=True)
        protocol.write_atomic(os.path.join(kept, "identity.json"),
                              {"protocol_version": 3, "commit": COMMIT, "dirty": False, "platform": "fake", "compiler": "none"})
        c = self.station.declare(self.plan(**changes))
        with open(FAKE, "rb") as f:  # (the stand-in runner is not the file in the bundle)
            c["build"]["files"]["societas_research"] = campaign.hashlib.sha256(f.read()).hexdigest()
        folder = self.station.folder("camp")
        protocol.write_atomic(os.path.join(folder, "campaign.json"), c)
        with open(os.path.join(folder, "campaign.sha256"), "w") as f:
            f.write(protocol.digest(c) + "\n")
        return c

    def run_all(self, c):
        ran, why = self.station.run(c, self.transport, say=lambda line: None)
        self.assertIsNone(why)
        return ran

    def test_seed_by_seed_with_the_control_first(self):
        c = self.declare()
        self.assertEqual([u["work_unit_id"] for u in campaign.units(c)],
                         [f"camp-{a}-s{s}" for s in (1, 3) for a in ("control", "late", "apart")])
        self.assertEqual(self.run_all(c), 6)
        self.assertEqual(self.station.verify(c), ({"completed": 6}, []))
        with open(self.runs) as f:
            self.assertEqual(f.read().splitlines()[:3], ["run --sow-people=1.45 --split-crowding=1.0",
                                                         "run --sow-people=6 --split-crowding=1.0",
                                                         "run --sow-people=1.45 --split-crowding=0.25"])

    def test_what_a_screening_campaign_may_not_be(self):
        arm = self.plan()["arms"][0]
        for name, changes in {
            "without a control": {"arms": self.plan()["arms"][1:]},
            "a seed without its control": {"arms": [arm, {**self.plan()["arms"][1], "seeds": [7]}]},
            "on a reserved seed": {"seeds": {"s": [1, 2001]}},
            "with an unstudied value": {"arms": [arm, {**arm, "name": "far", "overrides": {"sow_people": 20, "split_crowding": 1}}]},
        }.items():
            with self.subTest(name), self.assertRaises(protocol.Invalid):
                self.declare(campaign_id="camp", **changes)

    def test_reserved_seeds_are_refused_in_any_campaign(self):
        with self.assertRaises(protocol.Invalid):
            Stationed.declare(self, seeds={"old": [1], "new": [2012]})

    def test_the_seal_holds_the_results_and_is_written_once(self):
        c = self.declare()
        with self.assertRaises(research.Refused):
            self.station.seal(c)  # nothing has run
        self.run_all(c)
        sealed = self.station.seal(c)
        self.assertEqual(self.station.seal(c), sealed)  # the same record again is no change
        record = protocol.read(os.path.join(self.station.folder("camp"), "seal.json"))
        self.assertEqual(record["units"][1]["rules"], {"sow_people": 6, "split_crowding": 1})
        self.assertEqual(record["manifest_sha256"], protocol.digest(c))
        # A result swapped for another sound one is found, and cannot be sealed over.
        path = self.station.queue.path("camp-late-s1", "result-1.json")
        other = protocol.read(path)
        other["duration_s"] = 99
        protocol.write_atomic(path, protocol.seal(other))
        counts, wrong = self.station.verify(c)
        self.assertTrue(any("sealed" in line for line in wrong), wrong)
        with self.assertRaises(research.Refused):
            self.station.seal(c)

    def test_the_report_builds_from_what_was_run(self):
        """Every stand-in figure is 0 and no run reaches 500: the page must say so and not fall over."""
        plan = protocol.read(os.path.join(ROOT, "tools", "research", "campaigns", "screen-1.json"))
        c = self.declare(predeclared=plan["predeclared"])
        self.run_all(c)
        stage = screening.Stage(self.station, "camp")
        self.assertEqual(stage.control, "control")
        page = screening.Page({"screen": stage}, c["predeclared"], parameters.inventory("HEAD", ROOT),
                              {"title": "A <title>", "under": "{total} runs", "lead": "{{screen | late | population_500 | arm}}."})
        self.assertEqual(page.funnel["shortlist"], [])  # none reached 500, so none is within the guardrails
        text = page.html()
        self.assertIn("A &lt;title&gt;", text)
        self.assertIn("6 runs", text)
        self.assertIsNone(re.search(r"@[A-Z]+@", text))
        self.assertEqual(re.findall(r"(?:src|href)=\"(?!#)[^\"]*|url\(|https?://", text), [])  # nothing fetched, nothing linked
        json.loads(re.search(r'<script id="data" type="application/json">(.*?)</script>', text, re.S)[1])
        with self.assertRaises(protocol.Invalid):
            page.look_up("screen | late | nothing | arm")

    def test_exports_hold_the_rules(self):
        c = self.declare()
        self.run_all(c)
        out = os.path.join(self.dir, "out")
        self.station.export(c, out)
        with open(os.path.join(out, "units.csv"), newline="") as f:
            rows = list(csv.DictReader(f))
        self.assertEqual((rows[1]["arm"], rows[1]["declared_sow_people"], rows[1]["effective_sow_people"]), ("late", "6", "6.0"))
        with open(os.path.join(out, "regions.csv"), newline="") as f:
            self.assertIn("opened_year", next(csv.reader(f)))
        with open(os.path.join(out, "results.json")) as f:
            self.assertEqual(len(json.load(f)["results"]), 6)


class Made(screening.Stage):
    """A stage with made-up measures, to hold the choosing rules."""

    def __init__(self, gains, hashes=None, seeds=range(1, 7)):
        """gains: {arm: (overrides, {measure: [difference per seed]})}. The control's primary measures are 0.2."""
        arms = {"control": ((1.45, 1.0), {}), **gains}
        self.control, self.seeds = "control", list(seeds)
        self.overrides = {n: {"sow_people": o[0], "split_crowding": o[1]} for n, (o, _) in arms.items()}
        self.values = {}
        for name, (_, moved) in arms.items():
            self.values[name] = {}
            for i, seed in enumerate(self.seeds):
                v = {**dict.fromkeys(screening.MEASURES), "measured_years": 500, "population_500": 1000, "hunger": 0.01,
                     "worst_fall": 0.01, "cpu_s": 10, "half_farm": 2, "reach_200": 0.2, "reach_500": 0.2,
                     "hash": (hashes or {}).get(name, name) + str(seed)}
                for measure, values in moved.items():
                    v[measure] = (v[measure] or 0) + values[i]
                self.values[name][seed] = v


class Choosing(unittest.TestCase):
    PRE = protocol.read(os.path.join(ROOT, "tools", "research", "campaigns", "screen-1.json"))["predeclared"]

    def test_only_a_gain_on_enough_seeds_that_costs_nothing_named_is_promising(self):
        stage = Made({
            "wide": ((1.45, 0.25), {"reach_500": [0.1] * 6}),
            "late": ((3, 1.0), {"half_farm": [40] * 5 + [0]}),
            "four-seeds": ((3, 0.5), {"reach_500": [0.1] * 4 + [-0.1] * 2}),
            "small": ((6, 1.0), {"reach_500": [0.01] * 6}),
            "trade": ((6, 0.5), {"reach_500": [0.3] * 6, "reach_200": [-0.1] * 6}),
            "costly": ((12, 0.1), {"reach_500": [0.5] * 6, "cpu_s": [15] * 6}),
            "echo": ((12, 1.0), {}),
        }, hashes={"echo": "control"})
        out = screening.choose(stage, self.PRE)
        self.assertEqual(sorted(n for n, j in out["judged"].items() if j["promising"]), ["late", "wide"])
        self.assertEqual(out["shortlist"], ["late", "wide"])  # the half-farming delay is asked for first
        self.assertEqual(out["stands"]["echo"], "control")
        self.assertIn("cost", out["judged"]["costly"]["failed"][1])
        self.assertEqual(out["contrast"], "small")  # ...the smallest gain by year 500 of the rest, not the echo

    def test_with_nothing_promising_two_go_on_and_say_they_did_not_meet_the_rule(self):
        stage = Made({"a": ((3, 1.0), {"reach_500": [0.01] * 6}), "b": ((1.45, 0.5), {"reach_500": [0.015] * 6}),
                      "c": ((6, 1.0), {"reach_500": [-0.001] * 6})})
        out = screening.choose(stage, self.PRE)
        self.assertEqual(out["shortlist"], ["b", "a"])
        self.assertTrue(all("did not meet" in out["why"][n] for n in out["shortlist"]))
        self.assertEqual(out["contrast"], "c")

    def test_a_later_stage_must_see_half_as_much_the_same_way(self):
        first = Made({"wide": ((1.45, 0.25), {"reach_500": [0.1] * 6})})
        for gain, seeds, holds in ((0.05, 6, True), (0.04, 6, False), (-0.1, 6, False), (0.1, 3, False)):
            with self.subTest(gain=gain, seeds=seeds):
                later = Made({"wide": ((1.45, 0.25), {"reach_500": [gain] * seeds + [-gain] * (6 - seeds)})})
                self.assertEqual(screening.repeats(first, later, "wide", "reach_500", 4, self.PRE)["repeats"], holds)


@unittest.skipUnless(os.environ.get("SOCIETAS_RUNNER"), "set SOCIETAS_RUNNER to a built societas_research")
class RealScreen(unittest.TestCase):
    """On the real simulation: the control is the game, and a changed rule stays in its own run."""

    def run_runner(self, *args):
        import subprocess
        done = subprocess.run([os.path.abspath(os.environ["SOCIETAS_RUNNER"]), "--data",
                               os.path.join(ROOT, "game", "assets", "terrain", "worn_land.bin"), *args],
                              capture_output=True, timeout=300)
        lines = [json.loads(line) for line in done.stdout.splitlines() if not line.startswith(b'{"progress_years"')]
        return done.returncode, lines[-1] if lines else None

    def history(self, *rules, seed=1):
        # (Seed 1 at level 6 has a village crowded past 0.1, and none past 1, within 250 years.)
        code, out = self.run_runner("--seed", str(seed), "--years", "250", "--sample-every", "50", "--grid-level", "6",
                                    "--metrics", ",".join(protocol.SCREEN_METRICS), *rules)
        self.assertEqual(code, 0)
        return out

    def test_the_control_is_the_game_and_a_changed_rule_stays_in_its_run(self):
        plain = self.history()
        control = self.history("--sow-people", "1.45", "--split-crowding", "1.0")
        changed = self.history("--split-crowding", "0.1")
        again = self.history()
        self.assertEqual(plain["rules"], protocol.CONTROL)
        self.assertEqual(changed["rules"], {"sow_people": 1.45, "split_crowding": 0.1})
        self.assertEqual(plain["state_hashes"], control["state_hashes"])
        self.assertEqual(plain["state_hashes"], again["state_hashes"])
        self.assertNotEqual(plain["state_hash"], changed["state_hash"])

    def test_it_refuses_rules_nobody_has_studied(self):
        for rules in (("--sow-people", "1"), ("--sow-people", "13"), ("--sow-people", "nan"), ("--split-crowding", "0"),
                      ("--split-crowding", "2"), ("--split-crowding", "half")):
            with self.subTest(rules=rules):
                self.assertEqual(self.run_runner("--seed", "1", "--years", "1", "--grid-level", "5", *rules)[0], 2)


if __name__ == "__main__":
    unittest.main()
