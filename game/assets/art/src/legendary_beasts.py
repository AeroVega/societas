# The legendary beasts (docs/legendary-beasts.md; drawn by scripts/legends/beast_view.gd):
#
#   blender --background --factory-startup --python game/assets/art/src/legendary_beasts.py [-- furrowback veilwing ...]
#
# Writes game/assets/art/legends/<kind>.blend and .glb for each kind below, all or those named. With
# --look=<folder> also a picture of each from the side, the front and above, to judge its shape.
#
# Each body is a solid (early_animals.Solid): tubes and eggs run together where flesh does, meshed,
# worked over (plates, warts, shell), thinned, and painted point by point. It is built about 2 units long
# and then grown to its true size in metres. Z up here (exported Y up), facing +Y.
#
# The animals have no bones: beast.gdshader moves them. What it reads:
#   Col     the square root of the linear colour, the open sky each point sees multiplied in. Alpha: 0 dry
#           plate, horn or shell, 0.5 wet skin, 1 a skin so thin that light comes through it.
#   UV.x    how far along its limb a point lies, 0 at the root to 1 at the tip (0 on the trunk)
#   UV.y    which limb: (number + 0.5) / 32, 0 for the trunk. LIMBS below are printed in that order.
#   UV2.x   how fully the point goes with the limb, 0 to 1
#   UV2.y   across a thin part (an arm, a membrane): -1 to 1
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
import early_life as el  # noqa: E402
from early_animals import Solid, spline  # noqa: E402
from early_life import fbm, mix, noise, step  # noqa: E402

OUT = os.path.normpath(os.path.join(HERE, "..", "legends"))
STEP = 0.0075

# True length (metres) of each, and the units it is built in.
LENGTH = {"furrowback": (34.0, 2.04), "trenchweaver": (46.0, 3.30), "floewinder": (28.0, 2.72), "veilwing": (7.0, 2.10),
          "mirewallow": (13.0, 2.10), "salt_buckler": (9.0, 2.26), "gloamstrider": (5.5, 2.40), "skerryback": (58.0, 2.16),
          "cave_mouth": (16.0, 2.0), "bones": (10.0, 2.0)}      # (bones are laid down at the length of whose they were)


# --- Making -------------------------------------------------------------------------------------------

def chain(s, pts, k=0.04, n=6):
    """Eggs along a path of (x, y, z, rx, ry, rz): a limb that runs out sideways, where a tube cannot."""
    for a, b in zip(pts[:-1], pts[1:]):
        for i in range(n):
            t = i / n
            c = [a[j] * (1 - t) + b[j] * t for j in range(6)]
            s.ball(c[:3], c[3:], k)
    s.ball(pts[-1][:3], pts[-1][3:], k)


def meshed(s, name):
    s.work()
    return s.mesh(name)


def swell(ob, out):
    """Every point moved out along its normal."""
    p, n = el.points(ob)
    el.put(ob, p + n * np.asarray(out)[:, None])


def limb_marks(p, limbs, reach):
    """For each point: which limb (1.., 0 none), how far along it, how fully it goes with it."""
    part, along, hold = np.zeros(len(p)), np.zeros(len(p)), np.zeros(len(p))
    best = np.full(len(p), 1e9)
    for i, path in enumerate(limbs):
        path = np.asarray(path, float)
        seg = np.linalg.norm(np.diff(path, axis=0), axis=1)
        total, gone = seg.sum(), 0.0
        for a, b, ln in zip(path[:-1], path[1:], seg):
            t = np.clip(((p - a) @ (b - a)) / (ln * ln), 0, 1)
            d = np.linalg.norm(p - (a + (b - a) * t[:, None]), axis=1)
            near = d < best
            best = np.where(near, d, best)
            part = np.where(near, i + 1, part)
            along = np.where(near, (gone + t * ln) / total, along)
            gone += ln
    hold = step(0.0, reach, along) * (best < 1e8)
    return part, along, hold


def marks(ob, part=0.0, along=0.0, hold=0.0, across=0.0):
    n = len(ob.data.vertices)
    full = [np.broadcast_to(np.asarray(a, float), (n,)) for a in (part, along, hold, across)]
    idx = np.empty(len(ob.data.loops), int)
    ob.data.loops.foreach_get("vertex_index", idx)
    for name, u, v in (("UVMap", full[1], np.where(full[0] > 0, (full[0] + 0.5) / 32.0, 0.0)), ("Hold", full[2], full[3])):
        at = ob.data.uv_layers.get(name) or ob.data.uv_layers.new(name=name)
        # (the exporter turns v over)
        at.data.foreach_set("uv", np.stack([u[idx], 1.0 - v[idx]], axis=1).astype(np.float32).ravel())


def mirrored(paths):
    out = []
    for path in paths:
        out.append(path)
        out.append([(-q[0], q[1], q[2]) for q in path])
    return out


def scales(along, around, long, wide, seed=0):
    """Plates laid like tiles, each over the next one back. Height 0 to 1, how near its edge, and its own number."""
    row = np.floor(along / long)
    best_h, best_e, best_id = np.zeros(len(along)), np.zeros(len(along)), np.zeros(len(along))
    for back in (1, 0):      # the row in front lies over this one
        r = row - back
        v = along / long - r                       # 0 at its root, past 1 where it lies over the next
        c = around / wide + 0.5 * (r % 2)
        col = np.floor(c)
        u = (c - col) * 2 - 1
        tip = 1.42 - 0.42 * np.abs(u) ** 2.4       # how far back this plate reaches here
        inside = (v < tip) & (v >= 0)
        lift = 0.35 + 0.65 * np.clip(v / 1.42, 0, 1)
        edge = np.minimum(np.clip((tip - v) / 0.22, 0, 1), np.clip((1 - np.abs(u)) / 0.16, 0, 1))
        h = lift * (0.55 + 0.45 * edge ** 0.5)
        own = (np.abs(np.sin((r * 12.9898 + col * 78.233 + seed) * 1.0)) * 43758.5453) % 1.0
        take = inside & ((h > best_h) | (back == 1))
        best_h, best_e, best_id = np.where(take, h, best_h), np.where(take, edge, best_e), np.where(take, own, best_id)
    return best_h, best_e, best_id


def cells(p, size, seed):
    """Nearest and second nearest of scattered points: warts, shells, fitted plates."""
    q = p / size
    base = np.floor(q).astype(np.int64)
    d1, d2, own = np.full(len(p), 9.0), np.full(len(p), 9.0), np.zeros(len(p))
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                c = base + np.array([dx, dy, dz])
                h = el.hash3(c[:, 0], c[:, 1], c[:, 2], seed)
                at = c + np.stack([(h & 1023) / 1023.0, ((h >> 10) & 1023) / 1023.0, ((h >> 20) & 1023) / 1023.0], axis=1)
                d = np.linalg.norm(q - at, axis=1)
                near = d < d1
                d2 = np.where(near, d1, np.minimum(d2, d))
                own = np.where(near, (h & 0xFFFF) / 65535.0, own)
                d1 = np.where(near, d, d1)
    return d1, d2, own


def fewer(ob, tris):
    el.apply_fewer(ob, tris)
    return ob


def sheet(name, grid, faces_wide, thick=0.0, seedless=True):
    """A thin skin over a grid of points [i][j]; both sides are one surface (the shader draws both)."""
    g = np.asarray(grid, float)
    n, m = g.shape[:2]
    faces = [(i * m + j, i * m + j + 1, (i + 1) * m + j + 1, (i + 1) * m + j) for i in range(n - 1) for j in range(m - 1)]
    me = bpy.data.meshes.new(name)
    me.from_pydata(g.reshape(-1, 3).tolist(), [], faces)
    me.update()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    el.smooth(ob)
    return ob


# --- The eight --------------------------------------------------------------------------------------------

