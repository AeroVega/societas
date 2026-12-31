"""The Phase 5 study must not turn missing events, switched queues or collapse into evidence."""
import copy
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from test_campaign import campaign, protocol, research
import gradual
import plot_report as report
import screening


def world(**overrides):
    v = dict.fromkeys(screening.OUTCOME_MEASURES, None)
    v.update(majority=3, partial=2, global_at_half=3, fixed_at_half=2, global200=5, global500=7, people500=1000,
             mobile_200=.2, hungry=.1, cpu_s=20, labour=.1, mixed_years=0, mobile_years=0,
             grain_share=.2, fish_share=.1, wild_share=.7, herd_share=0)
    return {**v, **overrides}


class Decision(unittest.TestCase):
    def test_censoring_is_not_an_event(self):
        d = report.paired(world(majority=None, global_at_half=None, global500=50), world())
        self.assertIsNone(d["at_half"])
        self.assertIsNone(d["delay"])
        self.assertFalse(d["signal"])

    def test_compare_real_outcomes_and_veto_a_single_pilot_collapse(self):
        panels = {}
        for key, n in (("screen", 6), ("pilot", 2)):
            p = panels[key] = {"control": {i: world() for i in range(n)}}
            for name in report.ARMS[1:]:
                p[name] = {i: world(majority=50, global_at_half=8, global500=10, hash=name) for i in range(n)}
        self.assertEqual([row[-1] for row in report.judge(panels)], ["advance", "stop", "stop"])
        panels["pilot"]["slow"][1]["people500"] = 249
        self.assertEqual(report.judge(panels)[0][-1], "stop")

    def test_independent_coordinators_keep_each_others_locks(self):
        with tempfile.TemporaryDirectory() as root, mock.patch.object(gradual, "ROOT", Path(root)):
            with gradual.station("screen").queue, gradual.station("pilot").queue:
                with self.assertRaises(research.Refused), gradual.station("guard").queue:
                    pass

    def test_wrong_panel_and_repeated_job_are_refused(self):
        plan = gradual.plan("guard")
        identity = dict(commit=gradual.BUILD, dirty=False, protocol_version=5, platform=campaign.LINUX, compiler="gcc")
        c = copy.deepcopy(plan)
        c["arms"][0]["seeds"] = [1]
        c.update(rules=dict(commit=gradual.BUILD, objects={}), build=dict(commit=gradual.BUILD, platform=campaign.LINUX,
                 compiler="gcc", files={}, source="test"), campaign_version=2)
        st = mock.Mock()
        st.build.return_value = st.folder.return_value = "."
        st.kept.return_value = dict(files={}, source="test", commit=gradual.BUILD)
        st.campaign.return_value = c
        st.verify.return_value = ({"completed": 1}, [])
        st.rows.return_value = [{"result": dict(work_unit_id="guard-job", worker=dict(host="tachi", guarded=True),
                                               build=identity, resources=dict(max_temperature_c=45))}]
        with mock.patch.object(gradual, "station", return_value=st), mock.patch.object(campaign, "rules_of", return_value={}), \
                mock.patch.object(protocol, "read", side_effect=lambda p: identity if Path(p).name == "identity.json"
                                  else original(p)), mock.patch.object(Path, "is_file", return_value=True):
            seen = set()
            gradual.checked("guard", seen)
            with self.assertRaises(campaign.Refused):
                gradual.checked("guard", seen)
            with self.assertRaises(campaign.Refused):
                gradual.checked("pilot", set())


original = protocol.read
