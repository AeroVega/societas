# How the ordinary animals are sculpted and finished (wildlife.py says which, and what they look like):
#   Flesh     a solid whose tubes may have squarish sections and whose great masses are worked out coarsely
#   finish    a solid's skin thinned to a level of detail, lit by the shape it was thinned from
#   creased   normals split where a hard part folds: hooves, claws, bills, horn, the rims of ears
#   locks     tapered tufts of hair rooted in the skin, which break the outline of manes, ruffs and skirts
#   hoof, claw, ear, plume   parts that are shells of their own
# Metres, Z up, facing +Y.
import math

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

import early_animals as ea
import early_life as el

st = el.step


def v3(*a):
    return np.array(a, float)


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


# --- The solid -----------------------------------------------------------------------------------------

class Flesh(ea.Solid):
    """A solid with one more measure to a tube: `power` 2 is an oval section, 3 and up a squarer one with flat
    sides. A tube much thicker than the grid is worked out on every second point of it.

    `focus` (a low corner, a high corner, a step) is a box where the grid is closer, such as about a head. It narrows
    toward the box little by little along each axis, so there is no seam where one spacing gives way to the other."""

    def __init__(self, low, high, step, focus=None):
        super().__init__(low, high, step)
        self.ax = [self.low[i] + np.arange(self.n[i]) * step for i in range(3)]
        if focus is None:
            return
        for i in range(3):
            a, b, end = focus[0][i], focus[1][i], self.ax[i][-1]
            at = [float(self.low[i])]
            while at[-1] < end:
                off = max(a - at[-1], at[-1] - b, 0)
                h = min(step, focus[2] + 0.10 * off)
                if at[-1] < a:
                    h = min(h, max(a - at[-1], focus[2]))
                at.append(at[-1] + h)
            self.ax[i] = np.array(at)
        self.n = np.array([len(a) for a in self.ax])
        self.d = np.full(self.n, 0.2, np.float32)

    def _box(self, low, high):
        a = [max(int(np.searchsorted(self.ax[i], low[i])) - 1, 0) for i in range(3)]
        b = [min(int(np.searchsorted(self.ax[i], high[i])) + 1, self.n[i]) for i in range(3)]
        g = np.meshgrid(*(self.ax[i][a[i]:b[i]] for i in range(3)), indexing='ij', sparse=True)
        return tuple(slice(a[i], b[i]) for i in range(3)), [x.astype(np.float32) for x in g]

    def floor(self, z=0.0):
        self.work()
        self.d = np.maximum(self.d, (z - self.ax[2]).astype(np.float32)[None, None, :])
        return self

    def edge(self, start, way, reach):
        """How far from `start` the solid's skin lies, looking back along `way` from `reach` ahead of it."""
        self.work()
        t = np.linspace(reach, 0, 400)
        p = np.asarray(start) + t[:, None] * np.asarray(way)
        i = [np.clip(np.searchsorted(self.ax[k], p[:, k]), 0, self.n[k] - 1) for k in range(3)]
        within = np.nonzero(self.d[i[0], i[1], i[2]] < 0)[0]
        return float(t[within[0]]) if len(within) else 0.0

    def grow(self, by):
        """The whole of it, so many times the size."""
        self.step, self.low, self.d, self.ax = self.step * by, self.low * by, self.d * by, [a * by for a in self.ax]

    def mesh(self, name):
        import openvdb
        # The middle plane is the grid's first layer: the mirror shares it. Points come in counts of the grid.
        whole = np.concatenate([self.d[:0:-1], self.d], axis=0)
        g = openvdb.FloatGrid(0.2)
        g.copyFromArray(whole.astype(np.float32))
        pts, quads = g.convertToQuads(0.0)
        ax = [np.concatenate([-self.ax[0][:0:-1], self.ax[0]]), self.ax[1], self.ax[2]]
        pts = np.stack([np.interp(pts[:, i], np.arange(len(ax[i])), ax[i]) for i in range(3)], 1)
        me = bpy.data.meshes.new(name)
        t = pts[quads[:, :3]] - pts.mean(0)
        if np.einsum('ij,ij->i', t[:, 0], np.cross(t[:, 1], t[:, 2])).sum() < 0:          # facing outward
            quads = quads[:, ::-1]
        me.from_pydata(pts.tolist(), [], quads.tolist())
        me.update()
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        el.smooth(ob)
        return ob

    def _tube(self, rows, k=0.02, n=28, cut=False, power=2.0):
        r = ea.spline(rows, n)
        r[:, 3:] = np.maximum(r[:, 3:], np.asarray(rows, float)[:, 3:].min() * 0.6)
        big = r[:, 3:].max() + max(k * 1.5, 3 * self.step)
        coarse = 2 if np.median(r[:, 3:].min(axis=1)) > 9 * self.step else 1
        at, (X, Y, Z) = self._box(r[:, :3].min(0) - big, r[:, :3].max(0) + big)
        full = np.broadcast_shapes(X.shape, Y.shape, Z.shape)
        if coarse == 2:
            X, Y, Z = X[thinned(full[0])], Y[:, thinned(full[1])], Z[:, :, thinned(full[2])]
        best = np.full(np.broadcast_shapes(X.shape, Y.shape, Z.shape), 1e9, np.float32)
        out = best.copy()
        for a, b in zip(r[:-1], r[1:]):
            e = b[:3] - a[:3]
            ll = max(float(e @ e), 1e-12)
            t = np.clip(((X - a[0]) * e[0] + (Y - a[1]) * e[1] + (Z - a[2]) * e[2]) / ll, 0, 1)
            dx, dy, dz = X - (a[0] + e[0] * t), Y - (a[1] + e[1] * t), Z - (a[2] + e[2] * t)
            far = dx * dx + dy * dy + dz * dz
            ln = math.hypot(e[1], e[2]) or 1.0
            v = -dy * (e[2] / ln) + dz * (e[1] / ln)
            along = dy * (e[1] / ln) + dz * (e[2] / ln)
            w = a[3] + (b[3] - a[3]) * t
            h = np.where(v > 0, a[4] + (b[4] - a[4]) * t, a[5] + (b[5] - a[5]) * t)
            d = shell_of((dx, v, along), (w, h, np.minimum(w, h)), power)
            out = np.where(far < best, d, out)
            best = np.minimum(best, far)
        if coarse == 2:
            for axis in range(3):
                out = doubled(out, self.ax[axis][at[axis]], axis)
        return at, out.astype(np.float32), k, cut

    def limb(self, rows, k=0.02, n=20, **o):
        """A tube given as (point, half width, in front, behind), running down a leg."""
        return self.tube([(*p, w, f, b) for p, w, f, b in rows], k, n, **o)

    def both(self, c, r, k=0.03, turn=(0, 0, 0), **o):
        """An egg off the middle plane; its mirror comes of itself."""
        return self.ball(tuple(c), tuple(r), k, turn, **o)


