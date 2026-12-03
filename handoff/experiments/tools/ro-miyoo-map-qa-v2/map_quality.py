#!/usr/bin/env python3
"""Independent, read-only RO-Miyoo map availability and walkability evidence.

No GRF contents, converted asset bytes, save data or screenshots enter the reports.
The static catalog topology does not establish runtime/device/visual PASS.
"""
from __future__ import annotations

import argparse
from array import array
from collections import Counter, defaultdict, deque
import json
import math
import os
from pathlib import Path
import struct
import zlib
import sys
import time

WALKABLE = {0, 2}
RINF_WARP = struct.Struct('<4H16s2H')
PNG_MAGIC = b'\x89PNG\r\n\x1a\n'
MAX_MAP_CELLS = 2_000_000
MAX_FILE_BYTES = 64 * 1024 * 1024
# These assets are optional for a static walkability/warp audit, but useful as QA indicators.
SIDECARS = {'.rgnd': b'RGND', '_ground.png': PNG_MAGIC}


def read_rmap(path: Path) -> tuple[int, int, bytes]:
    n = path.stat().st_size
    if n < 8 or n > MAX_FILE_BYTES:
        raise ValueError(f'RMAP unreasonable size ({n} bytes)')
    with path.open('rb') as f:
        b = f.read(MAX_FILE_BYTES + 1)
    if len(b) != n or b[:4] != b'RMAP':
        raise ValueError('bad or unstable RMAP magic/length')
    w, h = struct.unpack_from('<HH', b, 4)
    if w == 0 or h == 0 or w * h > MAX_MAP_CELLS or n != 8 + w * h:
        raise ValueError(f'bad RMAP dimension or payload: {w}x{h} vs {n} bytes')
    return w, h, bytes(c & 3 in WALKABLE for c in b[8:])


def read_rinfo(path: Path) -> dict:
    n = path.stat().st_size
    if n < 24 or n > MAX_FILE_BYTES:
        raise ValueError(f'RINF unreasonable size ({n} bytes)')
    with path.open('rb') as f:
        b = f.read(MAX_FILE_BYTES + 1)
    if len(b) != n or b[:4] != b'RINF':
        raise ValueError('bad or unstable RINF magic/length')
    o = 20
    def count() -> int:
        nonlocal o
        if o + 2 > n:
            raise ValueError('truncated RINF count')
        val = struct.unpack_from('<H', b, o)[0]
        o += 2
        return val
    spawns = count()
    if o + spawns * 20 > n:
        raise ValueError('truncated RINF spawns')
    o += spawns * 20
    num_warps = count()
    if o + num_warps * RINF_WARP.size > n:
        raise ValueError('truncated RINF warps')
    warps = []
    for _ in range(num_warps):
        x, y, xs, ys, raw_dest, dx, dy = RINF_WARP.unpack_from(b, o)
        o += RINF_WARP.size
        dest = raw_dest.split(b'\x00', 1)[0].decode('ascii', 'replace').lower()
        warps.append({'x': x, 'y': y, 'xs': xs, 'ys': ys, 'dest': dest, 'dx': dx, 'dy': dy})
    num_npcs = count()
    shops = 0
    for _ in range(num_npcs):
        if o + 54 > n:
            raise ValueError('truncated RINF npc')
        nitems = b[o + 53]
        if o + 54 + nitems * 2 > n:
            raise ValueError('truncated RINF shop items')
        shops += int(nitems > 0)
        o += 54 + nitems * 2
    if o != n:
        raise ValueError(f'RINF {n-o} trailing bytes')
    return {'spawns': spawns, 'shops': shops, 'npcs': num_npcs, 'warps': warps}


def label_areas(w: int, h: int, walk: bytes) -> tuple[array, list[int]]:
    """Independent 8-connected flood fill, not a call to region_gate.py."""
    labels = array('i', [-1]) * (w * h)
    sizes: list[int] = []
    for seed, accessible in enumerate(walk):
        if not accessible or labels[seed] != -1:
            continue
        area = len(sizes)
        labels[seed] = area
        queue = deque([seed])
        length = 0
        while queue:
            idx = queue.popleft()
            length += 1
            x, y = idx % w, idx // w
            for yy in range(max(0, y - 1), min(h, y + 2)):
                for xx in range(max(0, x - 1), min(w, x + 2)):
                    j = yy * w + xx
                    if walk[j] and labels[j] == -1:
                        labels[j] = area
                        queue.append(j)
        sizes.append(length)
    return labels, sizes


