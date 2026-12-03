import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import map_quality as qa

WARP = struct.Struct('<4H16s2H')


def write_map(root, name, cells, w, h):
    p = root/'maps'; p.mkdir(parents=True,exist_ok=True)
    (p/(name+'.rmap')).write_bytes(b'RMAP'+struct.pack('<HH',w,h)+bytes(cells))


def write_info(root, name, warps=(), spawns=0, trailing=b''):
    p=root/'maps';p.mkdir(parents=True,exist_ok=True)
    b=bytearray(b'RINF'+bytes(16)+struct.pack('<H',spawns)+bytes(spawns*20)+struct.pack('<H',len(warps)))
    for x,y,xs,ys,dest,dx,dy in warps:
        raw=dest.encode('ascii')[:16].ljust(16,b'\0')
        b+=WARP.pack(x,y,xs,ys,raw,dx,dy)
    b+=struct.pack('<H',0)
    b+=trailing
    (p/(name+'.rinfo')).write_bytes(b)


CAT = {'maps': {
    'prontera':{'status':'content','region':'prontera','warps_out':[[0,0,'izlude',0,0]],'spawns':[]},
    'izlude':{'status':'content','region':'izlude','warps_out':[[0,0,'prontera',0,0]],'spawns':[]},
    'yuno':{'status':'content','region':'juno','warps_out':[],'spawns':[]},
}}


class BinaryTests(unittest.TestCase):
    def test_rmap_rejects_bad_size_and_zero_dim(self):
        with tempfile.TemporaryDirectory() as t:
            p=Path(t)/'a.rmap'
            p.write_bytes(b'RMAP'+struct.pack('<HH',2,2)+bytes(3))
            with self.assertRaises(ValueError):qa.read_rmap(p)
            p.write_bytes(b'RMAP'+struct.pack('<HH',0,1))
            with self.assertRaises(ValueError):qa.read_rmap(p)

    def test_rinfo_rejects_trailing_record(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t);write_info(root,'a',trailing=b'x')
            with self.assertRaisesRegex(ValueError,'trailing'):qa.read_rinfo(root/'maps/a.rinfo')

    def test_rinfo_rejects_truncated_spawn(self):
        with tempfile.TemporaryDirectory() as t:
            p=Path(t)/'a.rinfo'
            p.write_bytes(b'RINF'+bytes(16)+struct.pack('<H',1))
            with self.assertRaises(ValueError):qa.read_rinfo(p)

    def test_label_areas_uses_eight_connectivity(self):
        labels,sizes=qa.label_areas(2,2,bytes([1,0,0,1]))
        self.assertEqual(len(sizes),1)
        self.assertEqual(sizes[0],2)
        self.assertEqual(labels[0],labels[3])