def furrowback():
    """A swimmer in sand: a wedge of a head, plates that shed the grains, oars, and a row of chimneys on its
    back that stand clear of the sand to breathe."""
    s = Solid((0, -1.12, -0.16), (0.62, 1.06, 0.36), STEP)
    s.tube([(0, 0.97, 0.010, 0.055, 0.016, 0.014), (0, 0.90, 0.022, 0.150, 0.040, 0.030), (0, 0.74, 0.040, 0.215, 0.090, 0.060), (0, 0.50, 0.050, 0.235, 0.135, 0.085),
            (0, 0.15, 0.052, 0.250, 0.158, 0.095), (0, -0.20, 0.050, 0.225, 0.140, 0.085), (0, -0.55, 0.042, 0.158, 0.100, 0.062), (0, -0.84, 0.030, 0.082, 0.056, 0.036),
            (0, -1.04, 0.018, 0.026, 0.020, 0.014)][::-1], 0.03, 54)
    s.ball((0, 0.93, 0.012), (0.185, 0.085, 0.016), 0.05)                      # the lip of the shovel
    s.ball((0.115, 0.80, 0.075), (0.045, 0.11, 0.030), 0.06, (-10, 0, 14))     # brows over eyes it no longer has
    s.tube([(0, 0.62, 0.165, 0.030, 0.03, 0.03), (0, 0.30, 0.205, 0.036, 0.03, 0.03), (0, -0.10, 0.190, 0.032, 0.03, 0.03), (0, -0.50, 0.140, 0.022, 0.02, 0.02), (0, -0.86, 0.082, 0.010, 0.010, 0.010)][::-1], 0.08, 30)
    holes = []
    for i, y in enumerate((0.46, 0.33, 0.20, 0.07, -0.06)):                    # the chimneys
        h = 0.052 - 0.006 * abs(i - 1.5)
        top = 0.222 - 0.02 * abs(y - 0.22) / 0.3 + h
        s.tube([(0, y, 0.17, 0.040, 0.040, 0.040), (0, y - 0.012, top - 0.01, 0.026, 0.024, 0.024), (0, y - 0.016, top, 0.028, 0.026, 0.026)], 0.03, 10)
        holes.append((0, y - 0.018, top + 0.004))
    oars = []
    for y, long in ((0.56, 0.24), (0.32, 0.30), (0.06, 0.31), (-0.20, 0.28), (-0.44, 0.22)):
        x0 = 0.205 - max(0.0, -0.05 - y) * 0.16
        path = [(x0 - 0.03, y, 0.030), (x0 + long * 0.45, y - 0.035, 0.000), (x0 + long, y - 0.115, -0.028)]
        chain(s, [(*path[0], 0.055, 0.062, 0.042), (*path[1], 0.075, 0.052, 0.022), (*path[2], 0.060, 0.074, 0.011)], 0.045, 7)
        oars.append(path)
    s.work()
    for h in holes:
        s.ball(h, (0.014, 0.012, 0.030), 0.004, cut=True)
    ob = meshed(s, "furrowback")
    p, n = el.points(ob)
    part, along, hold = limb_marks(p, mirrored(oars), 0.35)
    edge_x = np.interp(p[:, 1], [-1.04, -0.84, -0.55, -0.2, 0.15, 0.5, 0.74, 0.97], [0.026, 0.082, 0.158, 0.225, 0.25, 0.235, 0.215, 0.10])
    limb = (np.abs(p[:, 0]) > edge_x * 1.02) & (part > 0) & (p[:, 1] > -0.66)
    hold = np.where(limb, hold, 0.0)
    back = step(-0.15, 0.25, n[:, 2]) * (1 - step(0.90, 0.95, p[:, 1])) * np.where(limb, 0.0, 1.0)
    around = np.arctan2(p[:, 0], np.maximum(p[:, 2] - 0.0, 0.004)) * 0.21
    h, e, own = scales(1.2 - p[:, 1], around, 0.080, 0.092)
    ridge = np.abs(p[:, 0]) < 0.034
    back *= np.where(ridge, 0.35, 1.0)
    rough = fbm(p * 9.0, 3, 4)
    swell(ob, back * 0.0150 * h + 0.0030 * rough + 0.0035 * np.where(limb, noise(p * np.array([1.0, 34.0, 1.0]), 8), 0.0))
    fewer(ob, 46000)
    p, n = el.points(ob)
    part, along, hold = limb_marks(p, mirrored(oars), 0.35)
    limb = (np.abs(p[:, 0]) > np.interp(p[:, 1], [-1.04, -0.84, -0.55, -0.2, 0.15, 0.5, 0.74, 0.97], [0.03, 0.086, 0.165, 0.235, 0.262, 0.246, 0.225, 0.11])) & (part > 0) & (p[:, 1] > -0.66)
    hold = np.where(limb, hold, 0.0)
    back = step(-0.15, 0.25, n[:, 2]) * np.where(limb, 0.0, 1.0)
    around = np.arctan2(p[:, 0], np.maximum(p[:, 2], 0.004)) * 0.21
    h, e, own = scales(1.2 - p[:, 1], around, 0.080, 0.092)
    sand, rust, umber, pale = (0.56, 0.40, 0.235), (0.40, 0.205, 0.095), (0.115, 0.068, 0.040), (0.68, 0.56, 0.40)
    rgb = mix(sand, rust, np.clip(0.25 + 0.75 * own + 0.35 * fbm(p * 4.0, 5, 3), 0, 1))
    rgb = mix(rgb, umber, back * (1 - e) * 0.8)
    rgb = mix(rgb, pale, back * step(0.55, 1.0, h) * e * 0.38)                       # worn bright at the free edges
    rgb = mix(rgb, (0.61, 0.47, 0.33), (1 - back) * 0.75)
    rgb = mix(rgb, umber, 0.55 * step(0.10, 0.02, np.abs(p[:, 0])) * step(0.17, 0.23, p[:, 2]))   # the chimneys are stained
    rgb = mix(rgb, (0.30, 0.17, 0.10), 0.6 * hold * step(0.7, 1.0, along))
    rgb *= (0.88 + 0.24 * fbm(p * 15.0, 12, 3))[:, None]
    el.paint(ob, rgb, np.where(limb, 0.22, 0.05), 0.28 + 0.72 * el.open_sky(ob, 0.22, 36))
    marks(ob, np.where(limb, part, 0), along, hold)
    return [ob]


def trenchweaver():
    """A lantern of a body that swims hind end first, and eight arms like ribbons, frilled at the edges, that
    it weaves into a net round what it catches."""
    s = Solid((0, -0.22, -0.30), (0.60, 1.06, 0.34), STEP)
    s.tube([(0, 0.99, 0.010, 0.020, 0.020, 0.020), (0, 0.90, 0.010, 0.082, 0.082, 0.078), (0, 0.70, 0.010, 0.150, 0.150, 0.140), (0, 0.45, 0.008, 0.180, 0.176, 0.165),
            (0, 0.22, 0.004, 0.168, 0.160, 0.150), (0, 0.10, 0.000, 0.120, 0.116, 0.112), (0, 0.00, 0.000, 0.132, 0.126, 0.122), (0, -0.10, 0.000, 0.098, 0.094, 0.094), (0, -0.16, 0, 0.060, 0.060, 0.060)][::-1], 0.03, 46)
    chain(s, [(0.14, 0.62, 0.01, 0.05, 0.23, 0.016), (0.26, 0.60, 0.012, 0.06, 0.20, 0.010), (0.38, 0.66, 0.020, 0.05, 0.12, 0.006)], 0.05, 6)   # the skirt
    s.ball((0.118, 0.005, 0.030), (0.046, 0.052, 0.050), 0.03)
    s.ball((0, 0.13, -0.135), (0.044, 0.085, 0.040), 0.05)           # the funnel
    s.work()
    s.ball((0, 0.05, -0.150), (0.022, 0.060, 0.022), 0.006, cut=True)
    ob = meshed(s, "trenchweaver")
    p, n = el.points(ob)
    fin = step(0.17, 0.26, np.abs(p[:, 0])) * step(0.30, 0.45, p[:, 1])
    swell(ob, 0.0035 * fbm(p * 7.0, 4, 3) + fin * 0.006 * noise(p * np.array([3.0, 26.0, 0.0]), 9))
    fewer(ob, 17000)
    p, n = el.points(ob)
    fin = step(0.17, 0.26, np.abs(p[:, 0])) * step(0.30, 0.45, p[:, 1])
    ivory, rust, violet = (0.60, 0.50, 0.46), (0.30, 0.075, 0.055), (0.16, 0.085, 0.16)
    d1, d2, own = cells(p + 0.01 * fbm(p * 20, 2, 2)[:, None], 0.042, 11)
    spot = step(0.52, 0.30, d1 + 0.35 * own) * step(-0.35, 0.35, n[:, 2] + 0.4 * fbm(p * 5, 6, 3))
    rgb = mix(ivory, violet, np.clip(0.30 + 0.55 * step(-0.2, 0.9, n[:, 2]) + 0.25 * fbm(p * 3.0, 8, 3), 0, 1))
    rgb = mix(rgb, rust, 0.75 * spot)
    eye = np.linalg.norm((np.abs(p) * np.array([1, 0, 0]) + p * np.array([0, 1, 1])) - np.array([0.150, 0.005, 0.034]), axis=1)
    rgb = mix(rgb, (0.62, 0.52, 0.26), step(0.050, 0.043, eye))
    rgb = mix(rgb, (0.004, 0.004, 0.006), step(0.032, 0.027, eye) * step(0.022, 0.010, np.abs(p[:, 2] - 0.034)))
    el.paint(ob, rgb, np.clip(0.5 + 0.42 * fin - 0.45 * step(0.05, 0.04, eye), 0, 1), 0.40 + 0.60 * el.open_sky(ob, 0.25, 30))
    marks(ob, 0, 0, 0, fin * np.sign(p[:, 0]))
    out = [ob]
    # The arms, laid straight back at rest; the shader sends them where they go.
    for k in range(8):
        a = (k + 0.5) / 8 * math.tau
        out_dir = np.array([math.cos(a), 0.0, math.sin(a)])
        flat = np.array([-math.sin(a), 0.0, math.cos(a)])
        long = 2.16 if k % 2 == 0 else 1.92
        rows, cols = 110, 9
        g = np.empty((rows, cols, 3))
        across, along = np.empty((rows, cols)), np.empty((rows, cols))
        for i in range(rows):
            t = i / (rows - 1)
            wide = 0.050 * (0.55 + 0.75 * math.sin(math.pi * min(t * 1.15 + 0.12, 1.0)) ** 0.7) * (1 - step(0.86, 1.0, np.array([t]))[0] * 0.86) + 0.028 * math.exp(-((t - 0.86) / 0.05) ** 2)
            c = out_dir * (0.055 + 0.03 * t) + np.array([0, -0.08 - long * t, 0])
            for j in range(cols):
                u = j / (cols - 1) * 2 - 1
                frill = 0.022 * abs(u) ** 3 * math.sin(t * 58 + k * 1.7 + (1.4 if u > 0 else 0))
                g[i, j] = c + flat * wide * u + out_dir * (0.018 * (1 - u * u) * (1 - 0.6 * t) + frill)
                across[i, j], along[i, j] = u, t
        arm = sheet("Arm%d" % k, g, cols)
        u, t = across.ravel(), along.ravel()
        q = g.reshape(-1, 3)
        mid = np.exp(-(u / 0.34) ** 2)
        hooks = mid * step(0.55, 0.8, np.sin(t * long * 105.0)) * step(0.05, 0.12, t)
        rgb = mix((0.66, 0.53, 0.50), (0.24, 0.095, 0.13), np.clip(0.28 + 0.6 * mid + 0.3 * fbm(q * 5, 30 + k, 3), 0, 1))
        rgb = mix(rgb, (0.80, 0.70, 0.52), 0.8 * hooks)
        rgb = mix(rgb, (0.36, 0.09, 0.07), 0.6 * step(0.8, 1.0, np.abs(u)))
        el.paint(arm, rgb, 0.60 + 0.36 * np.abs(u) ** 1.5 - 0.5 * hooks)
        marks(arm, k + 1, t, 1.0, u)
        out.append(arm)
    return out


