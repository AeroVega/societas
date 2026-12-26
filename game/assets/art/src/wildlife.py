# Builds the ordinary animals (sim/wildlife.h; drawn by scripts/wildlife/):
#
#   blender --background --factory-startup --python game/assets/art/src/wildlife.py -- cragbuck greatox ...
#
# Each is sculpted as a solid (early_animals.py: tubes and balls run together, meshed, thinned to three
# levels of detail), painted, bound to its bones and put through its paces. What it writes, for each,
# is build/wildlife/<name>.beast (a json line, then raw arrays); tools/wildlife-assets.ps1 turns those
# into game/assets/art/wildlife/<name>.res. Metres, Z up, facing +Y, standing on z = 0.
#
#   Col        the colour, square-rooted, times the open sky; alpha 0 bare skin or scales, 0.5 hair or
#              feather, 1 horn, hoof, beak, shell and eye
#   UV         how strongly the species' pattern shows there, and how long the hair is
#   bones      four a point, by the distance to each bone's flesh
#   clips      24 poses each of every bone, as 3 x 4 matrices from where it stands at rest
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import early_life as el          # noqa: E402
import early_animals as ea       # noqa: E402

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
        self.soft = 1.0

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


# --- Building ----------------------------------------------------------------------------------------

def normals(v, f):
    n = np.zeros_like(v)
    fn = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    for k in range(3):
        np.add.at(n, f[:, k], fn)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def skin_of(b, tris, whole):
    """The solid's skin, thinned to about `tris` triangles."""
    ob = whole.copy()
    ob.data = whole.data.copy()
    bpy.context.scene.collection.objects.link(ob)
    p, _ = el.points(ob)
    keep = np.clip(b.keep(p) if b.keep else np.zeros(len(p)), 0, 1)
    ea.thin(ob, tris, keep * 0.5 + 0.3)
    me = ob.data
    me.calc_loop_triangles()
    f = np.empty(len(me.loop_triangles) * 3, np.int64)
    me.loop_triangles.foreach_get("vertices", f)
    p, n = el.points(ob)
    sky = 0.40 + 0.60 * el.open_sky(ob, 0.45 * b.tall, 26)
    bpy.data.objects.remove(ob)
    return p, n, f.reshape(-1, 3), sky


def relax(ob, rounds, hold):
    p, _ = el.points(ob)
    e = np.empty(len(ob.data.edges) * 2, np.int64)
    ob.data.edges.foreach_get("vertices", e)
    a, c = e[::2], e[1::2]
    n = np.bincount(np.concatenate([a, c]), minlength=len(p))[:, None]
    soft = (1 - np.clip(hold(p), 0, 1))[:, None] * 0.85
    for _ in range(rounds):
        q = np.stack([np.bincount(a, p[c, k], len(p)) + np.bincount(c, p[a, k], len(p)) for k in range(3)], axis=1) / n
        p = p + (q - p) * soft
    el.put(ob, p)


def build(b):
    el.clear() if hasattr(el, "clear") else None
    b.solid.work()
    whole = b.solid.mesh(b.name)
    relax(whole, b.ease, b.keep if b.keep else (lambda p: np.zeros(len(p))))
    levels = []
    for lod, share in enumerate((1.0, 0.24, 0.055)):
        tris = max(int(b.tris * share), 90)
        p, n, f, sky = skin_of(b, tris, whole)
        rgb, kind, pat, hair = b.paint(p, n)
        idx, w = b.weights(p)
        rgb = np.asarray(rgb) * (sky ** 0.8)[:, None]
        parts = [(p, n, f, rgb, kind, pat, hair, idx, w)]
        for make in b.extras:
            for part in make(lod):
                v, fc, c, k, q, h, share_of = part
                m = len(v)
                full = lambda a: np.broadcast_to(np.asarray(a, float), (m,))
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
                parts.append((v, normals(v, fc), fc, np.broadcast_to(np.asarray(c, float), (m, 3)), full(k), full(q), full(h), i2, w2))
        base, out = 0, [[] for _ in range(9)]
        for part in parts:
            for i, a in enumerate(part):
                out[i].append(a + base if i == 2 else a)
            base += len(part[0])
        levels.append([np.concatenate(a) for a in out])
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

    for p, n, f, rgb, kind, pat, hair, idx, w in levels:
        col = np.concatenate([np.sqrt(np.clip(rgb, 0, 1)), np.asarray(kind, float)[:, None]], 1)
        ww = np.round(w * 255)
        ww[:, 0] += 255 - ww.sum(1)
        head["levels"].append({"points": len(p), "tris": len(f), "pos": put(turn(p), '<f4'), "nor": put(turn(n), '<f4'), "col": put(col, '<f4'),
                               "uv": put(np.stack([pat, hair], 1), '<f4'), "bone": put(idx, 'u1'), "weight": put(ww, 'u1'),
                               "index": put(f[:, ::-1], '<i4')})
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
    print("BUILT %s: %s triangles, %d bones, %d poses, %.2f m tall" % (b.name, "/".join(str(len(x[2])) for x in levels), len(b.bones), len(poses), p[:, 2].max()), flush=True)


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

QUAD = dict(
    tall=1.0, body=1.20, depth=0.42, wide=0.150, tuck=0.10, hump=0.02, rump=0.0, muscle=1.0, leg=1.0, columns=False, paws=False, foot=1.0,
    neck=0.55, neck_up=48, neck_r=0.120, neck_r1=0.070, head=0.34, head_down=38, skull=0.075, muzzle=0.045, muzzle_len=0.55, brow=1.0, blunt=1.0,
    ear=0.13, ear_w=0.036, ear_up=0.6, ear_out=0.8, ear_drop=0.0, ear_back=0.25, ear_low=0.62, ear_front=(0.35, 0.9, -0.1), tail=0.36, tail_r=0.014, tail_tuft=0.030, tail_up=0.0, bushy=0.0,
    mane=0.0, beard=0.0, shag=0.0, horns=None, trunk=False, hump_fat=0.0,
    back=(0.22, 0.13, 0.07), flank=(0.33, 0.21, 0.11), belly=(0.62, 0.53, 0.42), legs=None, face=None, dark=(0.045, 0.030, 0.022), hoof=(0.05, 0.04, 0.035),
    horn=(0.12, 0.095, 0.07), rump_pale=0.0, face_mask=0.0, sock=0.0, stripe=0.4, bare=False, eye=1.0, nose=(0.03, 0.02, 0.018),
    pattern=0, pat_col=(0.05, 0.03, 0.02), pat_scale=1.0, belly_line=0.32, tris=5200, feed="ground", stride=0.72, run=1.35, run_kind="gallop", graze_dip=0.0, hairy=0.4)