class ScopeTests(unittest.TestCase):
    def test_missing_and_partial_are_not_pass(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t);write_map(root,'prontera',[0],1,1)
            rep=qa.analyze(CAT,['prontera','izlude','yuno'],root)
            self.assertEqual(rep['inventory_counts'],{'INSTALLED':0,'PARTIAL':1,'MISSING':2})
            rows={r['map']:r for r in rep['maps']}
            self.assertEqual(rows['prontera']['static_overall'],'FAIL')
            self.assertEqual(rows['yuno']['host_render'],'NOT_RUN')
            self.assertEqual(rows['izlude']['device_runtime'],'NOT_RUN')

    def test_walkable_connected_bidirectional_warps(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            for m in ['prontera','izlude']:
                write_map(root,m,[0,0,0,0],2,2)
            write_info(root,'prontera',[(0,0,0,0,'izlude',0,0)])
            write_info(root,'izlude',[(0,0,0,0,'prontera',0,0)])
            rep=qa.analyze(CAT,['prontera','izlude'],root)
            self.assertEqual(rep['inventory_counts']['INSTALLED'],2)
            self.assertEqual(rep['warp_landing_fail'],0)
            self.assertEqual(rep['one_way_transitions'],0)
            self.assertEqual(rep['reachable_converted_from_prontera'],2)
            self.assertEqual([r['static_overall'] for r in rep['maps']],['PASS','PASS'])

    def test_one_way_warp_is_warning_not_fake_success(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            for m in ['prontera','izlude']:
                write_map(root,m,[0],1,1)
            write_info(root,'prontera',[(0,0,0,0,'izlude',0,0)])
            write_info(root,'izlude',[])
            rep=qa.analyze(CAT,['prontera','izlude'],root)
            rows={r['map']:r for r in rep['maps']}
            self.assertEqual(rows['prontera']['warp_return'],'WARN')
            self.assertGreater(rep['one_way_transitions'],0)

    def test_blocked_warp_landing_is_failure(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            write_map(root,'prontera',[0],1,1)
            write_map(root,'izlude',[1],1,1)
            write_info(root,'prontera',[(0,0,0,0,'izlude',0,0)])
            write_info(root,'izlude',[])
            rep=qa.analyze(CAT,['prontera','izlude'],root)
            self.assertEqual(rep['warp_landing_fail'],1)
            self.assertEqual(rep['maps'][0]['static_overall'],'FAIL')

    def test_unknown_scope_fails_closed(self):
        with self.assertRaisesRegex(ValueError,'unknown'): qa.analyze(CAT,['unknown'],None)

    def test_invalid_rinfo_fails_static(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            write_map(root,'prontera',[0],1,1)
            write_info(root,'prontera',trailing=b'BAD')
            rep=qa.analyze(CAT,['prontera'],root)
            self.assertEqual(rep['binary_fail'],1)

    def test_external_unconverted_warps_are_gaps(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            write_map(root,'prontera',[0],1,1)
            write_info(root,'prontera',[(0,0,0,0,'izlude',0,0)])
            rep=qa.analyze(CAT,['prontera','izlude'],root)
            self.assertEqual(rep['maps'][0]['warp_landing'],'PASS')
            self.assertGreater(rep['maps'][0]['warp_external_or_unconverted'],0)
            self.assertEqual(rep['maps'][0]['static_overall'],'WARN')

    def test_reports_never_claim_visual_device(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t)
            write_map(root,'prontera',[0],1,1);write_info(root,'prontera')
            rep=qa.analyze(CAT,['prontera'],root)
            self.assertEqual(rep['host_visual_device'],'NOT_RUN')
            self.assertIn('NOT_RUN',qa.markdown(rep))


if __name__=='__main__':unittest.main()

# New structural/version compatibility gate; test body generated from wholly synthetic bytes.
class DecorCompatibilityTests(unittest.TestCase):
    def make_rdec(self, version=b'RDE3', views=1, truncate=False, instance=False):
        base = version + struct.pack('<HH', 1, int(instance))
        typ = struct.pack('<7H', 16, 20, 8, 19, 0, 0, 0)
        if version == b'RDE4':
            base += struct.pack('<H', views)
        base += typ * views
        if instance:
            base += struct.pack('<HffHh', 0, 1.0, 2.0, 100, 0)
        return base[:-1] if truncate else base

    def test_legacy_rde2_is_rejected_with_actionable_reason(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t);write_map(root,'prontera',[0],1,1);write_info(root,'prontera')
            (root/'maps/prontera.rdec').write_bytes(b'RDE2'+bytes(40))
            row=qa.analyze(CAT,['prontera'],root)['maps'][0]
            self.assertEqual(row['rdec_format'],'RDE2')
            self.assertEqual(row['sidecars']['.rdec']['compatibility'],'LEGACY_UNSUPPORTED')
            self.assertEqual(row['static_overall'],'FAIL')
            self.assertTrue(any('reconvert' in x for x in row['problems']))

    def test_valid_rde3_rde4_views_1_8_16(self):
        with tempfile.TemporaryDirectory() as t:
            p=Path(t)/'test.rdec'
            for version, views in [(b'RDE3',1),(b'RDE4',1),(b'RDE4',8),(b'RDE4',16)]:
                p.write_bytes(self.make_rdec(version,views,instance=True))
                d=qa.inspect_rdec(p,10,10)
                self.assertEqual(d['status'],'PASS', d)
                self.assertEqual(d['directional_views'],[views])

    def test_truncated_rde4_fails_structural_gate(self):
        with tempfile.TemporaryDirectory() as t:
            p=Path(t)/'test.rdec'
            p.write_bytes(self.make_rdec(b'RDE4',views=16,truncate=True))
            self.assertEqual(qa.inspect_rdec(p,10,10)['status'],'FAIL')

    def test_invalid_rde4_views_do_not_pass(self):
        with tempfile.TemporaryDirectory() as t:
            p=Path(t)/'test.rdec'
            p.write_bytes(self.make_rdec(b'RDE4',views=4))
            self.assertEqual(qa.inspect_rdec(p,10,10)['status'],'FAIL')

    def test_bad_rde3_instance_does_not_pass(self):
        with tempfile.TemporaryDirectory() as t:
            p=Path(t)/'test.rdec'
            p.write_bytes(b'RDE3'+struct.pack('<HH',1,1)+struct.pack('<7H',16,20,8,19,0,0,0)+
                          struct.pack('<HffHh',0,200.0,0.0,100,0))
            self.assertEqual(qa.inspect_rdec(p,10,10)['status'],'FAIL')

    def test_missing_optional_decor_does_not_invent_static_failure(self):
        with tempfile.TemporaryDirectory() as t:
            root=Path(t);write_map(root,'prontera',[0],1,1);write_info(root,'prontera')
            row=qa.analyze(CAT,['prontera'],root)['maps'][0]
            self.assertEqual(row['static_overall'],'PASS')
            self.assertEqual(row['visual_asset_gap'],'OPTIONAL_DECOR_NOT_STAGED')