def floewinder():
    """A long warm-blooded swimmer: a seal's coat and whiskers, a brow of bone to break the ice from below, a
    back that never seems to end."""
    s = Solid((0, -1.46, -0.24), (0.52, 1.46, 0.28), STEP)
    s.tube([(0, 1.355, 0.040, 0.036, 0.030, 0.030), (0, 1.300, 0.046, 0.066, 0.056, 0.048), (0, 1.215, 0.055, 0.084, 0.080, 0.066), (0, 1.110, 0.050, 0.080, 0.078, 0.074), (0, 0.980, 0.030, 0.082, 0.084, 0.088),
            (0, 0.780, 0.010, 0.112, 0.116, 0.122), (0, 0.500, 0.000, 0.142, 0.142, 0.146), (0, 0.150, 0.000, 0.146, 0.146, 0.144), (0, -0.250, 0.000, 0.126, 0.130, 0.124),
            (0, -0.650, 0.000, 0.094, 0.104, 0.096), (0, -1.000, 0.000, 0.058, 0.070, 0.064), (0, -1.220, 0.000, 0.034, 0.040, 0.036), (0, -1.320, 0.000, 0.026, 0.020, 0.020)][::-1], 0.03, 72)
    s.ball((0, 1.205, 0.122), (0.052, 0.085, 0.030), 0.03, (6, 0, 0))                        # the brow
    for y, z, r in ((1.262, 0.128, 0.020), (1.215, 0.146, 0.026), (1.165, 0.146, 0.024), (1.118, 0.134, 0.020)):
        s.ball((0, y, z), (r * 0.9, r, r * 0.75), 0.014)
        s.ball((0.034, y - 0.012, z - 0.012), (r * 0.7, r * 0.8, r * 0.6), 0.014)
    s.ball((0.034, 1.340, 0.030), (0.030, 0.034, 0.026), 0.02)                               # the lips the whiskers stand in
    s.ball((0.066, 1.262, 0.074), (0.016, 0.020, 0.016), 0.012)
    fore = [(0.080, 0.780, -0.050), (0.200, 0.700, -0.095), (0.330, 0.570, -0.110)]
    hind = [(0.070, -0.520, -0.040), (0.145, -0.590, -0.066), (0.215, -0.680, -0.072)]
    fluke = [(0.010, -1.290, 0.000), (0.110, -1.355, 0.000), (0.220, -1.420, 0.004)]
    chain(s, [(*fore[0], 0.05, 0.070, 0.034), (*fore[1], 0.06, 0.070, 0.016), (*fore[2], 0.050, 0.054, 0.007)], 0.04, 7)
    chain(s, [(*hind[0], 0.04, 0.050, 0.024), (*hind[1], 0.04, 0.044, 0.012), (*hind[2], 0.034, 0.034, 0.006)], 0.03, 6)
    chain(s, [(*fluke[0], 0.04, 0.066, 0.018), (*fluke[1], 0.060, 0.056, 0.010), (*fluke[2], 0.050, 0.030, 0.005)], 0.03, 7)
    s.work()
    s.tube([(0, 1.372, 0.020, 0.050, 0.004, 0.004), (0, 1.300, 0.010, 0.085, 0.0035, 0.0035), (0, 1.235, 0.012, 0.095, 0.003, 0.003)][::-1], 0.004, 12, cut=True)
    s.ball((0.018, 1.386, 0.050), (0.008, 0.010, 0.005), 0.003, cut=True)
    ob = meshed(s, "floewinder")
    limbs = mirrored([fore, hind, fluke])

    def where(p):
        part, along, hold = limb_marks(p, limbs, 0.4)
        far = np.abs(p[:, 0]) > np.interp(p[:, 1], [-1.36, -1.22, -1.0, -0.65, -0.25, 0.5, 0.98], [0.012, 0.036, 0.062, 0.098, 0.13, 0.146, 0.09])
        return part, along, np.where(far, hold, 0.0), far & (part > 0)
    p, n = el.points(ob)
    part, along, hold, limb = where(p)
    spine = np.exp(-(p[:, 0] / 0.020) ** 2) * step(0.2, 0.8, n[:, 2]) * step(1.05, 0.90, p[:, 1]) * step(-1.25, -1.0, p[:, 1])
    knob = np.maximum(np.sin(p[:, 1] * 62.0), 0) ** 0.6
    fold = noise(np.stack([p[:, 0] * 2, p[:, 1] * 30, p[:, 2] * 2], 1), 3) * step(0.75, 1.0, p[:, 1]) * step(1.12, 1.0, p[:, 1])
    swell(ob, 0.0015 * fbm(p * 8.0, 2, 4) + 0.013 * spine * knob + 0.0025 * fold)
    fewer(ob, 30000)
    p, n = el.points(ob)
    part, along, hold, limb = where(p)
    slate, cream, ink = (0.060, 0.078, 0.092), (0.62, 0.58, 0.49), (0.018, 0.022, 0.028)
    up = p[:, 2] / np.interp(p[:, 1], [-1.3, -0.65, 0.0, 0.8, 1.2], [0.03, 0.1, 0.145, 0.12, 0.1])
    rgb = mix(cream, slate, step(-0.55, 0.20, up + 0.40 * fbm(p * np.array([4.0, 3.0, 4.0]), 7, 4)))
    d1, d2, own = cells(p * np.array([1.0, 0.7, 1.0]), 0.075, 21)
    rgb = mix(rgb, (0.27, 0.29, 0.29), 0.75 * step(0.42, 0.22, d1 + 0.5 * own) * step(-0.3, 0.3, up))
    rgb = mix(rgb, ink, 0.6 * step(0.10, 0.6, up) * step(0.1, 0.5, fbm(p * 6.0, 14, 3)))
    scar = np.abs(noise(p @ np.array([[3.0, 0.4, 0.2], [2.2, 1.0, 0.3], [0.5, 0.2, 3.0]]), 40))
    rgb = mix(rgb, (0.48, 0.44, 0.41), 0.7 * step(0.016, 0.004, scar) * step(0.0, 0.5, up))         # scars of the ice
    bone = step(0.104, 0.122, p[:, 2]) * step(1.06, 1.10, p[:, 1]) * step(0.085, 0.05, np.abs(p[:, 0]))
    spine = np.exp(-(p[:, 0] / 0.020) ** 2) * step(0.2, 0.8, n[:, 2]) * step(1.05, 0.90, p[:, 1]) * step(-1.25, -1.0, p[:, 1])
    knob = np.maximum(np.sin(p[:, 1] * 62.0), 0) ** 0.6
    rgb = mix(rgb, (0.50, 0.47, 0.40), 0.85 * np.maximum(bone, spine * knob * 0.6))
    eye = np.linalg.norm(np.abs(p) * np.array([1, 0, 0]) + p * np.array([0, 1, 1]) - np.array([0.076, 1.266, 0.076]), axis=1)
    rgb = mix(rgb, (0.006, 0.005, 0.005), step(0.020, 0.015, eye))
    el.paint(ob, rgb, np.clip(0.5 - 0.45 * bone - 0.4 * step(0.02, 0.015, eye), 0, 1), 0.35 + 0.65 * el.open_sky(ob, 0.2, 32))
    marks(ob, np.where(limb, part, 0), along, hold)
    w = el.Leaves()
    for side in (-1, 1):
        for i in range(11):
            a, b = i / 10, (i * 7 % 11) / 10
            root = Vector((side * (0.040 + 0.012 * b), 1.352 - 0.018 * a, 0.014 + 0.034 * b))
            path = [root + Vector((side * 0.17 * t * (0.7 + 0.5 * a), 0.05 * t - 0.12 * t * t, -0.12 * t * t * (0.6 + b))) for t in (0, 0.25, 0.5, 0.75, 1)]
            w.stalk(path, [0.0016, 0.0013, 0.0010, 0.0007, 0.0003], lambda t: (0.55, 0.52, 0.45), lambda t: 0.1, 4)
    hair = w.make("Whiskers")
    marks(hair)
    return [ob, hair]