def quadruped(name, **kw):
    q = {**QUAD, **kw}
    H = q["tall"]
    L, D, W = q["body"] * 0.93, q["depth"], q["wide"]
    leg_top = 1 - D
    b = Beast(name, H, L * H, q["tris"])
    S = ea.Solid((0, -0.75 * L - q["tail"] - 0.1, -0.02), (max(0.36, W * 1.9 + 0.08), 0.62 * L + q["neck"] + q["head"] + 0.35, 1.25 + q["neck"] + q["head"] * 0.6), 0.0078 if q["tris"] > 4000 else 0.0095)
    m = q["muscle"]
    y0, y1 = -0.40 * L, 0.34 * L       # the hips and the shoulders
    top = lambda y: 1.0 + q["hump"] * np.exp(-((y - 0.20 * L) / (0.20 * L)) ** 2) + q["rump"] * st(0.0, -0.3 * L, np.array([y]))[0] - 0.03 * np.exp(-(y / (0.20 * L)) ** 2)
    low = lambda y: 1 - D + q["tuck"] * st(0.12 * L, -0.34 * L, np.array([float(y)]))[0]
    rows = []
    for t, wv, cut in ((-0.505, 0.34, 0.62), (-0.45, 0.62, 0.34), (-0.36, 0.84, 0.13), (-0.22, 0.90, 0.02), (-0.04, 1.03, 0.0), (0.12, 1.02, 0.0), (0.25, 0.88, 0.02), (0.35, 0.66, 0.12), (0.43, 0.40, 0.30)):
        y = t * L
        hi, lo = top(y) - cut * D * 0.55, low(y) + cut * D * 0.75
        mid = lo + (hi - lo) * 0.52
        rows.append((0, y, mid, W * wv, hi - mid, mid - lo))
    S.tube(rows[::-1] if False else rows, 0.03, 40)
    if q["hump_fat"] > 0:
        S.ball((0, 0.10 * L, 1.0 + 0.05 * q["hump_fat"]), (0.66 * W, 0.24 * L, q["hump_fat"] * 1.15), 0.16)
    # Haunch and shoulder.
    hx, sx = W * 0.62, W * 0.66
    hip, stifle = v3(hx, y0 + 0.02 * L, 0.86 + q["rump"] * 0.5), v3(W * 0.80, y0 + 0.130 * L * min(1, leg_top / 0.5), leg_top + 0.01 + 0.18 * max(0.5 - leg_top, 0))
    legT = q["leg"] * 1.12
    shin = legT * (1.75 if q["columns"] else 1.0)
    if q["columns"]:
        hock, fet = v3(W * 0.74, y0 + 0.02 * L, min(0.27, 0.62 * leg_top)), v3(W * 0.74, y0 + 0.05 * L, 0.075)
        stifle = v3(W * 0.78, y0 + 0.09 * L, leg_top - 0.05)
    elif q["paws"]:
        hock, fet = v3(W * 0.70, y0 - 0.075 * min(1, leg_top / 0.5), min(0.245, 0.52 * leg_top)), v3(W * 0.70, y0 + 0.005, 0.055)
    else:
        hock, fet = v3(W * 0.66, y0 - 0.085 * min(1, leg_top / 0.5), min(0.400, 0.74 * leg_top)), v3(W * 0.62, y0 - 0.045, 0.105)
    toe = fet + v3(0, 0.085 * q["foot"], -fet[2])
    S.ball((hx * 0.86, y0 + 0.005 * L, 0.80 + q["rump"] * 0.6), (W * 0.50 * m, 0.120 * L, 0.140 * m), 0.12, (14, 0, 0))
    S.tube([(*(hip + v3(0, -0.01 * L, -0.02)), 0.060 * legT, 0.115 * L * m, 0.100 * L * m), (*(hip * 0.45 + stifle * 0.55 + v3(0, -0.03 * L, 0)), 0.058 * legT, 0.105 * L * m, 0.105 * L * m), (*(stifle + v3(0, -0.02 * L, 0)), 0.044 * legT, 0.070 * legT, 0.078 * legT)], 0.09, 16)
    S.tube([(*stifle, 0.044 * legT, 0.068 * legT, 0.072 * legT), (*(stifle * 0.5 + hock * 0.5), 0.031 * legT, 0.046 * legT, 0.044 * legT), (*hock, 0.021 * shin, 0.028 * shin, 0.024 * shin)], 0.045, 16)
    S.tube([(*(hock + v3(0, -0.012, 0.012)), 0.0205 * shin, 0.026 * shin, 0.024 * shin), (*(hock * 0.5 + fet * 0.5), 0.0155 * shin, 0.017 * shin, 0.018 * shin), (*fet, 0.0185 * shin, 0.020 * shin, 0.021 * shin)], 0.02, 14)
    shoulder, elbow = v3(sx, y1 + 0.045 * L, 1 - 0.62 * D), v3(sx * 0.98, y1 - 0.035 * L, leg_top + 0.055)
    if q["columns"]:
        carp, ffet = v3(sx, y1 - 0.01 * L, min(0.30, 0.66 * leg_top)), v3(sx, y1 - 0.005 * L, 0.075)
    elif q["paws"]:
        carp, ffet = v3(sx * 0.95, y1 - 0.01 * L, min(0.190, 0.42 * leg_top)), v3(sx * 0.95, y1 + 0.005, 0.050)
    else:
        carp, ffet = v3(sx * 0.90, y1 - 0.005 * L, min(0.365, 0.68 * leg_top)), v3(sx * 0.86, y1 - 0.008 * L, 0.105)
    ftoe = ffet + v3(0, 0.085 * q["foot"], -ffet[2])
    S.ball((sx * 0.86, y1 - 0.01 * L, 1 - 0.40 * D), (W * 0.36 * m, 0.075 * L, 0.36 * D), 0.09, (22, 8, 0))
    S.ball((sx * 0.92, y1 + 0.03 * L, 1 - 0.66 * D), (W * 0.34 * m, 0.062 * L, 0.10 * m), 0.09, (20, 0, 0))
    S.tube([(*(shoulder * 0.4 + elbow * 0.6), 0.050 * legT, 0.086 * legT, 0.084 * legT), (*elbow, 0.041 * legT, 0.062 * legT, 0.062 * legT), (*(elbow * 0.5 + carp * 0.5), 0.030 * legT, 0.038 * legT, 0.036 * legT), (*carp, 0.022 * shin, 0.024 * shin, 0.022 * shin)], 0.05, 20)
    S.tube([(*(carp + v3(0, 0, 0.012)), 0.0215 * shin, 0.0225 * shin, 0.021 * shin), (*(carp * 0.5 + ffet * 0.5), 0.0150 * shin, 0.0160 * shin, 0.0170 * shin), (*ffet, 0.0180 * shin, 0.0190 * shin, 0.0200 * shin)], 0.02, 14)
    for f, t in ((fet, toe), (ffet, ftoe)):
        r = 0.021 * legT * q["foot"]
        if q["columns"]:
            S.tube([(f[0], f[1], 0.10, 0.030 * legT, 0.032 * legT, 0.032 * legT), (f[0], f[1] + 0.008, 0.035, 0.040 * legT, 0.044 * legT, 0.040 * legT), (f[0], f[1] + 0.012, -0.03, 0.044 * legT, 0.050 * legT, 0.044 * legT)], 0.015, 10)
        elif q["paws"]:
            S.tube([(*(f + v3(0, -0.010, 0.0)), 0.024 * legT, 0.022, 0.030), (f[0], f[1] + 0.045 * q["foot"], 0.026 * q["foot"], 0.034 * legT * q["foot"] ** 0.5, 0.024 * q["foot"], 0.026 * q["foot"]), (f[0], f[1] + 0.085 * q["foot"], 0.018, 0.030 * legT * q["foot"] ** 0.5, 0.017 * q["foot"], 0.018)], 0.015, 12)
        else:
            for side in (-1, 1):
                x = f[0] + side * r * 0.52
                S.tube([(x, f[1] + 0.004, f[2] - 0.004, r * 0.55, r * 0.9, r * 0.9), (x, f[1] + 0.024, 0.055, r * 0.52, r * 0.82, r * 0.80), (x, f[1] + 0.040, 0.026, r * 0.60, r * 1.25, r * 1.10), (x, f[1] + 0.046, -0.01, r * 0.66, r * 1.7, r * 1.35)], 0.006, 12)
    # Neck and head.
    a = math.radians(q["neck_up"])
    base = v3(0, 0.36 * L, 1 - 0.36 * D)
    way = v3(0, math.cos(a), math.sin(a))
    poll = v3(0, 0.40 * L, 1 - 0.12 * D) + way * q["neck"]
    bow = v3(0, way[2], -way[1]) * 0.05 * q["neck"]
    n1, n2 = base * 0.66 + poll * 0.34 + bow, base * 0.33 + poll * 0.67 + bow * 0.6
    r0, r1 = q["neck_r"], q["neck_r1"]
    S.tube([(0, 0.24 * L, 1 - 0.46 * D, r0 * 0.85, r0 * 1.25, r0 * 1.35), (*base, r0 * 0.80, r0 * 1.2, r0 * 1.25), (*n1, lerp(r0, r1, 0.45) * 0.72, lerp(r0, r1, 0.42), lerp(r0, r1, 0.42)), (*n2, lerp(r0, r1, 0.8) * 0.75, lerp(r0, r1, 0.8), lerp(r0, r1, 0.8)), (*poll, r1 * 0.78, r1 * 0.9, r1 * 0.95)], 0.07, 28)
    d = math.radians(q["head_down"])
    hw, over = v3(0, math.cos(d), -math.sin(d)), v3(0, math.sin(d), math.cos(d))
    hl, sk, mz = q["head"], q["skull"], q["muzzle"]
    at = lambda x, u, vv: (x, *(poll + hw * u * hl + over * vv)[1:])
    ml = q["muzzle_len"]
    S.tube([(*at(0, -0.06, 0.0), sk * 0.72, sk * 0.70, sk * 0.85), (*at(0, 0.10, sk * 0.06), sk * 0.95, sk * 0.90 * q["brow"], sk * 1.0), (*at(0, 1 - ml * 1.05, 0.0), sk * 0.86, sk * 0.78 * q["brow"], sk * 0.84),
            (*at(0, 1 - ml * 0.72, -sk * 0.14), lerp(sk, mz, 0.75) * 0.80, lerp(sk, mz, 0.72) * 0.80, lerp(sk, mz, 0.70) * 0.85), (*at(0, 1 - ml * 0.25, -sk * 0.24), mz * 0.86, mz * 0.86, mz * 0.86), (*at(0, 0.97, -sk * 0.27), mz * 0.80 * q["blunt"], mz * 0.78 * q["blunt"], mz * 0.74 * q["blunt"])], 0.03, 30)
    S.tube([(*at(0, 0.18, -sk * 0.72), sk * 0.60, sk * 0.42, sk * 0.34), (*at(0, 1 - ml * 0.7, -sk * 0.74), lerp(sk, mz, 0.6) * 0.62, mz * 0.5, mz * 0.42), (*at(0, 0.93, -sk * 0.27 - mz * 0.62), mz * 0.55, mz * 0.34, mz * 0.34)], 0.025, 16)
    eu = 1 - ml * 0.98
    eye = v3(*at(sk * 0.80, eu, sk * 0.34))
    er = 0.0135 * q["eye"] * (0.6 + 0.4 * sk / 0.075)
    S.ball(eye, (er * 1.1, er * 1.5, er * 1.25), 0.02)
    S.ball(at(mz * 0.42, 0.985, -sk * 0.18), (mz * 0.24, mz * 0.20, mz * 0.16), 0.004, (0, 0, -20), cut=True)
    if q["beard"] > 0:
        S.tube([(*at(0, 0.45, -sk * 0.9), 0.020, 0.03, 0.03), (*(np.array(at(0, 0.42, -sk * 1.0)) - v3(0, 0, q["beard"])), 0.006, 0.010, 0.010)], 0.03, 10)
    if q["mane"] > 0:
        S.tube([(*(p + v3(0, -way[2], way[1]) * (r + q["mane"] * 0.45)), 0.017, q["mane"] * 0.55, 0.05) for p, r in ((base, r0 * 0.9), (n1, lerp(r0, r1, 0.5)), (n2, lerp(r0, r1, 0.8)), (poll, r1 * 0.8))], 0.018, 20)
    if q["shag"] > 0:       # a skirt of long hair
        S.tube([(0, -0.40 * L, low(-0.4 * L) + 0.02, W * 0.7, 0.10, q["shag"] * 0.6), (0, -0.1 * L, low(-0.1 * L) + 0.04, W * 1.06, 0.14, q["shag"]), (0, 0.22 * L, low(0.2 * L) + 0.05, W * 1.0, 0.16, q["shag"] * 1.1), (0, 0.42 * L, 1 - 0.6 * D, W * 0.6, 0.14, q["shag"] * 1.2)], 0.05, 26)
    tb = v3(0, -0.485 * L, top(-0.45 * L) - 0.10 * D - 0.02)
    ta = math.radians(-72 + q["tail_up"])
    tw = v3(0, -math.cos(ta), math.sin(ta))
    t1, t2 = tb + tw * q["tail"] * 0.5 + v3(0, -0.02, 0), tb + tw * q["tail"] + v3(0, 0.0 + 0.10 * q["tail"] * (1 if q["tail_up"] > 60 else 0), 0.35 * q["tail"] * (q["tail_up"] > 100))
    tr = q["tail_r"]
    if q["bushy"] > 0:
        S.tube([(*(tb + v3(0, 0.04, 0)), tr * 1.4, tr * 1.4, tr * 1.4), (*lerp(tb, t1, 0.6), tr + q["bushy"] * 0.6, tr + q["bushy"] * 0.6, tr + q["bushy"] * 0.6), (*t1, tr + q["bushy"], tr + q["bushy"], tr + q["bushy"]), (*lerp(t1, t2, 0.6), tr + q["bushy"] * 0.8, tr + q["bushy"] * 0.8, tr + q["bushy"] * 0.8), (*t2, 0.008, 0.008, 0.008)], 0.03, 22)
    else:
        S.tube([(*(tb + v3(0, 0.05, 0.0)), tr * 1.8, tr * 1.8, tr * 1.8), (*t1, tr, tr, tr), (*lerp(t1, t2, 0.7), tr * 0.8 + q["tail_tuft"] * 0.55, tr * 0.8 + q["tail_tuft"] * 0.55, tr * 0.8 + q["tail_tuft"] * 0.55), (*t2, tr * 0.4 + q["tail_tuft"] * 0.35, tr * 0.4 + q["tail_tuft"] * 0.35, tr * 0.4 + q["tail_tuft"] * 0.35)], 0.02, 20)
    nose = v3(*at(0, 1.0, -sk * 0.27))
    trunk_pts = None
    if q["trunk"]:
        tl = q["trunk"]
        trunk_pts = [nose + v3(0, -0.02, 0.02), nose + v3(0, 0.045, -0.22 * tl), nose + v3(0, 0.02, -0.60 * tl), nose + v3(0, 0.06, -tl)]
        S.tube([(*trunk_pts[0], mz * 0.95, mz * 0.95, mz * 0.95), (*trunk_pts[1], mz * 0.72, mz * 0.75, mz * 0.75), (*trunk_pts[2], mz * 0.50, mz * 0.52, mz * 0.52), (*trunk_pts[3], mz * 0.36, mz * 0.38, mz * 0.38)], 0.05, 26)
    S.floor(0.0)
    S.low *= 1
    # To its own size: everything above was drawn with the withers 1 m up.
    S.step *= H
    S.low = S.low * H
    S.d = S.d * H
    b.solid = S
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
    if q["trunk"]:
        b.bone("Trunk1", R(trunk_pts[0]), R(trunk_pts[2]), "Head", mz * 0.8 * H, mz * 0.5 * H)
        b.bone("Trunk2", R(trunk_pts[2]), R(trunk_pts[3]), "Trunk1", mz * 0.5 * H, mz * 0.4 * H)
    ear_root = v3(*at(sk * 0.62, 0.02, sk * q["ear_low"]))
    ear_tip = ear_root + v3(q["ear_out"], -q["ear_back"], q["ear_up"]) / np.linalg.norm([q["ear_out"], q["ear_back"], q["ear_up"]]) * q["ear"]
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
    b.stiff = lambda p: st(-0.02, 0.14, (p / H - poll) @ hw / hl) * st(sk * 1.9, sk * 1.5, np.linalg.norm((p / H - poll) - ((p / H - poll) @ hw)[:, None] * hw, axis=1))

    face_of = lambda p: np.clip(1 - np.linalg.norm((p / H - (poll + hw * hl * 0.55)) / np.array([0.5, 1.0, 1.0]), axis=1) / (hl * 0.75), 0, 1)
    b.keep = lambda p: np.maximum(np.minimum(face_of(p) * 2.2, 1.0), 0.7 * st(0.13, 0.05, p[:, 2] / H))

    # Its coat.
    def paint(p, n):
        z, y, x = p[:, 2] / H, p[:, 1] / H, np.abs(p[:, 0]) / H
        c = p / H
        rag = 0.030 * el.fbm(c * 7.0, 4, 3)
        back, flank, belly = np.array(q["back"]), np.array(q["flank"]), np.array(q["belly"])
        rgb = el.mix(flank, back, st(1 - 0.42 * D, 1 - 0.05 * D, z + rag))
        trunk = st(0.44 * L, 0.36 * L, y) * st(-0.52 * L, -0.42 * L, y)
        line = 1 - D * (1 - q["belly_line"])
        rgb = el.mix(rgb, belly, st(line + 0.03, line - 0.05, z + rag * 1.4) * trunk * (z > leg_top - 0.12))
        rgb = el.mix(rgb, np.array(q["dark"]), q["stripe"] * st(0.040, 0.008, x) * (z > 1 - 0.25 * D) * (y < 0.42 * L))
        lg = np.array(q["legs"]) if q["legs"] is not None else flank * 0.9
        rgb = el.mix(rgb, lg, st(leg_top + 0.05, leg_top - 0.10, z))
        rgb = el.mix(rgb, np.array(q["dark"]) if q["sock"] > 0 else belly, abs(q["sock"]) * st(0.34, 0.24, z + rag))
        neck_t = st(0.40 * L, 0.52 * L, y) * (z > leg_top + 0.05)
        fc = np.array(q["face"]) if q["face"] is not None else flank
        u = (c - poll) @ hw / hl
        vv = (c - poll) @ over
        in_head = st(-0.10, 0.06, u) * (np.linalg.norm(c - (poll + hw * hl * 0.5), axis=1) < hl * 0.85)
        rgb = el.mix(rgb, fc, in_head)
        throat = neck_t * st(0.1, 0.8, n[:, 1] - 0.5 * n[:, 2]) * (1 - in_head)
        rgb = el.mix(rgb, belly, 0.55 * throat)
        rgb = el.mix(rgb, belly, 0.8 * in_head * st(-sk * 0.42, -sk * 0.78, vv))
        if q["face_mask"] > 0:
            rgb = el.mix(rgb, np.array(q["dark"]), q["face_mask"] * in_head * st(sk * 0.75, sk * 0.35, x) * st(0.15, 0.4, u) * (vv > -sk * 0.4))
        if q["face_mask"] < 0:
            rgb = el.mix(rgb, belly, -q["face_mask"] * in_head * st(sk * 0.5, sk * 0.15, x) * (vv > -sk * 0.2))
        ring = np.linalg.norm(np.stack([x - eye[0], y - eye[1], z - eye[2]], 1), axis=1)
        rgb = el.mix(rgb, np.array(q["dark"]), in_head * st(er * 2.1, er * 1.3, ring))
        rgb = el.mix(rgb, np.array(q["nose"]), st(0.90, 0.965, u) * in_head)
        if q["rump_pale"] > 0:
            rgb = el.mix(rgb, belly, q["rump_pale"] * st(-0.44 * L, -0.50 * L, y + 0.05 * (z - 0.8)) * (z > leg_top) * (x < W * 0.9))
        tail_t = st(-0.52 * L, -0.56 * L, y) * (z > 0.25) * (x < 0.09)
        if q["tail_tuft"] > 0.02 or q["bushy"] > 0:
            far = np.linalg.norm(c - tb, axis=1) / max(q["tail"], 1e-3)
            rgb = el.mix(rgb, np.array(q["dark"]), 0.85 * tail_t * st(0.62, 0.85, far))
        if q["mane"] > 0:
            crest = neck_t * st(0.035, 0.012, x) * st(0.2, 0.7, n[:, 2] * way[1] - n[:, 1] * way[2] + 0.35)
            rgb = el.mix(rgb, np.array(q["dark"]), 0.9 * crest * (1 - in_head * 0.6))
        hoofy = st(0.047, 0.036, z) if not q["paws"] and not q["columns"] else st(0.03, 0.012, z) * 0.6
        rgb = el.mix(rgb, np.array(q["hoof"]), hoofy)
        kind = np.where((hoofy > 0.5) | (u > 0.95) & (in_head > 0.5), 1.0, 0.0 if q["bare"] else 0.5)
        rgb = rgb * (0.90 + 0.14 * el.fbm(c * np.array([26.0, 11.0, 20.0]), 12, 3))[:, None]
        pat = (1 - in_head * 0.75) * st(0.12, 0.30, z) * (1 - 0.9 * st(line, line - 0.1, z) * trunk)
        hair = np.clip(q["hairy"] + 0.4 * (q["shag"] > 0) * st(1 - 0.5 * D, 1 - D, z), 0, 1) * (1 - 0.6 * in_head)
        return rgb, kind, pat, hair

    b.paint = paint

    def eyes(lod):
        out = []
        if lod == 2:
            return out
        for s in (1, -1):
            v, f = ball(R(eye * v3(s, 1, 1)) + v3(s * er * 0.42 * H, 0, 0), er * H, 12 if lod == 0 else 6)
            out.append((v, f, (0.012, 0.008, 0.006), 1.0, 0, 0, "Head"))
        return out

    def ears(lod):
        v, f, al, ed = leaf(R(ear_root) - (R(ear_tip) - R(ear_root)) * 0.10, R(ear_tip) - v3(0, 0, q["ear_drop"] * q["ear"] * H), q["ear_w"] * H, tuple(np.array(q["ear_front"]) + v3(0, 0, 0.5 * q["ear_drop"])), *((7, 5) if lod == 0 else (4, 3) if lod == 1 else (2, 3)))
        if q["ear_drop"]:
            v[:, 2] -= (al ** 2) * q["ear_drop"] * q["ear"] * H * 0.5
        inner = np.array(q["flank"]) * 0.8
        c = el.mix(el.mix(inner, np.array(q["belly"]) * 0.8, 0.5 * (1 - ed)), np.array(q["dark"]), 0.7 * st(0.80, 1.0, al))
        part = (v, f, c, 0.5, 0, 0.2, "Ear_L")
        mv, mf = mirror((v, f))
        return [part, (mv, mf, c, 0.5, 0, 0.2, "Ear_R")]

    b.extras += [eyes, ears]
    if q["horns"]:
        crown = lambda x, u, vv: np.array(at(x, u, vv))
        horn_c = np.array(q["horn"])

        def horns(lod):
            out = []
            sides, dens = ((9, 1.0), (5, 0.45), (3, 0.25))[lod]
            for path, rad, col in q["horns"](crown, sk):
                n = max(int(len(path) * dens), 3)
                pick = np.linspace(0, len(path) - 1, n)
                pp = np.stack([np.interp(pick, range(len(path)), np.array(path)[:, i]) for i in range(3)], 1)
                rr = np.interp(pick, range(len(rad)), rad)
                v, f, al = sweep(R(pp), rr * H, sides)
                base_c = horn_c if col is None else np.array(col)
                c = base_c[None, :] * (0.7 + 0.7 * al)[:, None]
                out.append((v, f, c, 1.0, 0, 0, "Head"))
                mv, mf = mirror((v, f))
                out.append((mv, mf, c, 1.0, 0, 0, "Head"))
            return out
        b.extras.append(horns)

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
        if q["trunk"]:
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

    sink = (low(np.float64(0.05 * L)) - 0.012) * H

    def lie(t):
        if q["trunk"]:          # it sleeps on its feet
            return frame((0, 0, 0.003 * H * sin(t * 2)), neck1=-7 + sin(t), head=-6, trunk=4 + 3 * sin(t), trunk2=-6 + 4 * sin(t + 0.1), tail_side=8 * sin(t * 2), ear=24 * max(sin(t * 3), 0))
        fore = (30, 4, 2, 0) if q["paws"] else (30, -8, 186, 186)
        fold = {leg: ((44, 208, -4, 0) if leg[0] == "H" else fore) for leg in legs}
        return frame((0, 0, -sink + 0.004 * H * sin(t * 2)), neck1=-4 + 2 * sin(t), neck2=3 * sin(t + 0.2), head=2 * sin(t * 2), yaw=14 * sin(t), tail=-max(58 - q["tail_up"], 0), tail_side=22 + 6 * sin(t * 2), ear=14 * max(sin(t * 4), 0), fold=fold)

    slow = math.sqrt(max(H, 0.15))
    b.clips = {"idle": dict(seconds=5.0, pose=idle), "feed": dict(seconds=5.5, pose=feed), "walk": dict(seconds=1.15 * slow, pose=walk, stride=walk_t / 0.62),
               "run": dict(seconds=run_s * slow, pose=run, stride=run_t / run_d), "rest": dict(seconds=6.0, pose=lie)}
    b.meta = {"pattern": q["pattern"], "pat_col": list(q["pat_col"]), "pat_scale": q["pat_scale"] / H, "bare": bool(q["bare"]), "body": "quad"}
    return b