def thinned(n):
    return slice(0, n, 2)


def doubled(a, ax, axis):
    """Every second point of a grid axis `ax` filled in between its neighbours."""
    a = np.moveaxis(a, axis, 0)
    n = len(ax)
    share = lambda k: ((ax[1:2 * k:2] - ax[0:2 * k:2]) / (ax[2:2 * k + 1:2] - ax[0:2 * k:2])).astype(np.float32).reshape((k,) + (1,) * (a.ndim - 1))
    out = np.empty((n,) + a.shape[1:], np.float32)
    out[::2] = a
    m = n // 2
    if n % 2:
        out[1::2] = a[:-1] + (a[1:] - a[:-1]) * share(m)
    else:
        out[1:-1:2] = a[:-1] + (a[1:] - a[:-1]) * share(m - 1)
        out[-1] = 2 * a[-1] - out[-3] if m > 1 else a[-1]
    return np.moveaxis(out, 0, axis)


def shell_of(q, r, power):
    """How far a point lies outside a rounded box or oval, nearly."""
    if power == 2.0:
        k0 = np.sqrt(sum((x / s) ** 2 for x, s in zip(q, r)))
        k1 = np.sqrt(sum((x / (s * s)) ** 2 for x, s in zip(q, r)))
        return np.where(k0 > 1e-4, k0 * (k0 - 1) / np.maximum(k1, 1e-6), -np.minimum(np.minimum(r[0], r[1]), r[2]))
    f = [np.abs(x) / s for x, s in zip(q, r)]
    k0 = np.maximum(sum(x ** power for x in f), 1e-12) ** (1 / power)
    g = np.sqrt(sum((x ** (power - 1) / s) ** 2 for x, s in zip(f, r))) * k0 ** (1 - power)
    return np.where(k0 > 1e-3, (k0 - 1) / np.maximum(g, 1e-6), -np.minimum(np.minimum(r[0], r[1]), r[2]))