def veilwing():
    """A leaf-coloured glider: a slight body, four long limbs, and one skin stretched between them all."""
    s = Solid((0, -0.62, -0.10), (0.30, 0.62, 0.14), 0.0040)
    s.tube([(0, 0.560, 0.010, 0.010, 0.010, 0.008), (0, 0.510, 0.018, 0.020, 0.019, 0.016), (0, 0.455, 0.024, 0.035, 0.032, 0.026), (0, 0.405, 0.022, 0.034, 0.030, 0.026), (0, 0.345, 0.014, 0.024, 0.024, 0.024),
            (0, 0.250, 0.006, 0.044, 0.040, 0.038), (0, 0.080, 0.000, 0.054, 0.046, 0.046), (0, -0.140, 0.000, 0.042, 0.038, 0.036), (0, -0.330, 0.000, 0.026, 0.024, 0.022), (0, -0.520, 0.000, 0.010, 0.010, 0.010)][::-1], 0.015, 48)
    s.ball((0.026, 0.462, 0.036), (0.016, 0.017, 0.016), 0.006)
    s.tube([(0.020, 0.400, 0.045, 0.012, 0.012, 0.012), (0.034, 0.350, 0.074, 0.010, 0.006, 0.006), (0.040, 0.290, 0.092, 0.003, 0.003, 0.003)], 0.012, 14)     # crests, laid back
    s.ball((0.052, 0.235, 0.010), (0.034, 0.045, 0.030), 0.03)
    s.ball((0.038, -0.230, 0.002), (0.030, 0.044, 0.026), 0.03)
    ob = meshed(s, "veilwing")
    p, n = el.points(ob)
    swell(ob, 0.0016 * fbm(p * 22.0, 3, 3))
    fewer(ob, 9000)
    p, n = el.points(ob)
    leaf, gold, moss, bark = (0.105, 0.230, 0.045), (0.56, 0.44, 0.10), (0.050, 0.110, 0.030), (0.120, 0.075, 0.035)
    band = step(0.1, 0.6, np.sin(p[:, 1] * 46.0 + 1.6 * fbm(p * 8, 4, 2)))
    rgb = mix(mix(leaf, moss, band), (0.50, 0.48, 0.26), step(0.2, -0.6, n[:, 2]))
    rgb = mix(rgb, bark, 0.8 * step(0.055, 0.09, p[:, 2]))
    eye = np.linalg.norm(np.abs(p) * np.array([1, 0, 0]) + p * np.array([0, 1, 1]) - np.array([0.034, 0.466, 0.040]), axis=1)
    rgb = mix(rgb, (0.55, 0.28, 0.03), step(0.0155, 0.0135, eye))
    rgb = mix(rgb, (0.004, 0.004, 0.004), step(0.0095, 0.0075, eye))
    el.paint(ob, rgb, np.clip(0.42 - 0.4 * step(0.017, 0.013, eye), 0, 1), 0.45 + 0.55 * el.open_sky(ob, 0.10, 32))
    marks(ob)
    out = [ob]
    # The limbs and the long fingers that spread the skin, and the skin itself (right side, then its mirror).
    shoulder, elbow, wrist, tip = (0.055, 0.245, 0.012), (0.330, 0.330, 0.050), (0.600, 0.250, 0.062), (1.040, 0.030, 0.030)
    finger2, finger3 = (0.900, -0.260, 0.020), (0.640, -0.360, 0.016)
    hip, knee, ankle, toe = (0.040, -0.240, 0.002), (0.200, -0.330, 0.030), (0.330, -0.470, 0.020), (0.430, -0.700, 0.004)
    tail = (0.0, -1.060, 0.000)
    for side in (1, -1):
        def m(q):
            return Vector((q[0] * side, q[1], q[2]))
        # The free edge, from the neck round the wing to the tail.
        edge = [(0.030, 0.360, 0.016), (0.190, 0.352, 0.044), elbow, (0.480, 0.318, 0.064), wrist, (0.860, 0.180, 0.052), tip, (0.930, -0.110, 0.030), finger2,
                (0.755, -0.265, 0.026), finger3, (0.520, -0.440, 0.020), toe, (0.250, -0.660, 0.006), (0.130, -0.830, 0.004), tail]
        rim = spline([(*q, 0, 0, 0) for q in edge], 96)[:, :3]
        root = spline([(0.030, 0.340, 0.018, 0, 0, 0), (0.048, 0.220, 0.014, 0, 0, 0), (0.046, 0.000, 0.004, 0, 0, 0), (0.026, -0.300, 0.000, 0, 0, 0), (0.008, -0.560, 0.000, 0, 0, 0), (0.003, -1.030, 0.0, 0, 0, 0)], 96)[:, :3]
        cols = 22
        g = np.empty((96, cols, 3))
        across, along = np.empty((96, cols)), np.empty((96, cols))
        for i in range(96):
            for j in range(cols):
                t = j / (cols - 1)
                q = root[i] * (1 - t) + rim[i] * t
                q = q + np.array([0, 0, 0.050 * math.sin(math.pi * t) * math.sin(math.pi * min(i / 95 * 1.2, 1.0))])
                g[i, j] = (q[0] * side, q[1], q[2])
                across[i, j], along[i, j] = t, i / 95
        skin = sheet("Skin%d" % side, g, cols)
        q = g.reshape(-1, 3)
        t, a = across.ravel(), along.ravel()
        # Veins like a leaf's: a branch from the body to the edge every so often, and a net between them.
        main_v = np.abs(((a * 13.0 + 0.10 * noise(q * 5, 4)) % 1.0) - 0.5) * 2
        small = np.abs(((t * 17.0 + main_v * 1.6 + 0.3 * noise(q * 9, 5)) % 1.0) - 0.5) * 2
        vein = np.maximum(step(0.88, 0.99, main_v), 0.45 * step(0.84, 0.98, small))
        rgb = mix((0.150, 0.300, 0.040), (0.46, 0.42, 0.075), np.clip(step(0.25, 1.0, t) * 0.8 + 0.35 * fbm(q * 3.0, 8, 3), 0, 1))
        rgb = mix(rgb, (0.050, 0.085, 0.020), 0.62 * vein)
        d1, d2, own = cells(q * np.array([1, 1, 0.2]), 0.105, 9)
        rgb = mix(rgb, (0.30, 0.13, 0.035), 0.55 * step(0.30, 0.16, d1 + 0.3 * own) * step(0.2, 0.5, t))          # blotched like an old leaf
        rgb = mix(rgb, (0.23, 0.10, 0.030), 0.7 * step(0.94, 1.0, t))
        el.paint(skin, rgb, 0.98 - 0.35 * vein)
        marks(skin, 1 if side > 0 else 2, t, step(0.0, 0.6, np.abs(q[:, 0])), a * 2 - 1)
        out.append(skin)
        w = el.Leaves()
        bone = lambda t: tuple(mix(bark, (0.21, 0.20, 0.07), np.array([t]))[0])
        for path, r0, r1 in (([shoulder, elbow, wrist], 0.021, 0.013), ([wrist, (0.86, 0.186, 0.054), tip], 0.012, 0.003), ([wrist, (0.78, 0.02, 0.052), finger2], 0.010, 0.003),
                             ([elbow, (0.50, 0.00, 0.066), finger3], 0.010, 0.003), ([hip, knee, ankle], 0.017, 0.010), ([ankle, toe], 0.010, 0.004)):
            line = spline([(*q, 0, 0, 0) for q in path], 14)[:, :3]
            w.stalk([m(q) for q in line], np.linspace(r0, r1, 14), bone, lambda t: 0.35, 7)
        w.stalk([m(q) for q in [(0.0, -0.45, 0.0), (0.0, -0.8, 0.0), tail]], [0.010, 0.006, 0.002], bone, lambda t: 0.35, 6)
        for (c, r) in ((tip, 0.010), (finger2, 0.007), (toe, 0.009)):
            w.bead(m(c), r, (0.05, 0.035, 0.02), 0.0)
        bones = w.make("Bones%d" % side)
        q, _ = el.points(bones)
        marks(bones, 1 if side > 0 else 2, np.clip(np.abs(q[:, 0]) / 1.04, 0, 1), step(0.0, 0.6, np.abs(q[:, 0])))
        out.append(bones)
    return out