# --- The species --------------------------------------------------------------------------------------------

def curve(points, n=22):
    return [tuple(p) for p in ea.spline(np.array(points, float), n)]


def taper(r, n=22, tip=0.12, p=0.7):
    return [r * (tip + (1 - tip) * (1 - i / (n - 1)) ** p) for i in range(n)]


def ridged(r, n=40, rings=11, deep=0.14, tip=0.12):
    return [r * (tip + (1 - tip) * (1 - i / (n - 1)) ** 0.7) * (1 + deep * math.cos(i / (n - 1) * rings * math.tau) * (i < n * 0.75)) for i in range(n)]


def horns_back(long, r, wide=0.35, curl=1.0):
    def f(at, sk):
        p = at(sk * 0.42, 0.10, sk * 0.80)
        pts = [p, p + v3(0.10 * wide, -0.02, 0.32) * long, p + v3(0.30 * wide, -0.26, 0.55) * long, p + v3(0.62 * wide, -0.62 * curl, 0.50) * long, p + v3(0.95 * wide, -0.86 * curl, 0.22) * long]
        return [(curve(pts, 40), ridged(r), None)]
    return f


def horns_lyre(long, r):
    def f(at, sk):
        p = at(sk * 0.34, 0.06, sk * 0.84)
        pts = [p, p + v3(0.10, -0.12, 0.28) * long, p + v3(0.30, -0.30, 0.55) * long, p + v3(0.30, -0.34, 0.82) * long, p + v3(0.10, -0.22, 1.05) * long]
        return [(curve(pts, 40), ridged(r, rings=13), None)]
    return f


def horns_out(long, r):
    def f(at, sk):
        p = at(sk * 0.62, 0.02, sk * 0.62)
        pts = [p - v3(sk * 0.3, 0, 0), p + v3(0.34, 0.02, -0.02) * long, p + v3(0.72, 0.14, 0.06) * long, p + v3(0.92, 0.26, 0.36) * long, p + v3(0.90, 0.24, 0.66) * long]
        return [(curve(pts, 26), taper(r, 26), None)]
    return f


def horns_boss(long, r):
    def f(at, sk):
        p = at(sk * 0.10, 0.02, sk * 0.92)
        pts = [p, p + v3(0.45, -0.02, -0.10) * long, p + v3(0.72, 0.04, -0.58) * long, p + v3(0.92, 0.22, -0.72) * long, p + v3(1.05, 0.40, -0.38) * long]
        return [(curve(pts, 26), taper(r, 26, 0.10, 0.9), None)]
    return f


def antlers(long, r, tines=4, palm=0.0, sweep_back=0.5):
    col = (0.30, 0.225, 0.15)

    def f(at, sk):
        p = at(sk * 0.45, 0.06, sk * 0.80)
        beam = curve([p, p + v3(0.22, -0.30 * sweep_back, 0.25) * long, p + v3(0.48, -0.52 * sweep_back, 0.55) * long, p + v3(0.52, -0.30 * sweep_back, 0.85) * long, p + v3(0.38, 0.06, 1.08) * long], 24)
        out = [(beam, taper(r, 24, 0.22, 0.6), col)]
        for k in range(tines):
            i = int(2 + (21 - 2) * k / max(tines - 1, 1) * 0.92)
            q = np.array(beam[i])
            l = long * (0.34 - 0.04 * k) * (1 + palm * 0.3 * k)
            out.append((curve([q, q + v3(0.12, 0.42, 0.10) * l, q + v3(0.10, 0.75, 0.62) * l], 8), taper(r * (0.72 - 0.08 * k), 8, 0.18), col))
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


def tusks(long, r, pairs=1, up=0.3, u=0.80, out_x=0.5):
    ivory = (0.62, 0.55, 0.42)

    def f(at, sk):
        out = []
        for k in range(pairs):
            p = at(sk * (0.62 - 0.12 * k), u - 0.16 * k, -sk * (0.55 + 0.25 * k))
            l = long * (1 - 0.45 * k)
            out.append((curve([p, p + v3(0.10 * out_x, 0.30, -0.28) * l, p + v3(0.22 * out_x, 0.72, -0.30 + 0.3 * up) * l, p + v3(0.18 * out_x, 1.0, up) * l], 18), taper(r * (1 - 0.3 * k), 18, 0.16, 0.6), ivory))
        return out
    return f


BEASTS = {}


def beast(name, **kw):
    BEASTS[name] = lambda: quadruped(name, **kw)


def also(name, wild, **kw):
    """The domestic form of a wild kind: its own measures over the wild one's."""
    BEASTS[name] = lambda: quadruped(name, **{**wild, **kw})


CRAG = dict(tall=0.82, body=1.12, depth=0.46, wide=0.155, tuck=0.10, hump=0.035, muscle=1.1, leg=1.08, neck=0.34, neck_up=46, neck_r=0.125, neck_r1=0.080, head=0.32, head_down=42, skull=0.080, muzzle=0.046,
            ear=0.13, ear_out=1.0, ear_up=0.25, tail=0.14, tail_tuft=0.02, tail_up=40, beard=0.11, horns=horns_back(0.62, 0.036), hairy=0.7,
            back=(0.115, 0.085, 0.062), flank=(0.225, 0.170, 0.120), belly=(0.60, 0.54, 0.45), legs=(0.13, 0.095, 0.07), stripe=0.9, face_mask=0.6, horn=(0.10, 0.085, 0.07), graze_dip=0)
beast("cragbuck", **CRAG)
also("cragbuck_kept", CRAG, tall=0.72, wide=0.185, depth=0.52, hairy=1.0, shag=0.10, horns=horns_back(0.34, 0.030, 0.5), beard=0.07, back=(0.62, 0.55, 0.45), flank=(0.72, 0.66, 0.56), belly=(0.74, 0.69, 0.60), legs=(0.16, 0.12, 0.09),
     face=(0.12, 0.09, 0.07), stripe=0.0, face_mask=0.0, ear_up=-0.05, ear_drop=0.35, pattern=4, pat_col=(0.10, 0.07, 0.05), pat_scale=0.55, leg=1.0)
OX = dict(tall=1.62, body=1.26, depth=0.50, wide=0.185, tuck=0.06, hump=0.10, muscle=1.25, leg=1.12, neck=0.30, neck_up=22, neck_r=0.175, neck_r1=0.110, head=0.36, head_down=48, skull=0.092, muzzle=0.062, blunt=1.12,
          ear=0.13, ear_out=1.0, ear_up=0.0, tail=0.52, tail_tuft=0.032, horns=horns_out(0.60, 0.036), back=(0.035, 0.024, 0.018), flank=(0.095, 0.052, 0.030), belly=(0.16, 0.10, 0.065), legs=(0.05, 0.035, 0.026),
          stripe=0.0, face=(0.07, 0.042, 0.027), rump_pale=0.0, horn=(0.42, 0.37, 0.29), hairy=0.6, beard=0.05, belly_line=0.2, run=0.9)
beast("greatox", **OX)
also("greatox_kept", OX, tall=1.34, wide=0.200, depth=0.52, hump=0.03, muscle=1.05, horns=horns_out(0.30, 0.027), back=(0.36, 0.17, 0.075), flank=(0.42, 0.205, 0.095), belly=(0.66, 0.58, 0.48), legs=(0.40, 0.22, 0.12), face=(0.44, 0.23, 0.12),
     pattern=4, pat_col=(0.72, 0.66, 0.56), pat_scale=0.42, face_mask=-0.7, beard=0.0, hairy=0.4)
SNOW = dict(tall=1.12, body=1.20, depth=0.44, wide=0.150, tuck=0.08, hump=0.02, neck=0.42, neck_up=30, neck_r=0.130, neck_r1=0.085, head=0.34, head_down=36, skull=0.075, muzzle=0.054, foot=1.35, ear=0.09, tail=0.12, tail_tuft=0.03, tail_up=30,
            horns=antlers(0.72, 0.022, 5, 0.6, 0.9), shag=0.06, beard=0.05, back=(0.15, 0.115, 0.085), flank=(0.24, 0.195, 0.150), belly=(0.66, 0.62, 0.55), legs=(0.12, 0.09, 0.07), sock=-0.5, stripe=0.2, rump_pale=1.0, hairy=0.9, face=(0.20, 0.155, 0.12))
beast("snowdeer", **SNOW)
also("snowdeer_kept", SNOW, tall=1.02, wide=0.165, horns=antlers(0.42, 0.019, 3, 0.3, 0.7), back=(0.42, 0.36, 0.29), flank=(0.55, 0.49, 0.41), belly=(0.74, 0.70, 0.63), face=(0.36, 0.30, 0.24), pattern=4, pat_col=(0.76, 0.73, 0.68), pat_scale=0.5)
COLT = dict(tall=1.34, body=1.16, depth=0.43, wide=0.140, tuck=0.09, hump=0.02, muscle=1.12, leg=1.0, neck=0.52, neck_up=48, neck_r=0.135, neck_r1=0.080, head=0.38, head_down=48, skull=0.078, muzzle=0.050, muzzle_len=0.62, foot=1.15,
            ear=0.11, ear_out=0.25, ear_up=1.0, tail=0.50, tail_r=0.018, tail_tuft=0.050, mane=0.055, back=(0.30, 0.205, 0.105), flank=(0.44, 0.325, 0.185), belly=(0.68, 0.60, 0.46), legs=(0.36, 0.26, 0.15), sock=0.85, stripe=0.95, face=(0.34, 0.24, 0.14),
            pattern=2, pat_col=(0.09, 0.055, 0.035), pat_scale=1.0, nose=(0.05, 0.035, 0.03), run=1.5)
beast("steppecolt", **COLT)
also("steppecolt_kept", COLT, tall=1.52, muscle=1.2, neck=0.56, neck_up=52, mane=0.085, tail_tuft=0.065, back=(0.13, 0.055, 0.026), flank=(0.21, 0.092, 0.040), belly=(0.28, 0.14, 0.07), legs=(0.10, 0.05, 0.03), face=(0.17, 0.075, 0.035), face_mask=-0.8, stripe=0.0, pattern=0)
beast("lyrehorn", tall=0.92, body=1.10, depth=0.39, wide=0.125, tuck=0.13, leg=0.86, neck=0.46, neck_up=54, neck_r=0.095, neck_r1=0.058, head=0.32, head_down=40, skull=0.066, muzzle=0.038, ear=0.15, tail=0.22, tail_tuft=0.022, horns=horns_lyre(0.52, 0.023),
      back=(0.31, 0.150, 0.060), flank=(0.44, 0.245, 0.110), belly=(0.76, 0.71, 0.62), rump_pale=1.0, stripe=0.3, face_mask=0.5, tris=4600, pattern=1, pat_col=(0.70, 0.60, 0.46), pat_scale=0.6)
DUNE = dict(tall=1.86, body=1.02, depth=0.37, wide=0.130, tuck=0.13, leg=0.84, neck=0.66, neck_up=38, neck_r=0.095, neck_r1=0.055, head=0.27, head_down=20, skull=0.056, muzzle=0.043, muzzle_len=0.60, foot=1.45, ear=0.055, tail=0.30, tail_tuft=0.022,
            hump_fat=0.13, back=(0.35, 0.235, 0.135), flank=(0.47, 0.345, 0.215), belly=(0.58, 0.47, 0.33), stripe=0.0, hairy=0.75, horn=(0, 0, 0), feed="ground", run=1.0, face=(0.44, 0.325, 0.21))
beast("duneback", **DUNE)
also("duneback_kept", DUNE, tall=1.90, wide=0.145, hump_fat=0.17, shag=0.05, back=(0.52, 0.40, 0.26), flank=(0.62, 0.50, 0.35), belly=(0.68, 0.58, 0.44), face=(0.60, 0.48, 0.34), beard=0.05, hairy=1.0)
beast("crownbrowser", tall=2.75, body=0.80, depth=0.34, wide=0.105, tuck=0.09, hump=0.06, rump=-0.10, leg=0.78, neck=0.92, neck_up=64, neck_r=0.105, neck_r1=0.052, head=0.27, head_down=26, skull=0.050, muzzle=0.032, ear=0.075, tail=0.36, tail_tuft=0.022,
      mane=0.022, horns=ossicones(0.10, 0.011), back=(0.42, 0.26, 0.12), flank=(0.52, 0.355, 0.185), belly=(0.68, 0.57, 0.40), legs=(0.60, 0.47, 0.30), pattern=3, pat_col=(0.21, 0.090, 0.035), pat_scale=1.0, stripe=0.0, feed="crown", run=0.7, stride=0.62)