# --- The finish ------------------------------------------------------------------------------------------

def edges_of(ob):
    e = np.empty(len(ob.data.edges) * 2, np.int64)
    ob.data.edges.foreach_get("vertices", e)
    return e[::2], e[1::2]


def spread(v, a, c, rounds, much=1.0):
    """Each point's value drawn toward its neighbours'."""
    v = np.asarray(v, float)
    one = v.ndim == 1
    v = v[:, None] if one else v
    n = np.maximum(np.bincount(np.concatenate([a, c]), minlength=len(v)), 1)[:, None]
    for _ in range(rounds):
        near = np.stack([np.bincount(a, v[c, k], len(v)) + np.bincount(c, v[a, k], len(v)) for k in range(v.shape[1])], 1) / n
        v = v + (near - v) * much
    return v[:, 0] if one else v


class Dense:
    """What the thinned levels remember of the solid: which way its skin faced, and where it is hollow."""

    def __init__(self, whole, tall):
        a, c = edges_of(whole)
        p, _ = el.points(whole)
        smooth = spread(p, a, c, 2, 0.6)
        el.put(whole, smooth)
        p, n = el.points(whole)
        self.p, self.n = p, unit(spread(n, a, c, 1, 0.5))
        # Hollow (above 0) or proud (below), at the size of a fold and at the size of a muscle.
        # (Where the grid is closer the same rounds reach less far, by the square of its spacing.)
        near, wide = spread(p, a, c, 6), spread(p, a, c, 40)
        gap = np.linalg.norm(p[a] - p[c], axis=1)
        gap = spread((np.bincount(a, gap, len(p)) + np.bincount(c, gap, len(p))) / np.maximum(np.bincount(np.concatenate([a, c]), minlength=len(p)), 1), a, c, 4)
        more = np.minimum((np.percentile(gap, 90) / np.maximum(gap, 1e-9)) ** 2, 5.0)
        self.fold = np.einsum('ij,ij->i', near - p, self.n) / (0.0022 * tall) * more ** 0.75
        self.swell = np.einsum('ij,ij->i', wide - p, self.n) / (0.010 * tall) * more ** 0.75
        self.tree = KDTree(len(p))
        for i, q in enumerate(p):
            self.tree.insert(q, i)
        self.tree.balance()

    def at(self, p):
        i = np.array([self.tree.find(q)[1] for q in p])
        return self.n[i], self.fold[i], self.swell[i]


