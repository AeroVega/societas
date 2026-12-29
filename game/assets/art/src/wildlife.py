# Builds the ordinary animals (sim/wildlife.h; drawn by scripts/wildlife/):
#
#   blender --background --factory-startup --python game/assets/art/src/wildlife.py -- cragbuck greatox ...
#
# Each is sculpted as a solid (early_animals.py: tubes and balls run together, meshed, thinned to three
# levels of detail), painted, bound to its bones and put through its paces. What it writes, for each,
# is build/wildlife/<name>.beast (a json line, then raw arrays); tools/wildlife-assets.ps1 turns those
# into game/assets/art/wildlife/<name>.res. Metres, Z up, facing +Y, standing on z = 0.
#
#   Col        the colour, square-rooted, darker in the hollows; alpha 0 bare skin or scales, 0.5 hair or
#              feather, 0.8 horn, hoof, claw, beak and shell, 1 what is wet: eyes and noses
#   UV         how strongly the species' pattern shows there, and how long the hair is
#   UV2        for scales and feathers: how far along and round the body, counted in rows of them
#   lie        which way the hair lies, and how much of the open sky the point sees
#   bones      four a point, by the distance to each bone's flesh
#   clips      24 poses each of every bone, as 3 x 4 matrices from where it stands at rest
import json
import math
import os
import sys
from types import SimpleNamespace

import bpy
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import early_life as el          # noqa: E402
import early_animals as ea       # noqa: E402
import wildlife_heads as wh       # noqa: E402
import wildlife_sculpt as ws      # noqa: E402
from wildlife_sculpt import Flesh, claw, ear, hoof, plume, unit  # noqa: E402

ROOT = os.path.normpath(os.path.join(HERE, "..", "..", "..", ".."))
OUT = os.path.join(ROOT, "build", "wildlife")
FRAMES = 24
CLIPS = ["idle", "feed", "walk", "run", "rest", "fly", "glide"]
st = el.step


def v3(*a):
    return np.array(a, float)


def lerp(a, b, t):
    return a + (b - a) * t


# --- Turning -----------------------------------------------------------------------------------------

def rot(axis, deg):
    a = math.radians(deg)
    c, s = math.cos(a), math.sin(a)
    if axis == 'x':
        return np.array([[1, 0, 0], [0, c, -s], [0, s, c]], float)
    if axis == 'y':
        return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]], float)
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]], float)


def rotxyz(x=0, y=0, z=0):
    return rot('z', z) @ rot('y', y) @ rot('x', x)


def about(p, m, move=None):
    """A 3 x 4 that turns by m about p, then moves."""
    out = np.zeros((3, 4))
    out[:, :3] = m
    out[:, 3] = p - m @ p + (0 if move is None else move)
    return out


def toward(a, b, share):
    """The turn that takes the way a a share of the way round to b."""
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    axis = np.cross(a, b)
    k = axis / max(np.linalg.norm(axis), 1e-9)
    t = share * math.atan2(np.linalg.norm(axis), a @ b)
    cross = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    return np.eye(3) + math.sin(t) * cross + (1 - math.cos(t)) * cross @ cross


def times(a, b):
    out = np.zeros((3, 4))
    out[:, :3] = a[:, :3] @ b[:, :3]
    out[:, 3] = a[:, :3] @ b[:, 3] + a[:, 3]
    return out


def on(m, p):
    return m[:, :3] @ p + m[:, 3]


# --- An animal ---------------------------------------------------------------------------------------

class Beast:
    def __init__(self, name, tall, long, tris):
        self.name, self.tall, self.long, self.tris = name, tall, long, tris
        self.bones = []          # name, head, tail, parent, radius of flesh at head and tail
        self.at = {}
        self.solid = None
        self.extras = []         # functions of the level of detail: (verts, faces, rgb, kind, pattern, hair, weights by bone)
        self.paint = None
        self.keep = None
        self.clips = {}
        self.meta = {}
        self.ease = 6
        self.neck = None
        self.stiff, self.stiff_to = None, "Body"
        self.tufts = []          # long hair (wildlife_sculpt.locks)
        self.hard = None         # where the skin itself folds sharply: a share for (points, normals)
        self.wrap = None         # where its scales or feathers lie: points to (along, around), in rows of them
        self.deep = 1.0          # how strongly its hollows are shaded
        self.reach = tall        # what stands near enough to shade a point
        self.stands = True       # on the ground

    def bone(self, name, head, tail, up=None, r0=0.05, r1=0.05):
        self.at[name] = len(self.bones)
        self.bones.append((name, np.array(head, float), np.array(tail, float), up, r0, r1))

    def pair(self, name, head, tail, up, r0, r1, paired_up=True):
        for sign, tag in ((1, "_L"), (-1, "_R")):
            m = np.array([sign, 1, 1])
            self.bone(name + tag, np.array(head) * m, np.array(tail) * m, up + tag if paired_up else up, r0, r1)

    def weights(self, p):
        """Four bones a point, the nearer the flesh of a bone the more of it."""
        n = len(p)
        near = np.full((n, len(self.bones)), 1e9)
        for i, (name, a, b, up, r0, r1) in enumerate(self.bones):
            e = b - a
            t = np.clip((p - a) @ e / max(e @ e, 1e-12), 0, 1)
            d = np.linalg.norm(p - (a + t[:, None] * e), axis=1) / (r0 + (r1 - r0) * t)
            if name.endswith("_L"):
                d = d + 6 * np.clip(-p[:, 0] / (0.02 * self.tall), 0, 1)
            elif name.endswith("_R"):
                d = d + 6 * np.clip(p[:, 0] / (0.02 * self.tall), 0, 1)
            near[:, i] = d
        best = near.min(axis=1, keepdims=True)
        w = np.exp(-((near - best) / 0.30) ** 2) * (near < best + 0.9)
        if self.neck is not None:
            w = self.by_neck(p, w)
        if self.stiff is not None:
            hold = self.stiff(p)[:, None]
            whole = np.zeros_like(w)
            whole[:, self.at[self.stiff_to]] = 1
            w = w / np.maximum(w.sum(1, keepdims=True), 1e-9) * (1 - hold) + whole * hold
        return four(w)

    def by_neck(self, p, w):
        """A curved neck bends by how far along it a point lies, not by which bone runs nearest."""
        line, thick = self.neck
        seg = np.linalg.norm(np.diff(line, axis=0), axis=1)
        s0 = np.concatenate([[0], np.cumsum(seg)]) / seg.sum()
        best, u = np.full(len(p), 1e9), np.zeros(len(p))
        for i in range(len(seg)):
            e = line[i + 1] - line[i]
            t = np.clip((p - line[i]) @ e / (e @ e), 0, 1)
            d = np.linalg.norm(p - (line[i] + t[:, None] * e), axis=1)
            u = np.where(d < best, s0[i] + (s0[i + 1] - s0[i]) * t, u)
            best = np.minimum(best, d)
        on_it = st(thick * 2.6, thick * 1.9, best) * st(0.0, 0.06, u)
        own = np.zeros_like(w)
        a, m, h = st(0.0, 0.16, u), st(0.36, 0.62, u), st(0.90, 0.985, u)
        own[:, self.at["Body"]] = 1 - a
        own[:, self.at["Neck1"]] = a * (1 - m)
        own[:, self.at["Neck2"]] = m * (1 - h)
        own[:, self.at["Head"]] = h
        w = w / np.maximum(w.sum(1, keepdims=True), 1e-9)
        return w * (1 - on_it[:, None]) + own * on_it[:, None]


def four(w):
    k = min(4, w.shape[1])
    idx = np.argsort(-w, axis=1)[:, :k]
    val = np.take_along_axis(w, idx, 1)
    if k < 4:
        idx = np.pad(idx, ((0, 0), (0, 4 - k)))
        val = np.pad(val, ((0, 0), (0, 4 - k)))
    val = val / np.maximum(val.sum(1, keepdims=True), 1e-9)
    val[val < 0.02] = 0
    val = val / np.maximum(val.sum(1, keepdims=True), 1e-9)
    return idx.astype(np.uint8), val


# --- Loose parts: horns, ears, wings, fins --------------------------------------------------------------

def sweep(path, radius, sides, flat=1.0, close=True):
    """A tube along a path of points with a radius at each."""
    path = [Vector(p) for p in path]
    n = len(path) - 1
    verts, faces, along = [], [], []
    side = None
    for i, p in enumerate(path):
        d = (path[min(i + 1, n)] - path[max(i - 1, 0)]).normalized()
        if side is None:
            side = d.cross(Vector((0, 1, 0.3))).normalized() if abs(d.y) < 0.9 else d.cross(Vector((0, 0, 1))).normalized()
        side = (side - d * side.dot(d)).normalized()
        up = d.cross(side)
        for k in range(sides):
            c = k / sides * math.tau
            verts.append(p + (side * math.cos(c) + up * math.sin(c) * flat) * radius[i])
            along.append(i / n)
    for i in range(n):
        for k in range(sides):
            j = (k + 1) % sides
            faces += [(i * sides + k, (i + 1) * sides + k, (i + 1) * sides + j), (i * sides + k, (i + 1) * sides + j, i * sides + j)]
    if close:
        verts.append(path[-1] + (path[-1] - path[-2]).normalized() * radius[-1] * 0.8)
        along.append(1.0)
        for k in range(sides):
            faces.append((n * sides + k, len(verts) - 1, n * sides + (k + 1) % sides))
    return np.array([tuple(v) for v in verts]), np.array(faces), np.array(along)


def leaf(root, tip, wide, front, n=6, m=5, cup=0.35, shape=0.8, blunt=0.08):
    """A cupped leaf with two faces: an ear, a fin, a feather fan."""
    root, tip, front = Vector(root), Vector(tip), Vector(front)
    way = tip - root
    long = way.length
    way.normalize()
    front = (front - way * front.dot(way)).normalized()
    side = way.cross(front).normalized()
    verts, faces, along, edge = [], [], [], []
    for i in range(n + 1):
        t = i / n
        w = wide * (math.sin(math.pi * min(t * shape + 0.16, 1.0)) ** 0.8 * (1 if t < 1 else blunt))
        for j in range(m):
            a = j / (m - 1) * 2 - 1
            verts.append(root + way * long * t + side * a * w - front * (1 - a * a) * w * cup)
            along.append(t)
            edge.append(abs(a))
    for i in range(n):
        for j in range(m - 1):
            a, b, c, d = i * m + j, i * m + j + 1, (i + 1) * m + j + 1, (i + 1) * m + j
            faces += [(a, b, c), (a, c, d)]
    return np.array([tuple(v) for v in verts]), np.array(faces), np.array(along), np.array(edge)


def mirror(part):
    v, f = part[0] * np.array([-1, 1, 1]), part[1][:, ::-1]
    return (v, f) + tuple(part[2:])


def ball(c, r, seg=10):
    verts, faces = [], []
    rings = max(seg // 2, 3)
    for i in range(rings + 1):
        a = math.pi * i / rings
        for k in range(seg):
            b = k / seg * math.tau
            verts.append((c[0] + r * math.sin(a) * math.cos(b), c[1] + r * math.sin(a) * math.sin(b), c[2] + r * math.cos(a)))
    for i in range(rings):
        for k in range(seg):
            j = (k + 1) % seg
            faces += [(i * seg + k, (i + 1) * seg + k, (i + 1) * seg + j), (i * seg + k, (i + 1) * seg + j, i * seg + j)]
    return np.array(verts), np.array(faces)


def eyeball(c, r, look, iris, lod, pupil=0.64, slit=1.0):
    """An eye that shows its colour: pupil, iris and a dark rim, in rings about the way it looks."""
    look = unit(np.asarray(look, float))
    side = unit(np.cross(look, v3(0, 0, 1)))
    up = np.cross(side, look)
    seg = (12, 6)[min(lod, 1)]
    p = pupil * 58
    cuts = ((0, 0), (p * 0.9, 0), (p, 1), (52, 1), (58, 2), (82, 2), (120, 2)) if lod == 0 else ((0, 0), (p, 0), (58, 1), (100, 2))
    tones = (np.array((0.004, 0.004, 0.005)), np.array(iris) * 0.42, np.array((0.012, 0.009, 0.008)))
    v, col, f = [], [], []
    for deg, tone in cuts:
        a = math.radians(deg)
        for k in range(seg):
            t = k / seg * math.tau
            wide, high = (1.0, 1.0) if tone else (slit, 1.0) if slit > 0 else (1.0, -slit)          # below zero the slit lies flat
            v.append(c + r * (look * math.cos(a) + math.sin(a) * (side * math.cos(t) * wide + up * math.sin(t) * high)))
            col.append(tones[tone])
    for i in range(len(cuts) - 1):
        for k in range(seg):
            j = (k + 1) % seg
            f += [(i * seg + k, (i + 1) * seg + k, (i + 1) * seg + j), (i * seg + k, (i + 1) * seg + j, i * seg + j)]
    v, f = np.array(v), np.array(f)
    t = v[f[seg * 2:]] - c
    if np.einsum('ij,ij->i', t[:, 0], np.cross(t[:, 1], t[:, 2])).sum() < 0:
        f = f[:, ::-1]
    return v, f, np.array(col)


# --- Building ----------------------------------------------------------------------------------------

def normals(v, f):
    n = np.zeros_like(v)
    fn = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    for k in range(3):
        np.add.at(n, f[:, k], fn)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def skin_of(b, tris, whole):
    """The solid's skin, thinned to about `tris` triangles, more of them where the shape is fine."""
    p, _ = el.points(whole)
    keep = np.clip(b.keep(p) if b.keep else np.zeros(len(p)), 0, 1) * 0.62 + 0.18
    ask = tris
    for _ in range(3):         # what is spared leaves it short of the number asked for, or over it
        ob = whole.copy()
        ob.data = whole.data.copy()
        bpy.context.scene.collection.objects.link(ob)
        ea.thin(ob, ask, keep)
        me = ob.data
        me.calc_loop_triangles()
        f = np.empty(len(me.loop_triangles) * 3, np.int64)
        me.loop_triangles.foreach_get("vertices", f)
        p, _ = el.points(ob)
        bpy.data.objects.remove(ob)
        if abs(len(f) / 3 / tris - 1) < 0.08:
            break
        ask = int(ask * min(tris * 3 / len(f), 2.5))
    return p, f.reshape(-1, 3)


def flow_of(b, idx, w, n):
    """Which way the hair lies: back along the head and trunk, down the limbs, out along ears and tail, and a little
    down wherever a side is steep."""
    ways = []
    for name, head, tail, up, _, _ in b.bones:
        d = unit(tail - head)
        ways.append(-d if name.startswith(("Body", "Chest", "Neck", "Head", "Jaw", "Mid", "Front", "Toes")) and d[1] + d[2] > 0 else d)
    ways = np.array(ways)
    way = np.einsum('ij,ijk->ik', w, ways[idx]) - v3(0, 0, 0.30) * np.abs(n[:, :1])
    return unit(way - n * np.einsum('ij,ij->i', way, n)[:, None])


def combed(p, n, flow, reach):
    """The hair's way drawn toward that of the coat about it, by distance and not by neighbours: a way that turned
    within one small triangle would be drawn as a bundle of lines, as at the throat, where head and neck meet."""
    out = np.empty_like(flow)
    for i in range(0, len(p), 512):
        d2 = ((p[i:i + 512, None] - p[None]) ** 2).sum(2)
        w = np.exp(-d2 / (2 * reach * reach)) * np.clip(n[i:i + 512] @ n.T + 0.3, 0, 1)
        out[i:i + 512] = w @ flow / np.maximum(w.sum(1), 1e-9)[:, None]
    out = out - n * np.einsum('ij,ij->i', out, n)[:, None]
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 0.6)        # (left short where two ways meet)


def smoothed(v, f, rounds):
    e = np.unique(np.sort(np.concatenate([f[:, :2], f[:, 1:], f[:, ::2]]), axis=1), axis=0)
    return ws.spread(v, e[:, 0], e[:, 1], rounds)


def build(b):
    b.solid.work()
    whole = b.solid.mesh(b.name)
    b.solid.d = None
    dense = ws.Dense(whole, b.tall)
    rng = np.random.default_rng(el.rng_of(b.name).randrange(1 << 30))
    levels = []
    for lod, share in enumerate((1.0, 0.24, 0.055)):
        tris = max(int(b.tris * share), 90)
        p, f = skin_of(b, tris, whole)
        n, fold, swell = dense.at(p)
        if lod:
            n = unit(n + normals(p, f) * 0.8)
        fold, swell = smoothed(fold, f, 1), smoothed(swell, f, 2)
        rgb, kind, pat, hair = b.paint(p, n)
        hollow = np.clip(fold, 0, 1.2) * 0.34 + np.clip(swell, 0, 1.4) * 0.17
        proud = np.clip(-swell, 0, 1.2) * 0.10
        wet = np.asarray(kind) > 0.9
        rgb = np.asarray(rgb) * np.where(wet, 1.0, (1 - hollow * b.deep) * (1 + proud))[:, None]
        idx, w = b.weights(p)
        tree = [ws.tree_of(p, f)]
        b.hide = tree[0]                # (for the parts that are laid on the finished hide)
        sky = ws.sky_over(p, n, tree, 0.55 * b.reach, (72, 40, 24)[lod], b.stands)
        close = ws.sky_over(p, n, tree, 0.10 * b.reach, (32, 20, 12)[lod], False)
        sky = smoothed(sky * (0.55 + 0.45 * close), f, 1)
        flow = combed(p, n, flow_of(b, idx, w, n), 0.045 * b.tall)
        wrap = b.wrap(p) if b.wrap else np.zeros((len(p), 2))
        body = (p, f, n, rgb, kind, pat, hair, idx, w, flow, sky, wrap)
        parts = [body]
        hard = np.clip(b.hard(p, n), 0, 1) if b.hard and lod < 2 else np.zeros(len(p))
        if hard.max() > 0.5:
            at, f2, n2 = ws.creased(p, f, hard, n, 38.0)
            parts = [tuple(f2 if i == 1 else n2 if i == 2 else np.asarray(a)[at] for i, a in enumerate(body))]
        for spec in b.tufts:
            made = ws.locks(p, n, f, rgb, spec, flow, b.tall, rng, lod)
            if made is None:
                continue
            v, nn, fc, c, root, way = made
            i2, w2 = b.weights(root)
            near = tree[0]
            lit = np.array([sky[f[near.find_nearest(Vector(r))[2]]].mean() for r in root[::7]]).repeat(7)
            lit = lit * np.tile([0.72, 0.8, 0.72, 0.95, 1.0, 0.95, 1.0], len(root) // 7)
            m = len(v)
            parts.append((v, fc, nn, c, np.full(m, 0.5), np.zeros(m), np.full(m, 0.9), i2, w2, way, lit, np.zeros((m, 2))))
        for make in b.extras:
            for part in make(lod):
                v, fc, c, k, q, h, share_of = part[:7]
                more = part[7] if len(part) > 7 else {}
                m = len(v)
                full = lambda a: np.broadcast_to(np.asarray(a, float), (m,)).copy()
                if isinstance(share_of, str):
                    ww = np.zeros((m, len(b.bones)))
                    ww[:, b.at[share_of]] = 1
                    i2, w2 = four(ww)
                elif isinstance(share_of, dict):
                    ww = np.zeros((m, len(b.bones)))
                    for bone, s in share_of.items():
                        ww[:, b.at[bone]] = s
                    i2, w2 = four(ww)
                else:
                    i2, w2 = b.weights(v)
                nn = more["nor"] if "nor" in more else normals(v, fc)
                way = np.broadcast_to(np.asarray(more["flow"], float), (m, 3)).copy() if "flow" in more else flow_of(b, i2, w2, nn)
                lit = full(more["sky"]) if "sky" in more else ws.sky_over(v, nn, tree, 0.55 * b.reach, (40, 24, 12)[lod], b.stands)
                whole_part = (v, fc, nn, np.broadcast_to(np.asarray(c, float), (m, 3)).copy(), full(k), full(q), full(h), i2, w2, way, lit, more.get("wrap", np.zeros((m, 2))))
                if more.get("hard"):
                    at, f2, n2 = ws.creased(v, fc, np.ones(m), nn, more.get("sharp", 32.0))
                    whole_part = tuple(f2 if i == 1 else n2 if i == 2 else np.asarray(a)[at] for i, a in enumerate(whole_part))
                parts.append(whole_part)
        levels.append(ws.put_together(parts))
    write(b, levels)


def write(b, levels):
    os.makedirs(OUT, exist_ok=True)
    blob, head = [], {"name": b.name, "tall": b.tall, "long": b.long, "bones": [x[0] for x in b.bones], "clips": {}, "levels": [], "frames": FRAMES, **b.meta}
    at = 0

    def put(a, kind):
        nonlocal at
        raw = np.ascontiguousarray(a.astype(kind)).tobytes()
        blob.append(raw)
        at += len(raw)
        return [at - len(raw), len(raw)]

    def turn(p):          # Blender's axes to the game's: Y up, facing -Z
        return np.stack([p[:, 0], p[:, 2], -p[:, 1]], 1)

    for p, f, n, rgb, kind, pat, hair, idx, w, flow, sky, wrap in levels:
        col = np.concatenate([np.sqrt(np.clip(rgb, 0, 1)), np.asarray(kind, float)[:, None]], 1)
        whole = np.round(w * 255)
        whole[:, 0] += 255 - whole.sum(1)
        lie = np.round(np.concatenate([np.clip(turn(flow) * 0.5 + 0.5, 0, 1), np.clip(sky, 0, 1)[:, None]], 1) * 255)
        level = {"points": len(p), "tris": len(f), "pos": put(turn(p), '<f4'), "nor": put(turn(n), '<f4'), "col": put(col, '<f4'),
                 "uv": put(np.stack([pat, hair], 1), '<f4'), "bone": put(idx, 'u1'), "weight": put(whole, 'u1'), "lie": put(lie, 'u1'),
                 "index": put(f[:, ::-1], '<i4')}
        if b.wrap:
            level["wrap"] = put(wrap, '<f4')
        head["levels"].append(level)
    c = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]], float)
    poses = []
    for name in CLIPS:
        if name not in b.clips:
            continue
        clip = b.clips[name]
        head["clips"][name] = {"at": len(poses), "seconds": clip["seconds"], "stride": clip.get("stride", 0.0)}
        for i in range(FRAMES):
            ms = clip["pose"](i / FRAMES)
            row = []
            for bone in b.bones:
                m = ms[bone[0]]
                g = np.zeros((3, 4))
                g[:, :3] = c @ m[:, :3] @ c.T
                g[:, 3] = c @ m[:, 3]
                row.append(g)
            poses.append(row)
    head["poses"] = put(np.array(poses), '<f4')
    p = levels[0][0]
    head["low"], head["high"] = [float(x) for x in turn(p).min(0)], [float(x) for x in turn(p).max(0)]
    with open(os.path.join(OUT, b.name + ".beast"), "wb") as f:
        f.write(json.dumps(head).encode() + b"\n")
        for raw in blob:
            f.write(raw)
    print("BUILT %s: %s triangles, %d bones, %d poses, %.2f m tall" % (b.name, "/".join(str(len(x[1])) for x in levels), len(b.bones), len(poses), p[:, 2].max()), flush=True)


# --- Poses ---------------------------------------------------------------------------------------------

class Pose:
    """Bones turned about their own heads, each carrying what hangs from it."""

    def __init__(self, b):
        self.b = b
        self.m = {}
        self.turns = {}

    def turn(self, name, x=0, y=0, z=0, move=None, m=None):
        self.turns[name] = (rotxyz(x, y, z) if m is None else m, move)

    def solve(self, upto=None):
        for name, head, tail, up, _, _ in self.b.bones:
            if name in self.m:
                continue
            t, move = self.turns.get(name, (np.eye(3), None))
            own = about(head, t, None if move is None else np.array(move, float))
            self.m[name] = times(self.m[up], own) if up else own
            if name == upto:
                break
        return self.m


def two_bones(a, l1, l2, target, bend):
    """Where the middle joint goes, in the plane (y, z), bending toward `bend` (+1 forward, -1 back)."""
    d = target - a
    r = np.hypot(d[1], d[2])
    r2 = min(max(r, abs(l1 - l2) * 1.02 + 1e-6), (l1 + l2) * 0.9995)
    u = np.array([0, d[1], d[2]]) / max(r, 1e-9)
    c = (l1 * l1 + r2 * r2 - l2 * l2) / (2 * l1 * r2)
    s = math.sqrt(max(1 - c * c, 0))
    side = np.array([0, -u[2], u[1]])          # u turned toward +z: for a leg hanging down this is forward
    if side[1] * bend < 0:
        side = -side
    mid = a + (u * c + side * s) * l1
    mid[0] = lerp(a[0], target[0], 0.5)
    end = a + u * r2
    end[0] = target[0]
    return mid, end


def swing(a0, a1, b0, b1):
    """The turn in the plane (y, z) that takes the way a0-a1 to b0-b1."""
    u, v = a1 - a0, b1 - b0
    return math.degrees(math.atan2(v[2], v[1]) - math.atan2(u[2], u[1]))


def pose_leg(ps, tag, end, upper, foot_turn=0.0):
    """One leg of three bones and a foot: `end` is where its ankle goes, `upper` how far the top bone turns."""
    b, side = ps.b, tag[-1]
    kind = tag[:-1]
    B = lambda n: b.bones[b.at[kind + n + "_" + side]]
    up, mid, low, foot = B("Up"), B("Mid"), B("Low"), B("Foot")
    parent = ps.m[up[3]]
    m_up = times(parent, about(up[1], rot('x', upper)))
    ps.m[up[0]] = m_up
    top = on(m_up, mid[1])
    l1, l2 = np.linalg.norm((mid[2] - mid[1])[1:]), np.linalg.norm((low[2] - low[1])[1:])
    knee, ankle = two_bones(top, l1, l2, end, b.meta_bend[kind])
    for bone, p0, p1 in ((mid, top, knee), (low, knee, ankle)):
        t = rot('x', swing(bone[1], bone[2], p0, p1))
        m = np.zeros((3, 4))
        m[:, :3] = t
        m[:, 3] = p0 - t @ bone[1]
        ps.m[bone[0]] = m
    t = rot('x', foot_turn)
    m = np.zeros((3, 4))
    m[:, :3] = t
    m[:, 3] = ankle - t @ foot[1]
    ps.m[foot[0]] = m


def fold_leg(ps, tag, upper, mid, low, foot):
    """A leg laid down: the way each bone points, in degrees from straight ahead, up being positive."""
    b, side, kind = ps.b, tag[-1], tag[:-1]
    B = lambda n: b.bones[b.at[kind + n + "_" + side]]
    m = times(ps.m[B("Up")[3]], about(B("Up")[1], rot('x', upper)))
    ps.m[B("Up")[0]] = m
    at = on(m, B("Mid")[1])
    for n, want in (("Mid", mid), ("Low", low), ("Foot", foot)):
        name, p0, p1 = B(n)[:3]
        d = p1 - p0
        t = rot('x', want - math.degrees(math.atan2(d[2], d[1])))
        g = np.zeros((3, 4))
        g[:, :3] = t
        g[:, 3] = at - t @ p0
        ps.m[name] = g
        at = on(g, p1)


def step_path(phase, duty, travel, lift):
    """A foot's place through one stride: back along the ground, then up and forward."""
    phase %= 1.0
    if phase < duty:
        return travel * (0.5 - phase / duty), 0.0, 0.0
    t = (phase - duty) / (1 - duty)
    e = t * t * (3 - 2 * t)
    up = math.sin(math.pi * t) ** 0.8
    return travel * (e - 0.5), lift * up, math.sin(math.pi * min(t * 1.35, 1.0)) * (1 - 0.35 * t)


# --- Four-legged animals of the land ----------------------------------------------------------------------
#
# Drawn with the withers 1 m up, then made its own size. A plan is a kind of body: the outline of its trunk (how far
# along it, the back's height, the belly's for a depth of a half, and how wide), how its legs stand, and what is
# usual for its head and feet. A species says what is its own.

GRAZER = ((-0.505, 0.89, 0.75, 0.28), (-0.46, 0.955, 0.655, 0.58), (-0.36, 1.00, 0.590, 0.84), (-0.22, 0.985, 0.610, 0.82), (-0.06, 0.960, 0.548, 0.98), (0.08, 0.962, 0.512, 1.00), (0.20, 0.985, 0.500, 0.92), (0.31, 1.00, 0.505, 0.72), (0.41, 0.95, 0.565, 0.56), (0.50, 0.84, 0.680, 0.34))
PLANS = {
    "grazer": dict(trunk=GRAZER, hoofs=2),
    "horse": dict(trunk=((-0.505, 0.88, 0.72, 0.36), (-0.46, 0.95, 0.635, 0.70), (-0.35, 1.005, 0.565, 0.96), (-0.21, 0.985, 0.590, 0.90), (-0.06, 0.955, 0.540, 1.00), (0.08, 0.955, 0.510, 1.02), (0.20, 0.980, 0.500, 0.94), (0.31, 1.00, 0.505, 0.76), (0.41, 0.95, 0.560, 0.62), (0.50, 0.85, 0.660, 0.42)), hoofs=1),
    "hunter": dict(trunk=((-0.50, 0.90, 0.75, 0.30), (-0.44, 0.965, 0.670, 0.60), (-0.34, 0.995, 0.630, 0.80), (-0.20, 0.995, 0.680, 0.72), (-0.06, 0.985, 0.610, 0.86), (0.08, 0.980, 0.530, 1.00), (0.20, 0.990, 0.500, 0.96), (0.32, 1.00, 0.510, 0.74), (0.42, 0.94, 0.570, 0.58), (0.50, 0.84, 0.680, 0.34)), paws=True, claws=0.022),
    "cat": dict(trunk=((-0.50, 0.88, 0.72, 0.34), (-0.43, 0.975, 0.630, 0.66), (-0.33, 1.015, 0.585, 0.84), (-0.18, 0.985, 0.590, 0.78), (-0.02, 0.950, 0.545, 0.92), (0.10, 0.945, 0.515, 1.00), (0.22, 0.975, 0.500, 0.94), (0.32, 1.01, 0.505, 0.76), (0.42, 0.93, 0.565, 0.62), (0.50, 0.82, 0.680, 0.38)), paws=True, claws=0.0, ear_shape="round"),
    "bear": dict(trunk=((-0.50, 0.80, 0.66, 0.42), (-0.43, 0.92, 0.560, 0.76), (-0.32, 0.97, 0.530, 0.95), (-0.16, 0.950, 0.500, 1.00), (0.00, 0.945, 0.485, 1.04), (0.14, 0.975, 0.490, 0.98), (0.26, 1.03, 0.500, 0.84), (0.36, 1.00, 0.540, 0.70), (0.45, 0.90, 0.600, 0.54), (0.52, 0.80, 0.690, 0.34)), paws=True, flat=True, claws=0.050, ear_shape="round"),
    "hog": dict(trunk=((-0.50, 0.74, 0.63, 0.34), (-0.43, 0.88, 0.560, 0.70), (-0.32, 0.945, 0.530, 0.88), (-0.16, 0.975, 0.500, 0.98), (0.00, 0.995, 0.490, 1.02), (0.14, 1.02, 0.490, 0.98), (0.26, 1.035, 0.500, 0.84), (0.36, 0.99, 0.530, 0.72), (0.45, 0.91, 0.580, 0.60), (0.52, 0.82, 0.660, 0.42)), hoofs=2),
    "bulk": dict(trunk=((-0.50, 0.74, 0.61, 0.44), (-0.43, 0.90, 0.540, 0.78), (-0.32, 0.975, 0.500, 0.95), (-0.16, 1.01, 0.475, 1.04), (0.00, 1.010, 0.470, 1.06), (0.14, 0.985, 0.480, 1.00), (0.26, 0.970, 0.490, 0.88), (0.36, 0.95, 0.530, 0.76), (0.46, 0.86, 0.600, 0.58), (0.52, 0.78, 0.680, 0.40)), columns=True, hoofs=0),
    "small": dict(trunk=((-0.50, 0.70, 0.55, 0.38), (-0.43, 0.88, 0.510, 0.80), (-0.30, 0.99, 0.500, 1.00), (-0.14, 1.00, 0.500, 1.03), (0.02, 0.955, 0.495, 0.96), (0.16, 0.90, 0.500, 0.86), (0.28, 0.86, 0.520, 0.74), (0.38, 0.82, 0.560, 0.58), (0.46, 0.76, 0.630, 0.38)), paws=True, claws=0.030),
}
QUAD = dict(
    plan="grazer", tall=1.0, body=1.12, depth=0.44, wide=0.150, tuck=0.0, hump=0.0, hump_at=0.22, rump=0.0, girth=0.50, muscle=1.0, leg=1.0, columns=False, paws=False, flat=False, foot=1.0, hoofs=2, claws=0.0, hock=None, fet=None,
    neck=0.55, neck_up=48, neck_r=0.120, neck_r1=0.070, neck_bow=1.0, neck_wide=0.76, throat=1.0,
    face_of="deer", head=0.32, head_down=38, skull=0.062, eye=1.0, eye_line=0.4, lip_dark=0.75, velvet=0.7,
    ear=0.13, ear_w=0.036, ear_up=0.6, ear_out=0.8, ear_drop=0.0, ear_back=0.25, ear_low=0.55, ear_at=0.02, ear_front=(0.55, 0.8, 0.0), ear_shape="leaf", ear_cup=0.55, ear_tip=0.7, ear_in=(0.40, 0.25, 0.19),
    tail=0.36, tail_r=0.014, tail_tuft=0.030, tail_up=0.0, bushy=0.0, horns=None, trunk_long=0.0, hump_fat=0.0, mane=0.0,
    back=(0.22, 0.13, 0.07), flank=(0.33, 0.21, 0.11), belly=(0.62, 0.53, 0.42), legs=None, face=None, dark=(0.045, 0.030, 0.022), hoof=(0.05, 0.04, 0.035), nose=(0.020, 0.015, 0.014), iris=(0.085, 0.040, 0.016),
    horn=(0.12, 0.095, 0.07), rump_pale=0.0, face_mask=0.0, muzzle_pale=0.0, sock=0.0, stripe=0.4, bare=False, eye_ring=0.0, throat_pale=0.55, tail_dark=0.85,
    pattern=0, pat_col=(0.05, 0.03, 0.02), pat_scale=1.0, belly_line=0.30, belly_soft=0.06, tris=7400, feed="ground", stride=0.72, run=1.35, run_kind="gallop", graze_dip=0.0, hairy=0.4,
    more=None, marks=None, tufts=(), step=None, tone=1.0)