def mirewallow():
    """All head and patience: a gate of a mouth, gills like wet moss, and a garden of sedge on its back."""
    s = Solid((0, -1.12, -0.02), (0.66, 1.06, 0.50), STEP)
    s.tube([(0, 0.985, 0.120, 0.150, 0.030, 0.030), (0, 0.900, 0.128, 0.285, 0.060, 0.058), (0, 0.740, 0.140, 0.355, 0.095, 0.090), (0, 0.560, 0.155, 0.325, 0.130, 0.110), (0, 0.380, 0.170, 0.275, 0.150, 0.130),
            (0, 0.120, 0.175, 0.290, 0.165, 0.150), (0, -0.160, 0.172, 0.265, 0.150, 0.140), (0, -0.420, 0.162, 0.180, 0.120, 0.115), (0, -0.640, 0.150, 0.100, 0.110, 0.100)][::-1], 0.04, 50)
    s.tube([(0, -0.560, 0.160, 0.082, 0.120, 0.105), (0, -0.760, 0.150, 0.046, 0.140, 0.105), (0, -0.940, 0.140, 0.024, 0.110, 0.080), (0, -1.080, 0.130, 0.010, 0.040, 0.035)][::-1], 0.05, 26)
    s.ball((0.165, 0.735, 0.235), (0.050, 0.056, 0.040), 0.035)                    # eyes on top, for lying under water
    s.ball((0.200, 0.420, 0.180), (0.110, 0.080, 0.090), 0.07)
    fore = [(0.230, 0.330, 0.120), (0.390, 0.360, 0.085), (0.450, 0.430, 0.022)]
    hind = [(0.170, -0.300, 0.110), (0.350, -0.330, 0.090), (0.430, -0.250, 0.020)]
    for leg in (fore, hind):
        chain(s, [(*leg[0], 0.085, 0.085, 0.075), (*leg[1], 0.066, 0.062, 0.058), (*leg[2], 0.048, 0.052, 0.034)], 0.05, 6)
        for a in (-58, -26, 4, 34, 62):
            r = math.radians(a)
            chain(s, [(*leg[2], 0.030, 0.030, 0.020), (leg[2][0] + 0.105 * math.sin(r) + 0.02, leg[2][1] + 0.105 * math.cos(r), 0.006, 0.016, 0.016, 0.010)], 0.014, 5)
    s.work()
    s.tube([(0, 1.030, 0.112, 0.170, 0.006, 0.006), (0, 0.900, 0.110, 0.330, 0.006, 0.006), (0, 0.720, 0.108, 0.400, 0.005, 0.005), (0, 0.600, 0.120, 0.400, 0.004, 0.004)][::-1], 0.006, 16, cut=True)   # the mouth
    s.ball((0.055, 0.975, 0.150), (0.012, 0.014, 0.008), 0.004, cut=True)
    ob = meshed(s, "mirewallow")
    legs = mirrored([fore, hind])

    def where(p):
        part, along, hold = limb_marks(p, legs, 0.35)
        far = np.abs(p[:, 0]) > np.interp(p[:, 1], [-0.45, -0.16, 0.12, 0.38, 0.56], [0.175, 0.262, 0.29, 0.285, 0.34])
        far &= (p[:, 1] < 0.56) & (p[:, 1] > -0.52)
        return part, along, np.where(far, hold, 0.0), far
    p, n = el.points(ob)
    d1, d2, own = cells(p, 0.062, 5)
    e1, _, own2 = cells(p, 0.026, 6)
    up = step(-0.2, 0.5, n[:, 2])
    wart = up * (0.013 * step(0.50, 0.12, d1) * (own > 0.35) + 0.0045 * step(0.5, 0.15, e1))
    crease = np.minimum(np.abs(noise(p * np.array([3.0, 11.0, 5.0]), 12)) * 6, 1)
    swell(ob, wart - 0.0035 * (1 - crease) + 0.006 * fbm(p * 5.0, 9, 3))
    fewer(ob, 34000)
    p, n = el.points(ob)
    part, along, hold, limb = where(p)
    d1, d2, own = cells(p, 0.062, 5)
    up = step(-0.3, 0.5, n[:, 2])
    peat, olive, clay, ochre = (0.042, 0.034, 0.022), (0.110, 0.112, 0.042), (0.34, 0.28, 0.18), (0.42, 0.25, 0.060)
    rgb = mix(clay, mix(peat, olive, np.clip(0.5 + 0.9 * fbm(p * 4.5, 3, 4), 0, 1)), step(-0.55, 0.1, n[:, 2] + 0.3 * fbm(p * 5, 1, 3)))
    rgb = mix(rgb, ochre, 0.55 * up * step(0.42, 0.10, d1) * (own > 0.35))
    rgb = mix(rgb, (0.085, 0.145, 0.030), 0.6 * step(0.5, 0.9, n[:, 2]) * step(0.0, 0.5, fbm(p * 7, 33, 3)) * step(0.62, 0.4, p[:, 1]))        # algae
    lip = step(0.018, 0.004, np.abs(p[:, 2] - 0.111)) * step(0.60, 0.70, p[:, 1])
    rgb = mix(rgb, (0.40, 0.22, 0.17), 0.6 * lip)
    eye = np.linalg.norm(np.abs(p) * np.array([1, 0, 0]) + p * np.array([0, 1, 1]) - np.array([0.182, 0.750, 0.256]), axis=1)
    rgb = mix(rgb, (0.46, 0.30, 0.035), step(0.036, 0.030, eye))
    rgb = mix(rgb, (0.004, 0.004, 0.004), step(0.030, 0.024, eye) * step(0.009, 0.005, np.abs(p[:, 2] - 0.262)))
    el.paint(ob, rgb, np.clip(0.55 - 0.5 * step(0.036, 0.03, eye), 0, 1), 0.32 + 0.68 * el.open_sky(ob, 0.2, 34))
    marks(ob, np.where(limb, part, 0), along, hold)
    # Gills: six plumes that open under water and hang like wet moss out of it.
    w = el.Leaves()
    rng = el.rng_of("mire")
    for side in (-1, 1):
        for i in range(3):
            root = Vector((side * (0.255 + 0.012 * i), 0.475 - 0.055 * i, 0.215 - 0.022 * i))
            way = Vector((side * 0.72, -0.50 - 0.18 * i, 0.34 - 0.20 * i)).normalized()
            long = 0.30 - 0.03 * i
            line = [root + way * (long * t) + Vector((0, -0.05 * t * t, -0.10 * t * t)) for t in np.linspace(0, 1, 9)]
            red = lambda t: (0.24 + 0.10 * t, 0.045 + 0.03 * t, 0.035)
            w.stalk(line, np.linspace(0.016, 0.004, 9), red, lambda t: 0.6, 6)
            for k in range(1, 9):
                for q in range(6):
                    a = q / 6 * math.tau + k
                    out_dir = (Vector((math.cos(a), 0.3 * math.sin(a), math.sin(a))) + way * 0.6).normalized()
                    r = 0.085 * (1.05 - k / 9) + 0.02
                    w.stalk([line[k], line[k] + out_dir * r * 0.55, line[k] + out_dir * r + Vector((0, 0, -0.02))], [0.0042, 0.0028, 0.0008], red, lambda t: 0.7 + 0.25 * t, 3)
    gills = w.make("Gills", 0.0)
    marks(gills, 0, 0, 0, 0.6)
    # The garden: sedge and moss rooted in the silt it carries.
    w = el.Leaves()
    tree = [q for q, k in zip(p, n) if k[2] > 0.86 and -0.42 < q[1] < 0.46 and abs(q[0]) < 0.21]
    for i in range(190):
        q = tree[rng.randrange(len(tree))]
        tall = rng.uniform(0.05, 0.15) * (1.15 - abs(q[0]) * 2.6)
        a = rng.uniform(0, math.tau)
        dry = rng.random()
        w.blade(Vector(q) - Vector((0, 0, 0.004)), (math.cos(a), math.sin(a), 0), (0, 0, 1), tall, 0.0042, rng.uniform(0.3, 1.0),
                lambda t, j, d=dry: tuple(mix((0.055, 0.110, 0.022), (0.36, 0.31, 0.10), np.array([0.6 * d + 0.35 * t]))[0]), lambda t: 0.8, 4, 0.3)
    garden = w.make("Garden", 0.0)
    marks(garden, 0, 0, 0, 0.8)
    return [ob, gills, garden]


