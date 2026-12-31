"""Screening work units and campaigns, version 3 (docs/research-station.md). Runs with test_research.py."""
import argparse
import contextlib
import copy
import csv
import io
import json
import os
import re
import shutil
import tempfile
import types
import unittest
from unittest import mock

import campaign
import measures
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


class Version4(unittest.TestCase):
    """Protocol 4 asks for the established footholds by name. Protocol 3 cannot ask for them, and its figures stay as they were."""

    def unit(self, **changes):
        return screen("unit-4", **{"protocol_version": 4, "metrics": list(protocol.ESTABLISHED_METRICS), **changes})

    def test_it_asks_for_the_established_figures_and_nothing_else(self):
        protocol.check_manifest(self.unit())
        for name, bad in {"without the established figures": self.unit(metrics=list(protocol.SCREEN_METRICS)),
                          "protocol 3 asking for them": screen("unit-3", metrics=list(protocol.ESTABLISHED_METRICS)),
                          "another experiment": self.unit(experiment="civilization_baseline")}.items():
            with self.subTest(bad=name), self.assertRaises(protocol.Invalid):
                protocol.check_manifest(bad)

    def test_each_established_figure_is_defined(self):
        for path in measures.ESTABLISHED:
            self.assertIsNotNone(measures.definition(path), path)
        self.assertTrue(all(path.startswith("established.") for path in measures.ESTABLISHED))

    def test_the_v3_definitions_say_presence_and_habitation(self):
        self.assertIn("Presence", measures.definition("expansion.current.footholds")[1])
        self.assertIn("Habitation", measures.definition("expansion.historical.footholds")[1])
        self.assertIn("settled", measures.definition("established.now.footholds")[1])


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

    def test_plots_require_fixed_bars_and_an_unchanged_control(self):
        import gradual
        plan = gradual.plan("screen")
        c = self.declare(arms=plan["arms"], seeds=plan["seeds"], predeclared=plan["predeclared"])
        units = campaign.units(c)
        self.assertEqual(len(units), 24)
        self.assertEqual(units[0]["protocol_version"], 5)
        self.assertEqual(units[0]["metrics"], list(protocol.ADOPTION_METRICS))
        for change in ({"plots": True}, {"plots": .03}, {"split_crowding": .1}, {"sow_people": 12}):
            with self.assertRaises(protocol.Invalid):
                protocol.check_manifest({**units[1], "overrides": {**units[1]["overrides"], **change}})
        with self.assertRaises(protocol.Invalid):
            campaign.check_campaign({**c, "arms": c["arms"][1:]})
        with self.assertRaises(protocol.Invalid):
            campaign.check_campaign({**c, "predeclared": {"protocol": 5, "selection": {"version": 1}}})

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

    def test_a_result_from_another_platform_is_not_judged(self):
        c = self.declare()
        self.run_all(c)
        path = self.station.queue.path("camp-late-s1", "result-1.json")
        moved = protocol.read(path)
        moved["build"]["platform"] = "elsewhere"
        protocol.write_atomic(path, protocol.seal(moved))
        counts, wrong = self.station.verify(c)
        self.assertTrue(any("elsewhere" in line for line in wrong), wrong)

    def test_the_report_builds_from_what_was_run(self):
        """Every stand-in figure is 0 and no run reaches 500: the page must say so and not fall over."""
        plan = protocol.read(os.path.join(ROOT, "tools", "research", "campaigns", "screen-1.json"))
        c = self.declare(predeclared=plan["predeclared"])
        self.run_all(c)
        self.station.seal(c)  # a stage is judged only once it is sealed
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