def quadruped(name, **kw):
    q = {**QUAD, **PLANS[kw.get("plan", "grazer")], **kw}
    for k in ("back", "flank", "belly", "legs", "face"):
        q[k] = None if q[k] is None else tuple(np.array(q[k]) * q["tone"])
    H = q["tall"]
    L, D, W = q["body"], q["depth"], q["wide"]
    leg_top = 1 - D
    ls = min(1.0, leg_top / 0.5)
    b = Beast(name, H, L * H, q["tris"])
    # The head, along `hw` from the poll to the nose; `over` is away from the jaw. The grid is closer about it.
    a, d = math.radians(q["neck_up"]), math.radians(q["head_down"])
    way = v3(0, math.cos(a), math.sin(a))
    poll = v3(0, 0.40 * L, 1 - 0.12 * D) + way * q["neck"]
    hw, over = v3(0, math.cos(d), -math.sin(d)), v3(0, math.sin(d), math.cos(d))
    corners = np.array([poll + hw * u * q["head"] + over * vv * q["skull"] for u in (0.05, 1.06) for vv in (-1.15, 1.0)])
    close = min(0.0024, 0.15 * wh.HEADS[q["face_of"]]["eye_r"] * q["head"] * q["eye"], 0.040 * q["skull"])
    S = Flesh((0, -0.62 * L - q["tail"] - 0.12, -0.02), (max(0.30, W * 1.75 + 0.06), 0.60 * L + q["neck"] + q["head"] + 0.30, 1.18 + q["neck"] + q["head"] * 0.6), q["step"] or 0.0062,
              ((0, *corners.min(0)[1:]), (q["skull"] * 1.05, *corners.max(0)[1:]), max(close, 0.0014)))
    fine = 1.4 * S.step          # as sharp a fold as the grid can hold
    m = q["muscle"]
    y0, y1 = -0.365 * L, 0.300 * L       # the hips and the shoulders
    rows = []
    for t, hi, lo, wv in q["trunk"]:
        t = t if t < 0.40 else 0.40 + (t - 0.40) * 0.60        # the breast rounds off under the neck
        hi = hi + q["hump"] * math.exp(-((t - q["hump_at"]) / 0.15) ** 2) + q["rump"] * st(-0.02, -0.30, np.float64(t))
        lo = 1 - (1 - lo) / 0.5 * lerp(D, min(D, 0.5), st(-0.36, -0.46, np.float64(t))) + q["tuck"] * st(0.12, -0.20, np.float64(t))
        mid = lo + (hi - lo) * q["girth"]
        rows.append((0, t * L, mid, W * wv, hi - mid, mid - lo))
    ys = [r[1] for r in rows]
    top = lambda y: float(np.interp(y, ys, [r[2] + r[4] for r in rows]))
    low = lambda y: float(np.interp(y, ys, [r[2] - r[5] for r in rows]))
    half = lambda y: float(np.interp(y, ys, [r[3] for r in rows]))
    S.tube(rows, 0.02, 40, power=2.15)
    if q["hump_fat"] > 0:
        S.ball((0, 0.05 * L, 1.0 + 0.10 * q["hump_fat"]), (0.56 * W, 0.215 * L, q["hump_fat"] * 1.12), 0.13)
    legT = q["leg"]

    # Where the legs' joints are.
    if q["columns"]:
        hip, stifle = v3(W * 0.60, y0 + 0.02 * L, top(y0) - 0.20), v3(W * 0.74, y0 + 0.075 * L, leg_top - 0.03)
        hock, fet = v3(W * 0.70, y0 + 0.005 * L, min(0.255, 0.58 * leg_top)), v3(W * 0.70, y0 + 0.03 * L, 0.070)
    elif q["paws"]:
        hip, stifle = v3(W * 0.60, y0, top(y0) - 0.145), v3(W * 0.80, y0 + 0.155 * ls, leg_top + 0.045)
        hock = v3(W * 0.68, y0 - 0.125 * ls, min(0.265, 0.50 * leg_top)) if not q["flat"] else v3(W * 0.68, y0 - 0.075, 0.115)
        fet = v3(W * 0.68, y0 - 0.070 * ls, 0.042) if not q["flat"] else v3(W * 0.68, y0 + 0.030, 0.045)
    else:
        hip, stifle = v3(W * 0.60, y0, top(y0) - 0.145), v3(W * 0.82, y0 + 0.150 * ls, leg_top + 0.040)
        hock, fet = v3(W * 0.62, y0 - 0.105 * ls, min(0.405, 0.74 * leg_top)), v3(W * 0.58, y0 - 0.075 * ls, 0.105)
    if q["hock"]:
        hock = v3(W * q["hock"][0], y0 + q["hock"][1], q["hock"][2])
    if q["fet"]:
        fet = v3(W * q["fet"][0], y0 + q["fet"][1], q["fet"][2])
    toe = fet + v3(0, 0.085 * q["foot"], -fet[2])
    sx = W * 0.64
    shoulder, elbow = v3(sx, y1 + 0.085 * ls, 1 - 0.62 * D), v3(sx * 0.98, y1 - 0.040 * ls, leg_top + 0.060)
    if q["columns"]:
        elbow = v3(sx, y1 - 0.02 * L, leg_top + 0.03)
        carp, ffet = v3(sx, y1 + 0.005 * L, min(0.28, 0.62 * leg_top)), v3(sx, y1 + 0.01 * L, 0.070)
    elif q["paws"]:
        carp, ffet = v3(sx * 0.94, y1 + 0.005, min(0.170, 0.33 * leg_top) if not q["flat"] else 0.110), v3(sx * 0.94, y1 + 0.022, 0.042)
    else:
        carp, ffet = v3(sx * 0.90, y1 + 0.004, min(0.345, 0.66 * leg_top)), v3(sx * 0.86, y1 - 0.002, 0.105)
    ftoe = ffet + v3(0, 0.085 * q["foot"], -ffet[2])
    B3 = lambda y, z, x=0.0: v3(x, y, z)

    # The haunch: a slab of thigh with a front edge, the hamstrings behind it, a hollow over the gaskin.
    if q["columns"]:
        S.limb([(hip + B3(0.01 * L, 0.02), 0.34 * W, 0.105 * L, 0.125 * L), (lerp(hip, stifle, 0.55), 0.32 * W, 0.100 * L, 0.100 * L), (stifle, 0.050 * legT, 0.062 * legT, 0.066 * legT)], 0.07, 18)
        S.limb([(stifle, 0.050 * legT, 0.062 * legT, 0.066 * legT), (lerp(stifle, hock, 0.55), 0.040 * legT, 0.046 * legT, 0.050 * legT), (hock, 0.038 * legT, 0.040 * legT, 0.046 * legT), (fet + B3(0, 0.02), 0.040 * legT, 0.044 * legT, 0.044 * legT)], 0.045, 20)
    else:
        S.limb([(hip + B3(0.005 * L, 0.03), 0.40 * W * m, 0.100 * L * m, 0.112 * L * m), (lerp(hip, stifle, 0.5) + B3(-0.010 * L, 0), 0.37 * W * m, 0.108 * L * m, 0.118 * L * m), (lerp(hip, stifle, 0.88) + B3(-0.022 * L, 0), 0.050 * legT * m, 0.092 * L * ls * m, 0.100 * L * ls * m), (stifle + B3(-0.020, -0.060), 0.038 * legT, 0.050 * legT, 0.070 * legT)], 0.045, 24)
        rear = v3(hip[0] * 0.86, y0 - 0.098 * L, top(y0) - 0.205)
        calf = lerp(stifle, hock, 0.50) + B3(-0.016 * legT, 0)
        S.limb([(rear, 0.26 * W * m, 0.050 * L, 0.030 * L * m), (lerp(rear, calf, 0.45) + B3(-0.006 * L, 0), 0.036 * legT * m, 0.092 * max(L, 1.05) * ls, 0.034 * L * ls * m), (calf, 0.022 * legT, 0.034 * legT, 0.026 * legT)], 0.036, 18)
        S.both(stifle + B3(0.012, -0.012), (0.026 * legT, 0.026 * legT, 0.034 * legT), 0.030)
        S.limb([(stifle + B3(0, -0.02), 0.036 * legT, 0.046 * legT, 0.066 * legT * m), (lerp(stifle, hock, 0.36), 0.034 * legT * m, 0.042 * legT, 0.058 * legT * m), (lerp(stifle, hock, 0.72), 0.021 * legT, 0.026 * legT, 0.026 * legT), (hock, 0.0195 * legT, 0.022 * legT, 0.020 * legT)], 0.030, 20)
        heel = hock + B3(-0.024 * legT * (0.6 + 0.4 * ls), 0.024 * legT)
        S.limb([(lerp(stifle, hock, 0.45) + B3(-0.030 * legT, 0), 0.012 * legT, 0.018 * legT, 0.012 * legT), (lerp(stifle, hock, 0.78) + B3(-0.024 * legT, 0), 0.010 * legT, 0.018 * legT, 0.010 * legT), (heel, 0.0125 * legT, 0.016 * legT, 0.013 * legT)], 0.020, 14)
        S.both(hock + B3(-0.006, 0.002), (0.021 * legT, 0.024 * legT, 0.027 * legT), 0.014)
        S.limb([(hock + B3(-0.004, -0.008), 0.0175 * legT, 0.018 * legT, 0.026 * legT), (lerp(hock, fet, 0.5), 0.0145 * legT, 0.0145 * legT, 0.0185 * legT), (fet, 0.0180 * legT, 0.0180 * legT, 0.0200 * legT)], 0.014, 14)
    if q["columns"] or q["plan"] == "hog":          # a heavy beast's buttocks, round behind the thigh
        S.both((W * 0.42, y0 - 0.055 * L, lerp(leg_top, top(y0), 0.52)), (W * 0.52, 0.085 * L, 0.42 * (top(y0) - leg_top)), 0.08, (-8, 0, 0))
    # The shoulder: a blade that lies back, the point of the shoulder, the elbow's muscle and a forearm.
    if q["columns"]:
        S.both((sx * 0.80, y1 - 0.02 * L, top(y1) - 0.27), (W * 0.36, 0.085 * L, 0.22), 0.05, (14, 0, 0))
        S.limb([(shoulder + B3(-0.02 * L, 0), 0.054 * legT, 0.070 * legT, 0.076 * legT), (elbow, 0.046 * legT, 0.056 * legT, 0.064 * legT), (lerp(elbow, carp, 0.55), 0.040 * legT, 0.045 * legT, 0.048 * legT), (carp, 0.037 * legT, 0.042 * legT, 0.041 * legT), (ffet + B3(0, 0.02), 0.039 * legT, 0.043 * legT, 0.043 * legT)], 0.045, 24)
    else:
        S.both((sx * 0.74, y1 - 0.020 * L, top(y1) - 0.41 * D), (W * 0.30 * m, 0.066 * L * m, 0.38 * D), 0.030, (24, 7, 0))
        S.both((sx * 0.98, y1 - 0.045 * L, 1 - 0.68 * D), (W * 0.27 * m, 0.075 * L * m, 0.125 * m * lerp(1, ls, 0.5)), 0.030, (-22, 0, 0))
        S.both(shoulder + B3(-0.030, 0.01, -0.02 * W), (0.034 * legT * m, 0.034 * legT * m, 0.056 * legT * m), 0.040)
        S.both((0.22 * W, 0.350 * L, 1 - 0.62 * D), (0.36 * W * m, 0.070 * L, 0.22 * D), 0.070, (18, 0, 0))
        S.limb([(lerp(shoulder, elbow, 0.45), 0.038 * legT * m, 0.056 * legT * m, 0.062 * legT * m), (elbow, 0.036 * legT * m, 0.048 * legT * m, 0.054 * legT * m), (lerp(elbow, carp, 0.38), 0.028 * legT * m, 0.036 * legT * m, 0.034 * legT * m), (lerp(elbow, carp, 0.75), 0.019 * legT, 0.022 * legT, 0.021 * legT), (carp, 0.0200 * legT, 0.022 * legT, 0.020 * legT)], 0.026, 22)
        S.both(elbow + B3(-0.052 * legT, 0.018), (0.015 * legT, 0.018 * legT, 0.024 * legT), 0.022)
        S.both(carp + B3(0.003, 0.004), (0.0215 * legT, 0.0225 * legT, 0.030 * legT), 0.012)
        S.limb([(carp + B3(0, -0.01), 0.0165 * legT, 0.0170 * legT, 0.0190 * legT), (lerp(carp, ffet, 0.5), 0.0140 * legT, 0.0140 * legT, 0.0175 * legT), (ffet, 0.0175 * legT, 0.0180 * legT, 0.0190 * legT)], 0.012, 14)
    # Feet.
    clawed = []
    for f, t, hind in ((fet, toe, True), (ffet, ftoe, False)):
        k = q["foot"]
        if q["columns"]:
            S.limb([(v3(f[0], f[1], 0.12), 0.040 * legT, 0.044 * legT, 0.044 * legT), (v3(f[0], f[1] + 0.006, 0.045), 0.044 * legT, 0.049 * legT, 0.046 * legT), (v3(f[0], f[1] + 0.008, -0.03), 0.047 * legT, 0.053 * legT, 0.048 * legT)], 0.012, 10)
        elif q["paws"]:
            wide = 0.030 * legT * k ** 0.6
            back = hock if q["flat"] and hind else f
            if q["flat"] and hind:
                S.limb([(v3(f[0], hock[1] + 0.012, 0.034), 0.026 * legT, 0.030, 0.030), (v3(f[0], lerp(hock[1], f[1], 0.6), 0.032), 0.030 * legT, 0.030, 0.034), (v3(f[0], f[1] + 0.02, 0.030), 0.034 * legT, 0.028, 0.032)], 0.016, 14)
            S.both((f[0], f[1] + 0.024 * k, 0.026 * k ** 0.5), (wide * 0.98, 0.036 * k, 0.026 * k ** 0.5), 0.016)
            for i, a in enumerate((-1.0, -0.36, 0.36, 1.0)):
                ahead = (0.052 if abs(a) > 0.5 else 0.068) * k
                r = wide * 0.31
                x = f[0] + a * wide * 0.72
                S.limb([(v3(f[0] + a * wide * 0.55, f[1] + ahead * 0.45, 0.034 * k ** 0.5), r, r, r), (v3(x, f[1] + ahead * 0.92, 0.027 * k ** 0.5), r * 1.06, r, r), (v3(x * 1.0, f[1] + ahead * 1.16, r * 0.80), r * 0.98, r * 0.9, r * 0.9)], fine * 0.8, 9)
                clawed.append((v3(x, f[1] + ahead * 1.16 + r * 0.6, r * 1.15), v3(a * 0.12, 1, 0.05), hind))
        else:
            S.both(f + B3(-0.004, 0.0), (0.0200 * legT, 0.0225 * legT, 0.0225 * legT), 0.012)
            S.limb([(f + B3(0.002, -0.004), 0.0165 * legT, 0.0170 * legT, 0.0180 * legT), (v3(f[0], f[1] + 0.032 * k ** 0.5, 0.050 * k ** 0.4), 0.0180 * legT * k ** 0.5, 0.0185 * legT, 0.0200 * legT)], 0.010, 9)
            if q["hoofs"] == 2:
                S.both((f[0] + 0.007 * legT, f[1] - 0.026 * legT, f[2] - 0.022), (0.0065 * legT, 0.0070 * legT, 0.0110 * legT), fine)

    # The neck, deep at its root, with the line of the muscle that turns the head and the windpipe under it.
    base = v3(0, 0.37 * L, 1 - 0.36 * D)
    bow = v3(0, way[2], -way[1]) * 0.05 * q["neck"] * q["neck_bow"]
    n1, n2 = base * 0.66 + poll * 0.34 + bow, base * 0.33 + poll * 0.67 + bow * 0.6
    r0, r1, nw = q["neck_r"], q["neck_r1"], q["neck_wide"]
    S.tube([(0, 0.25 * L, 1 - 0.42 * D, r0 * 0.80, min(r0 * 1.30, top(0.25 * L) - (1 - 0.42 * D) - 0.035), r0 * 1.25), (*base, r0 * nw * 1.03, r0 * 1.15, r0 * 1.25), (*n1, lerp(r0, r1, 0.45) * nw, lerp(r0, r1, 0.42), lerp(r0, r1, 0.42) * q["throat"]), (*n2, lerp(r0, r1, 0.8) * nw, lerp(r0, r1, 0.8), lerp(r0, r1, 0.8) * q["throat"]), (*poll, r1 * nw, r1 * 0.90, r1 * 0.95)], 0.055, 28)
    under = v3(0, way[2], -way[1])
    if q["neck"] > 0.25 and not q["bare"]:
        S.tube([(r0 * nw * 0.30, 0.36 * L, 1 - 0.56 * D, 0.020, 0.030, 0.030), (*(n1 + under * r0 * 0.40 + v3(lerp(r0, r1, 0.4) * nw * 0.62, 0, 0)), 0.018, 0.020, 0.020), (*(n2 + under * r1 * 0.20 + v3(r1 * nw * 0.72, 0, 0)), 0.014, 0.016, 0.016)], 0.045, 20)

    hl, sk = q["head"], q["skull"]
    m0 = wh.measure(q["face_of"], sk, hl, poll, hw, over, q["eye"])
    wh.carve(S, m0, 1.4 * close, q["head_down"])
    wh.seat(S, m0)
    at, eye, er, e, mz, mh, tip = m0.at, m0.eye, m0.er, m0.eye_u / 0.90, m0.mz, m0.mh, m0.tip

    # The tail.
    tb = v3(0, -0.480 * L, top(-0.45 * L) - 0.10 * D)
    ta = math.radians(-72 + q["tail_up"])
    tw = v3(0, -math.cos(ta), math.sin(ta))
    t1, t2 = tb + tw * q["tail"] * 0.5 + v3(0, -0.02, 0), tb + tw * q["tail"] + v3(0, 0.10 * q["tail"] * (1 if q["tail_up"] > 60 else 0), 0.35 * q["tail"] * (q["tail_up"] > 100))
    tr = q["tail_r"]
    if q["bushy"] > 0:
        S.tube([(*(p), r, r, r) for p, r in ((tb + v3(0, 0.05, 0), tr * 1.7), (lerp(tb, t1, 0.35), tr * 1.2), (lerp(tb, t1, 0.8), tr + q["bushy"] * 0.72), (lerp(t1, t2, 0.35), tr + q["bushy"]), (lerp(t1, t2, 0.75), tr + q["bushy"] * 0.66), (t2, 0.006))], 0.020, 26)
    else:
        S.tube([(*p, r, r, r) for p, r in ((tb + v3(0, 0.05, 0), tr * 2.0), (lerp(tb, t1, 0.5), tr * 1.25), (t1, tr), (lerp(t1, t2, 0.6), tr * 0.85 + q["tail_tuft"] * 0.35), (lerp(t1, t2, 0.85), tr * 0.7 + q["tail_tuft"] * 0.60), (t2, tr * 0.3 + q["tail_tuft"] * 0.12))], 0.018, 24)
    trunk_pts = None
    if q["trunk_long"]:
        tl = q["trunk_long"]
        nose_at = tip
        trunk_pts = [nose_at, nose_at + v3(0, 0.050, -0.20 * tl), nose_at + v3(0, 0.030, -0.58 * tl), nose_at + v3(0, 0.075, -tl)]
        S.tube([(*trunk_pts[0], mz * 1.05, mz * 1.05, mz * 1.0), (*trunk_pts[1], mz * 0.76, mz * 0.78, mz * 0.78), (*trunk_pts[2], mz * 0.50, mz * 0.52, mz * 0.52), (*trunk_pts[3], mz * 0.36, mz * 0.34, mz * 0.38)], 0.04, 26)
    geo = dict(S=S, q=q, L=L, D=D, W=W, y0=y0, y1=y1, top=top, low=low, half=half, base=base, n1=n1, n2=n2, poll=poll, way=way, under=under, hw=hw, over=over, at=at, sk=sk, mz=mz, mh=mh, hl=hl, eye=eye, er=er, fine=fine, tb=tb, t1=t1, t2=t2, elbow=elbow, carp=carp, stifle=stifle, hock=hock, hip=hip, leg_top=leg_top, e=e)
    if q["more"]:
        q["more"](**geo)
    S.floor(0.0)
    # To its own size: everything above was drawn with the withers 1 m up.
    S.grow(H)
    b.solid = S
    b.ease = 1
    R = lambda p: np.asarray(p, float) * H
    # Bones.
    b.bone("Body", R((0, 0, 1 - 0.5 * D)), R((0, -0.10 * L, 1 - 0.5 * D)), None, W * H * 1.1, W * H * 1.1)
    b.bone("Hips", R((0, -0.14 * L, 1 - 0.42 * D)), R((0, -0.46 * L, 1 - 0.36 * D)), "Body", W * H * 1.1, W * H * 0.9)
    b.bone("Chest", R((0, 0.08 * L, 1 - 0.5 * D)), R((0, 0.36 * L, 1 - 0.46 * D)), "Body", W * H * 1.15, W * H * 0.95)
    b.bone("Neck1", R(base), R(n1), "Chest", r0 * H * 1.05, lerp(r0, r1, 0.4) * H)
    b.bone("Neck2", R(n1), R(poll), "Neck1", lerp(r0, r1, 0.4) * H, r1 * H)
    b.bone("Head", R(poll), R(at(0, 1.0, -sk * 0.2)), "Neck2", sk * H, mz * H)
    b.bone("Tail1", R(tb), R(t1), "Hips", tr * 1.8 * H, (tr + q["bushy"]) * H)
    b.bone("Tail2", R(t1), R(t2), "Tail1", (tr + q["bushy"]) * H, (tr + q["bushy"] * 0.7 + q["tail_tuft"] * 0.6) * H)
    if q["trunk_long"]:
        b.bone("Trunk1", R(trunk_pts[0]), R(trunk_pts[2]), "Head", mz * 0.8 * H, mz * 0.5 * H)
        b.bone("Trunk2", R(trunk_pts[2]), R(trunk_pts[3]), "Trunk1", mz * 0.5 * H, mz * 0.4 * H)
    ear_root = at(sk * 0.66, q["ear_at"], sk * q["ear_low"])
    ear_tip = ear_root + unit(v3(q["ear_out"], -q["ear_back"], q["ear_up"])) * q["ear"]
    b.pair("Ear", R(ear_root), R(ear_tip), "Head", q["ear_w"] * H * 0.5, q["ear_w"] * H * 0.3, False)
    lt = legT * H
    b.pair("HindUp", R(hip), R(stifle), "Hips", W * 0.8 * H, 0.055 * lt, False)
    b.pair("HindMid", R(stifle), R(hock), "HindUp", 0.055 * lt, 0.028 * lt)
    b.pair("HindLow", R(hock), R(fet), "HindMid", 0.028 * lt, 0.022 * lt)
    b.pair("HindFoot", R(fet), R(toe), "HindLow", 0.026 * lt, 0.036 * lt)
    b.pair("ForeUp", R(shoulder), R(elbow), "Chest", W * 0.6 * H, 0.045 * lt, False)
    b.pair("ForeMid", R(elbow), R(carp), "ForeUp", 0.045 * lt, 0.026 * lt)
    b.pair("ForeLow", R(carp), R(ffet), "ForeMid", 0.026 * lt, 0.021 * lt)
    b.pair("ForeFoot", R(ffet), R(ftoe), "ForeLow", 0.025 * lt, 0.036 * lt)
    b.meta_bend = {"Fore": 1, "Hind": -1}
    b.stiff_to = "Head"         # the skull is one piece, however short the neck
    trunk_away = (lambda p: 1 - st(0.0, 0.03, (trunk_pts[0] - v3(0, 0, 0.03))[2] - p[:, 2] / H) * (p[:, 1] / H > trunk_pts[0][1] - 0.06)) if q["trunk_long"] else (lambda p: 1.0)
    b.stiff = lambda p: st(-0.02, 0.14, (p / H - poll) @ hw / hl) * st(sk * 1.9, sk * 1.5, np.linalg.norm((p / H - poll) - ((p / H - poll) @ hw)[:, None] * hw, axis=1)) * trunk_away(p)

    def in_head_of(c):
        u = (c - poll) @ hw / hl
        side = np.linalg.norm((c - poll) - ((c - poll) @ hw)[:, None] * hw, axis=1)
        return u, st(-0.10, 0.04, u) * st(1.65, 1.45, u) * st(sk * 2.1, sk * 1.7, side)

    def spare(p):
        c = p / H
        u, inside = in_head_of(c)
        feet = st(0.14, 0.05, c[:, 2])
        joints = np.zeros(len(p))
        for j in (hock, carp, fet, ffet):
            joints = np.maximum(joints, st(0.085, 0.045, np.linalg.norm(np.abs(c) * v3(1, 0, 0) + c * v3(0, 1, 1) - j, axis=1)))
        near_eye = st(er * 4, er * 2.2, np.linalg.norm(np.abs(c) * v3(1, 0, 0) + c * v3(0, 1, 1) - eye, axis=1))
        end = inside * st(m0.corner - 0.05, m0.corner + 0.10, u)
        return np.clip(np.maximum.reduce([inside * 0.80, 0.95 * end, near_eye, 0.85 * feet * (1 if q["paws"] else 0.5), 0.50 * joints]), 0, 1)
    b.keep = spare
    b.hard = lambda p, n: np.zeros(len(p))

    # Its coat: dark above and pale below, dark points, and a face of its own.
    def paint(p, n):
        c = p / H
        z, y, x = c[:, 2], c[:, 1], np.abs(c[:, 0])
        rag = 0.030 * el.fbm(c * 7.0, 4, 3)
        fine_rag = 0.012 * el.fbm(c * 24.0, 8, 2)
        back, flank, belly, dark = (np.array(q[k]) for k in ("back", "flank", "belly", "dark"))
        hi, lo = np.interp(y, ys, [r[2] + r[4] for r in rows]), np.interp(y, ys, [r[2] - r[5] for r in rows])
        deep = np.clip((z - lo) / np.maximum(hi - lo, 1e-3), -1, 1.4)          # 0 at the belly's line, 1 at the back's
        over_back = st(0.52, 0.94, deep + rag * 2.4) * (0.35 + 0.65 * st(-0.1, 0.75, n[:, 2]))
        rgb = el.mix(flank, back, over_back)
        in_trunk = st(0.47 * L, 0.38 * L, y) * st(-0.52 * L, -0.42 * L, y)
        line = q["belly_line"]
        under_it = st(line + q["belly_soft"], line - q["belly_soft"], deep + rag * 1.6) * in_trunk * (z > leg_top - 0.10)
        # The outside of the thigh and the shoulder keeps the colour of the flank.
        limbs = np.maximum(st(-0.11 * L, -0.19 * L, y), st(0.14 * L, 0.21 * L, y) * st(0.42 * L, 0.36 * L, y)) * st(-0.25, 0.25, n[:, 0] * np.sign(c[:, 0]))
        under_it = under_it * (1 - limbs * (not q["bare"]))
        rgb = el.mix(rgb, belly, under_it)
        rgb = el.mix(rgb, dark, q["stripe"] * st(0.045, 0.010, x + fine_rag) * (z > 1 - 0.25 * D) * (y < 0.42 * L))
        lg = np.array(q["legs"]) if q["legs"] is not None else flank * 0.9
        rgb = el.mix(rgb, lg, st(leg_top + 0.06, leg_top - 0.12, z + rag))
        inner = st(-0.15, -0.65, n[:, 0] * np.sign(c[:, 0])) * (z < leg_top + 0.10) * (z > 0.10)      # the inside of the legs is paler
        rgb = el.mix(rgb, el.mix(lg, belly, 0.7), 0.60 * inner * (not q["bare"]))
        if q["sock"]:
            rgb = el.mix(rgb, dark if q["sock"] > 0 else belly, abs(q["sock"]) * st(0.36, 0.22, z + rag))
        u, inside = in_head_of(c)
        vv = (c - poll) @ over
        neck_t = st(0.42 * L, 0.54 * L, y) * (z > leg_top + 0.05) * (1 - inside)
        rgb = el.mix(rgb, back, 0.45 * neck_t * st(0.2, 0.9, n[:, 2] - 0.4 * n[:, 1]))
        rgb = el.mix(rgb, belly, q["throat_pale"] * neck_t * st(0.15, 0.85, n[:, 1] * way[2] - n[:, 2] * way[1] + rag * 4))
        fc = np.array(q["face"]) if q["face"] is not None else flank
        t = (u - e) / (1 - e)
        rgb = el.mix(rgb, fc, inside)
        rgb = el.mix(rgb, fc * 0.52 + dark * 0.25, inside * 0.55 * st(-0.25, 0.25, t) * st(mz * 0.9, mz * 0.35, x) * st(0.2, 0.8, n @ over))       # the bridge of the nose
        rgb = el.mix(rgb, belly, 0.80 * inside * st(-sk * 0.30, -sk * 0.70, vv + rag * 0.4))
        if q["muzzle_pale"]:
            rgb = el.mix(rgb, belly, q["muzzle_pale"] * inside * st(0.45, 0.75, t + rag * 3))
        if q["face_mask"] > 0:
            rgb = el.mix(rgb, dark, q["face_mask"] * inside * st(sk * 0.78, sk * 0.34, x + fine_rag) * st(-0.5, 0.0, t) * (vv > -sk * 0.4))
        if q["face_mask"] < 0:
            rgb = el.mix(rgb, belly, -q["face_mask"] * inside * st(sk * 0.52, sk * 0.18, x + fine_rag) * (vv > -sk * 0.2))
        off = np.stack([x - eye[0], y - eye[1], z - eye[2]], 1)
        ring = np.linalg.norm(off, axis=1)
        far = np.linalg.norm(c - tb, axis=1) / max(q["tail"], 1e-3)
        tail_t = st(-0.50 * L, -0.54 * L, y) * (z > 0.25) * (x < 0.10) * (x < 0.022 + tr + q["bushy"] * 1.3 + q["tail_tuft"])
        if q["marks"]:
            rgb = q["marks"](rgb=rgb, c=c, n=n, x=x, y=y, z=z, u=u, t=t, vv=vv, inside=inside, deep=deep, rag=rag, fine_rag=fine_rag, neck_t=neck_t, tail_t=tail_t, far=far, ring=ring, belly=belly, dark=dark, back=back, flank=flank, **{k: geo[k] for k in ("L", "D", "W", "sk", "mz", "er", "leg_top", "y0", "y1", "eye", "tb")})
        if q["eye_ring"]:
            rgb = el.mix(rgb, belly, q["eye_ring"] * inside * st(er * 3.4, er * 2.6, ring))
        rgb = el.mix(rgb, dark, inside * q["eye_line"] * st(er * 2.3, er * 1.5, ring))
        rgb = el.mix(rgb, dark, inside * 0.8 * q["eye_line"] * st(er * 0.9, er * 0.35, np.abs(off @ over + er * 0.55 + 0.45 * (off @ hw))) * st(0, er, off @ hw) * st(er * 4.6, er * 2.2, off @ hw))      # the corner of the eye runs down the face
        xyz = np.stack([x, y, z], 1)
        hu, hv = u, vv / sk
        lip = hv - np.interp(hu, [p0[0] for p0 in m0.line][::-1], [p0[1] for p0 in m0.line][::-1])
        on_lip = inside * st(m0.corner - 0.02, m0.corner + 0.02, hu)
        rgb = el.mix(rgb, dark, on_lip * q["lip_dark"] * st(0.13, 0.03, np.abs(lip + 0.02)))
        bare_end = np.zeros(len(p))
        if m0.nose in ("horse", "camel"):          # the soft end of the snout, and the openings in it
            bare_end = inside * st(0.70, 0.90, hu + 0.05 * hv + rag * 2)
            rgb = el.mix(rgb, np.array(q["nose"]), q["velvet"] * bare_end)
        if m0.nose in ("horse", "camel", "hippo"):
            un, vn = m0.nose_u, m0.nose_v
            hole = np.hypot((hu - un) * hl / sk / (m0.nose_size[0] * 1.15), (hv - vn - (0.10 if m0.nose == "hippo" else 0)) / (m0.nose_size[1] * 0.95))
            if m0.nose == "hippo":
                hole = np.hypot(hole * 0.9, np.maximum(np.abs(x / sk - 0.48) - 0.09, 0) / 0.05)
            rgb = el.mix(rgb, np.array((0.012, 0.008, 0.007)), inside * 0.92 * st(1.15, 0.65, hole) * (1.0 if m0.nose == "hippo" else (n[:, 0] * np.sign(c[:, 0]) > -0.8)))
        elif m0.nose != "trunk":                   # (under the nose's own shell: what is left of it far off)
            wn, hn = m0.nose_size
            pad = np.linalg.norm(np.stack([x, (xyz - tip) @ hw, (xyz - tip) @ over], 1) / (np.array((wn, wn, hn)) * sk), axis=1)
            rgb = el.mix(rgb, np.array(q["nose"]), inside * st(1.15, 0.95, pad))
            if m0.pads:                            # the line from the nose down to the lips
                rgb = el.mix(rgb, dark, 0.75 * inside * st(0.055, 0.020, x / sk) * st(m0.nose_v, m0.nose_v - 0.10, hv) * (n @ hw > 0.2) * (hu > 0.80) * (lip > -0.05))
        if q["rump_pale"] > 0:
            rgb = el.mix(rgb, belly, q["rump_pale"] * st(-0.445 * L, -0.480 * L, y + 0.10 * (z - 0.8) + fine_rag) * (z > leg_top + 0.05) * (x < W * 0.85))
        if q["tail_tuft"] > 0.02 or q["bushy"] > 0:
            rgb = el.mix(rgb, dark, q["tail_dark"] * tail_t * st(0.62, 0.86, far + rag))
        foot_dark = st(0.050, 0.020, z) * (0.55 if q["paws"] else 0.8 if not q["bare"] else 0.25)
        rgb = el.mix(rgb, dark, foot_dark)
        kind = np.full(len(p), 0.0 if q["bare"] else 0.5)
        grain = 0.88 + 0.13 * el.fbm(c * v3(30.0, 11.0, 24.0), 12, 3) + 0.07 * el.fbm(c * 5.0, 21, 2)
        rgb = rgb * (1 + (grain - 1) * (1 - 0.45 * inside))[:, None]
        pat = (1 - inside * 0.80) * st(0.06, 0.20, z) * (1 - 0.92 * under_it) * (1 - 0.7 * inner)
        hair = np.clip(np.full(len(p), q["hairy"]), 0, 1) * (1 - 0.75 * inside) * (1 - 0.8 * bare_end) * (1 - 0.5 * st(0.30, 0.15, z))
        return rgb, kind, pat, hair

    b.paint = paint

    def eyes(lod):
        if lod == 2:
            return []
        out = []
        dark = np.array(q["dark"])
        for s in (1, -1):
            v, f, c, n = wh.eyeball(m0, H, q["iris"], lod, s)
            out.append((v, f, c, 1.0, 0, 0, "Head", {"sky": 0.9, "nor": n}))
            v, f, far, high = wh.lids(m0, H, lod, s)
            n = normals(v, f)
            n = unit(el.mix(n, np.broadcast_to(m0.look * v3(s, 1, 1), n.shape), 0.85 * st(0.55, 0.95, far)))          # it runs out into the skin about it
            c = paint(v, n)[0]
            c = c * (1 - 0.40 * np.exp(-((far - 0.80) / 0.10) ** 2) * (0.35 + 0.65 * high))[:, None]                # the crease
            c = el.mix(c, dark * 0.55, np.maximum(st(0.22, 0.10, far), q["eye_line"] * st(0.62, 0.35, far)))
            out.append((v, f, c, np.where(far < 0.05, 0.93, 0.0 if q["bare"] else 0.5), 0, 0.1, "Head", {"nor": n, "sky": 1 - 0.35 * (far > 0.95)}))
            if m0.lashes and lod == 0:
                v, f = wh.lashes(m0, H, s)
                out.append((v, f, dark * 0.35, 0.5, 0, 0, "Head", {"sky": 0.8}))
            if m0.whiskers and lod == 0:
                v, f = wh.whiskers(m0, H, s)
                out.append((v, f, np.array((0.55, 0.52, 0.47)), 0.5, 0, 0, "Head", {"sky": 1.0}))
        return out

    ends = wh.nose(m0, lambda tris, whole: skin_of(SimpleNamespace(keep=None), tris, whole))

    def snout(lod):
        if ends is None or lod == 2:
            return []
        p, f, hole = ends[lod]
        v = R(tip + (p[:, :1] * v3(1, 0, 0) + p[:, 1:2] * hw + p[:, 2:] * over) * sk)
        n = normals(v, f)
        c = np.array(q["nose"]) * (0.85 + 0.35 * st(-0.3, 0.8, n @ over))[:, None]
        return [(v, f, el.mix(c, np.array((0.006, 0.004, 0.004)), 0.94 * hole), (0.945 - 0.145 * hole) * (m0.nose != "monkey"), 0, 0, "Head", {"nor": n, "sky": 1 - 0.75 * hole})]

    def ears(lod):
        v, f, al, ac, inn = ear(R(ear_root - unit(ear_tip - ear_root) * q["ear"] * 0.10), R(ear_tip), q["ear_w"] * H, q["ear_front"], q["ear_shape"], lod, q["ear_cup"], q["ear_drop"])
        flank = np.array(q["flank"] if q["face"] is None else q["face"]) * 0.82
        skin = el.mix(np.array(q["ear_in"]), np.array(q["ear_in"]) * 0.60, st(0.60, 0.0, al))
        inner = el.mix(skin, np.array(q["belly"]) * 0.85, st(0.45, 0.85, ac) * 0.8)
        c = np.where(inn[:, None] > 0.5, inner, el.mix(flank, np.array(q["dark"]), q["ear_tip"] * st(0.55, 1.0, al)))
        sky = np.where(inn > 0.5, 0.60 + 0.4 * al, 1.0)
        mv, mf = mirror((v, f))
        extra = {"hard": True, "sky": sky}
        return [(v, f, c, 0.0 if q["bare"] else 0.5, 0, 0.25, "Ear_L", extra), (mv, mf, c, 0.0 if q["bare"] else 0.5, 0, 0.25, "Ear_R", extra)]

    def feet(lod):
        out = []
        both = lambda v, f, c, who: out.extend([(v, f, c, 0.8, 0, 0, who + "_L", {"hard": True}), (*mirror((v, f)), c, 0.8, 0, 0, who + "_R", {"hard": True})])
        hc = np.array(q["hoof"])
        if q["columns"]:
            if lod < 2:
                for f0, who in ((fet, "HindFoot"), (ffet, "ForeFoot")):
                    for ang in (-52, -18, 18, 52):          # toenails
                        dr = rot('z', ang) @ v3(0, 1, 0)
                        c0 = v3(f0[0], f0[1] + 0.008, 0.014) + dr * v3(0.0455, 0.0510, 0) * legT
                        v, f = ball((0, 0, 0), 1.0, (8, 6)[lod])
                        v = (v * v3(0.0125, 0.0060, 0.017) * legT) @ rot('z', ang).T + c0
                        both(R(v), f, hc, who)
        elif q["paws"]:
            if q["claws"] and lod < 2:
                for c0, w, hind in clawed:
                    v, f = claw(R(c0), w, q["claws"] * H * (0.75 if hind else 1.0), 0.0060 * legT * H * (1 + 4 * q["claws"]), 4 if lod == 0 else 3)
                    both(v, f, hc, "HindFoot" if hind else "ForeFoot")
        else:
            for f0, who in ((fet, "HindFoot"), (ffet, "ForeFoot")):
                k = q["foot"]
                r = 0.0225 * legT * k * (1.25 if q["hoofs"] == 1 else 1.0)
                v, f = hoof(R(v3(f0[0], f0[1] + 0.036 * k ** 0.5, 0)), r * 1.12 * H * (1.0 if q["hoofs"] == 1 else 1.0), r * 1.40 * H, 0.050 * H * k ** 0.4, q["hoofs"] == 2, lod)
                shade = 0.75 + 0.6 * st(0.0, 0.05 * H, v[:, 2])
                both(v, f, hc[None] * shade[:, None], who)
        return out

    b.extras += [eyes, snout, ears, feet]
    if q["horns"]:
        crown = lambda x, u, vv: np.array(at(x, u, vv))
        horn_c = np.array(q["horn"])

        def horns(lod):
            out = []
            sides, dens = ((9, 1.0), (5, 0.45), (3, 0.25))[lod]
            for path, rad, col in q["horns"](crown, sk):
                k = max(int(len(path) * dens), 3)
                pick = np.linspace(0, len(path) - 1, k)
                pp = np.stack([np.interp(pick, range(len(path)), np.array(path)[:, i]) for i in range(3)], 1)
                rr = np.interp(pick, range(len(rad)), rad)
                v, f, al = sweep(R(pp), rr * H, sides)
                base_c = horn_c if col is None else np.array(col)
                c = base_c[None, :] * (0.55 + 0.75 * al)[:, None]
                rib = np.interp(al, np.linspace(0, 1, k), rr / np.maximum(np.interp(pick, range(len(rad)), np.convolve(np.pad(np.asarray(rad, float), 2, mode="edge"), np.ones(5) / 5, "valid")), 1e-6))
                c = c * np.clip(1 + 3.0 * (rib - 1), 0.55, 1.25)[:, None]
                out.append((v, f, c, 0.8, 0, 0, "Head", {"hard": True, "sharp": 40.0}))
                mv, mf = mirror((v, f))
                out.append((mv, mf, c, 0.8, 0, 0, "Head", {"hard": True, "sharp": 40.0}))
            return out
        b.extras.append(horns)
    # Its long hair, by name: what part of it bears it.
    crest = lambda c, n: st(0.030, 0.012, np.abs(c[:, 0])) * st(0.35, 0.8, n @ -under)
    places = {
        "mane": lambda c, n: crest(c, n) * st(0.30 * L, 0.38 * L, c[:, 1]) * (st(0.10, -0.02, (c - poll) @ hw / hl)),
        "crest": lambda c, n: st(W * 0.32, W * 0.12, np.abs(c[:, 0])) * st(0.5, 0.9, n[:, 2]) * st(-0.42 * L, -0.25 * L, c[:, 1]) * (c[:, 2] > 1 - 0.35 * D) * (st(0.10, -0.02, (c - poll) @ hw / hl)),
        "ruff": lambda c, n: st(0.34 * L, 0.44 * L, c[:, 1]) * st(0.10, -0.12, (c - poll) @ hw / hl) * (c[:, 2] > leg_top + 0.10),
        "breast": lambda c, n: st(0.38 * L, 0.46 * L, c[:, 1]) * st(0.1, 0.6, n[:, 1] - 0.3 * n[:, 2]) * (c[:, 2] > leg_top) * st(0.10, -0.12, (c - poll) @ hw / hl),
        "skirt": lambda c, n: st(1 - 0.52 * D, 1 - 0.86 * D, c[:, 2]) * (c[:, 2] > leg_top - 0.03) * st(-0.50 * L, -0.40 * L, c[:, 1]) * st(0.52 * L, 0.44 * L, c[:, 1]),
        "coat": lambda c, n: (c[:, 2] > leg_top) * st(-0.52 * L, -0.44 * L, c[:, 1]) * st(0.10, -0.05, (c - poll) @ hw / hl),
        "britch": lambda c, n: st(-0.42 * L, -0.48 * L, c[:, 1]) * (c[:, 2] > leg_top + 0.02) * (c[:, 2] < 0.94),
        "tail": lambda c, n: st(-0.52 * L, -0.56 * L, c[:, 1]) * (np.abs(c[:, 0]) < 0.13) * st(0.15, 0.40, np.linalg.norm(c - tb, axis=1) / max(q["tail"], 1e-3)),
        "tuft": lambda c, n: st(-0.50 * L, -0.54 * L, c[:, 1]) * (np.abs(c[:, 0]) < 0.10) * st(0.62, 0.78, np.linalg.norm(c - tb, axis=1) / max(q["tail"], 1e-3)),
        "beard": lambda c, n: in_head_of(c)[1] * st(-sk * 0.55, -sk * 0.95, (c - poll) @ over) * st(0.0, 0.10, (c - poll) @ hw / hl) * st(0.95, 0.80, (c - poll) @ hw / hl) * st(0.030, 0.012, np.abs(c[:, 0])),
        "cheek": lambda c, n: in_head_of(c)[1] * st(e * 0.75, e * 0.35, (c - poll) @ hw / hl) * st(0.3, 0.7, np.abs(n[:, 0])) * st(sk * 0.3, -sk * 0.1, (c - poll) @ over),
        "fringe": lambda c, n: in_head_of(c)[1] * st(e * 0.62, e * 0.30, (c - poll) @ hw / hl) * st(0.5, 0.85, n @ over) * st(sk * 0.8, sk * 0.5, np.abs(c[:, 0])),
        "elbow": lambda c, n: st(leg_top + 0.10, leg_top, c[:, 2]) * (c[:, 2] > carp[2] + 0.04) * st(0.0, -0.5, n[:, 1]),
    }
    for spec in q["tufts"]:
        b.tufts.append({**spec, "where": (lambda f: lambda p, n: f(p / H, n))(places[spec["at"]])})
    b.meta["head"], b.meta["head_long"] = [float(v) for v in R(at(0, 0.50, -sk * 0.1))], hl * H
    b.meta["eye"], b.meta["down"] = [float(v) for v in R(eye)], q["head_down"]

    # Its paces.
    legs = ("HindL", "HindR", "ForeL", "ForeR")
    rest = {t: b.bones[b.at[t[:-1] + "Foot_" + t[-1]]][1].copy() for t in legs}
    leg_len = leg_top * H

    def frame(root_move=(0, 0, 0), pitch=0, body=0, hips=0, chest=0, neck1=0, neck2=0, head=0, yaw=0, tail=0, tail_side=0, ear=0, feet=None, upper=None, foot_turn=None, trunk=0, trunk2=0, roll=0, fold=None):
        ps = Pose(b)
        ps.turn("Body", pitch, roll, 0, root_move)
        ps.turn("Hips", hips)
        ps.turn("Chest", chest)
        ps.turn("Neck1", neck1, 0, yaw * 0.35)
        ps.turn("Neck2", neck2, 0, yaw * 0.40)
        ps.turn("Head", head, 0, yaw * 0.25)
        ps.turn("Tail1", tail, 0, tail_side)
        ps.turn("Tail2", tail * 0.5, 0, tail_side * 1.2)
        ps.turn("Ear_L", 0, 0, ear)
        ps.turn("Ear_R", 0, 0, -ear * 0.6)
        if q["trunk_long"]:
            ps.turn("Trunk1", trunk)
            ps.turn("Trunk2", trunk2)
        ps.solve("Ear_R")
        for t in legs:
            if fold:
                fold_leg(ps, t, *fold[t])
                continue
            pose_leg(ps, t, feet[t] if feet else rest[t], (upper or {}).get(t, 0.0), (foot_turn or {}).get(t, 0.0))
        ps.solve()
        return ps.m

    mouth = R(at(0, 0.98, -sk * 0.5))

    def mouth_z(**a):
        ps = Pose(b)
        ps.turn("Chest", a.get("chest", 0))
        ps.turn("Neck1", a["neck1"])
        ps.turn("Neck2", a["neck2"])
        ps.turn("Head", a["head"])
        ps.solve("Head")
        return on(ps.m["Head"], mouth)[2]

    # The neck comes down from its root and the head keeps its muzzle ahead of the feet; what is still
    # wanting the forequarters give.
    graze = dict(chest=0.0, neck1=0.0, neck2=0.0, head=0.0)
    if q["feed"] == "ground":
        line_of = poll - base
        stands = math.degrees(math.atan2(line_of[2], line_of[1]))
        for k in range(0, 141):
            t = min(k / 100.0, 1.0)
            turn = ((-74 if not q["paws"] else -56) - stands) * t
            graze = dict(chest=-0.45 * max(k - 100, 0), neck1=turn * 0.74, neck2=turn * 0.26, head=(-62 + q["head_down"]) * t - turn)
            if mouth_z(**graze) < 0.05 * H:
                break
    sin = lambda t: math.sin(t * math.tau)

    def idle(t):
        return frame((0, 0, 0.004 * H * sin(t * 2)), chest=0.5 * sin(t * 2), neck1=2.0 * sin(t), neck2=-1.5 * sin(t + 0.1), head=2.5 * sin(t * 2 + 0.3), yaw=16 * math.sin(t * math.tau) ** 3, tail_side=16 * sin(t * 3), ear=14 * max(sin(t * 4 + 0.2), 0),
                     trunk=6 * sin(t), trunk2=10 * sin(t + 0.2))

    def feed(t):
        if q["feed"] == "ground":
            nib = 2.2 * sin(t * 6)
            return frame((0, 0, 0), chest=graze["chest"], neck1=graze["neck1"] + nib * 0.5, neck2=graze["neck2"] + nib * 0.5, head=graze["head"] - nib, yaw=11 * sin(t), tail_side=18 * sin(t * 3), ear=10 * sin(t * 5))
        if q["feed"] == "trunk":
            lift = max(sin(t), 0)
            return frame((0, 0, 0), neck1=-4 + 3 * sin(t * 2), head=-6 + 8 * lift, trunk=-18 + 40 * lift, trunk2=20 + 95 * lift, tail_side=14 * sin(t * 2), ear=26 * max(sin(t * 3), 0))
        return frame((0, 0, 0), neck1=5 + 3 * sin(t), neck2=4 + 2 * sin(t * 2), head=8 + 5 * sin(t * 6), yaw=20 * sin(t), tail_side=12 * sin(t * 2), ear=10 * sin(t * 5))

    def gait(phases, duty, travel, lift, bob, sway, nod, lean=0.0, spine=0.0, drop=0.0):
        def pose(t):
            feet, up, turn = {}, {}, {}
            for leg in legs:
                dy, dz, fold = step_path(t + phases[leg], duty, travel, lift)
                feet[leg] = rest[leg] + v3(0, dy, dz)
                up[leg] = math.degrees(math.atan2(dy, leg_len)) * (0.55 if leg[0] == "H" else 0.45)
                turn[leg] = -fold * (48 if leg[0] == "H" else 62) * (0.4 if q["columns"] else 1.0)
            z = -drop * H + bob * H * sin(2 * t if spine == 0 else t + 0.12)
            sp = spine * sin(t + 0.05)
            return frame((sway * H * sin(t), 0, z), pitch=lean * sin(t + 0.30), hips=-sp, chest=sp * 0.6, neck1=nod * sin(2 * t if spine == 0 else t + 0.55), neck2=-0.6 * nod * sin(2 * t if spine == 0 else t + 0.6), head=-0.4 * nod * sin(2 * t if spine == 0 else t + 0.5),
                         tail=-12 if spine else 0, tail_side=10 * sin(t), feet=feet, upper=up, foot_turn=turn, trunk=5 * sin(t), trunk2=8 * sin(t + 0.2))
        return pose

    walk_t = 0.62 * leg_len * q["stride"] / 0.72
    walk = gait({"HindL": 0.0, "ForeL": 0.75, "HindR": 0.5, "ForeR": 0.25}, 0.62, walk_t, 0.11 * leg_len, 0.008, 0.008, 2.4, drop=0.012)
    if q["run_kind"] == "gallop":
        run_t = 1.02 * leg_len
        run = gait({"HindL": 0.0, "HindR": 0.92, "ForeL": 0.52, "ForeR": 0.42}, 0.30, run_t, 0.30 * leg_len, 0.040, 0.0, 6.0, lean=5.0, spine=9.0 * q["run"] / 1.35, drop=0.05)
        run_d, run_s = 0.30, 0.52
    elif q["run_kind"] == "bound":
        run_t = 1.15 * leg_len
        run = gait({"HindL": 0.0, "HindR": 0.98, "ForeL": 0.50, "ForeR": 0.44}, 0.26, run_t, 0.42 * leg_len, 0.11, 0.0, 5.0, lean=11.0, spine=20.0, drop=0.05)
        run_d, run_s = 0.26, 0.42
    else:                   # the heaviest never leave the ground
        run_t = 0.80 * leg_len
        run = gait({"HindL": 0.0, "ForeL": 0.72, "HindR": 0.5, "ForeR": 0.22}, 0.52, run_t, 0.15 * leg_len, 0.012, 0.010, 3.0, drop=0.03)
        run_d, run_s = 0.52, 0.85

    sink = (low(0.05 * L) - 0.012) * H

    def lie(t):
        if q["trunk_long"]:          # it sleeps on its feet
            return frame((0, 0, 0.003 * H * sin(t * 2)), neck1=-7 + sin(t), head=-6, trunk=4 + 3 * sin(t), trunk2=-6 + 4 * sin(t + 0.1), tail_side=8 * sin(t * 2), ear=24 * max(sin(t * 3), 0))
        fore = (30, 4, 2, 0) if q["paws"] else (30, -8, 186, 186)
        fold = {leg: ((44, 208, -4, 0) if leg[0] == "H" else fore) for leg in legs}
        return frame((0, 0, -sink + 0.004 * H * sin(t * 2)), neck1=-4 + 2 * sin(t), neck2=3 * sin(t + 0.2), head=2 * sin(t * 2), yaw=14 * sin(t), tail=-max(58 - q["tail_up"], 0), tail_side=22 + 6 * sin(t * 2), ear=14 * max(sin(t * 4), 0), fold=fold)

    slow = math.sqrt(max(H, 0.15))
    b.clips = {"idle": dict(seconds=5.0, pose=idle), "feed": dict(seconds=5.5, pose=feed), "walk": dict(seconds=1.15 * slow, pose=walk, stride=walk_t / 0.62),
               "run": dict(seconds=run_s * slow, pose=run, stride=run_t / run_d), "rest": dict(seconds=6.0, pose=lie)}
    b.meta = {"pattern": q["pattern"], "pat_col": list(q["pat_col"]), "pat_scale": q["pat_scale"] / H, "bare": bool(q["bare"]), "body": "quad", "cover": "hide" if q["bare"] else "fur", **b.meta}
    return b


