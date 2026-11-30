"""ATLAS-02 deterministic directed warp graph verifier."""
from collections import deque


def _build_graph(catalog):
    """Build directed graph from maps with status == 'content'."""
    if not isinstance(catalog, dict):
        raise ValueError("catalog must be a dict")
    maps = catalog.get('maps')
    if maps is None:
        maps = {}
    if not isinstance(maps, dict):
        raise ValueError("maps must be a dict")

    nodes = set()
    for name, meta in maps.items():
        if not isinstance(meta, dict):
            raise ValueError(f"map {name!r} metadata must be a dict")
        if meta.get('status') == 'content':
            nodes.add(name)

    edges = set()
    for name in nodes:
        warps = maps[name].get('warps_out', [])
        if not isinstance(warps, list):
            raise ValueError(f"map {name!r} warps_out must be a list")
        for warp in warps:
            if not isinstance(warp, (list, tuple)) or len(warp) < 3:
                raise ValueError(f"map {name!r} has malformed warp entry: {warp!r}")
            dest = warp[2]
            if dest in nodes:
                edges.add((name, dest))
    return nodes, edges


def _bfs_reachable(start, nodes, edges):
    """Return set of nodes forward reachable from start."""
    adj = {n: [] for n in nodes}
    for a, b in edges:
        adj[a].append(b)
    seen = {start}
    queue = deque([start])
    while queue:
        cur = queue.popleft()
        for nxt in adj[cur]:
            if nxt not in seen:
                seen.add(nxt)
                queue.append(nxt)
    return seen


def _kosaraju_scc(nodes, edges):
    """Iterative Kosaraju SCC; returns list of component node sets."""
    adj = {n: [] for n in nodes}
    radj = {n: [] for n in nodes}
    for a, b in edges:
        adj[a].append(b)
        radj[b].append(a)

    # First pass: finish order via iterative DFS on original graph.
    visited = set()
    finish = []
    for root in sorted(nodes):
        if root in visited:
            continue
        stack = [(root, iter(adj[root]))]
        visited.add(root)
        while stack:
            node, it = stack[-1]
            advanced = False
            for nxt in it:
                if nxt not in visited:
                    visited.add(nxt)
                    stack.append((nxt, iter(adj[nxt])))
                    advanced = True
                    break
            if not advanced:
                finish.append(node)
                stack.pop()

    # Second pass: assign components via iterative DFS on reversed graph.
    comp_of = {}
    components = []
    for root in reversed(finish):
        if root in comp_of:
            continue
        comp = set()
        stack = [root]
        comp_of[root] = len(components)
        while stack:
            node = stack.pop()
            comp.add(node)
            for nxt in radj[node]:
                if nxt not in comp_of:
                    comp_of[nxt] = len(components)
                    stack.append(nxt)
        components.append(comp)
    return components


def audit(catalog, start='prontera'):
    """Audit the warp graph and return deterministic metrics."""
    nodes, edges = _build_graph(catalog)
    if start not in nodes:
        raise ValueError(f"start {start!r} not in content maps")

    reachable = _bfs_reachable(start, nodes, edges)
    unreachable = sorted(nodes - reachable)
    components = _kosaraju_scc(nodes, edges)
    scc_sizes = sorted((len(c) for c in components), reverse=True)

    comp_of = {}
    for i, comp in enumerate(components):
        for n in comp:
            comp_of[n] = i
    cross = sum(1 for a, b in edges if comp_of[a] != comp_of[b])

    return {
        'nodes': len(nodes),
        'edges': len(edges),
        'reachable_count': len(reachable),
        'unreachable': unreachable,
        'scc_sizes': scc_sizes,
        'cross_component_edges': cross,
        'device_status': 'NOT_RUN',
    }