def sky_over(p, n, trees, reach, rays=72, floor=True):
    """The share of the hemisphere over each point that sees out, weighted by the cosine. The ground hides some."""
    dirs = el.unit(np.random.default_rng(5), rays)
    vd = [Vector(x) for x in dirs]
    dots = n @ dirs.T
    out = np.empty(len(p))
    for i in range(len(p)):
        o = Vector(p[i] + n[i] * reach * 0.02)
        hit = total = 0.0
        for j in np.nonzero(dots[i] > 0.03)[0]:
            w = dots[i, j]
            total += w
            if floor and dirs[j, 2] < 0 and p[i, 2] + dirs[j, 2] * reach < 0:
                hit += w * 0.45          # the ground throws some light back
                continue
            if all(t.ray_cast(o, vd[j], reach)[0] is None for t in trees):
                hit += w
        out[i] = hit / max(total, 1e-6)
    return out


def tree_of(p, f):
    return BVHTree.FromPolygons([tuple(v) for v in p], [tuple(int(i) for i in t) for t in f])


def creased(p, f, hard, n=None, sharp=32.0):
    """Splits a mesh's points where it folds more than `sharp` degrees and the part is hard (0 to 1 a point).
    Gives the points to draw from, the faces, and a normal for each; where nothing folds the normal is `n`."""
    fn = np.cross(p[f[:, 1]] - p[f[:, 0]], p[f[:, 2]] - p[f[:, 0]])
    face = unit(fn)
    mean = np.zeros_like(p)
    for k in range(3):
        np.add.at(mean, f[:, k], fn)
    mean = unit(mean)
    n = mean if n is None else n
    keep, new_f, new_n = list(range(len(p))), f.copy(), [x for x in n]
    fans = {}
    for i in np.nonzero(hard[f].max(axis=1) > 0.5)[0]:
        for k in range(3):
            if hard[f[i, k]] > 0.5:
                fans.setdefault(int(f[i, k]), []).append((int(i), k))
    least = math.cos(math.radians(sharp))
    for v, corners in fans.items():
        groups = []
        for i, k in corners:
            home = None
            for g in groups:
                if max(face[i] @ face[j] for j, _ in g) > least:
                    if home is None:
                        home = g
                        g.append((i, k))
                    else:
                        home += g
                        g.clear()
            groups = [g for g in groups if g]
            if home is None:
                groups.append([(i, k)])
        if len(groups) < 2:
            continue
        for m, g in enumerate(groups):
            own = unit(sum(fn[i] for i, _ in g))
            if m == 0:
                new_n[v] = own
                continue
            keep.append(v)
            new_n.append(own)
            for i, k in g:
                new_f[i, k] = len(keep) - 1
    return np.array(keep), new_f, np.array(new_n)


# --- Hair ----------------------------------------------------------------------------------------------------