def source_areas(m: dict, wp: dict) -> set[int]:
    w, h, a = m['width'], m['height'], m['_areas']
    x, y, xs, ys = wp['x'], wp['y'], wp['xs'], wp['ys']
    x0, x1 = max(0, x-xs), min(w, x+xs+1)
    y0, y1 = max(0, y-ys), min(h, y+ys+1)
    if x0 >= x1 or y0 >= y1:
        return set()
    if (x1-x0)*(y1-y0) > 100_000:
        raise ValueError('warp rectangle too large for bounded source check')
    return {a[yy*w+xx] for yy in range(y0,y1) for xx in range(x0,x1)} - {-1}


def dest_area(m: dict, x: int, y: int) -> int:
    if x >= m['width'] or y >= m['height']:
        return -1
    return m['_areas'][y*m['width']+x]


def inspect_rdec(path: Path, map_width: int, map_height: int) -> dict:
    """Independent, size-bounded RDE3/RDE4 parser mirroring engine/assets.c.

    This is *not* a rendering test: structure PASS only confirms metadata shape.
    RDE2 is intentionally never accepted or converted by changing its magic.
    """
    if not path.is_file():
        return {'status': 'MISSING', 'format': None, 'bytes': None,
                'reason': 'optional decor metadata absent; visual quality not established'}
    n = path.stat().st_size
    if n < 8 or n > 32*1024*1024:
        return {'status': 'FAIL', 'format': 'UNKNOWN', 'bytes': n,
                'reason': 'RDEC size out of bounds'}
    with path.open('rb') as stream:
        b = stream.read(32*1024*1024 + 1)
    magic = b[:4]
    label = magic.decode('ascii', 'backslashreplace')
    rep = {'status': 'FAIL', 'format': label, 'bytes': n}
    if len(b) != n:
        rep['reason'] = 'RDEC changed during read'
        return rep
    if magic == b'RDE2':
        rep.update(compatibility='LEGACY_UNSUPPORTED',
                   reason='legacy RDE2 rejected by current engine; reconvert source assets to RDE4')
        return rep
    if magic not in (b'RDE3', b'RDE4'):
        rep['reason'] = 'unsupported RDEC magic'
        return rep
    types, instances = struct.unpack_from('<HH', b, 4)
    if not (1 <= types <= 1024 and 0 <= instances <= 4096):
        rep['reason'] = 'RDEC type/instance counts exceed converter/engine budget'
        return rep
    o = 8
    layouts = []
    try:
        for _ in range(types):
            views = 1
            if magic == b'RDE4':
                if o + 2 > n:
                    raise ValueError('truncated RDE4 views field')
                views, = struct.unpack_from('<H', b, o)
                o += 2
                if views not in (1, 8, 16):
                    raise ValueError('invalid RDE4 views count')
            flags0 = None
            for _view in range(views):
                if o + 14 > n:
                    raise ValueError('truncated RDEC type/view record')
                w, h, ax, ay, flags, fw, fd = struct.unpack_from('<7H', b, o)
                o += 14
                if w == 0 or h == 0 or w > 2048 or h > 2048 or ax > w or ay > h:
                    raise ValueError('invalid dimensions/anchor in decor view')
                if flags & ~3:
                    raise ValueError('invalid RDEC type flags')
                if flags & 1 and (fw == 0 or fd == 0 or fw > 2000 or fd > 2000):
                    raise ValueError('invalid flat-decor footprint')
                if magic == b'RDE4' and (w > 1024 or h > 1024 or (views > 1 and flags & 1)):
                    raise ValueError('RDE4 directional view violates engine bounds')
                if flags0 is not None and flags0 != flags:
                    raise ValueError('RDE4 view flags mismatch')
                flags0 = flags
            layouts.append(views)
        if n - o != instances * 14:
            raise ValueError('RDEC truncated/extra instance records')
        for _ in range(instances):
            typ, x, y, scale, lift = struct.unpack_from('<HffHh', b, o)
            o += 14
            if (typ >= types or not math.isfinite(x) or not math.isfinite(y) or
                x < 0 or y < 0 or x > map_width or y > map_height or
                scale == 0 or scale > 1000 or not -2000 <= lift <= 2000):
                raise ValueError('RDEC instance exceeds map or engine limits')
    except (ValueError, struct.error) as error:
        rep['reason'] = str(error)
        return rep
    rep.update(status='PASS', compatibility='ENGINE_FORMAT_SUPPORTED',
               types=types, instances=instances, directional_views=sorted(set(layouts)),
               reason='RDEC metadata shape valid; decor textures/visual still unverified')
    return rep