class SelectionVersions(unittest.TestCase):
    """Version 1 is the screen-1 rules as judged. Version 2, declared later, reads outcomes and never waives a collapse."""
    V1 = Choosing.PRE
    V2 = {**Choosing.PRE, "selection": {"version": 2}}

    def test_an_arm_that_repeats_another_outcome_is_its_duplicate_under_version_2(self):
        gains = {"wide": ((1.45, 0.25), {"reach_500": [0.1] * 6}), "twin": ((3, 0.25), {"reach_500": [0.1] * 6})}
        stage = Made(gains)  # different state hashes, the same outcome on every seed
        self.assertEqual(screening.choose(stage, self.V1)["stands"]["twin"], "twin")
        self.assertEqual(screening.choose(stage, self.V1)["shortlist"], ["wide", "twin"])
        out = screening.choose(stage, self.V2)
        self.assertEqual(out["stands"]["twin"], "wide")  # the nearer to the game's rules stands for it
        self.assertTrue(out["judged"]["twin"]["promising"])  # still judged, and reported as a duplicate
        self.assertEqual(out["shortlist"], ["wide"])

    def test_outcomes_that_differ_on_one_seed_are_not_duplicates(self):
        gains = {"wide": ((1.45, 0.25), {"reach_500": [0.1] * 6}), "near": ((3, 0.25), {"reach_500": [0.1] * 5 + [0.101]})}
        stage = Made(gains)
        self.assertEqual(screening.choose(stage, self.V2)["stands"]["near"], "near")

    def test_a_collapse_fails_the_stage_under_version_2_whatever_the_guard_share(self):
        screen = Made({"wide": ((1.45, 0.25), {"reach_500": [0.1] * 6})})
        retest = Made({"wide": ((1.45, 0.25), {"reach_500": [0.1] * 24})}, seeds=range(101, 125))
        laconia = Made({"wide": ((1.45, 0.25), {"reach_500": [0.1] * 6})}, seeds=[1, 3, 7, 9, 13, 22])
        retest.values["wide"][110]["population_500"] = 100  # one seed of 24 ends at a tenth of its control's people
        self.assertTrue(screening.graduate(screen, retest, laconia, ["wide"], self.V1)["wide"]["graduates"])
        self.assertFalse(screening.graduate(screen, retest, laconia, ["wide"], self.V2)["wide"]["graduates"])
        full = Made({"wide": ((1.45, 0.25), {"reach_500": [0.1] * 6})}, seeds=[1, 3, 7, 9, 13, 22])
        full.values["wide"][7]["population_500"] = 100
        graduated = {"wide": {"graduates": True, "graduates_on": ["reach_500"]}}
        self.assertTrue(screening.transfer(screen, full, graduated, self.V1)["wide"]["transfers"]["reach_500"])
        self.assertFalse(screening.transfer(screen, full, graduated, self.V2)["wide"]["transfers"]["reach_500"])

    def test_the_version_is_one_the_funnel_knows(self):
        self.assertEqual(screening.selection_version(self.V1), 1)
        self.assertEqual(screening.selection_version(self.V2), 2)
        with self.assertRaises(protocol.Invalid):
            screening.selection_version({"selection": {"version": 3}})


PLAN = protocol.read(os.path.join(ROOT, "tools", "research", "campaigns", "screen-1.json"))


def stage_gains(n):
    """Made-up outcomes for n seeds: 'wide' and 'far' are promising, 'late' is the contrast."""
    return {"wide": ((1.45, 0.25), {"reach_500": [0.1] * n}), "far": ((6, 0.5), {"reach_500": [0.03] * n}),
            "late": ((6, 1.0), {"reach_500": [0.0] * n})}


SEEDS = {"screen": [1, 3, 7, 9, 13, 22], "retest": list(range(101, 125)), "laconia": [1, 3, 7, 9, 13, 22],
         "full": [1, 3, 7, 9, 13, 22]}


def stage_made(name, campaign_id, c, seeds):
    """A stage with made-up outcomes and the manifest c, as load would hold it."""
    stage = Made(stage_gains(len(seeds)), seeds=seeds)
    stage.id, stage.c = campaign_id, c
    return stage