def salt_buckler():
    """A walking dome of fitted plates, white with the salt it wades in, and a spade of a lip to scrape it."""
    s = Solid((0, -1.32, -0.02), (0.68, 1.02, 1.14), STEP)
    s.ball((0, -0.120, 0.560), (0.520, 0.730, 0.480), 0.02)
    s.work()
    s.ball((0, -0.120, 0.080), (0.90, 1.20, 0.300), 0.05, cut=True)
    s.work()
    s.ball((0, -0.120, 0.420), (0.575, 0.790, 0.075), 0.06)                         # the hem of the shell
    s.tube([(0, 0.500, 0.480, 0.210, 0.170, 0.170), (0, 0.660, 0.470, 0.165, 0.140, 0.140), (0, 0.780, 0.450, 0.150, 0.130, 0.125), (0, 0.885, 0.390, 0.128, 0.090, 0.095), (0, 0.955, 0.325, 0.135, 0.050, 0.055), (0, 0.985, 0.285, 0.130, 0.030, 0.030)][::-1], 0.05, 30)
    s.ball((0, 0.760, 0.575), (0.135, 0.135, 0.040), 0.05, (-18, 0, 0))             # a cap of plate on the head
    s.ball((0.105, 0.830, 0.480), (0.030, 0.036, 0.030), 0.03)
    s.tube([(0.120, 0.720, 0.400, 0.030, 0.030, 0.030), (0.175, 0.800, 0.300, 0.024, 0.024, 0.024), (0.165, 0.910, 0.235, 0.012, 0.012, 0.012)], 0.02, 16)    # two pegs that turn the crust
    s.tube([(0, -0.760, 0.430, 0.200, 0.110, 0.110), (0, -0.960, 0.340, 0.185, 0.070, 0.065), (0, -1.150, 0.255, 0.165, 0.042, 0.038), (0, -1.270, 0.210, 0.090, 0.022, 0.020)][::-1], 0.05, 26)
    fore = [(0.300, 0.330, 0.460), (0.330, 0.350, 0.240), (0.330, 0.365, 0.030)]
    hind = [(0.310, -0.480, 0.460), (0.345, -0.500, 0.240), (0.345, -0.480, 0.030)]
    for leg, r in ((fore, 0.108), (hind, 0.124)):
        (x0, y0, z0), (x1, y1, z1), (x2, y2, z2) = leg
        s.tube([(x2, y2, z2, r * 1.10, r * 1.10, r * 1.10), (x1, y1, z1, r * 0.92, r * 0.95, r * 0.95), (x0, y0, z0, r * 1.25, r * 1.35, r * 1.35)], 0.05, 18)
        for a in (-42, 0, 42):
            t = math.radians(a)
            s.ball((x2 + r * 1.02 * math.sin(t), y2 + r * 1.02 * math.cos(t), 0.032), (0.036, 0.034, 0.040), 0.012)
    s.floor(0.0)
    ob = meshed(s, "salt_buckler")
    legs = mirrored([fore, hind])

    def where(p):
        part, along, hold = limb_marks(p, legs, 0.5)
        leg = (p[:, 2] < 0.40) & (np.abs(p[:, 0]) > 0.17) & (p[:, 1] < 0.56) & (p[:, 1] > -0.70)
        return part, along, np.where(leg, hold, 0.0), leg

    def plated(p):
        # Rings of plates, each row turned half a plate from the last.
        q = (p - np.array([0, -0.12, 0.30])) / np.array([0.52, 0.73, 0.70])
        high = np.arctan2(q[:, 2], np.hypot(q[:, 0], q[:, 1]))
        turn = np.arctan2(q[:, 0], q[:, 1])
        row = np.floor(high / 0.170)
        count = np.maximum(np.round(30 * np.cos(np.clip((row + 0.5) * 0.170, 0, 1.45))), 3)
        c = turn / math.tau * count + 0.5 * (row % 2)
        u, v = (c - np.floor(c)) * 2 - 1, (high / 0.170 - row) * 2 - 1
        near = np.maximum(np.maximum(np.abs(u), np.abs(v)), (np.abs(u) + np.abs(v)) * 0.68)
        own = (np.abs(np.sin(row * 12.9898 + np.floor(c) * 78.233)) * 43758.5453) % 1.0
        return near, own
    p, n = el.points(ob)
    shell = step(0.36, 0.43, p[:, 2]) * step(0.60, 0.52, np.hypot(p[:, 0] * 1.35, p[:, 1] + 0.12) / 1.35) * step(0.66, 0.56, p[:, 1]) * step(-0.90, -0.80, p[:, 1])
    near, own = plated(p)
    bump = step(1.0, 0.86, near) * (0.70 + 0.30 * (1 - near ** 2)) + 0.35 * step(0.30, 0.10, near)
    tail = step(-0.84, -0.92, p[:, 1])
    th, te, town = scales(-p[:, 1], p[:, 0], 0.070, 0.085, 4)
    hide = np.minimum(np.abs(noise(p * 17.0, 7)) * 5, 1)
    swell(ob, shell * 0.021 * (bump - 0.5) + tail * step(-0.1, 0.4, n[:, 2]) * 0.012 * th - (1 - shell) * (1 - tail) * 0.004 * (1 - hide) + 0.002 * fbm(p * 14, 5, 3))
    fewer(ob, 38000)
    p, n = el.points(ob)
    part, along, hold, leg = where(p)
    shell = step(0.36, 0.43, p[:, 2]) * step(0.60, 0.52, np.hypot(p[:, 0] * 1.35, p[:, 1] + 0.12) / 1.35) * step(0.66, 0.56, p[:, 1]) * step(-0.90, -0.80, p[:, 1])
    near, own = plated(p)
    horn, rose, grey, salt = (0.30, 0.215, 0.140), (0.40, 0.215, 0.165), (0.150, 0.125, 0.105), (0.86, 0.84, 0.80)
    rgb = mix(grey, mix(horn, rose, np.clip(own + 0.4 * fbm(p * 4, 8, 3), 0, 1)), np.maximum(shell, 0.4 * step(-0.86, -0.95, p[:, 1])))
    rgb = mix(rgb, (0.060, 0.045, 0.036), 0.75 * shell * step(0.86, 0.98, near))
    # Salt lies where brine dried: in the joints, on what faces up, and in a line where it wades.
    white = np.clip(1.1 * step(0.15, 0.85, n[:, 2] + 0.55 * fbm(p * 7, 15, 4)) * shell * (0.45 + 0.55 * step(0.75, 0.95, near)) + 0.9 * step(0.26, 0.10, p[:, 2] + 0.05 * fbm(p * 9, 2, 3)) + 0.5 * shell * step(0.1, 0.6, fbm(p * 10, 44, 3)), 0, 1)
    rgb = mix(rgb, salt, 0.85 * white)
    eye = np.linalg.norm(np.abs(p) * np.array([1, 0, 0]) + p * np.array([0, 1, 1]) - np.array([0.130, 0.838, 0.486]), axis=1)
    rgb = mix(rgb, (0.010, 0.007, 0.005), step(0.024, 0.019, eye))
    rgb = mix(rgb, (0.44, 0.38, 0.30), 0.7 * step(0.93, 0.98, p[:, 1]))
    el.paint(ob, rgb, np.where(shell > 0.5, 0.0, 0.16), 0.30 + 0.70 * el.open_sky(ob, 0.3, 36, True))
    marks(ob, np.where(leg, part, 0), along, hold)
    return [ob]


def gloamstrider():
    """White, blind and careful: a small jointed body slung between ten long legs, and two feelers longer still."""
    s = Solid((0, -0.62, 0.30), (0.24, 0.62, 0.80), 0.0050)
    s.tube([(0, 0.440, 0.545, 0.030, 0.026, 0.026), (0, 0.380, 0.555, 0.070, 0.056, 0.052), (0, 0.280, 0.570, 0.088, 0.072, 0.064), (0, 0.195, 0.575, 0.070, 0.056, 0.052), (0, 0.100, 0.580, 0.092, 0.078, 0.066), (0, 0.010, 0.580, 0.074, 0.062, 0.054),
            (0, -0.085, 0.578, 0.088, 0.076, 0.064), (0, -0.175, 0.572, 0.066, 0.056, 0.050), (0, -0.270, 0.562, 0.072, 0.062, 0.054), (0, -0.370, 0.545, 0.042, 0.038, 0.034), (0, -0.470, 0.520, 0.018, 0.018, 0.016)][::-1], 0.02, 64)
    s.tube([(0.030, 0.420, 0.520, 0.014, 0.014, 0.014), (0.042, 0.480, 0.480, 0.011, 0.011, 0.011), (0.026, 0.525, 0.440, 0.004, 0.004, 0.004)], 0.012, 12)     # combs at the mouth
    for y in (0.300, 0.195, 0.090, -0.020, -0.135):
        s.ball((0.082, y, 0.545), (0.032, 0.030, 0.028), 0.02)
    ob = meshed(s, "gloamstrider")
    p, n = el.points(ob)
    plates = np.maximum(np.sin((p[:, 1] + 0.12 * p[:, 0] ** 2) * 66.0), 0) ** 0.5
    swell(ob, step(-0.1, 0.4, n[:, 2]) * 0.0055 * plates + 0.0022 * fbm(p * 16, 3, 3))
    fewer(ob, 13000)
    p, n = el.points(ob)
    bone, rose, amber = (0.74, 0.69, 0.60), (0.58, 0.33, 0.29), (0.42, 0.28, 0.13)
    plates = np.maximum(np.sin((p[:, 1] + 0.12 * p[:, 0] ** 2) * 66.0), 0) ** 0.5
    rgb = mix(rose, bone, np.clip(0.35 + 0.6 * plates + 0.3 * fbm(p * 7, 5, 3), 0, 1))
    rgb = mix(rgb, amber, 0.6 * step(0.50, 0.42, p[:, 2]) + 0.35 * step(-0.38, -0.46, p[:, 1]))
    el.paint(ob, rgb, 0.40 + 0.35 * (1 - plates), 0.45 + 0.55 * el.open_sky(ob, 0.12, 32))
    marks(ob)
    out = [ob]
    k = 0
    for i, y in enumerate((0.300, 0.195, 0.090, -0.020, -0.135)):
        for side in (1, -1):
            k += 1
            lean = (0.62, 0.34, 0.04, -0.30, -0.66)[i]
            hip = Vector((side * 0.095, y, 0.545))
            knee = Vector((side * (0.44 - 0.05 * abs(lean)), y + lean * 0.50, 0.90 - 0.03 * abs(lean)))
            shin = Vector((side * (0.80 - 0.13 * abs(lean)), y + lean * 0.95, 0.40))
            foot = Vector((side * (0.98 - 0.17 * abs(lean)), y + lean * 1.20, 0.0))
            line = [Vector(q[:3]) for q in spline([(*hip, 0, 0, 0), (*hip.lerp(knee, 0.55), 0, 0, 0), (*knee, 0, 0, 0), (*knee.lerp(shin, 0.5), 0, 0, 0), (*shin, 0, 0, 0), (*foot, 0, 0, 0)], 40)]
            t = np.linspace(0, 1, 40)
            radii = 0.0215 * (1 - 0.66 * t) + 0.0075 * np.exp(-((t - 0.36) / 0.022) ** 2) + 0.0070 * np.exp(-((t - 0.70) / 0.020) ** 2) - 0.004 * np.exp(-((t - 0.05) / 0.03) ** 2)
            radii[-1] = 0.0035
            w = el.Leaves()
            w.stalk(line, radii, lambda t: tuple(mix(mix(bone, rose, np.array([math.exp(-((t - 0.36) / 0.05) ** 2) + math.exp(-((t - 0.70) / 0.045) ** 2)]).clip(0, 1) * 0.8), amber, np.array([max(0.0, t - 0.78) * 3.2]))[0]), lambda t: 0.45, 9)
            for q in range(9):             # stiff hairs that feel for the rock
                at = 12 + q * 3
                d = Vector((side * 0.5, math.sin(q * 2.1), math.cos(q * 1.7))).normalized()
                w.stalk([line[at], line[at] + d * 0.05], [0.0012, 0.0003], lambda t: (0.55, 0.48, 0.36), lambda t: 0.3, 3)
            leg = w.make("Leg%d" % k, 0.0)
            q, _ = el.points(leg)
            _, along, _ = limb_marks(q, [[tuple(v) for v in line[::3] + [line[-1]]]], 0.1)
            marks(leg, k, along, 1.0)
            out.append(leg)
    for side in (1, -1):
        k += 1
        line = [Vector(q[:3]) for q in spline([(side * 0.045, 0.400, 0.575, 0, 0, 0), (side * 0.16, 0.62, 0.80, 0, 0, 0), (side * 0.30, 0.98, 0.78, 0, 0, 0), (side * 0.40, 1.36, 0.42, 0, 0, 0), (side * 0.42, 1.60, 0.10, 0, 0, 0)], 40)]
        w = el.Leaves()
        w.stalk(line, np.linspace(0.0115, 0.0018, 40), lambda t: tuple(mix(bone, amber, np.array([t * 0.8]))[0]), lambda t: 0.45, 7)
        feeler = w.make("Feeler%d" % side, 0.0)
        q, _ = el.points(feeler)
        _, along, _ = limb_marks(q, [[tuple(v) for v in line[::3] + [line[-1]]]], 0.1)
        marks(feeler, k, along, 1.0)
        out.append(feeler)
    return out


