"""The report's arithmetic and page (docs/research-station.md). Runs with the other research tests."""
import copy
import glob
import json
import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]
import campaign
import figures
import parameters
import protocol
import report
from test_campaign import Stationed

FULL = {"id": "t", "group": "g", "says": "s", "how": "h", "arm": "full", "unit": "share", "low": 0.5, "high": None, "status": "proposed"}
FINDINGS = {
    **dict.fromkeys(("title", "under", "lead", "decide", "censoring", "scorecard", "parameters"), "words"),
    **dict.fromkeys(("answer", "run", "histories", "lifeways", "maps", "milestones", "knowledge", "supply", "health", "outliers", "ranking", "resolution",
                     "plan", "plan_rules", "longer", "limits", "questions", "evidence"), ["{{full | population.total @ 40 | median}} <people>"]),
    "tiles": [{"value": "{{full | milestone:farming | count}}", "says": "farm"}], "six_maps": [[1, "the first"]],
    "bottlenecks": [{"title": "t", "kind": "Works, rare", "strength": "strong", "seen": "s", "matters": "m", "cause": "`kSplitReach`", "unknown": "u"}],
    "experiments": [{"name": "n", "varies": "v", "range": "r", "reads": "r", "risks": "r"}],
}


class Arithmetic(unittest.TestCase):
    def test_middle_and_its_uncertainty(self):
        self.assertEqual(figures.quantile([4, 1, 3, 2], 0.5), 2.5)
        self.assertIsNone(figures.median([]))
        self.assertIsNone(figures.median_interval(range(5)))
        self.assertEqual(figures.median_interval(range(1, 7)), (1, 6))    # 1 - 2 / 64: 96.9%
        self.assertEqual(figures.median_interval(range(1, 31)), (10, 21))  # the textbook ranks for 30
        low, high = figures.share_interval(0, 30)
        self.assertEqual(low, 0)
        self.assertAlmostEqual(high, 0.1135, 3)

    def test_worlds_watched_for_less_time_still_count(self):
        self.assertEqual(figures.reached_by([(10, 100), (20, 100), (30, 100), (40, 100)]), [10, 20, 30])
        # Two of four got there, one was lost sight of before the second did: half got there by 30, not by 10.
        self.assertEqual(figures.reached_by([(10, 100), (None, 20), (30, 100), (None, 100)])[1], 30)
        self.assertEqual(figures.reached_by([(None, 50)] * 3), [None] * 3)
        # One world watched far longer than nine others does not speak for them.
        self.assertEqual(figures.reached_by([(None, 50)] * 9 + [(90, 100)]), [None] * 3)

    def test_numbers_a_person_can_read(self):
        for value, unit, words in ((302_000, "", "302 k"), (1_240_000, "", "1.24 M"), (0.074, "share", "7.4%"), (0.5, "share", "50%"),
                                   (1, "share of worlds", "100%"), (0, "share", "0%"), (None, "", "–"), (12, "", "12"), (1.146, "", "1.15")):
            self.assertEqual(figures.num(value, unit), words)


class Page(Stationed):
    def evidence(self, **changes):
        arm = {"purpose": "", "horizon_years": 50, "sample_every_years": 20}
        c = self.declare(arms=[{"name": "full", "grid_level": 8, "seeds": ["old"], **arm}, {"name": "screen", "grid_level": 6, "seeds": ["old"], **arm}],
                         **changes)
        self.run_it(c, mode="censor")
        return report.Evidence(self.station, "camp")

    def test_targets_are_judged_only_on_what_was_watched(self):
        ev = self.evidence()
        self.assertEqual(ev.wrong, [])
        judge = lambda measure, **more: ev.judge({**FULL, "measure": measure, **more})
        self.assertEqual(judge({"worlds": "farming", "by": 40})["median"], 1)
        self.assertEqual(judge({"worlds": "farming", "by": 50})["says"], "not measured")  # nobody was watched that long
        self.assertEqual(judge({"milestone": "town"}, unit="years")["says"], "not reached by half")
        self.assertEqual(judge({"milestone": "farming"}, unit="years", low=3)["says"], "below")
        self.assertEqual(judge({"regions_at": "farming"})["median"], 1)
        seen = judge({"figure": ["population.total"], "year": 40}, low=None, high=340)
        self.assertEqual((seen["n"], seen["median"], seen["says"]), (2, 340, "inside"))
        self.assertEqual(judge({"figure": ["population.total"], "year": 40, "where": {"figure": ["supply.settled"], "year": 40}})["n"], 0)

    def test_targets_that_ask_for_nothing_measured_are_refused(self):
        good = {**FULL, "measure": {"figure": ["population.total"], "year": 40}}
        arms = [{"name": "full", "horizon_years": 50, "sample_every_years": 20}]
        campaign.check_targets({"arms": arms, "targets": [good]})
        for bad in ({"status": "approved"}, {"arm": "other"}, {"low": None}, {"measure": {"figure": ["population.totl"], "year": 40}},
                    {"measure": {"figure": ["population.total"], "year": 45}}, {"measure": {"milestone": "flight"}},
                    {"measure": {"worlds": "farming"}}, {"measure": {"milestone": "town", "worlds": "town", "by": 40}}):
            with self.subTest(bad=bad), self.assertRaises(protocol.Invalid):
                campaign.check_targets({"arms": arms, "targets": [{**good, **bad}]})

    def test_the_page_stands_alone_and_looks_its_numbers_up(self):
        ev = self.evidence(targets=[{**FULL, "measure": {"figure": ["population.total"], "over": ["population.total"], "year": 40}}])
        page = report.page(ev, FINDINGS, parameters.inventory("HEAD", os.path.dirname(os.path.dirname(os.path.dirname(HERE)))))
        self.assertIn("340 &lt;people&gt;", page)
        self.assertIn("<b>2 of 2</b>", page)
        self.assertNotIn("{{", page)
        self.assertIsNone(re.search(r"@[A-Z]+@", page))
        self.assertEqual(re.findall(r"(?:src|href)=\"(?!#)[^\"]*|url\(|https?://", page), [])  # nothing fetched, nothing linked
        json.loads(re.search(r'<script id="data" type="application/json">(.*?)</script>', page, re.S)[1])
        for wrong in ("nowhere | population.total @ 40 | median", "full | population.totl @ 40 | median", "full | population.total @ 45 | median"):
            with self.subTest(wrong=wrong), self.assertRaises(protocol.Invalid):
                ev.look_up(wrong)


class Committed(unittest.TestCase):
    ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))

    def test_the_inventory_finds_every_parameter_once(self):
        found = parameters.inventory("HEAD", self.ROOT)
        self.assertGreater(len(found), 60)
        self.assertTrue(all(p["value"] and p["line"] for p in found))

    def test_plans_ask_only_for_what_is_measured(self):
        plans = [p for p in glob.glob(os.path.join(self.ROOT, "tools", "research", "campaigns", "*.json")) if not p.endswith(".findings.json")]
        self.assertTrue(plans)
        for path in plans:
            campaign.check_targets(copy.deepcopy(protocol.read(path)))


if __name__ == "__main__":
    unittest.main()