class StageDeclarations(unittest.TestCase):
    """A campaign fills stage A, B or C only as the screen's own rules declare that stage."""

    def setUp(self):
        screen_c = {**copy.deepcopy(PLAN), "campaign_id": "screen-1", "campaign_version": 2,
                    "build": {"commit": COMMIT, "platform": campaign.LINUX}, "rules": {"commit": COMMIT, "objects": {"sim/core": "a" * 40}}}
        self.screen = stage_made("screen", "screen-1", screen_c, SEEDS["screen"])
        self.stages, self.plans = {"screen": self.screen}, {}
        for key in ("retest", "laconia", "full"):
            plan = screening.plan_next(self.stages, key, COMMIT, PLAN["predeclared"])
            self.plans[key] = plan
            c = {**screening.declared_fields(plan), "campaign_id": plan["campaign_id"], "campaign_version": 2,
                 "build": {"commit": COMMIT, "platform": screening.STAGE_PLATFORM[key]},
                 "rules": {"commit": COMMIT, "objects": screen_c["rules"]["objects"]}}
            self.stages[key] = stage_made(key, plan["campaign_id"], c, SEEDS[key])

    def test_the_stages_the_rules_declare_are_accepted(self):
        for key in ("retest", "laconia", "full"):
            with self.subTest(stage=key):
                screening.declared_as(self.stages[key], key, self.screen, self.plans[key])

    def test_a_campaign_that_is_not_the_stage_is_refused(self):
        cases = {
            "another stage's text": lambda c: c["predeclared"].update(stage="A different question, on other seeds."),
            "another screen": lambda c: c["predeclared"].update(screen_manifest_sha256="0" * 64),
            "one arm at another resolution": lambda c: c["arms"][1].update(grid_level=8 if c["arms"][1]["grid_level"] == 6 else 6),
            "an arm at other overrides under its name": lambda c: c["arms"][1].update(overrides={"sow_people": 12, "split_crowding": 0.1}),
            "a control that is not the game's rules": lambda c: c["arms"][0].update(overrides={"sow_people": 1.45, "split_crowding": 0.5}),
            "a seed missing from one arm": lambda c: c["arms"][2].update(seeds=c["arms"][2]["seeds"][:-1]),
            "another horizon": lambda c: c["arms"][1].update(horizon_years=400),
            "another sample schedule": lambda c: c["arms"][1].update(sample_every_years=20),
            "an arm the rules did not pick": lambda c: c["arms"].append({**c["arms"][1], "name": "extra"}),
            "other limits": lambda c: c["limits"].update(max_runtime_s=999),
            "another simulation rule": lambda c: c["rules"]["objects"].update({"sim/core": "b" * 40}),
            "another build": lambda c: c["build"].update(commit="1" * 40),
            "another platform": lambda c: c["build"].update(platform="elsewhere"),
            "another campaign id": lambda c: c.update(campaign_id="other-1"),
        }
        for key in ("retest", "laconia", "full"):
            for name, edit in cases.items():
                with self.subTest(stage=key, change=name):
                    c = copy.deepcopy(self.stages[key].c)
                    edit(c)
                    with self.assertRaises(research.Refused):
                        screening.declared_as(types.SimpleNamespace(id="other", c=c), key, self.screen, self.plans[key])

    def test_one_campaign_fills_one_stage_and_stage_c_follows_a_and_b(self):
        fake = {"screen-1": self.screen, **{s.id: s for k, s in self.stages.items() if k != "screen"}}

        def load(**stages):
            args = argparse.Namespace(**{"id": "screen-1", "retest": None, "laconia": None, "full": None, **stages})
            with mock.patch.object(screening, "Stage", side_effect=lambda station, cid: fake[cid]):
                return screening.load(None, args)

        self.assertEqual(set(load(retest="retest-1", laconia="laconia-1", full="full-1")[0]), {"screen", "retest", "laconia", "full"})
        for stages in (dict(retest="retest-1", laconia="retest-1", full="retest-1"),  # the reproduced false funnel
                       dict(retest="retest-1", laconia="laconia-1", full="retest-1"),
                       dict(retest="retest-1", laconia="retest-1"),
                       dict(retest="laconia-1", laconia="retest-1"),  # swapped: the platforms say so
                       dict(retest="retest-1", full="full-1"),  # stage C without B
                       dict(retest="full-1", laconia="laconia-1"),
                       dict(retest="screen-1")):
            with self.subTest(**stages), self.assertRaises(research.Refused):
                load(**stages)


class FakeStation:
    """Gives a Stage its manifest and no results, so that what Stage itself checks is what is tested."""

    def __init__(self, c, folder):
        self.c, self.folder_path = c, folder

    def campaign(self, campaign_id):
        return self.c

    def verify(self, c):
        return {}, []

    def rows(self, c):
        return []

    def folder(self, campaign_id):
        return self.folder_path


class StageChecks(unittest.TestCase):
    """What a stage must be before anything is judged from it: one resolution, one control, sealed."""

    def stage(self, c, sealed=True):
        with tempfile.TemporaryDirectory() as folder:
            if sealed:
                open(os.path.join(folder, "seal.json"), "w").close()
            return screening.Stage(FakeStation(c, folder), "laconia-1")

    def setUp(self):
        self.c = {**copy.deepcopy(PLAN), "campaign_id": "laconia-1", "campaign_version": 2,
                  "build": {"commit": COMMIT, "platform": "windows-x86_64"}, "rules": {"commit": COMMIT, "objects": {}}}
        self.stage(self.c)  # the base is sound

    def test_refused_when_unsound(self):
        def change(edit):
            c = copy.deepcopy(self.c)
            edit(c)
            return c
        cases = {
            "mixed resolutions": (change(lambda c: c["arms"][1].update(grid_level=8)), "mixes resolutions"),
            "two arms that are the control": (change(lambda c: c["arms"].append({**c["arms"][0], "name": "twin"})), "exactly one"),
            "no control": (change(lambda c: c["arms"][0].update(overrides={"sow_people": 3, "split_crowding": 1.0})), "exactly one"),
            "not a screening campaign": (change(lambda c: c.update(campaign_version=1)), "not a screening campaign"),
        }
        for name, (c, why) in cases.items():
            with self.subTest(change=name), self.assertRaisesRegex(research.Refused, why):
                self.stage(c)
        with self.subTest(change="not sealed"), self.assertRaisesRegex(research.Refused, "not sealed"):
            self.stage(self.c, sealed=False)