def size_and_magic(path: Path, magic: bytes | tuple[bytes,...]) -> tuple[str, int | None]:
    if not path.is_file():
        return 'MISSING', None
    n = path.stat().st_size
    with path.open('rb') as f:
        first = f.read(8)
    allowed = (magic,) if isinstance(magic, bytes) else magic
    return ('PASS' if any(first.startswith(s) for s in allowed) else 'FAIL'), n


def verify_png_sample(path: Path) -> tuple[str, str]:
    """Verify PNG signature, IHDR length/CRC/dimensions; optional full Pillow decode."""
    with path.open('rb') as f:
        h=f.read(33)
    if len(h)<33 or h[:8]!=PNG_MAGIC or struct.unpack_from('>I',h,8)[0]!=13 or h[12:16]!=b'IHDR':
        return 'FAIL', 'invalid PNG header'
    width,height=struct.unpack_from('>II',h,16)
    expected=struct.unpack_from('>I',h,29)[0]
    actual=zlib.crc32(h[12:29]) & 0xFFFFFFFF
    if width==0 or height==0 or width*height>20_000_000 or expected!=actual:
        return 'FAIL','bad PNG IHDR dimensions/CRC'
    try:
        from PIL import Image
    except ImportError:
        return 'NOT_RUN','PNG header PASS; Pillow full decode not installed'
    try:
        with Image.open(path) as im:
            if im.size!=(width,height):
                return 'FAIL','PNG decoder dimensions disagree'
            im.load()
    except (OSError,ValueError,MemoryError) as err:
        return 'FAIL','PNG decode failed: '+str(err)[:80]
    return 'PASS','PNG decoded'


def decor_stats(folder: Path, max_files=20000) -> dict:
    if not folder.is_dir():
        return {'files': 0, 'bytes': 0, 'status': 'MISSING'}
    n = 0
    total = 0
    sample: list[Path] = []
    # No image bytes are copied into reports.
    with os.scandir(folder) as scan:
        for entry in scan:
            if not entry.name.lower().endswith('.png') or not entry.is_file(follow_symlinks=False):
                continue
            n += 1
            if n > max_files:
                return {'files': n-1, 'bytes': total, 'status': 'NOT_RUN', 'reason': 'asset-count safety cap reached'}
            total += entry.stat(follow_symlinks=False).st_size
            if len(sample)<4:
                sample.append(Path(entry.path))
    results=[verify_png_sample(p) for p in sample]
    return {'files': n, 'bytes': total, 'status': 'PASS',
            'png_samples':len(results),
            'png_sample_decode':('FAIL' if any(status=='FAIL' for status,_ in results) else
                                 'NOT_RUN' if any(status=='NOT_RUN' for status,_ in results) else
                                 'PASS' if results else 'NOT_RUN'),
            'png_sample_diagnostics':[why for status,why in results if status=='FAIL'][:4]}


def scc(nodes: set[tuple[str,int]], adj: dict) -> dict[tuple[str,int], int]:
    """Iterative Kosaraju; usable for hundreds of area nodes without recursion limits."""
    rev: dict = defaultdict(set)
    for u in nodes:
        for v in adj.get(u, ()):
            rev[v].add(u)
    done = set()
    order = []
    for root in sorted(nodes):
        if root in done:
            continue
        done.add(root)
        stack = [(root, iter(adj.get(root, ())))]
        while stack:
            u, it = stack[-1]
            v = next(it, None)
            if v is None:
                order.append(u)
                stack.pop()
            elif v not in done:
                done.add(v)
                stack.append((v, iter(adj.get(v, ()))))
    comp = {}
    for root in reversed(order):
        if root in comp:
            continue
        # Component identifiers are only used for equality, not as ranked values.
        ix = len(comp) + 1
        queue = [root]
        comp[root] = ix
        while queue:
            for v in rev.get(queue.pop(), ()):
                if v not in comp:
                    comp[v] = ix
                    queue.append(v)
    return comp


