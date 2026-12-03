import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import mission
import map_quality

def minimal_report():
    return map_quality.analyze({"maps":{"prontera":{"status":"content","warps_out":[],"spawns":[]}}},["prontera"],None)


class EvidenceTests(unittest.TestCase):
    def test_bad_profiler_missing_yaw_never_pass(self):
        with tempfile.TemporaryDirectory() as t:
            out=Path(t);(out/'world').mkdir()
            (out/'world/maps.json').write_text(json.dumps(minimal_report()))
            lines=['| prontera | 0 | 0.1 | 0.2 | 0.1 | 0.2 | 1 | 30000 | 2 | 2 |']
            (out/'host_eight_yaw_perf.log').write_text('\n'.join(lines))
            mission.annotate_render_reports(out,{'status':'PASS','maps':['prontera']})
            row=json.loads((out/'world/maps.json').read_text())['maps'][0]
            self.assertEqual(row['host_render'],'FAIL')
            self.assertEqual(row['host_yaws_with_profiler_evidence'],1)

    def test_eight_good_yaws_required(self):
        with tempfile.TemporaryDirectory() as t:
            out=Path(t);(out/'content').mkdir()
            (out/'content/maps.json').write_text(json.dumps(minimal_report()))
            (out/'host_eight_yaw_perf.log').write_text('\n'.join(
              f'| prontera | {i} | 0.1 | 0.2 | 0.1 | 0.2 | 1 | 30000 | 2 | 2 |' for i in range(8)))
            mission.annotate_render_reports(out,{'status':'PASS','maps':['prontera']})
            row=json.loads((out/'content/maps.json').read_text())['maps'][0]
            self.assertEqual(row['host_render'],'PASS')
            self.assertEqual(row['host_yaws_with_profiler_evidence'],8)
            self.assertEqual(row['host_perf_metrics']['peak_host_rss_kb'],30000)

    def test_not_run_remains_not_run(self):
        with tempfile.TemporaryDirectory() as t:
            out=Path(t);(out/'world').mkdir()
            (out/'world/maps.json').write_text(json.dumps({'maps':[{'map':'prontera','host_render':'NOT_RUN'}]}))
            mission.annotate_render_reports(out,{'status':'NOT_RUN','maps':['prontera']})
            self.assertEqual(json.loads((out/'world/maps.json').read_text())['maps'][0]['host_render'],'NOT_RUN')

if __name__=='__main__':unittest.main()

class CoverageSemanticsTests(unittest.TestCase):
    def test_missing_world_maps_are_findings_even_if_all_tools_exit_zero(self):
        with tempfile.TemporaryDirectory() as t:
            out=Path(t);(out/'world').mkdir();(out/'content').mkdir()
            rep=minimal_report()
            for scope in ['world','content']:
                (out/scope/'maps.json').write_text(json.dumps(rep))
            cov=mission.coverage_findings(out)
            self.assertEqual(cov['world']['paired_converted'],0)
            self.assertEqual(cov['world']['missing'],1)
            self.assertEqual(cov['world']['status'],'FINDINGS')

    def test_legacy_and_host_are_separate_evidence_dimensions(self):
        with tempfile.TemporaryDirectory() as t:
            out=Path(t);(out/'world').mkdir()
            rep=minimal_report()
            rep['maps'][0].update(inventory='INSTALLED',static_overall='FAIL',rdec_format='RDE2',host_render='PASS')
            rep['inventory_counts']={'INSTALLED':1,'PARTIAL':0,'MISSING':0}
            (out/'world/maps.json').write_text(json.dumps(rep))
            cov=mission.coverage_findings(out)
            self.assertEqual(cov['world']['static_failure_maps'],['prontera'])
            self.assertEqual(cov['world']['legacy_rde2_count'],1)
            self.assertEqual(cov['world']['host_8yaw_pass_count'],1)
            self.assertEqual(cov['world']['device_runtime'],'NOT_RUN')