def skerryback():
    """An island by accident: broad, slow, crusted with shell and weed, with a mouth like a harbour."""
    s = Solid((0, -1.14, -0.34), (1.12, 1.06, 0.36), 0.0090)
    s.tube([(0, 0.985, -0.030, 0.230, 0.040, 0.070), (0, 0.880, -0.020, 0.370, 0.085, 0.130), (0, 0.660, 0.000, 0.455, 0.140, 0.190), (0, 0.360, 0.010, 0.490, 0.185, 0.215), (0, 0.040, 0.010, 0.455, 0.190, 0.205),
            (0, -0.300, 0.000, 0.330, 0.150, 0.165), (0, -0.620, -0.010, 0.185, 0.095, 0.110), (0, -0.860, -0.012, 0.090, 0.050, 0.055), (0, -0.980, -0.012, 0.050, 0.030, 0.030)][::-1], 0.05, 48)
    s.ball((0.10, 0.18, 0.150), (0.20, 0.27, 0.075), 0.09)
    s.ball((0.05, -0.18, 0.130), (0.12, 0.19, 0.065), 0.08)
    s.ball((0.20, 0.52, 0.110), (0.13, 0.16, 0.060), 0.08)
    s.ball((0, 0.72, 0.120), (0.055, 0.075, 0.036), 0.04)                           # the blowhole's rim
    s.ball((0.395, 0.700, -0.020), (0.040, 0.050, 0.040), 0.04)
    fin = [(0.400, 0.420, -0.110), (0.700, 0.260, -0.170), (1.020, 0.010, -0.190)]
    fluke = [(0.030, -0.940, -0.012), (0.260, -1.010, -0.012), (0.500, -1.080, -0.006)]
    chain(s, [(*fin[0], 0.10, 0.150, 0.060), (*fin[1], 0.13, 0.125, 0.030), (*fin[2], 0.080, 0.070, 0.012)], 0.06, 8)
    chain(s, [(*fluke[0], 0.070, 0.085, 0.030), (*fluke[1], 0.11, 0.075, 0.016), (*fluke[2], 0.07, 0.034, 0.007)], 0.04, 8)
    s.work()
    s.tube([(0, 1.060, -0.062, 0.260, 0.012, 0.012), (0, 0.880, -0.060, 0.430, 0.011, 0.011), (0, 0.680, -0.040, 0.520, 0.008, 0.008), (0, 0.560, -0.020, 0.530, 0.006, 0.006)][::-1], 0.010, 18, cut=True)
    s.ball((0, 0.725, 0.165), (0.016, 0.040, 0.030), 0.006, cut=True)
    ob = meshed(s, "skerryback")
    limbs = mirrored([fin, fluke])

    def where(p):
        part, along, hold = limb_marks(p, limbs, 0.35)
        far = np.abs(p[:, 0]) > np.interp(p[:, 1], [-1.0, -0.86, -0.62, -0.3, 0.04, 0.36, 0.66], [0.04, 0.095, 0.19, 0.335, 0.46, 0.485, 0.47])
        return part, along, np.where(far, hold, 0.0), far & (part > 0)

    def crusted(p, n):
        return step(-0.02, 0.09, p[:, 2] + 0.09 * fbm(p * 4.0, 6, 4)) * step(0.1, 0.55, n[:, 2] + 0.25 * fbm(p * 6, 3, 3)) * step(0.98, 0.84, p[:, 1]) * step(-0.75, -0.45, p[:, 1])
    p, n = el.points(ob)
    crust = crusted(p, n)
    d1, d2, own = cells(p, 0.036, 9)
    e1, e2, own2 = cells(p, 0.090, 10)
    cone = np.clip(1 - d1 / 0.62, 0, 1) ** 0.7 - 0.8 * step(0.20, 0.06, d1)          # barnacles, open at the top
    ledge = np.abs(noise(p * np.array([5.0, 5.0, 14.0]), 31))
    pleat = step(-0.05, -0.13, p[:, 2]) * step(0.2, 0.55, p[:, 1]) * np.sin(p[:, 0] * 150.0)
    swell(ob, crust * (0.020 * np.maximum(fbm(p * 5.0, 21, 5), -0.2) + 0.012 * cone * (own > 0.35) + 0.018 * step(0.5, 0.2, e1) * (own2 > 0.6) + 0.008 * ledge) + 0.004 * pleat + 0.004 * fbm(p * 6, 2, 4))
    fewer(ob, 60000)
    p, n = el.points(ob)
    part, along, hold, limb = where(p)
    crust = crusted(p, n)
    d1, d2, own = cells(p, 0.036, 9)
    deep, grey, shell, lichen, weed, guano = (0.030, 0.045, 0.052), (0.115, 0.130, 0.128), (0.52, 0.47, 0.38), (0.36, 0.25, 0.075), (0.060, 0.085, 0.026), (0.80, 0.78, 0.72)
    rgb = mix(grey, deep, np.clip(0.55 + 0.8 * fbm(p * 3.5, 4, 4), 0, 1))
    rgb = mix(rgb, (0.30, 0.31, 0.29), 0.5 * step(-0.08, -0.2, p[:, 2]) * np.where(limb, 0, 1))
    rock = mix((0.150, 0.135, 0.112), (0.31, 0.275, 0.215), np.clip(0.5 + 0.9 * fbm(p * 11, 51, 4), 0, 1))
    rgb = mix(rgb, rock, 0.9 * crust)
    rgb = mix(rgb, shell, crust * 0.8 * step(0.50, 0.25, d1) * (own > 0.35))
    rgb = mix(rgb, (0.035, 0.030, 0.026), crust * 0.8 * step(0.16, 0.08, d1) * (own > 0.35))
    rgb = mix(rgb, weed, 0.85 * step(0.10, 0.02, np.abs(p[:, 2] - 0.045 - 0.04 * fbm(p * 5, 61, 3))) * step(0.0, 0.35, fbm(p * 9, 62, 3) + 0.35) * step(-0.8, -0.5, p[:, 1]) * np.where(limb, 0, 1))
    rgb = mix(rgb, lichen, 0.65 * crust * step(0.15, 0.45, fbm(p * 6, 71, 4)) * step(0.12, 0.18, p[:, 2]))
    rgb = mix(rgb, guano, 0.75 * crust * step(0.18, 0.5, fbm(p * 13, 81, 3)) * step(0.17, 0.215, p[:, 2]))
    comb = step(0.030, 0.006, np.abs(p[:, 2] + 0.060)) * step(0.66, 0.74, p[:, 1])
    rgb = mix(rgb, (0.36, 0.31, 0.20), 0.6 * comb)
    eye = np.linalg.norm(np.abs(p) * np.array([1, 0, 0]) + p * np.array([0, 1, 1]) - np.array([0.432, 0.704, -0.016]), axis=1)
    rgb = mix(rgb, (0.008, 0.008, 0.010), step(0.022, 0.016, eye))
    el.paint(ob, rgb, np.clip(0.5 - 0.5 * crust, 0, 1), 0.32 + 0.68 * el.open_sky(ob, 0.24, 34))
    marks(ob, np.where(limb, part, 0), along, hold)
    # Weed: long straps rooted at the waterline, that spread when it floats.
    w = el.Leaves()
    rng = el.rng_of("skerry")
    rim = [(q, k) for q, k, c in zip(p, n, crust) if 0.0 < q[2] < 0.12 and c > 0.25 and -0.5 < q[1] < 0.72]
    for i in range(170):
        q, k = rim[rng.randrange(len(rim))]
        out_dir = Vector((k[0], k[1] - 0.35, 0.0))
        if out_dir.length < 0.05:
            continue
        tone = rng.random()
        w.blade(q, out_dir, (k[0] * 0.8, k[1] * 0.8 - 0.3, 0.30), rng.uniform(0.05, 0.15), rng.uniform(0.004, 0.009), rng.uniform(0.9, 1.6),
                lambda t, j, d=tone: tuple(mix((0.050, 0.062, 0.018), (0.20, 0.125, 0.030), np.array([d]))[0] * (0.8 + 0.5 * t)), lambda t: 0.75, 5, 0.15)
    straps = w.make("Weed", 0.0)
    marks(straps, 0, 0, 0, 0.9)
    return [ob, straps]


