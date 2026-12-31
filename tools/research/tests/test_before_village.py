"""Phase 6: the declared rules count what they say, and the two switches cannot be mixed with other rules."""
import json
import os
import subprocess
import unittest
import unittest.mock
from concurrent.futures import ThreadPoolExecutor

from test_campaign import campaign, protocol
import before_village as study
import measures

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))


def world(**changes):
    v = dict.fromkeys(study.SAME, 1)
    v.update(before_grain=3, regions_200=4, regions_500=50, lasting_500=40, founders=300, people_500=100000,
             worst_quarter=0.0, hunger=0.02, worst_fall=0.02, cpu_s=20)
    return {**v, **changes}


def panels(**arms):
    """A screen and a pilot where each named arm has these changes on every seed, and the others are the control."""
    return {stage: {arm: {s: world(**arms.get(arm, {})) for s in range(n)} for arm in study.ARMS}
            for stage, n in (("screen", 6), ("pilot", 2))}


class Judging(unittest.TestCase):
    WIDE = dict(before_grain=10, regions_200=9, regions_500=60)

    def by_arm(self, p):
        return {d["arm"]: d for d in study.judge(p)}

    def test_a_wide_arm_advances_and_the_unchanged_ones_are_the_control(self):
        d = self.by_arm(panels(fission=self.WIDE))
        self.assertTrue(d["fission"]["advances"])
        self.assertEqual((d["rounds"]["same_as"], d["rounds"]["advances"]), ("control", False))

    def test_the_same_outcome_advances_once(self):
        d = self.by_arm(panels(fission=self.WIDE, both=self.WIDE))
        self.assertEqual((d["both"]["same_as"], d["both"]["advances"]), ("fission", False))

    def test_farming_later_without_spreading_sooner_is_no_signal(self):
        self.assertEqual(self.by_arm(panels(rounds={**self.WIDE, "regions_200": 4}))["rounds"]["signals"], 0)

    def test_land_won_early_and_lost_later_does_not_advance(self):
        for lost in ("regions_500", "lasting_500"):
            self.assertFalse(self.by_arm(panels(fission={**self.WIDE, lost: 10}))["fission"]["advances"])

    def test_slow_growth_is_reported_and_only_collapse_vetoes(self):
        slow = self.by_arm(panels(fission={**self.WIDE, "people_500": 5000}))["fission"]
        self.assertTrue(slow["advances"] and slow["phase5_veto"])
        for sick in ({"people_500": 599}, {"worst_quarter": 0.21}):
            p = panels(fission=self.WIDE)
            p["pilot"]["fission"][1].update(sick)
            self.assertFalse(self.by_arm(p)["fission"]["advances"])

    def test_effects_and_their_interaction(self):
        p = panels(rounds={"before_grain": 4}, fission={"before_grain": 8}, both={"before_grain": 12})["pilot"]
        self.assertEqual(study.effects(p, "before_grain")[0], (2.5, 6.5, 3))
        p["both"][0]["before_grain"] = None
        self.assertIsNone(study.effects(p, "before_grain")[0])

    def test_nothing_later_runs_unless_an_arm_advanced(self):
        with unittest.mock.patch.object(study, "checked", side_effect=lambda s, _: (None, s)), \
                unittest.mock.patch.object(study, "values_of", side_effect=panels().get), \
                self.assertRaises(campaign.Refused):
            study.plan("retest")
        with unittest.mock.patch.object(study, "checked", side_effect=lambda s, _: (None, s)), \
                unittest.mock.patch.object(study, "values_of", side_effect=panels(fission=self.WIDE).get):
            self.assertEqual([a["name"] for a in study.plan("retest")["arms"]], ["control", "fission"])


class Version6(unittest.TestCase):
    def test_the_two_switches_and_nothing_else(self):
        ok = protocol.MOBILE_CONTROL
        for on in ({}, {"rounds": 1}, {"fission": 1}, {"rounds": 1, "fission": 1}):
            protocol.check_overrides({**ok, **on}, 6)
        for bad in ({"rounds": True}, {"rounds": 2}, {"fission": 0.5}, {"plots": 0.005}, {"sow_people": 6}, {"split_crowding": 0.25}):
            with self.subTest(bad=bad), self.assertRaises(protocol.Invalid):
                protocol.check_overrides({**ok, **bad}, 6)
        with self.assertRaises(protocol.Invalid):
            protocol.check_overrides({**ok, "rounds": 1}, 5)

    def test_every_panel_avoids_the_reserved_seeds(self):
        self.assertTrue(all(s not in campaign.RESERVED for _, _, seeds in study.PANELS.values() for s in seeds))

    def test_the_declaration_is_plain_ascii(self):
        (study.HERE / "campaigns/village-6.txt").read_text(encoding="ascii")