beast("tuskbearer", tall=2.95, body=1.02, depth=0.52, wide=0.215, tuck=0.02, hump=0.03, rump=-0.05, muscle=1.0, leg=1.75, columns=True, foot=1.0, neck=0.18, neck_up=22, neck_r=0.175, neck_r1=0.150, head=0.32, head_down=48, skull=0.135, muzzle=0.066, muzzle_len=0.52,
      ear=0.30, ear_w=0.120, ear_out=0.45, ear_up=-0.75, ear_back=0.55, ear_low=0.35, ear_front=(0.9, 0.35, 0.25), tail=0.42, tail_tuft=0.016, trunk=0.74, horns=tusks(0.62, 0.028, 2, 0.35), back=(0.120, 0.098, 0.082), flank=(0.165, 0.136, 0.114), belly=(0.21, 0.170, 0.145), dark=(0.05, 0.04, 0.035), stripe=0.0, bare=True, hairy=0.1,
      hoof=(0.25, 0.21, 0.17), feed="trunk", run_kind="amble", run=0.6, stride=0.70, tris=6200, eye=0.7, belly_line=0.1)
beast("woodhart", tall=1.24, body=1.12, depth=0.42, wide=0.138, tuck=0.10, hump=0.01, neck=0.50, neck_up=56, neck_r=0.125, neck_r1=0.066, head=0.34, head_down=36, skull=0.070, muzzle=0.042, ear=0.17, ear_w=0.042, tail=0.13, tail_tuft=0.025, tail_up=20,
      horns=antlers(0.78, 0.023, 4), back=(0.24, 0.092, 0.036), flank=(0.36, 0.155, 0.064), belly=(0.60, 0.49, 0.36), rump_pale=0.9, stripe=0.5, legs=(0.26, 0.125, 0.06), hairy=0.6, face=(0.30, 0.145, 0.07), feed="crown", beard=0.0)
HOG = dict(tall=0.80, body=1.36, depth=0.56, wide=0.190, tuck=0.06, hump=0.09, rump=-0.06, muscle=1.0, leg=0.98, neck=0.16, neck_up=4, neck_r=0.205, neck_r1=0.140, head=0.46, head_down=30, skull=0.115, muzzle=0.066, muzzle_len=0.62, blunt=1.12, ear=0.13, ear_w=0.045, ear_up=1.0, ear_out=0.35,
           tail=0.26, tail_tuft=0.014, tail_r=0.010, mane=0.05, horns=tusks(0.13, 0.014, 1, 0.75, 0.90, 1.2), back=(0.050, 0.036, 0.028), flank=(0.110, 0.080, 0.058), belly=(0.17, 0.13, 0.10), legs=(0.05, 0.036, 0.03), stripe=0.6, face=(0.10, 0.072, 0.052), hairy=0.85, nose=(0.13, 0.075, 0.06),
           run=1.0, stride=0.66, tris=4400)
beast("mastswine", **HOG)
also("mastswine_kept", HOG, tall=0.76, wide=0.235, depth=0.62, body=1.52, hump=0.0, rump=0.03, mane=0.0, head=0.40, muzzle_len=0.50, muzzle=0.078, blunt=1.16, neck_r=0.21, neck_r1=0.150, horns=None, ear_up=0.1, ear_drop=0.9, ear=0.17, ear_w=0.065, tail=0.14, tail_up=70, back=(0.60, 0.335, 0.245), flank=(0.66, 0.40, 0.30),
     belly=(0.68, 0.44, 0.34), legs=(0.60, 0.36, 0.27), face=(0.66, 0.40, 0.30), stripe=0.0, pattern=4, pat_col=(0.055, 0.040, 0.034), pat_scale=0.40, hairy=0.25, nose=(0.52, 0.27, 0.22), dark=(0.30, 0.16, 0.12))
beast("wallower", tall=1.42, body=1.72, depth=0.66, wide=0.300, tuck=0.0, hump=0.02, rump=0.02, leg=1.55, columns=True, neck=0.14, neck_up=2, neck_r=0.260, neck_r1=0.215, head=0.56, head_down=16, skull=0.150, muzzle=0.135, muzzle_len=0.60, blunt=1.12, ear=0.075, ear_w=0.030, ear_up=1.0, ear_out=0.6,
      tail=0.22, tail_r=0.022, tail_tuft=0.0, back=(0.105, 0.070, 0.066), flank=(0.175, 0.115, 0.103), belly=(0.42, 0.26, 0.215), stripe=0.0, bare=True, hairy=0.0, hoof=(0.16, 0.11, 0.10), run_kind="amble", run=0.7, tris=4600, eye=1.1, belly_line=0.36, horns=tusks(0.10, 0.018, 1, 0.8, 0.86, 1.0))
beast("woolback", tall=1.32, body=1.16, depth=0.52, wide=0.190, tuck=0.0, hump=0.13, rump=-0.03, leg=1.10, neck=0.18, neck_up=8, neck_r=0.210, neck_r1=0.140, head=0.36, head_down=52, skull=0.105, muzzle=0.066, ear=0.08, tail=0.10, shag=0.15, beard=0.12, horns=horns_boss(0.32, 0.048),
      back=(0.090, 0.058, 0.037), flank=(0.062, 0.040, 0.027), belly=(0.045, 0.030, 0.021), legs=(0.42, 0.35, 0.27), face=(0.060, 0.041, 0.030), stripe=0.0, hairy=1.0, horn=(0.36, 0.31, 0.24), run=0.8, belly_line=0.5, sock=-0.6)
SMALL = dict(paws=True, tris=2400, tail_tuft=0.0, hoof=(0.10, 0.08, 0.06))
beast("longear", **{**SMALL, **dict(tall=0.25, body=1.42, depth=0.70, wide=0.240, tuck=0.06, rump=0.07, muscle=1.1, leg=1.05, foot=1.7, neck=0.20, neck_up=52, neck_r=0.150, neck_r1=0.115, head=0.44, head_down=26, skull=0.150, muzzle=0.085, muzzle_len=0.52, ear=0.70, ear_w=0.080, ear_up=1.0, ear_out=0.22,
      tail=0.10, bushy=0.05, tail_up=100, back=(0.22, 0.165, 0.105), flank=(0.36, 0.285, 0.195), belly=(0.74, 0.70, 0.62), stripe=0.0, eye=2.0, run_kind="bound", hairy=0.8, face=(0.33, 0.255, 0.17), dark=(0.06, 0.045, 0.035))})
beast("whistler", **{**SMALL, **dict(tall=0.21, body=1.85, depth=0.74, wide=0.340, tuck=-0.02, leg=1.35, foot=1.4, neck=0.16, neck_up=26, neck_r=0.255, neck_r1=0.200, head=0.52, head_down=16, skull=0.200, muzzle=0.135, muzzle_len=0.45, ear=0.10, ear_w=0.055, tail=0.62, bushy=0.075, tail_up=20,
      back=(0.255, 0.170, 0.085), flank=(0.40, 0.285, 0.150), belly=(0.56, 0.38, 0.19), stripe=0.2, eye=1.7, run_kind="bound", hairy=0.9, face=(0.14, 0.10, 0.07), face_mask=-0.5)})
beast("leafhanger", **{**SMALL, **dict(tall=0.52, body=0.98, depth=0.40, wide=0.155, tuck=0.05, hump=0.02, rump=-0.12, leg=1.05, foot=1.7, neck=0.14, neck_up=42, neck_r=0.125, neck_r1=0.095, head=0.27, head_down=12, skull=0.130, muzzle=0.066, muzzle_len=0.42, ear=0.085, ear_w=0.045, ear_out=1.0, ear_up=0.2, tail=1.05, tail_r=0.026, tail_up=118,
      bushy=0.0, tail_tuft=0.03, back=(0.060, 0.050, 0.046), flank=(0.120, 0.095, 0.080), belly=(0.62, 0.50, 0.33), face=(0.68, 0.58, 0.44), stripe=0.0, hairy=0.95, eye=1.7, face_mask=0.35, tris=3000, feed="crown")})
HOUND = dict(tall=0.74, body=1.14, depth=0.40, wide=0.115, tuck=0.13, leg=0.98, paws=True, foot=1.15, neck=0.34, neck_up=36, neck_r=0.120, neck_r1=0.088, head=0.36, head_down=14, skull=0.080, muzzle=0.040, muzzle_len=0.56, ear=0.125, ear_w=0.040, ear_up=1.0, ear_out=0.35, tail=0.46, bushy=0.040, mane=0.03,
             back=(0.105, 0.098, 0.092), flank=(0.255, 0.235, 0.210), belly=(0.60, 0.56, 0.50), legs=(0.34, 0.29, 0.235), stripe=0.7, face=(0.235, 0.205, 0.175), face_mask=0.35, hairy=0.95, tris=4200, run=1.5, eye=0.9)
beast("greycourser", **HOUND)
also("greycourser_kept", HOUND, tall=0.58, neck=0.32, mane=0.0, bushy=0.022, tail_up=128, ear_up=0.35, ear_out=0.9, ear_drop=0.8, ear=0.12, head=0.33, muzzle_len=0.50, back=(0.37, 0.205, 0.090), flank=(0.47, 0.275, 0.130), belly=(0.76, 0.70, 0.60), legs=(0.72, 0.64, 0.53), face=(0.42, 0.24, 0.115),
     face_mask=-0.8, stripe=0.0, pattern=4, pat_col=(0.76, 0.71, 0.62), pat_scale=0.42, hairy=0.6)
beast("dapplecat", tall=0.78, body=1.42, depth=0.42, wide=0.135, tuck=0.08, leg=1.12, paws=True, foot=1.35, muscle=1.15, neck=0.22, neck_up=14, neck_r=0.145, neck_r1=0.115, head=0.245, head_down=10, skull=0.108, muzzle=0.070, muzzle_len=0.40, blunt=1.05, ear=0.070, ear_w=0.040, ear_out=0.7, ear_up=0.9, tail=0.82, tail_r=0.026,
      tail_tuft=0.018, mane=0.0, back=(0.39, 0.215, 0.080), flank=(0.52, 0.335, 0.150), belly=(0.76, 0.69, 0.57), stripe=0.0, pattern=1, pat_col=(0.045, 0.028, 0.018), pat_scale=1.0, hairy=0.5, run=1.6, tris=4600, face=(0.50, 0.32, 0.15))
beast("browndelver", tall=1.02, body=1.32, depth=0.54, wide=0.215, tuck=0.02, hump=0.09, rump=-0.03, leg=1.55, paws=True, foot=1.7, neck=0.18, neck_up=8, neck_r=0.200, neck_r1=0.150, head=0.36, head_down=14, skull=0.125, muzzle=0.062, muzzle_len=0.52, ear=0.075, ear_w=0.045, ear_out=0.9, ear_up=0.8, tail=0.09, tail_r=0.03,
      back=(0.105, 0.060, 0.034), flank=(0.150, 0.088, 0.048), belly=(0.120, 0.070, 0.040), legs=(0.060, 0.038, 0.026), face=(0.245, 0.160, 0.092), stripe=0.0, hairy=1.0, run=1.0, stride=0.68, belly_line=0.2, pattern=0)
beast("redslink", **{**SMALL, **dict(tall=0.40, body=1.36, depth=0.40, wide=0.125, tuck=0.08, leg=0.92, foot=1.1, neck=0.30, neck_up=28, neck_r=0.125, neck_r1=0.100, head=0.38, head_down=12, skull=0.095, muzzle=0.038, muzzle_len=0.58, ear=0.22, ear_w=0.062, ear_up=1.0, ear_out=0.45, tail=0.88, bushy=0.095, tail_up=8,
      back=(0.40, 0.155, 0.045), flank=(0.53, 0.225, 0.070), belly=(0.78, 0.73, 0.65), legs=(0.09, 0.05, 0.032), sock=0.9, stripe=0.0, hairy=1.0, eye=1.3, tris=3000, run=1.4, face=(0.52, 0.22, 0.07))})


# --- Birds ------------------------------------------------------------------------------------------------
#
# A bird carries its wings twice, folded on its sides and spread; each pose folds one pair away to nothing.

BIRD = dict(tall=0.5, body=0.40, deep=0.17, wide=0.12, tilt=18, neck=0.20, neck_up=70, neck_r=0.045, neck_r1=0.030, curve=0.0, head=0.055, bill=0.09, bill_r=0.018, bill_hook=0.0, bill_down=0.1, leg=0.24, leg_r=0.010, foot=0.07, web=False,
            span=1.0, chord=0.16, hand=0.50, fingers=0.0, point=0.35, tail=0.14, tail_w=0.08, tail_up=0, crest=0.0, wattle=0.0, wing_long=1.0,
            back=(0.3, 0.3, 0.3), breast=(0.6, 0.6, 0.6), belly=(0.7, 0.7, 0.7), neck_c=None, head_c=None, bill_c=(0.4, 0.2, 0.05), leg_c=(0.35, 0.16, 0.05), tip_c=(0.05, 0.05, 0.05), wing_c=None, under=None, tail_c=None, bald=0.0,
            pattern=0, pat_col=(0.1, 0.08, 0.06), pat_scale=1.0, tris=2600, beats=0.42, flies=True, run_t=1.0, swim=False)