# --- The species --------------------------------------------------------------------------------------------

def curve(points, n=22):
    return [tuple(p) for p in ea.spline(np.array(points, float), n)]


def taper(r, n=22, tip=0.12, p=0.7):
    return [r * (tip + (1 - tip) * (1 - i / (n - 1)) ** p) for i in range(n)]


def ridged(r, n=40, rings=11, deep=0.14, tip=0.12):
    return [r * (tip + (1 - tip) * (1 - i / (n - 1)) ** 0.7) * (1 - deep * math.cos(i / (n - 1) * rings * math.tau) * (i < n * 0.75)) for i in range(n)]


def horns_back(long, r, wide=0.35, curl=1.0):
    def f(at, sk):
        p = at(sk * 0.42, 0.08, sk * 0.56)
        pts = [p, p + v3(0.10 * wide, -0.02, 0.32) * long, p + v3(0.30 * wide, -0.26, 0.55) * long, p + v3(0.62 * wide, -0.62 * curl, 0.50) * long, p + v3(0.95 * wide, -0.86 * curl, 0.22) * long]
        return [(curve(pts, 40), ridged(r), None)]
    return f


def horns_lyre(long, r):
    def f(at, sk):
        p = at(sk * 0.34, 0.06, sk * 0.66)
        pts = [p, p + v3(0.10, -0.12, 0.28) * long, p + v3(0.30, -0.30, 0.55) * long, p + v3(0.30, -0.34, 0.82) * long, p + v3(0.10, -0.22, 1.05) * long]
        return [(curve(pts, 40), ridged(r, rings=13), None)]
    return f


def horns_ox(long, r):
    """Out from the poll, forward, and up at the ends."""
    def f(at, sk):
        p = at(sk * 0.60, 0.00, sk * 0.70)
        pts = [p - v3(sk * 0.35, 0, 0), p + v3(0.40, 0.00, 0.10) * long, p + v3(0.78, 0.34, 0.10) * long, p + v3(0.86, 0.78, 0.30) * long, p + v3(0.66, 0.98, 0.74) * long]
        return [(curve(pts, 26), taper(r, 26, 0.10, 0.75), None)]
    return f


def horns_boss(long, r):
    def f(at, sk):
        p = at(sk * 0.10, 0.02, sk * 0.92)
        pts = [p, p + v3(0.45, -0.02, -0.10) * long, p + v3(0.72, 0.04, -0.58) * long, p + v3(0.92, 0.22, -0.72) * long, p + v3(1.05, 0.40, -0.38) * long]
        return [(curve(pts, 26), taper(r, 26, 0.10, 0.9), None)]
    return f


ANTLER = (0.26, 0.180, 0.110)


def antlers(long, r):
    """A hart's: a beam that sweeps back and out, then up, with tines in front and a crown of three."""
    def f(at, sk):
        p = at(sk * 0.46, 0.05, sk * 0.80)
        beam = curve([p, p + v3(0.16, -0.16, 0.14) * long, p + v3(0.42, -0.36, 0.42) * long, p + v3(0.54, -0.34, 0.74) * long, p + v3(0.46, -0.16, 1.02) * long], 26)
        out = [(beam, taper(r, 26, 0.34, 0.8), ANTLER)]
        for i, l, w in ((2, 0.36, v3(0.10, 0.92, 0.10)), (6, 0.24, v3(0.22, 0.80, 0.22)), (13, 0.30, v3(0.10, 0.85, 0.40)), (20, 0.24, v3(0.30, 0.10, 0.95)), (21, 0.22, v3(-0.25, 0.55, 0.80))):
            o = np.array(beam[i])
            l *= long
            out.append((curve([o, o + (w * 0.55 - v3(0, 0, 0.10)) * l, o + (w + v3(0, 0, 0.42)) * l], 9), taper(r * (0.78 - 0.012 * i), 9, 0.12, 0.8), ANTLER))
        return out
    return f


def antlers_snow(long, r, full=1.0):
    """A snow deer's: a long bow back and forward again, a shovel over the brow, a spread hand at the top."""
    def f(at, sk):
        p = at(sk * 0.40, 0.05, sk * 0.82)
        beam = curve([p, p + v3(0.16, -0.30, 0.18) * long, p + v3(0.36, -0.52, 0.52) * long, p + v3(0.42, -0.34, 0.86) * long, p + v3(0.32, 0.02, 1.06) * long], 26)
        out = [(beam, taper(r, 26, 0.45, 0.6), ANTLER)]
        for i, l, w in ((1, 0.34, v3(-0.10, 0.95, 0.10)), (4, 0.28, v3(0.12, 0.90, 0.35)), (12, 0.13, v3(0.05, -0.85, 0.40)), (18, 0.24, v3(0.05, -0.35, 0.95)), (21, 0.26, v3(0.02, -0.05, 1.0)), (24, 0.22, v3(-0.05, 0.40, 0.90)))[: 6 if full >= 1 else 4]:
            o = np.array(beam[i])
            l *= long
            out.append((curve([o, o + (w * 0.55 - v3(0, 0, 0.06)) * l, o + (w + v3(0, 0, 0.30)) * l], 9), taper(r * (0.80 - 0.010 * i), 9, 0.14, 0.8), ANTLER))
            if i == 1:           # the shovel's blades
                e = np.array(out[-1][0][-1])
                out.append((curve([o + w * 0.55 * l, lerp(o + w * 0.6 * l, e, 0.6) + v3(0, 0.02, 0.05) * long, e + v3(0, 0.01, 0.12) * long], 7), taper(r * 0.6, 7, 0.14), ANTLER))
        return out
    return f


def ossicones(long, r):
    def f(at, sk):
        out = []
        for u, l, x in ((0.02, 1.0, 0.42), (0.20, 0.62, 0.30)):
            p = at(sk * x, u, sk * 0.80)
            out.append((curve([p, p + v3(0.10, -0.12, 0.6) * long * l, p + v3(0.16, -0.18, 1.0) * long * l], 10), [r * (1 - 0.35 * i / 9) + (r * 0.5 if i > 7 else 0) for i in range(10)], (0.10, 0.06, 0.04)))
        return out
    return f


def tusks(long, r, pairs=1, up=0.3, u=0.80, out_x=0.5, x=0.56):
    ivory = (0.62, 0.52, 0.37)

    def f(at, sk):
        out = []
        for k in range(pairs):
            p = at(sk * (x - 0.12 * k), u - 0.16 * k, -sk * (0.50 + 0.25 * k))
            l = long * (1 - 0.45 * k)
            out.append((curve([p, p + v3(0.10 * out_x, 0.22, -0.26) * l, p + v3(0.26 * out_x, 0.62, -0.34 + 0.2 * up) * l, p + v3(0.20 * out_x, 0.92, -0.10 + 0.6 * up) * l, p + v3(0.10 * out_x, 1.02, 0.12 + 0.9 * up) * l], 18), taper(r * (1 - 0.3 * k), 18, 0.12, 0.55), ivory))
        return out
    return f


BEASTS = {}


def beast(name, **kw):
    BEASTS[name] = lambda: quadruped(name, **kw)


def also(name, wild, **kw):
    """The domestic form of a wild kind: its own measures over the wild one's."""
    BEASTS[name] = lambda: quadruped(name, **{**wild, **kw})


# What single species add to the plan: folds of skin and fat, and markings.

def dewlap(S, base, n2, under, L, D, fine, **_):
    S.tube([(0, 0.40 * L, 1 - 0.93 * D, 0.020, 0.05, 0.05), (*(base + under * 0.235), 0.017, 0.055, 0.05), (*(n2 + under * 0.115), 0.012, 0.035, 0.03)], 0.035, 18)


def withers(S, L, D, W, **_):
    S.tube([(0, 0.05 * L, 0.965, 0.018, 0.02, 0.02), (0, 0.22 * L, 1.012, 0.020, 0.024, 0.03), (0, 0.36 * L, 0.965, 0.022, 0.02, 0.03)], 0.05, 14)


def ox_marks(rgb, z, y, x, n, inside, t, belly, deep, rag, L, dark, **_):
    rgb = el.mix(rgb, np.array((0.46, 0.37, 0.25)), 0.55 * inside * st(0.55, 0.85, t + rag * 2) * st(1.02, 0.93, t))     # a mealy muzzle
    return el.mix(rgb, np.array((0.165, 0.105, 0.060)), 0.70 * st(0.026, 0.008, x) * (deep > 0.8) * (y < 0.40 * L))


def gazelle_marks(rgb, deep, rag, y, x, z, L, inside, t, dark, belly, sk, vv, u, ring, er, fine_rag, D, tail_t, far, **_):
    band = st(0.055, 0.030, np.abs(deep + rag * 0.8 - 0.42 - 0.10 * (y / L))) * st(0.40 * L, 0.30 * L, y) * st(-0.36 * L, -0.26 * L, y) * (z > 1 - D)
    rgb = el.mix(rgb, np.array((0.055, 0.030, 0.018)), 0.95 * band)
    # White over the eye and down the cheek, with the dark line of the tear between.
    rgb = el.mix(rgb, belly, 0.85 * inside * st(sk * 0.24, sk * 0.12, np.abs(vv - sk * (0.72 - 1.0 * u))) * (x > sk * 0.35) * st(0.95, 0.8, u))
    rgb = el.mix(rgb, dark, 0.9 * inside * st(sk * 0.17, sk * 0.09, np.abs(vv - sk * (0.30 - 0.85 * (u - 0.30)))) * st(0.34, 0.40, u) * st(0.90, 0.80, u) * (x > sk * 0.2))
    return el.mix(rgb, dark, 0.9 * tail_t * st(0.35, 0.6, far))


def hart_marks(rgb, neck_t, n, y, z, rag, L, dark, back, **_):
    return el.mix(rgb, back * 0.62, 0.70 * neck_t * st(0.3, -0.5, n[:, 2] + rag * 5))


def colt_marks(rgb, z, y, x, rag, dark, L, D, inside, t, n, y1, **_):
    rgb = el.mix(rgb, dark, 0.55 * st(0.028, 0.012, np.abs(y - (y1 - 0.02 * L) - (z - 0.9) * -0.35)) * (z > 1 - 0.5 * D) * (y < 0.42 * L) * (y > 0.1 * L))      # a stripe down the shoulder
    return el.mix(rgb, np.array((0.68, 0.60, 0.47)), 0.7 * inside * st(0.60, 0.78, t + rag) * st(1.05, 0.95, t))


def bay_marks(rgb, inside, x, t, vv, sk, z, c, rag, **_):
    rgb = el.mix(rgb, np.array((0.78, 0.74, 0.68)), 0.95 * inside * st(sk * 0.30, sk * 0.20, x + 0.2 * rag) * (vv > -sk * 0.5) * st(-0.20, 0.02, t))
    return el.mix(rgb, np.array((0.74, 0.70, 0.64)), 0.95 * st(0.235, 0.215, z + 0.4 * rag) * st(0.045, 0.060, z) * (c[:, 1] < 0))


def boar_marks(rgb, inside, t, x, rag, z, n, deep, y, L, mz, **_):
    rgb = el.mix(rgb, np.array((0.27, 0.215, 0.155)), 0.55 * inside * st(-0.35, 0.1, t + rag * 2) * st(0.85, 0.6, t) * st(0.1, 0.6, np.abs(n[:, 0])))        # grizzled cheeks
    return el.mix(rgb, np.array((0.21, 0.165, 0.115)), 0.35 * st(0.70, 1.0, deep) * st(-0.2, 0.6, rag * 20))


def courser_marks(rgb, inside, t, x, vv, sk, belly, dark, back, y, z, L, D, deep, rag, fine_rag, n, neck_t, er, ring, **_):
    # A saddle that comes down behind the shoulder, pale cheeks and muzzle, a dark bridge.
    saddle = st(0.42, 0.62, deep + rag * 2.2 + 0.10 * np.sin(y / L * 14)) * st(0.42 * L, 0.30 * L, y)
    rgb = el.mix(rgb, back * 0.72, 0.65 * saddle)
    rgb = el.mix(rgb, belly, 0.80 * inside * st(-sk * 0.02, -sk * 0.30, vv + fine_rag))
    rgb = el.mix(rgb, belly, 0.75 * inside * st(0.10, 0.25, t) * st(sk * 0.12, sk * 0.28, x) * st(1.0, 0.85, t))
    return el.mix(rgb, belly, 0.8 * inside * st(sk * 0.16, sk * 0.08, np.hypot(x - sk * 0.46, vv - sk * 0.80)) * st(-0.26, -0.14, t) * (t < 0.1))


def cat_marks(rgb, inside, t, x, vv, sk, belly, dark, u, fine_rag, mz, ring, er, far, tail_t, c, **_):
    rgb = el.mix(rgb, belly, 0.92 * inside * st(0.16, 0.34, t) * np.maximum(st(mz * 0.20, mz * 0.42, x), st(sk * 0.05, -sk * 0.05, vv)) * st(1.2, 0.9, t) * st(sk * 0.25, 0.0, vv))         # whisker pads
    for k in range(3):
        rgb = el.mix(rgb, dark, 0.65 * inside * st(0.0045, 0.0020, np.abs(vv + sk * (0.22 + 0.17 * k))) * st(0.35, 0.50, t) * st(0.92, 0.8, t) * (x > mz * 0.3))
    rgb = el.mix(rgb, belly, 0.7 * inside * st(er * 2.6, er * 2.0, ring) * st(er * 1.4, er * 1.8, ring) * st(sk * 0.30, sk * 0.42, vv))
    spots = el.noise(c * 58.0, 7)
    rgb = el.mix(rgb, dark, 0.9 * inside * st(0.20, 0.34, spots) * st(0.12, -0.05, t) * (vv > -sk * 0.1))
    return el.mix(rgb, dark, 0.85 * tail_t * st(0.1, 0.5, np.sin(far * 30.0)) * st(0.45, 0.6, far))


def fox_marks(rgb, inside, t, vv, sk, belly, x, fine_rag, far, tail_t, dark, neck_t, n, **_):
    rgb = el.mix(rgb, belly, 0.95 * inside * st(sk * 0.02, -sk * 0.26, vv + fine_rag) * st(0.25, 0.45, x / sk + 0.6 * (t > 0)))
    rgb = el.mix(rgb, dark, 0.7 * inside * st(sk * 0.13, sk * 0.06, np.abs(vv - sk * (0.10 - 0.55 * t))) * st(0.05, 0.2, t) * st(0.8, 0.6, t) * (x > 0.004))
    return el.mix(rgb, belly, tail_t * st(0.74, 0.84, far + fine_rag * 2))


def bear_marks(rgb, neck_t, z, y, L, n, rag, back, inside, t, W, x, y1, **_):
    rgb = el.mix(rgb, np.array((0.27, 0.165, 0.085)), 0.55 * st(0.55, 1.0, n[:, 2] + rag * 2) * (1 - inside))          # grizzled over the back
    return el.mix(rgb, np.array((0.33, 0.22, 0.125)), 0.5 * st(0.05 * L, 0.02 * L, np.abs(y - y1 - 0.10 * L - 0.3 * (0.8 - z))) * (z > 0.55) * (z < 0.95) * (1 - inside))


def hare_marks(rgb, inside, belly, ring, er, x, t, vv, sk, tail_t, dark, n, **_):
    rgb = el.mix(rgb, belly, 0.55 * inside * st(er * 2.4, er * 1.8, ring))
    rgb = el.mix(rgb, belly, 0.7 * inside * st(-sk * 0.12, -sk * 0.34, vv) * st(0.3, 0.5, t))
    return el.mix(rgb, belly, tail_t * st(0.3, -0.3, n[:, 2]))


def marmot_marks(rgb, inside, t, vv, sk, belly, dark, x, neck_t, n, **_):
    rgb = el.mix(rgb, dark, 0.85 * inside * st(0.30, -0.10, t) * st(sk * 0.1, sk * 0.35, vv))          # a dark cap
    return el.mix(rgb, np.array((0.62, 0.50, 0.33)), 0.8 * inside * st(0.25, 0.45, t))


def monkey_marks(rgb, inside, t, vv, sk, x, dark, u, eye, y, z, er, fine_rag, belly, n, **_):
    # A bare dark face in a pale frame.
    mask = np.hypot(x / (sk * 0.82), (vv + sk * 0.10) / (sk * 0.86)) + fine_rag * 2
    front = inside * st(0.30, 0.42, u)
    rgb = el.mix(rgb, np.array((0.74, 0.65, 0.50)), 0.95 * front * st(1.55, 1.30, mask))
    return el.mix(rgb, np.array((0.052, 0.041, 0.040)), front * st(1.02, 0.90, mask))


def hide_marks(rgb, z, n, inside, t, x, W, belly, rag, c, **_):
    dust = st(0.35, 0.95, n[:, 2] + 0.8 * el.fbm(c * 6.0, 31, 3))
    rgb = el.mix(rgb, np.array((0.30, 0.235, 0.17)), 0.35 * dust)
    return el.mix(rgb, np.array((0.36, 0.235, 0.19)), 0.35 * inside * st(0.15, 0.5, el.fbm(c * 40.0, 32, 2) + 0.3) * st(0.2, 0.9, t))


def river_marks(rgb, z, inside, n, t, belly, ring, er, vv, sk, c, leg_top, **_):
    rgb = el.mix(rgb, belly, 0.75 * inside * st(er * 3.6, er * 2.2, ring))
    rgb = el.mix(rgb, belly, 0.45 * inside * st(0.1, 0.7, t + 0.4 * el.fbm(c * 18.0, 41, 2)))
    return rgb * (1 - 0.18 * st(0.2, 0.7, el.fbm(c * 9.0, 42, 3)))[:, None]


def camel_more(S, L, D, **_):
    S.ball((0, 0.27 * L, 1 - 1.00 * D), (0.036, 0.060, 0.028), 0.03)                           # the pad it kneels on


def hare_more(S, L, W, y0, D, stifle, **_):
    S.both((W * 0.62, y0 + 0.07 * L, 0.55), (W * 0.46, 0.165 * L, 0.24), 0.06, (28, 0, 0))


T = lambda at, count, long, **o: dict(at=at, count=count, long=long, **o)

CRAG = dict(face_of="goat", tone=0.85, tall=0.82, body=1.08, depth=0.48, wide=0.160, hump=0.01, muscle=1.12, leg=1.12, neck=0.30, neck_up=46, neck_r=0.130, neck_r1=0.078, head=0.275, head_down=44, skull=0.060, ear=0.12, ear_out=1.0, ear_up=0.15, ear_back=0.45,
            tail=0.13, tail_tuft=0.018, tail_up=50, horns=horns_back(0.60, 0.034), hairy=0.7, throat_pale=0.0, iris=(0.42, 0.27, 0.07),
            back=(0.105, 0.075, 0.052), flank=(0.245, 0.180, 0.120), belly=(0.56, 0.49, 0.39), legs=(0.115, 0.080, 0.056), sock=-0.35, stripe=0.95, face_mask=0.45, muzzle_pale=0.35, horn=(0.150, 0.120, 0.090), more=withers,
            tufts=(T("beard", 34, 0.150, wide=0.13, hang=0.9, lift=0.10, tone=0.8), T("breast", 60, 0.065, hang=0.6), T("crest", 70, 0.050, lift=0.35), T("britch", 30, 0.050, hang=0.6)))