@unittest.skipUnless(os.environ.get("SOCIETAS_RUNNER"), "set SOCIETAS_RUNNER to a built societas_research")
class RealRuns(unittest.TestCase):
    def run_one(self, *rules, metrics=protocol.MOBILITY_METRICS):
        done = subprocess.run([os.path.abspath(os.environ["SOCIETAS_RUNNER"]), "--data",
                               os.path.join(ROOT, "game", "assets", "terrain", "worn_land.bin"), "--seed", "5", "--years", "150",
                               "--sample-every", "50", "--grid-level", "6", "--metrics", ",".join(metrics), *rules],
                              capture_output=True, timeout=300)
        lines = [json.loads(x) for x in done.stdout.splitlines() if not x.startswith(b'{"progress_years"')]
        return done.returncode, lines[-1] if lines else None

    def test_repeatable_whole_and_the_control_is_the_game(self):
        asked = [((), protocol.ADOPTION_METRICS), ((), protocol.MOBILITY_METRICS),
                 *((("--rounds", str(a), "--fission", str(b)), protocol.MOBILITY_METRICS) for a, b in ((1, 0), (0, 1), (1, 1), (1, 1)))]
        with ThreadPoolExecutor(3) as pool:
            game, control, rounds, fission, both, again = pool.map(lambda x: self.run_one(*x[0], metrics=x[1]), asked)
        self.assertEqual({r[0] for r in (game, control, rounds, fission, both, again)}, {0})
        game, control, rounds, fission, both, again = (r[1] for r in (game, control, rounds, fission, both, again))
        self.assertEqual(game["state_hashes"], control["state_hashes"])
        self.assertEqual((both["state_hashes"], both["samples"], both["journeys"]), (again["state_hashes"], again["samples"], again["journeys"]))
        self.assertEqual(len({r["state_hash"] for r in (control, rounds, fission, both)}), 4)
        keep = ("state_hash", "samples", "state_hashes", "history", "rules", "screening", "journeys")
        for out, a, b in ((control, 0, 0), (rounds, 1, 0), (fission, 0, 1), (both, 1, 1)):
            unit = dict(protocol_version=6, metrics=list(protocol.MOBILITY_METRICS), horizon_years=150, sample_every_years=50,
                        overrides={**protocol.MOBILE_CONTROL, "rounds": a, "fission": b})
            protocol.check_metrics({k: out[k] for k in keep}, unit)
            last = dict(measures.flat(out["samples"][-1]))
            classified = last["mobility.regions.lasting"] + last["mobility.regions.recurring"] + last["mobility.regions.passing"]
            self.assertEqual(classified, last["expansion.inhabited.regions_ever"])
            # And the ledger's own seasons account for every one of them, and for those between two yearly looks.
            seasons = sum(1 for region, stay in zip(out["history"]["regions"], out["journeys"]["stays"]) if region[3] and stay[0])
            self.assertEqual(classified + last["mobility.regions.between"], seasons)
            self.assertEqual(last["mobility.daughters.sent"], last["mobility.parted.opportunity"] + last["mobility.parted.pressure"])
            self.assertEqual(last["mobility.daughters.sent"] > 0, bool(b))
            if a:
                self.assertEqual(sum(last["mobility.settled." + k] for k in ("dry", "lean_season", "lean_year", "better", "no_ground")), 0)
        del out["samples"][0]["mobility"]["moves"]
        with self.assertRaises(protocol.Invalid):
            protocol.check_metrics({k: out[k] for k in keep}, unit)

    def test_the_runner_refuses_a_mixture(self):
        for rules in (("--rounds", "2"), ("--fission", "yes"), ("--rounds", "1", "--sow-people", "6"), ("--fission", "1", "--plots", "0.005")):
            with self.subTest(rules=rules):
                self.assertEqual(self.run_one(*rules)[0], 2)
        self.assertEqual(self.run_one("--rounds", "1", metrics=protocol.ADOPTION_METRICS)[0], 2)


if __name__ == "__main__":
    unittest.main()
