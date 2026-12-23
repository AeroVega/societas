# Builds the close views of the age of life (scripts/life/life_stage.gd):
#
#   blender --background --factory-startup --python game/assets/art/src/early_life.py [-- microbes pioneers ...]
#
# Writes game/assets/art/life/<family>.blend and .glb for each family below, all or those named.
# Metres, Z up here (exported Y up), each object standing on z = 0 at its origin unless it hangs from
# a joint (then its origin is the joint). "Col" holds the square root of the linear colour, the open
# sky each point sees multiplied in, and in its alpha what the family's shader needs:
#   rocks and mounds (life_rock.gdshader): how much living film lies there,
#   plants (life_plant.gdshader): how far a point sways and how late it grows,
#   animals and people (life_body.gdshader): 0 skin, 0.5 hair or hide, 1 horn, stone or shell.
import math
import os
import random
import sys
import zlib

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "life"))


# --- Noise ------------------------------------------------------------------------------------

def hash3(ix, iy, iz, seed):
    h = (ix * 374761393 + iy * 668265263 + iz * 2147483647 + seed * 1274126177) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    h = ((h ^ (h >> 16)) * 2246822519) & 0xFFFFFFFF
    return h ^ (h >> 13)


def noise(p, seed):
    """Gradient noise, about -1 to 1."""
    i = np.floor(p).astype(np.int64)
    f = p - i
    w = f * f * f * (f * (f * 6 - 15) + 10)
    out = np.zeros(len(p))
    for c in range(8):
        o = np.array([c & 1, (c >> 1) & 1, (c >> 2) & 1])
        h = hash3(i[:, 0] + o[0], i[:, 1] + o[1], i[:, 2] + o[2], seed)
        a = (h & 0xFFFF) / 65536.0 * 2 * np.pi
        z = ((h >> 16) & 0xFFFF) / 65536.0 * 2 - 1
        s = np.sqrt(np.maximum(0, 1 - z * z))
        d = f - o
        g = np.cos(a) * s * d[:, 0] + np.sin(a) * s * d[:, 1] + z * d[:, 2]
        out += g * np.prod(np.where(o == 1, w, 1 - w), axis=1)
    return out * 1.5


def fbm(p, seed, octaves=4, gain=0.5):
    out, amp = np.zeros(len(p)), 1.0
    for k in range(octaves):
        out += amp * noise(p * 2.0 ** k + 17.3 * k, seed + k)
        amp *= gain
    return out


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    a, b = np.asarray(a, float), np.asarray(b, float)
    t = np.asarray(t, float)
    if t.ndim == 1:
        t = t[:, None]
    return a * (1 - t) + b * t


# --- Meshes -----------------------------------------------------------------------------------

def points(ob):
    n = len(ob.data.vertices)
    co = np.empty(n * 3)
    ob.data.vertices.foreach_get("co", co)
    no = np.empty(n * 3)
    ob.data.vertex_normals.foreach_get("vector", no)
    return co.reshape(-1, 3), no.reshape(-1, 3)


def put(ob, p):
    ob.data.vertices.foreach_set("co", np.asarray(p, np.float32).ravel())
    ob.data.update()


def unit(rng, n):
    v = rng.normal(size=(n, 3))
    return v / np.linalg.norm(v, axis=1, keepdims=True)


def open_sky(ob, reach, rays=40, ground=False):
    """The share of the hemisphere over each point that sees out, weighted by the cosine."""
    p, n = points(ob)
    me = ob.data
    tree = BVHTree.FromPolygons([tuple(v) for v in p], [tuple(f.vertices) for f in me.polygons])
    dirs = unit(np.random.default_rng(5), rays)
    vd = [Vector(x) for x in dirs]
    dots = n @ dirs.T
    out = np.empty(len(p))
    for i in range(len(p)):
        o = Vector(p[i] + n[i] * reach * 0.02)
        hit = total = 0.0
        for j in range(rays):
            w = dots[i, j]
            if w <= 0.02:
                continue
            total += w
            if ground and dirs[j, 2] < 0 and p[i, 2] + dirs[j, 2] * reach < 0:
                continue
            if tree.ray_cast(o, vd[j], reach)[0] is None:
                hit += w
        out[i] = hit / max(total, 1e-6)
    return out


def paint(ob, rgb, alpha, sky=None):
    rgb = np.broadcast_to(np.asarray(rgb, float), (len(ob.data.vertices), 3))
    if sky is not None:
        rgb = rgb * sky[:, None]
    a = np.broadcast_to(np.asarray(alpha, float), (len(rgb),))
    for at in list(ob.data.color_attributes):
        ob.data.color_attributes.remove(at)
    col = ob.data.color_attributes.new("Col", 'FLOAT_COLOR', 'POINT')
    rgba = np.concatenate([np.sqrt(np.clip(rgb, 0, 1)), np.clip(a, 0, 1)[:, None]], axis=1)
    col.data.foreach_set("color", rgba.astype(np.float32).ravel())


def smooth(ob):
    for f in ob.data.polygons:
        f.use_smooth = True


class Sculpt:
    """A smooth body: balls and limbs set side by side, then welded into one skin."""

    def __init__(self):
        self.bm = bmesh.new()

    def ball(self, c, r, stretch=(1, 1, 1), turn=None):
        m = Matrix.Translation(c)
        if turn is not None:
            m = m @ Matrix.Rotation(turn[0], 4, turn[1])
        m = m @ Matrix.Diagonal((r * stretch[0], r * stretch[1], r * stretch[2], 1))
        bmesh.ops.create_icosphere(self.bm, subdivisions=3, radius=1.0, matrix=m)
        return self

    def limb(self, pts):
        """Through (x, y, z, radius) points."""
        for i, a in enumerate(pts):
            self.ball(a[:3], a[3])
            if i:
                b = pts[i - 1]
                p0, p1 = Vector(b[:3]), Vector(a[:3])
                n = max(2, int((p1 - p0).length / max(min(a[3], b[3]) * 0.55, 1e-4)))
                for k in range(1, n):
                    t = k / n
                    self.ball(p0.lerp(p1, t), b[3] * (1 - t) + a[3] * t)
        return self

    def skin(self, name, voxel, rounds=4, tris=None):
        me = bpy.data.meshes.new(name)
        self.bm.to_mesh(me)
        self.bm.free()
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        r = ob.modifiers.new("Skin", 'REMESH')
        r.mode = 'VOXEL'
        r.voxel_size = voxel
        s = ob.modifiers.new("Soft", 'SMOOTH')
        s.factor = 0.6
        s.iterations = rounds
        return apply(ob, tris)