def bird(name, **kw):
    q = {**BIRD, **kw}
    H = q["tall"]                       # to the top of the back
    b = Beast(name, H, q["body"], q["tris"])
    L, D, W = q["body"], q["deep"], q["wide"]
    a = math.radians(q["tilt"])
    ax, up = v3(0, math.cos(a), math.sin(a)), v3(0, -math.sin(a), math.cos(a))
    mid = v3(0, 0, H - D * 0.5)
    P = lambda x, y, z: mid + v3(1, 0, 0) * x + ax * y + up * z
    size = max(H, L)
    S = ea.Solid((0, -L * 0.75 - q["tail"], -0.02 * size), (W * 0.8 + 0.05 * size, L * 0.6 + q["neck"] + q["head"] * 2 + q["bill"], H + q["neck"] * 1.1 + q["head"] * 2.5 + q["crest"]), size * 0.0105)
    S.tube([(*P(0, -0.52 * L, 0.10 * D), W * 0.12, D * 0.10, D * 0.10), (*P(0, -0.34 * L, 0.03 * D), W * 0.30, D * 0.26, D * 0.30), (*P(0, -0.08 * L, 0), W * 0.48, D * 0.44, D * 0.50), (*P(0, 0.16 * L, 0), W * 0.50, D * 0.46, D * 0.52),
            (*P(0, 0.36 * L, 0.04 * D), W * 0.36, D * 0.34, D * 0.36), (*P(0, 0.47 * L, 0.10 * D), W * 0.16, D * 0.18, D * 0.18)], 0.02 * size, 30)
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
    S.ball(skull, (hr * 0.86, hr * 1.22, hr * 0.96), 0.02 * size, (-6, 0, 0))
    # Thighs.
    hipx = W * 0.27
    hip = P(hipx, -0.04 * L, -0.12 * D)
    stand = v3(hipx * 1.02, hip[1] + 0.02 * L, 0)
    knee = v3(hipx * 1.1, hip[1] + 0.13 * L, H - D * 0.93)
    ankle = v3(hipx * 1.02, stand[1] - 0.055 * L - 0.03 * q["leg"], max(q["leg"] * 0.52, 0.012 * size))
    S.tube([(*hip, W * 0.16, D * 0.24, D * 0.24), (*(hip * 0.4 + knee * 0.6), W * 0.12, D * 0.18, D * 0.18), (*lerp(knee, ankle, 0.35), q["leg_r"] * 1.9, q["leg_r"] * 2.4, q["leg_r"] * 2.4), (*lerp(knee, ankle, 0.7), q["leg_r"] * 0.9, q["leg_r"], q["leg_r"])], 0.015 * size, 18)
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
        eye_at = skull + v3(hr * 0.80, hr * 0.42, hr * 0.22)
        rgb = rgb * (0.90 + 0.16 * el.fbm(p / size * np.array([30.0, 14.0, 22.0]), 9, 2))[:, None]
        rgb = el.mix(rgb, tip_c * 0.5 + rgb * 0.3, 0.6 * st(hr * 0.42, hr * 0.25, np.linalg.norm(np.abs(p) * np.array([1, 0, 0]) + p * np.array([0, 1, 1]) - eye_at, axis=1)))
        kind = np.where(nk * q["bald"] > 0.5, 0.0, 0.5)
        return rgb, kind, (1 - nk) * (1 - leggy), 0.35 * np.ones(len(p)) * (1 - hd * 0.5)

    b.paint = paint
    b.keep = lambda p: st(0.55, 0.8, (p - base) @ way / q["neck"]) * (p[:, 1] > base[1] - r0)

    def bits(lod):
        out = []
        sides = (8, 5, 3)[lod]
        # Bill.
        b0 = skull + v3(0, hr * 0.85, -hr * 0.06)
        bl, br = q["bill"], q["bill_r"]
        path = [b0, b0 + v3(0, bl * 0.45, -bl * q["bill_down"] * 0.25), b0 + v3(0, bl * 0.85, -bl * q["bill_down"] * 0.7), b0 + v3(0, bl * (1 - 0.3 * q["bill_hook"]), -bl * (q["bill_down"] + 0.35 * q["bill_hook"]))]
        v, f, al = sweep(curve(path, (9, 5, 3)[lod]), [br * (1 - 0.78 * (i / ((9, 5, 3)[lod] - 1)) ** 1.6) for i in range((9, 5, 3)[lod])], sides, 1.15)
        bc = np.array(q["bill_c"])
        out.append((v, f, el.mix(bc, bc * 0.35, st(0.72, 0.92, al)), 1.0, 0, 0, "Head"))
        if lod < 2:
            for s in (1, -1):
                v, f = ball(skull + v3(s * hr * 0.74, hr * 0.42, hr * 0.22), hr * 0.20, (10, 6)[lod])
                out.append((v, f, (0.010, 0.008, 0.006), 1.0, 0, 0, "Head"))
        if q["crest"]:
            for k in range((4, 2, 1)[lod]):
                r = skull + v3(0, -hr * (0.1 + 0.25 * k), hr * 0.8)
                v, f, al, ed = leaf(r, r + v3(0, -0.45 - 0.2 * k, 0.9 - 0.18 * k) * q["crest"], q["crest"] * 0.24, (1, 0, 0), 3, 3, 0.05)
                out.append((v, f, np.array(q["pat_col"]) if q["wattle"] == 0 else np.array([0.55, 0.035, 0.025]), 0.0 if q["wattle"] else 0.5, 0, 0, "Head"))
        if q["wattle"] and lod < 2:
            v, f = ball((0, 0, 0), 1.0, 8)
            v = v * np.array([0.25, 0.4, 1.0]) * q["wattle"] + skull + v3(0, hr * 0.9, -hr * 0.8 - q["wattle"] * 0.4)
            out.append((v, f, (0.55, 0.035, 0.025), 0.0, 0, 0, "Head"))
        # Legs and feet.
        lc = np.array(q["leg_c"])
        lr = q["leg_r"]
        v, f, al = sweep([lerp(knee, ankle, 0.55), ankle, lerp(ankle, stand, 0.5), stand + v3(0, 0, lr * 0.8)], [lr * 1.0, lr * 1.35, lr * 0.85, lr * 1.0], sides)
        w = [("Shin_L", None)]
        cut = v[:, 2] < ankle[2] + 1e-4
        idx = np.zeros((len(v), len(b.bones)))
        idx[~cut, b.at["Shin_L"]] = 1
        idx[cut, b.at["Shank_L"]] = 1
        for s, tag in ((1, "_L"), (-1, "_R")):
            vv, ff = (v, f) if s == 1 else mirror((v, f))
            out.append((vv, ff, lc, 0.0, 0, 0, Bones({"Shin" + tag: ~cut, "Shank" + tag: cut})))
        ft = q["foot"]
        toes = [(-26, 1.0), (0, 1.12), (26, 1.0), (180, 0.42)] if lod < 2 else [(0, 1.1)]
        for ang, l in toes:
            d = v3(math.sin(math.radians(ang)), math.cos(math.radians(ang)), 0)
            v, f, al = sweep([stand + v3(0, 0, lr * 0.8), stand + d * ft * l * 0.5 + v3(0, 0, lr * 0.75), stand + d * ft * l + v3(0, 0, lr * 0.25)], [lr * 0.95, lr * 0.65, lr * 0.3], max(sides - 2, 3))
            out.append((v, f, lc * 0.9, 0.0, 0, 0, "Toes_L"))
            out.append((*mirror((v, f)), lc * 0.9, 0.0, 0, 0, "Toes_R"))
        if q["web"]:
            v, f, al, ed = leaf(stand + v3(0, 0, lr * 0.5), stand + v3(0, ft * 0.95, lr * 0.3), ft * 0.44, (0, 0, 1), 3, 5, 0.0, 0.5, 0.9)
            for part, tag in (((v, f), "Toes_L"), (mirror((v, f)), "Toes_R")):
                out.append((*part, lc * 0.8, 0.0, 0, 0, tag))
        # The folded wings, a long shield of feathers lying along each side.
        g = (10, 6, 3)[lod]
        rows, faces, cols = [], [], []
        m = (7, 5, 3)[lod]
        wl = q["wing_long"]
        for i in range(g + 1):
            t = i / g
            y = lerp(0.30, -0.56 * wl, t)
            deep = D * 0.40 * math.sin(math.pi * min(t * 0.80 + 0.15, 1)) ** 0.7 * (1 - 0.86 * t ** 3)
            for j in range(m):
                h = j / (m - 1) * 2 - 1
                bulge = W * (0.545 * math.cos(h * 0.95) * (1 - 0.62 * max(t - 0.45, 0) ** 1.3 * 1.75) * (0.82 + 0.18 * math.sin(math.pi * min(t * 1.6, 1))))
                rows.append(P(bulge + 0.004 * size, y * L - abs(min(h, 0)) * 0.05 * L * t, D * 0.13 + h * deep - 0.02 * D * t))
                e = st(0.55, 0.95, np.array([t]))[0]
                feather = 0.86 + 0.16 * math.cos((h * 3 + t * 5) * math.pi)
                cols.append(el.mix(wing_c * feather, tip_c, np.array([e]))[0] if q["tip_c"] is not None else wing_c * feather)
        for i in range(g):
            for j in range(m - 1):
                x, y2 = i * m + j, (i + 1) * m + j
                faces += [(x, y2, y2 + 1), (x, y2 + 1, x + 1)]
        v, f = np.array(rows), np.array(faces)
        if normals(v, f)[:, 0].mean() < 0:
            f = f[:, ::-1]
        cols = np.array(cols)
        out.append((v, f, cols, 0.5, 0.8, 0.3, "Fold_L"))
        out.append((*mirror((v, f)), cols, 0.5, 0.8, 0.3, "Fold_R"))
        # The spread wings: two skins over the arm, feathers running out behind.
        if q["flies"]:
            ns, nc = ((22, 6), (12, 4), (5, 3))[lod]
            ch = q["chord"]
            fingers = q["fingers"]
            for skin in (1, -1):
                rows, faces, cols = [], [], []
                who = []
                for i in range(ns + 1):
                    t = i / ns
                    x = root[0] * 0.6 + (half - root[0] * 0.6) * t
                    elbow = 1 - q["hand"]
                    lead = root[1] + half * (0.055 * math.sin(math.pi * min(t / max(elbow, 0.05) * 0.5, 0.5 + 0.0)) - 0.30 * q["point"] * max(t - elbow, 0) ** 1.4 / q["hand"])
                    c = ch * ((1 - 0.10 * t) if t < elbow else (0.90 + 0.10 * elbow) * max(1 - ((t - elbow) / q["hand"]) ** (1.3 + 1.6 * (1 - q["point"])), 0) ** 0.62)
                    c = max(c, ch * 0.05)
                    notch = 1.0
                    if fingers and t > 0.62:
                        notch = 1 - fingers * (0.5 + 0.5 * math.cos((t - 0.62) / 0.38 * 6 * math.tau)) * (i % 1 == 0) * st(0.62, 0.75, np.array([t]))[0]
                    for j in range(nc + 1):
                        s = j / nc
                        thick = 0.055 * ch * math.sin(math.pi * min(s * 0.9 + 0.08, 1.0)) * (1 - 0.75 * t)
                        camber = 0.10 * ch * math.sin(math.pi * s ** 0.7) * (1 - 0.5 * t)
                        rows.append(v3(x, lead - c * s * (notch if s > 0.3 else 1.0), root[2] + 0.02 * half * math.sin(math.pi * t) + camber + skin * thick * (1 - s) ** 0.5))
                        far = t * 0.75 + s * 0.42 * (t > elbow * 0.6)
                        e = st(0.66, 0.86, np.array([far]))[0] if skin > 0 else st(0.72, 0.90, np.array([far]))[0]
                        base_c = wing_c if skin > 0 else (np.array(q["under"]) if q["under"] is not None else el.mix(belly, wing_c, np.array([0.25]))[0])
                        feather = 0.90 + 0.12 * math.cos(t * 26) * s
                        cols.append((base_c * (1 - e) + tip_c * e) * feather)
                        who.append(st(elbow - 0.10, elbow + 0.10, np.array([t]))[0])
                for i in range(ns):
                    for j in range(nc):
                        x, y2 = i * (nc + 1) + j, (i + 1) * (nc + 1) + j
                        tri = [(x, y2, y2 + 1), (x, y2 + 1, x + 1)]
                        faces += tri
                v, f = np.array(rows), np.array(faces)
                if normals(v, f)[:, 2].mean() * skin < 0:
                    f = f[:, ::-1]
                cols, who = np.array(cols), np.array(who)
                out.append((v, f, cols, 0.5, 0.0, 0.1, Bones({"Arm_L": 1 - who, "Hand_L": who})))
                out.append((*mirror((v, f)), cols, 0.5, 0.0, 0.1, Bones({"Arm_R": 1 - who, "Hand_R": who})))
        # The tail: a fan with two faces.
        thin = v3(1, 0, 0) if q["tail_up"] > 30 else v3(0, 0, 1)      # a cocked tail stands on edge
        v, f, al, ed = leaf(tail0 - tw * 0.1 * L, tail0 + tw * q["tail"], q["tail_w"], tuple(thin), (6, 3, 2)[lod], (5, 3, 3)[lod], 0.12, 0.42, 0.75)
        tc = el.mix(tail_c, tip_c, 0.8 * st(0.72, 0.95, al))
        out.append((v, f, tc, 0.5, 0.3, 0.2, "Tail"))
        out.append((v - thin * 0.004 * size, f[:, ::-1], tc * 0.7, 0.5, 0.3, 0.2, "Tail"))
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
    b.meta = {"pattern": q["pattern"], "pat_col": list(q["pat_col"]), "pat_scale": q["pat_scale"] / size, "bare": False, "body": "bird", "span": q["span"], "belly": H - D}
    return b


class Bones(dict):
    """A part carried by several bones, each with its share of every point."""


def feathered(name, **kw):
    BEASTS[name] = lambda: bird(name, **{"fly_neck": (-20, -10, 25), **kw})


FOWL = dict(tall=0.30, body=0.27, deep=0.135, wide=0.125, tilt=14, neck=0.10, neck_up=72, neck_r=0.040, neck_r1=0.022, head=0.044, bill=0.022, bill_r=0.008, bill_down=0.35, leg=0.15, leg_r=0.0052, foot=0.045, span=0.50, chord=0.15, hand=0.42, fingers=0.3, point=0.05, tail=0.17, tail_w=0.055, tail_up=52,
            crest=0.032, wattle=0.016, wing_long=0.8, back=(0.34, 0.125, 0.032), breast=(0.060, 0.038, 0.030), belly=(0.040, 0.030, 0.026), neck_c=(0.52, 0.250, 0.055), head_c=(0.50, 0.10, 0.045), bill_c=(0.44, 0.34, 0.17), leg_c=(0.32, 0.27, 0.13), tip_c=(0.018, 0.040, 0.036), tail_c=(0.016, 0.050, 0.044),
            beats=0.16, pattern=6, pat_col=(0.05, 0.030, 0.020), fly_neck=(-15, -10, 20), tris=2400)
feathered("scrubfowl", **FOWL)
feathered("scrubfowl_kept", **{**FOWL, **dict(tall=0.32, deep=0.165, wide=0.155, tilt=6, tail=0.12, tail_w=0.050, tail_up=40, crest=0.020, back=(0.54, 0.40, 0.24), breast=(0.62, 0.50, 0.34), belly=(0.70, 0.62, 0.48), neck_c=(0.56, 0.41, 0.24), head_c=(0.55, 0.27, 0.15), tip_c=(0.19, 0.12, 0.075), tail_c=(0.33, 0.22, 0.13), pat_col=(0.27, 0.16, 0.085))})
GOOSE = dict(tall=0.43, body=0.50, deep=0.22, wide=0.21, tilt=7, neck=0.31, neck_up=80, neck_r=0.052, neck_r1=0.030, curve=0.7, head=0.068, bill=0.062, bill_r=0.019, bill_down=0.42, leg=0.19, leg_r=0.0095, foot=0.082, web=True, span=1.62, chord=0.25, hand=0.50, point=0.45, tail=0.14, tail_w=0.09, wing_long=1.05,
             back=(0.150, 0.125, 0.105), breast=(0.30, 0.255, 0.215), belly=(0.74, 0.71, 0.66), neck_c=(0.215, 0.175, 0.145), head_c=(0.150, 0.118, 0.095), bill_c=(0.72, 0.27, 0.06), leg_c=(0.66, 0.24, 0.06), tip_c=(0.040, 0.034, 0.030), under=(0.36, 0.33, 0.30), beats=0.36, pattern=6, pat_col=(0.25, 0.22, 0.19), swim=True,
             fly_neck=(-66, -10, 74), tris=2800)