beast("cragbuck", **CRAG)
also("cragbuck_kept", CRAG, tone=0.85, tall=0.72, body=1.14, wide=0.185, depth=0.53, muscle=0.95, hairy=1.0, horns=horns_back(0.32, 0.027, 0.5), back=(0.60, 0.53, 0.43), flank=(0.68, 0.61, 0.50), belly=(0.72, 0.66, 0.56), legs=(0.17, 0.125, 0.09),
     face=(0.12, 0.085, 0.062), muzzle_pale=0.0, stripe=0.0, face_mask=0.0, sock=0.0, ear=0.15, ear_up=-0.15, ear_drop=0.55, pattern=4, pat_col=(0.10, 0.065, 0.045), pat_scale=0.55, leg=1.02,
     tufts=(T("beard", 26, 0.105, wide=0.14, hang=0.9, lift=0.10), T("skirt", 190, 0.105, hang=0.75, lift=0.22), T("coat", 150, 0.075, hang=0.45, lift=0.22), T("britch", 40, 0.080, hang=0.7), T("fringe", 14, 0.050, lift=0.4)))
OX = dict(face_of="ox", tone=1.0, tall=1.62, body=1.24, depth=0.53, wide=0.192, hump=0.055, muscle=1.26, leg=1.20, foot=1.15, neck=0.25, neck_up=16, neck_r=0.185, neck_r1=0.112, neck_wide=0.70, throat=1.15, head=0.325, head_down=54, skull=0.080,
          ear=0.13, ear_out=1.0, ear_up=0.05, ear_back=0.30, tail=0.56, tail_tuft=0.030, tail_r=0.013, horns=horns_ox(0.285, 0.033), back=(0.040, 0.026, 0.018), flank=(0.100, 0.052, 0.029), belly=(0.145, 0.085, 0.052), legs=(0.050, 0.032, 0.023),
          stripe=0.0, face=(0.055, 0.032, 0.021), throat_pale=0.0, horn=(0.30, 0.245, 0.175), hairy=0.55, belly_line=0.2, run=0.9, more=dewlap, marks=ox_marks,
          tufts=(T("fringe", 46, 0.045, wide=0.22, lift=0.45, hang=0.3), T("tuft", 26, 0.085, hang=0.9, lift=0.12), T("breast", 26, 0.035, hang=0.6)))
beast("greatox", **OX)
also("greatox_kept", OX, tone=0.6, tall=1.34, wide=0.205, depth=0.55, hump=0.0, muscle=1.06, neck_r=0.170, horns=horns_ox(0.20, 0.026), back=(0.34, 0.150, 0.062), flank=(0.40, 0.185, 0.080), belly=(0.62, 0.52, 0.41), legs=(0.36, 0.185, 0.095), face=(0.38, 0.180, 0.082),
     pattern=4, pat_col=(0.72, 0.66, 0.56), pat_scale=0.42, face_mask=-0.75, nose=(0.30, 0.17, 0.14), belly_line=0.24, marks=None)
SNOW = dict(face_of="deer", tone=0.82, tall=1.12, body=1.16, depth=0.47, wide=0.155, hump=0.015, neck=0.36, neck_up=26, neck_r=0.140, neck_r1=0.080, throat=1.15, head=0.300, head_down=34, skull=0.060, foot=1.30, ear=0.095, ear_out=1.0, ear_up=0.25, tail=0.11, tail_tuft=0.026, tail_up=30,
            horns=antlers_snow(0.80, 0.019), back=(0.135, 0.098, 0.070), flank=(0.225, 0.172, 0.126), belly=(0.62, 0.57, 0.49), legs=(0.105, 0.078, 0.058), sock=-0.75, stripe=0.2, rump_pale=1.0, hairy=0.9, face=(0.150, 0.110, 0.080), throat_pale=0.95, muzzle_pale=0.4, belly_line=0.36,
            tufts=(T("breast", 120, 0.125, hang=0.8, lift=0.20, wide=0.14, tone=1.15), T("skirt", 90, 0.050, hang=0.6), T("britch", 30, 0.045)))
beast("snowdeer", **SNOW)
also("snowdeer_kept", SNOW, tone=0.66, tall=1.02, wide=0.170, horns=antlers_snow(0.48, 0.016, 0.7), back=(0.40, 0.33, 0.255), flank=(0.52, 0.45, 0.365), belly=(0.72, 0.67, 0.59), face=(0.34, 0.275, 0.21), legs=(0.36, 0.30, 0.235), pattern=4, pat_col=(0.74, 0.70, 0.63), pat_scale=0.5)
COLT = dict(face_of="horse", tone=0.72, plan="horse", tall=1.34, body=1.10, depth=0.465, wide=0.150, muscle=1.14, leg=1.06, neck=0.46, neck_up=46, neck_r=0.150, neck_r1=0.082, neck_bow=1.3, neck_wide=0.62, head=0.355, head_down=50, skull=0.072, foot=1.10,
            ear=0.100, ear_w=0.028, ear_out=0.22, ear_up=1.0, ear_back=0.05, ear_low=0.72, tail=0.50, tail_r=0.020, tail_tuft=0.042, back=(0.29, 0.185, 0.090), flank=(0.43, 0.300, 0.160), belly=(0.66, 0.57, 0.42), legs=(0.30, 0.205, 0.115), sock=0.95, stripe=0.95, face=(0.33, 0.225, 0.125),
            pattern=2, pat_col=(0.080, 0.048, 0.030), pat_scale=1.0, throat_pale=0.2, nose=(0.045, 0.033, 0.030), run=1.5, more=withers, marks=colt_marks,
            tufts=(T("mane", 170, 0.075, wide=0.20, lift=1.0, hang=0.0, tone=0.9, way=(0, -0.45, 0.3)), T("fringe", 12, 0.05, lift=0.6, tone=0.6), T("tail", 120, 0.240, wide=0.055, hang=0.95, lift=0.06, tone=0.8)))
beast("steppecolt", **COLT)
also("steppecolt_kept", COLT, tone=0.8, tall=1.52, muscle=1.22, neck=0.50, neck_up=50, back=(0.115, 0.046, 0.021), flank=(0.200, 0.082, 0.034), belly=(0.24, 0.115, 0.055), legs=(0.095, 0.045, 0.026), face=(0.165, 0.068, 0.030), stripe=0.0, sock=0.6, pattern=0, marks=bay_marks,
     tufts=(T("mane", 210, 0.165, wide=0.125, lift=0.26, hang=0.95, tone=0.55, way=(0.75, -0.25, -0.5)), T("fringe", 22, 0.130, wide=0.10, lift=0.3, hang=0.7, tone=0.4), T("tail", 140, 0.290, wide=0.05, hang=0.95, lift=0.08, tone=0.8)))
beast("lyrehorn", face_of="gazelle", tall=0.92, body=1.04, depth=0.405, wide=0.122, tuck=0.045, muscle=1.02, leg=0.84, neck=0.44, neck_up=56, neck_r=0.092, neck_r1=0.050, head=0.270, head_down=40, skull=0.052, ear=0.165, ear_w=0.036, ear_out=0.9, ear_up=0.55, tail=0.20, tail_tuft=0.018, horns=horns_lyre(0.44, 0.020),
      back=(0.225, 0.092, 0.030), flank=(0.345, 0.160, 0.058), belly=(0.70, 0.62, 0.50), legs=(0.36, 0.185, 0.078), rump_pale=1.0, stripe=0.15, face_mask=0.25, tris=6800, hairy=0.3, belly_line=0.40, belly_soft=0.03, marks=gazelle_marks, throat_pale=0.75, step=0.0056)
DUNE = dict(face_of="camel", tone=0.62, tall=1.86, body=0.98, depth=0.40, wide=0.140, tuck=0.075, leg=0.98, neck=0.56, neck_up=42, neck_r=0.110, neck_r1=0.052, neck_bow=-3.0, throat=1.2, head=0.250, head_down=14, skull=0.052, foot=1.40, ear=0.055, ear_w=0.022, ear_shape="round", tail=0.30, tail_tuft=0.020,
            hump_fat=0.155, back=(0.33, 0.205, 0.108), flank=(0.45, 0.310, 0.180), belly=(0.54, 0.415, 0.270), stripe=0.0, hairy=0.75, run=1.0, face=(0.42, 0.295, 0.178), more=camel_more, hoof=(0.16, 0.12, 0.085),
            tufts=(T("breast", 60, 0.075, hang=0.8, lift=0.15, tone=0.8), T("fringe", 26, 0.045, lift=0.5), T("elbow", 30, 0.045, hang=0.7), T("tuft", 18, 0.060, hang=0.9, tone=0.6)))
beast("duneback", **DUNE)
also("duneback_kept", DUNE, tone=0.62, tall=1.90, wide=0.150, hump_fat=0.190, back=(0.50, 0.37, 0.225), flank=(0.60, 0.465, 0.305), belly=(0.65, 0.53, 0.375), face=(0.58, 0.45, 0.30), hairy=1.0,
     tufts=(T("breast", 110, 0.120, hang=0.85, lift=0.15), T("ruff", 90, 0.070, hang=0.6, lift=0.2), T("fringe", 34, 0.060, lift=0.5), T("elbow", 60, 0.080, hang=0.8), T("skirt", 80, 0.060, hang=0.6), T("tuft", 18, 0.060, hang=0.9, tone=0.6)))
beast("crownbrowser", face_of="giraffe", tone=0.8, tall=2.75, body=0.76, depth=0.37, wide=0.108, tuck=0.03, hump=0.055, rump=-0.115, leg=0.86, neck=0.84, neck_up=62, neck_r=0.112, neck_r1=0.044, neck_bow=0.4, head=0.235, head_down=30, skull=0.040, ear=0.085, ear_w=0.024, ear_out=1.0, ear_up=0.2, tail=0.36, tail_tuft=0.018,
      horns=ossicones(0.075, 0.0095), back=(0.46, 0.29, 0.135), flank=(0.56, 0.385, 0.200), belly=(0.68, 0.56, 0.38), legs=(0.62, 0.48, 0.31), pattern=3, pat_col=(0.200, 0.080, 0.030), pat_scale=1.0, stripe=0.0, throat_pale=0.1, feed="crown", run=0.7, stride=0.62, hairy=0.2, muzzle_pale=0.5,
      tufts=(T("mane", 110, 0.036, wide=0.22, lift=1.0, hang=0.0, tone=0.8, way=(0, -0.5, 0.3)), T("tuft", 24, 0.070, hang=0.95, lift=0.1, tone=0.4)))
beast("tuskbearer", face_of="elephant", plan="bulk", tall=2.95, body=1.00, depth=0.545, wide=0.225, leg=1.72, foot=1.0, neck=0.150, neck_up=26, neck_r=0.180, neck_r1=0.158, neck_wide=0.80, head=0.300, head_down=58, skull=0.125,
      ear=0.300, ear_w=0.150, ear_out=0.62, ear_up=-0.50, ear_back=1.05, ear_low=0.70, ear_at=0.02, ear_front=(0.80, 0.60, 0.1), ear_shape="flap", ear_cup=0.16, ear_tip=0.3, ear_in=(0.24, 0.165, 0.135), tail=0.42, tail_r=0.012, tail_tuft=0.012, trunk_long=0.70, horns=tusks(0.50, 0.026, 1, 0.42, 0.66, 0.62, 0.40),
      back=(0.105, 0.084, 0.069), flank=(0.150, 0.121, 0.100), belly=(0.19, 0.150, 0.125), legs=(0.130, 0.105, 0.088), dark=(0.055, 0.043, 0.036), stripe=0.0, bare=True, hairy=0.1, hoof=(0.36, 0.30, 0.235), feed="trunk", run_kind="amble", run=0.6, stride=0.70, tris=7600, belly_line=0.1, throat_pale=0.0, marks=hide_marks,
      tufts=(T("tuft", 16, 0.060, hang=0.9, lift=0.1, tone=0.3),))
beast("woodhart", face_of="deer", tone=0.88, tall=1.24, body=1.08, depth=0.445, wide=0.140, tuck=0.02, muscle=1.08, leg=0.96, neck=0.42, neck_up=56, neck_r=0.135, neck_r1=0.070, throat=1.1, head=0.290, head_down=36, skull=0.057, ear=0.165, ear_w=0.040, ear_out=0.95, ear_up=0.45, tail=0.13, tail_tuft=0.020, tail_up=20,
      horns=antlers(0.76, 0.0195), back=(0.215, 0.080, 0.030), flank=(0.33, 0.138, 0.054), belly=(0.56, 0.44, 0.30), rump_pale=0.95, stripe=0.5, legs=(0.225, 0.105, 0.048), hairy=0.6, face=(0.27, 0.128, 0.060), throat_pale=0.0, muzzle_pale=0.35, feed="crown", marks=hart_marks,
      tufts=(T("ruff", 150, 0.085, hang=0.55, lift=0.22, wide=0.15, tone=1.1),))
HOG = dict(face_of="boar", tone=1.0, plan="hog", tall=0.80, body=1.30, depth=0.575, wide=0.182, hump=0.055, hump_at=0.16, rump=-0.05, leg=1.02, neck=0.135, neck_up=2, neck_r=0.205, neck_r1=0.135, head=0.415, head_down=30, skull=0.092, ear=0.13, ear_w=0.042, ear_up=1.0, ear_out=0.35, ear_shape="point",
           tail=0.24, tail_tuft=0.012, tail_r=0.010, horns=tusks(0.115, 0.0125, 1, 0.80, 0.80, 1.7, 0.33), back=(0.042, 0.029, 0.022), flank=(0.095, 0.067, 0.047), belly=(0.140, 0.103, 0.075), legs=(0.042, 0.030, 0.024), stripe=0.6, face=(0.085, 0.060, 0.043), throat_pale=0.0, hairy=0.95, nose=(0.105, 0.062, 0.052),
           run=1.0, stride=0.66, tris=6800, marks=boar_marks,
           tufts=(T("crest", 170, 0.125, wide=0.10, lift=0.62, hang=0.0, tone=1.6), T("coat", 170, 0.060, wide=0.14, lift=0.18, tone=1.35), T("cheek", 30, 0.055, tone=1.4), T("tuft", 10, 0.05, hang=0.8)))
beast("mastswine", **HOG)
also("mastswine_kept", HOG, face_of="pig", tone=0.6, leg=1.14, tall=0.76, wide=0.232, depth=0.62, body=1.46, hump=0.0, rump=0.03, head=0.345, skull=0.102, neck_r=0.215, neck_r1=0.150, horns=None, ear_up=0.55, ear_out=0.75, ear_drop=0.7, ear=0.17, ear_w=0.062, tail=0.14, tail_up=70, back=(0.60, 0.325, 0.235), flank=(0.65, 0.385, 0.285),
     belly=(0.67, 0.425, 0.325), legs=(0.58, 0.335, 0.245), face=(0.64, 0.375, 0.28), stripe=0.0, pattern=4, pat_col=(0.052, 0.036, 0.030), pat_scale=0.40, hairy=0.2, nose=(0.43, 0.200, 0.155), dark=(0.22, 0.110, 0.085), marks=None, tufts=(T("tuft", 8, 0.04, hang=0.8),))
beast("wallower", face_of="hippo", plan="bulk", tall=1.42, body=1.66, depth=0.690, wide=0.310, leg=1.50, neck=0.110, neck_up=0, neck_r=0.225, neck_r1=0.195, neck_wide=0.86, head=0.520, head_down=20, skull=0.135, ear=0.080, ear_w=0.030, ear_up=1.0, ear_out=0.55, ear_low=0.85, ear_shape="round",
      tail=0.20, tail_r=0.022, tail_tuft=0.0, back=(0.088, 0.058, 0.054), flank=(0.155, 0.098, 0.086), belly=(0.40, 0.225, 0.175), legs=(0.170, 0.108, 0.095), stripe=0.0, bare=True, hairy=0.0, hoof=(0.13, 0.090, 0.080), run_kind="amble", run=0.7, tris=6800, belly_line=0.30, throat_pale=0.7, horns=None, marks=river_marks, step=0.0074)
beast("woolback", face_of="ox", tall=1.32, body=1.18, depth=0.54, wide=0.195, hump=0.095, hump_at=0.24, rump=-0.03, leg=1.22, foot=1.15, neck=0.13, neck_up=4, neck_r=0.215, neck_r1=0.135, head=0.330, head_down=56, skull=0.086, ear=0.075, tail=0.10, horns=horns_boss(0.30, 0.044),
      back=(0.105, 0.064, 0.038), flank=(0.052, 0.032, 0.021), belly=(0.038, 0.024, 0.016), legs=(0.36, 0.29, 0.215), face=(0.046, 0.030, 0.021), stripe=0.0, throat_pale=0.0, hairy=1.0, horn=(0.38, 0.32, 0.24), run=0.8, belly_line=0.5, sock=-0.7, muzzle_pale=0.0, tris=6200,
      tufts=(T("skirt", 330, 0.300, wide=0.10, hang=0.95, lift=0.14, tone=1.5), T("coat", 330, 0.165, wide=0.13, hang=0.65, lift=0.20, tone=1.5), T("breast", 80, 0.260, wide=0.11, hang=0.95, lift=0.12, tone=1.4), T("beard", 30, 0.110, hang=0.9, lift=0.1), T("britch", 50, 0.22, hang=0.95, lift=0.14)))
SMALL = dict(plan="small", tris=4600, tail_tuft=0.0, hoof=(0.055, 0.042, 0.034), step=0.0066)
beast("longear", **{**SMALL, **dict(face_of="hare", tone=0.72, tall=0.25, body=1.40, depth=0.62, wide=0.215, rump=0.14, muscle=1.12, leg=1.05, foot=1.45, hock=(0.80, -0.185, 0.115), fet=(0.80, 0.020, 0.048), neck=0.20, neck_up=50, neck_r=0.145, neck_r1=0.100, head=0.325, head_down=26, skull=0.105, ear=0.66, ear_w=0.078, ear_up=1.0, ear_out=0.24, ear_back=0.42, ear_low=0.72, ear_shape="long", ear_cup=0.75, ear_in=(0.50, 0.33, 0.26),
      tail=0.10, bushy=0.050, tail_up=105, back=(0.180, 0.122, 0.070), flank=(0.34, 0.250, 0.158), belly=(0.74, 0.68, 0.58), stripe=0.0, iris=(0.20, 0.100, 0.032), nose=(0.115, 0.062, 0.052), run_kind="bound", hairy=0.8, face=(0.30, 0.215, 0.130), dark=(0.050, 0.036, 0.027), claws=0.022, more=hare_more, marks=hare_marks,
      tufts=(T("breast", 40, 0.085, hang=0.4), T("tail", 26, 0.085, lift=0.6, hang=0.0, tone=1.1), T("britch", 24, 0.070)))})
beast("whistler", **{**SMALL, **dict(face_of="marmot", tone=0.68, tall=0.21, body=1.75, depth=0.76, wide=0.330, leg=1.35, foot=1.35, neck=0.13, neck_up=24, neck_r=0.250, neck_r1=0.185, head=0.460, head_down=14, skull=0.150, ear=0.095, ear_w=0.050, ear_shape="round", tail=0.62, tail_r=0.03, bushy=0.075, tail_up=24,
      back=(0.215, 0.132, 0.060), flank=(0.38, 0.250, 0.120), belly=(0.54, 0.335, 0.150), stripe=0.2, run_kind="bound", hairy=0.95, face=(0.30, 0.200, 0.110), claws=0.050, marks=marmot_marks,
      tufts=(T("coat", 210, 0.120, wide=0.17, lift=0.24, tone=1.3), T("tail", 90, 0.170, lift=0.4, tone=1.2), T("cheek", 30, 0.100, lift=0.4)))})
beast("leafhanger", **{**SMALL, **dict(face_of="monkey", tone=0.95, tall=0.52, body=0.92, depth=0.385, wide=0.135, hump=0.0, rump=-0.10, trunk=((-0.50, 0.90, 0.70, 0.40), (-0.42, 1.02, 0.61, 0.76), (-0.30, 1.04, 0.575, 0.90), (-0.14, 0.99, 0.590, 0.84), (0.02, 0.965, 0.545, 0.92), (0.16, 0.970, 0.510, 1.00), (0.28, 0.985, 0.505, 0.92), (0.38, 0.95, 0.550, 0.74), (0.46, 0.86, 0.640, 0.44)), leg=0.98, foot=1.75, claws=0.0, neck=0.10, neck_up=48, neck_r=0.105, neck_r1=0.080,
      head=0.225, head_down=4, skull=0.098, ear=0.075, ear_w=0.036, ear_out=1.0, ear_up=0.12, ear_low=0.02, ear_at=0.16, ear_shape="round", ear_in=(0.10, 0.075, 0.07), tail=1.10, tail_r=0.024, tail_up=118, tail_tuft=0.022, tail_dark=0.6,
      iris=(0.22, 0.100, 0.026), back=(0.090, 0.074, 0.064), flank=(0.200, 0.165, 0.134), belly=(0.60, 0.49, 0.33), legs=(0.135, 0.108, 0.090), sock=0.9, face=(0.30, 0.245, 0.185), stripe=0.0, hairy=0.95, tris=5200, feed="crown", marks=monkey_marks, step=0.0058,
      tufts=(T("cheek", 44, 0.075, wide=0.17, lift=0.45, tone=1.1), T("fringe", 20, 0.055, lift=0.7), T("coat", 130, 0.065, lift=0.2, tone=1.2)))})
HOUND = dict(face_of="dog", tone=0.8, plan="hunter", tall=0.74, body=1.08, depth=0.440, wide=0.122, tuck=0.025, leg=0.98, foot=1.22, neck=0.30, neck_up=36, neck_r=0.128, neck_r1=0.088, head=0.290, head_down=16, skull=0.070, ear=0.125, ear_w=0.042, ear_up=1.0, ear_out=0.36, ear_back=0.10, ear_shape="point", ear_low=0.68, tail=0.46, bushy=0.040, tail_up=6,
             back=(0.075, 0.065, 0.057), flank=(0.225, 0.190, 0.152), belly=(0.58, 0.52, 0.43), legs=(0.36, 0.285, 0.205), stripe=0.6, face=(0.200, 0.160, 0.122), hairy=0.95, tris=7200, run=1.5, iris=(0.38, 0.215, 0.05), throat_pale=0.7, marks=courser_marks,
             tufts=(T("ruff", 210, 0.095, wide=0.16, lift=0.30, tone=1.3), T("cheek", 40, 0.070, wide=0.18, lift=0.35, tone=1.15), T("crest", 90, 0.070, lift=0.32, tone=1.2), T("tail", 90, 0.105, lift=0.3, tone=1.2), T("britch", 44, 0.070, hang=0.4), T("skirt", 50, 0.045), T("elbow", 24, 0.040)))
beast("greycourser", **HOUND)
also("greycourser_kept", HOUND, tone=0.72, tall=0.58, neck=0.28, bushy=0.022, tail_up=128, ear_up=0.55, ear_out=0.85, ear_drop=0.95, ear=0.12, head=0.285, back=(0.33, 0.165, 0.064), flank=(0.45, 0.245, 0.105), belly=(0.76, 0.69, 0.57), legs=(0.70, 0.61, 0.48), face=(0.40, 0.210, 0.090),
     face_mask=-0.85, stripe=0.0, pattern=4, pat_col=(0.76, 0.70, 0.59), pat_scale=0.42, hairy=0.6, iris=(0.13, 0.065, 0.022), marks=None, tufts=(T("tail", 60, 0.080, lift=0.3), T("ruff", 60, 0.045, lift=0.2), T("britch", 24, 0.045)))
beast("dapplecat", face_of="cat", plan="cat", tall=0.70, body=1.34, depth=0.450, wide=0.140, leg=1.22, foot=1.45, muscle=1.20, neck=0.170, neck_up=20, neck_r=0.140, neck_r1=0.104, head=0.238, head_down=16, skull=0.088, ear=0.060, ear_w=0.034, ear_out=0.75, ear_up=0.9, ear_back=0.1, tail=0.90, tail_r=0.024, tail_up=14,
      tail_tuft=0.012, back=(0.285, 0.130, 0.038), flank=(0.41, 0.215, 0.072), belly=(0.70, 0.61, 0.47), stripe=0.0, pattern=7, pat_col=(0.030, 0.018, 0.012), pat_scale=1.0, hairy=0.35, run=1.6, tris=7600, face=(0.40, 0.210, 0.072), iris=(0.36, 0.27, 0.075), throat_pale=0.7, belly_line=0.26, marks=cat_marks,
      tufts=(T("cheek", 34, 0.045, lift=0.3), T("skirt", 30, 0.030)))
beast("browndelver", face_of="bear", plan="bear", tall=1.02, body=1.24, depth=0.575, wide=0.220, hump=0.045, hump_at=0.27, leg=1.62, foot=1.60, neck=0.150, neck_up=6, neck_r=0.200, neck_r1=0.140, head=0.325, head_down=18, skull=0.112, ear=0.070, ear_w=0.042, ear_out=0.9, ear_up=0.75, tail=0.08, tail_r=0.03,
      back=(0.110, 0.058, 0.029), flank=(0.135, 0.073, 0.036), belly=(0.085, 0.045, 0.024), legs=(0.052, 0.030, 0.019), face=(0.215, 0.130, 0.068), stripe=0.0, throat_pale=0.0, hairy=1.0, run=1.0, stride=0.68, belly_line=0.2, hoof=(0.22, 0.175, 0.125), tris=7200, marks=bear_marks,
      tufts=(T("coat", 340, 0.085, wide=0.17, lift=0.22, hang=0.35, tone=1.45), T("ruff", 130, 0.100, wide=0.17, lift=0.28, hang=0.3, tone=1.4), T("cheek", 40, 0.065, lift=0.3, tone=1.2), T("elbow", 60, 0.075, hang=0.6, tone=1.4), T("skirt", 70, 0.075, hang=0.6), T("britch", 40, 0.085, hang=0.5)))
beast("redslink", **{**HOUND, **dict(face_of="fox", tone=0.8, tall=0.40, body=1.22, depth=0.415, wide=0.118, leg=0.90, foot=1.10, neck=0.24, neck_up=30, neck_r=0.118, neck_r1=0.088, head=0.345, head_down=14, skull=0.076, ear=0.190, ear_w=0.058, ear_up=1.0, ear_out=0.58, ear_tip=1.0, tail=0.88, tail_r=0.02, bushy=0.100, tail_up=10, tail_dark=0.0,
      back=(0.38, 0.128, 0.034), flank=(0.50, 0.190, 0.052), belly=(0.80, 0.74, 0.65), legs=(0.17, 0.065, 0.028), sock=0.95, dark=(0.030, 0.021, 0.018), stripe=0.0, hairy=1.0, tris=6200, run=1.4, face=(0.49, 0.185, 0.050), throat_pale=0.95, belly_line=0.28, marks=fox_marks,
      tufts=(T("ruff", 110, 0.085, wide=0.17, lift=0.25), T("cheek", 44, 0.100, wide=0.18, lift=0.30), T("tail", 150, 0.160, wide=0.14, lift=0.30, tone=1.1), T("britch", 30, 0.060)))})


# --- Birds ------------------------------------------------------------------------------------------------
#
# A bird carries its wings twice, folded on its sides and spread; each pose folds one pair away to nothing.

BIRD = dict(tall=0.5, body=0.40, deep=0.17, wide=0.12, tilt=18, neck=0.20, neck_up=70, neck_r=0.045, neck_r1=0.030, curve=0.0, head=0.055, bill=0.09, bill_r=0.018, bill_hook=0.0, bill_down=0.1, leg=0.24, leg_r=0.010, foot=0.07, web=False,
            span=1.0, chord=0.16, hand=0.50, fingers=0.0, point=0.35, tail=0.14, tail_w=0.08, tail_up=0, crest=0.0, wattle=0.0, wing_long=1.0,
            back=(0.3, 0.3, 0.3), breast=(0.6, 0.6, 0.6), belly=(0.7, 0.7, 0.7), neck_c=None, head_c=None, bill_c=(0.4, 0.2, 0.05), leg_c=(0.35, 0.16, 0.05), tip_c=(0.05, 0.05, 0.05), wing_c=None, under=None, tail_c=None, bald=0.0,
            iris=(0.10, 0.045, 0.015), eye=0.21, bill_wide=1.0, bill_tip=None, bill_at=0.76, crest_c=(0.7, 0.65, 0.55), edge_c=None, scallop=0.040, trail=0.25, tail_n=9, tail_sag=0.0, tail_dark=True, fork=0.0, talon=1.0, brow=0.0, thigh=1.0, fluff=(), tone=1.0,
            pattern=0, pat_col=(0.1, 0.08, 0.06), pat_scale=1.0, tris=2600, beats=0.42, flies=True, run_t=1.0, swim=False)