def cave_mouth():
    """A hole under a ledge of old limestone: where the gloamstrider comes out, and everything else keeps clear."""
    s = Solid((0, -1.05, -0.12), (1.10, 1.05, 0.95), 0.0110)
    s.ball((0, -0.28, 0.10), (0.98, 0.72, 0.62), 0.05)
    s.ball((-0.40, -0.02, 0.20), (0.46, 0.46, 0.44), 0.12, (0, 8, 20))
    s.ball((0.44, 0.02, 0.14), (0.44, 0.50, 0.40), 0.12, (0, -10, -18))
    s.ball((0.05, 0.16, 0.55), (0.54, 0.40, 0.13), 0.08, (-8, 4, 0))                # the ledge over it
    s.ball((0.62, 0.52, 0.02), (0.17, 0.15, 0.14), 0.03, (10, 30, 20))              # blocks fallen from it
    s.ball((-0.58, 0.60, 0.00), (0.13, 0.18, 0.12), 0.03, (0, 12, 50))
    s.ball((-0.33, 0.74, -0.02), (0.08, 0.07, 0.07), 0.02, (20, 12, 10))
    s.work()
    s.tube([(-0.10, -0.62, 0.02, 0.18, 0.14, 0.12), (0.02, -0.25, 0.08, 0.26, 0.20, 0.18), (0.02, 0.15, 0.13, 0.33, 0.27, 0.24), (0.0, 0.75, 0.15, 0.40, 0.32, 0.30)], 0.05, 20, cut=True)
    s.floor(-0.10)
    ob = meshed(s, "cave_mouth")
    p, n = el.points(ob)
    beds = p[:, 2] + 0.10 * p[:, 0] + 0.06 * fbm(p * 2.0, 3, 3)
    ledge = np.abs(((beds * 9.0) % 1.0) - 0.5) * 2
    swell(ob, 0.045 * fbm(p * 3.0, 6, 5) + 0.026 * step(0.15, 0.6, ledge) * np.clip(1 - np.abs(n[:, 2]), 0, 1) - 0.03 * step(0.02, 0.0, np.abs(noise(p * 4.0, 12))))
    fewer(ob, 15000)
    p, n = el.points(ob)
    beds = p[:, 2] + 0.10 * p[:, 0] + 0.06 * fbm(p * 2.0, 3, 3)
    rgb = mix((0.27, 0.235, 0.185), (0.40, 0.36, 0.29), np.clip(0.5 + 0.7 * np.sin(beds * 57.0) * 0.5 + 0.6 * fbm(p * 6, 9, 4), 0, 1))
    rgb = mix(rgb, (0.085, 0.080, 0.070), 0.6 * step(0.1, 0.5, fbm(p * np.array([7.0, 7.0, 1.5]), 14, 3)) * step(0.5, 0.0, n[:, 2]))      # streaked by water
    rgb = mix(rgb, (0.075, 0.100, 0.035), 0.55 * step(0.6, 0.9, n[:, 2] + 0.3 * fbm(p * 8, 15, 3)))
    inside = step(0.50, 0.10, p[:, 1]) * step(0.36, 0.26, np.abs(p[:, 0] - 0.02)) * step(0.42, 0.33, p[:, 2])
    el.paint(ob, rgb, 0.05, (0.16 + 0.84 * el.open_sky(ob, 0.7, 48, True)) * (1 - 0.90 * inside * step(0.45, 0.05, p[:, 1])))
    marks(ob)
    return [ob]


def bones():
    """What is left of one of them after a long time: a back, ribs that stand out of the ground, a skull."""
    rng = el.rng_of("bones")
    s = Solid((0, -1.06, -0.03), (0.12, 0.64, 0.11), 0.0062)
    line = [Vector((0.0, 0.60 - i * 0.056, 0.022 - 0.0009 * i)) for i in range(29)]
    for i, q in enumerate(line):
        r = 0.026 * (1.0 - 0.66 * max(0.0, (i - 10) / 18.0))
        s.ball(q, (r, 0.020, r), 0.006)
        s.ball(q + Vector((0, -0.010, r * 1.5)), (r * 0.30, 0.012, r * 0.95), 0.010)
        s.ball(q, (r * 1.9, 0.009, r * 0.34), 0.010)
    s.tube([(q.x, q.y, q.z, 0.011, 0.009, 0.009) for q in line][::-1], 0.006, 60)
    back = meshed(s, "back")
    fewer(back, 6000)
    s = Solid((0, 0.58, -0.03), (0.16, 1.02, 0.13), 0.0050)
    s.tube([(0.060, 0.690, 0.030, 0.016, 0.016, 0.016), (0.112, 0.760, 0.022, 0.010, 0.012, 0.012), (0.062, 0.880, 0.022, 0.012, 0.012, 0.012)], 0.02, 12)     # the arches of the cheeks
    s.tube([(0, 0.985, 0.024, 0.026, 0.020, 0.020), (0, 0.900, 0.034, 0.050, 0.034, 0.034), (0, 0.800, 0.048, 0.078, 0.052, 0.050), (0, 0.700, 0.046, 0.092, 0.060, 0.056), (0, 0.640, 0.036, 0.052, 0.040, 0.040)][::-1], 0.02, 16)
    s.work()
    s.ball((0.066, 0.790, 0.070), (0.036, 0.046, 0.034), 0.008, cut=True)
    s.ball((0.018, 0.955, 0.048), (0.012, 0.030, 0.012), 0.004, cut=True)
    skull = meshed(s, "skull")
    fewer(skull, 4000)
    ob = el.join([skull, back], "bones")
    p, n = el.points(ob)
    rgb = mix((0.60, 0.54, 0.42), (0.30, 0.245, 0.17), np.clip(0.4 + 0.8 * fbm(p * 14, 3, 4) + step(0.03, -0.01, p[:, 2]), 0, 1))
    el.paint(ob, rgb, 0.02, 0.3 + 0.7 * el.open_sky(ob, 0.08, 30, True))
    marks(ob)
    w = el.Leaves()
    pale = lambda t: tuple(mix((0.58, 0.52, 0.41), (0.33, 0.27, 0.19), np.array([0.9 * abs(t - 0.45)]))[0])
    for i in range(2, 14):                # it lies on its back: the cage stands open
        for side in (-1, 1):
            if rng.random() < 0.15:
                continue
            q, wide = line[i], 0.125 * math.sin(math.pi * (i + 0.5) / 15.5) + 0.035
            whole = rng.uniform(0.60, 1.0)
            path = [q + Vector((side * wide * math.sin(a), -0.05 * a, wide * 0.95 * (1 - math.cos(a)))) for a in np.linspace(0.0, 2.3 * whole, 11)]
            w.stalk(path, np.linspace(0.0105, 0.0040, 11), pale, lambda t: 0.02, 7)
    ribs = w.make("Ribs", 0.0)
    marks(ribs)
    return [ob, ribs]


KINDS = {f.__name__: f for f in (furrowback, trenchweaver, floewinder, veilwing, mirewallow, salt_buckler, gloamstrider, skerryback, cave_mouth, bones)}


# --- Out ------------------------------------------------------------------------------------------------

def look(ob, folder):
    """Its shape, from three sides (Workbench, the painted colours)."""
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_WORKBENCH'
    sh = scene.display.shading
    sh.light, sh.color_type, sh.show_cavity, sh.cavity_type, sh.show_shadows = 'STUDIO', 'VERTEX', True, 'BOTH', True
    scene.render.resolution_x, scene.render.resolution_y = 1100, 620
    scene.view_settings.view_transform = 'Standard'
    scene.world = scene.world or bpy.data.worlds.new("World")
    # Workbench shows the attribute as it is: the square root, near enough to what a screen would.
    p, _ = el.points(ob)
    lo, hi = p.min(0), p.max(0)
    mid, big = Vector((lo + hi) / 2), float(np.linalg.norm(hi - lo))
    cam = bpy.data.objects.new("Look", bpy.data.cameras.new("Look"))
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.data.clip_end = big * 20
    cam.data.lens = 60
    for name, way, far in (("side", (1.0, 0.45, 0.42), 1.28), ("front", (0.42, 1.0, 0.30), 1.05), ("above", (0.25, 0.02, 1.0), 1.45)):
        v = Vector(way).normalized()
        cam.location = mid + v * big * far
        cam.rotation_euler = (-v).to_track_quat('-Z', 'Y').to_euler()
        scene.render.filepath = os.path.join(folder, "%s_%s.png" % (ob.name, name))
        bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam)


def build(name, folder=None):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    obs = KINDS[name]()
    ob = el.join(obs, name)
    metres, units = LENGTH[name]
    p, _ = el.points(ob)
    el.put(ob, p * (metres / units))
    tris = sum(len(f.vertices) - 2 for f in ob.data.polygons)
    p, _ = el.points(ob)
    print("BEAST %s: %d triangles, %s to %s m" % (name, tris, np.round(p.min(0), 1).tolist(), np.round(p.max(0), 1).tolist()))
    if folder:
        look(ob, folder)
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, name + ".blend"), compress=True)
    el.only(ob)
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, name + ".glb"), export_format='GLB', use_selection=True, export_yup=True, export_materials='NONE',
                              export_vertex_color='NAME', export_vertex_color_name="Col", export_all_vertex_colors=False, export_normals=True,
                              export_texcoords=True, export_skins=False, export_animations=False, export_extras=False)


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    folder = next((a.split("=", 1)[1] for a in args if a.startswith("--look=")), None)
    for kind in [a for a in args if not a.startswith("--")] or list(KINDS):
        build(kind, folder)