def analyze(catalog: dict, scope: list[str], conv: Path | None, budget_files=20000) -> dict:
    start = time.monotonic()
    entries = catalog.get('maps', {})
    if not isinstance(entries, dict):
        raise ValueError('catalog.maps must be a dict')
    scope = list(dict.fromkeys(scope))
    unknown = [m for m in scope if m not in entries]
    if unknown:
        raise ValueError('scope contains unknown catalogue maps: '+ ','.join(unknown[:10]))
    results = []
    parsed = {}
    for name in scope:
        meta = entries[name]
        maps_dir = conv / 'maps' if conv else None
        base = maps_dir / name if maps_dir else None
        rmap = maps_dir / (name+'.rmap') if maps_dir else None
        rinfo = maps_dir / (name+'.rinfo') if maps_dir else None
        have_map = bool(rmap and rmap.is_file())
        have_info = bool(rinfo and rinfo.is_file())
        inventory = 'INSTALLED' if have_map and have_info else ('PARTIAL' if have_map or have_info else 'MISSING')
        row = {'map': name, 'region': meta.get('region'), 'inventory': inventory,
               'catalog_warps': len(meta.get('warps_out', [])), 'catalog_spawns': len(meta.get('spawns', [])),
               'binary_integrity': 'NOT_RUN', 'walkability': 'NOT_RUN', 'warp_landing': 'NOT_RUN',
               'warp_return': 'NOT_RUN', 'host_render': 'NOT_RUN', 'visual_quality': 'NOT_RUN',
               'device_runtime': 'NOT_RUN', 'problems': [], 'warnings': []}
        if inventory == 'PARTIAL':
            row['problems'].append('missing .rmap or .rinfo counterpart')
        if inventory == 'INSTALLED':
            try:
                w, h, walk = read_rmap(rmap)
                info = read_rinfo(rinfo)
                labels, sizes = label_areas(w,h,walk)
                row.update({'width': w, 'height': h, 'walkable_cells': sum(sizes),
                            'walkable_ratio': round(sum(sizes)/(w*h), 4),
                            'walkable_areas': len(sizes), 'largest_area_cells': max(sizes, default=0),
                            'rmap_bytes': rmap.stat().st_size, 'rinfo_bytes': rinfo.stat().st_size,
                            'converted_warps': len(info['warps']), 'converted_spawns': info['spawns'],
                            'converted_shops': info['shops']})
                row['binary_integrity'] = 'PASS'
                row['walkability'] = 'PASS' if sizes else 'FAIL'
                if not sizes:
                    row['problems'].append('no walkable cells')
                elif len(sizes)>1:
                    row['warnings'].append(f'{len(sizes)} disconnected walkable areas (may be intentional rooms)')
                if info['spawns'] != len(meta.get('spawns', [])):
                    row['warnings'].append('spawn-line count differs from catalogue')
                # RDEC is versioned and must parse exactly like the current engine.
                # Never turn an RDE2 label into a PASS by merely allowing its magic.
                sidecars = {}
                for ext, magic in SIDECARS.items():
                    st, bytesize = size_and_magic(maps_dir / (name+ext), magic)
                    sidecars[ext] = {'status': st, 'bytes': bytesize}
                    if st == 'FAIL':
                        row['problems'].append(f'{ext} bad header')
                rdec = inspect_rdec(maps_dir / (name+'.rdec'), w, h)
                sidecars['.rdec'] = rdec
                row['rdec_format'] = rdec['format']
                row['decor_engine_compatible'] = rdec['status'] == 'PASS'
                if rdec['status'] == 'FAIL':
                    row['problems'].append('.rdec ' + rdec['reason'])
                elif rdec['status'] == 'MISSING':
                    row['visual_asset_gap'] = 'OPTIONAL_DECOR_NOT_STAGED'
                row['sidecars'] = sidecars
                parsed[name] = dict(width=w, height=h, _areas=labels, area_count=len(sizes), area_sizes=sizes, warps=info['warps'], row=row)
            except (OSError,ValueError,struct.error,UnicodeError) as err:
                row['binary_integrity'] = 'FAIL'
                row['problems'].append('binary parse error: '+str(err)[:160])
        if conv:
            try:
                row['decor'] = decor_stats(conv/'decor'/name, budget_files)
                if row['decor'].get('png_sample_decode')=='FAIL':
                    row['problems'].append('decor PNG sample failed independent decode')
            except OSError as err:
                row['decor'] = {'files':0,'bytes':0,'status':'FAIL','reason':str(err)[:120]}
                row['warnings'].append('unable to read decor metadata')
        results.append(row)
    adj: dict[tuple[str,int],set[tuple[str,int]]] = defaultdict(set)
    nodes: set[tuple[str,int]] = set()
    edges: list[tuple[tuple[str,int],tuple[str,int],str]] = []
    for m, info in parsed.items():
        nodes.update((m, k) for k in range(info['area_count']))
        row = info['row']
        invalid = 0
        gaps = 0
        checked = 0
        for wp in info['warps']:
            try:
                src_areas = source_areas(info, wp)
            except ValueError:
                invalid += 1
                row['problems'].append('warp source rectangle exceeds safety cap')
                continue
            if not src_areas:
                invalid += 1
                row['problems'].append('warp with no walkable source: '+wp['dest'][:30])
                continue
            d = wp['dest']
            if d not in entries:
                invalid += 1
                row['problems'].append('warp references unknown catalogue map: '+d[:35])
                continue
            if d not in parsed:
                gaps += 1
                continue
            dst_area = dest_area(parsed[d], wp['dx'], wp['dy'])
            if dst_area < 0:
                invalid += 1
                row['problems'].append('blocked/out-of-bounds warp destination: '+d[:35])
                continue
            checked += 1
            for area in src_areas:
                u, v = (m, area), (d, dst_area)
                adj[u].add(v)
                edges.append((u,v,m))
        row['warp_landing'] = 'FAIL' if invalid else 'PASS'
        row['warp_internal_checked'] = checked
        row['warp_external_or_unconverted'] = gaps
        if gaps:
            row['warnings'].append(f'{gaps} warp destinations not installed in analyzed scope')
    labels = scc(nodes, adj)
    one_way = Counter()
    for u,v,owner in edges:
        if labels[u] != labels[v]:
            one_way[owner] += 1
    for m, info in parsed.items():
        row = info['row']
        row['one_way_area_edges'] = one_way[m]
        row['warp_return'] = 'WARN' if one_way[m] else 'PASS'
        if one_way[m]:
            row['warnings'].append(f'{one_way[m]} walk-area warp transitions have no return path inside installed set')
    reached = set()
    origin = parsed.get('prontera')
    if origin and origin['area_count']:
        k = max(range(origin['area_count']), key=lambda area: origin['area_sizes'][area])
        q = deque([('prontera',k)])
        reached.add(('prontera',k))
        while q:
            for nxt in adj.get(q.popleft(), ()):
                if nxt not in reached:
                    reached.add(nxt)
                    q.append(nxt)
    reached_maps = {m for m,_ in reached}
    for row in results:
        if row['map'] in parsed:
            row['reachable_from_prontera_installed'] = ('PASS' if row['map'] in reached_maps else 'WARN') if origin else 'NOT_RUN'
            if origin and row['map'] not in reached_maps:
                row['warnings'].append('not reached through currently installed .rmap/.rinfo world')
        row['static_overall'] = ('FAIL' if row['problems'] else
                                 'WARN' if row['warnings'] or row['inventory'] != 'INSTALLED' else 'PASS')
    counts = dict(Counter(r['inventory'] for r in results))
    return {'schema':1,'scope':'static map quality; no device/visual evidence','scope_count':len(scope),
            'catalog_total_maps':len(entries),'catalog_content_maps':sum(x.get('status')=='content' for x in entries.values()),
            'source_converted_directory':str(conv) if conv else None,
            'inventory_counts':{k:counts.get(k,0) for k in ('INSTALLED','PARTIAL','MISSING')},
            'binary_fail':sum(r['binary_integrity']=='FAIL' for r in results),
            'unsupported_legacy_rdec':sum(r.get('rdec_format')=='RDE2' for r in results),
            'static_quality_fail':sum(r['static_overall']=='FAIL' for r in results),
            'static_quality_warn':sum(r['static_overall']=='WARN' for r in results),
            'warp_landing_fail':sum(r['warp_landing']=='FAIL' for r in results),
            'one_way_transitions':sum(one_way.values()),
            'reachable_converted_from_prontera':len(reached_maps) if origin else None,
            'duration_seconds':round(time.monotonic()-start,2),
            'host_visual_device':'NOT_RUN','maps':results}