def locks(p, n, f, rgb, spec, flow, tall, rng, lod):
    """Tufts rooted on the skin. spec: where (a share for each point p, n), count, long, wide (of its length),
    lift (how far it stands off, 0 to 1), hang (how far it falls), tone (tip over root), way (a direction of its own)."""
    count = int(spec["count"] * (1.0, 0.30, 0.0)[lod])
    if count < 1:
        return None
    share = np.clip(spec["where"](p, n), 0, 1)
    tri = p[f]
    area = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1) * share[f].mean(axis=1) ** 1.5
    if area.sum() <= 0:
        return None
    # Spread out: of many places drawn, those farthest from the ones taken.
    draw = rng.choice(len(f), count * 5, p=area / area.sum())
    bary = rng.dirichlet((1, 1, 1), count * 5)
    spots = np.einsum('ijk,ij->ik', p[f[draw]], bary)
    taken, far = [0], np.linalg.norm(spots - spots[0], axis=1)
    for _ in range(count - 1):
        i = int(far.argmax())
        taken.append(i)
        far = np.minimum(far, np.linalg.norm(spots - spots[i], axis=1))
    draw, bary, root = draw[taken], bary[taken], spots[taken]
    at = lambda v: np.einsum('ijk,ij->ik', v[f[draw]], bary)
    out, tone, much = unit(at(n)), at(rgb), np.einsum('ij,ij->i', share[f[draw]], bary)
    way = at(flow) if spec.get("way") is None else np.broadcast_to(np.asarray(spec["way"], float), root.shape).copy()
    way = way + rng.normal(size=way.shape) * 0.16
    way = unit(way - out * np.einsum('ij,ij->i', way, out)[:, None])
    long = spec["long"] * tall * rng.uniform(0.72, 1.22, count) * (0.45 + 0.55 * much) * (1.0, 1.35)[lod]
    wide = (long * spec.get("wide", 0.16) * (1.0, 1.6)[lod])[:, None]
    lift, hang = spec.get("lift", 0.3), spec.get("hang", 0.3)
    long = long[:, None]
    start = root - out * wide * 0.5 - way * long * 0.12
    mid = start + (way * (1 - 0.45 * lift) + out * lift) * long * 0.55
    tip = mid + (way * (1 - 0.6 * hang) + out * lift * 0.35 - v3(0, 0, hang)) * long * 0.55
    side = unit(np.cross(out, way))
    low = 0.004 * tall
    mid[:, 2], tip[:, 2] = np.maximum(mid[:, 2], low), np.maximum(tip[:, 2], low)
    v = np.stack([start - side * wide, start + out * wide * 0.8, start + side * wide, mid - side * wide * 0.72, mid + out * wide * 0.62, mid + side * wide * 0.72, tip], 1)
    shape = np.array([(0, 3, 4), (0, 4, 1), (1, 4, 5), (1, 5, 2), (3, 6, 4), (4, 6, 5)])
    faces = (np.arange(count)[:, None, None] * 7 + shape[None]).reshape(-1, 3)
    shade = rng.uniform(0.80, 1.12, (count, 1))
    end = np.clip(tone * spec.get("tone", 1.25), 0, 0.85)
    col = np.stack([tone * 0.86, tone * 0.92, tone * 0.86, tone * shade, tone * shade * 1.04, tone * shade, end * shade], 1).reshape(-1, 3)
    # Lit as the hide they grow from is, and a little by their own faces.
    own = np.stack([-side * 0.35, out * 0.2, side * 0.35, -side * 0.35, out * 0.3, side * 0.35, way * 0.1], 1)
    nor = unit(out[:, None, :] + own)
    return v.reshape(-1, 3), nor.reshape(-1, 3), faces, col, np.repeat(root, 7, axis=0), np.repeat(way, 7, axis=0)


# --- Parts of their own ------------------------------------------------------------------------------------------

def loft(rings, close=(True, True)):
    """A skin over rings of as many points each, going round to the left of the way they follow."""
    rings = [np.asarray(r, float) for r in rings]
    m = len(rings[0])
    v = np.concatenate(rings)
    f = []
    for i in range(len(rings) - 1):
        for k in range(m):
            j = (k + 1) % m
            f += [(i * m + k, i * m + j, (i + 1) * m + j), (i * m + k, (i + 1) * m + j, (i + 1) * m + k)]
    if close[0]:
        v = np.concatenate([v, [rings[0].mean(0)]])
        f += [(len(v) - 1, (k + 1) % m, k) for k in range(m)]
    if close[1]:
        v = np.concatenate([v, [rings[-1].mean(0)]])
        base = (len(rings) - 1) * m
        f += [(len(v) - 1, base + k, base + (k + 1) % m) for k in range(m)]
    f = np.array(f)
    # Outward, whichever way the rings were given.
    t = v[f]
    if np.einsum('ij,ij->i', t[:, 0], np.cross(t[:, 1], t[:, 2])).sum() < 0:
        f = f[:, ::-1]
    return v, f