def apply(ob, tris=None):
    if tris:
        dg = bpy.context.evaluated_depsgraph_get()
        n = sum(len(f.vertices) - 2 for f in ob.evaluated_get(dg).data.polygons)
        if n > tris:
            d = ob.modifiers.new("Fewer", 'DECIMATE')
            d.ratio = tris / n
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    ob.modifiers.clear()
    old = ob.data
    ob.data = me
    me.name = ob.name
    bpy.data.meshes.remove(old)
    smooth(ob)
    return ob


class Leaves:
    """Loose blades, stalks and lobes, coloured point by point."""

    def __init__(self):
        self.v, self.f, self.c, self.a = [], [], [], []

    def add(self, verts, faces, rgb, alpha):
        base = len(self.v)
        self.v += [tuple(x) for x in verts]
        self.f += [tuple(base + i for i in f) for f in faces]
        for k in range(len(verts)):
            self.c.append(tuple(rgb(k)) if callable(rgb) else tuple(rgb))
            self.a.append(alpha(k) if callable(alpha) else alpha)

    def stalk(self, path, radii, rgb, alpha, sides=5):
        """A tube through the path; rgb and alpha take 0..1 along it."""
        n = len(path)
        verts, faces = [], []
        for i, p in enumerate(path):
            p = Vector(p)
            d = (Vector(path[min(i + 1, n - 1)]) - Vector(path[max(i - 1, 0)])).normalized()
            s = d.cross(Vector((0.31, 0.17, 0.93))).normalized()
            t = d.cross(s)
            for k in range(sides):
                a = k / sides * math.tau
                verts.append(p + (s * math.cos(a) + t * math.sin(a)) * radii[i])
        for i in range(n - 1):
            for k in range(sides):
                j = (k + 1) % sides
                faces.append((i * sides + k, i * sides + j, (i + 1) * sides + j, (i + 1) * sides + k))
        faces.append(tuple(range((n - 1) * sides, n * sides)))
        self.add(verts, faces, lambda k: rgb((k // sides) / max(n - 1, 1)), lambda k: alpha((k // sides) / max(n - 1, 1)))

    def blade(self, root, out, up, length, width, droop, rgb, alpha, segs=5, fold=0.25):
        """A leaf that rises along `up`, leans `out` and droops, folded along its middle."""
        root, out, up = Vector(root), Vector(out).normalized(), Vector(up).normalized()
        side = out.cross(up).normalized()
        verts, faces = [], []
        for i in range(segs + 1):
            t = i / segs
            p = root + up * (length * (t - droop * t * t * 0.55)) + out * (length * droop * t * t)
            w = width * (1 - t) ** 0.7 * (0.55 + 0.9 * min(t * 3, 1)) if i < segs else 0.0
            keel = p - (out * 0.6 + up * 0.2).normalized() * w * fold
            verts += [p - side * w, keel, p + side * w]
        for i in range(segs):
            a = i * 3
            faces += [(a, a + 1, a + 4, a + 3), (a + 1, a + 2, a + 5, a + 4)]
        self.add(verts, faces, lambda k: rgb((k // 3) / segs, k % 3), lambda k: alpha((k // 3) / segs))

    def bead(self, c, r, rgb, alpha, stretch=1.0, axis=(0, 0, 1), level=1):
        bm = bmesh.new()
        q = Vector(axis).normalized().to_track_quat('Z', 'Y').to_matrix().to_4x4()
        bmesh.ops.create_icosphere(bm, subdivisions=level, radius=1.0,
                                   matrix=Matrix.Translation(c) @ q @ Matrix.Diagonal((r, r, r * stretch, 1)))
        bm.verts.index_update()
        self.add([v.co.copy() for v in bm.verts], [[v.index for v in f.verts] for f in bm.faces], rgb, alpha)
        bm.free()

    def make(self, name, sky_reach=0.0):
        me = bpy.data.meshes.new(name)
        me.from_pydata(self.v, [], self.f)
        me.update()
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        smooth(ob)
        sky = None
        if sky_reach > 0.0:
            sky = 0.35 + 0.65 * open_sky(ob, sky_reach, 24)
        paint(ob, np.array(self.c), np.array(self.a), sky)
        return ob


def rng_of(name):
    return random.Random(zlib.crc32(name.encode()))


# --- The first sea: mounds built by microbes, and the vents of the deep ------------------------------

BUFF, UMBER = (0.50, 0.41, 0.29), (0.20, 0.145, 0.095)


def mound(name, heads, voxel, tris):
    """A stromatolite: heads grown up toward the light in thin layers, a living film on their crowns."""
    seed = zlib.crc32(name.encode()) % 9973
    s = Sculpt()
    for (x, y, r, h) in heads:
        s.limb([(x * 0.86, y * 0.86, -0.05, r * 0.74), (x * 0.92, y * 0.92, h * 0.45, r * 0.84), (x, y, h - r * 0.62, r)])
        s.ball((x, y, h - r * 0.55), r * 1.04, (1, 1, 0.66))
    ob = s.skin(name, voxel, 3)
    p, n = points(ob)
    big = max(h for (_, _, _, h) in heads)
    # Built layer on layer: each sheet stands out a little over the one below, bent as the head is domed.
    sheet = p[:, 2] * 1.0 + 0.10 * big * fbm(p * 3.0 / big, seed, 3)
    level = sheet / (big * 0.052)
    ridge = 1 - np.abs((level % 1.0) * 2 - 1)
    crown = step(0.35, 0.85, n[:, 2])
    grow = fbm(p * 5.0 / big, seed + 9, 4)
    lump = np.maximum(fbm(p * 13.0 / big, seed + 31, 3), 0)
    out = big * (0.020 * (ridge ** 0.6 - 0.5) * (1 - crown) + 0.030 * grow + 0.026 * lump * (0.4 + 0.6 * crown))
    put(ob, p + n * out[:, None])
    apply_fewer(ob, tris)
    p, n = points(ob)
    sky = open_sky(ob, big * 0.7, 40, True)
    level = (p[:, 2] + 0.10 * big * fbm(p * 3.0 / big, seed, 3)) / (big * 0.052)
    ridge = 1 - np.abs((level % 1.0) * 2 - 1)
    stain = step(-0.4, 0.6, fbm(p * 7.0 / big, seed + 5, 4))
    rgb = mix(mix(UMBER, BUFF, 0.25 + 0.75 * ridge), (0.34, 0.24, 0.15), 0.5 * stain)
    film = step(0.10, 0.75, n[:, 2] + 0.45 * fbm(p * 9.0 / big, seed + 77, 4)) * step(0.10, 0.55, p[:, 2] / big)
    paint(ob, rgb, film, 0.22 + 0.78 * sky)
    return ob


def apply_fewer(ob, tris):
    n = sum(len(f.vertices) - 2 for f in ob.data.polygons)
    if n > tris:
        d = ob.modifiers.new("Fewer", 'DECIMATE')
        d.ratio = tris / n
        dg = bpy.context.evaluated_depsgraph_get()
        me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
        ob.modifiers.clear()
        ob.data = me
        me.name = ob.name
        smooth(ob)


def chimney(name, spires, tris):
    """A vent: metal salts frozen out of the hot water into spires with shelves, streaked by what lives on them."""
    seed = zlib.crc32(name.encode()) % 9973
    rng = rng_of(name)
    s = Sculpt()
    top = max(h for (_, _, _, h) in spires)
    for (x, y, r, h) in spires:
        pts = []
        for i in range(9):
            t = i / 8
            wob = 0.16 * r * (1 + 2 * t)
            pts.append((x + rng.uniform(-wob, wob), y + rng.uniform(-wob, wob), -0.1 + (h + 0.1) * t,
                        r * (1.25 - 0.85 * t ** 0.8) * rng.uniform(0.86, 1.14)))
        s.limb(pts)
        for _ in range(int(3 + h * 2)):
            k = rng.randrange(2, 8)
            a = rng.uniform(0, math.tau)
            q = pts[k]
            s.ball((q[0] + math.cos(a) * q[3] * 0.75, q[1] + math.sin(a) * q[3] * 0.75, q[2]), q[3] * rng.uniform(0.5, 0.85),
                   (1.0, 1.0, 0.30))
    s.ball((0, 0, -0.06), 0.62, (1.5, 1.35, 0.34))
    ob = s.skin(name, 0.030, 2)
    p, n = points(ob)
    out = 0.050 * fbm(p * 3.4, seed, 4, 0.6) + 0.016 * noise(p * 21.0 * np.array([1, 1, 0.35]), seed + 8)
    put(ob, p + n * out[:, None])
    apply_fewer(ob, tris)
    p, n = points(ob)
    sky = open_sky(ob, 0.8, 40)
    rust = step(-0.1, 0.6, fbm(p * np.array([4.0, 4.0, 1.5]), seed + 3, 4))
    pale = step(0.35, 0.75, fbm(p * np.array([7.0, 7.0, 2.5]), seed + 13, 4))
    rgb = mix(mix((0.060, 0.050, 0.046), (0.200, 0.092, 0.038), rust), (0.40, 0.36, 0.29), pale * 0.8)
    film = step(0.1, 0.7, n[:, 2] * 0.5 + fbm(p * 5.0, seed + 41, 4)) * step(0.05, 0.4, p[:, 2] / top)
    paint(ob, rgb, film, 0.2 + 0.8 * sky)
    return ob


def rock(name, stretch, tris, flat=0.0):
    seed = zlib.crc32(name.encode()) % 9973
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=6, radius=1.0)
    ob = bpy.context.object
    ob.name = ob.data.name = name
    d, _ = points(ob)
    d = d / np.linalg.norm(d, axis=1, keepdims=True)
    rng = np.random.default_rng(seed)
    r = 1.0 + 0.24 * fbm(d * 1.3, seed, 3)
    k = 20.0
    lim = np.exp(-k * r)
    for nrm, o in zip(unit(rng, 13), rng.uniform(0.68, 0.98, 13)):
        dot = d @ nrm
        lim += np.exp(-k * np.where(dot > 0.12, o / np.maximum(dot, 0.12), 9.0))
    r = -np.log(lim) / k + 0.030 * fbm(d * 5.0, seed + 4, 4, 0.55) + 0.012 * fbm(d * 17.0, seed + 6, 3)
    p = d * r[:, None] * np.array(stretch)
    p[:, 2] = np.where(p[:, 2] > 0, p[:, 2] * (1 - flat), p[:, 2])
    put(ob, p + np.array([0, 0, stretch[2] * 0.42]))
    apply_fewer(ob, tris)
    p, n = points(ob)
    size = max(stretch)
    sky = open_sky(ob, size, 40, True)
    vein = step(0.1, 0.5, fbm(p * 3.0 / size, seed + 2, 5))
    grain = 0.5 + 0.5 * fbm(p * 19.0 / size, seed + 21, 3)
    rgb = mix(mix((0.150, 0.132, 0.115), (0.300, 0.262, 0.215), vein), (0.10, 0.085, 0.072), np.clip(grain, 0, 1) * 0.4)
    film = step(0.05, 0.45, fbm(p * 4.5 / size, seed + 61, 4) + 0.5 * n[:, 2] - 0.25)
    paint(ob, rgb, film, 0.25 + 0.75 * sky)
    return ob


def microbes():
    mound("Mound_A", [(0.0, 0.0, 0.42, 0.78)], 0.020, 9000)
    mound("Mound_B", [(0.0, 0.0, 0.24, 0.62), (0.40, 0.10, 0.20, 0.46), (-0.36, 0.16, 0.22, 0.52), (0.08, 0.42, 0.18, 0.38),
                      (-0.10, -0.38, 0.19, 0.42), (0.36, -0.30, 0.15, 0.30)], 0.018, 11000)
    mound("Mound_C", [(0.0, 0.0, 0.16, 0.22), (0.27, 0.06, 0.12, 0.16), (-0.22, 0.14, 0.13, 0.18), (0.05, -0.26, 0.11, 0.14)], 0.012, 6000)
    chimney("Vent_A", [(0.0, 0.0, 0.30, 2.6), (0.42, 0.16, 0.22, 1.5), (-0.34, 0.24, 0.20, 1.1)], 13000)
    chimney("Vent_B", [(0.0, 0.0, 0.24, 1.7), (-0.34, -0.10, 0.18, 1.05)], 9000)
    # Cells, for the closest view: a ball with its furrow, a rod, and a thread of discs.
    for name, s in (("Cell_Ball", Sculpt().ball((-0.33, 0, 0), 0.5, (0.92, 1, 1)).ball((0.33, 0, 0), 0.5, (0.92, 1, 1))),
                    ("Cell_Rod", Sculpt().limb([(-0.62, 0, 0, 0.30), (0, 0.05, 0, 0.31), (0.62, 0, 0, 0.30)]))):
        ob = s.skin(name, 0.035, 5, 5000)
        p, n = points(ob)
        paint(ob, np.repeat((0.5 + 0.5 * noise(p * 4.0, 3))[:, None], 3, axis=1), 0.0)
    s = Sculpt()
    for i in range(15):
        s.ball((0, 0, i * 0.30), 0.30, (1, 1, 0.62))
    ob = s.skin("Cell_Thread", 0.045, 2, 6000)
    p, _ = points(ob)
    paint(ob, np.repeat((0.5 + 0.5 * noise(p * 4.0, 9))[:, None], 3, axis=1), p[:, 2] / 4.2)


# --- Pioneers of the land, and what covers it after them -------------------------------------------------

def cooksonia(name, count, height):
    """The first plants to stand: bare forking stalks no taller than a finger, a spore case at each tip."""
    rng = rng_of(name)
    L = Leaves()
    for i in range(count):
        a, r = rng.uniform(0, math.tau), math.sqrt(rng.random()) * height * 0.62
        late = rng.uniform(0.0, 0.45)
        lean = Vector((math.cos(a) * 0.32 * r / height + rng.uniform(-0.10, 0.10), math.sin(a) * 0.32 * r / height + rng.uniform(-0.10, 0.10), 1))
        green = Vector((0.085, 0.185, 0.034)) * rng.uniform(0.75, 1.25)

        def fork(p, d, length, radius, depth, t0):
            q = [Vector(p)]
            for k in range(1, 5):
                q.append(q[-1] + d * length / 4 + Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), 0)) * length * 0.030)
            L.stalk(q, [radius * (1 - 0.05 * k) for k in range(5)],
                    lambda t: green * (0.45 + 0.55 * min((t0 + t) / 1.4, 1)) + Vector((0.055, 0.030, 0.0)) * max(t0 + t - 1.4, 0),
                    lambda t: min((t0 + t) / 3.0, 1) * 0.55 + late)
            if depth == 0:
                L.bead(q[-1] + d * radius * 1.1, radius * 2.3, (0.32, 0.205, 0.050) if rng.random() < 0.6 else (0.20, 0.215, 0.05), 0.55 + late, 0.80, d)
                return
            side = Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), 0)).normalized()
            for sign in (-1, 1):
                fork(q[-1], (d + side * sign * rng.uniform(0.28, 0.46)).normalized(), length * rng.uniform(0.62, 0.85), radius * 0.86, depth - 1, t0 + 1.0)
        h = height * rng.uniform(0.55, 1.0)
        fork((math.cos(a) * r, math.sin(a) * r, -height * 0.02), lean.normalized(), h * 0.42, height * 0.013, 2 if rng.random() < 0.7 else 1, 0.0)
    return L.make(name, height * 0.5)