def markdown(rep: dict) -> str:
    counts = rep['inventory_counts']
    s=['# RO-Miyoo map QA — static evidence','',
       f"Scope: **{rep['scope_count']}** catalogue maps; converted map pairs: **{counts['INSTALLED']}**; partial: **{counts['PARTIAL']}**; missing: **{counts['MISSING']}**.",
       f"Catalogue content maps (different denominator): **{rep['catalog_content_maps']}**.",
       f"Binary parser failures: **{rep['binary_fail']}**; invalid warp landings: **{rep['warp_landing_fail']}**; area-level non-returning transitions: **{rep['one_way_transitions']}**.",
       f"Legacy RDE2 incompatible: **{rep.get('unsupported_legacy_rdec', 0)}**; static quality FAIL: **{rep.get('static_quality_fail', 0)}**; WARN (including missing): **{rep.get('static_quality_warn', 0)}**.",
       '', '**Important:** This is a static audit. The Host 8 yaw column is updated separately only after profiler evidence. Screenshots, visual quality and physical Miyoo tests remain **NOT_RUN**. A missing converted file is not a failed warp in an installed map.',
       '', '| Map | Inventory | RDEC | Binary | Walk | Warp landing | Return | Host 8 yaw | Static | Issues |',
       '|---|---|---|---|---|---|---|---|---|']
    for r in rep['maps']:
        detail = '; '.join((r['problems']+r['warnings'])[:2])
        detail = detail.replace('|','/').replace('\n',' ')[:115]
        s.append(f"| {r['map']} | {r['inventory']} | {r.get('rdec_format') or 'NOT_RUN'} | {r['binary_integrity']} | {r['walkability']} | {r['warp_landing']} | {r['warp_return']} | {r['host_render']} | {r['static_overall']} | {detail} |")
    s += ['', '## Next evidence gates', '',
          '1. Run existing mapcheck and converted world graph on actual available maps.',
          '2. Stage assets and build current host binary before running tools/perf_snapshot.sh for each map × 8 yaws.',
          '3. Capture/inspect render frames and test transitions with input; only actual frames support visual assessment.',
          '4. Run 20-warp soak and RAM/FPS on a physical Miyoo before device PASS.',
          '5. Convert currently missing world maps region-by-region from locally owned client data; do not claim installed coverage from catalogue SCC alone.', '']
    return '\n'.join(s)