def hoof(at, wide, long, high, cloven, lod, splay=9.0):
    """A hoof standing under the point `at` (its height is not used): one shoe, or two pointed ones side by side."""
    if cloven:
        sole = np.array([(0.04, -0.62), (0.62, -0.66), (0.98, -0.18), (0.92, 0.42), (0.55, 0.98), (0.12, 1.06), (0.04, 0.45)])
        if lod:
            sole = sole[[0, 2, 4, 6]] if lod == 1 else sole[[0, 2, 5]]
    else:
        c = np.linspace(0, math.tau, (10, 6, 4)[lod], endpoint=False) + 0.3
        sole = np.stack([np.cos(c), np.sin(c) * 1.06 + 0.05], 1)
    out = []
    for side in ((1, -1) if cloven else (1,)):
        turn = math.radians(-splay * side) if cloven else 0.0
        c, s = math.cos(turn), math.sin(turn)

        def ring(size, back, z0, z1):
            x, y = sole[:, 0] * wide * size * side, sole[:, 1] * long * size - back * long
            z = z0 + (z1 - z0) * np.clip(sole[:, 1] * 0.5 + 0.5, 0, 1)      # higher in front than at the heel
            return np.stack([at[0] + x * c - y * s, at[1] + x * s + y * c, z], 1)
        v, f = loft([ring(1.0, 0.0, 0.0, 0.0), ring(0.95, 0.04, high * 0.16, high * 0.18), ring(0.70, 0.30, high * 0.72, high * 1.08)][:: 1 if lod < 2 else 2], (False, True))
        out.append((v, f))
    v = np.concatenate([a for a, _ in out])
    f = np.concatenate([b + (0 if i == 0 else len(out[0][0])) for i, (_, b) in enumerate(out)])
    return v, f


def claw(root, way, long, r, sides=4, curl=0.55):
    """A hooked claw growing along `way`, bent down."""
    root, way = np.asarray(root, float), unit(np.asarray(way, float))
    side = unit(np.cross(way, v3(0, 0, 1)))
    rings, p = [], root.copy()
    for i, (s, w) in enumerate(((0.0, 1.0), (0.45, 0.78), (0.85, 0.34))):
        bend = curl * s * 1.3
        d = way * math.cos(bend) - v3(0, 0, 1) * math.sin(bend)
        up = unit(np.cross(side, d))
        p = root + way * long * s - v3(0, 0, 1) * long * curl * s * s * 0.55
        a = np.arange(sides) / sides * math.tau + math.pi / 2
        rings.append(p + (np.cos(a)[:, None] * side * 0.62 + np.sin(a)[:, None] * up) * r * w)
    v, f = loft(rings, (False, False))
    tip = root + way * long - v3(0, 0, 1) * long * curl * 0.62
    m = len(rings) * sides
    v = np.concatenate([v, [tip]])
    cap = [(m - sides + k, m - sides + (k + 1) % sides, m) for k in range(sides)]
    a, b, c = (v[list(cap[0])[i]] for i in range(3))
    if np.cross(b - a, c - a) @ ((a + b) / 2 - rings[-1].mean(0)) < 0:
        cap = [t[::-1] for t in cap]
    return v, np.concatenate([f, np.array(cap)])


EARS = {          # how wide an ear is on its way from root to tip
    "leaf": ((0, 0.55), (0.18, 0.86), (0.42, 1.0), (0.68, 0.80), (0.88, 0.40), (1, 0.06)),
    "point": ((0, 1.0), (0.2, 0.98), (0.45, 0.80), (0.70, 0.50), (0.88, 0.24), (1, 0.04)),
    "round": ((0, 0.78), (0.25, 0.98), (0.55, 1.0), (0.78, 0.84), (0.93, 0.52), (1, 0.24)),
    "long": ((0, 0.42), (0.15, 0.62), (0.40, 0.95), (0.65, 1.0), (0.88, 0.62), (1, 0.12)),
    "flap": ((0, 0.70), (0.18, 0.98), (0.45, 1.06), (0.70, 0.86), (0.90, 0.46), (1, 0.12)),
}