def moss(name, radius, count):
    """A cushion of small leafy shoots."""
    rng = rng_of(name)
    L = Leaves()
    for i in range(count):
        a, r = rng.uniform(0, math.tau), math.sqrt(rng.random())
        dome = math.sqrt(max(1 - r * r, 0))
        n = Vector((math.cos(a) * r, math.sin(a) * r, dome * 0.9 + 0.35)).normalized()
        root = Vector((math.cos(a) * r * radius, math.sin(a) * r * radius, (dome * 0.42 - 0.06) * radius))
        g = rng.uniform(0.7, 1.3)
        for k in range(5):
            b = k / 5 * math.tau + rng.random()
            out = (n.orthogonal().normalized() * math.cos(b) + n.cross(n.orthogonal().normalized()) * math.sin(b))
            L.blade(root, out, n, radius * rng.uniform(0.16, 0.26), radius * 0.020, rng.uniform(0.5, 1.1),
                    lambda t, s: Vector((0.050, 0.115, 0.016)).lerp(Vector((0.170, 0.270, 0.040)), t) * g, lambda t: 0.25 * t + 0.35 * r, 3)
    return L.make(name, radius * 0.4)


def liverwort(name, reach, count):
    """Green ribbons that fork as they creep over wet ground."""
    rng = rng_of(name)
    L = Leaves()
    for i in range(count):
        late = rng.uniform(0, 0.4)
        g = rng.uniform(0.8, 1.2)

        def creep(p, a, w, length, depth):
            n = 7
            verts, faces = [], []
            q = Vector(p)
            for k in range(n + 1):
                t = k / n
                side = Vector((-math.sin(a), math.cos(a), 0))
                ww = w * (0.75 + 0.35 * math.sin(t * 9 + i)) * (1.0 if k < n else 0.55)
                lift = reach * 0.030 + reach * 0.020 * math.sin(t * 7 + i * 2.1)
                verts += [q - side * ww + Vector((0, 0, lift * 1.5)), q + Vector((0, 0, lift * 0.7)), q + side * ww + Vector((0, 0, lift * 1.5))]
                a += rng.uniform(-0.16, 0.16)
                q = q + Vector((math.cos(a), math.sin(a), 0)) * length / n
            for k in range(n):
                b = k * 3
                faces += [(b, b + 3, b + 4, b + 1), (b + 1, b + 4, b + 5, b + 2)]
            far = (Vector(p).length / reach)
            L.add(verts, faces, lambda k: Vector((0.045, 0.120, 0.020)).lerp(Vector((0.130, 0.240, 0.045)), 1.0 if k % 3 != 1 else 0.1) * g,
                  lambda k: min(0.15 + 0.5 * far + 0.1 * (k // 3) / n + late * 0.6, 1))
            if depth:
                creep(q, a + rng.uniform(0.35, 0.6), w * 0.9, length * 0.72, depth - 1)
                creep(q, a - rng.uniform(0.35, 0.6), w * 0.9, length * 0.72, depth - 1)
        creep((rng.uniform(-0.15, 0.15) * reach, rng.uniform(-0.15, 0.15) * reach, 0), i / count * math.tau + rng.uniform(-0.3, 0.3),
              reach * 0.070, reach * 0.42, 2)
    return L.make(name, reach * 0.12)


def tuft(name, count, height, spread, width, seeds=False):
    rng = rng_of(name)
    L = Leaves()
    for i in range(count):
        a, r = rng.uniform(0, math.tau), math.sqrt(rng.random()) * spread
        out = Vector((math.cos(a + rng.uniform(-0.7, 0.7)), math.sin(a + rng.uniform(-0.7, 0.7)), 0))
        h = height * rng.uniform(0.5, 1.0)
        g = rng.uniform(0.75, 1.25)
        late = rng.uniform(0, 0.4)
        root = (math.cos(a) * r, math.sin(a) * r, -0.01)
        droop = rng.uniform(0.18, 0.75)
        L.blade(root, out, (0, 0, 1), h, width * rng.uniform(0.7, 1.2), droop,
                lambda t, s: Vector((0.060, 0.095, 0.020)).lerp(Vector((0.200, 0.235, 0.060)), t) * g, lambda t: 0.6 * t * t + late * 0.6, 4)
        if seeds and i % 5 == 0:
            q = [Vector(root) + Vector((0, 0, h * 1.25 * t)) + out * h * 0.30 * t * t for t in (0, 0.35, 0.7, 1.0)]
            L.stalk(q, [width * 0.22] * 4, lambda t: (0.27, 0.225, 0.095), lambda t: 0.6 * t * t + late * 0.6, 4)
            L.bead(q[-1], width * 0.8, (0.36, 0.27, 0.115), 0.6 + late * 0.6, 4.0, (out.x * 0.4, out.y * 0.4, 1))
    return L.make(name, height * 0.22)


def fern(name, fronds, length):
    rng = rng_of(name)
    L = Leaves()
    for i in range(fronds):
        a = i / fronds * math.tau + rng.uniform(-0.2, 0.2)
        out = Vector((math.cos(a), math.sin(a), 0))
        side = Vector((-out.y, out.x, 0))
        n = 17
        late = rng.uniform(0, 0.3)
        g = rng.uniform(0.8, 1.2)
        ll = length * rng.uniform(0.75, 1.0)
        path = [out * ll * (0.75 * t + 0.10 * t * t) + Vector((0, 0, ll * (0.95 * t - 0.82 * t * t))) for t in [k / n for k in range(n + 1)]]
        L.stalk(path, [ll * 0.008 * (1.1 - k / n) for k in range(n + 1)], lambda t: Vector((0.075, 0.095, 0.022)), lambda t: 0.5 * t + late, 4)
        for k in range(2, n):
            t = k / n
            w = ll * 0.30 * math.sin(math.pi * min(t * 0.92 + 0.10, 1)) ** 0.8
            along = (path[k + 1] - path[k]).normalized()
            for sign in (-1, 1):
                L.blade(path[k], along * 0.5 - Vector((0, 0, 0.5)), (side * sign + along * 0.35), w, ll * 0.019, 0.25,
                        lambda u, s: Vector((0.034, 0.100, 0.016)).lerp(Vector((0.115, 0.225, 0.036)), 0.3 + 0.7 * u) * g, lambda u: min(0.5 * t + 0.15 * u + late, 1), 4, 0.1)
    return L.make(name, length * 0.2)


def pioneers():
    cooksonia("Stalks_A", 34, 0.085)
    cooksonia("Stalks_B", 20, 0.065)
    moss("Moss_A", 0.075, 260)
    moss("Moss_B", 0.045, 130)
    liverwort("Ribbon_A", 0.13, 7)
    tuft("Tuft_A", 52, 0.46, 0.09, 0.0062, True)
    tuft("Tuft_B", 38, 0.28, 0.07, 0.0054)
    fern("Fern_A", 11, 0.62)
    rock("Rock_A", (1.0, 0.8, 0.62), 5000)
    rock("Rock_B", (0.8, 1.0, 0.5), 5000, 0.3)
    rock("Rock_C", (1.0, 0.7, 0.8), 4000)


# --- Animals --------------------------------------------------------------------------------------------

def finish(ob, colour, sky_reach):
    p, n = points(ob)
    rgb, kind = colour(p, n)
    paint(ob, rgb, kind, 0.30 + 0.70 * open_sky(ob, sky_reach, 32))
    return ob


def crawlers():
    """A millipede, in the pieces the stage strings along its path: one ring of the body with its two
    pairs of legs (alpha 1 at their tips: life_body.gdshader steps them), the head, and the tail."""
    shell, joint = (0.115, 0.048, 0.022), (0.30, 0.155, 0.060)
    s = Sculpt().ball((0, 0, 0.62), 0.5, (0.98, 0.52, 0.72)).ball((0, 0.14, 0.64), 0.46, (1.14, 0.34, 0.78))
    ob = s.skin("Ring", 0.035, 3, 1500)
    p, n = points(ob)
    band = step(-0.05, 0.22, p[:, 1])
    paint(ob, mix(joint, shell, band), 0.0, 0.35 + 0.65 * open_sky(ob, 0.6, 24, True))
    L = Leaves()
    for y in (-0.12, 0.13):
        for sx in (-1, 1):
            path = [(sx * 0.26, y, 0.44), (sx * 0.52, y, 0.50), (sx * 0.74, y, 0.30), (sx * 0.86, y, 0.0)]
            L.stalk(path, [0.050, 0.043, 0.033, 0.014], lambda t: (0.36, 0.20, 0.085), lambda t: 0.12 + 0.88 * t, 5)
    L.make("Legs")
    s = Sculpt().ball((0, 0, 0.60), 0.46, (0.96, 0.92, 0.78)).ball((0, 0.24, 0.46), 0.26, (1.1, 0.8, 0.8))
    ob = s.skin("Head", 0.03, 3, 1500)
    paint(ob, (0.135, 0.055, 0.026), 0.0, 0.35 + 0.65 * open_sky(ob, 0.6, 24, True))
    L = Leaves()
    for sx in (-1, 1):
        L.stalk([(sx * 0.18, 0.34, 0.74), (sx * 0.34, 0.66, 0.92), (sx * 0.40, 1.00, 0.84), (sx * 0.43, 1.22, 0.62)], [0.05, 0.042, 0.036, 0.026],
                lambda t: (0.30, 0.16, 0.07), lambda t: 0.10 + 0.3 * t, 5)
    L.make("Feelers")
    s = Sculpt().ball((0, 0.05, 0.58), 0.42, (0.88, 0.95, 0.70))
    ob = s.skin("Tail", 0.03, 3, 1000)
    paint(ob, shell, 0.0, 0.35 + 0.65 * open_sky(ob, 0.6, 24, True))


def grazers():
    """A light-boned grazer of open country, in the parts the stage walks: trunk, neck with the head,
    and the two lengths of each leg, each hung from its joint."""
    back, belly, dark, horn = (0.235, 0.125, 0.052), (0.560, 0.450, 0.310), (0.060, 0.034, 0.020), (0.055, 0.045, 0.036)

    def coat(p, n, low, high):
        t = step(low, high, p[:, 2] + 0.05 * fbm(p * 6.0, 4, 3))
        rgb = mix(belly, back, t)
        fur = 0.88 + 0.12 * fbm(p * np.array([46.0, 20.0, 46.0]), 12, 2)
        return rgb * fur[:, None], np.full(len(p), 0.5)
    s = Sculpt()
    s.limb([(0, -0.44, 0.88, 0.145), (0, -0.24, 0.875, 0.170), (0, 0.02, 0.85, 0.185), (0, 0.28, 0.865, 0.185), (0, 0.42, 0.90, 0.130)])
    s.ball((0, -0.42, 0.86), 0.165, (0.98, 1.0, 1.10)).ball((0, 0.30, 0.90), 0.170, (0.92, 1.1, 1.20))
    s.ball((0, -0.02, 0.76), 0.165, (1.0, 1.9, 0.95))
    s.limb([(0, -0.585, 0.95, 0.030), (0, -0.64, 0.86, 0.022), (0, -0.655, 0.74, 0.030)])
    ob = s.skin("Trunk", 0.018, 5, 5200)
    finish(ob, lambda p, n: coat(p, n, 0.70, 0.86), 0.5)
    # The neck and the head, from the shoulders (0, 0.40, 0.98).
    s = Sculpt()
    s.limb([(0, -0.06, -0.06, 0.125), (0, 0.10, 0.12, 0.090), (0, 0.20, 0.30, 0.068), (0, 0.255, 0.42, 0.062)])
    s.limb([(0, 0.255, 0.45, 0.066), (0, 0.36, 0.42, 0.054), (0, 0.475, 0.355, 0.036), (0, 0.51, 0.335, 0.033)])
    for sx in (-1, 1):
        s.limb([(sx * 0.055, 0.215, 0.49, 0.020), (sx * 0.12, 0.185, 0.54, 0.022), (sx * 0.165, 0.165, 0.575, 0.009)])
        s.limb([(sx * 0.030, 0.25, 0.50, 0.017), (sx * 0.055, 0.215, 0.60, 0.014), (sx * 0.075, 0.165, 0.69, 0.010), (sx * 0.070, 0.135, 0.76, 0.004)])
    ob = s.skin("Neck", 0.0105, 3, 5200)

    def face(p, n):
        rgb, kind = coat(p, n, -0.02 + 0.0, 0.10)
        throat = step(0.0, 0.05, (p[:, 2] - 0.9 * p[:, 1]) - 0.02)
        rgb = mix(rgb * 1.25, rgb, throat)
        nose = step(0.47, 0.50, p[:, 1])
        horns = step(0.525, 0.55, p[:, 2]) * (np.abs(p[:, 0]) < 0.10) * (p[:, 1] < 0.26)
        eye = np.exp(-((np.abs(p[:, 0]) - 0.052) ** 2 + (p[:, 1] - 0.325) ** 2 + (p[:, 2] - 0.455) ** 2) / 0.012 ** 2)
        rgb = mix(mix(rgb, dark, np.clip(nose + eye * 1.5, 0, 1)), horn, horns)
        return rgb, np.where(horns + eye > 0.5, 1.0, kind)
    finish(ob, face, 0.3)
    for name, pts in (("Fore_Upper", [(0, 0, 0.05, 0.078), (0, 0.012, -0.12, 0.062), (0, -0.012, -0.36, 0.034), (0, -0.012, -0.40, 0.034)]),
                      ("Fore_Lower", [(0, 0, 0, 0.034), (0, 0.004, -0.18, 0.021), (0, 0.0, -0.33, 0.021), (0, 0.022, -0.385, 0.026), (0, 0.040, -0.425, 0.028)]),
                      ("Hind_Upper", [(0, 0, 0.06, 0.105), (0, 0.045, -0.12, 0.088), (0, 0.050, -0.26, 0.052), (0, -0.075, -0.40, 0.032)]),
                      ("Hind_Lower", [(0, 0, 0, 0.032), (0, 0.014, -0.16, 0.022), (0, 0.030, -0.32, 0.022), (0, 0.048, -0.375, 0.026), (0, 0.066, -0.415, 0.028)])):
        ob = Sculpt().limb(pts).skin(name, 0.011, 3, 1500)
        lower = name.endswith("Lower")

        def leg(p, n, lower=lower):
            rgb, kind = coat(p, n, -0.42, 0.10)
            if lower:
                rgb = mix(np.broadcast_to(belly, (len(p), 3)) * 0.8, back, 0.35)
                hoof = step(-0.375, -0.392, p[:, 2])
                rgb = mix(rgb, dark, hoof)
                kind = np.where(hoof > 0.5, 1.0, kind)
            return rgb, kind
        finish(ob, leg, 0.2)


# --- The first people ---------------------------------------------------------------------------------------

SKIN, HAIR, HIDE = (0.105, 0.047, 0.024), (0.012, 0.009, 0.008), (0.215, 0.118, 0.056)


def skin_of(p, n, wrap=None, seed=3):
    rgb = mix(SKIN, (0.155, 0.074, 0.038), step(-0.2, 0.7, fbm(p * 7.0, seed, 3)))
    kind = np.zeros(len(p))
    if wrap is not None:
        w = wrap(p)
        rgb = mix(rgb, np.array(HIDE) * (0.80 + 0.35 * fbm(p * 24.0, seed + 5, 3))[:, None], w)
        kind = np.where(w > 0.5, 0.5, kind)
    return rgb, kind


def head(name):
    """A head from the top of the neck: long low skull, heavy brow, broad nose, hair in tight locks."""
    s = Sculpt()
    s.limb([(0, -0.012, -0.030, 0.044), (0, -0.004, 0.030, 0.046)])
    s.ball((0, -0.005, 0.105), 0.088, (0.90, 1.10, 0.96)).ball((0, 0.036, 0.056), 0.064, (0.90, 0.90, 1.12))
    s.ball((0, 0.052, 0.004), 0.040, (1.0, 0.85, 0.70)).ball((0, 0.070, 0.034), 0.034, (1.05, 0.80, 0.80))
    s.limb([(-0.040, 0.066, 0.102, 0.018), (0, 0.078, 0.104, 0.017), (0.040, 0.066, 0.102, 0.018)])
    s.limb([(0, 0.082, 0.090, 0.010), (0, 0.099, 0.062, 0.0135)]).ball((0.012, 0.091, 0.058), 0.0105).ball((-0.012, 0.091, 0.058), 0.0105)
    for sx in (-1, 1):
        s.ball((sx * 0.080, -0.005, 0.075), 0.021, (0.45, 0.9, 1.35))
        s.ball((sx * 0.040, 0.052, 0.060), 0.027, (1.0, 0.9, 1.1))
    ob = s.skin(name, 0.0055, 5)
    p, n = points(ob)
    scalp = step(0.0, 0.03, (p[:, 2] - 0.125) + 0.95 * np.maximum(0.030 - p[:, 1], -0.05) - 0.03 * (np.abs(p[:, 0]) > 0.0))
    scalp *= step(-0.005, 0.03, p[:, 2])
    locks = np.abs(noise(p * 95.0, 5)) + 0.6 * np.abs(noise(p * 190.0, 6))
    put(ob, p + n * (scalp * (0.012 + 0.012 * locks))[:, None])
    apply_fewer(ob, 7500)
    p, n = points(ob)
    scalp = step(0.0, 0.03, (p[:, 2] - 0.128) + 0.95 * np.maximum(0.030 - p[:, 1], -0.05)) * step(-0.005, 0.03, p[:, 2])
    eye = np.exp(-(((np.abs(p[:, 0]) - 0.032) / 0.013) ** 2 + ((p[:, 1] - 0.086) / 0.02) ** 2 + ((p[:, 2] - 0.083) / 0.0065) ** 2))
    lip = np.exp(-((p[:, 0] / 0.026) ** 2 + ((p[:, 1] - 0.105) / 0.03) ** 2 + ((p[:, 2] - 0.026) / 0.006) ** 2))
    rgb, kind = skin_of(p, n)
    rgb = mix(mix(mix(rgb, (0.10, 0.030, 0.022), 0.6 * lip), (0.010, 0.007, 0.006), np.clip(eye * 1.6, 0, 1)), HAIR, scalp)
    paint(ob, rgb, np.where(scalp > 0.5, 0.5, kind), 0.30 + 0.70 * open_sky(ob, 0.15, 32))
    return ob


def person(name, limbs, torso, wrap, voxel=0.0125, tris=9500):
    s = Sculpt()
    for t in torso:
        s.ball(*t)
    for l in limbs:
        s.limb(l)
    ob = s.skin(name, voxel, 3, None)
    p, n = points(ob)
    w = wrap(p)
    put(ob, p + n * (w * (0.014 + 0.006 * fbm(p * 14.0, 8, 3)))[:, None])
    apply_fewer(ob, tris)
    p, n = points(ob)
    rgb, kind = skin_of(p, n, wrap)
    paint(ob, rgb, kind, 0.26 + 0.74 * open_sky(ob, 0.35, 32, True))
    return ob


def hand(at, along, across, r=0.030):
    """A closed hand: the palm and four knuckles, as one limb set."""
    at, along, across = Vector(at), Vector(along).normalized(), Vector(across).normalized()
    out = [[(*at, r), (*(at + along * r * 1.5), r * 0.92)]]
    for k in range(4):
        q = at + along * r * 2.0 + across * r * (k - 1.5) * 0.52
        out.append([(*q, r * 0.40), (*(q + along * r * 0.7), r * 0.34)])
    return out


def people():
    head("Head_A")
    # The knapper sits on their heels over the work, facing +Y: all but the head and the striking arm.
    limbs = []
    for sx in (-1, 1):
        limbs.append([(sx * 0.095, 0.00, 0.255, 0.088), (sx * 0.150, 0.20, 0.36, 0.076), (sx * 0.185, 0.385, 0.455, 0.054)])
        limbs.append([(sx * 0.185, 0.385, 0.455, 0.054), (sx * 0.178, 0.27, 0.25, 0.055), (sx * 0.165, 0.185, 0.075, 0.034)])
        limbs.append([(sx * 0.165, 0.165, 0.045, 0.036), (sx * 0.178, 0.29, 0.034, 0.033), (sx * 0.186, 0.375, 0.022, 0.026)])
    limbs.append([(0, 0.135, 0.70, 0.066), (0, 0.180, 0.79, 0.050), (0, 0.205, 0.840, 0.046)])                      # the neck
    for sx in (-1, 1):   # and how it runs out into the shoulders
        limbs.append([(sx * 0.030, 0.165, 0.775, 0.040), (sx * 0.095, 0.140, 0.755, 0.043), (sx * 0.150, 0.130, 0.738, 0.050)])
    limbs.append([(-0.165, 0.135, 0.735, 0.056), (-0.245, 0.255, 0.575, 0.043), (-0.262, 0.300, 0.515, 0.039)])     # the arm that holds the core
    limbs.append([(-0.262, 0.300, 0.515, 0.039), (-0.17, 0.42, 0.485, 0.033), (-0.075, 0.500, 0.470, 0.026)])
    limbs += hand((-0.060, 0.512, 0.468), (0.9, 0.3, 0.05), (0.0, 0.3, 1.0))
    limbs.append([(0.165, 0.135, 0.735, 0.056), (0.262, 0.235, 0.590, 0.043), (0.285, 0.270, 0.530, 0.039)])        # the striking arm, to the elbow
    torso = [((0, 0.0, 0.265), 0.130, (1.12, 1.0, 0.95)), ((0, 0.035, 0.40), 0.122, (1.08, 0.85, 1.0)),
             ((0, 0.072, 0.54), 0.134, (1.10, 0.76, 1.12)), ((0, 0.110, 0.665), 0.135, (1.24, 0.72, 0.88))]
    person("Knapper", limbs, torso, lambda p: step(0.36, 0.33, p[:, 2] - 0.10 * p[:, 1] + 0.02 * np.sin(p[:, 0] * 40)) * step(0.125, 0.150, p[:, 2]) * step(0.30, 0.25, p[:, 1]))
    # The forearm and the hammer stone, hung from the elbow, along +Y.
    s = Sculpt().limb([(0, 0, 0, 0.039), (0, 0.10, 0.004, 0.037), (0, 0.225, 0, 0.026)])
    for l in hand((0, 0.245, 0), (0, 1, 0), (1, 0, 0)):
        s.limb(l)
    ob = s.skin("Forearm", 0.0085, 3, 3000)
    finish(ob, lambda p, n: skin_of(p, n), 0.15)
    for nm, st, seed_flat in (("Hammer", (0.042, 0.036, 0.033), 0.0), ("Core", (0.066, 0.052, 0.036), 0.0), ("Flake", (0.026, 0.017, 0.004), 0.0)):
        ob = rock(nm, st, 900)
        p, _ = points(ob)
        put(ob, p - p.mean(axis=0))
        p, n = points(ob)
        paint(ob, mix((0.115, 0.100, 0.090), (0.235, 0.205, 0.170), step(-0.3, 0.5, fbm(p * 60.0, 5, 3))), 1.0)
    # One stands and looks out over the land, a long stick in hand.
    limbs = []
    for sx, fwd in ((-1, 0.045), (1, -0.055)):
        limbs.append([(sx * 0.088, 0.0, 0.76, 0.090), (sx * 0.094, fwd * 0.6 + 0.012, 0.56, 0.072), (sx * 0.092, fwd + 0.016, 0.42, 0.053)])
        limbs.append([(sx * 0.092, fwd + 0.016, 0.42, 0.053), (sx * 0.093, fwd - 0.018, 0.29, 0.053), (sx * 0.090, fwd - 0.010, 0.07, 0.033)])
        limbs.append([(sx * 0.090, fwd - 0.022, 0.038, 0.034), (sx * 0.100, fwd + 0.09, 0.030, 0.032), (sx * 0.108, fwd + 0.165, 0.020, 0.025)])
    limbs.append([(0, -0.008, 1.22, 0.068), (0, -0.002, 1.31, 0.050), (0, 0.006, 1.355, 0.046)])
    for sx in (-1, 1):
        limbs.append([(sx * 0.028, -0.010, 1.300, 0.040), (sx * 0.095, -0.012, 1.272, 0.043), (sx * 0.155, -0.008, 1.245, 0.050)])
        limbs.append([(sx * 0.075, -0.052, 1.20, 0.050), (sx * 0.062, -0.050, 1.10, 0.046), (sx * 0.040, -0.042, 0.98, 0.044)])   # the back either side of the spine
    limbs.append([(-0.172, -0.005, 1.235, 0.057), (-0.215, -0.015, 1.06, 0.044), (-0.225, -0.012, 0.965, 0.038)])
    limbs.append([(-0.225, -0.012, 0.965, 0.038), (-0.220, 0.045, 0.84, 0.033), (-0.205, 0.095, 0.735, 0.025)])
    limbs += hand((-0.203, 0.102, 0.715), (0.05, 0.25, -1), (0, 1, 0.2), 0.028)
    limbs.append([(0.172, -0.005, 1.235, 0.057), (0.250, 0.055, 1.085, 0.044), (0.272, 0.080, 1.030, 0.038)])
    limbs.append([(0.272, 0.080, 1.030, 0.038), (0.285, 0.190, 1.095, 0.033), (0.292, 0.275, 1.150, 0.026)])
    limbs += hand((0.293, 0.295, 1.160), (0, 1, 0.3), (0, -0.3, 1), 0.029)
    torso = [((0, 0.0, 0.80), 0.128, (1.18, 0.92, 0.95)), ((0, 0.0, 0.93), 0.112, (1.10, 0.82, 1.0)),
             ((0, 0.004, 1.06), 0.130, (1.12, 0.80, 1.05)), ((0, 0.0, 1.175), 0.133, (1.32, 0.78, 0.82))]
    person("Watcher", limbs, torso, lambda p: step(0.895, 0.875, p[:, 2] + 0.25 * p[:, 0]) * step(0.545, 0.575, p[:, 2] + 0.025 * np.sin(p[:, 0] * 55 + p[:, 1] * 38)) * (np.abs(p[:, 0]) < 0.20))
    L = Leaves()
    L.stalk([(0, 0, 0), (0.012, 0.004, 0.45), (-0.008, 0.0, 0.95), (0.010, 0.006, 1.45), (0.0, 0.0, 1.72)], [0.012, 0.0135, 0.0125, 0.0115, 0.005],
            lambda t: Vector((0.215, 0.135, 0.070)) * (0.75 + 0.5 * ((t * 7) % 1.0) * 0.4), lambda t: 1.0, 7)
    L.make("Stick")


# --- Out ------------------------------------------------------------------------------------------------------

FAMILIES = {"microbes": microbes, "pioneers": pioneers, "crawlers": crawlers, "grazers": grazers, "people_first": people}


def build(name):
    bpy.ops.wm.read_homefile(use_empty=True)
    FAMILIES[name]()
    obs = list(bpy.context.scene.collection.all_objects)
    counts = {ob.name: sum(len(f.vertices) - 2 for f in ob.data.polygons) for ob in obs}
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, name + ".glb"), export_format='GLB', export_yup=True, export_materials='NONE',
                              export_vertex_color='NAME', export_vertex_color_name="Col", export_all_vertex_colors=False,
                              export_normals=True, export_texcoords=False, export_animations=False, export_extras=False)
    at = 0.0
    for ob in obs:   # side by side in the .blend
        w = max(ob.dimensions.x, 0.02)
        ob.location.x = at + w * 0.5
        at += w * 1.25
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, name + ".blend"), compress=True)
    return counts


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    names = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(FAMILIES)
    for nm in names or list(FAMILIES):
        print("TRIANGLES", nm, build(nm))