def main(argv=None):
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--repo',type=Path,required=True)
    p.add_argument('--conv',type=Path)
    p.add_argument('--out',type=Path,required=True)
    p.add_argument('--scope',choices=['world','content'],default='world')
    a=p.parse_args(argv)
    cat=json.loads((a.repo/'catalog/world.json').read_text(encoding='utf-8'))
    if a.scope=='world':
        sys.path.insert(0,str(a.repo/'tools'))
        from ro_regions import resolve_region,verify_profile
        names=list(resolve_region('world',cat))
        profile=verify_profile(cat,'world')
    else:
        names=sorted(k for k,v in cat['maps'].items() if v.get('status')=='content')
        profile=None
    rep=analyze(cat,names,a.conv)
    rep['catalog_profile_verification'] = profile
    rep['source_main_sha'] = os.environ.get('QA_MAIN_SHA','UNKNOWN')
    a.out.mkdir(parents=True,exist_ok=True)
    (a.out/'maps.json').write_text(json.dumps(rep,indent=2,ensure_ascii=False)+'\n')
    (a.out/'MAPS.md').write_text(markdown(rep))
    print('QA_SCOPE='+a.scope)
    print('QA_MAPS='+str(len(names)))
    print('QA_INSTALLED='+str(rep['inventory_counts']['INSTALLED']))
    print('QA_PARTIAL='+str(rep['inventory_counts']['PARTIAL']))
    print('QA_MISSING='+str(rep['inventory_counts']['MISSING']))
    print('QA_BINARY_FAILURES='+str(rep['binary_fail']))
    print('QA_WARP_LANDING_FAILURES='+str(rep['warp_landing_fail']))
    print('QA_REPORT='+str(a.out/'MAPS.md'))
    return 0

if __name__=='__main__':
    raise SystemExit(main())