feathered("greygoose", **GOOSE)
feathered("greygoose_kept", **{**GOOSE, **dict(deep=0.26, wide=0.25, tilt=16, back=(0.76, 0.74, 0.69), breast=(0.80, 0.78, 0.73), belly=(0.82, 0.80, 0.76), neck_c=(0.80, 0.78, 0.73), head_c=(0.80, 0.78, 0.73), tip_c=(0.70, 0.68, 0.63), under=(0.78, 0.76, 0.72), pattern=0)})
feathered("stiltwader", tall=0.92, body=0.34, deep=0.165, wide=0.150, tilt=22, neck=0.52, neck_up=80, neck_r=0.032, neck_r1=0.018, curve=2.2, head=0.055, bill=0.105, bill_r=0.017, bill_down=0.62, bill_hook=0.4, leg=0.76, leg_r=0.0080, foot=0.075, web=True, span=1.50, chord=0.19, hand=0.52, point=0.40, tail=0.07, tail_w=0.05, wing_long=1.05,
          back=(0.78, 0.44, 0.42), breast=(0.80, 0.55, 0.52), belly=(0.80, 0.66, 0.62), neck_c=(0.80, 0.50, 0.47), head_c=(0.80, 0.58, 0.54), bill_c=(0.46, 0.17, 0.14), leg_c=(0.68, 0.215, 0.20), wing_c=(0.74, 0.215, 0.175), tip_c=(0.030, 0.020, 0.022), under=(0.72, 0.26, 0.22), beats=0.40, fly_neck=(-66, -12, 74), tris=2800)
feathered("cliffwing", tall=0.25, body=0.37, deep=0.135, wide=0.115, tilt=16, neck=0.085, neck_up=52, neck_r=0.044, neck_r1=0.033, head=0.066, bill=0.052, bill_r=0.0095, bill_down=0.15, bill_hook=0.5, leg=0.10, leg_r=0.0055, foot=0.045, web=True, span=1.35, chord=0.145, hand=0.55, point=0.85, tail=0.11, tail_w=0.055, wing_long=1.2,
          back=(0.36, 0.40, 0.44), breast=(0.82, 0.82, 0.80), belly=(0.84, 0.84, 0.82), neck_c=(0.84, 0.84, 0.82), head_c=(0.84, 0.84, 0.82), wing_c=(0.40, 0.44, 0.48), bill_c=(0.70, 0.46, 0.06), leg_c=(0.10, 0.095, 0.09), tip_c=(0.025, 0.025, 0.028), under=(0.80, 0.80, 0.79), tail_c=(0.84, 0.84, 0.82), beats=0.34, fly_neck=(-22, -8, 26))
feathered("seedflock", tall=0.085, body=0.095, deep=0.046, wide=0.043, tilt=24, neck=0.018, neck_up=58, neck_r=0.018, neck_r1=0.015, head=0.030, bill=0.013, bill_r=0.0060, bill_down=0.15, leg=0.034, leg_r=0.0017, foot=0.016, span=0.21, chord=0.050, hand=0.52, point=0.45, tail=0.050, tail_w=0.013, wing_long=1.0,
          back=(0.27, 0.165, 0.085), breast=(0.52, 0.29, 0.135), belly=(0.70, 0.62, 0.48), head_c=(0.44, 0.12, 0.060), bill_c=(0.62, 0.16, 0.09), leg_c=(0.42, 0.20, 0.14), tip_c=(0.045, 0.032, 0.024), beats=0.10, tris=1100, fly_neck=(-15, -5, 20), pattern=6, pat_col=(0.09, 0.055, 0.032))
feathered("longstrider", tall=1.36, body=0.86, deep=0.46, wide=0.44, tilt=4, neck=0.82, neck_up=80, neck_r=0.085, neck_r1=0.042, curve=0.8, head=0.115, bill=0.100, bill_r=0.026, bill_down=0.22, leg=0.92, leg_r=0.026, foot=0.17, span=1.0, tail=0.36, tail_w=0.12, tail_up=31, wing_long=0.92, flies=False,
          back=(0.060, 0.048, 0.042), breast=(0.155, 0.110, 0.080), belly=(0.40, 0.33, 0.26), neck_c=(0.24, 0.30, 0.36), head_c=(0.25, 0.32, 0.40), bill_c=(0.10, 0.085, 0.07), leg_c=(0.30, 0.235, 0.17), tip_c=(0.70, 0.65, 0.57), tail_c=(0.12, 0.085, 0.065), bald=1.0, tris=3800, run_t=1.35)
feathered("bonecrest", tall=0.62, body=0.54, deep=0.25, wide=0.24, tilt=34, neck=0.26, neck_up=48, neck_r=0.060, neck_r1=0.030, curve=1.6, head=0.078, bill=0.068, bill_r=0.020, bill_down=0.25, bill_hook=1.0, leg=0.24, leg_r=0.014, foot=0.095, span=2.45, chord=0.40, hand=0.46, fingers=0.55, point=0.08, tail=0.19, tail_w=0.13, crest=0.05, wing_long=1.12,
          back=(0.080, 0.056, 0.042), breast=(0.150, 0.110, 0.080), belly=(0.125, 0.092, 0.068), neck_c=(0.62, 0.50, 0.44), head_c=(0.58, 0.255, 0.175), bill_c=(0.40, 0.36, 0.29), leg_c=(0.34, 0.30, 0.25), tip_c=(0.022, 0.017, 0.015), under=(0.200, 0.155, 0.115), bald=1.0, pat_col=(0.72, 0.66, 0.57), beats=0.75, fly_neck=(-26, -8, 34), tris=3000)


# --- Fish, and the swimmers that breathe ------------------------------------------------------------------------

SWIM = dict(long=0.6, deep=0.17, wide=0.09, tail_deep=0.17, tail_long=0.13, tail_fork=0.5, dorsal=(0.10, -0.22, 0.09), dorsal2=None, anal=(-0.20, -0.32, 0.06), pect=0.09, belly_fin=0.06, nose=0.5, warm=False, barbel=0.0, beak=0.0,
            back=(0.08, 0.11, 0.12), side=(0.52, 0.55, 0.54), belly=(0.78, 0.79, 0.76), fin=(0.18, 0.19, 0.18), pattern=5, pat_col=(0.05, 0.06, 0.06), pat_scale=1.0, band=0.0, tris=1700, beat=0.55, hump=0.0)


def swimmer(name, **kw):
    q = {**SWIM, **kw}
    L, D, W = q["long"], q["deep"], q["wide"]
    b = Beast(name, D, L, q["tris"])
    S = ea.Solid((0, -0.56 * L, -D * 0.75 - 0.02 * L), (W * 0.8 + 0.03 * L, 0.56 * L + q["beak"], D * 0.75 + 0.05 * L), L * 0.0085)
    rows = [(0.50, 0.10, 0.10, -0.03), (0.44, 0.44 * q["nose"] / 0.5, 0.36 * q["nose"] / 0.5, -0.02), (0.34, 0.78, 0.68, 0), (0.18, 1.0, 0.94 + q["hump"], 0.0), (0.0, 0.98, 1.0, 0.0), (-0.16, 0.72, 0.78, 0.0), (-0.30, 0.40, 0.44, 0.01), (-0.40, 0.20, 0.26 if not q["warm"] else 0.20, 0.015), (-0.45, 0.13, 0.26 if not q["warm"] else 0.13, 0.015)]
    S.tube([(0, y * L, z * D, W * 0.5 * w, D * 0.5 * h, D * 0.5 * h) for y, w, h, z in rows], 0.01 * L, 40)
    if q["beak"]:
        S.tube([(0, 0.44 * L, -0.12 * D, W * 0.22, D * 0.13, D * 0.13), (0, 0.50 * L + q["beak"], -0.16 * D, W * 0.11, D * 0.06, D * 0.06)], 0.03 * L, 8)
    b.solid = S
    b.ease = 4
    xs = (0.40, 0.20, 0.0, -0.18, -0.34, -0.46)
    b.bone("Mid", (0, 0.0, 0), (0, 0.12 * L, 0), None, D * 0.5, D * 0.5)
    b.bone("Front", (0, 0.14 * L, 0), (0, 0.48 * L, 0), "Mid", D * 0.5, D * 0.35)
    b.bone("Back1", (0, -0.06 * L, 0), (0, -0.22 * L, 0), "Mid", D * 0.45, D * 0.3)
    b.bone("Back2", (0, -0.24 * L, 0), (0, -0.40 * L, 0), "Back1", D * 0.28, D * 0.14)
    b.bone("Fluke", (0, -0.43 * L, 0.01 * D), (0, -0.5 * L - q["tail_long"], 0), "Back2", D * 0.14, D * 0.2)
    b.pair("Pect", (W * 0.42, 0.24 * L, -0.18 * D), (W * 0.42 + q["pect"], 0.10 * L, -0.30 * D), "Front", 0.02 * L, 0.02 * L, False)
    back, side, belly, fin = (np.array(q[k]) for k in ("back", "side", "belly", "fin"))

    def paint(p, n):
        z, y = p[:, 2] / D, p[:, 1] / L
        rag = 0.05 * el.fbm(p / L * 12, 3, 3)
        rgb = el.mix(side, back, st(0.02, 0.30, z + rag))
        rgb = el.mix(rgb, belly, st(-0.10, -0.34, z + rag))
        if q["band"]:
            for y0 in (0.30, 0.06, -0.22):
                rgb = el.mix(rgb, np.array(q["pat_col"]), q["band"] * st(0.052, 0.030, np.abs(y - y0 + 0.05 * z)))
        gill = st(0.010, 0.003, np.abs(y - 0.27 - 0.05 * np.cos(z * 4))) * (np.abs(z) < 0.32) if not q["warm"] else 0
        rgb = rgb * (1 - 0.45 * gill)[:, None] if not q["warm"] else rgb
        rgb = rgb * (0.94 + 0.10 * el.fbm(p / L * 40, 2, 2))[:, None]
        return rgb, np.zeros(len(p)), st(0.34, 0.24, y) * (0.0 if q["warm"] else 1.0), np.zeros(len(p))

    b.paint = paint
    b.keep = lambda p: st(0.30, 0.42, p[:, 1] / L) * 0.6

    def bits(lod):
        out = []
        n, m = ((6, 5), (4, 3), (2, 3))[lod]

        def two(v, f, c, who, both=False):
            c = np.broadcast_to(c, (len(v), 3))
            sides = [(v, f, who)] + ([(*mirror((v, f)), who[:-1] + "R")] if both else [])
            for vv, ff, w in sides:
                out.append((vv, ff, c, 0.0, 0, 0, w))
                out.append((vv + normals(vv, ff) * -0.0015 * L, ff[:, ::-1], c * 0.8, 0.0, 0, 0, w))

        # The tail is one fan, notched behind; it stands on edge in a fish and lies flat in a breather.
        k, span = (4, 3, 2)[lod], (8, 4, 2)[lod]
        v, f, c = [], [], []
        for i in range(k + 1):
            t = i / k
            for j in range(span + 1):
                u = j / span * 2 - 1
                y = -0.42 * L - q["tail_long"] * (0.15 + t * (1 - q["tail_fork"] * (1 - abs(u)) ** 1.2) * (1.0 + 0.12 * u * u))
                w = u * (0.055 * D + (0.5 * q["tail_deep"] - 0.055 * D) * t ** (1.15 if q["warm"] else 0.85))
                v.append((w, y, 0.01 * D) if q["warm"] else (0, y, 0.01 * D + w))
                c.append(el.mix(fin, back, np.array([0.45 * t * abs(u)]))[0])
        for i in range(k):
            for j in range(span):
                a, d = i * (span + 1) + j, (i + 1) * (span + 1) + j
                f += [(a, d, d + 1), (a, d + 1, a + 1)]
        two(np.array(v), np.array(f), np.array(c), "Fluke")
        half = lambda y: float(np.interp(y, [r[0] for r in rows][::-1], [r[2] for r in rows][::-1])) * D * 0.5

        def ridge(spec, sign):
            y0, y1, h = spec
            k = (7, 4, 2)[lod]
            v, f = [], []
            for i in range(k + 1):
                t = i / k
                y = lerp(y0, y1, t)
                z0 = half(y) * 0.86
                rise = h * (math.sin(math.pi * min(t * 0.62 + 0.10, 1)) ** 0.8) * (1 - 0.5 * t) if not q["warm"] else h * max(1 - t, 0.0) ** 0.8 * min(t * 3.2, 1)
                v += [(0, y * L, sign * z0), (0, y * L - rise * (0.45 if not q["warm"] else 0.8), sign * (z0 + rise))]
            for i in range(k):
                f += [(2 * i, 2 * i + 2, 2 * i + 3), (2 * i, 2 * i + 3, 2 * i + 1)]
            two(np.array(v), np.array(f), fin, "Mid" if (y0 + y1) / 2 > -0.08 else "Back1" if (y0 + y1) / 2 > -0.24 else "Back2")
        ridge(q["dorsal"], 1)
        if q["dorsal2"]:
            ridge(q["dorsal2"], 1)
        if q["anal"]:
            ridge(q["anal"], -1)
        r = v3(W * 0.40, 0.25 * L, -0.20 * D)
        v, f, al, ed = leaf(r, r + v3(0.72, -0.62, -0.30) * q["pect"], q["pect"] * (0.21 if q["warm"] else 0.30), (0, 0.2, 1), n, m, 0.05, 0.82, 0.1)
        two(v, f, fin, "Pect_L", True)
        if q["belly_fin"] and lod < 2:
            r = v3(W * 0.20, 0.02 * L, -0.42 * D)
            v, f, al, ed = leaf(r, r + v3(0.35, -0.6, -0.72) * q["belly_fin"], q["belly_fin"] * 0.30, (1, 0, 0.3), n, m, 0.05, 0.7, 0.2)
            for vv, ff in ((v, f), mirror((v, f))):
                two(vv, ff, fin, "Mid")
        if q["barbel"] and lod < 2:
            for s in (1, -1):
                r = v3(s * W * 0.16, 0.46 * L, -0.10 * D)
                v, f, al = sweep([r, r + v3(s * 0.4, 0.35, -0.5) * q["barbel"], r + v3(s * 0.7, 0.05, -1.0) * q["barbel"]], [0.006 * L, 0.004 * L, 0.0015 * L], 4)
                out.append((v, f, back * 1.4, 0.0, 0, 0, "Front"))
        if lod < 2:
            er = 0.072 * D * min(1.0, 0.24 * L / D) if not q["warm"] else 0.045 * D
            for s in (1, -1):
                c = v3(s * W * (0.355 if not q["warm"] else 0.36), (0.385 if not q["warm"] else 0.37) * L, 0.06 * D)
                v, f = ball((0, 0, 0), 1.0, (10, 6)[lod])
                v = v * np.array([0.35, 1, 1]) * er
                if not q["warm"]:
                    out.append((v * 1.45 + c, f, (0.60, 0.52, 0.28), 1.0, 0, 0, "Front"))
                out.append((v + c + v3(s * er * (0.28 if not q["warm"] else 0), 0, 0), f, (0.008, 0.008, 0.008), 1.0, 0, 0, "Front"))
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
    b.meta = {"pattern": q["pattern"], "pat_col": list(q["pat_col"]), "pat_scale": q["pat_scale"] / L, "bare": True, "body": "fish", "belly": D * 0.5, "warm": q["warm"]}
    return b