@unittest.skipUnless(os.path.isfile(os.path.join(research.default_queue(), "campaigns", "screen-1", "seal.json")),
                     "needs the sealed research queue on this machine")
class TheReproduction(unittest.TestCase):
    """The sealed campaigns: the true four are judged, and the false funnel that reused one campaign is refused."""

    def choose(self, *stages):
        err = io.StringIO()
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(err):
            code = screening.main(["choose", "screen-1", *stages])
        return code, err.getvalue()

    def test_the_true_funnel_is_judged(self):
        self.assertEqual(self.choose("--retest", "retest-1", "--laconia", "laconia-1", "--full", "full-1")[0], 0)

    def test_the_false_funnel_is_refused(self):
        code, err = self.choose("--retest", "retest-1", "--laconia", "retest-1", "--full", "retest-1")
        self.assertEqual(code, 2)
        self.assertIn("fills one stage", err)
        self.assertEqual(self.choose("--retest", "laconia-1", "--laconia", "retest-1")[0], 2)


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

    def history(self, *rules, seed=1, metrics=protocol.SCREEN_METRICS):
        # (Seed 1 at level 6 has a village crowded past 0.1, and none past 1, within 250 years.)
        code, out = self.run_runner("--seed", str(seed), "--years", "250", "--sample-every", "50", "--grid-level", "6",
                                    "--metrics", ",".join(metrics), *rules)
        self.assertEqual(code, 0)
        return out

    def test_the_established_figures_add_to_a_run_and_change_nothing_else(self):
        plain = self.history()  # protocol 3's figures
        more = self.history(metrics=protocol.ESTABLISHED_METRICS)
        self.assertEqual(plain["state_hashes"], more["state_hashes"])
        self.assertEqual([s["expansion"] for s in plain["samples"]], [s["expansion"] for s in more["samples"]])
        self.assertTrue(all("established" not in s for s in plain["samples"]))
        self.assertTrue(all("established" in s for s in more["samples"]))
        # Each run is checked against the protocol it was asked under, and a protocol 3 result cannot carry them.
        keep = ("state_hash", "samples", "state_hashes", "history", "rules", "screening")
        as_asked = {"horizon_years": 250, "sample_every_years": 50, "overrides": dict(protocol.CONTROL)}
        protocol.check_metrics({k: plain[k] for k in keep}, {**as_asked, "protocol_version": 3, "metrics": list(protocol.SCREEN_METRICS)})
        protocol.check_metrics({k: more[k] for k in keep}, {**as_asked, "protocol_version": 4, "metrics": list(protocol.ESTABLISHED_METRICS)})
        with self.assertRaises(protocol.Invalid):
            protocol.check_metrics({k: more[k] for k in keep}, {**as_asked, "protocol_version": 3, "metrics": list(protocol.SCREEN_METRICS)})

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

    def test_plots_are_repeatable_and_measure_real_receipts(self):
        def run(*args):
            return self.history(*args, metrics=protocol.ADOPTION_METRICS)
        plain = run()
        a = run("--plots", "0.005")
        b = run("--plots", "0.005")
        self.assertEqual(a["samples"], b["samples"])
        self.assertEqual(a["state_hashes"], b["state_hashes"])
        self.assertNotEqual(a["state_hash"], plain["state_hash"])
        self.assertEqual(plain["state_hashes"], self.history()["state_hashes"])
        self.assertTrue(any(s["adoption"]["grain"] > 0 and s["adoption"]["wild"] > 0 for s in a["samples"]))
        keep = ("state_hash", "samples", "state_hashes", "history", "rules", "screening")
        metrics = {k: a[k] for k in keep}
        asked = dict(protocol_version=5, metrics=list(protocol.ADOPTION_METRICS), horizon_years=250,
                     sample_every_years=50, overrides={**protocol.CONTROL, "plots": .005})
        protocol.check_metrics(metrics, asked)
        del metrics["samples"][0]["adoption"]["fields"]
        with self.assertRaises(protocol.Invalid):
            protocol.check_metrics(metrics, asked)

    def test_it_refuses_rules_nobody_has_studied(self):
        for rules in (("--sow-people", "1"), ("--sow-people", "13"), ("--sow-people", "nan"), ("--split-crowding", "0"),
                      ("--split-crowding", "2"), ("--split-crowding", "half")):
            with self.subTest(rules=rules):
                self.assertEqual(self.run_runner("--seed", "1", "--years", "1", "--grid-level", "5", *rules)[0], 2)


if __name__ == "__main__":
    unittest.main()