def ear(root, tip, wide, front, shape, lod, cup=0.55, drop=0.0, thick=0.10):
    """An ear with an outside, a hollow inside and a rim between them. Gives points, faces, how far along it each
    point is, and 1 for the inside."""
    root, tip, front = (np.asarray(a, float) for a in (root, tip, front))
    way = tip - root
    long = np.linalg.norm(way)
    way = way / long
    front = unit(front - way * (front @ way))
    side = np.cross(way, front)
    n, m = ((8, 7), (4, 4), (2, 3))[lod]
    ts, ws = zip(*EARS[shape])
    skins = []
    for inside in (0, 1):
        rows = []
        for i in range(n + 1):
            t = i / n
            w = wide * np.interp(t, ts, ws)
            roll = cup * (1.35 - 0.75 * t)               # rolled into a tube at the root, opening above
            for j in range(m):
                a = j / (m - 1) * 2 - 1
                deep = (1 - a * a) * w * roll - inside * thick * wide * (1 - a * a) * (1 - t * 0.6)
                bend = -v3(0, 0, 1) * drop * long * max(t - 0.35, 0) ** 1.5 * 1.6
                rows.append(root + way * long * t + side * a * w - front * deep + bend)
        skins.append(np.array(rows))
    v = np.concatenate(skins)
    f, k = [], len(skins[0])
    for i in range(n):
        for j in range(m - 1):
            a, b, c, d = i * m + j, i * m + j + 1, (i + 1) * m + j + 1, (i + 1) * m + j
            f += [(a, b, c), (a, c, d), (k + a, k + c, k + b), (k + a, k + d, k + c)]
    f = np.array(f)
    outer = f[:2]
    if np.cross(v[outer[0][1]] - v[outer[0][0]], v[outer[0][2]] - v[outer[0][0]]) @ front > 0:
        f = f[:, ::-1]
    along = np.tile(np.repeat(np.linspace(0, 1, n + 1), m), 2)
    across = np.tile(np.abs(np.linspace(-1, 1, m)), 2 * (n + 1))
    return v, f, along, across, np.repeat([0.0, 1.0], k)


def plume(root, way, up, long, wide, tip=0.35, bend=0.0, lod=0, keel=0.10):
    """One feather: a blade folded along its shaft. `bend` lets the end fall. Gives points, faces, how far along and across."""
    root, way = np.asarray(root, float), unit(np.asarray(way, float))
    up = unit(np.asarray(up, float) - way * (np.asarray(up, float) @ way))
    side = np.cross(way, up)
    cuts = ((0.0, 0.55), (0.30, 0.95), (0.72, 1.0), (0.92, 0.35 + tip), (1.0, tip * 0.45)) if lod == 0 else ((0.0, 0.7), (0.7, 1.0), (1.0, tip * 0.6))
    v, along, across = [], [], []
    for t, w in cuts:
        c = root + way * long * t - up * bend * long * t * t
        for a in (-1, 0, 1):
            v.append(c + side * a * w * wide - up * abs(a) * keel * wide)
            along.append(t)
            across.append(abs(a))
    f = []
    for i in range(len(cuts) - 1):
        for j in range(2):
            a, b, c, d = i * 3 + j, i * 3 + j + 1, (i + 1) * 3 + j + 1, (i + 1) * 3 + j
            f += [(a, b, c), (a, c, d)]
    f = np.array(f)
    v = np.array(v)
    if np.cross(v[f[0][1]] - v[f[0][0]], v[f[0][2]] - v[f[0][0]]) @ up < 0:
        f = f[:, ::-1]
    return v, f, np.array(along), np.array(across)


def put_together(parts):
    """Several (points, faces, per-point arrays ...) as one."""
    base, out = 0, [[] for _ in parts[0]]
    for part in parts:
        for i, a in enumerate(part):
            out[i].append(np.asarray(a) + base if i == 1 else np.asarray(a))
        base += len(part[0])
    return [np.concatenate(a) for a in out]