def finned(name, **kw):
    BEASTS[name] = lambda: swimmer(name, **kw)


finned("silverrunner", long=0.72, deep=0.165, wide=0.090, tail_deep=0.19, tail_long=0.11, tail_fork=0.45, dorsal=(0.06, -0.12, 0.075), dorsal2=(-0.27, -0.33, 0.022), anal=(-0.19, -0.31, 0.055), pect=0.075, belly_fin=0.055, nose=0.52, back=(0.055, 0.095, 0.105), side=(0.56, 0.60, 0.60), belly=(0.82, 0.83, 0.80), fin=(0.17, 0.19, 0.19), pattern=1, pat_scale=0.9,
       pat_col=(0.035, 0.045, 0.045))
finned("mudcarp", long=0.55, deep=0.205, wide=0.125, tail_deep=0.18, tail_long=0.10, tail_fork=0.3, dorsal=(0.12, -0.24, 0.060), anal=(-0.22, -0.32, 0.055), pect=0.085, belly_fin=0.065, nose=0.62, barbel=0.05, hump=0.10, back=(0.115, 0.090, 0.040), side=(0.38, 0.275, 0.115), belly=(0.66, 0.56, 0.36), fin=(0.32, 0.165, 0.065), pattern=5,
       pat_col=(0.10, 0.065, 0.025), pat_scale=1.0, beat=0.75)
finned("shoalsilver", long=0.22, deep=0.047, wide=0.024, tail_deep=0.055, tail_long=0.032, tail_fork=0.8, dorsal=(0.03, -0.09, 0.020), anal=(-0.22, -0.32, 0.012), pect=0.022, belly_fin=0.014, nose=0.44, back=(0.030, 0.095, 0.135), side=(0.62, 0.67, 0.69), belly=(0.84, 0.86, 0.86), fin=(0.26, 0.29, 0.30), pattern=0, tris=420, beat=0.34)
finned("reefpainter", long=0.26, deep=0.150, wide=0.045, tail_deep=0.090, tail_long=0.055, tail_fork=0.35, dorsal=(0.18, -0.36, 0.038), anal=(-0.02, -0.36, 0.036), pect=0.042, belly_fin=0.035, nose=0.46, back=(0.82, 0.43, 0.030), side=(0.86, 0.55, 0.050), belly=(0.84, 0.72, 0.36), fin=(0.050, 0.155, 0.42), pattern=0, pat_col=(0.030, 0.075, 0.24), band=1.0, tris=700, beat=0.6)
finned("arcback", long=2.35, deep=0.50, wide=0.46, tail_deep=0.62, tail_long=0.20, dorsal=(0.05, -0.12, 0.26), anal=None, pect=0.38, belly_fin=0.0, nose=0.70, beak=0.13, warm=True, back=(0.045, 0.058, 0.074), side=(0.27, 0.31, 0.345), belly=(0.80, 0.80, 0.77), fin=(0.050, 0.062, 0.078), pattern=0, tris=2600, beat=1.15)


# --- Low walkers: lizards, river hunters, shelled browsers, frogs ---------------------------------------------

LOW = dict(long=1.0, body=0.36, deep=0.10, wide=0.17, clear=0.05, neck=0.06, head=0.15, head_w=0.09, head_d=0.06, snout=0.55, tail=0.50, tail_r=0.045, tail_deep=1.0, reach=0.13, leg_r=0.022, foot=0.055, shell=0.0, plates=0, frill=0.0, neck_up=0,
           back=(0.2, 0.2, 0.1), side=(0.3, 0.3, 0.2), belly=(0.6, 0.55, 0.4), shell_c=(0.25, 0.17, 0.08), pattern=5, pat_col=(0.05, 0.05, 0.03), pat_scale=1.0, tris=3200, walk=1.4, run=0.5, swing=30, wave=16, bask=False)


def top_of(S, x, y):
    """The height of a solid's upper skin at (x, y)."""
    i, j = (int(np.clip(round((c - lo) / S.step), 0, n - 1)) for c, lo, n in ((abs(x), S.low[0], S.n[0]), (y, S.low[1], S.n[1])))
    inside = np.nonzero(S.d[i, j] < 0)[0]
    return S.low[2] + S.step * (inside[-1] if len(inside) else 0)