def bird(name, **kw):
    q = {**BIRD, **kw}
    for k in ("back", "breast", "belly", "neck_c", "head_c", "wing_c", "tail_c", "under", "edge_c"):
        q[k] = None if q[k] is None else tuple(np.array(q[k]) * q["tone"])
    H = q["tall"]                       # to the top of the back
    b = Beast(name, H, q["body"], q["tris"])
    L, D, W = q["body"], q["deep"], q["wide"]
    a = math.radians(q["tilt"])
    ax, up = v3(0, math.cos(a), math.sin(a)), v3(0, -math.sin(a), math.cos(a))
    mid = v3(0, 0, H - D * 0.5)
    P = lambda x, y, z: mid + v3(1, 0, 0) * x + ax * y + up * z
    size = max(H, L)
    S = Flesh((0, -L * 0.75 - q["tail"], -0.02 * size), (W * 0.8 + 0.05 * size, L * 0.6 + q["neck"] + q["head"] * 2 + q["bill"], H + q["neck"] * 1.1 + q["head"] * 2.5 + q["crest"]), size * 0.0088)
    S.tube([(*P(0, -0.54 * L, 0.12 * D), W * 0.12, D * 0.08, D * 0.08), (*P(0, -0.40 * L, 0.07 * D), W * 0.25, D * 0.18, D * 0.22), (*P(0, -0.24 * L, 0.02 * D), W * 0.38, D * 0.33, D * 0.38), (*P(0, -0.02 * L, 0), W * 0.48, D * 0.45, D * 0.50), (*P(0, 0.18 * L, 0), W * 0.50, D * 0.46, D * 0.53),
            (*P(0, 0.34 * L, 0.03 * D), W * 0.40, D * 0.36, D * 0.42), (*P(0, 0.46 * L, 0.10 * D), W * 0.18, D * 0.18, D * 0.20)], 0.02 * size, 34)
    S.tube([(*P(0, 0.40 * L, -0.12 * D), W * 0.10, D * 0.14, D * 0.16), (*P(0, 0.20 * L, -0.30 * D), W * 0.08, D * 0.14, D * 0.24), (*P(0, -0.10 * L, -0.32 * D), W * 0.08, D * 0.12, D * 0.18)], 0.035 * size, 14)      # the keel of the breast
    n = math.radians(q["neck_up"])
    base = P(0, 0.36 * L, 0.10 * D)
    way = v3(0, math.cos(n), math.sin(n))
    side = v3(0, -way[2], way[1])
    top = base + way * q["neck"]
    n1 = base + way * q["neck"] * 0.34 + side * q["curve"] * -0.16 * q["neck"]
    n2 = base + way * q["neck"] * 0.70 + side * q["curve"] * 0.12 * q["neck"]
    r0, r1, hr = q["neck_r"], q["neck_r1"], q["head"] * 0.5
    S.tube([(*P(0, 0.22 * L, 0.02 * D), r0 * 1.3, r0 * 1.4, r0 * 1.4), (*base, r0 * 1.08, r0 * 1.15, r0 * 1.15), (*n1, lerp(r0, r1, 0.5), lerp(r0, r1, 0.5), lerp(r0, r1, 0.5)), (*n2, lerp(r0, r1, 0.9), lerp(r0, r1, 0.9), lerp(r0, r1, 0.9)), (*top, r1, r1, r1)], 0.03 * size, 26)
    skull = top + v3(0, hr * 0.45, hr * 0.35)
    S.ball(skull, (hr * 0.84, hr * 1.18, hr * 0.94), 0.02 * size, (-6, 0, 0))
    fold = 1.3 * S.step
    S.tube([(*(skull + v3(0, hr * 0.50, -hr * 0.02)), hr * 0.60, hr * 0.60, hr * 0.58), (*(skull + v3(0, hr * 0.86, -hr * 0.10)), min(q["bill_r"] * q["bill_wide"] * 1.02, hr * 0.62), min(q["bill_r"] * 1.35, hr * 0.60), min(q["bill_r"] * 0.80, hr * 0.5))], hr * 0.30, 8)      # the face runs down to the bill
    eye_at = skull + v3(hr * 0.70, hr * 0.42, hr * 0.24)
    S.both(skull + v3(hr * 0.42, -hr * 0.05, -hr * 0.36), (hr * 0.42, hr * 0.60, hr * 0.42), hr * 0.30)                        # cheeks
    S.tube([(*(eye_at + v3(-hr * 0.22, hr * 0.42, hr * 0.12)), hr * 0.12, hr * 0.10, hr * 0.10), (*(eye_at + v3(-hr * 0.06, hr * 0.02, hr * (0.27 - 0.05 * q["brow"]))), hr * (0.13 + 0.10 * q["brow"]), hr * 0.12, hr * 0.12), (*(eye_at + v3(-hr * 0.14, -hr * 0.42, hr * 0.12)), hr * 0.12, hr * 0.10, hr * 0.10)], hr * 0.16, 10)     # brows
    S.both(eye_at + v3(hr * 0.18, 0, 0), (hr * 0.20, hr * 0.27, hr * 0.24), fold, cut=True)
    # Thighs.
    hipx = W * 0.27
    hip = P(hipx, -0.04 * L, -0.12 * D)
    stand = v3(hipx * 1.02, hip[1] + 0.02 * L, 0)
    knee = v3(hipx * 1.1, hip[1] + 0.13 * L, H - D * 0.93)
    ankle = v3(hipx * 1.02, stand[1] - 0.055 * L - 0.03 * q["leg"], max(q["leg"] * 0.52, 0.012 * size))
    th = q["thigh"]
    S.tube([(*hip, W * 0.17 * th, D * 0.27 * th, D * 0.27 * th), (*(hip * 0.4 + knee * 0.6), W * 0.14 * th, D * 0.21 * th, D * 0.22 * th), (*lerp(knee, ankle, 0.32), q["leg_r"] * 2.2 * th, q["leg_r"] * 2.9 * th, q["leg_r"] * 2.9 * th), (*lerp(knee, ankle, 0.60), q["leg_r"] * 1.15, q["leg_r"] * 1.3, q["leg_r"] * 1.3), (*lerp(knee, ankle, 0.80), q["leg_r"] * 0.8, q["leg_r"] * 0.9, q["leg_r"] * 0.9)], 0.015 * size, 20)
    b.solid = S
    b.ease = 4
    # Bones.
    b.neck = (np.array([base, n1, n2, top, skull + v3(0, hr, 0)]), max(r0 * 0.8, hr))
    b.bone("Body", mid, P(0, 0.1 * L, 0), None, D * 0.5, D * 0.5)
    b.bone("Neck1", base, n1, "Body", r0 * 1.1, lerp(r0, r1, 0.5))
    b.bone("Neck2", n1, top, "Neck1", lerp(r0, r1, 0.5), r1)
    b.bone("Head", top, skull + v3(0, hr * 1.2 + q["bill"], 0), "Neck2", hr, hr * 0.7)
    tail0 = P(0, -0.46 * L, 0.08 * D)
    tw = rot('x', -q["tail_up"]) @ -ax
    b.bone("Tail", tail0, tail0 + tw * q["tail"], "Body", D * 0.12, D * 0.12)
    b.pair("Up", hip, knee, "Body", D * 0.2, D * 0.12, False)
    b.pair("Shin", knee, ankle, "Up", D * 0.10, q["leg_r"] * 1.5)
    b.pair("Shank", ankle, stand + v3(0, 0, 0.004), "Shin", q["leg_r"] * 1.2, q["leg_r"] * 1.2)
    b.pair("Toes", stand, stand + v3(0, q["foot"], 0), "Shank", q["leg_r"] * 1.6, q["foot"] * 0.6)
    half = q["span"] * 0.5
    root = P(W * 0.30, 0.20 * L, 0.24 * D)
    wrist = root + v3(half * (1 - q["hand"]), 0.05 * half, 0.02 * half)
    tip = root + v3(half - W * 0.30, -0.10 * half * q["point"] * 2, 0.0)
    b.pair("Arm", root, wrist, "Body", 0.02 * size, 0.02 * size, False)
    b.pair("Hand", wrist, tip, "Arm", 0.02 * size, 0.02 * size)
    b.pair("Fold", root, P(W * 0.42, -0.4 * L, 0.05 * D), "Body", 0.02 * size, 0.02 * size, False)

    back, breast, belly = (np.array(q[k]) for k in ("back", "breast", "belly"))
    neck_c = np.array(q["neck_c"]) if q["neck_c"] is not None else breast
    head_c = np.array(q["head_c"]) if q["head_c"] is not None else neck_c
    wing_c = np.array(q["wing_c"]) if q["wing_c"] is not None else back
    tail_c = np.array(q["tail_c"]) if q["tail_c"] is not None else back
    tip_c = np.array(q["tip_c"])

    def paint(p, nn):
        c = p - mid
        y, z = c @ ax / L, c @ up / D
        rag = 0.05 * el.fbm(p / size * 9.0, 4, 3)
        rgb = el.mix(back, breast, st(0.18, -0.10, z + rag))
        rgb = el.mix(rgb, belly, st(-0.16, -0.36, z + rag) * st(0.30, 0.10, y))
        al = (p - base) @ way / q["neck"]
        nk = st(0.06, 0.22, al + rag * 0.6) * (y > 0.22)
        rgb = el.mix(rgb, neck_c, nk)
        hd = st(0.70, 0.85, al + rag * 0.4) * (y > 0.22)
        rgb = el.mix(rgb, head_c, hd)
        leggy = st(H - D * 1.02, H - D * 1.12, p[:, 2]) * (y < 0.25) * (np.abs(p[:, 0]) > hipx * 0.4) * (al < 0.1)
        rgb = el.mix(rgb, np.array(q["leg_c"]), leggy * st(0.5, 0.75, (H - D - p[:, 2]) / max(H - D - ankle[2], 1e-3)))
        rgb = rgb * (0.90 + 0.16 * el.fbm(p / size * np.array([30.0, 14.0, 22.0]), 9, 2))[:, None]
        rgb = el.mix(rgb, tip_c * 0.5 + rgb * 0.3, 0.75 * st(hr * 0.36, hr * 0.24, np.linalg.norm(np.abs(p) * np.array([1, 0, 0]) + p * np.array([0, 1, 1]) - eye_at, axis=1)))
        rgb = rgb * (1 - 0.35 * st(0.5, 1.1, np.abs(p[:, 0]) / (W * 0.5) * st(0.3, 0.0, y)) * (z < -0.1))[:, None]           # shade where the wing meets the flank
        kind = np.where(nk * q["bald"] > 0.5, 0.0, 0.5)
        return rgb, kind, (1 - nk) * (1 - leggy), np.clip(1 - 0.35 * nk - 0.45 * hd, 0, 1)

    b.paint = paint
    neck_at = lambda p: (p - base) @ way / q["neck"] * (p[:, 1] > base[1] - r0 * 2)
    places = {
        "hackle": lambda p, n: st(-0.05, 0.10, neck_at(p)) * st(0.92, 0.72, neck_at(p)),
        "ruff": lambda p, n: st(-0.12, 0.02, neck_at(p)) * st(0.42, 0.25, neck_at(p)),
        "body": lambda p, n: st(H - D * 1.02, H - D * 0.85, p[:, 2]) * (neck_at(p) < 0.05),
        "thigh": lambda p, n: st(H - D * 0.80, H - D * 0.98, p[:, 2]) * st(ankle[2], lerp(ankle[2], H - D, 0.5), p[:, 2]) * (p[:, 1] < base[1]),
        "rump": lambda p, n: st(-0.28 * L, -0.42 * L, (p - mid) @ ax),
    }
    for spec in q["fluff"]:
        b.tufts.append({**spec, "where": places[spec["at"]]})
    b.keep = lambda p: st(0.55, 0.8, (p - base) @ way / q["neck"]) * (p[:, 1] > base[1] - r0)

    # Its feathers as the shader draws them: rows from the head to the tail, and how far round from the back.
    def rows_of(p):
        c = p - mid
        x, y, z = c[:, 0], c @ ax, c @ up
        on_neck = st(0.0, 0.10, (p - base) @ way / q["neck"]) * (y > 0.30 * L)
        far = lerp(y, 0.38 * L + (p - base) @ way, on_neck)
        beside = lerp(z, (p - base) @ side, on_neck)
        around = np.arctan2(np.abs(x), beside) / math.pi
        fine = q["scallop"] * size
        return np.stack([around * math.pi * 0.5 * (W + D) * 0.5 / fine * lerp(1.0, 0.5, on_neck) + 0.31, 40.0 - far / fine], 1)
    b.wrap = rows_of

    def shield(t, h):
        """A point of the folded wing: t from the shoulder to the tip, h from its lower edge to its upper."""
        wl = q["wing_long"]
        deep = D * 0.40 * math.sin(math.pi * min(t * 0.88 + 0.07, 1)) ** 0.7 * (1 - 0.86 * min(t, 1.0) ** 3)
        bulge = W * (0.545 * math.cos(h * 0.95) * (1 - 0.62 * max(t - 0.45, 0) ** 1.3 * 1.75) * (0.82 + 0.18 * math.sin(math.pi * min(t * 1.6, 1))))
        return P(bulge + 0.004 * size, lerp(0.30, -0.56 * wl, t) * L - abs(min(h, 0)) * 0.05 * L * t, D * 0.13 + h * deep - 0.02 * D * t)

    def laid(t0, t1, h0, h1, wide, out, tip, lod):
        """A feather lying along the folded wing."""
        cuts = ((0.0, 0.70), (0.35, 1.0), (0.72, 0.98), (0.92, 0.62), (1.0, 0.12)) if lod == 0 else ((0.0, 0.8), (0.65, 1.0), (1.0, 0.25))
        v, al, ac = [], [], []
        for s, w in cuts:
            t, h = lerp(t0, t1, s), lerp(h0, h1, s)
            c = shield(t, h)
            d = shield(t + 0.02, h + (h1 - h0) * 0.02) - shield(t - 0.02, h - (h1 - h0) * 0.02)
            o = unit(np.cross(d, shield(t, h - 0.05) - shield(t, h + 0.05)))
            o = o if o[0] > 0 else -o
            over = unit(np.cross(d, o))
            over = over if over[2] > 0 else -over
            for a in (-1, 0, 1):
                v.append(c + over * a * w * wide + o * (out * (1 - 0.25 * s) + (0.10 if a == 0 else -0.05 * a) * wide))
                al.append(s)
                ac.append(abs(a))
        f = []
        for i in range(len(cuts) - 1):
            for j in range(2):
                a, c, d, e = i * 3 + j, i * 3 + j + 1, (i + 1) * 3 + j + 1, (i + 1) * 3 + j
                f += [(a, c, d), (a, d, e)]
        v, f = np.array(v), np.array(f)
        if normals(v, f)[:, 0].mean() < 0:
            f = f[:, ::-1]
        return v, f, np.array(al), np.array(ac)

    # The spread wing: how far forward its front edge lies, and how deep it is, along the way out.
    elbow = 1 - q["hand"]
    x0 = root[0] * 0.6

    def lead(t):
        return root[1] + half * (0.055 * math.sin(math.pi * min(t / max(elbow, 0.05) * 0.5, 0.5)) - 0.30 * q["point"] * max(t - elbow, 0) ** 1.4 / q["hand"])

    def chord(t):
        c = q["chord"] * ((1 - 0.10 * t) if t < elbow else (0.90 + 0.10 * elbow) * max(1 - (min(t - elbow, q["hand"]) / q["hand"]) ** (1.3 + 1.6 * (1 - q["point"])), 0) ** 0.62)
        return max(c, q["chord"] * 0.05)

    def spot(t, s):
        """A point of the spread wing's middle sheet: s from its front edge to its hind one."""
        return v3(x0 + (half - x0) * t, lead(t) - chord(t) * s, root[2] + 0.02 * half * math.sin(math.pi * min(t, 1)) + 0.10 * q["chord"] * math.sin(math.pi * min(s, 1) ** 0.7) * (1 - 0.5 * t))

    margin = np.array(q["edge_c"]) if q["edge_c"] is not None else None

    def vane(c, al, ac, tipped=0.0, own=1.0):
        """The colour of one feather: darker along the shaft, its margin paler, its end the tips' colour."""
        rgb = np.broadcast_to(np.asarray(c, float), (len(al), 3)) * (own * (0.86 + 0.20 * ac))[:, None]
        rgb = el.mix(rgb, tip_c, tipped * st(0.45, 0.95, al))
        return rgb if margin is None else el.mix(rgb, margin, 0.75 * np.maximum(ac * st(0.1, 0.5, al), st(0.85, 1.0, al)) * (1 - tipped))

    def bits(lod):
        out = []
        sides = (8, 5, 3)[lod]
        rng = np.random.default_rng(11)

        def pair_of(v, f, c, kind, pat, hair, who, more=None):
            out.append((v, f, c, kind, pat, hair, who + "_L", more or {}))
            m = dict(more or {})
            if "flow" in m:
                m["flow"] = np.asarray(m["flow"]) * v3(-1, 1, 1)
            out.append((*mirror((v, f)), c, kind, pat, hair, who + "_R", m))

        # The bill: an upper half that hooks over a lower one, with a dark line between them.
        b0 = skull + v3(0, hr * 0.86, -hr * 0.10)
        bl, br = q["bill"], q["bill_r"]
        path = np.array(curve([b0 - v3(0, bl * 0.12, 0), b0 + v3(0, bl * 0.45, -bl * q["bill_down"] * 0.25), b0 + v3(0, bl * 0.85, -bl * q["bill_down"] * 0.7), b0 + v3(0, bl * (1 - 0.3 * q["bill_hook"]), -bl * (q["bill_down"] + 0.35 * q["bill_hook"]))], (8, 5, 3)[lod]))
        bc = np.array(q["bill_c"])
        end_c = bc * 0.35 if q["bill_tip"] is None else np.array(q["bill_tip"])
        for upper in ((True, False) if lod < 2 else (True,)):
            rings, al = [], []
            m = (7, 5, 4)[lod]
            stop = len(path) if upper else max(len(path) - 1, 3)
            for i in range(stop):
                t = i / (len(path) - 1)
                d = unit(path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)])
                over = v3(0, -d[2], d[1])
                w = br * q["bill_wide"] * ((1 - 0.70 * t ** 1.7) if q["bill_wide"] <= 1.2 else (1 - 0.34 * t ** 3) * (0.90 + 0.18 * t)) * (1.0 if t < 1 else 0.55)
                h = br * (1.30 if upper else 0.62) * (1 - 0.74 * t ** 1.3)
                a = np.linspace(0, math.pi, m - 1)
                ring = [path[i] + v3(1, 0, 0) * w * math.cos(k) + over * h * math.sin(k) ** 0.85 * (1 if upper else -1) - over * br * 0.06 * (0 if upper else 1) for k in a]
                rings.append(np.array(ring + [path[i] - over * h * (0.10 if upper else -0.05)]))
                al += [t] * m
            v, f = ws.loft(rings, (False, True))
            al = np.array(al + [al[-1]])
            c = el.mix(bc * (1.0 if upper else 0.82), end_c, st(q["bill_at"], q["bill_at"] + 0.12, al))
            along_edge = np.tile(np.abs(np.cos(np.concatenate([np.linspace(0, math.pi, m - 1), [0]]))), len(rings))
            c = el.mix(c, c * 0.30, 0.8 * st(0.94, 1.0, np.append(along_edge, 0.0)))
            out.append((v, f, c, 0.8, 0, 0, "Head", {"hard": True, "sharp": 50.0, "flow": (0, 1, 0)}))
        if lod < 2:
            for s in (1, -1):
                v, f, c = eyeball(eye_at * v3(s, 1, 1), hr * q["eye"], v3(s, 0.30, 0.10), q["iris"], lod)
                out.append((v, f, c, 1.0, 0, 0, "Head", {"sky": 0.95}))
        red = np.array((0.42, 0.022, 0.016))
        if q["wattle"]:                    # a comb of flat spikes and two hanging lobes
            n = (5, 4, 2)[lod]
            for k in range(n):
                t = k / (n - 1)
                a = lerp(0.95, -0.75, t)
                c = skull + v3(0, math.sin(a) * hr * 1.10, math.cos(a) * hr * 0.86)
                o = unit(v3(0, math.sin(a) - 0.45, math.cos(a) + 0.1))
                along = v3(0, math.cos(a), -math.sin(a))
                h = q["crest"] * (0.55 + 0.45 * math.sin(math.pi * (0.2 + 0.7 * t)))
                g = hr * 1.7 / n * 1.05
                x = v3(hr * 0.13, 0, 0)
                v = np.array([c + along * g + x, c - along * g + x, c - along * g - x, c + along * g - x, c + o * h * 0.55 + along * g * 0.45 + x * 0.5, c + o * h * 0.55 - along * g * 0.55 + x * 0.5, c + o * h * 0.55 - along * g * 0.55 - x * 0.5, c + o * h * 0.55 + along * g * 0.45 - x * 0.5, c + o * h - along * g * 0.25])
                f = np.array([(0, 1, 5), (0, 5, 4), (1, 2, 6), (1, 6, 5), (2, 3, 7), (2, 7, 6), (3, 0, 4), (3, 4, 7), (4, 5, 8), (5, 6, 8), (6, 7, 8), (7, 4, 8)])
                if np.einsum('ij,ij->i', normals(v, f), v - v.mean(0)).sum() < 0:
                    f = f[:, ::-1]
                out.append((v, f, red[None] * (0.8 + 0.5 * np.array([0, 0, 0, 0, .5, .5, .5, .5, 1]))[:, None], 0.0, 0, 0, "Head", {"hard": True}))
            if lod < 2:
                for s in (1, -1):
                    v, f = ball((0, 0, 0), 1.0, (10, 6)[lod])
                    v = v * np.array([0.16, 0.36 + 0.10, 1.0]) * q["wattle"]
                    v[:, 1] *= 1 - 0.35 * np.clip(v[:, 2] / q["wattle"], 0, 1)
                    out.append((v + skull + v3(s * hr * 0.24, hr * 0.98, -hr * 0.72 - q["wattle"] * 0.55), f, red, 0.0, 0, 0, "Head"))
        elif q["crest"]:
            for k in range((9, 4, 2)[lod]):
                a, s = rng.uniform(-0.55, 0.55), rng.uniform(0, 1)
                r = skull + v3(a * hr * 0.6, -hr * (0.2 + 0.6 * s), hr * 0.80)
                v, f, al, ac = plume(r, v3(a * 0.8, -0.65 - 0.5 * s, 0.75 - 0.5 * s), v3(0, 0.7, 0.7), q["crest"] * rng.uniform(0.75, 1.2), q["crest"] * (0.12, 0.2, 0.3)[lod], 0.3, 0.2, min(lod, 1))
                out.append((v, f, np.array(q["crest_c"]) * (0.75 + 0.35 * al)[:, None], 0.5, 0, 0.8, "Head"))
        # Legs with scutes down the front, and toes with claws.
        lc, lr = np.array(q["leg_c"]), q["leg_r"]
        k = (15, 5, 3)[lod]
        rough = [1 + 0.07 * (i % 2) * (lod == 0) for i in range(k)]
        line = np.array([lerp(knee, ankle, 0.45), lerp(knee, ankle, 0.92), ankle, lerp(ankle, stand, 0.06), lerp(ankle, stand, 0.5), stand + v3(0, 0, lr * 0.9)])
        thick = [1.00, 1.05, 1.45, 1.30, 0.84, 1.12]
        far = np.array([0, 0.36, 0.42, 0.48, 0.74, 1.0]) if lod < 2 else np.array([0, 0.36, 0.5, 0.52, 0.74, 1.0])
        pick = np.unique(np.concatenate([np.linspace(0, 1, k), [0.42]])) if lod < 2 else np.array([0, 0.5, 1.0])
        pts = np.stack([np.interp(pick, far, line[:, i]) for i in range(3)], 1)
        v, f, al = sweep(pts, [lr * float(np.interp(p, far, thick)) * (1 + 0.07 * (i % 2) * (lod == 0)) for i, p in enumerate(pick)], sides, 1.12)
        cut = v[:, 2] < ankle[2] + 1e-4
        ring_i = np.minimum(np.arange(len(v)) // sides, len(pick) - 1)
        c = lc[None] * np.where(ring_i % 2 == 0, 0.80, 1.08)[:, None] if lod == 0 else np.broadcast_to(lc, (len(v), 3))
        for s, tag in ((1, "_L"), (-1, "_R")):
            vv, ff = (v, f) if s == 1 else mirror((v, f))
            out.append((vv, ff, c, 0.8, 0, 0, Bones({"Shin" + tag: ~cut, "Shank" + tag: cut})))
        ft = q["foot"]
        toes = [(-30, 0.92), (0, 1.10), (30, 0.92), (180, 0.34)] if lod < 2 else [(0, 1.1)]
        ends = []
        for ang, l in toes:
            d = v3(math.sin(math.radians(ang)), math.cos(math.radians(ang)), 0)
            z = lambda t: lr * (0.95 - 0.52 * t)
            n = (7, 3, 2)[lod]
            p = [stand + d * ft * l * t * 0.86 + v3(0, 0, z(t) + lr * 0.35 * math.sin(math.pi * t)) for t in np.linspace(0, 1, n)]
            v, f, al = sweep(p, [lr * (0.95 - 0.45 * t) * (1 + 0.10 * (i % 2)) for i, t in enumerate(np.linspace(0, 1, n))], max(sides - 2, 3), 0.85)
            pair_of(v, f, lc * (0.82 + 0.22 * (al * n % 2 < 1))[:, None], 0.8, 0, 0, "Toes")
            ends.append((d, l))
            if lod < 2 and not q["web"]:
                v, f = claw(p[-1], d + v3(0, 0, 0.1), max(ft * 0.20 * q["talon"], lr * 1.2), lr * 0.62, 4 if lod == 0 else 3, 0.6)
                pair_of(v, f, lc * 0.22 + 0.01, 0.8, 0, 0, "Toes", {"hard": True})
        if q["web"] and lod < 2:
            for (d0, l0), (d1, l1) in ((ends[0], ends[1]), (ends[1], ends[2])):
                m = (4, 2)[lod]
                v = [stand + v3(0, 0, lr * 0.45)]
                for i in range(m + 1):
                    t = i / m
                    v.append(stand + unit(lerp(d0, d1, t)) * ft * lerp(l0, l1, t) * (0.86 - 0.20 * math.sin(math.pi * t)) + v3(0, 0, lr * 0.32))
                pair_of(np.array(v), np.array([(0, i + 2, i + 1) for i in range(m)]), lc * 0.72, 0.0, 0, 0, "Toes", {"nor": np.tile(v3(0, 0, 1), (m + 2, 1))})
        # The folded wing: small feathers over the shoulder, then three rows of long ones, each lying over the next.
        g, m = (9, 6, 3)[lod], (7, 5, 3)[lod]
        end = 0.62 if lod < 2 else 1.0
        v = np.array([shield(end * i / g, j / (m - 1) * 2 - 1) for i in range(g + 1) for j in range(m)])
        t, h = np.repeat(np.arange(g + 1) / g * end, m), np.tile(np.arange(m) / (m - 1) * 2 - 1, g + 1)
        f = np.array([tri for i in range(g) for j in range(m - 1) for tri in ((i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1), (i * m + j, (i + 1) * m + j + 1, i * m + j + 1))])
        if normals(v, f)[:, 0].mean() < 0:
            f = f[:, ::-1]
        c = el.mix(np.broadcast_to(wing_c, (len(v), 3)) * (0.92 + 0.12 * h)[:, None], tip_c, st(0.62, 0.95, t))
        fine = q["scallop"] * size * 1.15
        pair_of(v, f, c, 0.5, 0.8, 0.3, "Fold", {"wrap": np.stack([h * D * 0.36 / fine + 9.0, t * L * 0.86 / fine + 3.0], 1), "flow": -ax})
        if lod < 2:
            half_deep = 0.40 * D
            for (n, t0, t1, h0, h1, e0, e1, o, dark, long) in (
                    ((5, 0.54, 1.00, 0.30, -0.55, 0.45, -0.45, 0.003, 1.0, 1.25), (7, 0.36, 0.76, 0.72, -0.72, 0.72, -0.50, 0.007, 0.35, 1.05), (8, 0.17, 0.50, 0.86, -0.90, 0.86, -0.84, 0.011, 0.0, 0.95)) if lod == 0 else
                    ((3, 0.54, 1.00, 0.25, -0.50, 0.35, -0.40, 0.003, 1.0, 1.5), (4, 0.30, 0.76, 0.70, -0.75, 0.70, -0.50, 0.007, 0.3, 1.1))):
                for i in range(n):
                    u = i / (n - 1)
                    v, f, al, ac = laid(t0, t1 - (0.16 * u if t0 > 0.5 else 0.05 * u), lerp(h0, h1, u), lerp(e0, e1, u), half_deep * abs(h0 - h1) / (n - 1) * 0.74 * long, (o - 0.0022 * u) * size, 0.0, lod)
                    c = vane(el.mix(wing_c, tip_c, np.array([0.55 * dark]))[0], al, ac, dark, 0.94 + 0.12 * (i % 2))
                    pair_of(v, f, c, 0.5, 0.5 if t0 < 0.5 else 0.2, 0.3, "Fold", {"flow": -ax})
        # The spread wing: a sleeve over the arm, and the long feathers fanned out behind it.
        if q["flies"]:
            under_c = np.array(q["under"]) if q["under"] is not None else el.mix(belly, wing_c, np.array([0.25]))[0]
            if lod == 2:
                n = 5
                v = np.array([spot(i / n, s) for i in range(n + 1) for s in (0.0, 0.5, 1.0)])
                t = np.repeat(np.arange(n + 1) / n, 3)
                f = np.array([tri for i in range(n) for j in range(2) for tri in ((i * 3 + j, i * 3 + j + 1, i * 3 + j + 4), (i * 3 + j, i * 3 + j + 4, i * 3 + j + 3))])
                who = st(elbow - 0.10, elbow + 0.10, t)
                for s, tone in ((1, wing_c), (-1, under_c)):
                    c = el.mix(np.broadcast_to(tone, (len(v), 3)), tip_c, st(0.60, 0.95, t))
                    vv, ff = v + v3(0, 0, s * 0.004 * size), f if s * normals(v, f)[:, 2].mean() > 0 else f[:, ::-1]
                    for tag, part in (("_L", (vv, ff)), ("_R", mirror((vv, ff)))):
                        out.append((*part, c, 0.5, 0, 0.1, Bones({"Arm" + tag: 1 - who, "Hand" + tag: who})))
            else:
                n1, n2 = ((9, 11), (5, 5))[lod]
                ns, cuts = (14, 7)[lod], ((0.0, 0.10, 0.26, 0.46), (0.0, 0.16, 0.46))[lod]
                last = elbow + 0.62 * q["hand"]
                for skin, tone in ((1, wing_c), (-1, under_c)):
                    v, t, s2 = [], [], []
                    for i in range(ns + 1):
                        u = i / ns * last
                        thin = 1 - 0.75 * st(elbow, last, np.float64(u))
                        for s in cuts:
                            thick = 0.060 * q["chord"] * math.sin(math.pi * min(s * 1.5 + 0.06, 0.96)) * (1 - 0.6 * u)
                            v.append(spot(u, s * thin) + v3(0, 0, skin * thick))
                            t.append(u)
                            s2.append(s)
                    v, t, s2 = np.array(v), np.array(t), np.array(s2)
                    nc = len(cuts)
                    f = np.array([tri for i in range(ns) for j in range(nc - 1) for tri in ((i * nc + j, (i + 1) * nc + j, (i + 1) * nc + j + 1), (i * nc + j, (i + 1) * nc + j + 1, i * nc + j + 1))])
                    if normals(v, f)[:, 2].mean() * skin < 0:
                        f = f[:, ::-1]
                    who = st(elbow - 0.10, elbow + 0.10, t)
                    c = np.broadcast_to(tone, (len(v), 3)) * (0.98 - 0.25 * st(0.3, 0.46, s2))[:, None]
                    wrap = np.stack([t * half / fine + 5.0, s2 * q["chord"] / fine + 3.0], 1)
                    for tag, part in (("_L", (v, f)), ("_R", mirror((v, f)))):
                        out.append((*part, c, 0.5, 0.0, 0.1, Bones({"Arm" + tag: 1 - who, "Hand" + tag: who}), {"wrap": wrap, "flow": (0, -1, 0)}))
                    for i in range(n2 + n1):
                        if i < n2:
                            t0 = (i + 0.5) / n2 * elbow
                            a0, a1 = spot(t0, 0.30), spot(t0 - 0.01, 1.0)
                            wide, dark = elbow * half / n2 * 0.66, q["trail"]
                        else:
                            u = (i - n2 + 0.5) / n1
                            a0 = spot(elbow + 0.60 * q["hand"] * u, 0.24 * (1 - 0.7 * u))
                            a1 = spot(elbow + q["hand"] * min(u ** 0.80 + 0.03, 1.0), 1.0)
                            a1 = a1 + unit(a1 - a0) * q["fingers"] * 0.16 * q["chord"]
                            wide, dark = q["hand"] * half / n1 * (0.82 - 0.30 * q["fingers"]), 1.0
                        lay = v3(0, 0, skin * 0.0016 * size - 0.0010 * size * (i % 2))
                        v, f, al, ac = plume(a0 + lay, a1 - a0, v3(-0.14, 0, 1), np.linalg.norm(a1 - a0), wide, 0.42, 0.0, lod, 0.05)
                        if normals(v, f)[:, 2].mean() * skin < 0:
                            f = f[:, ::-1]
                        t0 = (a0[0] - x0) / (half - x0)
                        w = float(st(elbow - 0.10, elbow + 0.10, np.float64(t0)))
                        c = vane(tone * (0.92 if skin > 0 else 0.86), al, ac, dark, 0.94 + 0.12 * (i % 2)) if dark else vane(tone * 0.92, al, ac, 0.0, 0.94 + 0.12 * (i % 2))
                        for tag, part in (("_L", (v, f)), ("_R", mirror((v, f)))):
                            out.append((*part, c, 0.5, 0.0, 0.1, {"Arm" + tag: 1 - w, "Hand" + tag: w}, {"flow": unit(a1 - a0) * v3(1 if tag == "_L" else -1, 1, 1), "sky": 1.0}))
        # The tail: a fan of feathers, laid flat, or cocked on edge.
        cocked = q["tail_up"] > 30
        thin = v3(1, 0, 0) if cocked else unit(np.cross(v3(1, 0, 0), tw)) * -1
        thin = thin if cocked or thin[2] > 0 else -thin
        n = (q["tail_n"], max(q["tail_n"] // 2, 3), 2)[lod]
        fan = math.atan2(q["tail_w"], q["tail"])
        for i in range(n):
            a = i / (n - 1) * 2 - 1
            for s in ((1, -1) if cocked and lod < 2 else (1,)):
                d = unit(tw + unit(np.cross(thin, tw)) * math.tan(a * fan * 0.95))
                sag = q["tail_sag"] * (0.6 + 0.4 * abs(a))
                layer = thin * (0.0018 * size * (1 - abs(a)) * 3 * s)
                over = v3(s, 0, 0.15) if cocked else thin
                v, f, al, ac = plume(tail0 - tw * 0.10 * L + layer, d, over, (q["tail"] + 0.10 * L) * (1 - 0.16 * a * a * (1 if q["tail_n"] < 14 else 0.4) + (q["fork"] * abs(a))), max(q["tail_w"] * 1.5 / n, 0.012 * size) * (1.6 if lod == 2 else 1.0), 0.5, 0.0, min(lod, 1), 0.08)
                v = v - v3(0, 0, 1) * (sag * q["tail"] * al ** 2.2)[:, None] - (ax * (sag * 0.5 * q["tail"] * al ** 2.2)[:, None] if cocked else 0)
                c = vane(tail_c, al, ac, 0.6 if q["tail_dark"] else 0.0, 0.90 + 0.18 * (i % 2)) if not q["wattle"] or q["tail_sag"] < 0.3 else tail_c * ((0.80 + 0.45 * al) * (0.90 + 0.18 * (i % 2)))[:, None]
                out.append((v, f, c, 0.5, 0.2, 0.2, "Tail", {"flow": d}))
        return out

    b.extras.append(bits)

    # Poses.
    sin = lambda t: math.sin(t * math.tau)
    tiny = np.eye(3) * 1e-4
    legs = ("_L", "_R")
    leg_len = max(knee[2], 0.02)

    def frame(root=(0, 0, 0), pitch=0, roll=0, neck1=0, neck2=0, head=0, yaw=0, tail=0, legs_at=None, tuck=None, flap=None, spread=None, shuffle=0):
        ps = Pose(b)
        ps.turn("Body", pitch, roll, 0, root)
        ps.turn("Neck1", neck1, 0, yaw * 0.3)
        ps.turn("Neck2", neck2, 0, yaw * 0.3)
        ps.turn("Head", head, 0, yaw * 0.6)
        ps.turn("Tail", tail)
        for s, tag in ((1, "_L"), (-1, "_R")):
            if flap is None:
                ps.turn("Arm" + tag, m=tiny)
                ps.turn("Hand" + tag, m=tiny)
                ps.turn("Fold" + tag, 0, 0, s * shuffle)
            else:
                ps.turn("Fold" + tag, m=tiny)
                ps.turn("Arm" + tag, flap[2] if len(flap) > 2 else 0, -s * flap[0], 0)
                ps.turn("Hand" + tag, 0, -s * flap[1], s * (flap[3] if len(flap) > 3 else 0))
        body = None
        for tag in legs:
            if tuck == "under":
                ps.turn("Up" + tag, m=tiny)
            elif tuck is not None:
                ps.turn("Up" + tag, tuck[0])
                ps.turn("Shin" + tag, tuck[1])
                ps.turn("Shank" + tag, tuck[2])
                ps.turn("Toes" + tag, tuck[3])
        if tuck is None:
            ps.solve("Tail")
            for tag in legs:
                dy, dz, fold = legs_at[tag] if legs_at else (0, 0, 0)
                B = lambda k: b.bones[b.at[k + tag]]
                hip_m = times(ps.m["Body"], about(B("Up")[1], rot('x', math.degrees(math.atan2(dy, leg_len)) * 0.35)))
                ps.m["Up" + tag] = hip_m
                k0 = on(hip_m, B("Shin")[1])
                foot = B("Toes")[1] + v3(0, dy, dz)
                l1, l2 = np.linalg.norm((B("Shin")[2] - B("Shin")[1])[1:]), np.linalg.norm((B("Toes")[1] - B("Shank")[1])[1:])
                an, end = two_bones(k0, l1, l2, foot, -1)
                for bn, p0, p1 in ((B("Shin"), k0, an), (B("Shank"), an, end)):
                    q1 = B("Toes")[1] if bn[0].startswith("Shank") else bn[2]
                    t = rot('x', swing(bn[1], q1, p0, p1))
                    m = np.zeros((3, 4))
                    m[:, :3], m[:, 3] = t, p0 - t @ bn[1]
                    ps.m[bn[0]] = m
                t = rot('x', -fold * 65)
                m = np.zeros((3, 4))
                m[:, :3], m[:, 3] = t, end - t @ B("Toes")[1]
                ps.m["Toes" + tag] = m
        ps.solve()
        return ps.m

    # How far down the neck goes for the bill to touch the ground.
    bill_tip = skull + v3(0, hr + q["bill"], -q["bill"] * q["bill_down"])
    peck = 0
    short = float(np.clip(1.25 - q["neck"] / max(H - D * 0.5, 1e-3), 0, 1))       # a short neck leaves it to the body
    lean, k1, k2 = 0.30 + 0.45 * short, 0.62 - 0.36 * short, 0.30 - 0.12 * short
    for k in range(0, 170, 2):
        ps = Pose(b)
        ps.turn("Body", -min(k, 70) * lean)
        ps.turn("Neck1", -k * k1)
        ps.turn("Neck2", -k * k2)
        ps.turn("Head", k * 0.10)
        ps.solve("Head")
        peck = k
        if on(ps.m["Head"], bill_tip)[2] < 0.03 * H:
            break

    def idle(t):
        if q["swim"] and False:
            pass
        look = 30 * math.tanh(3 * sin(t)) * (0.6 + 0.4 * sin(t * 2))
        return frame((0, 0, 0), pitch=1.0 * sin(t * 2), neck1=2 * sin(t), neck2=-2 * sin(t), head=4 * math.tanh(4 * sin(t * 2 + 0.2)), yaw=look, tail=4 * max(sin(t * 6), 0), shuffle=2.0 * max(sin(t * 3), 0) ** 4)

    def feed(t):
        w = 0.5 - 0.5 * math.cos(math.tau * min(t * 1.25, 1.0))
        d = min(w * 1.9, 1.0) * peck
        jab = 5 * sin(t * 7) * (d > peck * 0.8)
        return frame((0, 0, 0), pitch=-min(d, 70) * lean, neck1=-d * k1 + jab, neck2=-d * k2 + jab, head=d * 0.10 - jab * 2, yaw=6 * sin(t * 2) * (d > peck * 0.8), tail=6)

    def gait(duty, travel, lift, bob, stoop, thrust):
        def pose(t):
            at = {tag: step_path(t + (0 if tag == "_L" else 0.5), duty, travel, lift) for tag in legs}
            u = (2 * t) % 1.0             # the head holds still and then catches up
            hold = (0.5 - u / 0.65) if u < 0.65 else -0.5 + (u - 0.65) / 0.35
            return frame((0, 0, bob * H * abs(sin(t))), pitch=stoop, roll=2 * sin(t), neck1=-stoop * 0.6 - thrust * hold, neck2=thrust * hold * 1.3, head=-thrust * hold * 0.35 - stoop * 0.3, legs_at=at, tail=3 * sin(t * 2))
        return pose

    def sit(t):
        sink = H - D - 0.004 * size
        return frame((0, 0, -sink + 0.004 * H * sin(t * 2)), pitch=-q["tilt"] * 0.7, neck1=8 + 2 * sin(t), neck2=-6 - 2 * sin(t), head=2 * sin(t * 2), yaw=18 * sin(t), tuck="under")

    trail = (-46 + 0.9 * q["tilt"], -56, 34, -80)
    down = -q["tilt"]

    def flap(t):
        s, c = sin(t), math.cos(t * math.tau)
        return frame((0, 0, -0.10 * H * s * q["beats"] ** 0.5), pitch=down + 2 * c, neck1=q["fly_neck"][0], neck2=q["fly_neck"][1], head=q["fly_neck"][2] - 2 * c, tail=4 * c, flap=(34 * s + 8, 26 * sin(t - 0.13) - 4 * max(-c, 0), 8 * c, -26 * max(-c, 0)), tuck=trail)

    def glide(t):
        return frame((0, 0, 0), pitch=down + 0.8 * sin(t), roll=1.5 * sin(t + 0.2), neck1=q["fly_neck"][0], neck2=q["fly_neck"][1], head=q["fly_neck"][2], yaw=6 * sin(t), tail=2 * sin(t * 2), flap=(9 + 1.5 * sin(t), -4 + 2 * sin(t * 2 + 0.1), 0, 0), tuck=trail)

    walk_t, run_t = 0.78 * leg_len, 1.35 * leg_len * q["run_t"]
    root_s = math.sqrt(max(leg_len, 0.05))
    b.clips = {"idle": dict(seconds=4.0, pose=idle), "feed": dict(seconds=2.6, pose=feed), "walk": dict(seconds=1.25 * root_s, pose=gait(0.62, walk_t, 0.18 * leg_len, 0.010, 0, 9), stride=walk_t / 0.62),
               "run": dict(seconds=0.78 * root_s, pose=gait(0.40, run_t, 0.34 * leg_len, 0.05, -7, 4), stride=run_t / 0.40), "rest": dict(seconds=5.0, pose=sit)}
    if q["flies"]:
        b.clips["fly"] = dict(seconds=q["beats"], pose=flap)
        b.clips["glide"] = dict(seconds=5.0, pose=glide)
    b.meta = {"pattern": q["pattern"], "pat_col": list(q["pat_col"]), "pat_scale": q["pat_scale"] / size, "bare": False, "body": "bird", "span": q["span"], "belly": H - D, "cover": "feather", "head": [float(v) for v in skull + v3(0, hr * 0.5 + q["bill"] * 0.25, 0)], "head_long": hr * 2.4 + q["bill"] * 0.8 + q["crest"] * 0.5}
    return b


class Bones(dict):
    """A part carried by several bones, each with its share of every point."""


def feathered(name, **kw):
    BEASTS[name] = lambda: bird(name, **{"fly_neck": (-20, -10, 25), **kw})


FOWL = dict(tall=0.30, body=0.27, deep=0.135, wide=0.125, tilt=14, neck=0.10, neck_up=72, neck_r=0.040, neck_r1=0.022, head=0.044, bill=0.022, bill_r=0.008, bill_down=0.35, leg=0.15, leg_r=0.0052, foot=0.045, span=0.50, chord=0.15, hand=0.42, fingers=0.3, point=0.05, tail=0.17, tail_w=0.055, tail_up=52,
            crest=0.032, wattle=0.016, wing_long=0.8, back=(0.34, 0.125, 0.032), breast=(0.060, 0.038, 0.030), belly=(0.040, 0.030, 0.026), neck_c=(0.52, 0.250, 0.055), head_c=(0.50, 0.10, 0.045), bill_c=(0.44, 0.34, 0.17), leg_c=(0.32, 0.27, 0.13), tip_c=(0.018, 0.040, 0.036), tail_c=(0.016, 0.050, 0.044),
            beats=0.16, pattern=0, pat_col=(0.05, 0.030, 0.020), fly_neck=(-15, -10, 20), tris=2800, iris=(0.55, 0.22, 0.03), tail_n=9, tail_sag=0.42, tail_dark=False, thigh=1.15, tone=0.85, edge_c=(0.42, 0.18, 0.05), scallop=0.050,
            fluff=(T("hackle", 90, 0.24, wide=0.13, lift=0.10, hang=0.15, tone=1.35), T("rump", 34, 0.28, wide=0.12, lift=0.12, hang=0.5, tone=1.3)))
feathered("scrubfowl", **FOWL)
feathered("scrubfowl_kept", **{**FOWL, **dict(tall=0.32, deep=0.165, wide=0.155, tilt=6, tail=0.12, tail_w=0.050, tail_up=40, crest=0.020, back=(0.54, 0.40, 0.24), breast=(0.62, 0.50, 0.34), belly=(0.70, 0.62, 0.48), neck_c=(0.56, 0.41, 0.24), head_c=(0.55, 0.27, 0.15), tip_c=(0.19, 0.12, 0.075), tail_c=(0.33, 0.22, 0.13), tone=0.72, edge_c=(0.74, 0.62, 0.44), tail_sag=0.15, fluff=(T("hackle", 50, 0.16, wide=0.16, lift=0.10, hang=0.15, tone=1.15), T("rump", 30, 0.18, wide=0.2, lift=0.2, tone=1.1), T("thigh", 24, 0.12, wide=0.22, hang=0.5)))})
GOOSE = dict(tall=0.43, body=0.50, deep=0.22, wide=0.21, tilt=7, neck=0.31, neck_up=80, neck_r=0.052, neck_r1=0.030, curve=0.7, head=0.068, bill=0.058, bill_r=0.0165, bill_down=0.24, leg=0.19, leg_r=0.0095, foot=0.082, web=True, span=1.62, chord=0.25, hand=0.50, point=0.45, tail=0.14, tail_w=0.09, wing_long=1.05,
             back=(0.150, 0.125, 0.105), breast=(0.30, 0.255, 0.215), belly=(0.74, 0.71, 0.66), neck_c=(0.215, 0.175, 0.145), head_c=(0.150, 0.118, 0.095), bill_c=(0.72, 0.27, 0.06), leg_c=(0.66, 0.24, 0.06), tip_c=(0.040, 0.034, 0.030), under=(0.36, 0.33, 0.30), beats=0.36, pattern=6, pat_col=(0.25, 0.22, 0.19), swim=True, bill_wide=1.21, bill_tip=(0.62, 0.55, 0.45), bill_at=0.84, edge_c=(0.42, 0.38, 0.33), tone=0.72, trail=0.5,
             fly_neck=(-66, -10, 74), tris=3000)
feathered("greygoose", **GOOSE)
feathered("greygoose_kept", **{**GOOSE, **dict(deep=0.26, wide=0.25, tilt=16, back=(0.76, 0.74, 0.69), breast=(0.80, 0.78, 0.73), belly=(0.82, 0.80, 0.76), neck_c=(0.80, 0.78, 0.73), head_c=(0.80, 0.78, 0.73), tip_c=(0.70, 0.68, 0.63), under=(0.78, 0.76, 0.72), pattern=0, tone=0.90, edge_c=None, iris=(0.10, 0.20, 0.32), tail_dark=False, trail=0.0)})
feathered("stiltwader", tall=0.92, body=0.34, deep=0.165, wide=0.150, tilt=22, neck=0.52, neck_up=80, neck_r=0.032, neck_r1=0.018, curve=2.2, head=0.055, bill=0.105, bill_r=0.017, bill_down=0.62, bill_hook=0.4, leg=0.76, leg_r=0.0080, foot=0.075, web=True, span=1.50, chord=0.19, hand=0.52, point=0.40, tail=0.07, tail_w=0.05, wing_long=1.05,
          back=(0.78, 0.44, 0.42), breast=(0.80, 0.55, 0.52), belly=(0.80, 0.66, 0.62), neck_c=(0.80, 0.50, 0.47), head_c=(0.80, 0.58, 0.54), bill_c=(0.46, 0.17, 0.14), leg_c=(0.68, 0.215, 0.20), wing_c=(0.74, 0.215, 0.175), tip_c=(0.030, 0.020, 0.022), under=(0.72, 0.26, 0.22), beats=0.40, fly_neck=(-66, -12, 74), tris=3000, bill_tip=(0.018, 0.014, 0.014), bill_at=0.52, iris=(0.62, 0.45, 0.10), tone=0.80, scallop=0.022, tail_n=7,
          fluff=(T("rump", 26, 0.12, wide=0.14, lift=0.15, hang=0.6, tone=1.1),))
feathered("cliffwing", tall=0.25, body=0.37, deep=0.135, wide=0.115, tilt=16, neck=0.085, neck_up=52, neck_r=0.044, neck_r1=0.033, head=0.066, bill=0.052, bill_r=0.0095, bill_down=0.15, bill_hook=0.5, leg=0.10, leg_r=0.0055, foot=0.045, web=True, span=1.35, chord=0.145, hand=0.55, point=0.85, tail=0.11, tail_w=0.055, wing_long=1.2,
          back=(0.36, 0.40, 0.44), breast=(0.82, 0.82, 0.80), belly=(0.84, 0.84, 0.82), neck_c=(0.84, 0.84, 0.82), head_c=(0.84, 0.84, 0.82), wing_c=(0.40, 0.44, 0.48), bill_c=(0.70, 0.46, 0.06), leg_c=(0.10, 0.095, 0.09), tip_c=(0.025, 0.025, 0.028), under=(0.80, 0.80, 0.79), tail_c=(0.84, 0.84, 0.82), beats=0.34, fly_neck=(-22, -8, 26), bill_tip=(0.55, 0.05, 0.02), bill_at=0.80, iris=(0.62, 0.50, 0.12), brow=0.6, tone=0.88, scallop=0.034, trail=0.0, tail_dark=False)
feathered("seedflock", tall=0.085, body=0.095, deep=0.046, wide=0.043, tilt=24, neck=0.018, neck_up=58, neck_r=0.018, neck_r1=0.015, head=0.030, bill=0.0145, bill_r=0.0068, bill_down=0.15, leg=0.034, leg_r=0.0017, foot=0.016, span=0.21, chord=0.050, hand=0.52, point=0.45, tail=0.050, tail_w=0.013, wing_long=1.0,
          back=(0.27, 0.165, 0.085), breast=(0.52, 0.29, 0.135), belly=(0.70, 0.62, 0.48), head_c=(0.44, 0.12, 0.060), bill_c=(0.52, 0.36, 0.20), leg_c=(0.42, 0.20, 0.14), tip_c=(0.045, 0.032, 0.024), beats=0.10, tris=1500, fly_neck=(-15, -5, 20), pattern=0, pat_col=(0.09, 0.055, 0.032), tone=0.78, edge_c=(0.50, 0.33, 0.17), scallop=0.055, eye=0.24, bill_wide=0.95, fork=0.16, tail_n=7)
feathered("longstrider", tall=1.36, body=0.86, deep=0.46, wide=0.44, tilt=4, neck=0.82, neck_up=80, neck_r=0.085, neck_r1=0.042, curve=0.8, head=0.115, bill=0.100, bill_r=0.026, bill_down=0.22, leg=0.92, leg_r=0.026, foot=0.17, span=1.0, tail=0.36, tail_w=0.12, tail_up=31, wing_long=0.92, flies=False,
          back=(0.060, 0.048, 0.042), breast=(0.155, 0.110, 0.080), belly=(0.40, 0.33, 0.26), neck_c=(0.24, 0.30, 0.36), head_c=(0.25, 0.32, 0.40), bill_c=(0.10, 0.085, 0.07), leg_c=(0.30, 0.235, 0.17), tip_c=(0.70, 0.65, 0.57), tail_c=(0.55, 0.50, 0.43), bald=1.0, tris=4000, run_t=1.35, bill_wide=1.25, eye=0.30, iris=(0.16, 0.07, 0.02), tail_n=11, tail_sag=0.45, tail_dark=False, thigh=1.25, scallop=0.05, tone=0.9,
          fluff=(T("body", 190, 0.17, wide=0.18, lift=0.16, hang=0.75, tone=1.5), T("rump", 40, 0.17, wide=0.18, lift=0.2, hang=0.8, tone=1.8), T("ruff", 26, 0.05, wide=0.2, hang=0.5, tone=0.6)))
feathered("bonecrest", tall=0.62, body=0.54, deep=0.25, wide=0.24, tilt=34, neck=0.26, neck_up=48, neck_r=0.060, neck_r1=0.030, curve=1.6, head=0.078, bill=0.068, bill_r=0.020, bill_down=0.25, bill_hook=1.0, leg=0.24, leg_r=0.014, foot=0.095, span=2.45, chord=0.40, hand=0.46, fingers=0.55, point=0.08, tail=0.19, tail_w=0.13, crest=0.05, wing_long=1.12,
          back=(0.080, 0.056, 0.042), breast=(0.150, 0.110, 0.080), belly=(0.125, 0.092, 0.068), neck_c=(0.62, 0.50, 0.44), head_c=(0.58, 0.255, 0.175), bill_c=(0.40, 0.36, 0.29), leg_c=(0.34, 0.30, 0.25), tip_c=(0.022, 0.017, 0.015), under=(0.200, 0.155, 0.115), bald=1.0, brow=1.0, iris=(0.60, 0.30, 0.05), talon=1.7, thigh=1.30, edge_c=(0.24, 0.17, 0.115), crest_c=(0.72, 0.66, 0.57), scallop=0.044, tail_n=10,
          fluff=(T("ruff", 90, 0.13, wide=0.20, lift=0.45, hang=0.35, tone=1.15), T("thigh", 60, 0.11, wide=0.18, lift=0.12, hang=0.8, tone=1.3), T("body", 60, 0.09, wide=0.24, lift=0.12, tone=1.4)), pat_col=(0.72, 0.66, 0.57), beats=0.75, fly_neck=(-26, -8, 34), tris=3000)


# --- Fish, and the swimmers that breathe ------------------------------------------------------------------------

SWIM = dict(long=0.6, deep=0.17, wide=0.09, tail_deep=0.17, tail_long=0.13, tail_fork=0.5, dorsal=(0.10, -0.22, 0.09), dorsal2=None, anal=(-0.20, -0.32, 0.06), pect=0.09, belly_fin=0.06, nose=0.5, warm=False, barbel=0.0, beak=0.0,
            back=(0.08, 0.11, 0.12), side=(0.52, 0.55, 0.54), belly=(0.78, 0.79, 0.76), fin=(0.18, 0.19, 0.18), pattern=5, pat_col=(0.05, 0.06, 0.06), pat_scale=1.0, band=0.0, tris=2600, beat=0.55, hump=0.0, scale=0.024, iris=(0.85, 0.62, 0.18))


def swimmer(name, **kw):
    q = {**SWIM, **kw}
    L, D, W = q["long"], q["deep"], q["wide"]
    b = Beast(name, D, L, q["tris"])
    b.stands, b.reach = False, D * 1.5
    warm = q["warm"]
    S = Flesh((0, -0.56 * L, -D * 0.75 - 0.02 * L), (W * 0.8 + 0.03 * L, 0.56 * L + q["beak"], D * 0.75 + 0.05 * L), L * 0.0068)
    fold = 1.3 * S.step
    rows = [(0.50, 0.10, 0.10, -0.03), (0.44, 0.44 * q["nose"] / 0.5, 0.36 * q["nose"] / 0.5, -0.02), (0.34, 0.78, 0.68, 0), (0.18, 1.0, 0.94 + q["hump"], 0.0), (0.0, 0.98, 1.0, 0.0), (-0.16, 0.72, 0.78, 0.0), (-0.30, 0.40, 0.44, 0.01), (-0.40, 0.20, 0.26 if not warm else 0.20, 0.015), (-0.45, 0.13, 0.26 if not warm else 0.13, 0.015)]
    S.tube([(0, y * L, z * D, W * 0.5 * w, D * 0.5 * h, D * 0.5 * h) for y, w, h, z in rows], 0.01 * L, 44)
    girth = lambda y, i: float(np.interp(y, [r[0] for r in rows][::-1], [r[i] for r in rows][::-1])) * 0.5
    eye_y = 0.385 if not warm else 0.37
    er = 0.080 * D * min(1.0, 0.24 * L / D) if not warm else 0.040 * D
    eye_z = 0.07 * D if not warm else -0.02 * D
    eye = v3(W * girth(eye_y, 1) * math.sqrt(max(1 - (eye_z / (D * girth(eye_y, 2))) ** 2, 0.1)), eye_y * L, eye_z)
    if q["beak"]:
        S.tube([(0, 0.44 * L, -0.12 * D, W * 0.24, D * 0.14, D * 0.14), (0, 0.50 * L + q["beak"] * 0.5, -0.155 * D, W * 0.135, D * 0.080, D * 0.085), (0, 0.50 * L + q["beak"], -0.16 * D, W * 0.11, D * 0.055, D * 0.060)], 0.02 * L, 10)
        S.ball((0, 0.43 * L, 0.02 * D), (W * 0.24, 0.055 * L, D * 0.17), 0.03 * L)               # the melon of the brow
        S.tube([(0, 0.488 * L + q["beak"], -0.163 * D, W * 0.066, 0.012 * L, 0.012 * L), (0, 0.50 * L + q["beak"] * 0.5, -0.160 * D, W * 0.096, 0.012 * L, 0.012 * L), (0, 0.45 * L, -0.150 * D, W * 0.21, 0.012 * L, 0.012 * L), (0, 0.395 * L, -0.110 * D, W * 0.30, 0.014 * L, 0.014 * L)], fold * 0.5, 10)          # (it is shut: no light shows through)
        S.both(eye - v3(W * 0.02, 0, 0), (W * 0.05, 0.018 * L, D * 0.05), 0.012 * L)
        S.tube([(0, -0.10 * L, 0.42 * D, 0.012 * L, 0.02 * L, 0.02 * L), (0, -0.34 * L, 0.20 * D, 0.010 * L, 0.03 * L, 0.02 * L), (0, -0.43 * L, 0.05 * D, 0.008 * L, 0.02 * L, 0.02 * L)], 0.03 * L, 14)      # the ridge of the tail stock
        S.ball((0, 0.33 * L, 0.36 * D), (0.012 * L, 0.010 * L, 0.02 * L), fold, cut=True)          # the blowhole
    else:
        # The gill cover stands proud of the body with a step behind it; the cheek, the lips and the mouth.
        gy = 0.255
        S.both((W * girth(0.31, 1) * 0.72, 0.325 * L, -0.03 * D), (W * 0.14, 0.072 * L, D * girth(0.31, 2) * 0.70), 0.012 * L)
        slit = [(gy + 0.035 * (1 - (z / 0.75) ** 2) * -1 + 0.030, z) for z in np.linspace(0.62, -0.80, 7)]
        S.tube([(W * girth(y, 1) * math.sqrt(max(1 - z * z, 0.12)) * 1.02, y * L, z * D * girth(y, 2), 0.010 * L, 0.0052 * L, 0.0052 * L) for y, z in slit], fold * 0.6, 20, cut=True)
        S.tube([(0, 0.505 * L, -0.045 * D, W * 0.20, 0.0050 * L, 0.0050 * L), (0, 0.470 * L, -0.070 * D, W * 0.40, 0.0045 * L, 0.0045 * L), (0, 0.440 * L, -0.110 * D, W * 0.52, 0.0040 * L, 0.0040 * L)], fold * 0.5, 10, cut=True)
        S.both(eye, (er * 0.55, er * 1.45, er * 1.45), 0.008 * L)
        S.both(eye + v3(er * 0.45, 0, 0), (er * 0.55, er * 1.05, er * 1.05), fold * 0.4, cut=True)
        S.both((W * girth(0.44, 1) * 0.62, 0.446 * L, 0.06 * D), (0.006 * L, 0.006 * L, 0.006 * L), fold * 0.4, cut=True)          # nostrils
    b.solid = S
    b.ease = 1
    b.bone("Mid", (0, 0.0, 0), (0, 0.12 * L, 0), None, D * 0.5, D * 0.5)
    b.bone("Front", (0, 0.14 * L, 0), (0, 0.48 * L, 0), "Mid", D * 0.5, D * 0.35)
    b.bone("Back1", (0, -0.06 * L, 0), (0, -0.22 * L, 0), "Mid", D * 0.45, D * 0.3)
    b.bone("Back2", (0, -0.24 * L, 0), (0, -0.40 * L, 0), "Back1", D * 0.28, D * 0.14)
    b.bone("Fluke", (0, -0.43 * L, 0.01 * D), (0, -0.5 * L - q["tail_long"], 0), "Back2", D * 0.14, D * 0.2)
    b.pair("Pect", (W * 0.42, 0.24 * L, -0.18 * D), (W * 0.42 + q["pect"], 0.10 * L, -0.30 * D), "Front", 0.02 * L, 0.02 * L, False)
    back, side, belly, fin = (np.array(q[k]) for k in ("back", "side", "belly", "fin"))
    if not warm:              # rows of scales, overlapping toward the tail
        def scales(p):
            size = q["scale"] * L
            around = np.arctan2(np.abs(p[:, 0]) / W, p[:, 2] / D) / math.pi
            return np.stack([around * (W + D) * 0.82 / size + 0.27, 60.0 - p[:, 1] / size], 1)
        b.wrap = scales

    def paint(p, n):
        z, y = p[:, 2] / D, p[:, 1] / L
        rag = 0.05 * el.fbm(p / L * 12, 3, 3)
        if warm:              # a dark cape that dips below the fin, a grey flank, a clean belly, and a line from eye to flipper
            cape = 0.10 - 0.16 * np.exp(-((y - 0.02) / 0.13) ** 2) + 0.10 * st(0.2, 0.4, y)
            rgb = el.mix(side, back, st(cape - 0.02, cape + 0.05, z + rag * 0.4))
            low = -0.20 + 0.10 * np.exp(-((y + 0.22) / 0.10) ** 2)
            rgb = el.mix(rgb, belly, st(low + 0.02, low - 0.05, z + rag * 0.4))
            streak = st(0.030, 0.012, np.abs(z + 0.02 + (0.37 - y) * 1.35)) * st(0.22, 0.25, y) * st(0.38, 0.36, y)
            rgb = el.mix(rgb, back, 0.8 * streak)
            rgb = el.mix(rgb, back * 0.7, 0.70 * st(2.6, 1.6, np.linalg.norm((p * v3(0, 1, 1) - eye * v3(0, 1, 1)) / er, axis=1)))
            rgb = el.mix(rgb, back, 0.7 * st(0.49, 0.53, y) * (z > -0.165))
        else:
            rgb = el.mix(side, back, st(0.02, 0.30, z + rag))
            rgb = el.mix(rgb, belly, st(-0.10, -0.34, z + rag))
            head = st(0.255, 0.285, y)
            rgb = el.mix(rgb, el.mix(side * 0.92, back, st(-0.02, 0.16, z + rag)), 0.75 * head * (z > -0.25))
            if q["band"]:
                for y0 in (0.36, 0.06, -0.22):
                    rgb = el.mix(rgb, np.array(q["pat_col"]), q["band"] * st(0.046, 0.034, np.abs(y - y0 + 0.05 * z + 0.02 * np.cos(z * 9))))
                    rgb = el.mix(rgb, belly, 0.8 * q["band"] * st(0.010, 0.004, np.abs(np.abs(y - y0 + 0.05 * z + 0.02 * np.cos(z * 9)) - 0.050)))
            rgb = rgb * (1 - 0.30 * st(0.030, 0.006, np.abs(z - 0.03 - 0.02 * np.cos(y * 6))) * st(0.26, 0.22, y))[:, None]        # the line along the flank
            rgb = el.mix(rgb, back * 0.6, 0.5 * st(1.9, 1.3, np.linalg.norm((p * v3(0, 1, 1) - eye * v3(0, 1, 1)) / er, axis=1)))
        rgb = rgb * (0.94 + 0.10 * el.fbm(p / L * 40, 2, 2))[:, None]
        scaled = 0.0 if warm else st(0.285, 0.245, y)
        return rgb, np.zeros(len(p)), st(0.34, 0.24, y) * (0.0 if warm else 1.0), np.ones(len(p)) * scaled

    b.paint = paint
    b.keep = lambda p: np.maximum(st(0.20, 0.32, p[:, 1] / L) * 0.7, st(er * 4, er * 2, np.linalg.norm(np.abs(p) * v3(1, 0, 0) + p * v3(0, 1, 1) - eye, axis=1)))

    def bits(lod):
        out = []
        n, m = ((7, 7), (4, 3), (2, 3))[lod]
        ray = lambda k: 0.74 + 0.40 * (np.asarray(k) % 2)          # every other line of a fin is a ray, and darker

        def two(v, f, c, who, both=False, thick=0.0015):
            c = np.broadcast_to(c, (len(v), 3))
            for vv, ff, w in [(v, f, who)] + ([(*mirror((v, f)), who[:-1] + "R")] if both else []):
                nn = normals(vv, ff)
                t = np.broadcast_to(np.asarray(thick, float), (len(vv),))[:, None] * L
                out.append((vv + nn * t * 0.5, ff, c, 0.0, 0, 0, w))
                out.append((vv - nn * t * 0.5, ff[:, ::-1], c * 0.85, 0.0, 0, 0, w))

        # The tail is one fan, notched behind; it stands on edge in a fish and lies flat in a breather.
        k, span = (5, 3, 2)[lod], (16, 6, 2)[lod]
        v, f, c, t_of = [], [], [], []
        for i in range(k + 1):
            t = i / k
            for j in range(span + 1):
                u = j / span * 2 - 1
                y = -0.42 * L - q["tail_long"] * (0.15 + t * (1 - q["tail_fork"] * (1 - abs(u)) ** 1.2) * (1.0 + 0.12 * u * u)) * (1 - (0.07 * (j % 2) * t if not warm and lod == 0 else 0))
                w = u * (0.055 * D + (0.5 * q["tail_deep"] - 0.055 * D) * t ** (1.15 if warm else 0.85))
                if warm:          # swept back like a pair of blades
                    y -= q["tail_long"] * 0.25 * abs(u) ** 1.6 * t - q["tail_long"] * 0.10 * (1 - abs(u)) * t
                v.append((w, y, 0.01 * D) if warm else (0, y, 0.01 * D + w))
                tone = el.mix(fin * (ray(j) if not warm and lod == 0 else 1.0), back, np.array([0.45 * t * abs(u)]))[0]
                c.append(tone * (1.15 - 0.35 * t))
                t_of.append((1 - t) * (1 - 0.6 * abs(u)))
        for i in range(k):
            for j in range(span):
                a, d = i * (span + 1) + j, (i + 1) * (span + 1) + j
                f += [(a, d, d + 1), (a, d + 1, a + 1)]
        two(np.array(v), np.array(f), np.array(c), "Fluke", thick=0.002 + 0.010 * np.array(t_of) * warm)
        half = lambda y: girth(y, 2) * D

        def ridge(spec, sign):
            y0, y1, h = spec
            k = (12, 5, 2)[lod]
            v, f, c, th = [], [], [], []
            tall = 3
            for i in range(k + 1):
                t = i / k
                y = lerp(y0, y1, t)
                z0 = half(y) * 0.86
                rise = h * (math.sin(math.pi * min(t * 0.62 + 0.10, 1)) ** 0.8) * (1 - 0.5 * t) if not warm else h * max(1 - t, 0.0) ** 0.8 * min(t * 3.2, 1)
                rise *= (0.86 + 0.20 * (i % 2)) if not warm and lod == 0 else 1.0
                for j in range(tall):
                    s = j / (tall - 1)
                    v.append((0, y * L - rise * s ** 1.3 * (0.45 if not warm else 0.95), sign * (z0 + rise * s)))
                    c.append(fin * (ray(i) if not warm and lod == 0 else 1.0) * (0.80 + 0.35 * s))
                    th.append((1 - s) * math.sin(math.pi * min(max(t, 0.02), 0.98)))
            for i in range(k):
                for j in range(tall - 1):
                    a, d = i * tall + j, (i + 1) * tall + j
                    f += [(a, d, d + 1), (a, d + 1, a + 1)]
            two(np.array(v), np.array(f), np.array(c), "Mid" if (y0 + y1) / 2 > -0.08 else "Back1" if (y0 + y1) / 2 > -0.24 else "Back2", thick=0.0015 + 0.016 * np.array(th) * warm)
        ridge(q["dorsal"], 1)
        if q["dorsal2"]:
            ridge(q["dorsal2"], 1)
        if q["anal"]:
            ridge(q["anal"], -1)

        def rayed(al, ed):
            j = np.arange(len(al)) % m
            return fin * ((ray(j) if not warm and lod == 0 else 1.0) * (0.85 + 0.30 * al))[:, None]
        r = v3(W * 0.40, 0.25 * L, -0.20 * D)
        v, f, al, ed = leaf(r, r + v3(0.72, -0.62, -0.30) * q["pect"], q["pect"] * (0.21 if warm else 0.32), (0, 0.2, 1), n, m, 0.05, 0.82, 0.1)
        two(v, f, rayed(al, ed), "Pect_L", True, thick=0.0015 + 0.010 * (1 - al) * (1 - ed) * warm)
        if q["belly_fin"] and lod < 2:
            r = v3(W * 0.20, 0.02 * L, -0.42 * D)
            v, f, al, ed = leaf(r, r + v3(0.35, -0.6, -0.72) * q["belly_fin"], q["belly_fin"] * 0.30, (1, 0, 0.3), n, m, 0.05, 0.7, 0.2)
            for vv, ff in ((v, f), mirror((v, f))):
                two(vv, ff, rayed(al, ed), "Mid")
        if q["barbel"] and lod < 2:
            for s in (1, -1):
                for x, l in ((0.16, 1.0), (0.24, 0.6)):
                    r = v3(s * W * x, (0.46 if l == 1 else 0.475) * L, -0.10 * D)
                    v, f, al = sweep([r, r + v3(s * 0.4, 0.35, -0.5) * q["barbel"] * l, r + v3(s * 0.7, 0.05, -1.0) * q["barbel"] * l], [0.006 * L, 0.004 * L, 0.0015 * L], 5)
                    out.append((v, f, back * 1.4, 0.0, 0, 0, "Front"))
        if q["beak"] and lod < 2:
            # The line of the mouth, one stroke laid on the finished hide: from a corner of the smile, round the tip of
            # the beak, to the other corner.
            tip, rays = 0.488 * L + q["beak"], []
            for t in np.linspace(0, 1, (26, 11)[lod]):
                rays.append((v3(0, lerp(0.395 * L, tip, t), D * float(np.interp(t, [0, 0.22, 0.45, 1], [-0.095, -0.135, -0.158, -0.163]))), v3(1, 0, 0)))
            rays += [(rays[-1][0], v3(math.cos(a), math.sin(a), 0)) for a in np.radians(np.linspace(0, 90, (6, 3)[lod]))[1:]]
            rays += [(c * v3(-1, 1, 1), way * v3(-1, 1, 1)) for c, way in rays[-2::-1]]
            lip = [b.hide.ray_cast(Vector(c + way * L * 0.3), Vector(-way))[0] for c, way in rays]
            lip = [v3(*c) for c in lip if c is not None]
            v, f, al = sweep(lip, L * 0.0021 * np.interp(np.linspace(0, 1, len(lip)), [0, 0.12, 0.88, 1], [0.3, 1, 1, 0.3]), 6 - 2 * lod)
            out.append((v, f, back * 0.9, 0.3, 0, 0, "Front"))
        if lod < 2:
            for s in (1, -1):
                if warm:          # a lidded eye, as the beasts of the land have
                    m = SimpleNamespace(eye=eye + v3(er * 0.10, 0, 0), er=er * 1.15, look=unit(v3(1, 0.12, 0.08)), hw=v3(0, 1, 0), over=v3(0, 0, 1), tilt=0, lid=(62, 56, 30, 26), keen=1.6, pupil=(0.95, 0.60))
                    v, f, col, n = wh.eyeball(m, 1.0, q["iris"], lod, s)
                    out.append((v, f, col, 1.0, 0, 0, "Front", {"sky": 0.95, "nor": n}))
                    v, f, far, high = wh.lids(m, 1.0, lod, s)
                    n = unit(el.mix(normals(v, f), np.broadcast_to(m.look * v3(s, 1, 1), v.shape), 0.85 * st(0.55, 0.95, far)))
                    out.append((v, f, el.mix(paint(v, n)[0], back * 0.4, st(0.40, 0.10, far)), np.where(far < 0.05, 0.93, 0.0), 0, 0, "Front", {"nor": n}))
                    continue
                v, f, col = eyeball((eye - v3(er * 0.35, 0, 0)) * v3(s, 1, 1), er, v3(s, 0.12, 0.08), q["iris"], lod, 0.58)
                out.append((v, f, col, 1.0, 0, 0, "Front", {"sky": 0.95}))
        return out

    b.extras.append(bits)
    sin = lambda t: math.sin(t * math.tau)

    def swim(amp, roll=0.0):
        def pose(t):
            ps = Pose(b)
            k = dict(x=1.0) if q["warm"] else dict(z=1.0)
            turn = lambda name, d, **o: ps.turn(name, **{list(k)[0]: d, **o})
            turn("Mid", 0.28 * amp * sin(t + 0.36))
            turn("Front", -0.35 * amp * sin(t + 0.30))
            turn("Back1", 0.60 * amp * sin(t + 0.10))
            turn("Back2", 0.95 * amp * sin(t - 0.06))
            turn("Fluke", 1.25 * amp * sin(t - 0.20))
            ps.turn("Pect_L", 0, 14 * sin(t * (1 if q["warm"] else 2)) + 8, 0)
            ps.turn("Pect_R", 0, -14 * sin(t * (1 if q["warm"] else 2)) - 8, 0)
            return ps.solve()
        return pose

    def nibble(t):
        ps = Pose(b)
        ps.turn("Mid", -38 if not q["warm"] else -10, 0, 3 * sin(t * 2))
        ps.turn("Back1", 6, 0, 7 * sin(t * 2 - 0.1))
        ps.turn("Back2", 6, 0, 10 * sin(t * 2 - 0.2))
        ps.turn("Fluke", 0, 0, 12 * sin(t * 2 - 0.3))
        ps.turn("Pect_L", 0, 22 * sin(t * 6), 0)
        ps.turn("Pect_R", 0, -22 * sin(t * 6), 0)
        return ps.solve()

    w = q["beat"]
    b.clips = {"idle": dict(seconds=w * 3.2, pose=swim(6)), "feed": dict(seconds=2.4, pose=nibble), "walk": dict(seconds=w * 1.6, pose=swim(11), stride=L * 0.62), "run": dict(seconds=w * 0.8, pose=swim(17), stride=L * 0.85), "rest": dict(seconds=w * 4, pose=swim(4))}
    b.meta = {"pattern": q["pattern"], "pat_col": list(q["pat_col"]), "pat_scale": q["pat_scale"] / L, "bare": True, "body": "fish", "belly": D * 0.5, "warm": q["warm"], "cover": "scale", "head": [0.0, 0.40 * L + q["beak"] * 0.4, 0.0], "head_long": 0.26 * L + q["beak"]}
    return b


def finned(name, **kw):
    BEASTS[name] = lambda: swimmer(name, **kw)


finned("silverrunner", long=0.72, deep=0.165, wide=0.090, tail_deep=0.19, tail_long=0.11, tail_fork=0.45, dorsal=(0.06, -0.12, 0.075), dorsal2=(-0.27, -0.33, 0.022), anal=(-0.19, -0.31, 0.055), pect=0.075, belly_fin=0.055, nose=0.52, back=(0.055, 0.095, 0.105), side=(0.56, 0.60, 0.60), belly=(0.82, 0.83, 0.80), fin=(0.17, 0.19, 0.19), pattern=1, pat_scale=1.9,
       pat_col=(0.035, 0.045, 0.045))
finned("mudcarp", long=0.55, deep=0.205, wide=0.125, tail_deep=0.18, tail_long=0.10, tail_fork=0.3, dorsal=(0.12, -0.24, 0.060), anal=(-0.22, -0.32, 0.055), pect=0.085, belly_fin=0.065, nose=0.62, barbel=0.05, hump=0.10, back=(0.115, 0.090, 0.040), side=(0.38, 0.275, 0.115), belly=(0.66, 0.56, 0.36), fin=(0.32, 0.165, 0.065), pattern=0, scale=0.040,
       pat_col=(0.10, 0.065, 0.025), pat_scale=1.0, beat=0.75)
finned("shoalsilver", long=0.22, deep=0.047, wide=0.024, tail_deep=0.055, tail_long=0.032, tail_fork=0.8, dorsal=(0.03, -0.09, 0.020), anal=(-0.22, -0.32, 0.012), pect=0.022, belly_fin=0.014, nose=0.44, back=(0.030, 0.095, 0.135), side=(0.62, 0.67, 0.69), belly=(0.84, 0.86, 0.86), fin=(0.26, 0.29, 0.30), pattern=0, tris=900, beat=0.34, scale=0.030)
finned("reefpainter", long=0.26, deep=0.150, wide=0.045, tail_deep=0.090, tail_long=0.055, tail_fork=0.35, dorsal=(0.18, -0.36, 0.038), anal=(-0.02, -0.36, 0.036), pect=0.042, belly_fin=0.035, nose=0.46, back=(0.82, 0.43, 0.030), side=(0.86, 0.55, 0.050), belly=(0.84, 0.72, 0.36), fin=(0.050, 0.155, 0.42), pattern=0, pat_col=(0.030, 0.075, 0.24), band=1.0, tris=3000, beat=0.6, scale=0.030, iris=(0.80, 0.35, 0.05))
finned("arcback", long=2.35, deep=0.50, wide=0.46, tail_deep=0.62, tail_long=0.20, dorsal=(0.05, -0.12, 0.26), anal=None, pect=0.38, belly_fin=0.0, nose=0.70, beak=0.13, warm=True, back=(0.034, 0.045, 0.060), side=(0.155, 0.185, 0.215), belly=(0.70, 0.70, 0.67), fin=(0.050, 0.062, 0.078), pattern=0, iris=(0.05, 0.03, 0.02), tris=3400, beat=1.15)


# --- Low walkers: lizards, river hunters, shelled browsers, frogs ---------------------------------------------

LOW = dict(long=1.0, body=0.36, deep=0.10, wide=0.17, clear=0.05, neck=0.06, head=0.15, head_w=0.09, head_d=0.06, snout=0.55, tail=0.50, tail_r=0.045, tail_deep=1.0, reach=0.13, leg_r=0.022, foot=0.055, shell=0.0, plates=0, frill=0.0, neck_up=0,
           back=(0.2, 0.2, 0.1), side=(0.3, 0.3, 0.2), belly=(0.6, 0.55, 0.4), shell_c=(0.25, 0.17, 0.08), pattern=5, pat_col=(0.05, 0.05, 0.03), pat_scale=1.0, tris=3200, walk=1.4, run=0.5, swing=30, wave=16, bask=False, scale=0.022, iris=(0.60, 0.42, 0.06))


def tops_of(S):
    """The height of a solid's upper skin over each column of its grid, kept when the grid itself is let go."""
    inside = S.d < 0
    last = S.n[2] - 1 - np.argmax(inside[:, :, ::-1], axis=2)
    return S.low[2] + S.step * np.where(inside.any(axis=2), last, 0)


def top_of(S, x, y):
    i, j = (int(np.clip(round((c - lo) / S.step), 0, n - 1)) for c, lo, n in ((abs(x), S.low[0], S.n[0]), (y, S.low[1], S.n[1])))
    return float(S.tops[i, j])


def crawler(name, **kw):
    q = {**LOW, **kw}
    B0, D, W, T = q["body"], q["deep"], q["wide"], q["tail"]
    z0 = q["clear"] + D * 0.5
    b = Beast(name, q["clear"] + D, q["long"], q["tris"])
    size = B0 + q["head"] + T * 0.5
    front = B0 * 0.5
    croc = q["plates"] > 0
    S = Flesh((0, -front - T - 0.05 * size, -0.01), (W * 0.6 + q["reach"] * 1.6 + 0.02 * size, front + q["neck"] + q["head"] + 0.06 * size, q["clear"] + D * 1.3 + q["shell"] * 1.3 + q["neck"] * abs(math.sin(math.radians(q["neck_up"]))) + q["head_d"] + 0.04 * size), size * 0.0072)
    fold = 1.3 * S.step
    if q["shell"]:          # a dome with its underside cut off flat, and a rim that flares over the legs
        S.ball((0, -0.02 * B0, z0 + D * 0.10), (W * 0.60, B0 * 0.60, q["shell"] + D * 0.35), 0.006 * size).floor(z0 - 0.10 * D)
        ring = [(math.sin(a) * W * 0.585, -0.02 * B0 + math.cos(a) * B0 * 0.585) for a in np.linspace(0.02, math.pi - 0.02, 13)]
        S.tube([(x, y, z0 - 0.02 * D, 0.030 * size, 0.018 * size, 0.018 * size) for x, y in ring], 0.018 * size, 40)
    S.tube([(0, front * 1.02, z0, W * 0.30, D * 0.36, D * 0.34), (0, front * 0.62, z0, W * 0.47, D * 0.48, D * 0.46), (0, 0, z0, W * 0.54, D * 0.52, D * 0.50), (0, -front * 0.62, z0, W * 0.46, D * 0.47, D * 0.44), (0, -front, z0, W * 0.27, D * 0.36, D * 0.34)], 0.02 * size, 24, power=2.4 if croc else 2.0)
    if T > 0:
        r = q["tail_r"]
        S.tube([(0, -front * 0.8, z0, W * 0.32, D * 0.36, D * 0.34), (0, -front - T * 0.22, lerp(z0, r, 0.45), r * 1.15, r * 1.2 * q["tail_deep"], r), (0, -front - T * 0.62, r * 0.75, r * 0.52, r * 0.75 * q["tail_deep"], r * 0.6), (0, -front - T, r * 0.35, r * 0.10, r * 0.22, r * 0.12)], 0.02 * size, 28)
    nu = math.radians(q["neck_up"])
    nk0 = v3(0, front * 0.9, z0 + 0.05 * D)
    nk1 = nk0 + v3(0, math.cos(nu), math.sin(nu)) * (q["neck"] + 0.1 * front)
    hl, hw, hd = q["head"], q["head_w"], q["head_d"]
    S.tube([(*nk0, W * 0.24 if not q["shell"] else hw * 0.40, D * 0.34 if not q["shell"] else hw * 0.42, D * 0.34 if not q["shell"] else hw * 0.42), (*nk1, hw * 0.42, hd * 0.50, hd * 0.50)], 0.03 * size, 10)
    sn = q["snout"]
    H = lambda x, u, v: v3(x * hw, nk1[1] + u * hl, nk1[2] + v * hd)
    S.tube([(*nk1, hw * 0.44, hd * 0.50, hd * 0.50), (0, nk1[1] + hl * 0.22, nk1[2], hw * 0.52, hd * 0.56, hd * 0.52), (0, nk1[1] + hl * (0.98 - sn), nk1[2] - 0.02 * hd, hw * 0.44, hd * 0.46, hd * 0.46), (0, nk1[1] + hl * 0.72, nk1[2] - 0.10 * hd, hw * (lerp(0.36, 0.24, sn) if croc else 0.40), hd * 0.27, hd * (0.34 if croc else 0.41)), (0, nk1[1] + hl * 0.97, nk1[2] - (0.12 if croc else 0.17) * hd, hw * (lerp(0.26, 0.22, sn) if croc else 0.21), hd * 0.22, hd * (0.26 if croc else 0.23))], 0.012 * size, 28, power=2.6)
    ey = v3(hw * 0.36, nk1[1] + hl * (0.92 - sn), nk1[2] + hd * 0.44)
    er = 0.085 * hw + 0.02 * hd
    S.ball(ey, (er * 1.4, er * 1.7, er * 1.3), 0.008 * size)
    # The angle of the jaw, the ridge that runs from the eye to the nostril, and the mouth's own line.
    S.both(H(0.36, 0.16, -0.14), (hw * 0.17, hl * 0.15, hd * 0.36), 0.010 * size)
    lid = 0.92 - sn + 1.9 * er / hl          # (the ridge comes down to the skull just before the eye, and keeps to it, or light shows under it)
    down = lambda u: float(np.interp(u, [0.22, 0.98 - sn, 0.72, 0.97], [0.42, 0.34, 0.12, 0.05] if croc else [0.42, 0.34, 0.18, 0.0]))
    S.tube([(*(ey + v3(er * 0.2, -er * 1.6, er * 0.2)), er * 0.5, er * 0.45, er * 0.45), (*(ey + v3(er * 0.35, er * 0.5, er * 0.72)), er * 0.55, er * 0.42, er * 0.42), (*H(0.27, lid, down(lid)), er * 0.50, er * 0.42, er * 0.42), (*H(0.18, 0.74, down(0.74) - 0.02), er * 0.40, er * 0.35, er * 0.35), (*H(0.11, 0.92, 0.06), er * 0.35, er * 0.35, er * 0.35)], 0.006 * size, 14)
    S.both(H(0.10, 0.91, 0.04), (hw * 0.070, hl * 0.045, hd * 0.08), 0.008 * size)
    S.both(H(0.125, 0.935, 0.10), (hw * 0.030, hl * 0.018, hd * 0.06), fold * 0.4, cut=True)
    w_gape = 0.34 if croc else 0.46
    gape = [(0.99, -0.235), (0.80, -0.215), (0.62, -0.235 + 0.03 * croc), (0.44, -0.200), (0.26, -0.13)]
    S.tube([(0, nk1[1] + u * hl, nk1[2] + v * hd, hw * 0.60, S.step * w_gape, S.step * w_gape) for u, v in gape], fold * 0.4, 16, cut=True)
    if q["shell"]:
        S.tube([(0, -0.60 * B0, z0 - 0.02 * D, W * 0.36, 0.018 * size, 0.02 * size), (0, -0.3 * B0, z0 - 0.02 * D, W * 0.62, 0.02 * size, 0.022 * size), (0, 0.25 * B0, z0 - 0.02 * D, W * 0.62, 0.02 * size, 0.022 * size), (0, 0.56 * B0, z0 - 0.02 * D, W * 0.36, 0.018 * size, 0.02 * size)], 0.012 * size, 16)
        for k in range(3):            # rings of loose skin about the neck
            p = lerp(nk0, nk1, 0.30 + 0.26 * k)
            S.ball(tuple(p), (hw * 0.47, hw * 0.10, hw * 0.50), 0.008 * size, (q["neck_up"], 0, 0))
    if q["frill"]:                    # a loose throat
        S.tube([(*H(0, 0.50, -0.42), hw * 0.10, hd * 0.12, hd * 0.10), (*H(0, 0.18, -0.62), hw * 0.09, hd * 0.20, hd * 0.24), (*H(0, -0.22, -0.55), hw * 0.12, hd * 0.20, hd * 0.20)], 0.012 * size, 12)
    legs, toes = {}, []
    lr = q["leg_r"]
    for tag, y, back_way in (("Fore", front * 0.66, 0.10), ("Hind", -front * 0.70, -0.12)):
        hip = v3(W * 0.36, y, z0 - 0.05 * D)
        elbow = v3(W * 0.40 + q["reach"] * 0.72, y - q["reach"] * back_way * 1.6, max(z0 + (0.02 if not q["shell"] else -0.25) * D, lr))
        foot = v3(W * 0.40 + q["reach"] * 0.90, y + q["reach"] * (0.30 if tag == "Fore" else 0.05), lr * 0.55)
        toe = foot + v3(0.35, 0.94, 0) * q["foot"]
        k = 1.0 if tag == "Fore" else 1.2
        S.tube([(*hip, lr * 1.55 * k, lr * 1.55 * k, lr * 1.55 * k), (*lerp(hip, elbow, 0.55), lr * 1.38 * k, lr * 1.34 * k, lr * 1.34 * k), (*elbow, lr * 0.94 * k, lr * 0.94 * k, lr * 0.94 * k), (*lerp(elbow, foot, 0.35), lr * 0.98 * k, lr * 0.98 * k, lr * 0.98 * k), (*lerp(elbow, foot, 0.8), lr * 0.66 * k, lr * 0.66 * k, lr * 0.66 * k), (*foot, lr * 0.72 * k, lr * 0.66 * k, lr * 0.66)], 0.010 * size, 26)
        S.ball(foot + (toe - foot) * 0.35, (q["foot"] * 0.32, q["foot"] * 0.46, lr * 0.52), 0.008 * size, (0, 0, -20))
        for ang, l in ((-46, 0.80), (-22, 1.0), (2, 1.05), (26, 0.88)):
            d = rot('z', ang - 20) @ v3(0, 1, 0)
            l = l * (1.0 if q["shell"] else 1.35) * q["foot"]
            r = lr * (0.36 if not q["shell"] else 0.32)
            S.tube([(*(foot + d * q["foot"] * 0.3), r, r, r * 1.1), (*(foot + d * l * 0.72 + v3(0, 0, r * 0.35)), r * 0.86, r * 0.9, r * 0.8), (*(foot + d * l - v3(0, 0, lr * 0.25)), r * 0.62, r * 0.62, r * 0.6)], 0.003 * size, 8)
            toes.append((foot + d * l * 0.97 - v3(0, 0, lr * 0.22), d, r, tag))
        legs[tag] = (hip, elbow, foot, toe)
    S.floor(0.0)
    seeds = np.array([(0, y) for y in (-0.42, -0.14, 0.14, 0.42)] + [(x, y) for x in (0.40, -0.40) for y in (-0.36, -0.10, 0.16, 0.40)] + [(x * 0.62, y) for x in (1, -1) for y in np.linspace(-0.46, 0.46, 7)])

    def scute(x, y):
        """How far a point of the shell is from the middle of its plate, and from the plate's edge."""
        d1, d2 = np.full(np.broadcast_shapes(np.shape(x), np.shape(y)), 9.0), np.full(np.broadcast_shapes(np.shape(x), np.shape(y)), 9.0)
        for sx, sy in seeds:
            d = np.hypot(x / W - sx, y / B0 - sy)
            d2 = np.where(d < d1, d1, np.minimum(d2, d))
            d1 = np.minimum(d1, d)
        return d1, d2 - d1
    if q["shell"]:          # the plates are carved in: a groove round each, and steps where it grew
        gx, gy, gz = (S.low[i] + np.arange(S.n[i]) * S.step for i in range(3))
        mid_d, rim_d = scute(gx[:, None], gy[None, :])
        cut = 0.0135 * size * st(0.060, 0.0, rim_d) - 0.0075 * size * st(0.17, 0.02, mid_d) + 0.0018 * size * np.cos(rim_d * 85.0) * st(0.02, 0.06, rim_d)
        on = st(z0 + 0.10 * D, z0 + 0.35 * D, gz)[None, None, :] * (np.abs(gy + 0.02 * B0) < 0.64 * B0)[None, :, None]
        S.d = (S.d + cut[:, :, None] * on).astype(np.float32)
    S.tops = tops_of(S)
    b.solid = S
    b.ease = 1
    b.bone("Body", (0, 0, z0), (0, 0.1 * B0, z0), None, D * 0.6, D * 0.6)
    b.bone("Chest", (0, front * 0.2, z0), (0, front * 0.9, z0), "Body", D * 0.55, D * 0.5)
    b.bone("Hips", (0, -front * 0.2, z0), (0, -front * 0.9, z0), "Body", D * 0.55, D * 0.5)
    b.bone("Neck", nk0, nk1, "Chest", D * 0.4 if not q["shell"] else hw * 0.42, hd * 0.5)
    b.bone("Head", nk1, nk1 + v3(0, hl, 0), "Neck", hd * 0.55, hd * 0.35)
    b.bone("Jaw", nk1 + v3(0, hl * 0.12, -hd * 0.30), nk1 + v3(0, hl * 0.95, -hd * 0.42), "Head", hd * 0.14, hd * 0.10)
    if T > 0:
        r = q["tail_r"]
        cuts = [(0, -front * 0.95, z0), (0, -front - T * 0.33, lerp(z0, r, 0.6)), (0, -front - T * 0.66, r * 0.7), (0, -front - T, r * 0.35)]
        for i in range(3):
            b.bone("Tail%d" % (i + 1), cuts[i], cuts[i + 1], "Hips" if i == 0 else "Tail%d" % i, r * (1.2 - 0.35 * i), r * (0.85 - 0.3 * i))
    for tag, (hip, elbow, foot, toe) in legs.items():
        b.pair(tag + "Up", hip, elbow, "Chest" if tag == "Fore" else "Hips", lr * 1.5, lr, False)
        b.pair(tag + "Low", elbow, foot, tag + "Up", lr, lr * 0.7)
        b.pair(tag + "Foot", foot, toe, tag + "Low", lr * 0.7, q["foot"] * 0.45)
    back, side, belly = (np.array(q[k]) for k in ("back", "side", "belly"))

    def scales(p):
        s = q["scale"] * size
        line = np.interp(p[:, 1], [-front - T, -front, front, nk1[1]], [q["tail_r"] * 0.5, z0, z0, nk1[2]])
        out_leg = np.abs(p[:, 0]) + np.maximum(line - p[:, 2], 0) * 0.7
        return np.stack([out_leg / s + 0.31, 90.0 - p[:, 1] / s - np.abs(p[:, 0]) * 0.15 / s], 1)
    b.wrap = scales

    def paint(p, n):
        z = (p[:, 2] - z0) / D
        rag = 0.10 * el.fbm(p / size * 14, 5, 3)
        rgb = el.mix(side, back, st(0.02, 0.36, z + rag))
        rgb = el.mix(rgb, belly, st(-0.30, -0.55, n[:, 2] + rag) * (p[:, 2] < z0 + 0.1 * D))
        u, vv = (p[:, 1] - nk1[1]) / hl, (p[:, 2] - nk1[2]) / hd
        in_head = st(-0.05, 0.10, u) * (np.abs(p[:, 0]) < hw * 0.8)
        lip = np.interp(u, [g[0] for g in gape][::-1], [g[1] for g in gape][::-1])
        rgb = el.mix(rgb, belly, 0.75 * in_head * st(lip + 0.02, lip - 0.12, vv + rag * 0.3))
        rgb = el.mix(rgb, back * 0.35, 0.8 * in_head * st(0.07, 0.02, np.abs(vv - lip)) * st(0.22, 0.30, u))
        off = np.linalg.norm(np.abs(p) * v3(1, 0, 0) + p * v3(0, 1, 1) - ey, axis=1)
        rgb = el.mix(rgb, back * 0.6, 0.6 * st(er * 2.0, er * 1.2, off))
        if croc and T > 0:            # dark bands over the back and tail
            rgb = el.mix(rgb, back * 0.45, 0.55 * st(0.15, 0.6, np.sin(p[:, 1] / size * 26 + rag * 8)) * st(-0.1, 0.2, z) * (u < 0))
        if q["frill"]:
            rgb = el.mix(rgb, np.array(q["pat_col"]) * 1.2, 0.85 * st(-0.32, -0.50, vv) * st(-0.4, -0.1, u) * st(0.75, 0.5, u) * (np.abs(p[:, 0]) < hw * 0.3))      # the throat
            rgb = el.mix(rgb, back * 0.5, 0.6 * st(0.2, 0.7, np.sin(np.maximum(-front - p[:, 1], 0) / T * 34)) * (p[:, 1] < -front))         # rings on the tail
        pat = st(0.0, 0.25, z + 0.4) * (1 - 0.7 * in_head)
        kind, hair = np.zeros(len(p)), 1 - 0.55 * in_head
        if q["shell"]:
            e = ((p[:, 0] / (W * 0.60)) ** 2 + ((p[:, 1] + 0.02 * B0) / (B0 * 0.60)) ** 2 + (np.maximum(p[:, 2] - z0 - 0.1 * D, 0) / (q["shell"] + 0.35 * D)) ** 2)
            on_shell = st(0.70, 0.78, e) * (p[:, 2] > z0 - 0.06 * size) * (np.abs(p[:, 1]) < 0.64 * B0) * (np.abs(p[:, 0]) < W * 0.66)
            mid_d, rim_d = scute(p[:, 0], p[:, 1])
            sc = np.array(q["shell_c"])
            streaks = 0.5 + 0.5 * np.sin(np.arctan2(p[:, 0] / W, p[:, 1] / B0) * 40 + 9 * mid_d)
            c = el.mix(sc, sc * 2.0 + 0.04, st(0.17, 0.02, mid_d) * 0.85)
            c = c * (0.82 + 0.26 * np.cos(rim_d * 85.0) * st(0.02, 0.06, rim_d) + 0.10 * streaks)[:, None]
            c = el.mix(c, sc * 0.20, st(0.050, 0.008, rim_d))
            rgb = el.mix(rgb, c, on_shell)
            pat, hair = pat * (1 - on_shell), hair * (1 - on_shell)
            kind = np.where(on_shell > 0.5, 0.8, 0.0)
        rgb = rgb * (0.88 + 0.20 * el.fbm(p / size * 30, 8, 3))[:, None]
        return rgb, kind, pat, hair

    b.paint = paint
    b.keep = lambda p: np.maximum(0.85 * st(nk1[1] - 0.1 * hl, nk1[1] + 0.2 * hl, p[:, 1]), 0.6 * st(lr * 1.4, lr * 0.8, p[:, 2]) * (np.abs(p[:, 0]) > W * 0.4))
    if q["shell"]:          # the shell does not bend
        b.stiff = lambda p: st(1.12, 1.04, np.sqrt((p[:, 0] / (W * 0.60)) ** 2 + ((p[:, 1] + 0.02 * B0) / (B0 * 0.60)) ** 2)) * (p[:, 2] > z0 - 0.45 * D)
        b.hard = lambda p, n: ((p[:, 0] / (W * 0.62)) ** 2 + ((p[:, 1] + 0.02 * B0) / (B0 * 0.62)) ** 2 < 1.1) * (p[:, 2] > z0 + 0.1 * D) * 1.0

    def bits(lod):
        out = []
        if lod < 2:
            for s in (1, -1):
                v, f, c = eyeball(ey * v3(s, 1, 1) + v3(s * er * 0.62, 0, er * 0.22), er * 1.02, v3(s, 0.25, 0.22), q["iris"], lod, 0.72 if q["shell"] else 0.62, 1.0 if q["shell"] else 0.36)
                out.append((v, f, c, 1.0, 0, 0, "Head", {"sky": 0.95}))
            for at, d, r, tag in toes:
                v, f = claw(at, d + v3(0, 0, 0.05), r * (2.4 if not q["shell"] else 2.0), r * 0.62, 4 if lod == 0 else 3, 0.5)
                for vv, ff, w in ((v, f, "_L"), (*mirror((v, f)), "_R")):
                    out.append((vv, ff, np.array((0.055, 0.045, 0.035)) if not q["shell"] else np.array((0.20, 0.16, 0.10)), 0.8, 0, 0, tag + "Foot" + w, {"hard": True}))
        who_at = lambda y: "Chest" if y > front * 0.2 else "Hips" if y > -front else "Tail1" if (-front - y) / T < 0.33 else "Tail2" if (-front - y) / T < 0.66 else "Tail3"
        if croc:             # rows of keeled plates down the back and tail
            n = (q["plates"], q["plates"] // 2, q["plates"] // 4)[lod]
            for i in range(n):
                t = i / (n - 1)
                y = lerp(front * 0.95, -front - T * 0.90, t)
                on_tail = max((-front - y) / T, 0)
                h = 0.016 * size * (1 + 1.1 * (0.1 < on_tail < 0.80))
                cols = ((0.12, 1.0), (0.29, 0.75)) if on_tail == 0 and lod == 0 else ((0.16, 1.0),) if on_tail < 0.45 else ((0.0, 1.35),)
                for x0, tall in cols:
                    for s in ((1, -1) if x0 else (1,)):
                        x = s * x0 * W * (1 - on_tail)
                        c = v3(x, y, top_of(S, x, y))
                        ln = (front * 2 + T) / n * 0.80
                        wd = 0.021 * size * (1 - 0.35 * on_tail)
                        lean = v3(s * 0.004 * size * (x0 > 0.2), 0, 0)
                        v = np.array([c + v3(-wd * 0.7, ln * 0.5, -0.007 * size), c + v3(wd * 0.7, ln * 0.5, -0.007 * size), c + v3(wd, -ln * 0.42, -0.007 * size), c + v3(-wd, -ln * 0.42, -0.007 * size), c + v3(0, ln * 0.38, h * 0.30 * tall) + lean, c + v3(0, -ln * 0.52, h * tall) + lean])
                        rim = np.array([top_of(S, a[0], a[1]) for a in v[:4]])
                        if min(rim.min(), c[2]) < top_of(S, 0.10 * W * s, y) - 0.22 * D:          # over the edge of the back, on a leg or on nothing
                            continue
                        v[:4, 2] = np.minimum(rim, c[2]) - 0.007 * size          # its rim follows the hide
                        f = np.array([(0, 1, 4), (1, 2, 5), (1, 5, 4), (2, 3, 5), (3, 0, 4), (3, 4, 5)])
                        out.append((v, f, back * np.array([0.7, 0.7, 0.7, 0.7, 1.1, 1.7])[:, None], 0.8, 0, 0, who_at(y), {"hard": True}))
            if lod < 2:             # teeth outside the lip, the great fourth one among them
                for s in (1, -1):
                    n = 13 if lod == 0 else 5
                    for i in range(n):
                        t = i / (n - 1)
                        u = lerp(1 - sn * 0.9, 0.95, t)
                        x = s * hw * float(np.interp(u, [0.45, 0.72, 0.97], [0.40, 0.262, 0.205]))
                        up = i % 2
                        a = (0.075 * hd + 0.012 * hl) * (1.45 if i in (n - 4, 3) else 1.0)
                        c = v3(x, nk1[1] + hl * u, nk1[2] + hd * (float(np.interp(u, [g[0] for g in gape][::-1], [g[1] for g in gape][::-1])) + (0.03 if not up else -0.04)))
                        g = -1 if not up else 1
                        v = np.array([c + v3(-a * 0.35, a * 0.35, -g * a * 0.5), c + v3(a * 0.35, a * 0.35, -g * a * 0.5), c + v3(0, -a * 0.42, -g * a * 0.5), c + v3(s * a * 0.25, 0, g * a * 1.1)])
                        f = np.array([(0, 3, 1), (1, 3, 2), (2, 3, 0)])
                        out.append((v, f if g < 0 else f[:, ::-1], (0.62, 0.56, 0.42), 0.8, 0, 0, "Head" if not up else "Jaw", {"hard": True}))
        if q["frill"]:
            n = (26, 11, 5)[lod]
            for i in range(n):
                t = i / (n - 1)
                y = lerp(front * 1.05, -front - T * 0.42, t)
                h = q["frill"] * (0.40 + 0.75 * math.sin(math.pi * min(t * 1.35 + 0.16, 1))) * (1 - 0.45 * t) * (1 + 0.12 * (i % 2))
                zt = top_of(S, 0, y) - 0.006 * size
                w = (front * 2 + T * 0.42) / n * 0.95
                v = np.array([(-0.0055 * size, y + w * 0.5, zt), (0.0055 * size, y + w * 0.5, zt), (0.0055 * size, y - w * 0.6, zt), (-0.0055 * size, y - w * 0.6, zt), (0, y - w * 0.45, zt + h * 0.62), (0, y - w * 1.15, zt + h)])
                f = np.array([(0, 1, 4), (1, 2, 4), (3, 0, 4), (2, 5, 4), (5, 3, 4), (2, 3, 5)])
                out.append((v, f, np.array(q["pat_col"]) * np.array([0.7, 0.7, 0.7, 0.7, 1.3, 1.9])[:, None], 0.0, 0, 0, who_at(y), {"hard": True}))
        return out

    b.extras.append(bits)
    sin = lambda t: math.sin(t * math.tau)
    order = {"Fore_L": 0.0, "Hind_R": 0.12, "Fore_R": 0.5, "Hind_L": 0.62}

    def move(duty, swing_, lift, wave, rise=0.0):
        def pose(t):
            ps = Pose(b)
            ps.turn("Body", 0, 0, 0, (0, 0, rise))
            ps.turn("Chest", 0, 0, wave * 0.5 * sin(t))
            ps.turn("Hips", 0, 0, wave * 0.5 * sin(t))
            ps.turn("Neck", 0, 0, -wave * 0.35 * sin(t))
            ps.turn("Head", 0, 0, -wave * 0.25 * sin(t))
            for i in range(3 if T > 0 else 0):
                ps.turn("Tail%d" % (i + 1), 0, 0, min(wave, 20) * 0.75 * sin(t - 0.16 * (i + 1)))
            for leg, ph in order.items():
                dy, dz, fold = step_path(t + ph, duty, 1.0, 1.0)
                s = 1 if leg.endswith("L") else -1
                ps.turn(leg[:4] + "Up" + leg[4:], 0, -s * dz * lift, s * dy * swing_ * 2)
                ps.turn(leg[:4] + "Low" + leg[4:], 0, s * dz * lift * 0.5, -s * dy * swing_ * 0.4)
                ps.turn(leg[:4] + "Foot" + leg[4:], -fold * 22, 0, -s * dy * swing_ * 1.6)
            return ps.solve()
        return pose

    def idle(t):
        ps = Pose(b)
        breath = 1.0 * sin(t * 3)
        ps.turn("Chest", 3.0 * breath * (1 if not q["shell"] else 0.2) + (7 if q["bask"] else 0))
        ps.turn("Neck", 3 * sin(t) + (8 if q["bask"] else 0), 0, 10 * sin(t))
        ps.turn("Head", 2 * sin(t * 2), 0, 14 * math.tanh(3 * sin(t + 0.1)))
        for i in range(3 if T > 0 else 0):
            ps.turn("Tail%d" % (i + 1), 0, 0, 7 + 3 * sin(t))
        return ps.solve()

    def feed(t):
        ps = Pose(b)
        d = max(sin(t), 0) ** 0.5
        gape = 24 * max(sin(t * 3), 0) if not q["plates"] else 32 * max(sin(t), 0)
        ps.turn("Neck", (-14 - q["neck_up"]) * d if not q["plates"] else 7 * d, 0, 8 * sin(t * 2))
        ps.turn("Head", (6 - gape * 0.2) * d + (gape * 0.4 if q["plates"] else 0), 0, 6 * sin(t * 3))
        ps.turn("Jaw", -gape * 0.8)
        return ps.solve()

    def lie(t):
        ps = Pose(b)
        drop = -q["clear"] * 0.92 if not q["shell"] else -q["clear"] * 0.9
        ps.turn("Body", 0, 0, 0, (0, 0, drop + 0.01 * D * sin(t * 2)))
        ps.turn("Neck", 0, 0, 6 + 2 * sin(t), (0, -q["neck"] * 0.7, 0) if q["shell"] else None)
        for leg in order:
            s = 1 if leg.endswith("L") else -1
            low = math.degrees(math.atan2(-drop, q["reach"] * 1.0))
            ps.turn(leg[:4] + "Up" + leg[4:], 0, -s * low, -s * 12)
            ps.turn(leg[:4] + "Low" + leg[4:], 0, s * low * 0.4, 0)
        for i in range(3 if T > 0 else 0):
            ps.turn("Tail%d" % (i + 1), (-math.degrees(math.atan2(-drop, T)) * 1.5 if i == 0 else 0), 0, 9 + sin(t))
        return ps.solve()

    arm = W * 0.04 + q["reach"] * 0.9 + 0.0
    sw = q["swing"]
    travel = 2 * arm * math.sin(math.radians(sw)) * 0.92
    b.clips = {"idle": dict(seconds=6.0, pose=idle), "feed": dict(seconds=4.0, pose=feed), "walk": dict(seconds=q["walk"], pose=move(0.70, sw, 26, q["wave"]), stride=travel / 0.70), "run": dict(seconds=q["run"], pose=move(0.48, sw * 1.25, 34, q["wave"] * 1.4, 0.10 * D), stride=travel * 1.2 / 0.48),
               "rest": dict(seconds=7.0, pose=lie)}
    b.meta = {"pattern": q["pattern"], "pat_col": list(q["pat_col"]), "pat_scale": q["pat_scale"] / size, "bare": True, "body": "low", "belly": q["clear"], "deep": D, "cover": "scale", "head": [float(v) for v in nk1 + v3(0, hl * 0.5, 0)], "head_long": hl * 1.1}
    return b


def crawling(name, **kw):
    BEASTS[name] = lambda: crawler(name, **kw)


crawling("logjaw", long=4.1, body=1.30, deep=0.40, wide=0.66, clear=0.13, neck=0.16, head=0.80, head_w=0.46, head_d=0.30, snout=0.62, tail=1.75, tail_r=0.155, tail_deep=1.5, reach=0.36, leg_r=0.070, foot=0.17, plates=30, back=(0.048, 0.046, 0.030), side=(0.100, 0.092, 0.054), belly=(0.42, 0.37, 0.25), pattern=0, scale=0.026, iris=(0.62, 0.50, 0.08), pat_col=(0.030, 0.030, 0.020), pat_scale=2.6, tris=6400, walk=1.9,
         run=0.95, swing=26)
crawling("sunbasker", long=0.82, body=0.24, deep=0.075, wide=0.110, clear=0.045, neck=0.035, head=0.085, head_w=0.066, head_d=0.050, snout=0.42, tail=0.46, tail_r=0.024, reach=0.085, leg_r=0.014, foot=0.046, frill=0.026, back=(0.25, 0.098, 0.030), side=(0.33, 0.165, 0.058), belly=(0.56, 0.47, 0.30), pattern=4, pat_col=(0.055, 0.185, 0.175), pat_scale=1.6, scale=0.017, iris=(0.80, 0.36, 0.04), tris=5200, walk=0.7, run=0.28,
         swing=36, wave=22, bask=True)
crawling("domeback", long=0.95, body=0.68, deep=0.15, wide=0.50, clear=0.155, neck=0.19, neck_up=30, head=0.135, head_w=0.095, head_d=0.085, snout=0.40, tail=0.12, tail_r=0.030, reach=0.150, leg_r=0.058, foot=0.080, shell=0.255, back=(0.095, 0.076, 0.048), side=(0.130, 0.103, 0.064), belly=(0.26, 0.21, 0.13), shell_c=(0.140, 0.084, 0.030), pattern=0, scale=0.036, iris=(0.16, 0.08, 0.03), pat_col=(0.07, 0.055, 0.035), pat_scale=1.8, tris=6200,
         walk=2.6, run=1.7, swing=24, wave=2)


def bellfrog():
    b = Beast("bellfrog", 0.075, 0.11, 2900)
    size = 0.12
    S = Flesh((0, -0.085, -0.004), (0.085, 0.085, 0.11), 0.00088)
    S.tube([(0, -0.052, 0.022, 0.012, 0.010, 0.010), (0, -0.025, 0.031, 0.029, 0.018, 0.022), (0, 0.010, 0.042, 0.033, 0.020, 0.028), (0, 0.040, 0.052, 0.030, 0.014, 0.018), (0, 0.062, 0.050, 0.015, 0.0075, 0.009)], 0.006, 30, power=2.3)
    S.tube([(0.019, -0.040, 0.034, 0.0020, 0.0022, 0.0022), (0.0225, -0.010, 0.0515, 0.0024, 0.0026, 0.0026), (0.0225, 0.022, 0.0615, 0.0022, 0.0024, 0.0024)], 0.003, 14)      # the folds down its back
    S.ball((0.019, 0.036, 0.066), (0.0095, 0.0105, 0.0095), 0.004)
    S.tube([(0.011, 0.034, 0.0725, 0.0030, 0.0025, 0.0025), (0.0195, 0.047, 0.0655, 0.0025, 0.0022, 0.0022), (0.0085, 0.064, 0.0565, 0.0022, 0.0020, 0.0020)], 0.0025, 12)      # from the eye to the nostril
    S.ball((0.0062, 0.0660, 0.0575), (0.0011, 0.0011, 0.0013), 0.0004, cut=True)
    S.tube([(0, 0.0715, 0.0465, 0.0016, 0.0013, 0.0013), (0.0100, 0.0685, 0.0463, 0.0016, 0.0013, 0.0013), (0.0190, 0.0590, 0.0460, 0.0016, 0.0013, 0.0013), (0.0275, 0.0450, 0.0450, 0.0016, 0.0013, 0.0013), (0.0310, 0.0310, 0.0425, 0.0016, 0.0013, 0.0013)], 0.0006, 18, cut=True)      # the line of the mouth
    S.ball((0.0290, 0.0270, 0.0545), (0.0022, 0.0045, 0.0045), 0.0015)                                    # the eardrum
    hip, knee, ankle, toe = v3(0.022, -0.040, 0.026), v3(0.046, -0.002, 0.030), v3(0.043, -0.047, 0.008), v3(0.058, 0.012, 0.004)
    S.tube([(*hip, 0.0135, 0.0135, 0.0135), (*lerp(hip, knee, 0.45), 0.0130, 0.0155, 0.0155), (*knee, 0.0068, 0.0080, 0.0080)], 0.004, 14)
    S.tube([(*knee, 0.0068, 0.0080, 0.0080), (*lerp(knee, ankle, 0.42), 0.0078, 0.0098, 0.0098), (*lerp(knee, ankle, 0.85), 0.0042, 0.0050, 0.0050), (*ankle, 0.0046, 0.0046, 0.0046)], 0.0025, 14)
    S.tube([(*ankle, 0.0046, 0.0046, 0.0046), (*lerp(ankle, toe, 0.5), 0.0034, 0.0030, 0.0030), (*toe, 0.0046, 0.0030, 0.0030)], 0.0025, 10)
    toes = [rot('z', a - 20) @ v3(0, 1, 0) * l for a, l in ((-42, 0.017), (-18, 0.024), (4, 0.029), (26, 0.023))]
    for d in toes:
        S.tube([(*toe, 0.0024, 0.0022, 0.0022), (*(toe + d * 0.85), 0.0015, 0.0014, 0.0014)], 0.0012, 7)
        S.ball(tuple(toe + d + v3(0, 0, -0.0008)), (0.0025, 0.0025, 0.0016), 0.0010)
    for a, l in ((-44, 0.012), (-14, 0.0155), (14, 0.016), (44, 0.012)):
        d = rot('z', a - 20) @ v3(0, 1, 0) * l
        e = v3(0.036, 0.040, 0.004)
        S.tube([(*e, 0.0026, 0.0023, 0.0023), (*(e + d * 0.85), 0.0015, 0.0014, 0.0014)], 0.0012, 7)
        S.ball(tuple(e + d + v3(0, 0, -0.0008)), (0.0024, 0.0024, 0.0016), 0.0010)
    S.tube([(0.024, 0.026, 0.040, 0.0085, 0.0085, 0.0085), (0.040, 0.020, 0.022, 0.0054, 0.0058, 0.0058), (0.0385, 0.030, 0.012, 0.0056, 0.0056, 0.0056), (0.036, 0.040, 0.004, 0.0040, 0.0032, 0.0032)], 0.0035, 16)
    S.floor(0.0)
    b.solid = S
    b.ease = 1
    b.bone("Body", (0, -0.02, 0.032), (0, 0.02, 0.045), None, 0.022, 0.025)
    b.bone("Head", (0, 0.030, 0.050), (0, 0.060, 0.052), "Body", 0.018, 0.012)
    b.bone("Sac", (0, 0.040, 0.044), (0, 0.046, 0.040), "Head", 0.003, 0.003)
    b.pair("Thigh", hip, knee, "Body", 0.014, 0.009, False)
    b.pair("Shin", knee, ankle, "Thigh", 0.008, 0.004)
    b.pair("Foot", ankle, toe + v3(0, 0.02, 0), "Shin", 0.004, 0.005)
    b.pair("Toes", toe, toe + v3(0.010, 0.024, 0), "Foot", 0.006, 0.007)          # (spread so wide that the body would claim them)
    b.pair("Arm", (0.024, 0.026, 0.040), (0.040, 0.045, 0.004), "Body", 0.008, 0.006, False)          # (as far as the fingers, or the hind foot beside them pulls them along)
    eye = v3(0.0235, 0.0395, 0.0680)

    def paint(p, n):
        rag = 0.12 * el.fbm(p / size * 14, 5, 3)
        x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
        rgb = el.mix(np.array([0.085, 0.215, 0.028]), np.array([0.040, 0.120, 0.018]), st(0.3, 0.95, n[:, 2] + rag * 2) * 0.6)
        rgb = el.mix(rgb, np.array([0.62, 0.58, 0.36]), st(0.10, -0.45, n[:, 2] + rag) * st(0.05, 0.03, z))
        ridge = np.interp(y, [-0.040, -0.010, 0.022], [0.019, 0.0225, 0.0225])
        rgb = el.mix(rgb, np.array([0.42, 0.33, 0.055]), st(0.0040, 0.0016, np.abs(x - ridge)) * (n[:, 2] > 0.30) * st(0.034, 0.026, y) * st(-0.050, -0.040, y) * 0.9)
        streak = st(0.0052, 0.0028, np.abs(z - np.interp(y, [0.015, 0.030, 0.064], [0.050, 0.0560, 0.0545]))) * st(0.012, 0.020, y) * (n[:, 2] < 0.6) * (x > 0.008)
        rgb = el.mix(rgb, np.array([0.050, 0.036, 0.014]), 0.85 * streak)                    # a dark mask through the eye and ear
        drum = np.linalg.norm((np.stack([y, z], 1) - np.array([0.0270, 0.0545])) / 0.0045, axis=1)
        rgb = el.mix(rgb, np.array([0.30, 0.20, 0.05]), st(0.95, 0.6, drum) * (x > 0.024))
        limb = (x > 0.034) * (y < 0.02) * (n[:, 2] > -0.1)
        rgb = el.mix(rgb, np.array([0.030, 0.075, 0.012]), 0.75 * limb * st(0.25, 0.6, np.sin(y * 420 + x * 160)))        # bars across the legs
        return rgb * (0.86 + 0.22 * el.fbm(p / size * 34, 3, 3))[:, None], np.zeros(len(p)), (n[:, 2] > 0.1) * (1.0 - limb), np.zeros(len(p))

    b.paint = paint
    b.keep = lambda p: np.maximum(st(0.018, 0.012, np.linalg.norm(np.abs(p) * v3(1, 0, 0) + p * v3(0, 1, 1) - eye, axis=1)), 0.8 * st(0.012, 0.006, p[:, 2]))

    def bits(lod):
        out = []
        if lod < 2:
            for s in (1, -1):
                v, f, c = eyeball(eye * v3(s, 1, 1), 0.0071, v3(s, 0.32, 0.12), (0.72, 0.42, 0.06), lod, 0.60, -0.55)
                out.append((v, f, c, 1.0, 0, 0, "Head", {"sky": 0.95}))
            v, f = ball((0, 0.048, 0.034), 0.015, (14, 8)[lod])
            out.append((v, f, (0.60, 0.55, 0.30), 0.0, 0, 0, "Sac"))
            for d0, d1 in zip(toes[:-1], toes[1:]):               # webs between the hind toes
                v = np.array([toe, toe + d0 * 0.80, toe + (d0 + d1) * 0.29, toe + d1 * 0.80]) * v3(1, 1, 0) + v3(0, 0, 0.0016)
                f = np.array([(0, 1, 2), (0, 2, 3)])
                for vv, ff, w in ((v, f, "Foot_L"), (*mirror((v, f)), "Foot_R")):
                    out.append((vv, ff, (0.16, 0.22, 0.05), 0.0, 0, 0, w, {"nor": np.tile(v3(0, 0, 1), (4, 1))}))
        return out
    b.extras.append(bits)
    sin = lambda t: math.sin(t * math.tau)

    def sit(t, call=0.0):
        ps = Pose(b)
        swell = max(call * (0.35 + 0.65 * abs(sin(t * 4))), 0.12 + 0.05 * sin(t * 9))
        ps.turn("Sac", m=np.eye(3) * swell)
        ps.turn("Head", 4 * call + 1.2 * sin(t * 2))
        ps.turn("Body", 5 * call)
        return ps.solve()

    def hop(t):
        ps = Pose(b)
        f = min(max((t - 0.12) / 0.62, 0), 1)
        air = 4 * f * (1 - f)
        kick = st(0.02, 0.22, np.array([f]))[0] * st(1.0, 0.45, np.array([f]))[0]
        ps.turn("Body", 26 * (st(0.0, 0.15, np.array([t]))[0] - 1.6 * st(0.25, 0.7, np.array([t]))[0] + 0.6 * st(0.72, 0.95, np.array([t]))[0]), 0, 0, (0, 0.0, 0.070 * air))
        ps.turn("Sac", m=np.eye(3) * 0.12)
        for s, tag in ((1, "_L"), (-1, "_R")):
            side = v3(s, 1, 1)               # the leg straightens out behind it
            thigh = toward((knee - hip) * side, v3(0.55, -0.80, -0.10) * side, kick)
            shin = toward((ankle - knee) * side, v3(0.10, -0.97, -0.20) * side, kick)
            foot = toward((toe - ankle) * side, v3(0.12, -0.95, -0.28) * side, kick)
            ps.turn("Thigh" + tag, m=thigh)
            ps.turn("Shin" + tag, m=thigh.T @ shin)
            ps.turn("Foot" + tag, m=shin.T @ foot)
            ps.turn("Arm" + tag, 40 * kick - 30 * st(0.6, 0.8, np.array([t]))[0] * st(0.95, 0.85, np.array([t]))[0])
        m = ps.solve()
        # Its stretched feet push off from the ground, not from below it.
        low = min(float(on(m["Foot_L"], p)[2]) for p in [ankle, toe] + [toe + d for d in toes])
        if low < 0.003:
            for name in m:
                m[name] = m[name].copy()
                m[name][2, 3] += 0.003 - low
        return m

    b.clips = {"idle": dict(seconds=4.0, pose=lambda t: sit(t)), "feed": dict(seconds=2.2, pose=lambda t: sit(t, 1.0)), "walk": dict(seconds=0.95, pose=hop, stride=0.30), "run": dict(seconds=0.62, pose=hop, stride=0.42), "rest": dict(seconds=5.0, pose=lambda t: sit(t))}
    b.meta = {"pattern": 1, "pat_col": [0.022, 0.050, 0.012], "pat_scale": 7.0, "bare": True, "body": "low", "belly": 0.01, "deep": 0.05, "cover": "scale", "head": [0.0, 0.045, 0.055], "head_long": 0.055}
    return b


def shorecrab():
    b = Beast("shorecrab", 0.075, 0.16, 2300)
    S = Flesh((0, -0.075, 0.0), (0.12, 0.085, 0.10), 0.00095)
    S.ball((0, 0, 0.047), (0.070, 0.047, 0.020), 0.004)
    S.ball((0, -0.004, 0.056), (0.054, 0.038, 0.017), 0.010)
    S.ball((0.052, 0.018, 0.050), (0.022, 0.012, 0.009), 0.008, (0, 0, -25))
    # The regions of the shell swell between grooves; the front edge is toothed, and notched for the eyes.
    S.ball((0.014, 0.012, 0.0675), (0.0125, 0.0135, 0.0055), 0.004)
    S.ball((0.036, 0.004, 0.0610), (0.0150, 0.0170, 0.0060), 0.004, (0, 18, 0))
    S.ball((0.012, -0.020, 0.0665), (0.0120, 0.0110, 0.0050), 0.004)
    S.tube([(0.004, 0.026, 0.0715, 0.0012, 0.0014, 0.0014), (0.024, 0.006, 0.0715, 0.0012, 0.0015, 0.0015), (0.024, -0.010, 0.0705, 0.0012, 0.0015, 0.0015), (0.004, -0.008, 0.0735, 0.0012, 0.0015, 0.0015)], 0.0012, 16, cut=True)
    S.ball((0.0165, 0.0485, 0.0540), (0.0050, 0.0050, 0.0045), 0.0012, cut=True)
    S.tube([(0, 0.030, 0.0345, 0.024, 0.0010, 0.0010), (0, 0.047, 0.0400, 0.030, 0.0010, 0.0010)], 0.0006, 6, cut=True)          # the plates over its mouth
    b.solid = S
    b.ease = 1
    b.bone("Body", (0, 0, 0.05), (0, 0.03, 0.05), None, 0.05, 0.05)
    legs = []
    for i, a in enumerate((28, 2, -24, -50)):
        d = rot('z', a) @ v3(1, 0, 0)
        r0 = v3(0.052, 0.014 - 0.014 * i, 0.044)
        kn = r0 + d * 0.052 + v3(0, 0, 0.026)
        ft = r0 + d * (0.092 - 0.006 * i) + v3(0, 0, -0.043)
        b.pair("LegA%d" % i, r0, kn, "Body", 0.006, 0.006, False)
        b.pair("LegB%d" % i, kn, ft, "LegA%d" % i, 0.005, 0.003)
        legs.append((r0, kn, ft))
    c0, c1, c2 = v3(0.045, 0.030, 0.045), v3(0.078, 0.062, 0.046), v3(0.040, 0.094, 0.034)
    b.pair("ArmA", c0, c1, "Body", 0.008, 0.008, False)
    b.pair("Claw", c1, c2, "ArmA", 0.012, 0.010)
    shell, edge = np.array([0.24, 0.056, 0.019]), np.array([0.58, 0.32, 0.15])

    def paint(p, n):
        rag = 0.2 * el.fbm(p / 0.15 * 16, 5, 3)
        rgb = el.mix(shell, edge, st(0.30, -0.35, n[:, 2] + rag))
        rgb = el.mix(rgb, shell * 0.42, 0.65 * st(0.15, 0.6, el.fbm(p / 0.15 * 9, 9, 3) + 0.25) * st(0.2, 0.8, n[:, 2]))
        dots = st(0.62, 0.74, el.noise(p / 0.15 * 46.0, 7) * 0.5 + 0.5)
        rgb = el.mix(rgb, edge * 1.2, 0.7 * dots * st(0.1, 0.6, n[:, 2]))
        return rgb * (0.80 + 0.34 * el.fbm(p / 0.15 * 24, 3, 3))[:, None], np.full(len(p), 0.8), np.zeros(len(p)), np.zeros(len(p))
    b.paint = paint
    b.hard = lambda p, n: st(0.056, 0.050, p[:, 2])

    def bits(lod):
        out = []
        sides = (7, 4, 3)[lod]
        hard = {"hard": True, "sharp": 36.0}

        def both(v, f, c, who, more=hard):
            out.append((v, f, c, 0.8, 0, 0, who + "_L", more))
            out.append((*mirror((v, f)), c, 0.8, 0, 0, who + "_R", more))
        # Limbs of several plates: each swells toward its joint and is pinched where it meets the next.
        def limb(points, radii, flat, tone, who):
            if lod:                 # fewer rings, the thickest among them
                keep = [0, int(np.argmax(radii)), len(points) - 1] if lod == 2 else sorted({0, int(np.argmax(radii)), len(points) // 2, len(points) - 1})
                points, radii = [points[k] for k in keep], [radii[k] for k in keep]
            v, f, al = sweep(points, radii, sides, flat)
            both(v, f, tone(al), who)
        for i, (r0, kn, ft) in enumerate(legs):
            s = 1.12 - 0.08 * i
            limb([r0 - (kn - r0) * 0.2, r0 + (kn - r0) * 0.10, lerp(r0, kn, 0.5) + v3(0, 0, 0.004), lerp(r0, kn, 0.90), kn], np.array([0.0045, 0.0062, 0.0080, 0.0062, 0.0040]) * s, 0.55, lambda al: shell[None] * (0.75 + 0.6 * al)[:, None], "LegA%d" % i)
            limb([kn - (kn - r0) * 0.03, lerp(kn, ft, 0.10), lerp(kn, ft, 0.32) + (kn - r0) * 0.07, lerp(kn, ft, 0.44) + (kn - r0) * 0.05, lerp(kn, ft, 0.50) + (kn - r0) * 0.045, lerp(kn, ft, 0.72) + (kn - r0) * 0.02, ft], np.array([0.0038, 0.0054, 0.0050, 0.0036, 0.0044, 0.0028, 0.0006]) * s, 0.6, lambda al: el.mix(shell * 1.15, np.array([0.07, 0.035, 0.025]), st(0.60, 0.95, al)), "LegB%d" % i)
        limb([c0 - v3(0.012, 0.006, 0), lerp(c0, c1, 0.25), lerp(c0, c1, 0.70), c1], [0.0065, 0.0092, 0.0108, 0.0070], 0.9, lambda al: shell[None] * (0.8 + 0.4 * al)[:, None], "ArmA")
        m = lerp(c1, c2, 0.38)
        n = (10, 5, 3)[lod]
        t = np.linspace(0, 1, n)
        palm = curve([c1, m + v3(0.008, 0, 0.003), lerp(c1, c2, 0.72) + v3(0.006, 0.006, 0.002), c2 + v3(0, 0.004, 0)], n)
        limb(palm, np.interp(t, [0, 0.12, 0.32, 0.50, 0.62, 0.80, 1.0], [0.0070, 0.0135, 0.0172, 0.0145, 0.0088, 0.0058, 0.0010]), 0.72, lambda al: el.mix(shell * 1.15, np.array([0.050, 0.030, 0.026]), st(0.72, 0.90, al)), "Claw")
        if lod < 2:
            finger = curve([m + v3(-0.010, 0.0, 0), lerp(c1, c2, 0.72) + v3(-0.013, -0.004, 0), c2 + v3(-0.006, -0.008, 0)], 6)
            limb(finger, [0.0078, 0.0070, 0.0056, 0.0044, 0.0028, 0.0008], 0.8, lambda al: el.mix(shell * 1.05, np.array([0.050, 0.030, 0.026]), st(0.45, 0.75, al)), "Claw")
            for p, w in ((palm, (0.62, 0.72, 0.82)), (finger, (0.35, 0.55, 0.75))):           # knobs that meet when it shuts
                for u in w if lod == 0 else ():
                    i = u * (len(p) - 1)
                    q0 = lerp(np.array(p[int(i)]), np.array(p[min(int(i) + 1, len(p) - 1)]), i % 1)
                    way = unit((np.array(finger[3]) if p is palm else np.array(palm[int(n * 0.75)])) - q0)
                    v, f = claw(q0 + way * 0.003, way, 0.0050, 0.0018, 4, 0.0)
                    both(v, f, (0.46, 0.36, 0.26), "Claw")
            for k, a in enumerate((58, 48, 37, 25, 12) if lod == 0 else (52, 30)):               # teeth along the front edge
                c = v3(math.sin(math.radians(a)) * 0.0690, math.cos(math.radians(a)) * 0.0475, 0.0485)
                d = unit(v3(math.sin(math.radians(a + 10)), math.cos(math.radians(a + 10)), 0.10))
                v, f = claw(c - d * 0.004, d, 0.0125, 0.0042, 4, 0.0)
                for vv, ff in ((v, f), mirror((v, f))):
                    out.append((vv, ff, shell * 1.25, 0.8, 0, 0, "Body", hard))
            for s in (1, -1):
                p = v3(s * 0.0165, 0.043, 0.053)
                v, f, al = sweep([p, p + v3(s * 0.002, 0.004, 0.006), p + v3(s * 0.003, 0.006, 0.012)], [0.0026, 0.0018, 0.0024], 6)
                out.append((v, f, shell * 1.1, 0.8, 0, 0, "Body"))
                v, f, c = eyeball(p + v3(s * 0.003, 0.006, 0.0145), 0.0040, v3(s * 0.6, 1, 0.1), (0.05, 0.035, 0.02), lod)
                out.append((v, f, c, 1.0, 0, 0, "Body", {"sky": 1.0}))
                v, f, al = sweep([v3(s * 0.006, 0.046, 0.050), v3(s * 0.009, 0.058, 0.056), v3(s * 0.013, 0.068, 0.054)], [0.0014, 0.0009, 0.0003], 4)
                out.append((v, f, edge * 0.8, 0.8, 0, 0, "Body"))
        return out
    b.extras.append(bits)
    sin = lambda t: math.sin(t * math.tau)

    def scuttle(amp, bob):          # sideways: along +x
        def pose(t):
            ps = Pose(b)
            ps.turn("Body", 0, 0, 0, (0, 0, bob * abs(sin(t * 2))))
            for i in range(4):
                for s, tag in ((1, "_L"), (-1, "_R")):
                    ph = t + (0.5 if (i + (s > 0)) % 2 else 0.0)
                    ps.turn("LegA%d" % i + tag, 0, -amp * max(math.cos(ph * math.tau), 0) * s * 0.8 - amp * 0.35 * sin(ph), 0)
                    ps.turn("LegB%d" % i + tag, 0, amp * 0.9 * sin(ph), 0)
            for s, tag in ((1, "_L"), (-1, "_R")):
                ps.turn("ArmA" + tag, 6, 0, s * 4 * sin(t))
            return ps.solve()
        return pose

    def feed(t):
        ps = Pose(b)
        for s, tag, o in ((1, "_L", 0.0), (-1, "_R", 0.5)):
            u = max(sin(t * 2 + o), 0)
            ps.turn("ArmA" + tag, -10 + 26 * u, 0, s * 14 * u)
            ps.turn("Claw" + tag, -8 + 14 * u, 0, s * 26 * u)
        return ps.solve()

    def idle(t):
        ps = Pose(b)
        for s, tag in ((1, "_L"), (-1, "_R")):
            ps.turn("ArmA" + tag, 5 * sin(t + s * 0.2))
            ps.turn("Claw" + tag, 0, 0, s * 6 * max(sin(t * 2), 0))
        return ps.solve()

    b.clips = {"idle": dict(seconds=3.0, pose=idle), "feed": dict(seconds=2.4, pose=feed), "walk": dict(seconds=0.55, pose=scuttle(17, 0.002), stride=0.10), "run": dict(seconds=0.26, pose=scuttle(24, 0.004), stride=0.16), "rest": dict(seconds=5.0, pose=idle)}
    b.meta = {"pattern": 0, "pat_col": [0, 0, 0], "pat_scale": 1.0, "bare": True, "body": "low", "belly": 0.02, "deep": 0.05, "sideways": True, "cover": "scale", "head": [0.0, 0.045, 0.052], "head_long": 0.075}
    return b


BEASTS["bellfrog"] = bellfrog
BEASTS["shorecrab"] = shorecrab


# --- The legendary biomes' own (docs/legendary-biomes.md) -----------------------------------------------------

def dressed(name, dress, **kw):
    """A four-legged animal with hard things grown out of its hide. `dress(geo, lod)` gives, for each, its
    points (with the withers 1 m up), faces, colours and bone; `geo` is what quadruped's own `more` is told."""
    def make():
        geo, more = {}, kw.get("more")

        def keep(**g):
            geo.update(g)
            if more:
                more(**g)
        b = quadruped(name, **{**kw, "more": keep})
        b.extras.append(lambda lod: [(np.asarray(v, float) * b.tall, f, c, 0.8, 0, 0, bone, {"hard": True, "sharp": 40.0}) for v, f, c, bone in dress(geo, lod)])
        return b
    BEASTS[name] = make


def bone_at(y, L):
    return "Hips" if y < -0.12 * L else "Chest" if y > 0.08 * L else "Body"


def on_back(geo, y, ang, out=1.0):
    """A point on the hide, `ang` degrees down from the spine, and the way out of it."""
    top, low, half = geo["top"](y), geo["low"](y), geo["half"](y)
    mid = lerp(low, top, 0.52)
    a = math.radians(ang)
    way = v3(math.sin(a), 0, math.cos(a))
    return v3(half * 1.02 * math.sin(a) * out, y, mid + (top - mid) * math.cos(a) * out), unit(way * v3(1 / max(half, 1e-3), 0, 1 / max(top - mid, 1e-3)))


GLASS, SALT = np.array((0.66, 0.80, 0.76)), np.array((0.74, 0.66, 0.60))


def panes(geo, lod):
    """The silica it has eaten: slates of it, stood on edge in pairs down the back and leaning away from each other."""
    L, out = geo["L"], []
    rng = np.random.RandomState(7)
    n = (11, 8, 5)[lod]
    for i in range(n):
        t = i / (n - 1)
        y = lerp(0.36, -0.47, t) * L
        size = 0.13 + 0.20 * math.sin(math.pi * min(t * 0.92 + 0.10, 1.0)) ** 1.3
        for side in (1, -1):
            root, way = on_back(geo, y, side * (15 + 5 * math.sin(i * 2.1)), 0.93)
            tip = root + unit(way * 0.95 + v3(side * 0.42, -0.45 - 0.35 * t, 0.10)) * size * rng.uniform(0.86, 1.12)
            v, f, al, ac = leaf(root, tip, 0.34 * size, (0.35 * side, 1, 0), (6, 4, 2)[lod], (5, 3, 3)[lod], 0.10, 0.52, 0.72)
            c = el.mix(np.array((0.20, 0.215, 0.19)), GLASS, st(0.0, 0.40, al)[:, None] if al.ndim else al) * (0.78 + 0.30 * al * (0.6 + 0.4 * ac))[:, None]
            out.append((v, f, c, bone_at(y, L)))
    return out


def splinters(geo, lod):
    """Quills, and among them splinters of glass bark it has worked in."""
    L, out = geo["L"], []
    rng = np.random.RandomState(11)
    for i in range((190, 80, 30)[lod]):
        y = rng.uniform(-0.50, 0.24) * L
        ang = rng.uniform(-78, 78)
        root, way = on_back(geo, y, ang, 0.95)
        glass = rng.rand() < 0.34
        long = (0.46 if glass else 0.60) * (0.55 + 0.45 * math.cos(math.radians(ang))) * (0.65 + 0.35 * st(0.24 * L, -0.10 * L, np.float64(y))) * rng.uniform(0.75, 1.15)
        tip = root + unit(way * 0.62 + v3(0, -0.85, 0.05) + rng.normal(0, 0.10, 3)) * long
        r = (0.020 if glass else 0.012) * (1.0, 1.4, 2.2)[lod]
        v, f, al = sweep([root, lerp(root, tip, 0.5) + v3(0, 0, 0.03 * long), tip], [r, r * 0.8, r * 0.12], 3)
        bands = 0.5 + 0.5 * np.sin(al * 13.0)
        c = GLASS * (0.75 + 0.35 * al)[:, None] if glass else el.mix(np.array((0.055, 0.050, 0.050)), np.array((0.70, 0.66, 0.58)), (st(0.35, 0.65, bands) * (al > 0.2))[:, None])
        out.append((v, f, c, bone_at(y, L)))
    return out


def ploughshare(geo, lod):
    """Bands of plate over the back, each lapping the next, and the horned blade it opens the crust with."""
    L, out = geo["L"], []
    n, m = (11, 8, 6)[lod], (17, 11, 7)[lod]
    horn = np.array((0.215, 0.160, 0.125))
    for i in range(n):
        y1 = lerp(0.41, -0.50, i / n) * L
        y0 = lerp(0.41, -0.50, (i + 1.32) / n) * L
        verts, c = [], []
        for k in range(m):
            ang = lerp(-86, 86, k / (m - 1))
            low = abs(ang) / 86
            for y, lift, crust in ((y1, 1.000, 0.0), (lerp(y1, y0, 0.72), 1.075, 0.22), (y0, 1.110, 0.95)):
                p0, _ = on_back(geo, max(y, -0.49 * L), ang, lerp(lift, 0.985, low ** 6))   # its foot sinks into the hide
                p0[1] = y + (0.030 * (k % 2) - 0.045 * low) * L / n * 3                       # a scalloped hem
                verts.append(p0)
                scute = 0.80 + 0.34 * (k % 2) + 0.10 * ((k * 7 + i * 3) % 5) / 5
                c.append(lerp(horn * scute * (0.55 + 0.45 * crust), SALT * 0.92, crust * (1 - 0.65 * low)))
        faces = []
        for k in range(m - 1):
            for j in range(2):
                a, b2, d, e = k * 3 + j, k * 3 + j + 1, k * 3 + j + 4, k * 3 + j + 3
                faces += [(a, b2, d), (a, d, e)]
        out.append((np.array(verts), np.array(faces), np.array(c), bone_at(0.5 * (y0 + y1), L)))
    at, sk = geo["at"], geo["sk"]
    v, f, al, ac = leaf(at(0, 0.55, sk * 0.72), at(0, 1.30, sk * 0.02), sk * 1.30, geo["over"], (8, 5, 3)[lod], (7, 5, 3)[lod], 0.55, 0.62, 0.95)
    out.append((v, f, np.array((0.060, 0.048, 0.042)) * (0.8 + 2.6 * st(0.80, 1.0, al))[:, None], "Head"))
    return out


dressed("paneback", panes, face_of="goat", tone=0.92, tall=1.30, body=1.30, depth=0.56, wide=0.205, hump=0.035, hump_at=0.02, rump=-0.02, muscle=1.02, leg=1.26, foot=1.25, neck=0.34, neck_up=18, neck_r=0.165, neck_r1=0.098, neck_bow=0.8, throat=1.1,
        head=0.330, head_down=36, skull=0.080, ear=0.115, ear_w=0.040, ear_out=1.0, ear_up=0.10, ear_shape="round", tail=0.30, tail_r=0.030, tail_tuft=0.0, horns=None, iris=(0.16, 0.22, 0.18),
        back=(0.105, 0.112, 0.100), flank=(0.235, 0.240, 0.205), belly=(0.47, 0.46, 0.38), legs=(0.120, 0.120, 0.105), face=(0.330, 0.330, 0.285), stripe=0.0, face_mask=0.0, throat_pale=0.35, muzzle_pale=0.5, hairy=0.45, feed="crown", run_kind="amble", run=0.7, stride=0.66, tris=6800, hoof=(0.10, 0.10, 0.095),
        tufts=(T("breast", 40, 0.060, hang=0.8), T("skirt", 60, 0.055, hang=0.8)))
dressed("needleback", splinters, **{**SMALL, **dict(face_of="marmot", tone=0.80, tall=0.19, body=1.62, depth=0.72, wide=0.330, rump=0.10, leg=1.20, foot=1.35, neck=0.13, neck_up=10, neck_r=0.235, neck_r1=0.170, head=0.470, head_down=22, skull=0.140, ear=0.110, ear_w=0.055, ear_shape="round", tail=0.26, tail_r=0.035, bushy=0.030, tail_up=20,
        back=(0.060, 0.056, 0.056), flank=(0.125, 0.115, 0.108), belly=(0.42, 0.38, 0.33), legs=(0.070, 0.060, 0.056), face=(0.210, 0.190, 0.170), stripe=0.0, run_kind="bound", hairy=0.9, claws=0.055, iris=(0.05, 0.05, 0.045), nose=(0.05, 0.04, 0.04),
        tufts=(T("cheek", 30, 0.110, lift=0.35), T("skirt", 60, 0.090, hang=0.4)))})
beast("slantcat", face_of="cat", plan="cat", tone=0.96, tall=0.66, body=1.28, depth=0.390, wide=0.112, tuck=0.035, leg=1.06, foot=1.30, muscle=1.05, neck=0.225, neck_up=28, neck_r=0.115, neck_r1=0.084, head=0.232, head_down=14, skull=0.080, ear=0.135, ear_w=0.044, ear_out=0.55, ear_up=1.0, ear_back=0.1, ear_shape="point", ear_tip=0.8, tail=1.12, tail_r=0.020, tail_up=22,
      tail_tuft=0.022, back=(0.400, 0.395, 0.350), flank=(0.560, 0.545, 0.480), belly=(0.80, 0.78, 0.71), stripe=0.5, dark=(0.060, 0.060, 0.062), pattern=2, pat_col=(0.130, 0.135, 0.130), pat_scale=1.7, hairy=0.40, run=1.7, tris=7200, face=(0.590, 0.570, 0.500), iris=(0.32, 0.46, 0.36), throat_pale=0.8, belly_line=0.30,
      tufts=(T("cheek", 40, 0.060, lift=0.3), T("britch", 24, 0.040)))
dressed("saltplough", ploughshare, face_of="boar", plan="hog", tall=0.70, body=1.62, depth=0.600, wide=0.235, hump=0.0, rump=-0.05, leg=1.18, foot=2.0, neck=0.150, neck_up=-4, neck_r=0.200, neck_r1=0.135, head=0.400, head_down=34, skull=0.094, ear=0.120, ear_w=0.036, ear_up=0.8, ear_out=0.7, ear_shape="point", tail=0.42, tail_r=0.030, tail_tuft=0.0, horns=None,
        tone=1.0, back=(0.34, 0.27, 0.235), flank=(0.38, 0.300, 0.265), belly=(0.56, 0.440, 0.390), legs=(0.200, 0.150, 0.130), face=(0.300, 0.230, 0.200), dark=(0.085, 0.060, 0.052), stripe=0.0, bare=True, hairy=0.0, throat_pale=0.3, nose=(0.20, 0.115, 0.100), hoof=(0.10, 0.080, 0.070), run_kind="amble", run=0.8, stride=0.60, tris=6400, tufts=())
beast("panrunner", **{**HOUND, **dict(face_of="fox", tone=0.96, tall=0.50, body=0.98, depth=0.345, wide=0.102, tuck=0.045, leg=0.80, foot=1.30, neck=0.27, neck_up=44, neck_r=0.092, neck_r1=0.068, head=0.300, head_down=16, skull=0.068, ear=0.350, ear_w=0.092, ear_up=1.0, ear_out=0.62, ear_back=0.05, ear_shape="point", ear_cup=0.55, ear_low=0.62, ear_in=(0.62, 0.40, 0.34),
      tail=0.72, tail_r=0.014, bushy=0.030, tail_up=8, tail_dark=0.9, back=(0.62, 0.555, 0.480), flank=(0.76, 0.700, 0.620), belly=(0.86, 0.83, 0.77), legs=(0.200, 0.165, 0.145), sock=0.9, dark=(0.050, 0.044, 0.042), stripe=0.0, face=(0.78, 0.710, 0.620), face_mask=0.0, throat_pale=0.9, hairy=0.7, tris=6200, run=1.7, iris=(0.42, 0.20, 0.05), marks=None,
      tufts=(T("cheek", 34, 0.070, wide=0.18, lift=0.30), T("tail", 60, 0.080, lift=0.3), T("britch", 20, 0.040)))})
feathered("mirrorstilt", tall=1.12, body=0.36, deep=0.150, wide=0.135, tilt=14, neck=0.46, neck_up=76, neck_r=0.030, neck_r1=0.019, curve=1.5, head=0.060, bill=0.215, bill_r=0.0135, bill_down=-0.42, bill_hook=-0.6, bill_wide=1.9, leg=0.86, leg_r=0.0075, foot=0.080, web=True, span=1.75, chord=0.200, hand=0.54, point=0.55, tail=0.13, tail_w=0.040, wing_long=1.10, crest=0.10,
          back=(0.185, 0.225, 0.285), breast=(0.83, 0.84, 0.85), belly=(0.86, 0.86, 0.86), neck_c=(0.80, 0.82, 0.84), head_c=(0.235, 0.280, 0.340), bill_c=(0.055, 0.050, 0.060), leg_c=(0.44, 0.115, 0.190), wing_c=(0.205, 0.255, 0.325), tip_c=(0.045, 0.050, 0.065), under=(0.74, 0.77, 0.80), edge_c=(0.70, 0.74, 0.78), crest_c=(0.44, 0.115, 0.190), bill_tip=(0.60, 0.21, 0.26), bill_at=0.70,
          beats=0.44, fly_neck=(-60, -10, 66), tris=3000, iris=(0.50, 0.10, 0.09), tone=0.95, scallop=0.030, tail_n=7)


def main():
    names = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(BEASTS)
    for name in names:
        for o in list(bpy.data.objects):
            bpy.data.objects.remove(o)
        build(BEASTS[name]())


if __name__ == "__main__":
    main()