def crawler(name, **kw):
    q = {**LOW, **kw}
    B0, D, W, T = q["body"], q["deep"], q["wide"], q["tail"]
    z0 = q["clear"] + D * 0.5
    b = Beast(name, q["clear"] + D, q["long"], q["tris"])
    size = B0 + q["head"] + T * 0.5
    front = B0 * 0.5
    solid = lambda: ea.Solid((0, -front - T - 0.05 * size, -0.01), (W * 0.6 + q["reach"] * 1.6 + 0.02 * size, front + q["neck"] + q["head"] + 0.06 * size, q["clear"] + D * 1.3 + q["shell"] * 1.3 + q["neck"] * abs(math.sin(math.radians(q["neck_up"]))) + q["head_d"] + 0.04 * size), size * 0.0088)
    S = solid()
    if q["shell"]:          # a dome with its underside cut off flat
        S.ball((0, -0.02 * B0, z0 + D * 0.10), (W * 0.60, B0 * 0.60, q["shell"] + D * 0.35), 0.006 * size).floor(z0 - 0.10 * D)
    S.tube([(0, front * 1.02, z0, W * 0.30, D * 0.36, D * 0.34), (0, front * 0.62, z0, W * 0.47, D * 0.48, D * 0.46), (0, 0, z0, W * 0.54, D * 0.52, D * 0.50), (0, -front * 0.62, z0, W * 0.46, D * 0.47, D * 0.44), (0, -front, z0, W * 0.27, D * 0.36, D * 0.34)], 0.02 * size, 24)
    if T > 0:
        r = q["tail_r"]
        S.tube([(0, -front * 0.8, z0, W * 0.32, D * 0.36, D * 0.34), (0, -front - T * 0.22, lerp(z0, r, 0.45), r * 1.15, r * 1.2 * q["tail_deep"], r), (0, -front - T * 0.62, r * 0.75, r * 0.52, r * 0.75 * q["tail_deep"], r * 0.6), (0, -front - T, r * 0.35, r * 0.10, r * 0.22, r * 0.12)], 0.02 * size, 28)
    nu = math.radians(q["neck_up"])
    nk0 = v3(0, front * 0.9, z0 + 0.05 * D)
    nk1 = nk0 + v3(0, math.cos(nu), math.sin(nu)) * (q["neck"] + 0.1 * front)
    hl, hw, hd = q["head"], q["head_w"], q["head_d"]
    S.tube([(*nk0, W * 0.24 if not q["shell"] else hw * 0.40, D * 0.34 if not q["shell"] else hw * 0.42, D * 0.34 if not q["shell"] else hw * 0.42), (*nk1, hw * 0.42, hd * 0.50, hd * 0.50)], 0.03 * size, 10)
    sn = q["snout"]
    S.tube([(*nk1, hw * 0.44, hd * 0.50, hd * 0.50), (0, nk1[1] + hl * 0.22, nk1[2], hw * 0.52, hd * 0.56, hd * 0.52), (0, nk1[1] + hl * (0.98 - sn), nk1[2] - 0.02 * hd, hw * 0.44, hd * 0.46, hd * 0.46), (0, nk1[1] + hl * 0.72, nk1[2] - 0.10 * hd, hw * lerp(0.36, 0.24, sn), hd * 0.27, hd * 0.34), (0, nk1[1] + hl * 0.97, nk1[2] - 0.12 * hd, hw * lerp(0.26, 0.22, sn), hd * 0.22, hd * 0.26)], 0.012 * size, 26)
    ey = v3(hw * 0.36, nk1[1] + hl * (0.92 - sn), nk1[2] + hd * 0.44)
    er = 0.085 * hw + 0.02 * hd
    S.ball(ey, (er * 1.4, er * 1.7, er * 1.3), 0.008 * size)
    if q["shell"]:
        S.tube([(0, -0.60 * B0, z0 - 0.02 * D, W * 0.36, 0.018 * size, 0.02 * size), (0, -0.3 * B0, z0 - 0.02 * D, W * 0.62, 0.02 * size, 0.022 * size), (0, 0.25 * B0, z0 - 0.02 * D, W * 0.62, 0.02 * size, 0.022 * size), (0, 0.56 * B0, z0 - 0.02 * D, W * 0.36, 0.018 * size, 0.02 * size)], 0.012 * size, 16)
    legs = {}
    lr = q["leg_r"]
    for tag, y, back_way in (("Fore", front * 0.66, 0.10), ("Hind", -front * 0.70, -0.12)):
        hip = v3(W * 0.36, y, z0 - 0.05 * D)
        elbow = v3(W * 0.40 + q["reach"] * 0.72, y - q["reach"] * back_way * 1.6, max(z0 + (0.02 if not q["shell"] else -0.25) * D, lr))
        foot = v3(W * 0.40 + q["reach"] * 0.90, y + q["reach"] * (0.30 if tag == "Fore" else 0.05), lr * 0.55)
        toe = foot + v3(0.35, 0.94, 0) * q["foot"]
        k = 1.0 if tag == "Fore" else 1.2
        S.tube([(*hip, lr * 1.5 * k, lr * 1.5 * k, lr * 1.5 * k), (*lerp(hip, elbow, 0.6), lr * 1.25 * k, lr * 1.2 * k, lr * 1.2 * k), (*elbow, lr * k, lr * k, lr * k), (*lerp(elbow, foot, 0.6), lr * 0.80 * k, lr * 0.80 * k, lr * 0.80 * k), (*foot, lr * 0.78 * k, lr * 0.7 * k, lr * 0.7)], 0.012 * size, 24)
        S.ball(foot + (toe - foot) * 0.45, (q["foot"] * 0.36, q["foot"] * 0.60, lr * 0.55), 0.008 * size, (0, 0, -20))
        for ang in (-28, 0, 28):
            d = rot('z', ang - 20) @ v3(0, 1, 0)
            S.tube([(*(foot + d * q["foot"] * 0.4), lr * 0.34, lr * 0.34, lr * 0.4), (*(foot + d * q["foot"] * 1.1 - v3(0, 0, lr * 0.3)), lr * 0.17, lr * 0.17, lr * 0.2)], 0.004 * size, 5)
        legs[tag] = (hip, elbow, foot, toe)
    S.floor(0.0)
    b.solid = S
    b.ease = 4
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

    def paint(p, n):
        z = (p[:, 2] - z0) / D
        rag = 0.10 * el.fbm(p / size * 14, 5, 3)
        rgb = el.mix(side, back, st(0.02, 0.36, z + rag))
        rgb = el.mix(rgb, belly, st(-0.30, -0.55, n[:, 2] + rag) * (p[:, 2] < z0 + 0.1 * D))
        pat = st(0.0, 0.25, z + 0.4)
        kind = np.zeros(len(p))
        if q["shell"]:
            e = ((p[:, 0] / (W * 0.60)) ** 2 + ((p[:, 1] + 0.02 * B0) / (B0 * 0.60)) ** 2 + (np.maximum(p[:, 2] - z0 - 0.1 * D, 0) / (q["shell"] + 0.35 * D)) ** 2)
            on_shell = st(0.72, 0.82, e) * (p[:, 2] > z0 - 0.06 * size) * (np.abs(p[:, 1]) < 0.62 * B0) * (np.abs(p[:, 0]) < W * 0.64)
            # Plates: cells round a few seeds, dark at their edges and pale in the middle.
            seeds = np.array([(0, y) for y in (-0.42, -0.14, 0.14, 0.42)] + [(x, y) for x in (0.40, -0.40) for y in (-0.36, -0.10, 0.16, 0.40)] + [(x * 0.62, y) for x in (1, -1) for y in np.linspace(-0.46, 0.46, 7)])
            uv = np.stack([p[:, 0] / W, p[:, 1] / B0], 1)
            d = np.sort(np.linalg.norm(uv[:, None] - seeds[None], axis=2), axis=1)
            rim = st(0.050, 0.010, d[:, 1] - d[:, 0])
            sc = np.array(q["shell_c"])
            c = el.mix(sc, sc * 1.9 + 0.05, st(0.17, 0.03, d[:, 0]) * 0.8)
            c = el.mix(c, sc * 0.22, rim)
            rgb = el.mix(rgb, c, on_shell)
            pat = pat * (1 - on_shell)
            kind = np.where(on_shell > 0.5, 1.0, 0.0)
        rgb = rgb * (0.88 + 0.20 * el.fbm(p / size * 30, 8, 3))[:, None]
        return rgb, kind, pat, np.zeros(len(p))

    b.paint = paint
    b.keep = lambda p: 0.8 * st(nk1[1] - 0.1 * hl, nk1[1] + 0.2 * hl, p[:, 1])
    if q["shell"]:          # the shell does not bend
        b.stiff = lambda p: st(1.12, 1.04, np.sqrt((p[:, 0] / (W * 0.60)) ** 2 + ((p[:, 1] + 0.02 * B0) / (B0 * 0.60)) ** 2)) * (p[:, 2] > z0 - 0.45 * D)

    def bits(lod):
        out = []
        if lod < 2:
            for s in (1, -1):
                v, f = ball(ey * v3(s, 1, 1) + v3(s * er * 0.55, 0, er * 0.25), er, (10, 6)[lod])
                out.append((v, f, (0.42, 0.33, 0.06) if q["plates"] or q["bask"] else (0.02, 0.016, 0.010), 1.0, 0, 0, "Head"))
                if q["plates"] or q["bask"]:
                    v, f = ball(ey * v3(s, 1, 1) + v3(s * er * 0.95, 0, er * 0.35), er * 0.66, (8, 5)[lod])
                    v[:, 1] = (v[:, 1] - ey[1]) * 0.45 + ey[1]
                    out.append((v, f, (0.006, 0.006, 0.004), 1.0, 0, 0, "Head"))
        if q["plates"]:             # rows of keeled plates down the back and tail
            n = (q["plates"], q["plates"] // 2, q["plates"] // 4)[lod]
            for i in range(n):
                t = i / (n - 1)
                y = lerp(front * 0.85, -front - T * 0.86, t)
                on_tail = max((-front - y) / T, 0)
                h = 0.015 * size * (1 + 0.9 * (0.1 < on_tail < 0.75))
                for x in ((0.16, -0.16) if on_tail < 0.45 else (0.0,)):
                    c = v3(x * W * (1 - on_tail), y, top_of(S, x * W * (1 - on_tail), y))
                    ln = (front * 2 + T) / n * 0.72
                    v = np.array([c + v3(-0.010 * size, ln * 0.5, -0.005), c + v3(0.010 * size, ln * 0.5, -0.005), c + v3(0.014 * size, -ln * 0.5, -0.005), c + v3(-0.014 * size, -ln * 0.5, -0.005), c + v3(0, -ln * 0.42, h)])
                    f = np.array([(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)])
                    who = "Chest" if y > front * 0.2 else "Hips" if y > -front else "Tail1" if on_tail < 0.33 else "Tail2" if on_tail < 0.66 else "Tail3"
                    out.append((v, f, back * 0.75, 1.0, 0, 0, who))
            if lod < 2:             # teeth outside the lip
                for s in (1, -1):
                    for i in range(9 if lod == 0 else 4):
                        t = i / 8 if lod == 0 else i / 3
                        y = nk1[1] + hl * lerp(1 - sn * 0.9, 0.94, t)
                        x = s * hw * float(np.interp(lerp(1 - sn * 0.9, 0.94, t), [0.45, 0.72, 0.97], [0.42, 0.275, 0.21]))
                        c = v3(x, y, nk1[2] - 0.20 * hd)
                        a = 0.055 * hd + 0.012 * hl
                        v = np.array([c + v3(-a * 0.4, a * 0.4, a), c + v3(a * 0.4, a * 0.4, a), c + v3(0, -a * 0.5, a), c + v3(s * a * 0.3, 0, -a * 0.9)])
                        out.append((v, np.array([(0, 3, 1), (1, 3, 2), (2, 3, 0)]), (0.66, 0.60, 0.46), 1.0, 0, 0, "Head"))
        if q["frill"]:
            n = (22, 11, 5)[lod]
            for i in range(n):
                t = i / (n - 1)
                y = lerp(front * 1.05, -front - T * 0.30, t)
                h = q["frill"] * (0.45 + 0.55 * math.sin(math.pi * min(t * 1.5 + 0.12, 1)))
                zt = top_of(S, 0, y) - 0.004 * size
                w = (front * 2 + T * 0.3) / n * 0.8
                v = np.array([(-0.004 * size, y + w * 0.5, zt), (0.004 * size, y + w * 0.5, zt), (0.004 * size, y - w * 0.6, zt), (-0.004 * size, y - w * 0.6, zt), (0, y - w * 0.8, zt + h)])
                out.append((v, np.array([(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)]), np.array(q["pat_col"]), 1.0, 0, 0, "Chest" if y > front * 0.2 else "Hips" if y > -front else "Tail1"))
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
    b.meta = {"pattern": q["pattern"], "pat_col": list(q["pat_col"]), "pat_scale": q["pat_scale"] / size, "bare": True, "body": "low", "belly": q["clear"], "deep": D}
    return b


def crawling(name, **kw):
    BEASTS[name] = lambda: crawler(name, **kw)


crawling("logjaw", long=4.1, body=1.30, deep=0.40, wide=0.66, clear=0.13, neck=0.16, head=0.80, head_w=0.46, head_d=0.30, snout=0.62, tail=1.75, tail_r=0.155, tail_deep=1.5, reach=0.36, leg_r=0.070, foot=0.17, plates=30, back=(0.062, 0.060, 0.040), side=(0.135, 0.125, 0.075), belly=(0.52, 0.47, 0.33), pattern=5, pat_col=(0.030, 0.030, 0.020), pat_scale=2.6, tris=3600, walk=1.9,
         run=0.95, swing=26)
crawling("sunbasker", long=0.82, body=0.24, deep=0.075, wide=0.110, clear=0.045, neck=0.035, head=0.085, head_w=0.066, head_d=0.050, snout=0.42, tail=0.46, tail_r=0.024, reach=0.085, leg_r=0.014, foot=0.046, frill=0.026, back=(0.33, 0.145, 0.050), side=(0.42, 0.24, 0.095), belly=(0.66, 0.58, 0.40), pattern=4, pat_col=(0.055, 0.185, 0.175), pat_scale=1.6, tris=2600, walk=0.7, run=0.28,
         swing=36, wave=22, bask=True)
crawling("domeback", long=0.95, body=0.68, deep=0.15, wide=0.50, clear=0.155, neck=0.19, neck_up=30, head=0.135, head_w=0.095, head_d=0.085, snout=0.40, tail=0.12, tail_r=0.030, reach=0.150, leg_r=0.058, foot=0.080, shell=0.255, back=(0.155, 0.130, 0.090), side=(0.205, 0.170, 0.115), belly=(0.34, 0.28, 0.185), shell_c=(0.185, 0.120, 0.048), pattern=5, pat_col=(0.07, 0.055, 0.035), pat_scale=1.8, tris=3200,
         walk=2.6, run=1.7, swing=24, wave=2)


def bellfrog():
    b = Beast("bellfrog", 0.075, 0.11, 1500)
    size = 0.12
    S = ea.Solid((0, -0.085, -0.004), (0.085, 0.085, 0.11), 0.0011)
    S.tube([(0, -0.050, 0.022, 0.016, 0.012, 0.012), (0, -0.025, 0.031, 0.030, 0.019, 0.022), (0, 0.010, 0.042, 0.034, 0.021, 0.028), (0, 0.040, 0.052, 0.029, 0.015, 0.018), (0, 0.062, 0.052, 0.014, 0.008, 0.009)], 0.006, 26)
    S.ball((0.019, 0.036, 0.066), (0.0095, 0.0105, 0.0095), 0.005)
    hip, knee, ankle, toe = v3(0.022, -0.040, 0.026), v3(0.046, -0.002, 0.030), v3(0.043, -0.047, 0.008), v3(0.058, 0.012, 0.004)
    S.tube([(*hip, 0.014, 0.014, 0.014), (*lerp(hip, knee, 0.5), 0.013, 0.015, 0.015), (*knee, 0.008, 0.009, 0.009)], 0.006, 12)
    S.tube([(*knee, 0.008, 0.009, 0.009), (*lerp(knee, ankle, 0.5), 0.0075, 0.009, 0.009), (*ankle, 0.0045, 0.0045, 0.0045)], 0.004, 12)
    S.tube([(*ankle, 0.0045, 0.0045, 0.0045), (*toe, 0.0042, 0.003, 0.003)], 0.003, 8)
    for a in (-26, 0, 26):
        d = rot('z', a - 20) @ v3(0, 1, 0)
        S.tube([(*toe, 0.0032, 0.0025, 0.0025), (*(toe + d * 0.022), 0.0020, 0.0016, 0.0016)], 0.002, 6)
        e = v3(0.036, 0.040, 0.004)
        S.tube([(*e, 0.0030, 0.0025, 0.0025), (*(e + d * 0.013), 0.0018, 0.0015, 0.0015)], 0.002, 6)
    S.tube([(0.024, 0.026, 0.040, 0.008, 0.008, 0.008), (0.040, 0.020, 0.022, 0.006, 0.006, 0.006), (0.036, 0.040, 0.004, 0.0042, 0.0035, 0.0035)], 0.004, 14)
    S.floor(0.0)
    b.solid = S
    b.ease = 3
    b.bone("Body", (0, -0.02, 0.032), (0, 0.02, 0.045), None, 0.022, 0.025)
    b.bone("Head", (0, 0.030, 0.050), (0, 0.060, 0.052), "Body", 0.018, 0.012)
    b.bone("Sac", (0, 0.046, 0.036), (0, 0.050, 0.034), "Head", 0.003, 0.003)
    b.pair("Thigh", hip, knee, "Body", 0.014, 0.009, False)
    b.pair("Shin", knee, ankle, "Thigh", 0.008, 0.004)
    b.pair("Foot", ankle, toe + v3(0, 0.02, 0), "Shin", 0.004, 0.006)
    b.pair("Arm", (0.024, 0.026, 0.040), (0.038, 0.034, 0.006), "Body", 0.008, 0.006, False)

    def paint(p, n):
        rag = 0.12 * el.fbm(p / size * 14, 5, 3)
        rgb = el.mix(np.array([0.10, 0.27, 0.035]), np.array([0.66, 0.62, 0.38]), st(0.10, -0.45, n[:, 2] + rag) * st(0.05, 0.03, p[:, 2]))
        rgb = el.mix(rgb, np.array([0.42, 0.33, 0.055]), st(0.0045, 0.0018, np.abs(np.abs(p[:, 0]) - 0.019)) * (n[:, 2] > 0.35) * (p[:, 1] < 0.045) * 0.8)
        return rgb * (0.88 + 0.2 * el.fbm(p / size * 30, 3, 3))[:, None], np.zeros(len(p)), (n[:, 2] > 0.1).astype(float), np.zeros(len(p))

    b.paint = paint

    def bits(lod):
        out = []
        for s in (1, -1):
            if lod < 2:
                v, f = ball(v3(s * 0.0245, 0.040, 0.068), 0.0066, (10, 6)[lod])
                out.append((v, f, (0.50, 0.33, 0.05), 1.0, 0, 0, "Head"))
                v, f = ball(v3(s * 0.0290, 0.0415, 0.0685), 0.0036, (8, 5)[lod])
                out.append((v, f, (0.006, 0.006, 0.004), 1.0, 0, 0, "Head"))
        if lod < 2:
            v, f = ball((0, 0.048, 0.034), 0.015, (12, 8)[lod])
            out.append((v, f, (0.72, 0.68, 0.40), 0.0, 0, 0, "Sac"))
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
            ps.turn("Thigh" + tag, -40 * kick, 0, -s * 95 * kick)
            ps.turn("Shin" + tag, 20 * kick, 0, s * 150 * kick)
            ps.turn("Foot" + tag, -30 * kick, 0, -s * 130 * kick)
            ps.turn("Arm" + tag, 40 * kick - 30 * st(0.6, 0.8, np.array([t]))[0] * st(0.95, 0.85, np.array([t]))[0])
        return ps.solve()

    b.clips = {"idle": dict(seconds=4.0, pose=lambda t: sit(t)), "feed": dict(seconds=2.2, pose=lambda t: sit(t, 1.0)), "walk": dict(seconds=0.95, pose=hop, stride=0.30), "run": dict(seconds=0.62, pose=hop, stride=0.42), "rest": dict(seconds=5.0, pose=lambda t: sit(t))}
    b.meta = {"pattern": 1, "pat_col": [0.025, 0.055, 0.012], "pat_scale": 5.0, "bare": True, "body": "low", "belly": 0.01, "deep": 0.05}
    return b


def shorecrab():
    b = Beast("shorecrab", 0.075, 0.16, 1100)
    S = ea.Solid((0, -0.075, 0.0), (0.12, 0.085, 0.10), 0.0013)
    S.ball((0, 0, 0.047), (0.070, 0.047, 0.020), 0.004)
    S.ball((0, -0.004, 0.056), (0.054, 0.038, 0.017), 0.010)
    S.ball((0.052, 0.018, 0.050), (0.022, 0.012, 0.009), 0.008, (0, 0, -25))
    b.solid = S
    b.ease = 3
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
    shell, edge = np.array([0.36, 0.105, 0.040]), np.array([0.62, 0.36, 0.17])

    def paint(p, n):
        rag = 0.2 * el.fbm(p / 0.15 * 16, 5, 3)
        rgb = el.mix(shell, edge, st(0.30, -0.35, n[:, 2] + rag))
        return rgb * (0.80 + 0.34 * el.fbm(p / 0.15 * 24, 3, 3))[:, None], np.ones(len(p)), np.zeros(len(p)), np.zeros(len(p))
    b.paint = paint

    def bits(lod):
        out = []
        sides = (6, 4, 3)[lod]

        def both(v, f, c, who):
            out.append((v, f, c, 1.0, 0, 0, who + "_L"))
            out.append((*mirror((v, f)), c, 1.0, 0, 0, who + "_R"))
        for i, (r0, kn, ft) in enumerate(legs):
            v, f, al = sweep([r0 - (kn - r0) * 0.2, lerp(r0, kn, 0.5) + v3(0, 0, 0.003), kn], [0.0052, 0.0068, 0.0046], sides, 0.7)
            both(v, f, shell[None] * (0.8 + 0.5 * al)[:, None], "LegA%d" % i)
            v, f, al = sweep([kn, lerp(kn, ft, 0.45) + (kn - r0) * 0.06, ft], [0.0050, 0.0040, 0.0010], sides, 0.7)
            both(v, f, el.mix(shell * 1.1, np.array([0.08, 0.04, 0.03]), st(0.6, 1.0, al)), "LegB%d" % i)
        v, f, al = sweep([c0 - v3(0.012, 0.006, 0), lerp(c0, c1, 0.5), c1], [0.0075, 0.0095, 0.0080], sides)
        both(v, f, shell, "ArmA")
        m = lerp(c1, c2, 0.38)
        v, f, al = sweep(curve([c1, m + v3(0.008, 0, 0.003), lerp(c1, c2, 0.72) + v3(0.006, 0.006, 0.002), c2 + v3(0, 0.004, 0)], (8, 5, 3)[lod]), [(0.009, 0.015, 0.0155, 0.012, 0.0085, 0.006, 0.0035, 0.001)[int(i * 7 / ((8, 5, 3)[lod] - 1))] for i in range((8, 5, 3)[lod])], sides + 1, 0.75)
        both(v, f, el.mix(shell * 1.15, np.array([0.70, 0.58, 0.44]), st(0.55, 0.9, al)), "Claw")
        if lod < 2:
            v, f, al = sweep(curve([m + v3(-0.010, 0.0, 0), lerp(c1, c2, 0.72) + v3(-0.013, -0.004, 0), c2 + v3(-0.006, -0.008, 0)], 5), [0.007, 0.0060, 0.0045, 0.003, 0.001], sides)
            both(v, f, np.array([0.62, 0.48, 0.34]), "Claw")
            for s in (1, -1):
                p = v3(s * 0.016, 0.044, 0.052)
                v, f, al = sweep([p, p + v3(s * 0.003, 0.006, 0.012)], [0.0022, 0.0018], 5)
                out.append((v, f, shell, 1.0, 0, 0, "Body"))
                v, f = ball(p + v3(s * 0.003, 0.006, 0.014), 0.0036, 7)
                out.append((v, f, (0.008, 0.008, 0.008), 1.0, 0, 0, "Body"))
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
    b.meta = {"pattern": 0, "pat_col": [0, 0, 0], "pat_scale": 1.0, "bare": True, "body": "low", "belly": 0.02, "deep": 0.05, "sideways": True}
    return b


BEASTS["bellfrog"] = bellfrog
BEASTS["shorecrab"] = shorecrab


def main():
    names = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(BEASTS)
    for name in names:
        for o in list(bpy.data.objects):
            bpy.data.objects.remove(o)
        build(BEASTS[name]())


if __name__ == "__main__":
    main()
