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
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
import early_life as el  # noqa: E402
from early_animals import Solid, spline  # noqa: E402
from early_life import fbm, mix, noise, step  # noqa: E402

OUT = os.path.normpath(os.path.join(HERE, "..", "legends"))
STEP = 0.0075

# True length (metres) of each, and the units it is built in.
LENGTH = {"furrowback": (136.0, 2.04), "trenchweaver": (184.0, 3.30), "floewinder": (112.0, 2.72), "veilwing": (28.0, 2.10),
          "mirewallow": (52.0, 2.10), "ornadon": (48.0, 2.72), "gloamstrider": (22.0, 2.40), "beyunga": (232.0, 2.182),
          "rimbore": (74.0, 2.12), "cave_mouth": (16.0, 2.0), "bones": (10.0, 2.0)}      # (bones are laid down at the length of whose they were)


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


def cup(w, root, normal, radius, height, base, lip, sides=12, pleated=False):
    """A hollow rim with a fluted wall, a worn lip, and shadow down inside."""
    up = Vector(normal).normalized()
    x = up.orthogonal().normalized()
    y = up.cross(x)
    verts, faces, colors = [], [], []
    profile = [(1.2, -0.3, base), (0.84, 0.75, base)]
    if pleated:   # the sand swimmer's flues fold back in pleats
        profile = [(1.72, -0.52, base)]
        for i in range(4):
            profile.extend([(1.5 - 0.18 * i, i * 0.21, (0.41, 0.21, 0.075)), (1.1 - 0.13 * i, i * 0.21 + 0.07, base)])
    profile.extend([(0.89, 1, lip), (0.60, 1, lip), (0.48, 0.55, (0.029, 0.014, 0.016))])
    for level, (r, h, colour) in enumerate(profile):
        for i in range(sides):
            a = math.tau * i / sides
            radial = x * math.cos(a) + y * math.sin(a)
            verts.append(Vector(root) + radial * radius * r * (1 - 0.10 * (i % 2)) + up * height * h)
            colors.append(colour)
            if level:
                j = level * sides + i
                k = level * sides + (i + 1) % sides
                faces.append((j - sides, k - sides, k, j))
    faces.append(tuple(range(len(verts) - sides, len(verts))))
    w.add(verts, faces, lambda i: colors[i], 0.2)


# --- The nine ---------------------------------------------------------------------------------------------

# The furrowback's hull from tail to lip: (y, half width, height of the middle, half height).
FURROW_HULL = ((-1.06, 0.004, 0.066, 0.004), (-0.92, 0.036, 0.078, 0.034), (-0.72, 0.082, 0.098, 0.074), (-0.45, 0.140, 0.124, 0.122),
               (-0.15, 0.184, 0.146, 0.162), (0.20, 0.205, 0.160, 0.182), (0.55, 0.206, 0.170, 0.186), (0.74, 0.220, 0.180, 0.186), (0.84, 0.251, 0.192, 0.181), (0.92, 0.288, 0.200, 0.176))
# (the last rows flare it into an oval mouth, half again as wide as it is tall)
# Its four pairs of fins: where each is rooted along it, and how long it is.
FURROW_FINS = ((0.50, 0.37), (0.22, 0.39), (-0.07, 0.36), (-0.35, 0.30))


def furrowback():
    """A swimmer in sand with no eyes: a mouth as wide as itself ringed with teeth, shield plates no spear gets
    through, four pairs of ribbed fins to haul itself along, and a row of horned chimneys to breathe by."""
    hy, hw, hz, hh = np.array(FURROW_HULL).T
    lip = float(hy[-1])
    sand, rust, umber, pale = (0.64, 0.37, 0.15), (0.46, 0.21, 0.072), (0.16, 0.075, 0.032), (0.86, 0.65, 0.38)
    rng = el.rng_of("furrowback")

    def around(y, a, out=0.0, lift=0.0):
        """A point on the hull at y, a radians round from the top, `out` proud of it."""
        w, z, h = np.interp(y, hy, hw), np.interp(y, hy, hz), np.interp(y, hy, hh)
        return Vector(((w + out) * math.sin(a), y, z + (h + out) * math.cos(a) + lift))

    def tone(base, k):
        return tuple(mix(base, rust if k < 0 else pale, np.array([abs(k)]))[0])

    out = []

    # The hull under the plates, the lip turned inward, and the throat going back into the dark.
    w = el.Leaves()
    sides = 64
    rings = [(y, 1.0, 0.0, mix(umber, rust, 0.35)) for y in np.linspace(-1.06, lip, 70)]
    rings += [(lip + 0.016, 0.955, 0.0, rust), (lip + 0.020, 0.885, 0.0, pale), (lip + 0.004, 0.815, 0.0, sand)]
    for i in range(1, 22):      # the gullet, ribbed ring by ring
        t = i / 21
        rings.append((lip - 0.66 * t, 0.815 - 0.55 * t - 0.075 * (i % 2), -0.02 * t,
                      tuple(mix((0.125, 0.045, 0.022), (0.004, 0.002, 0.002), float(step(0.0, 0.75, t))) * (1.0 - 0.45 * (i % 2)))))
    verts, faces, colors = [], [], []
    for r, (y, scale, drop, colour) in enumerate(rings):
        cy = min(float(y), lip)
        width, mid, high = np.interp(cy, hy, hw), np.interp(cy, hy, hz), np.interp(cy, hy, hh)
        for k in range(sides):
            a = math.tau * k / sides
            crease = 1.0 - (0.055 * (k % 2) if r > 72 else 0.0)
            verts.append((width * scale * crease * math.sin(a), float(y), mid + drop + high * scale * crease * math.cos(a)))
            colors.append(tuple(colour))
            if r:
                j, m = (r - 1) * sides + k, (r - 1) * sides + (k + 1) % sides
                faces.append((j, m, m + sides, j + sides))
    faces.append(tuple(range(len(verts) - sides, len(verts))))
    w.add(verts, faces, lambda i: colors[i], 0.05)
    hull = w.make("Hull")
    marks(hull)
    out.append(hull)

    # The armour: rows of thick shields, each lying over the one behind, a keel down it and a pale worn edge.
    w = el.Leaves()

    def plate(y, a, wide, long, rise, base, point=1.0):
        """Its root at y and angle a, `wide` radians to each side, reaching `long` back toward the tail."""
        us, vs = 9, 7
        verts, faces, colors = [], [], []
        shade = rng.uniform(-0.75, 0.45)
        for layer in (1, 0):      # the face, then the underside
            for i in range(vs):
                v = i / (vs - 1)
                for j in range(us):
                    u = j / (us - 1) * 2 - 1
                    broad = wide * (1.0 - 0.20 * v ** 3)
                    back = long * v * (1.0 - 0.42 * point * abs(u) ** 1.7)
                    keel = 0.0075 * math.exp(-(u / 0.2) ** 2) * math.sin(math.pi * min(v * 0.85 + 0.1, 1.0))
                    crown = 0.007 * (1.0 - u * u)
                    high = 0.006 + rise * v ** 1.3 + crown + keel if layer else -0.008 + rise * v ** 1.3 * 0.35
                    verts.append(around(y - back, a + u * broad, high))
                    edge = max(float(step(0.66, 0.98, np.array([v]))[0]), float(step(0.74, 1.0, np.array([abs(u)]))[0]))
                    c = mix(base, umber, 0.40 * (1.0 - float(step(0.0, 0.42, np.array([v]))[0])))
                    c = mix(c, rust if shade < 0 else pale, abs(shade) * 0.55)
                    if not layer:
                        c = mix(c, umber, 0.6)
                    grain = 0.86 + 0.28 * abs(math.sin(u * 17.0 + shade * 40.0) * math.sin(u * 5.3 + v * 2.0))
                    c = c * grain
                    colors.append(tuple(mix(c, pale, 0.8 * edge * layer)))
            start = len(verts) - us * vs
            for i in range(1, vs):
                for j in range(1, us):
                    q = start + i * us + j
                    f = (q - us - 1, q - us, q, q - 1)
                    faces.append(f[::-1] if layer else f)
        rim = [i * us for i in range(vs)] + [(vs - 1) * us + j for j in range(1, us)] + [i * us + us - 1 for i in range(vs - 2, -1, -1)]
        for p, q in zip(rim[:-1], rim[1:]):
            faces.append((q, p, p + us * vs, q + us * vs))
        w.add(verts, faces, lambda i: colors[i], 0.02)

    y, row = -0.93, 0      # from the tail forward, so each row lies over the last
    while y < lip - 0.03:
        girth = float(np.interp(y, hy, hw))
        long = 0.070 + 0.68 * girth
        count = 10
        for k in range(count):
            a = (k + 0.5 * (row % 2) - count / 2 + 0.25) / count * 4.6
            plate(y + rng.uniform(-0.008, 0.008), a, 0.285, long * rng.uniform(0.94, 1.06), 0.016 + 0.15 * girth, sand)
        y += long * 0.50
        row += 1
    # The collar: a last ring of hooked plates round the mouth, their points reaching past the lip.
    for k in range(17):
        a = math.tau * k / 17
        plate(lip + 0.002, a, 0.22, 0.17, 0.026, sand, 1.5)
        # ..and drawn out into a flat, three-edged point that overhangs the mouth and turns in.
        for off, far, size in ((0.0, 0.092, 1.0), (math.pi / 17, 0.052, 0.62)):
            at = a + off
            span = 0.125 * size
            verts = [around(lip - 0.035, at - span, 0.020), around(lip - 0.035, at, 0.046), around(lip - 0.035, at + span, 0.020), around(lip - 0.035, at, -0.008),
                     around(lip, at - span * 0.5, 0.010) + Vector((0, far * 0.45, 0)), around(lip, at, 0.028) + Vector((0, far * 0.52, 0)),
                     around(lip, at + span * 0.5, 0.010) + Vector((0, far * 0.45, 0)), around(lip, at, -0.012) + Vector((0, far * 0.40, 0)),
                     around(lip, at, -0.040 * size) + Vector((0, far, 0))]
            faces = [(i, (i + 1) % 4, 4 + (i + 1) % 4, 4 + i) for i in range(4)] + [(4 + i, 4 + (i + 1) % 4, 8) for i in range(4)]
            colours = [tuple(mix(sand, umber, 0.3))] * 4 + [sand, tuple(mix(sand, pale, 0.7)), sand, rust, pale]
            w.add(verts, faces, lambda i: colours[i], 0.02)
    armour = w.make("Armour", 0.035)
    for f_ in armour.data.polygons:
        f_.use_smooth = False
    marks(armour)
    out.append(armour)

    # Teeth: ring behind ring down the throat, every one hooked inward and back.
    w = el.Leaves()
    for ring, (depth, scale, long, count) in enumerate(((-0.004, 0.815, 0.082, 34), (0.070, 0.720, 0.064, 30), (0.150, 0.620, 0.050, 24),
                                                        (0.240, 0.520, 0.040, 20), (0.340, 0.425, 0.030, 16))):
        width, mid, high = np.interp(lip, hy, hw), np.interp(lip, hy, hz), np.interp(lip, hy, hh)
        for k in range(count):
            a = math.tau * (k + 0.5 * (ring % 2)) / count
            ray = Vector((width * math.sin(a), 0, high * math.cos(a)))
            y_ = lip - depth
            size = long * (1.0 if k % 2 == 0 else 0.68) * rng.uniform(0.88, 1.12)
            root = Vector((0, y_, mid)) + ray * (scale + 0.02)
            bend = Vector((0, y_ + size * 0.55, mid)) + ray * (scale - size * 1.9)
            tip = Vector((0, y_ + size * 0.35, mid)) + ray * (scale - size * 4.3)
            dim = 1.0 - 0.17 * ring
            w.stalk([root, bend, tip], [size * 0.24, size * 0.14, 0.0008],
                    lambda t, d=dim: tuple(mix(rust, (0.90, 0.72, 0.44), min(t * 1.5, 1.0)) * d), lambda t: 0.06, 5)
    teeth = w.make("Teeth")
    for f_ in teeth.data.polygons:
        f_.use_smooth = False
    marks(teeth)
    out.append(teeth)

    # Chimneys: stacks of collars that stand clear of the sand, each with a tusk of a horn swept back from it.
    w = el.Leaves()
    for i, y in enumerate((0.70, 0.52, 0.34, 0.16, -0.02)):
        tall = (0.150, 0.166, 0.174, 0.158, 0.138)[i]
        root = around(y, 0.0, -0.01)
        up = Vector((0, 0.16, 1.0)).normalized()
        profile = [(0.098, 0.00), (0.078, 0.16), (0.058, 0.30)]
        for k in range(4):
            r = 0.058 - 0.0055 * k
            profile += [(r * 0.74, 0.34 + 0.155 * k), (r * 1.05, 0.40 + 0.155 * k), (r, 0.46 + 0.155 * k)]
        profile += [(0.043, 0.99), (0.040, 1.04), (0.025, 1.035), (0.020, 0.80), (0.004, 0.62)]
        side = up.orthogonal().normalized()
        other = up.cross(side)
        n_ = 24
        verts, faces, colors = [], [], []
        for level, (r, h) in enumerate(profile):
            for k in range(n_):
                a = math.tau * k / n_
                rough = 1.0 + 0.05 * math.sin(a * 7 + level * 2.3 + i)
                verts.append(root + (side * math.cos(a) + other * math.sin(a)) * r * 1.16 * rough + up * tall * h)
                crest = level > 2 and level < len(profile) - 5 and (level - 3) % 3 != 0
                c = mix(sand, pale, 0.45) if crest else mix(umber, rust, 0.5)
                if level >= len(profile) - 5:
                    c = np.array(pale) if level < len(profile) - 3 else np.array((0.012, 0.005, 0.003))
                colors.append(tuple(c))
                if level:
                    j, m = (level - 1) * n_ + k, (level - 1) * n_ + (k + 1) % n_
                    faces.append((j, m, m + n_, j + n_))
        faces.append(tuple(range(len(verts) - n_, len(verts))))
        w.add(verts, faces, lambda q: colors[q], 0.02)
        for x in (-1, 1):
            base = root + up * tall * 0.24 + Vector((x * 0.025, 0.005, 0))
            path = [base,
                    Vector((x * 0.125, y - 0.075, base.z + 0.022)),
                    Vector((x * 0.205, y - 0.200, base.z - 0.010)),
                    Vector((x * 0.245, y - 0.300, base.z - 0.052))]
            line = spline([(*q, 0, 0, 0) for q in path], 12)[:, :3]
            w.stalk([Vector(q) for q in line], [max(0.052 * (1 - t) ** 0.85, 0.0008) for t in np.linspace(0, 1, 12)],
                    lambda t: tuple(mix(mix(umber, rust, 0.7), pale, float(step(0.25, 1.0, np.array([t]))[0]))), lambda t: 0.02, 10)
    flues = w.make("Flues", 0.09)
    marks(flues)
    out.append(flues)

    # Fins: thick ribbed limbs reaching out, down and back, to dig in and haul.
    for i, (y, long) in enumerate(FURROW_FINS):
        width = float(np.interp(y, hy, hw))
        for side in (1, -1):
            path = [(side * (width - 0.070), y + 0.010, 0.150), (side * (width + long * 0.24), y - long * 0.15, 0.150),
                    (side * (width + long * 0.56), y - long * 0.44, 0.094), (side * (width + long * 0.82), y - long * 0.82, 0.050),
                    (side * (width + long * 0.90), y - long * 1.10, 0.032)]
            rows, cols = 40, 42
            line = spline([(*q, 0, 0, 0) for q in path], rows)[:, :3]
            verts, faces, colors, along = [], [], [], []
            for r in range(rows):
                t = r / (rows - 1)
                d = Vector(line[min(r + 1, rows - 1)] - line[max(r - 1, 0)]).normalized()
                flat = d.cross(Vector((0, 0, 1))).normalized()
                up = flat.cross(d).normalized()
                thick = float(np.interp(t, [0.0, 0.18, 0.45, 0.72, 0.90, 1.0], [0.105, 0.092, 0.064, 0.066, 0.052, 0.012]))
                deep = float(np.interp(t, [0.0, 0.18, 0.45, 0.72, 0.90, 1.0], [0.105, 0.080, 0.050, 0.033, 0.018, 0.005]))
                for k in range(cols):
                    a = math.tau * k / cols
                    ridge = abs(math.sin((a + t * 0.9) * 7.0)) ** 0.5
                    swelled = 0.86 + 0.20 * ridge
                    q = Vector(line[r]) + (flat * math.cos(a) * thick + up * math.sin(a) * deep) * swelled
                    verts.append(q)
                    along.append(t)
                    c = mix(umber, mix(rust, sand, 0.55 + 0.45 * math.sin(a * 3.0 + t * 7.0 + i)), ridge ** 1.6)
                    band = 0.82 + 0.30 * abs(math.sin(t * 31.0 + math.sin(a * 4.0)))
                    colors.append(tuple(mix(c * band, pale, 0.5 * float(step(0.82, 1.0, np.array([t]))[0]) * ridge)))
                    if r:
                        j, m = (r - 1) * cols + k, (r - 1) * cols + (k + 1) % cols
                        f = (j, m, m + cols, j + cols)
                        faces.append(f[::-1])
            faces.append(tuple(range((rows - 1) * cols, rows * cols)))
            w = el.Leaves()
            w.add(verts, faces, lambda q: colors[q], 0.22)
            # (the root is buried under the plates; it turns about FURROW_FINS in BeastView.HIPS)
            fin = w.make("Fin%d%d" % (i, side > 0), 0.06)
            t = np.array(along)
            marks(fin, 2 * i + (1 if side > 0 else 2), t, step(0.0, 0.42, t))
            out.append(fin)
    return out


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
    fewer(ob, 32000)
    p, n = el.points(ob)
    fin = step(0.17, 0.26, np.abs(p[:, 0])) * step(0.30, 0.45, p[:, 1])
    ivory, rust, violet = (0.60, 0.50, 0.46), (0.30, 0.075, 0.055), (0.16, 0.085, 0.16)
    d1, d2, own = cells(p + 0.01 * fbm(p * 20, 2, 2)[:, None], 0.042, 11)
    spot = step(0.52, 0.30, d1 + 0.35 * own) * step(-0.35, 0.35, n[:, 2] + 0.4 * fbm(p * 5, 6, 3))
    rgb = mix(ivory, violet, np.clip(0.30 + 0.55 * step(-0.2, 0.9, n[:, 2]) + 0.25 * fbm(p * 3.0, 8, 3), 0, 1))
    # Bands of copper chromatophores sweep from the mantle down the fin rays.
    ray = np.sin(61 * p[:, 1] + 19 * np.abs(p[:, 0]) + 1.6 * noise(p * 8, 22))
    mantle = step(0.1, 0.34, p[:, 1]) * step(-0.4, 0.4, n[:, 2])
    rgb = mix(rgb, (0.42, 0.083, 0.038), mantle * step(-0.25, 0.7, ray) * 0.8)
    rgb = mix(rgb, (0.018, 0.048, 0.076), 0.75 * fin * step(0.26, 0.38, np.abs(p[:, 0])))
    rgb = mix(rgb, (0.96, 0.59, 0.23), mantle * step(0.45, 0.24, d1) * (own > 0.3))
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
        rows, cols = 165, 13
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
        # Cups on the inner faces follow the same travelling bend as the ribbon beneath.
        w = el.Leaves()
        for i in range(10, rows - 9, 5):
            for j in (4, 8):
                r = 0.014 * (1 - 0.46 * i / rows)
                cup(w, g[i, j], -out_dir, r, r * 1.3, rust, ivory, 8)
        suckers = w.make("Suckers%d" % k)
        p, _ = el.points(suckers)
        marks(suckers, k + 1, (-0.08 - p[:, 1]) / long, 1.0)
        out.append(suckers)
    return out


# The floewinder's middle line from the tail to the nape: (y, z, half width, half height over it, under it).
FLOE_LINE = ((-1.420, 0.128, 0.008, 0.008, 0.008), (-1.300, 0.092, 0.022, 0.024, 0.022), (-1.160, 0.045, 0.036, 0.040, 0.036), (-1.000, 0.002, 0.058, 0.060, 0.056),
             (-0.820, 0.072, 0.094, 0.104, 0.090), (-0.660, 0.078, 0.102, 0.112, 0.096), (-0.460, -0.004, 0.108, 0.080, 0.104), (-0.240, 0.055, 0.170, 0.170, 0.142),
             (0.010, 0.096, 0.206, 0.208, 0.168), (0.260, 0.086, 0.212, 0.200, 0.174), (0.480, 0.072, 0.182, 0.166, 0.164), (0.660, 0.150, 0.130, 0.124, 0.138),
             (0.800, 0.285, 0.112, 0.104, 0.116), (0.855, 0.440, 0.090, 0.084, 0.095), (0.826, 0.592, 0.073, 0.068, 0.078), (0.778, 0.722, 0.062, 0.058, 0.066),
             (0.792, 0.838, 0.055, 0.052, 0.058), (0.866, 0.908, 0.050, 0.048, 0.052), (0.962, 0.916, 0.048, 0.046, 0.047))
# Its head, laid out from the nape: (ahead, up, half width, half height over, under), pitched down.
FLOE_HEAD = ((-0.030, 0.000, 0.046, 0.045, 0.044), (0.042, 0.008, 0.066, 0.058, 0.050), (0.102, 0.000, 0.054, 0.045, 0.044), (0.162, -0.010, 0.040, 0.033, 0.035),
             (0.208, -0.016, 0.033, 0.028, 0.028), (0.234, -0.019, 0.020, 0.018, 0.018))
FLOE_NAPE, FLOE_PITCH = (0.0, 0.962, 0.916), math.radians(-27)
# The flippers and the tail's two blades, the right one of each pair: its path, then along it the half width and half depth.
FLOE_LIMBS = (
    (((0.150, 0.500, 0.050), (0.350, 0.490, 0.094), (0.545, 0.380, 0.092), (0.700, 0.205, 0.058), (0.800, 0.010, 0.018)),
     (0.076, 0.096, 0.138, 0.130, 0.086, 0.008), (0.052, 0.034, 0.021, 0.014, 0.010, 0.003)),
    (((0.120, -0.270, 0.035), (0.255, -0.345, 0.080), (0.390, -0.485, 0.066), (0.485, -0.670, 0.026)),
     (0.056, 0.064, 0.090, 0.082, 0.050, 0.006), (0.036, 0.026, 0.016, 0.011, 0.008, 0.003)),
    (((0.004, -1.370, 0.108), (0.070, -1.435, 0.118), (0.135, -1.505, 0.146), (0.175, -1.600, 0.185)),
     (0.026, 0.040, 0.044, 0.032, 0.018, 0.003), (0.012, 0.010, 0.007, 0.006, 0.004, 0.002)))
FLOE_SLATE, FLOE_INK = (0.070, 0.122, 0.170), (0.016, 0.028, 0.048)
FLOE_CREAM, FLOE_PALE, FLOE_HORN = (0.68, 0.61, 0.45), (0.38, 0.41, 0.38), (0.86, 0.81, 0.66)


def rosettes(p, n, may, size, rng):
    """Scalloped pale rings with dark hearts, scattered over where `may`, about `size` in radius at each point.
    Gives how far each point lies on a ring, and in a heart, 0 to 1."""
    ring, heart = np.zeros(len(p)), np.zeros(len(p))
    laid = []
    for i in rng.sample(list(np.flatnonzero(may)), int(may.sum())):
        r = float(size[i]) * rng.uniform(0.62, 1.30)
        if any(np.linalg.norm(p[i] - p[j]) < (r + s) * 1.40 for j, s in laid):
            continue
        laid.append((i, r))
        near = np.flatnonzero((np.abs(p - p[i]) < r * 1.5).all(axis=1))
        d = p[near] - p[i]
        d -= np.outer(d @ n[i], n[i])
        x = np.cross(n[i], (0.31, 0.17, 0.93))
        x /= np.linalg.norm(x)
        a = np.arctan2(d @ np.cross(n[i], x), d @ x)
        lobes = 1.0 + 0.085 * np.sin(a * rng.choice((5, 6, 7)) + rng.uniform(0, 6.3)) + 0.10 * np.sin(a * 2 + rng.uniform(0, 6.3)) + 0.06 * np.sin(a * 3 + rng.uniform(0, 6.3))
        out = np.linalg.norm(p[near] - p[i], axis=1) / (r * lobes)
        facing = step(0.1, 0.5, n[near] @ n[i])      # (not through to the far side of a thin part)
        ring[near] = np.maximum(ring[near], step(1.10, 0.90, out) * step(0.40, 0.62, out) * facing)
        heart[near] = np.maximum(heart[near], step(0.60, 0.42, out) * facing)
    return ring, heart


def floe_coat(p, n, up, size, rng):
    """Slate over a pale belly, `up` going from -1 under it to 1 on its back, and ringed."""
    under = step(-0.24, -0.72, up + 0.22 * fbm(p * 9.0, 7, 4))
    rgb = mix(FLOE_SLATE, FLOE_INK, np.clip(0.75 * step(0.35, 0.95, up) + 0.7 * fbm(p * 7.0, 14, 4), 0, 0.85))
    rgb = mix(rgb, (0.140, 0.215, 0.275), np.clip(1.6 * fbm(p * 13.0, 15, 3), 0, 0.6))
    rgb = mix(rgb, FLOE_PALE, under)
    ring, heart = rosettes(p, n, up > -0.34, size, rng)
    rgb = mix(rgb, FLOE_INK, 0.85 * heart)
    return mix(rgb, mix(FLOE_CREAM, FLOE_PALE, np.clip(0.4 + fbm(p * 30.0, 16, 3), 0, 1)), 0.94 * ring)


def floe_limb(name, path, wide, deep, side, rows=88, cols=60):
    """A paddle: flat, pointed, with its leading edge ahead. Gives the object, and for each point how far out it
    lies, how far to its leading edge (-1 to 1) and whether it is on top (-1 to 1)."""
    line = spline([(*q, 0, 0, 0) for q in path], rows)[:, :3]
    verts, faces, at = [], [], []
    for r in range(rows):
        t = r / (rows - 1)
        d = Vector(line[min(r + 1, rows - 1)] - line[max(r - 1, 0)]).normalized()
        flat = d.cross(Vector((0, 0, 1))).normalized()
        up = flat.cross(d).normalized()
        w = float(np.interp(t, (0.0, 0.18, 0.45, 0.70, 0.90, 1.0), wide))
        h = float(np.interp(t, (0.0, 0.18, 0.45, 0.70, 0.90, 1.0), deep))
        for k in range(cols):
            a = math.tau * k / cols
            q = Vector(line[r]) + flat * w * math.cos(a) + up * h * math.sin(a)
            verts.append((q.x * side, q.y, q.z))
            at.append((t, -math.cos(a), math.sin(a)))
            if r:
                j, m = (r - 1) * cols + k, (r - 1) * cols + (k + 1) % cols
                faces.append((j, m, m + cols, j + cols)[::-side])
    faces.append(tuple(range((rows - 1) * cols, rows * cols))[::side])
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.update()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    el.smooth(ob)
    return (ob, *np.array(at).T)


def floe_spine(w, root, up, back, long, wide, shade, blunt=0.75):
    """A flat ray of the crest, standing along `up` and curving `back`; a lower `blunt` makes a thick horn of it.
    Gives the points halfway up its trailing and leading edges, for the web to the next one."""
    up, back = Vector(up).normalized(), Vector(back).normalized()
    across = up.cross(back).normalized()
    levels = 7
    verts, colors = [], []
    for i in range(levels):
        t = i / levels
        c = Vector(root) + up * long * t + back * long * 0.50 * t * t
        a = wide * (1 - t) ** blunt
        b = wide * (0.82 if blunt < 0.6 else 0.34) * (1 - t) ** blunt + 0.0008
        verts += [c - back * a, c + across * b, c + back * a, c - across * b]
        colour = mix((0.36, 0.35, 0.30), FLOE_HORN, float(step(0.0, 0.42, np.array([t]))[0])) * shade
        colors += [tuple(colour), tuple(colour * 0.80), tuple(colour), tuple(colour * 0.80)]
    verts.append(Vector(root) + up * long + back * long * 0.50)
    colors.append(tuple(mix(FLOE_HORN, (0.92, 0.86, 0.68), 0.6) * shade))
    faces = [(j + k, j + (k + 1) % 4, j + 4 + (k + 1) % 4, j + 4 + k) for j in range(0, (levels - 1) * 4, 4) for k in range(4)]
    top = levels * 4
    faces += [(top - 4 + k, top - 4 + (k + 1) % 4, top) for k in range(4)]
    w.add(verts, faces, lambda i: colors[i], 0.12)
    return Vector(root) + up * long * 0.60 + back * long * 0.18


def floewinder():
    """A long-necked cold-blooded swimmer: a slate hide ringed in cream, a crown of pale horn it uses as a weapon,
    a ragged crest down neck and humped back, four great paddles and two trailing barbels."""
    rng = el.rng_of("floewinder")
    line = spline([(0, y, z, w, a, b) for y, z, w, a, b in FLOE_LINE], 600)
    way = np.gradient(line[:, :3], axis=0)
    way /= np.linalg.norm(way, axis=1, keepdims=True)
    over = np.stack([np.zeros(len(way)), -way[:, 2], way[:, 1]], axis=1)         # square to the line, toward its back
    far = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(line[:, :3], axis=0), axis=1))])
    chest = far[np.argmax(line[:, 1] > 0.56)]

    def necked(i):
        """0 on the body to 1 at the nape: what beast_body.gdshaderinc raises and swings."""
        return np.clip((far[i] - chest) / (far[-1] - chest), 0, 1)

    def on_line(at):
        return np.argmin(np.abs(far - at))

    def behind(y):
        """How far along the body, behind the neck, a y lies."""
        body = line[:, 1] < 0.55
        return float(np.interp(y, line[body, 1], far[body]))

    # Body and neck.
    s = Solid((0, -1.46, -0.20), (0.30, 1.04, 1.02), STEP)
    s.tube([(0, y, z, w, a, b) for y, z, w, a, b in FLOE_LINE], 0.03, 150)
    for y, z in ((0.480, 0.040), (-0.270, 0.030)):       # the shoulders and haunches the paddles hang from
        s.ball((0.125, y, z), (0.095, 0.115, 0.066), 0.07)
    ob = meshed(s, "floewinder")
    p, n = el.points(ob)
    swell(ob, 0.0016 * fbm(p * 14.0, 2, 4))
    fewer(ob, 100000)
    p, n = el.points(ob)
    near = np.empty(len(p), int)
    for a in range(0, len(p), 4000):
        near[a:a + 4000] = np.argmin(((p[a:a + 4000, None, :] - line[None, :, :3]) ** 2).sum(axis=2), axis=1)
    height = ((p - line[near, :3]) * over[near]).sum(axis=1)
    up = np.clip(height / np.where(height > 0, line[near, 4], line[near, 5]), -1, 1)
    nk = necked(near)
    size = np.interp(p[:, 1], (-1.40, -0.9, -0.2, 0.3, 0.6), (0.014, 0.030, 0.052, 0.055, 0.036))
    size = np.where(nk > 0.12, 0.030 - 0.012 * nk, size)
    rgb = floe_coat(p, n, up, size, rng)
    # The throat is creased across, plate under plate.
    crease = step(0.55, 0.97, np.sin(far[near] * 210.0 + 1.5 * fbm(p * 12, 19, 2))) * step(-0.45, -0.85, up) * step(0.02, 0.12, nk)
    rgb = mix(rgb, FLOE_INK, 0.45 * crease)
    el.paint(ob, rgb, 0.5, 0.40 + 0.60 * el.open_sky(ob, 0.2, 32))
    marks(ob, 0, 0, 0, nk)
    out = [ob]

    # The head.
    ahead = np.array((0.0, math.cos(FLOE_PITCH), math.sin(FLOE_PITCH)))
    rise = np.array((0.0, -math.sin(FLOE_PITCH), math.cos(FLOE_PITCH)))

    def at(u, v, x=0.0):
        return Vector(np.array(FLOE_NAPE) + ahead * u + rise * v + np.array((x, 0.0, 0.0)))

    hu, hv, hw, ha, hb = np.array(FLOE_HEAD).T

    def brim(u, x):
        """How high the top of the head stands at u ahead and x aside."""
        wide = float(np.interp(u, hu, hw))
        return float(np.interp(u, hu, hv)) + float(np.interp(u, hu, ha)) * math.sqrt(max(1 - (x / wide) ** 2, 0.05))

    s = Solid((0, 0.90, 0.72), (0.12, 1.24, 1.02), 0.0028)
    s.tube([(*at(u, v), w, a, b) for u, v, w, a, b in FLOE_HEAD], 0.012, 60)
    for u, v, x, r, k in ((0.072, 0.040, 0.040, (0.024, 0.036, 0.014), 0.014),      # the brow
                          (0.030, -0.022, 0.040, (0.026, 0.042, 0.022), 0.016),     # the hinge of the jaw
                          (0.140, -0.030, 0.014, (0.022, 0.055, 0.014), 0.014),     # the chin
                          (0.208, 0.004, 0.016, (0.010, 0.013, 0.008), 0.008)):     # the nostrils' rims
        s.ball(tuple(at(u, v, x)), r, k, (math.degrees(FLOE_PITCH), 0, 0))
    s.work()
    s.ball(tuple(at(0.222, 0.006, 0.016)), (0.0046, 0.0070, 0.0040), 0.002, cut=True)
    s.ball(tuple(at(0.074, 0.016, 0.066)), (0.018, 0.022, 0.017), 0.004, cut=True)     # the socket of the eye
    head = meshed(s, "Head")
    p, n = el.points(head)
    u = (p - np.array(FLOE_NAPE)) @ ahead
    v = (p - np.array(FLOE_NAPE)) @ rise
    gape = -0.014 - 0.050 * (u - 0.13) ** 2 - 0.02 * (u - 0.13)
    lips = step(0.0060, 0.0018, np.abs(v - gape)) * step(0.040, 0.075, u)
    swell(head, -0.0035 * lips + 0.0009 * fbm(p * 60.0, 3, 3))
    fewer(head, 22000)
    p, n = el.points(head)
    u = (p - np.array(FLOE_NAPE)) @ ahead
    v = (p - np.array(FLOE_NAPE)) @ rise
    gape = -0.014 - 0.050 * (u - 0.13) ** 2 - 0.02 * (u - 0.13)
    d1, d2, own = cells(p, 0.014, 31)
    rgb = mix(FLOE_SLATE, (0.12, 0.17, 0.19), np.clip(0.35 + 1.2 * fbm(p * 26, 8, 3), 0, 1))
    rgb = mix(rgb, FLOE_INK, 0.55 * step(0.004, 0.030, v) * step(0.35, 0.05, d2 - d1))      # fitted scales on the crown
    jaw = step(0.002, -0.006, v - gape)
    rgb = mix(rgb, FLOE_PALE, np.clip(jaw * 0.9 + 0.7 * step(0.008, 0.001, np.abs(v - gape - 0.008)), 0, 1))
    rgb = mix(rgb, FLOE_INK, 0.9 * step(0.0046, 0.0016, np.abs(v - gape)) * step(0.040, 0.075, u))
    around_eye = np.linalg.norm(np.stack([u - 0.074, v - 0.016], 1), axis=1)
    rgb = mix(rgb, FLOE_INK, 0.85 * step(0.040, 0.022, around_eye) * step(0.025, 0.040, np.abs(p[:, 0])))
    rgb = mix(rgb, (0.004, 0.004, 0.005), step(0.0075, 0.0040, np.linalg.norm(np.stack([u - 0.222, v - 0.006, np.abs(p[:, 0]) - 0.016], 1), axis=1)))
    el.paint(head, rgb, 0.5, 0.45 + 0.55 * el.open_sky(head, 0.08, 32))
    marks(head, 0, 0, 0, 1.0)
    out.append(head)

    # The paddles and the tail's blades.
    for i, (path, wide, deep) in enumerate(FLOE_LIMBS):
        for side in (1, -1):
            limb, t, lead, top = floe_limb("Paddle%d%d" % (i, side > 0), path, wide, deep, side)
            p, n = el.points(limb)
            under = step(0.0, -0.5, top)
            rgb = floe_coat(p, n, np.where(under > 0.5, -0.9, 0.7), np.full(len(p), (0.040, 0.032, 0.019)[i]), rng)
            rgb = mix(rgb, FLOE_PALE, np.clip(0.55 * step(0.45, 1.0, t) * np.clip(0.5 + 2.0 * fbm(p * 18, 23, 3), 0, 1), 0, 1))
            rgb = mix(rgb, mix(FLOE_CREAM, FLOE_PALE, 0.35), 0.90 * step(0.72, 0.94, lead) * step(0.06, 0.22, t))
            rgb = mix(rgb, FLOE_INK, 0.45 * step(0.6, 0.95, np.sin(lead * 24.0 + t * 9.0)) * step(0.1, -0.9, lead) * step(0.3, 0.8, t))
            el.paint(limb, rgb, 0.5, 0.55 + 0.45 * el.open_sky(limb, 0.12, 24))
            marks(limb, 2 * i + (1 if side > 0 else 2), t, step(0.0, 0.34, t))
            out.append(limb)

    # The crest: rays down the neck, longer on the two humps.
    w = el.Leaves()
    def crest(start, stop, heights, gap, lean):
        """Rays along the line from `start` (nearer the head) back to `stop`, both lengths along it."""
        s_, k, last = start, 0, None
        while s_ > stop:
            i = on_line(s_)
            part = (start - s_) / (start - stop)
            tall = float(np.interp(part, np.linspace(0, 1, len(heights)), heights)) * (1.0, 0.70, 0.88, 0.62)[k % 4] * rng.uniform(0.9, 1.1)
            back, out_ = Vector(-way[i]), Vector(over[i])
            root = Vector(line[i, :3]) + out_ * (float(line[i, 4]) - 0.008) + Vector((rng.uniform(-0.004, 0.004), 0, 0))
            before = len(w.v)
            half = floe_spine(w, root, out_ * math.cos(lean) + back * math.sin(lean), back, tall, 0.015 + tall * 0.16, rng.uniform(0.84, 1.08))
            if last:
                web = tuple(mix((0.30, 0.31, 0.28), FLOE_HORN, 0.55))
                w.add([last[0], root - out_ * 0.004, half, last[1]], [(0, 1, 2, 3)], web, 0.45)
            last = (root - out_ * 0.004, half)
            neck_of.extend([float(necked(i))] * (len(w.v) - before))
            s_ -= gap
            k += 1

    neck_of = []
    crest(far[-1], chest, (0.072, 0.100, 0.100, 0.082, 0.078), 0.0200, 0.60)
    crest(behind(0.34), behind(-0.34), (0.070, 0.135, 0.158, 0.118, 0.050), 0.029, 0.90)
    crest(behind(-0.55), behind(-0.93), (0.050, 0.100, 0.090, 0.040), 0.026, 0.90)
    # The crown: thick horns of many lengths, longest along the middle.
    for row, (x, high) in enumerate(((0.0, 1.0), (0.020, 0.90), (-0.020, 0.90), (0.039, 0.70), (-0.039, 0.70), (0.054, 0.46), (-0.054, 0.46))):
        for k in range(6):
            u = -0.026 + 0.0205 * k + (0.010 if row % 2 else 0.0)
            tall = high * (0.060, 0.082, 0.090, 0.076, 0.052, 0.032)[k] * rng.uniform(0.76, 1.22)
            before = len(w.v)
            floe_spine(w, at(u, brim(u, x) - 0.012, x), Vector(rise) + Vector((x * 8.0, 0, 0)) - Vector(ahead) * (0.66 - 0.09 * k),
                       -Vector(ahead), tall, 0.0150 + 0.05 * tall, rng.uniform(0.88, 1.10), 0.36)
            neck_of.extend([1.0] * (len(w.v) - before))
    # ..and a short ruff behind the jaw.
    for side in (1, -1):
        for k in range(5):
            before = len(w.v)
            floe_spine(w, at(-0.004 - 0.004 * k, 0.020 - 0.014 * k, side * 0.050), Vector((side * 0.55, 0, 0)) + Vector(rise) * (0.35 - 0.18 * k) - Vector(ahead),
                       -Vector(ahead) - Vector(rise) * 0.4, 0.062 - 0.006 * k, 0.010, rng.uniform(0.8, 1.0))
            neck_of.extend([1.0] * (len(w.v) - before))
    frill = w.make("Crest")      # (no shade baked in: the rays stay pale)
    for f_ in frill.data.polygons:
        f_.use_smooth = False
    marks(frill, 0, 0, 0, np.array(neck_of))
    out.append(frill)

    # Eyes, and the two long barbels with two short ones behind.
    w = el.Leaves()
    for side in (1, -1):
        eye = at(0.074, 0.016, side * 0.052)
        look_ = Vector((side, 0.0, 0.0)) + Vector(ahead) * 0.35
        w.bead(eye, 0.0150, (0.78, 0.36, 0.015), 0.5, 1.0, look_, 3)
        w.bead(eye + look_.normalized() * 0.0120, 0.0068, (0.003, 0.002, 0.002), 0.5, 0.6, look_, 2)
        w.bead(eye + look_.normalized() * 0.0145 + Vector(rise) * 0.006 + Vector(ahead) * 0.004, 0.0026, (0.90, 0.90, 0.85), 0.5, level=1)
        for u_, x, long, thick in ((0.202, 0.028, 0.250, 0.0068), (0.160, 0.030, 0.115, 0.0046)):
            root = at(u_, -0.016, side * x)
            path = [root + Vector((side * long * (0.22 * t + 0.07 * math.sin(t * 4.5)), long * (0.30 * t - 0.55 * t * t + 0.06 * math.sin(t * 6.0)), -long * (0.45 * t + 0.45 * t * t)))
                    for t in np.linspace(0, 1, 14)]
            w.stalk(path, [thick * (1 - 0.82 * t) for t in np.linspace(0, 1, 14)], lambda t: tuple(mix((0.40, 0.33, 0.22), (0.82, 0.74, 0.54), t)), lambda t: 0.2, 7)
    face = w.make("Face")
    marks(face, 0, 0, 0, 1.0)
    out.append(face)
    return out


def behind(y):
    """How far along the floewinder's body (behind its neck) a y lies."""
    body = line[:, 1] < 0.55
    return float(np.interp(y, line[body, 1], far[body]))


def veilwing():
    """A leaf-winged hunter's face on a harmless fruit eater: a horned, hook-beaked head over a ribbed throat
    sac, an armoured back, and one veined skin spread on thorned wooden fingers, with four false eyes."""
    leaf, deep, lit = (0.022, 0.088, 0.007), (0.006, 0.030, 0.005), (0.150, 0.290, 0.016)
    gold, amber, black = (0.66, 0.43, 0.065), (0.93, 0.34, 0.004), (0.003, 0.005, 0.004)
    bark, barklit, horn = (0.078, 0.048, 0.017), (0.210, 0.142, 0.043), (0.40, 0.31, 0.125)
    olive, ivory = (0.215, 0.230, 0.052), (0.62, 0.55, 0.34)

    s = Solid((0, -0.96, -0.26), (0.22, 0.72, 0.14), 0.0040)
    s.tube([(0, -0.920, 0.000, 0.005, 0.005, 0.005), (0, -0.650, 0.000, 0.022, 0.020, 0.018), (0, -0.350, 0.004, 0.044, 0.040, 0.034), (0, 0.000, 0.010, 0.068, 0.060, 0.048),
            (0, 0.220, 0.016, 0.080, 0.070, 0.056), (0, 0.345, 0.020, 0.056, 0.052, 0.050), (0, 0.425, 0.022, 0.060, 0.050, 0.042), (0, 0.495, 0.016, 0.086, 0.062, 0.040),
            (0, 0.565, -0.004, 0.056, 0.046, 0.024), (0, 0.630, -0.028, 0.034, 0.030, 0.016), (0, 0.672, -0.052, 0.016, 0.018, 0.012)], 0.016, 60)
    s.tube([(0, 0.430, -0.040, 0.056, 0.024, 0.030), (0, 0.530, -0.086, 0.043, 0.012, 0.018), (0, 0.612, -0.104, 0.018, 0.008, 0.011)], 0.010, 20)     # the lower jaw, hanging open
    s.ball((0.070, 0.470, 0.004), (0.028, 0.055, 0.030), 0.016, (0, 0, 24))        # the flare of the cheek
    s.ball((0.000, 0.388, -0.112), (0.132, 0.148, 0.116), 0.022, (-10, 0, 0))      # the throat sac
    s.work()
    s.ball((0.016, 0.648, -0.018), (0.006, 0.014, 0.005), 0.003, cut=True)         # nostrils
    ob = meshed(s, "veilwing")

    def sac(p):
        return step(1.25, 0.85, np.linalg.norm((p - np.array([0.0, 0.388, -0.112])) / np.array([0.132, 0.148, 0.116]), axis=1)) * step(-0.030, -0.075, p[:, 2])

    p, n = el.points(ob)
    lobes = np.abs(np.sin(np.arctan2(p[:, 0], -(p[:, 2] + 0.112) + 0.02) * 6.0)) ** 0.45
    swell(ob, 0.0016 * fbm(p * 30.0, 3, 3) + sac(p) * (0.011 * lobes - 0.007))
    fewer(ob, 26000)
    p, n = el.points(ob)
    bag = sac(p)
    lobes = np.abs(np.sin(np.arctan2(p[:, 0], -(p[:, 2] + 0.112) + 0.02) * 6.0)) ** 0.45
    d1, d2, own = cells(p, 0.024, 31)
    seam = step(0.14, 0.03, d2 - d1)
    rgb = mix(deep, leaf, np.clip(0.35 + 0.65 * own + 0.4 * fbm(p * 9, 4, 3), 0, 1))
    rgb = mix(rgb, black, 0.55 * seam)
    rgb = mix(rgb, (0.110, 0.170, 0.030), 0.5 * step(0.5, 0.9, n[:, 2]) * (1 - seam) * step(0.55, 0.8, own))
    belly = mix(olive, (0.34, 0.29, 0.075), np.clip(0.4 + fbm(p * 14, 6, 3), 0, 1))
    belly = mix((0.040, 0.055, 0.012), belly, np.clip(lobes, 0, 1))
    b1, b2, _ = cells(p, 0.034, 33)
    belly = mix(belly, (0.085, 0.085, 0.018), 0.6 * step(0.07, 0.015, b2 - b1))     # veins under the thin skin
    rgb = mix(rgb, belly, bag)
    # The inside of the mouth: dark and wet between the jaws.
    mouth = step(0.455, 0.50, p[:, 1]) * step(0.635, 0.610, p[:, 1]) * step(-0.020, -0.038, p[:, 2]) * step(-0.090, -0.072, p[:, 2]) * (1 - bag)
    rgb = mix(rgb, (0.075, 0.008, 0.006), mouth)
    socket = np.linalg.norm(np.abs(p) * np.array([1, 0, 0]) + p * np.array([0, 1, 1]) - np.array([0.058, 0.552, 0.022]), axis=1)
    rgb = mix(rgb, black, 0.8 * step(0.030, 0.014, socket))
    el.paint(ob, rgb, 0.12 + 0.55 * bag + 0.3 * mouth, 0.42 + 0.58 * el.open_sky(ob, 0.09, 32))
    marks(ob)
    out = [ob]
    body = BVHTree.FromPolygons([tuple(v) for v in el.points(ob)[0]], [tuple(f.vertices) for f in ob.data.polygons])

    def top(x, y):
        hit = body.ray_cast(Vector((abs(x), y, 0.5)), Vector((0, 0, -1)))[0]
        return hit.z if hit else 0.0

    w = el.Leaves()

    def thorn(path, r, base=bark, end=horn, sides=7, alpha=0.05):
        line = spline([(*q, 0, 0, 0) for q in path], 9)[:, :3]
        w.stalk([Vector(q) for q in line], [max(r * (1 - t) ** 0.85, 0.0004) for t in np.linspace(0, 1, 9)],
                lambda t: tuple(mix(base, end, np.array([step(0.25, 0.95, np.array([t]))[0]]))[0]), lambda t: alpha, sides)

    for side in (1, -1):
        def m(q, side=side):
            return (q[0] * side, q[1], q[2])
        # Horns swept back from the brow, the cheek and the jaw.
        for path, r in (([(0.052, 0.515, 0.055), (0.092, 0.455, 0.108), (0.118, 0.355, 0.128)], 0.021),
                        ([(0.030, 0.478, 0.062), (0.046, 0.420, 0.112), (0.052, 0.335, 0.132)], 0.016),
                        ([(0.074, 0.488, 0.022), (0.128, 0.438, 0.044), (0.172, 0.348, 0.048)], 0.018),
                        ([(0.078, 0.462, -0.012), (0.122, 0.420, -0.018), (0.150, 0.352, -0.008)], 0.013),
                        ([(0.050, 0.455, -0.046), (0.078, 0.412, -0.070), (0.088, 0.350, -0.072)], 0.010)):
            thorn([m(q) for q in path], r * 1.45, (0.022, 0.055, 0.007), horn, 5)
        # Teeth, long at the front, down from above and up from below.
        for i in range(8):
            y = 0.495 + i * 0.020
            x = float(np.interp(y, [0.495, 0.565, 0.630, 0.672], [0.060, 0.043, 0.026, 0.012]))
            z = float(np.interp(y, [0.495, 0.565, 0.630, 0.672], [-0.022, -0.026, -0.042, -0.060]))
            long = (0.036 if i in (1, 6) else 0.021) * (1.0 - 0.02 * i)
            thorn([m((x, y, z + 0.004)), m((x * 1.04, y + 0.004, z - long * 0.55)), m((x * 0.94, y - 0.002, z - long))], 0.0062, ivory, (0.80, 0.73, 0.50), 5)
        for i in range(6):
            y = 0.505 + i * 0.020
            x = float(np.interp(y, [0.50, 0.53, 0.612], [0.044, 0.038, 0.017]))
            z = float(np.interp(y, [0.50, 0.53, 0.612], [-0.064, -0.076, -0.096]))
            long = 0.026 if i in (0, 4) else 0.016
            thorn([m((x, y, z - 0.004)), m((x * 1.02, y + 0.002, z + long * 0.6)), m((x * 0.92, y - 0.004, z + long))], 0.0048, ivory, (0.80, 0.73, 0.50), 5)
        # The eye: a narrow faceted wedge of amber lying flat in the skull, its front corner drawn down.
        def lie(y, z, lift, side=side):
            hit = body.ray_cast(Vector((0.5, y, z)), Vector((-1, 0, 0)))[0]
            return (side * ((hit.x if hit else 0.056) + lift), y, z)

        eye = [(0.588, 0.010), (0.566, 0.028), (0.530, 0.040), (0.548, 0.018)]      # front, top, back, under (y, z)
        mid = (0.558, 0.024)

        def wedge(grow, rim, crown, colour, alpha, eye=eye, mid=mid, lie=lie):
            ring = []
            for k, q in enumerate(eye):
                nxt = eye[(k + 1) % len(eye)]
                for at in (q, ((q[0] + nxt[0]) / 2, (q[1] + nxt[1]) / 2)):
                    ring.append(lie(mid[0] + (at[0] - mid[0]) * grow, mid[1] + (at[1] - mid[1]) * grow, rim))
            n_ = len(ring)
            w.add(ring + [lie(*mid, crown)], [(k, (k + 1) % n_, n_) for k in range(n_)], lambda k: colour, alpha)

        wedge(1.34, 0.0015, 0.0030, black, 0.3)
        wedge(1.00, 0.0042, 0.0085, amber, 0.0)
        slit = [lie(0.5600, 0.0282, 0.0068), lie(0.5572, 0.0236, 0.0096), lie(0.5545, 0.0182, 0.0068)]
        w.stalk(slit, [0.0008, 0.0026, 0.0008], lambda t: black, lambda t: 0.3, 6)
        # A hard lid cut straight across the top of it, lowest toward the beak.
        lid = [lie(0.606, 0.012, 0.002), lie(0.574, 0.033, 0.012), lie(0.536, 0.047, 0.014), lie(0.500, 0.060, 0.006)]
        w.stalk(lid, [0.0030, 0.0085, 0.0095, 0.0030], lambda t: (0.012, 0.030, 0.005), lambda t: 0.08, 4)
    # The hooked tip of the beak, and a spur under the sac.
    thorn([(0.0, 0.650, -0.034), (0.0, 0.692, -0.062), (0.0, 0.690, -0.118)], 0.017, barklit, (0.10, 0.062, 0.022))
    thorn([(0.0, 0.600, -0.105), (0.0, 0.632, -0.103), (0.0, 0.645, -0.080)], 0.009, bark, barklit)
    thorn([(0.0, 0.330, -0.212), (0.0, 0.300, -0.250), (0.0, 0.250, -0.262)], 0.016, (0.10, 0.11, 0.028), horn)
    # A crest down the middle of the skull.
    for y, tall in ((0.595, 0.030), (0.550, 0.048), (0.500, 0.062), (0.448, 0.052)):
        z = top(0.0, y)
        thorn([(0.0, y, z - 0.008), (0.0, y - 0.022, z + tall * 0.7), (0.0, y - 0.062, z + tall)], 0.012, (0.030, 0.056, 0.014), horn)

    # Keeled scales laid over the snout and brow, each a sharp point aft.
    for y, x, wide, long, tall in ((0.650, 0.0, 0.017, 0.040, 0.010), (0.622, 0.0, 0.024, 0.052, 0.014), (0.588, 0.0, 0.030, 0.060, 0.018),
                                   (0.548, 0.0, 0.030, 0.066, 0.022), (0.505, 0.0, 0.038, 0.072, 0.026), (0.600, 0.026, 0.012, 0.050, 0.010),
                                   (0.572, 0.024, 0.012, 0.055, 0.014), (0.520, 0.034, 0.018, 0.064, 0.016), (0.468, 0.046, 0.022, 0.080, 0.022), (0.455, 0.078, 0.018, 0.075, 0.012)):
        for side in ((1, -1) if x else (1,)):
            front = (side * x, y + 0.012, top(x, y + 0.008) + 0.001)
            left = (side * (x - wide), y - long * 0.40, top(x - wide, y - long * 0.40) + 0.002)
            right = (side * (x + wide), y - long * 0.40, top(x + wide, y - long * 0.40) + 0.002)
            ridge = (side * x, y - long * 0.45, top(x, y - long * 0.45) + tall * 0.65)
            point = (side * x * 1.08, y - long, top(x * 1.08, y - long) + tall)
            colours = [(0.075, 0.150, 0.018), (0.008, 0.030, 0.005), (0.008, 0.030, 0.005), (0.030, 0.080, 0.009), (0.230, 0.210, 0.050)]
            w.add([front, left, right, ridge, point], [(0, 1, 3), (0, 3, 2), (1, 4, 3), (3, 4, 2)], lambda k: colours[k], 0.08)
    face = w.make("Face")
    for f_ in face.data.polygons:
        f_.use_smooth = False
    marks(face)
    out.append(face)
    w = el.Leaves()

    # Overlapping pointed plates down the back, each lifted at its point over the next.
    y = 0.395
    for i in range(17):
        long = 0.118 - 0.0036 * i
        wide = float(np.interp(y, [-0.75, -0.35, 0.0, 0.22, 0.34, 0.40], [0.018, 0.040, 0.066, 0.078, 0.056, 0.052]))
        us, vs = 9, 7
        verts, faces, colors = [], [], []
        for a in range(vs):
            v = a / (vs - 1)
            for b in range(us):
                u = b / (us - 1) * 2 - 1
                px = u * wide * (1 - 0.55 * v ** 1.6)
                py = y - long * v * (1.0 - 0.50 * abs(u) ** 1.3)
                pz = top(px, py) + 0.003 + (0.020 - 0.0006 * i) * v ** 1.4 * (1 - 0.55 * abs(u)) + 0.008 * math.exp(-(u / 0.22) ** 2)
                verts.append((px, py, pz))
                edge = float(step(0.55, 1.0, np.array([max(v, abs(u))]))[0])
                c = mix(deep, (0.075, 0.150, 0.024), np.array([0.3 + 0.55 * v + 0.15 * math.sin(i * 2.3 + u * 4)]))[0]
                colors.append(tuple(mix(c, (0.20, 0.205, 0.040), np.array([0.8 * edge]))[0]))
                if a and b:
                    j = a * us + b
                    faces.append((j - us - 1, j - us, j, j - 1))
        w.add(verts, faces, lambda k: colors[k], 0.08)
        z = top(0.0, y - long * 0.55)
        thorn([(0.0, y - long * 0.45, z), (0.0, y - long * 0.80, z + 0.036 - 0.0014 * i), (0.0, y - long * 1.12, z + 0.040 - 0.0016 * i)], 0.010 - 0.0003 * i, bark, barklit, 6)
        y -= long * 0.62
    armour = w.make("Armour")
    marks(armour)
    out.append(armour)

    # The skin (right side, then its mirror): drawn taut between sharp points, sagging between them.
    elbow, wrist, tip = (0.385, 0.318), (0.700, 0.262), (1.050, 0.010)
    lead = [(0.040, 0.360), (0.215, 0.292), elbow, (0.545, 0.268), wrist, (0.880, 0.158), tip]
    points = [tip, (0.815, -0.355), (0.520, -0.545), (0.255, -0.650), (0.004, -0.955)]
    rim, sharp = [], []
    for k in range(len(lead) - 1):      # the leading edge, a little hollow between its joints
        a, b = np.array(lead[k]), np.array(lead[k + 1])
        for i in range(14):
            t = i / 14
            q = a * (1 - t) + b * t
            rim.append(q - np.array([0.010, 0.022]) * math.sin(math.pi * t))
    for k in range(len(points) - 1):
        a, b = np.array(points[k]), np.array(points[k + 1])
        e = b - a
        inward = np.array([e[1], -e[0]]) / np.linalg.norm(e)
        if inward @ (np.array([0.05, -0.1]) - (a + b) / 2) < 0:
            inward = -inward
        sharp.append(len(rim))
        for i in range(40):
            t = i / 40
            rim.append(a * (1 - t) + b * t + inward * 0.100 * np.linalg.norm(e) / 0.40 * math.sin(math.pi * t) ** 0.85)
    rim.append(np.array(points[-1]))
    rim = np.array(rim)
    rows, cols = len(rim), 92
    ry = np.linspace(0.335, -0.940, rows)
    rx = np.interp(ry, [-0.94, -0.56, -0.30, 0.0, 0.22, 0.335], [0.003, 0.012, 0.028, 0.048, 0.056, 0.032])
    g = np.empty((rows, cols, 3))
    for i in range(rows):
        for j in range(cols):
            t = j / (cols - 1)
            x, yy = rx[i] * (1 - t) + rim[i][0] * t, ry[i] * (1 - t) + rim[i][1] * t
            belly_of = math.sin(math.pi * t) * math.sin(math.pi * min(i / (rows - 1) * 1.1 + 0.05, 1.0))
            g[i, j] = (x, yy, 0.010 * (1 - t) + 0.052 * belly_of + 0.040 * x * x)

    def skin_at(x, y):
        d = (g[:, :, 0] - x) ** 2 + (g[:, :, 1] - y) ** 2
        i, j = np.unravel_index(np.argmin(d), d.shape)
        return i, j

    def height(x, y):
        d = (g[:, :, 0] - x) ** 2 + (g[:, :, 1] - y) ** 2
        near = np.argpartition(d.ravel(), 24)[:24]
        heft = 1.0 / (d.ravel()[near] + 0.0004)
        return float((g[:, :, 2].ravel()[near] * heft).sum() / heft.sum())

    # The fingers, thick as branches at the root; then the finer ribs that leave them like a leaf's.
    fingers = [([(0.050, 0.285), (0.200, 0.262), elbow, (0.545, 0.245), wrist, (0.880, 0.140), tip], 0.027, 0.005),
               ([(0.045, 0.160), (0.210, 0.140), (0.420, 0.045), (0.610, -0.140), (0.815, -0.355)], 0.019, 0.003),
               ([(0.035, -0.030), (0.150, -0.100), (0.300, -0.245), (0.420, -0.400), (0.520, -0.545)], 0.017, 0.003),
               ([(0.026, -0.250), (0.110, -0.350), (0.190, -0.490), (0.255, -0.650)], 0.012, 0.0025),
               ([wrist, (0.760, 0.110), (0.880, 0.040), (1.050, 0.010)], 0.009, 0.002),
               ([elbow, (0.520, 0.170), (0.720, 0.095), (0.905, -0.130)], 0.010, 0.0015)]
    lines = [spline([(*q, 0, 0, 0, 0) for q in path], 34)[:, :2] for path, _, _ in fingers]
    ribs = []
    around = np.concatenate([rim, np.stack([rx, ry], axis=1)[::-1]])

    def within(q):
        inside = False
        for a, b in zip(around, np.roll(around, -1, axis=0)):
            if (a[1] > q[1]) != (b[1] > q[1]) and q[0] < a[0] + (q[1] - a[1]) / (b[1] - a[1]) * (b[0] - a[0]):
                inside = not inside
        return inside and np.min(np.linalg.norm(rim - q, axis=1)) > 0.022

    for line in lines[:4]:
        for k, at in enumerate((7, 12, 17, 22, 27)):
            a = line[at]
            d = line[at + 2] - line[at - 2]
            d = d / np.linalg.norm(d)
            for turn_by in (0.85, -0.85):
                if (turn_by > 0) != (k % 2 == 0):
                    continue
                for sign in (turn_by, -turn_by * 0.9):
                    c, si = math.cos(sign), math.sin(sign)
                    v = np.array([d[0] * c - d[1] * si, d[0] * si + d[1] * c])
                    reach = 0.20 - 0.022 * k
                    line_ = spline([(*q, 0, 0, 0, 0) for q in (a, a + v * reach * 0.5, a + (v * 0.6 + d * 0.5) * reach)], 10)[:, :2]
                    stop = next((i for i, q in enumerate(line_) if not within(q)), len(line_))
                    if stop > 3:
                        ribs.append(line_[:stop])

    def away(q, paths, widths):
        best = np.full(len(q), 9.0)
        for path, (w0, w1) in zip(paths, widths):
            total = len(path) - 1
            for k, (a, b) in enumerate(zip(path[:-1], path[1:])):
                e = b - a
                t = np.clip(((q - a) @ e) / max(e @ e, 1e-12), 0, 1)
                d = np.linalg.norm(q - (a + e * t[:, None]), axis=1)
                wide = w0 + (w1 - w0) * (k + t) / total
                best = np.minimum(best, d / wide)
        return best

    flat = g.reshape(-1, 3)
    a2 = flat[:, :2]
    t = np.tile(np.linspace(0, 1, cols), rows)
    main_v = away(a2, lines, [(r0 * 2.6, r1 * 3.0) for _, r0, r1 in fingers])
    rib_v = away(a2, ribs, [(0.0075, 0.0022)] * len(ribs))
    d1, d2, own = cells(flat * np.array([1, 1, 0.2]) + 0.012 * fbm(flat * 11, 7, 2)[:, None], 0.044, 9)
    net = step(0.11, 0.02, d2 - d1)
    e1, e2, _ = cells(flat * np.array([1, 1, 0.2]) + 0.006 * fbm(flat * 23, 8, 2)[:, None], 0.019, 17)
    fine = step(0.16, 0.03, e2 - e1)
    rgb = mix(deep, leaf, np.clip(0.55 + 0.9 * fbm(flat * 4.0, 8, 3) + 0.2 * own, 0, 1))
    glow = np.clip(step(5.0, 1.0, main_v) * 0.55 + step(0.25, 0.75, t) * step(1.0, 0.8, t) * (0.20 + fbm(flat * 2.6, 19, 3)), 0, 1)
    rgb = mix(rgb, (0.095, 0.185, 0.020), glow * 0.8)                               # light through the thin places
    rgb = mix(rgb, lit, 0.42 * fine)
    rgb = mix(rgb, lit, 0.75 * net)
    rgb = mix(rgb, (0.230, 0.300, 0.045), 0.85 * step(1.3, 0.6, rib_v))
    rgb = mix(rgb, black, 0.55 * step(2.2, 1.2, main_v))                            # the fingers' shadow
    rgb = mix(rgb, deep, 0.8 * step(0.86, 0.955, t))
    rgb = mix(rgb, gold, step(0.958, 0.985, t))
    # Four false eyes: a feathered gold ring, a black one, and a sea-green pupil with rays.
    for x, yy, radius in ((0.690, -0.030, 0.158), (0.300, -0.385, 0.108)):
        dx, dy = flat[:, 0] - x, flat[:, 1] - yy
        ang = np.arctan2(dy, dx)
        hair = np.sin(ang * 61.0 + 3.0 * np.sin(ang * 17.0))
        d = np.hypot(dx, dy) / radius
        rgb = mix(rgb, black, 0.75 * step(1.30, 1.02, d + 0.05 * hair))
        rgb = mix(rgb, mix(gold, (0.95, 0.72, 0.22), np.clip(hair, 0, 1)), step(1.04, 0.97, d + 0.035 * hair))
        rgb = mix(rgb, black, step(0.72, 0.66, d + 0.025 * hair))
        iris = mix((0.008, 0.090, 0.066), (0.060, 0.350, 0.200), np.clip(1.3 - d * 2.4 + 0.25 * hair, 0, 1))
        rgb = mix(rgb, iris, step(0.45, 0.39, d))
        rgb = mix(rgb, black, step(0.085, 0.055, d))

    def sheet_of(side):
        h = g.copy()
        h[:, :, 0] *= side
        skin = sheet("Skin%d" % side, h, cols)
        el.paint(skin, rgb, 0.90 - 0.30 * step(1.5, 0.6, rib_v))
        along = t
        marks(skin, 1 if side > 0 else 2, along, step(0.0, 0.6, np.abs(flat[:, 0])), np.repeat(np.linspace(-1, 1, rows), cols))
        return skin

    for side in (1, -1):
        out.append(sheet_of(side))
        w = el.Leaves()

        def on_skin(x, y, lift, side=side):
            return (x * side, y, height(x, y) + lift)

        for n_, ((path, r0, r1), line) in enumerate(zip(fingers, lines)):
            radii = [r0 + (r1 - r0) * (k / 33) ** 0.8 for k in range(34)]
            radii = [r * (1.0 + 0.22 * max(0.0, math.sin(k * 0.55 + n_)) ** 8) for k, r in enumerate(radii)]      # knots
            pts = [on_skin(q[0], q[1], radii[k] * 0.55) for k, q in enumerate(line)]
            w.stalk(pts, radii, lambda s_: tuple(mix(bark, barklit, np.array([0.15 + 0.6 * s_]))[0]), lambda s_: 0.20, 9)
            # A pale ridge along the top of each, where the light catches.
            w.stalk([(q[0], q[1], q[2] + radii[k] * 0.78) for k, q in enumerate(pts)], [r * 0.34 for r in radii],
                    lambda s_: barklit, lambda s_: 0.20, 5)
        for line in ribs:
            w.stalk([on_skin(q[0], q[1], 0.003) for q in line], np.linspace(0.0044, 0.0012, len(line)),
                    lambda s_: (0.115, 0.118, 0.028), lambda s_: 0.35, 5)
        # The gold hem, and a thorn at each point of it.
        hem = [(g[i, -1, 0] * side, g[i, -1, 1], g[i, -1, 2]) for i in list(range(0, rows, 3)) + [rows - 1]]
        w.stalk(hem, [0.0052] * len(hem), lambda s_: (0.42, 0.29, 0.052), lambda s_: 0.55, 6)
        for q in (tip, points[1], points[2], points[3], wrist, elbow):
            i, j = skin_at(*q)
            at = np.array([q[0], q[1], g[i, j, 2] + 0.004])
            v = np.array([q[0] - 0.12, q[1] + 0.02, 0.0])
            v /= np.linalg.norm(v)
            w.bead((at[0] * side, at[1], at[2]), 0.0125, barklit, 0.2)
            thorn([(at[0] * side, at[1], at[2]), ((at[0] + v[0] * 0.030) * side, at[1] + v[1] * 0.030, at[2] + 0.010),
                   ((at[0] + v[0] * 0.062) * side, at[1] + v[1] * 0.062, at[2] + 0.004)], 0.011, bark, horn)
        # Great spurs standing up and forward from the joints of the fingers.
        for q, path, r in (((0.385, 0.318), ((-0.030, 0.030, 0.050), (-0.085, 0.045, 0.085)), 0.022),
                           ((0.700, 0.262), ((-0.020, 0.028, 0.035), (-0.062, 0.050, 0.055)), 0.016),
                           ((0.210, 0.140), ((0.030, 0.020, 0.060), (0.095, 0.035, 0.092)), 0.017),
                           ((0.150, -0.100), ((0.030, 0.012, 0.048), (0.090, 0.012, 0.070)), 0.014)):
            i, j = skin_at(*q)
            a = np.array([q[0], q[1], g[i, j, 2] + 0.008])
            thorn([((a[0] + d[0]) * side, a[1] + d[1], a[2] + d[2]) for d in ((0, 0, 0), *path)], r, bark, horn)
        bones = w.make("Bones%d" % side)
        q, _ = el.points(bones)
        # The bones flutter exactly as the skin under them does.
        along = np.array([skin_at(abs(x), y)[1] / (cols - 1) for x, y, _ in q])
        marks(bones, 1 if side > 0 else 2, along, step(0.0, 0.6, np.abs(q[:, 0])))
        out.append(bones)
    pivot = np.array([0.0, 0.390, 0.010])
    for part in out:
        if part.name.startswith(("Skin", "Bones", "Armour")):
            continue
        p, _ = el.points(part)
        head = step(0.330, 0.470, p[:, 1])
        q = (p - pivot) * (1.0 + np.array([0.46, 0.14, 0.34]) * head[:, None])
        a = -0.22 * head
        y_, z_ = q[:, 1] * np.cos(a) - q[:, 2] * np.sin(a), q[:, 1] * np.sin(a) + q[:, 2] * np.cos(a)
        el.put(part, pivot + np.stack([q[:, 0], y_, z_], axis=1))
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
    fewer(ob, 64000)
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
            red = lambda t: (0.19 + 0.42 * t, 0.025 + 0.12 * t, 0.030 + 0.045 * t)
            w.stalk(line, np.linspace(0.016, 0.004, 9), red, lambda t: 0.6, 6)
            for k in range(1, 9):
                for q in range(6):
                    a = q / 6 * math.tau + k
                    out_dir = (Vector((math.cos(a), 0.3 * math.sin(a), math.sin(a))) + way * 0.6).normalized()
                    r = 0.085 * (1.05 - k / 9) + 0.02
                    # Two ranks of fine filaments along each branch of a gill.
                    for sign in (-1, 1):
                        for u in (0.42, 0.68):
                            base = line[k] + out_dir * r * u
                            tip = base + sign * way.cross(out_dir) * r * 0.38 + out_dir * 0.018
                            w.stalk([base, tip], [0.0028, 0.0005], red, lambda t: 0.85, 4)
                    w.stalk([line[k], line[k] + out_dir * r * 0.55, line[k] + out_dir * r + Vector((0, 0, -0.02))], [0.0042, 0.0028, 0.0008], red, lambda t: 0.7 + 0.25 * t, 3)
    gills = w.make("Gills", 0.0)
    marks(gills, 0, 0, 0, 0.6)
    # The garden: sedge and moss rooted in the silt it carries.
    w = el.Leaves()
    tree = [q for q, k in zip(p, n) if k[2] > 0.86 and -0.42 < q[1] < 0.46 and abs(q[0]) < 0.21]
    for i in range(320):
        q = tree[rng.randrange(len(tree))]
        tall = rng.uniform(0.05, 0.15) * (1.15 - abs(q[0]) * 2.6)
        a = rng.uniform(0, math.tau)
        dry = rng.random()
        w.blade(Vector(q) - Vector((0, 0, 0.004)), (math.cos(a), math.sin(a), 0), (0, 0, 1), tall, 0.0042, rng.uniform(0.3, 1.0),
                lambda t, j, d=dry: tuple(mix((0.055, 0.110, 0.022), (0.36, 0.31, 0.10), np.array([0.6 * d + 0.35 * t]))[0]), lambda t: 0.8, 4, 0.3)
    garden = w.make("Garden", 0.0)
    marks(garden, 0, 0, 0, 0.8)
    return [ob, gills, garden]


def pelt(name, ob, rgb, sky, lengths, part, along, hold, across, count, rng, snow):
    """A coat over a skin: `count` tapered locks rooted on it, each lying down and back from where it grows,
    coloured from the skin under it and moved with it. `lengths` is how long the hair is at each point of the
    skin, 0 where it is bare."""
    p, n = el.points(ob)
    ob.data.calc_loop_triangles()
    tri = np.array([t.vertices for t in ob.data.loop_triangles])
    a, b, c = (p[tri[:, i]] for i in range(3))
    area = np.linalg.norm(np.cross(b - a, c - a), axis=1) * 0.5
    long = lengths[tri].mean(axis=1)
    # Short hair needs more locks to cover the same ground.
    share = np.where(long > 0.004, area / np.clip(long, 0.03, 0.2), 0.0)
    draw = np.random.default_rng(rng.randrange(1 << 30))
    pick = draw.choice(len(tri), count, p=share / share.sum())
    bary = draw.random((count, 2))
    bary = np.where((bary.sum(axis=1) > 1)[:, None], 1 - bary, bary)
    bary = np.concatenate([1 - bary.sum(axis=1, keepdims=True), bary], axis=1)
    at = lambda v: (v[tri[pick]] * (bary[:, :, None] if v.ndim > 1 else bary)).sum(axis=1)
    near = tri[pick, bary.argmax(axis=1)]          # (what cannot be blended is taken from the nearest corner)
    root, out, tone, lit, length = at(p), at(n), at(rgb), at(sky), at(lengths)
    out /= np.linalg.norm(out, axis=1, keepdims=True)
    clump = fbm(root * 17.0, 61, 3)
    length = length * np.clip(1.0 + 0.7 * clump, 0.6, 1.5) * draw.uniform(0.75, 1.25, count)

    down = np.array([0.0, -0.45, -0.90])
    lie = down - out * (out @ down)[:, None] + np.stack([noise(root * 23.0, 62 + i) for i in range(3)], axis=1) * 0.35
    lie /= np.maximum(np.linalg.norm(lie, axis=1, keepdims=True), 1e-4)
    start = root - out * 0.005
    mid = start + (lie * 0.58 + out * 0.24) * length[:, None]
    hang = lie * 0.55 + np.array([0.0, -0.08, -0.45]) + out * 0.06
    tip = mid + hang * (length * 0.62)[:, None]
    mid[:, 2], tip[:, 2] = np.maximum(mid[:, 2], 0.006), np.maximum(tip[:, 2], 0.004)
    side = np.cross(out, lie)
    side /= np.maximum(np.linalg.norm(side, axis=1, keepdims=True), 1e-4)
    wide = (0.0050 + 0.105 * length)[:, None]
    # Root, a ridged middle and the point: seven corners, six faces.
    verts = np.stack([start - side * wide, start + out * wide * 0.5, start + side * wide,
                      mid - side * wide * 0.7, mid + out * wide * 0.45, mid + side * wide * 0.7, tip], axis=1)
    shape = ((0, 3, 4, 1), (1, 4, 5, 2), (3, 6, 4), (4, 6, 5))
    faces = [tuple(i * 7 + k for k in f) for i in range(count) for f in shape]

    shade = np.clip(0.5 + 0.9 * fbm(root * 7.0, 66, 3) + draw.uniform(-0.3, 0.3, count), 0, 1)
    base = tone * (0.74 + 0.48 * shade)[:, None]
    end = mix(tone, (0.86, 0.76, 0.58), 0.25 + 0.55 * shade)
    frost = step(0.35, 0.95, out[:, 2] + 0.5 * fbm(root * 13, 15, 4)) * step(0.16, 0.34, root[:, 2])
    end = mix(end, snow, 0.75 * frost)
    base = mix(base, snow, 0.25 * frost)
    col = np.stack([base, base, base, mix(base, end, 0.55), mix(base, end, 0.55), mix(base, end, 0.55), end], axis=1)
    col = col * lit[:, None, None]

    me = bpy.data.meshes.new(name)
    me.from_pydata(verts.reshape(-1, 3).tolist(), [], faces)
    me.update()
    fur = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(fur)
    el.smooth(fur)
    el.paint(fur, col.reshape(-1, 3), 0.02)
    # Lit as the hide it grows from is, so the coat shades as one soft body and not as thousands of slivers.
    soft = out + np.array([0.0, 0.0, 0.15])
    soft /= np.linalg.norm(soft, axis=1, keepdims=True)
    me.normals_split_custom_set_from_vertices(np.repeat(soft, 7, axis=0).tolist())
    each = lambda v: np.repeat(np.asarray(v)[near], 7)
    marks(fur, each(part), each(along), each(hold), each(across))
    return fur


# The ornadon's shell: a dome over (0, OR_Y, OR_Z), with these half widths across, along and up.
OR_Y, OR_Z, OR_A, OR_B, OR_C = -0.14, 0.58, 0.62, 0.82, 0.73


def ornadon():
    """A gentle giant of the cold forests: a high dome of ringed, knobbed shields frosted with snow, pillar legs
    under a thick winter coat, a long low neck to browse the firs with, a soft muzzle between two curved tusks, a gold blaze round each
    mild eye and a broad flat tail."""
    hide, fold, pale = (0.47, 0.385, 0.29), (0.185, 0.140, 0.100), (0.72, 0.63, 0.50)
    tan, russet, cream, groove = (0.43, 0.260, 0.135), (0.27, 0.090, 0.042), (0.70, 0.55, 0.36), (0.075, 0.038, 0.022)
    snow, ivory, gold = (0.84, 0.86, 0.90), (0.70, 0.57, 0.37), (0.85, 0.36, 0.010)
    rng = el.rng_of("ornadon")
    centre = Vector((0.0, OR_Y, OR_Z))

    def head_at(x, y, z):
        """Where a point of the head, laid out about (0, 1.04, 0.56), ends up: drawn in close on a short neck."""
        return (x * 1.40, 0.935 + (y - 1.04) * 0.79, 0.588 + (z - 0.56) * 1.08)

    def egg(at, r):
        return (*head_at(*at), r[0] * 1.40, r[1] * 0.91, r[2] * 1.17)

    def dome(turn, high, out=0.0):
        """A point of the shell, `turn` round from ahead, `high` up from its rim (both radians), `out` proud of it."""
        p = Vector((OR_A * math.cos(high) * math.sin(turn), OR_B * math.cos(high) * math.cos(turn), OR_C * math.sin(high)))
        n = Vector((p.x / OR_A ** 2, p.y / OR_B ** 2, p.z / OR_C ** 2)).normalized()
        # The rim lifts over the shoulders, where the neck and forelegs come out.
        lift = 0.075 * max(math.cos(turn), 0.0) ** 2 * (1.0 - math.sin(high)) ** 2
        return centre + p + n * out + Vector((0, 0, lift))

    # The body: skin under the shell, pillar legs, the long neck and the head.
    s = Solid((0, -0.92, -0.02), (0.66, 1.56, 1.06), STEP)
    s.ball((0, -0.14, 0.640), (0.400, 0.630, 0.240), 0.06)
    s.tube([(0, 0.360, 0.660, 0.235, 0.205, 0.215), (0, 0.580, 0.655, 0.190, 0.180, 0.200), (0, 0.720, 0.630, 0.152, 0.145, 0.170),
            (0, 0.850, 0.598, 0.152, 0.145, 0.162)], 0.05, 30)
    # The head: a broad crown and cheeks running into a short, blunt muzzle.
    def lump(at, r, k, turn=(0, 0, 0)):
        e = egg(at, r)
        s.ball(e[:3], e[3:], k, turn)

    lump((0, 1.040, 0.560), (0.135, 0.155, 0.125), 0.05, (-20, 0, 0))
    s.tube([egg((0, 1.040, 0.555), (0.130, 0.110, 0.100)), egg((0, 1.170, 0.490), (0.114, 0.100, 0.092)), egg((0, 1.270, 0.420), (0.110, 0.094, 0.078)),
            egg((0, 1.315, 0.385), (0.096, 0.072, 0.064))], 0.04, 30)
    lump((0.054, 1.280, 0.385), (0.068, 0.080, 0.064), 0.025)                        # the fat of the upper lip
    lump((0.096, 1.090, 0.622), (0.042, 0.066, 0.030), 0.03, (-20, 0, 0))            # the brow over the eye
    lump((0.090, 1.095, 0.478), (0.052, 0.095, 0.054), 0.04, (-26, 0, 0))            # the root of the tusk
    s.tube([egg((0, 0.985, 0.485), (0.090, 0.050, 0.056)), egg((0, 1.140, 0.392), (0.076, 0.034, 0.042)), egg((0, 1.255, 0.322), (0.060, 0.024, 0.028))], 0.015, 24)
    fore = [(0.270, 0.390, 0.580), (0.385, 0.440, 0.310), (0.425, 0.475, 0.040)]
    hind = [(0.270, -0.520, 0.580), (0.370, -0.555, 0.310), (0.400, -0.535, 0.040)]
    for leg, r in ((fore, 0.160), (hind, 0.166)):
        (x0, y0, z0), (x1, y1, z1), (x2, y2, z2) = leg
        s.tube([(x2, y2, z2, r * 1.12, r * 1.16, r * 1.16), (x2, y2, z2 + 0.085, r * 0.93, r * 0.95, r * 0.95),
                (x1, y1, z1, r * 0.94, r * 0.98, r * 0.98), (x0, y0, z0, r * 0.88, r * 1.15, r * 1.15)], 0.05, 30)
        for a in (-52, -18, 18, 52):
            t = math.radians(a)
            s.ball((x2 + r * 0.98 * math.sin(t), y2 + r * 1.06 * math.cos(t), 0.042), (0.052, 0.060, 0.052), 0.018)
    s.floor(0.0)
    s.work()
    s.ball(head_at(0.030, 1.352, 0.412), (0.015, 0.015, 0.011), 0.005, cut=True)      # nostrils
    s.tube([(*head_at(x, y, z), r * 1.22, t, t) for x, y, z, r, t in ((0.000, 1.385, 0.338, 0.085, 0.006), (0.064, 1.300, 0.336, 0.056, 0.006),
                                                               (0.104, 1.180, 0.405, 0.032, 0.005), (0.112, 1.085, 0.446, 0.022, 0.003))], 0.006, 24, cut=True)
    ob = meshed(s, "ornadon")
    legs = mirrored([fore, hind])

    def where(p):
        part, along, hold = limb_marks(p, legs, 0.45)
        leg = (p[:, 2] < 0.56) & (np.abs(p[:, 0]) > 0.20) & (p[:, 1] < 0.68) & (p[:, 1] > -0.78)
        return part, along, np.where(leg, hold, 0.0), leg

    p, n = el.points(ob)
    swell(ob, 0.007 * fbm(p * np.array([26.0, 26.0, 9.0]), 5, 3))     # the lie of the hair, in the skin under it
    fewer(ob, 46000)
    p, n = el.points(ob)
    part, along, hold, leg = where(p)
    q = np.stack([p[:, 0] / 1.40, 1.04 + (p[:, 1] - 0.935) / 0.79, 0.56 + (p[:, 2] - 0.588) / 1.08], axis=1)     # head_at, undone
    rgb = mix(hide, pale, np.clip(0.30 + 0.9 * fbm(p * 6, 8, 4), 0, 1) * 0.75)
    # A darker mane over the neck and a skirt under the belly; the legs browner toward the feet.
    mane = step(0.42, 0.60, p[:, 1]) * step(1.00, 0.86, p[:, 1]) * ~leg
    belly = step(0.66, 0.50, p[:, 2]) * step(0.62, 0.46, p[:, 1]) * ~leg
    rgb = mix(rgb, tan, np.clip(0.65 * np.maximum(mane, belly) + 0.45 * fbm(p * 4, 9, 3), 0, 0.8))
    rgb = mix(rgb, tan, 0.30 * leg)
    rgb = mix(rgb, fold, 0.25 * step(0.34, 0.06, p[:, 2]) * leg)
    rgb = mix(rgb, pale, 0.6 * step(1.19, 1.31, q[:, 1]))                           # a paler muzzle
    side = np.abs(q) * np.array([1, 0, 0]) + q * np.array([0, 1, 1])
    blaze = np.linalg.norm((side - np.array([0.120, 1.075, 0.582])) * np.array([0.7, 0.85, 1.25]), axis=1) + 0.030 * fbm(p * 38, 19, 3)
    rgb = mix(rgb, gold, 0.95 * step(0.074, 0.052, blaze) * step(0.050, 0.085, np.abs(q[:, 0])))
    mouth = step(0.014, 0.004, np.abs(q[:, 2] - (0.338 + (1.33 - q[:, 1]) * 0.45))) * step(1.08, 1.16, q[:, 1])
    rgb = mix(rgb, fold, 0.8 * mouth)
    nostril = np.linalg.norm(side - np.array([0.030, 1.350, 0.412]), axis=1)
    rgb = mix(rgb, (0.020, 0.012, 0.009), step(0.022, 0.011, nostril))
    frost = step(0.45, 0.90, n[:, 2] + 0.45 * fbm(p * 13, 15, 4)) * step(0.16, 0.34, p[:, 2])
    rgb = mix(rgb, snow, 0.45 * frost)
    sky = 0.58 + 0.42 * el.open_sky(ob, 0.3, 32, True)
    el.paint(ob, rgb, 0.02, sky)
    head = step(0.52, 0.66, p[:, 1]) * ~leg
    marks(ob, np.where(leg, part, 0), along, hold, head)
    out = [ob]

    # The coat. How long it grows: shaggy on the neck, belly and upper legs, short on the face, none on the
    # lips, nostrils, eyes, tusk roots or soles.
    face = step(0.92, 1.02, q[:, 1]) * ~leg
    length = np.where(leg, 0.070 + 0.050 * step(0.20, 0.34, p[:, 2]), 0.085)
    length = np.where(belly > 0.5, 0.150, length)
    length = np.where(mane > 0.5, np.where(n[:, 2] < -0.15, 0.165, 0.095), length)
    length = mix(length[:, None], 0.040, face)[:, 0]
    length = mix(length[:, None], 0.014, step(1.17, 1.25, q[:, 1]) * ~leg)[:, 0]
    eye_at = np.array([0.0, head_at(0, 1.110, 0)[1], head_at(0, 0, 0.570)[2]])
    eyes = np.linalg.norm((p - eye_at) * np.array([0, 1, 1]), axis=1) + np.where(np.abs(p[:, 0]) < 0.10, 1.0, 0.0)
    length = length * (0.25 + 0.75 * step(0.07, 0.15, eyes)) * (0.35 + 0.65 * step(0.055, 0.085, blaze))      # (the gold shows)
    bare = (eyes < 0.052) | (mouth > 0.2) | (nostril < 0.030) | (q[:, 1] > 1.315) & ~leg
    bare |= np.linalg.norm(side - np.array([0.100, 1.110, 0.470]), axis=1) < 0.050
    bare |= p[:, 2] < 0.040
    inside = ((p[:, 0] / OR_A) ** 2 + ((p[:, 1] - OR_Y) / OR_B) ** 2 + ((p[:, 2] - OR_Z) / OR_C) ** 2 < 0.93) & (p[:, 2] > OR_Z + 0.03)
    length = np.where(bare | inside, 0.0, length)
    out.append(pelt("Coat", ob, rgb, sky, length, np.where(leg, part, 0), along, hold, head, 13000, rng, snow))

    # The shell: its dark inner skin first, then the shields, each a ringed boss with a knob at its heart.
    w = el.Leaves()
    around_n, up_n = 72, 20
    verts, faces = [], []
    for i in range(up_n):
        high = i / (up_n - 1) * math.pi / 2
        for k in range(around_n):
            verts.append(dome(math.tau * k / around_n, high, -0.012))
            if i:
                a, b = (i - 1) * around_n + k, (i - 1) * around_n + (k + 1) % around_n
                faces.append((a, a + around_n, b + around_n, b))
    faces = [f[::-1] for f in faces]
    w.add(verts, faces, tuple(mix(tan, groove, 0.55)), 0.02)
    base = len(verts)
    under = [dome(math.tau * k / around_n, 0.0, -0.014) for k in range(around_n)] + [Vector((0, OR_Y, OR_Z + 0.06))]
    w.add(under, [(k, (k + 1) % around_n, around_n) for k in range(around_n)], tuple(groove), 0.02)

    # (radius, height, colour) from the edge of one shield to its knob
    profile = ((1.10, -0.10, "groove"), (1.00, 0.12, "edge"), (0.90, 0.24, "ridge"), (0.76, 0.25, "body"), (0.68, 0.13, "groove"),
               (0.60, 0.29, "ridge"), (0.47, 0.34, "body"), (0.39, 0.23, "groove"), (0.31, 0.39, "body"), (0.19, 0.55, "body"), (0.09, 0.74, "knob"))

    def boss(w, mid, east, north, up, size, red, bend):
        """One ringed shield lying flat at `mid`, with a knob at its heart."""
        shade = rng.uniform(-0.12, 0.12)
        body = mix(mix(tan, russet, red), cream if shade > 0 else russet, abs(shade) * 2.0)
        colour = {"groove": tuple(mix(groove, russet, 0.30)), "edge": tuple(mix(body, groove, 0.30)), "body": tuple(body),
                  "ridge": tuple(mix(body, cream, 0.62)), "knob": tuple(mix(cream, body, 0.25))}
        sides = 24
        verts, faces, colors = [], [], []
        for level, (r, h, name) in enumerate(profile):
            for k in range(sides):
                a = math.tau * k / sides
                # Six blunt corners, softened toward the knob.
                corner = 1.0 + 0.075 * r * math.cos(6 * a)
                x, y = math.cos(a) * size * r * corner, math.sin(a) * size * r * corner
                drop = bend * (x * x + y * y) * 0.5
                verts.append(mid + east * x + north * y + up * (h * size * 0.62 - drop + 0.006))
                grain = 0.90 + 0.20 * abs(math.sin(a * 11.0 + level * 2.1 + shade * 50.0))
                colors.append(tuple(c * grain for c in colour[name]))
                if level:
                    j, m = (level - 1) * sides + k, (level - 1) * sides + (k + 1) % sides
                    faces.append((j, m, m + sides, j + sides))
        verts.append(mid + up * (0.90 * size * 0.62 + 0.006))
        colors.append(tuple(cream))
        top = len(verts) - 1
        faces += [(top - sides + k, top - sides + (k + 1) % sides, top) for k in range(sides)]
        w.add(verts, faces, lambda i: colors[i], 0.02)

    def shield(turn, high, size, red):
        mid = dome(turn, high)
        east = (dome(turn + 0.02, high) - dome(turn - 0.02, high)).normalized()
        north = (dome(turn, min(high + 0.02, 1.55)) - dome(turn, high - 0.02)).normalized()
        up = east.cross(north).normalized()
        if up.dot(mid - centre) < 0:
            up = -up
        north = up.cross(east).normalized()
        boss(w, mid, east, north, up, size, red, 0.5 * (1 / 0.60 + 1 / 0.75))

    # Rows from the rim to the crown, each turned half a shield from the last, and as many as fit round it.
    high, row = 0.135, 0
    while high < 1.36:
        ring = [dome(math.tau * k / 90, high) for k in range(91)]
        round_it = sum((b - a).length for a, b in zip(ring[:-1], ring[1:]))
        size = 0.090 - 0.010 * (high / 1.4)
        count = max(int(round(round_it / (size * 2.02))), 5)
        # Spaced by distance along the row, not by angle, so they stay the same size at the ends.
        gone = np.concatenate([[0.0], np.cumsum([(b - a).length for a, b in zip(ring[:-1], ring[1:])])])
        for k in range(count):
            at = (k + 0.5 * (row % 2)) / count * round_it
            turn = float(np.interp(at, gone, np.linspace(0, math.tau, 91)))
            red = max(0.0, 1.05 - 1.05 * high) * (0.65 + 0.35 * rng.random())
            shield(turn, high, size * rng.uniform(0.96, 1.04), red)
        step_up = (dome(math.pi / 2, high + 0.01) - dome(math.pi / 2, high)).length / 0.01
        high += size * 1.74 / max(step_up, 0.3)
        row += 1
    # The crest, where the rows close: shields along the ridge of the back, no skin between.
    for turn, high in ((0.0, 1.38), (math.pi, 1.38), (math.pi / 2, 1.43), (-math.pi / 2, 1.43)):
        shield(turn, high, 0.078, 0.0)
    shield(0.0, math.pi / 2 - 0.001, 0.100, 0.0)
    shell = w.make("Shell", 0.07)
    # Snow settles on whatever faces the sky, deeper on the crown and in the joints.
    p, n = el.points(shell)
    col = np.array(w.c)
    lit = 0.35 + 0.65 * el.open_sky(shell, 0.07, 24)
    lying = step(0.50, 1.02, n[:, 2] + 0.55 * fbm(p * 9, 41, 4) + 0.75 * (p[:, 2] - 1.08))
    dust = step(0.20, 0.65, fbm(p * 46, 43, 3) + 0.6 * n[:, 2] - 0.25)
    col = mix(col, snow, np.clip(0.88 * lying + 0.30 * dust * step(0.0, 0.6, n[:, 2]), 0, 0.93))
    el.paint(shell, col, 0.02, lit)
    marks(shell)
    out.append(shell)

    # The hem: a heavy pale rim of worn plates round the foot of the dome.
    w = el.Leaves()
    plates = 34
    for i in range(plates):
        a, b = math.tau * i / plates, math.tau * (i + 1) / plates
        line = [dome(a + (b - a) * t, 0.015, 0.006 + 0.012 * math.sin(math.pi * t)) for t in np.linspace(0.02, 0.98, 9)]
        drop = [-0.016 - 0.008 * math.sin(math.pi * t) for t in np.linspace(0, 1, 9)]
        tint = tuple(mix(cream, tan, rng.uniform(0.15, 0.65)))
        w.stalk([q + Vector((0, 0, d)) for q, d in zip(line, drop)], [0.024 + 0.022 * math.sin(math.pi * t) ** 0.4 for t in np.linspace(0, 1, 9)],
                lambda t, c=tint: tuple(mix(c, groove, 0.55 if t < 0.06 or t > 0.94 else 0.0)), lambda t: 0.02, 10)
    # ..and soft drifts of old snow lying on the crown and caught along the hem.
    for i in range(110):
        turn = rng.uniform(0, math.tau)
        crown = i < 60
        high = math.asin(rng.uniform(0.86, 1.0)) if crown else rng.uniform(0.03, 0.07)
        at = dome(turn, high, rng.uniform(0.022, 0.034) if crown else 0.040)
        r = rng.uniform(0.012, 0.030) if crown else rng.uniform(0.010, 0.022)
        w.bead(at, r, tuple(mix(snow, (0.66, 0.72, 0.82), rng.random() * 0.4)), 0.02, 0.30, (at - centre).normalized(), 2)
    hem = w.make("Hem", 0.05)
    marks(hem)
    out.append(hem)

    # The tail: a heavy flat blade, thick at the root, armoured like the back it leaves.
    w = el.Leaves()
    spine = ((-0.80, 0.650, 0.300, 0.190), (-0.98, 0.645, 0.300, 0.150), (-1.18, 0.648, 0.240, 0.104),
             (-1.38, 0.668, 0.155, 0.066), (-1.54, 0.694, 0.076, 0.036), (-1.64, 0.712, 0.008, 0.008))
    ty, tz, tw, th = (np.array(c)[::-1] for c in zip(*spine))

    def across_tail(y):
        return float(np.interp(y, ty, tw)), float(np.interp(y, ty, tz)), float(np.interp(y, ty, th))

    def on(px, y, lift=0.0):
        """A point on the top of the tail."""
        wide, z, thick = across_tail(y)
        return Vector((px, y, z + thick * math.sqrt(max(1 - min(abs(px) / max(wide, 1e-4), 1.0) ** 2.5, 0.0)) + lift))

    rows, cols = 60, 48
    verts, faces = [], []
    for r in range(rows):
        y = -0.70 + (-1.64 + 0.70) * r / (rows - 1)
        wide, z, thick = across_tail(y)
        for k in range(cols):
            a = math.tau * k / cols
            c_, s_ = math.cos(a), math.sin(a)
            verts.append(Vector((wide * math.copysign(abs(c_) ** 0.8, c_), y, z + thick * s_ * (1.0 if s_ > 0 else 0.6))))
            if r:
                j, m = (r - 1) * cols + k, (r - 1) * cols + (k + 1) % cols
                faces.append((j, m, m + cols, j + cols))
    faces.append(tuple(range((rows - 1) * cols, rows * cols))[::-1])
    w.add(verts, faces, tuple(mix(tan, groove, 0.35)), 0.02)
    # Rows of thick plates, laid from the tip forward, each with its free edge lifted over the one behind.
    y, row = -1.54, 0
    while y < -0.84:
        wide = across_tail(y)[0]
        long = 0.085 + 0.20 * wide
        count = max(int(round(wide * 2 / 0.125)), 1)
        for k in range(count):
            x = ((k + 0.5) / count * 2 - 1) * wide * 0.90 + (0.012 if row % 2 else -0.012) * (count > 1)
            half = wide * 0.98 / count
            tint = mix(mix(tan, cream, rng.uniform(0.05, 0.50)), russet, rng.uniform(0.0, 0.25))
            face = [on(x - half, y + 0.035, 0.003), on(x, y + 0.050, 0.006), on(x + half, y + 0.035, 0.003),
                    on(x + half * 0.92, y - long * 0.55, 0.026), on(x, y - long, 0.036), on(x - half * 0.92, y - long * 0.55, 0.026)]
            ridge = on(x, y - long * 0.45, 0.044)
            under = [q - Vector((0, 0, 0.020)) for q in face[3:]]
            colours = ([tuple(mix(tint, groove, 0.45))] * 3 + [tuple(mix(tint, cream, 0.55))] * 3 + [tuple(tint)]
                       + [tuple(mix(tint, groove, 0.60))] * 3)
            sides = [(i, (i + 1) % 6, 6) for i in range(6)] + [(3, 7, 8, 4), (4, 8, 9, 5), (2, 7, 3), (5, 9, 0)]
            w.add(face + [ridge] + under, sides, lambda i: colours[i], 0.02)
        y += long * 0.66
        row += 1
    # The shell's own shields run on down the middle, smaller and smaller.
    for y, size in ((-0.93, 0.086), (-1.07, 0.074), (-1.20, 0.062), (-1.31, 0.050), (-1.41, 0.039)):
        mid = on(0.0, y, 0.030)
        north = (on(0.0, y + 0.03) - on(0.0, y - 0.03)).normalized()
        east = Vector((1, 0, 0))
        boss(w, mid, east, north, east.cross(north).normalized(), size, 0.35, 4.0)
    # A scalloped rim down both edges, as round the foot of the dome.
    for side_ in (1, -1):
        y = -0.82
        while y > -1.54:
            step_ = 0.050 + 0.22 * across_tail(y)[0]
            line = []
            for t in np.linspace(0.04, 0.96, 7):
                at = y - step_ * t
                wide, z, _ = across_tail(at)
                line.append(Vector((side_ * (wide + 0.006 + 0.012 * math.sin(math.pi * t)), at, z)))
            thick = 0.010 + 0.075 * across_tail(y)[0]
            tint = tuple(mix(cream, tan, rng.uniform(0.15, 0.60)))
            w.stalk(line, [thick * (0.6 + 0.4 * math.sin(math.pi * t) ** 0.4) for t in np.linspace(0, 1, 7)],
                    lambda t, c=tint: tuple(mix(c, groove, 0.5 if t < 0.1 or t > 0.9 else 0.0)), lambda t: 0.02, 8)
            y -= step_
    tail = w.make("Tail", 0.06)
    p, n = el.points(tail)
    col = mix(np.array(w.c), snow, 0.80 * step(0.55, 1.05, n[:, 2] + 0.55 * fbm(p * 11, 51, 4)))
    el.paint(tail, col, 0.02, 0.50 + 0.50 * el.open_sky(tail, 0.08, 24))
    marks(tail, 0, 0, 0, -1.0)
    out.append(tail)

    # Tusks, eyes, lids and toenails.
    w = el.Leaves()
    nails = el.Leaves()
    for side_ in (1, -1):
        path = [head_at(*q) for q in ((0.096, 1.100, 0.478), (0.130, 1.165, 0.400), (0.152, 1.230, 0.305), (0.158, 1.295, 0.232), (0.148, 1.365, 0.208))]
        line = spline([(x, y, z, 0, 0, 0) for x, y, z in path], 22)[:, :3]
        w.stalk([Vector((q[0] * side_, q[1], q[2])) for q in line], [0.044 * (1 - 0.82 * t ** 1.6) for t in np.linspace(0, 1, 22)],
                lambda t: tuple(mix((0.30, 0.20, 0.11), ivory, min(t * 2.2, 1.0))), lambda t: 0.1, 14)
        hit = BVHTree.FromObject(ob, bpy.context.evaluated_depsgraph_get()).ray_cast(Vector((side_ * 0.5, head_at(0, 1.110, 0)[1], head_at(0, 0, 0.570)[2])), Vector((-side_, 0, 0)))[0]
        x = abs(hit.x) if hit else 0.118
        eye = Vector((side_ * (x - 0.004), head_at(0, 1.110, 0)[1], head_at(0, 0, 0.570)[2]))
        w.bead(eye, 0.028, (0.012, 0.007, 0.004), 0.5, 0.55, (side_, 0.25, 0.05), 3)
        w.bead(eye + Vector((side_ * 0.015, 0.009, 0.008)), 0.0055, (0.85, 0.82, 0.75), 0.5, level=2)
        for lift, r, arc in ((0.024, 0.0105, 1.0), (-0.024, 0.0070, 0.7)):      # heavy, mild lids
            lid = [eye + Vector((side_ * (0.004 + 0.006 * math.sin(math.pi * t)), 0.038 - 0.076 * t, lift * (0.25 + 0.75 * math.sin(math.pi * t) * arc)))
                   for t in np.linspace(0, 1, 9)]
            w.stalk(lid, [r * (0.5 + 0.5 * math.sin(math.pi * t)) for t in np.linspace(0, 1, 9)], lambda t: tuple(mix(hide, fold, 0.45)), lambda t: 0.2, 7)
    for i, (leg, r) in enumerate(((fore, 0.160), (fore, 0.160), (hind, 0.166), (hind, 0.166))):
        side_ = 1 if i % 2 == 0 else -1
        x2, y2, _ = leg[2]
        nails = el.Leaves()
        for a in (-52, -18, 18, 52):
            t = math.radians(a)
            out_way = Vector((math.sin(t) * side_, math.cos(t), 0))
            root = Vector((x2 * side_, y2, 0.052)) + Vector((out_way.x * (r * 0.98 + 0.035), out_way.y * (r * 1.06 + 0.035), 0))
            nails.stalk([root, root + out_way * 0.022 + Vector((0, 0, -0.016)), root + out_way * 0.034 + Vector((0, 0, -0.045))],
                        [0.030, 0.023, 0.004], lambda t: tuple(mix((0.32, 0.23, 0.15), ivory, t)), lambda t: 0.05, 10)
        claw = nails.make("Nails%d" % i)
        q, _ = el.points(claw)
        marks(claw, (1 if side_ > 0 else 2) + (0 if i < 2 else 2), 1.0, 1.0)
        out.append(claw)
    face = w.make("Face")
    marks(face, 0, 0, 0, 1.0)
    out.append(face)
    return out


def gloamstrider():
    """The knocking in the hill. Knuckled forefeet, a vaulted sounding chamber and a throat like a bell."""
    # The pleats run right round the abdomen. Cut the mouth back past the eyes so the
    # throat stays dark even when the animal looks up into the light at the cave door.
    s = Solid((0, -1.26, 0.04), (0.60, 0.98, 1.15), 0.009)
    s.ball((0, -0.64, 0.57), (0.465, 0.555, 0.47), 0.065, (-10, 0, 0))
    s.ball((0, 0.035, 0.55), (0.355, 0.495, 0.30), 0.065)
    s.ball((0, 0.48, 0.635), (0.316, 0.356, 0.365), 0.08)
    s.ball((0, 0.685, 0.805), (0.248, 0.19, 0.152), 0.05)
    s.ball((0.205, 0.641, 0.57), (0.105, 0.16, 0.219), 0.04, (12, 0, 0))
    s.ball((0, 0.641, 0.389), (0.222, 0.182, 0.097), 0.04)
    s.ball((0, 0.845, 0.587), (0.174, 0.341, 0.227), 0.016, (10, 0, 0), cut=True)
    ob = meshed(s, "gloamstrider")
    p, _ = el.points(ob)

    def plates(p):
        x, y, z = p.T
        return (0.5 + 0.5 * np.sin(36 * (y + 0.32 * abs(x) - 0.16 * z + 0.03 * np.cos(17 * x)))) ** 0.38

    swell(ob, 0.023 * plates(p) * step(0.46, 0.24, p[:, 1]) + 0.007 * fbm(p * 9, 3, 3))
    fewer(ob, 39000)
    p, _ = el.points(ob)
    x, y, z = p.T
    soot, slate, steel = (0.026, 0.020, 0.027), (0.108, 0.145, 0.146), (0.34, 0.39, 0.356)
    horn, rust, ivory = (0.055, 0.033, 0.023), (0.34, 0.071, 0.037), (0.91, 0.72, 0.45)
    grain = fbm(p * 12, 5, 4)
    ridge = plates(p) * step(0.51, 0.26, y)
    rgb = mix(soot, slate, np.clip(0.38 + ridge * 0.66 + grain * 0.65, 0, 1))
    rgb = mix(rgb, steel, step(0.91, 1.02, ridge + 0.10 * grain) * step(0.44, 0.94, z))
    rgb = mix(rgb, rust, 0.45 * step(0.5, 0.22, z) * (1 - ridge))
    throat = step(1.15, 0.98, (x / 0.186) ** 2 + ((z - 0.587 - 0.17 * (y - 0.845)) / 0.24) ** 2)
    rgb = mix(rgb, mix((0.006, 0.001, 0.003), rust, step(0.59, 0.85, y)), throat * step(0.43, 0.51, y))
    el.paint(ob, rgb, 0.38 + 0.09 * ridge, 0.38 + 0.62 * el.open_sky(ob, 0.18, 28))
    marks(ob)
    out = [ob]

    def taper(w, rows, start, end, rings=12, sides=10, ribs=0):
        curve = spline(rows, rings)
        radius = np.maximum(curve[:, 3], 0.001)
        if ribs:
            radius *= 1 + 0.08 * np.sin(np.linspace(0, math.tau * ribs, rings))
        w.stalk(curve[:, :3], radius, lambda t: mix(start, end, t), lambda t: 0.45, sides)

    def shell(w, name):
        # Worn edges and fine striations in the chitin. Keep the eye glints clean.
        ob = w.make(name)
        p, _ = el.points(ob)
        colour = np.asarray(w.c)
        hard = (colour[:, 0] < 0.45) & (colour[:, 1] > colour[:, 0] * 0.42)
        grain = fbm(p * (38, 35, 12), 20, 3)
        swell(ob, hard * (0.006 * grain + 0.003 * fbm(p * 16, 29, 2)))
        rgb = colour * np.clip(0.87 + 0.74 * grain, 0.32, 1.6)[:, None]
        rgb = mix(rgb, (0.36, 0.23, 0.136), hard * step(0.36, 0.79, grain) * 0.61)
        el.paint(ob, rgb, np.where(hard, 0.28 + 0.17 * grain, 0.47), 0.43 + 0.57 * el.open_sky(ob, 0.11, 24))
        return ob

    def attach(w, name, index, line):
        limb = shell(w, name)
        q, _ = el.points(limb)
        _, along, _ = limb_marks(q, [line], 0.1)
        marks(limb, index, along, 1.0)
        out.append(limb)

    w = el.Leaves()
    # A wet double lip and uneven, interlocking teeth. The upper canines hook
    # back towards the palate. The outer scythes are separate from the teeth.
    for i in range(32):
        a = math.tau * i / 32
        u, v = math.cos(a), math.sin(a)
        root = Vector((0.168 * u, 0.756 + 0.049 * v * v + 0.019 * v, 0.578 + 0.211 * v))
        w.bead(root, 0.031, (0.205, 0.044, 0.027), 0.5, 1.59, (-v, 0, u), 2)
        length = (0.045 + 0.034 * (i % 2)) * (0.49 + 0.75 * abs(v))
        if i in (4, 12):
            length = 0.123
        tip = root + Vector((-u * length * 0.80, 0.010, -v * length))
        taper(w, [(*root, 0.024), (*(root.lerp(tip, 0.43) + Vector((0, 0.034, 0))), 0.014),
                  (*tip, 0.001)], (0.47, 0.245, 0.112), ivory, 7, 8)

    for side in (1, -1):
        def at(x, y, z):
            return Vector((side * x, y, z))

        for x, y, z, r in [(0.060, 0.858, 0.851, 0.032), (0.146, 0.817, 0.86, 0.026),
                           (0.094, 0.758, 0.928, 0.020), (0.215, 0.759, 0.794, 0.023)]:
            c = at(x, y, z)
            d = at(2.2 * x, 1, 0.42).normalized()
            w.bead(c - 0.36 * r * d, 1.54 * r, slate, 0.37, 0.83, d, 3)
            w.bead(c + 0.27 * r * d, 1.14 * r, soot, 0.5, 0.80, d, 2)
            w.bead(c + 0.82 * r * d, 0.69 * r, (1.0, 0.054, 0.008), 0.5, 0.73, d, 3)
            w.bead(c + 1.29 * r * d, 0.24 * r, soot, 0.48, 1.65, (0, 0, 1), 2)
            w.bead(c + 1.33 * r * d + Vector((0.25, 0, 0.22)) * r, r * 0.14, ivory, 0.5, level=2)
        taper(w, [(*at(0.009, 0.849, 0.861), 0.021), (*at(0.138, 0.797, 0.90), 0.043),
                  (*at(0.235, 0.685, 0.899), 0.046), (*at(0.272, 0.509, 1.015), 0.002)], slate, steel)
        for j in range(4):
            taper(w, [(*at(0.171, 0.756, 0.737 - j * 0.064), 0.027),
                      (*at(0.264, 0.69, 0.742 - j * 0.06), 0.041),
                      (*at(0.311, 0.55, 0.779 - j * 0.062), 0.024),
                      (*at(0.30, 0.406, 0.854 - j * 0.062), 0.002)], horn, slate)
        taper(w, [(*at(0.204, 0.622, 0.634), 0.073), (*at(0.227, 0.745, 0.53), 0.089),
                  (*at(0.228, 0.842, 0.444), 0.074), (*at(0.20, 0.90, 0.36), 0.054)], slate, horn, 26, 14, 6)
        taper(w, [(*at(0.223, 0.84, 0.45), 0.069), (*at(0.211, 0.943, 0.311), 0.058),
                  (*at(0.151, 1.046, 0.18), 0.033), (*at(0.055, 1.104, 0.093), 0.001)], horn, (0.17, 0.118, 0.075), 22, 14)
        for j in range(6):
            y = -0.28 - 0.139 * j
            z = 0.57 + 0.46 * math.sqrt(1 - ((y + 0.64) / 0.56) ** 2) - 0.18 * (y + 0.64)
            taper(w, [(*at(0.073, y, z - 0.056), 0.065), (*at(0.103, y - 0.036, z + 0.022), 0.049),
                      (*at(0.162, y - 0.146, z + 0.082), 0.002)], slate, steel)

        palp = el.Leaves()
        rows = [(0.256, 0.67, 0.521, 0.061), (0.319, 0.81, 0.459, 0.061), (0.333, 0.94, 0.354, 0.041),
                (0.428, 1.015, 0.271, 0.031), (0.515, 1.061, 0.285, 0.022),
                (0.564, 1.106, 0.38, 0.014), (0.504, 1.152, 0.45, 0.002)]
        line = [at(*q[:3]) for q in rows]
        taper(palp, [(*v, q[3]) for v, q in zip(line, rows)], (0.15, 0.026, 0.018), (0.47, 0.055, 0.018), 92, 12, 21)
        attach(palp, "Palp%d" % side, 11 if side == 1 else 12, line)

    face = shell(w, "Scythes and crown")
    marks(face)
    out.append(face)

    # Knee, lower hinge and tip fan out around the abdomen. The first pair
    # ends in heavy striking knuckles. The other eight carry the weight.
    legs = [
        ((0.26, 0.43, 0.63), (0.65, 0.73, 0.93), (0.83, 1.00, 0.32), (0.79, 1.05, 0.066)),
        ((0.29, 0.26, 0.58), (0.80, 0.43, 1.12), (1.053, 0.63, 0.46), (1.12, 0.73, 0)),
        ((0.30, 0.07, 0.56), (0.90, 0.035, 1.20), (1.117, 0.08, 0.45), (1.15, 0.12, 0)),
        ((0.29, -0.11, 0.55), (0.82, -0.45, 1.14), (1.05, -0.51, 0.42), (1.13, -0.56, 0)),
        ((0.27, -0.26, 0.52), (0.635, -0.80, 1.02), (0.84, -1.02, 0.38), (0.86, -1.15, 0))]
    for i, joints in enumerate(legs):
        for side in (1, -1):
            w = el.Leaves()
            line = [Vector((side * x, y, z)) for x, y, z in joints]
            hip, knee, shin, foot = line
            bulk = 1.25 if i == 0 else 1.0
            for a, b, profile in [(hip, knee, [0.069, 0.095, 0.066, 0.049, 0.071]),
                                  (knee, shin, [0.070, 0.085, 0.064, 0.038, 0.049]),
                                  (shin, foot, [0.047, 0.057, 0.041, 0.022, 0.002] if i else [0.056, 0.066, 0.054, 0.05, 0.041])]:
                axis = (b - a).normalized()
                ridge = axis.cross(Vector((0, 1, 0))).normalized() * side
                if ridge.z < 0:
                    ridge = -ridge
                rows = [(*(a.lerp(b, t) + ridge * (0.024 * math.sin(math.pi * t))), r * bulk)
                        for t, r in zip((0, 0.19, 0.51, 0.85, 1.0), profile)]
                taper(w, rows, slate, horn, 22, 16)
                # Raised tendons where the leg widens above and below the joint.
                cross = axis.cross(ridge)
                for sign in (-1, 1):
                    d = 0.51 * ridge + sign * 0.81 * cross
                    taper(w, [(*(Vector(q[:3]) + d * q[3]), q[3] * r)
                              for q, r in zip(rows, (0.10, 0.28, 0.20, 0.025, 0.01))], slate, horn, 12, 6)
                # Fluted outer keel down the limb, broken at each hinge.
                taper(w, [(*(Vector(q[:3]) + ridge * (q[3] * 0.89)), max(0.001, q[3] * 0.23))
                          for q in rows], steel, slate, 15, 7)
            w.bead(knee, 0.078 * bulk, slate, 0.49, 1.34, knee - hip, 3)
            w.bead(shin, 0.058 * bulk, horn, 0.38, 1.3, shin - knee, 2)
            for j in (-1, 1):
                d = Vector((side * 0.076, j * 0.081, 0.099 if j == 1 else 0.158))
                taper(w, [(*knee, 0.056 * bulk), (*(knee + d * 0.60), 0.033 * bulk),
                          (*(knee + d + Vector((side * 0.063, -0.023, -0.013))), 0.002)], slate, (0.20, 0.20, 0.156))
                base = shin.lerp(knee, 0.17)
                taper(w, [(*base, 0.037), (*(base + Vector((side * 0.048, j * 0.033, 0.082))), 0.026),
                          (*(base + Vector((side * 0.080, j * 0.057, 0.20))), 0.002)], horn, slate)
            if i == 0:
                w.bead(foot, 0.066, horn, 0.43, 1.68, (1, 0, 0), 3)
                for j in (-1, 1):
                    taper(w, [(*foot, 0.051), (*(foot + Vector((j * 0.077, 0.07, 0.028))), 0.039),
                              (*(foot + Vector((j * 0.146, 0.118, -0.044))), 0.002)], slate, ivory)
                for j in (-1.5, -0.5, 0.5, 1.5):
                    knuckle = foot + Vector((0.051 * j, 0.041, 0.007))
                    taper(w, [(*knuckle, 0.034), (*(knuckle + Vector((0.014 * j, 0.061, 0.012))), 0.022),
                              (*(knuckle + Vector((0.025 * j, 0.104, -0.073))), 0.002)], horn, ivory)
            k = 2 * i + (1 if side == 1 else 2)
            attach(w, "Leg%d" % k, k, line)
    return out


# The Beyunga's hull from snout to the root of the flukes: (y, half width, top, height of its widest part, bottom).
BEYUNGA_HULL = ((-1.035, 0.004, 0.018, 0.010, 0.002), (-0.975, 0.024, 0.036, 0.010, -0.016), (-0.860, 0.038, 0.046, 0.002, -0.032),
                (-0.680, 0.060, 0.056, -0.012, -0.056), (-0.480, 0.090, 0.064, -0.025, -0.088), (-0.260, 0.128, 0.080, -0.040, -0.128),
                (0.000, 0.182, 0.116, -0.045, -0.185), (0.220, 0.226, 0.160, -0.040, -0.218), (0.440, 0.250, 0.188, -0.022, -0.212),
                (0.660, 0.240, 0.178, 0.000, -0.178), (0.840, 0.194, 0.142, 0.028, -0.128), (0.970, 0.124, 0.108, 0.048, -0.075),
                (1.032, 0.068, 0.088, 0.056, -0.022), (1.052, 0.038, 0.076, 0.058, 0.010), (1.060, 0.004, 0.062, 0.058, 0.052))
# Where the lips meet along the side of the head, and how far the mouth stands open under them.
BEYUNGA_LIP = ((0.40, -0.040), (0.55, -0.014), (0.70, 0.018), (0.86, 0.042), (1.06, 0.058))
BEYUNGA_GAPE = ((0.50, 0.000), (0.57, 0.006), (0.66, 0.034), (0.80, 0.074), (0.93, 0.084), (1.02, 0.052), (1.06, 0.000))
# Its two pairs of paddles, the right one of each: its path, then the half width and half thickness along it.
BEYUNGA_PADDLES = (
    (((0.150, 0.300, -0.120), (0.330, 0.220, -0.135), (0.525, 0.075, -0.135), (0.700, -0.100, -0.130), (0.805, -0.215, -0.128)),
     (0.056, 0.078, 0.122, 0.112, 0.008), (0.044, 0.028, 0.017, 0.012, 0.004)),
    (((0.070, -0.385, -0.055), (0.175, -0.455, -0.062), (0.290, -0.555, -0.062), (0.385, -0.655, -0.058), (0.440, -0.720, -0.056)),
     (0.028, 0.038, 0.060, 0.055, 0.006), (0.024, 0.016, 0.010, 0.008, 0.003)))
# The right half of its flukes, the same way.
BEYUNGA_FLUKE = (((0.000, -0.965, 0.012), (0.085, -1.000, 0.014), (0.180, -1.040, 0.016), (0.255, -1.080, 0.020), (0.305, -1.122, 0.024)),
                 (0.052, 0.056, 0.043, 0.026, 0.002), (0.020, 0.012, 0.008, 0.005, 0.002))
# The crust on its head and shoulders: the middle of it, then half its width and half its length.
BEYUNGA_CRUST = (0.370, 0.200, 0.360)


def beyunga():
    """The largest of them: a mild, eyeless giant that strains small shrimp from cold water, with a reef on its
    head and four paddles each as long as a ship. It does not know what it runs down."""
    hy, hw, ht, hm, hb = np.array(BEYUNGA_HULL).T
    lip_y, lip_z = np.array(BEYUNGA_LIP).T
    gap_y, gap_z = np.array(BEYUNGA_GAPE).T
    cy, cx, cl = BEYUNGA_CRUST
    rng = el.rng_of("beyunga")
    teal, deep, pale_green = np.array((0.050, 0.150, 0.150)), np.array((0.016, 0.055, 0.070)), np.array((0.150, 0.310, 0.250))
    slate, olive, fleck = np.array((0.120, 0.190, 0.200)), np.array((0.150, 0.170, 0.040)), np.array((0.330, 0.420, 0.360))

    def shape(y):
        return tuple(float(np.interp(y, hy, c)) for c in (hw, ht, hm, hb))

    def side_x(y, z, power=2.3):
        w, top, mid, bot = shape(y)
        high = max((top - mid) if z > mid else (mid - bot), 1e-6)
        return w * max(1.0 - min(abs(z - mid) / high, 1.0) ** power, 0.0) ** (1.0 / power)

    def crown(x, y):
        """How high its back stands at (x, y), and whether the crust is there (0 to 1)."""
        w, top, mid, _ = shape(y)
        inside = max(1.0 - min(abs(x) / max(w, 1e-6), 1.0) ** 2.3, 0.0) ** (1.0 / 2.3)
        return mid + (top - mid) * inside

    def crusted(p):
        q = np.stack([p[:, 0] * 9.0, p[:, 1] * 9.0, np.zeros(len(p))], axis=1)
        r = np.sqrt((p[:, 0] / cx) ** 2 + ((p[:, 1] - cy) / cl) ** 2) + 0.11 * fbm(q, 5, 3)
        return step(1.04, 0.90, r) * step(0.02, 0.07, p[:, 2])

    # --- The hull: one loft, its section drawn in along each side where the mouth is. --------------------
    over, lips, under = 46, 7, 112
    ys = np.concatenate([np.linspace(-1.035, -0.2, 70), np.linspace(-0.2, 1.0, 215)[1:], np.linspace(1.0, 1.06, 26)[1:]])
    rings = []
    for y in ys:
        w, top, mid, bot = shape(y)
        z_lip = float(np.interp(y, lip_y, lip_z))
        gape = float(np.interp(y, gap_y, gap_z))
        z_lip = min(max(z_lip, bot + 0.004), top - 0.004)
        z_low = max(z_lip - max(gape, 0.007), bot + 0.002)
        in_mouth = float(step(0.0, 0.020, np.array([gape]))[0])
        half = []

        def at(z, scale=1.0):
            return (side_x(y, z) * scale, z)

        def angle_of(z):
            high = (top - mid) if z > mid else (mid - bot)
            s = min(abs(z - mid) / max(high, 1e-6), 1.0) ** (2.3 / 2)
            return math.asin(s) * (1 if z > mid else -1)

        def round_point(a):
            c, s = abs(math.cos(a)) ** (2 / 2.3), abs(math.sin(a)) ** (2 / 2.3)
            return (w * c, mid + s * ((top - mid) if a >= 0 else (bot - mid)))

        # from the top of the back down to the upper lip
        a_lip = angle_of(z_lip)
        for i in range(over):
            half.append(round_point(math.pi / 2 + (a_lip - math.pi / 2) * i / (over - 1)))
        # in along the palate, down the back of the mouth, out along the floor to the lower lip
        deep_in = 0.42 * in_mouth
        for i in range(1, lips + 1):
            t = i / lips
            half.append(at(z_lip - 0.08 * gape * t, 1.0 - deep_in * t))
        for i in range(1, lips + 1):
            t = i / lips
            z = z_lip - 0.08 * gape + (z_low - z_lip + 0.16 * gape) * t
            half.append(at(z, 1.0 - deep_in - 0.05 * in_mouth * math.sin(math.pi * t)))
        for i in range(1, lips + 1):
            t = i / lips
            half.append(at(z_low + 0.08 * gape * (1 - t), 1.0 - deep_in * (1 - t) - 0.035 * in_mouth * t))
        # the lower lip and round under the belly, ribbed with the throat's long pleats
        a_low = angle_of(z_low)
        ahead = float(step(-0.16, 0.16, np.array([y]))[0] * step(1.045, 0.94, np.array([y]))[0])
        for i in range(1, under + 1):
            t = i / under
            x, z = round_point(a_low + (-math.pi / 2 - a_low) * t)
            fold = abs(math.sin((t * 17.0 + 0.55 * math.sin(y * 2.3)) * math.pi))
            cut = 1.0 - (0.075 * ahead * float(step(0.015, 0.13, np.array([t]))[0]) * (1.0 - fold ** 0.45))
            lip_back = 0.965 if i < 3 and in_mouth > 0.5 else 1.0
            half.append((x * cut * lip_back, mid + (z - mid) * cut if z < mid else z))
        left = [(-x, z) for x, z in half[-2:0:-1]]
        rings.append([(x, float(y), z) for x, z in half + left])
    n = len(rings[0])
    verts = [v for ring in rings for v in ring]
    faces = []
    for r in range(1, len(rings)):
        for k in range(n):
            j, m = (r - 1) * n + k, (r - 1) * n + (k + 1) % n
            faces.append((j, j + n, m + n, m))
    faces.append(tuple(range(n)))
    faces.append(tuple(range(len(verts) - n, len(verts)))[::-1])
    # outward, whichever way round the rings were drawn
    a, b, c = (np.array([verts[f[i]] for f in faces]) for i in range(3))
    if np.sum(a * np.cross(b, c)) < 0:
        faces = [f[::-1] for f in faces]
    me = bpy.data.meshes.new("beyunga")
    me.from_pydata(verts, [], faces)
    me.update()
    hull = bpy.data.objects.new("beyunga", me)
    bpy.context.scene.collection.objects.link(hull)
    el.smooth(hull)

    # --- Paddles and flukes: flat lofts along a path. ---------------------------------------------------
    def paddle(name, path, wide, thick, side, rows=54, cols=36):
        line = spline([(*q, 0, 0, 0) for q in path], rows)[:, :3]
        at_t = np.linspace(0, 1, len(path))
        verts, faces = [], []
        for r in range(rows):
            t = r / (rows - 1)
            d = Vector(line[min(r + 1, rows - 1)] - line[max(r - 1, 0)]).normalized()
            flat = d.cross(Vector((0, 0, 1))).normalized()
            up = flat.cross(d).normalized()
            end = math.sqrt(max(1.0 - step(0.80, 1.0, np.array([t]))[0] ** 2, 0.004))      # a rounded tip
            half_w = float(np.interp(t, at_t[:-1], wide[:-1])) * end
            half_t = float(np.interp(t, at_t, thick)) * end
            for k in range(cols):
                a = math.tau * k / cols
                c, s = math.cos(a), math.sin(a)
                q = Vector(line[r]) + flat * math.copysign(abs(c) ** 0.85, c) * half_w + up * s * half_t * (1.0 if s > 0 else 0.8)
                verts.append((q.x * side, q.y, q.z))
                if r:
                    j, m = (r - 1) * cols + k, (r - 1) * cols + (k + 1) % cols
                    faces.append((j, m, m + cols, j + cols))
        faces.append(tuple(range((rows - 1) * cols, rows * cols)))
        faces.append(tuple(range(cols))[::-1])
        a, b, c = (np.array([verts[f[i]] for f in faces]) for i in range(3))
        mid_point = np.array(verts).mean(0)
        if np.sum((a - mid_point) * np.cross(b - mid_point, c - mid_point)) < 0:
            faces = [f[::-1] for f in faces]
        me = bpy.data.meshes.new(name)
        me.from_pydata(verts, [], faces)
        me.update()
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        el.smooth(ob)
        return ob

    limbs, parts = [], []
    for path, wide, thick in (*BEYUNGA_PADDLES, BEYUNGA_FLUKE):
        for side in (1, -1):
            limbs.append([(q[0] * side, q[1], q[2]) for q in path])
            parts.append(paddle("Paddle%d" % len(parts), path, wide, thick, side))

    # --- Paint. -----------------------------------------------------------------------------------------
    def skin(p, n):
        warp = p + 0.035 * fbm(p * 4.0, 41, 3)[:, None]
        rgb = mix(teal, deep, np.clip(0.45 + 0.75 * fbm(warp * 3.2, 4, 4) + 0.25 * step(0.2, 0.9, n[:, 2]), 0, 1))
        rgb = mix(rgb, slate, step(0.62, 0.92, p[:, 1]) * step(-0.02, 0.07, p[:, 2]))
        # olive growth in patches along the back, and pale flecks sown through it
        patch = step(0.02, 0.45, fbm(warp * np.array([11.0, 6.0, 11.0]), 17, 4)) * step(-0.25, 0.45, n[:, 2])
        rgb = mix(rgb, olive, 0.80 * patch)
        d1, _, own = cells(p, 0.018, 23)
        rgb = mix(rgb, fleck, 0.55 * step(0.42, 0.20, d1) * (own > 0.72) * step(-0.3, 0.4, n[:, 2]))
        streak = step(0.55, 0.95, 1.0 - np.abs(noise(warp * np.array([34.0, 4.0, 34.0]), 29)) * 2.2)
        rgb = mix(rgb, pale_green, 0.22 * streak)
        return mix(rgb, pale_green, 0.55 * step(-0.02, -0.13, p[:, 2]) * step(0.3, -0.5, n[:, 2]) + 0.30 * step(-0.04, -0.15, p[:, 2]))

    p, n = el.points(hull)
    crust = crusted(p)
    d1, d2, own = cells(p, 0.052, 9)
    plate = np.clip((d2 - d1) * 3.0, 0, 1)
    swell(hull, crust * (0.010 + 0.011 * plate + 0.012 * np.maximum(fbm(p * 11.0, 21, 4), -0.3)) + 0.0014 * fbm(p * 14.0, 2, 3))
    fewer(hull, 84000)
    p, n = el.points(hull)
    crust = crusted(p)
    d1, d2, own = cells(p, 0.052, 9)
    plate = np.clip((d2 - d1) * 3.0, 0, 1)
    rgb = skin(p, n)
    # the pleats' furrows are dark, their ridges catch the light
    w_, mid_ = np.interp(p[:, 1], hy, hw), np.interp(p[:, 1], hy, hm)
    bot_ = np.interp(p[:, 1], hy, hb)
    low = np.clip((mid_ - p[:, 2]) / np.maximum(mid_ - bot_, 1e-6), 0, 1.0)
    round_ = np.arctan2(low, np.abs(p[:, 0]) / np.maximum(w_, 1e-6)) / (math.pi / 2)
    z_low = np.interp(p[:, 1], lip_y, lip_z) - np.interp(p[:, 1], gap_y, gap_z)
    a_low = np.arcsin(np.clip((z_low - mid_) / np.maximum(np.where(z_low > mid_, 0.12, mid_ - bot_), 1e-6), -1, 1)) / (math.pi / 2)
    t_ = np.clip((a_low + round_) / np.maximum(a_low + 1.0, 1e-6), 0, 1)
    fold = np.abs(np.sin((t_ * 17.0 + 0.55 * np.sin(p[:, 1] * 2.3)) * math.pi))
    pleated = step(-0.16, 0.16, p[:, 1]) * step(1.04, 0.94, p[:, 1]) * step(0.01, 0.10, t_) * step(0.0, -0.03, p[:, 2] - z_low)
    rgb = mix(rgb, deep * 0.25, 0.92 * pleated * step(0.60, 0.12, fold))
    rgb = mix(rgb, pale_green * 1.25, 0.70 * pleated * step(0.70, 1.0, fold))
    # inside the mouth: dusk
    inside = step(0.0, 0.012, np.interp(p[:, 1], gap_y, gap_z)) * step(0.004, -0.002, p[:, 2] - np.interp(p[:, 1], lip_y, lip_z)) * \
        step(-0.002, 0.004, p[:, 2] - z_low) * step(0.93, 0.86, np.abs(p[:, 0]) / np.maximum([side_x(y, z) for y, z in zip(p[:, 1], p[:, 2])], 1e-6))
    rgb = mix(rgb, (0.045, 0.030, 0.026), inside)
    # the crust: fitted grey-buff stone, green where the sea wets its edge
    rock = mix((0.085, 0.074, 0.050), (0.215, 0.190, 0.135), np.clip(0.5 + 0.9 * fbm(p * 14, 51, 4) + 0.35 * (own - 0.5), 0, 1))
    rock = mix(rock, (0.030, 0.025, 0.016), 0.75 * step(0.16, 0.03, d2 - d1))
    rock = mix(rock, (0.090, 0.105, 0.022), 0.80 * step(0.10, 0.04, p[:, 2] + 0.03 * fbm(p * 8, 52, 3)))
    rock = mix(rock, (0.330, 0.310, 0.250), 0.55 * step(0.25, 0.6, fbm(p * 19, 53, 3)))
    rgb = mix(rgb, rock, crust)
    rim = step(1.30, 1.05, np.sqrt((p[:, 0] / cx) ** 2 + ((p[:, 1] - cy) / cl) ** 2) + 0.2 * fbm(p * 13, 54, 3)) * step(0.03, 0.09, p[:, 2])
    rgb = mix(rgb, olive * 0.85, 0.65 * rim * (1.0 - crust))
    el.paint(hull, rgb, np.clip(0.5 - 0.5 * crust, 0, 1), 0.34 + 0.66 * el.open_sky(hull, 0.20, 34))
    marks(hull)

    paddle_reach = 0.30
    for i, ob in enumerate(parts):
        p, n = el.points(ob)
        rgb = skin(p, n)
        part, along, hold = limb_marks(p, [limbs[i]], paddle_reach)
        # a pale worn edge and a tip gone darker
        wide, thick = ((*BEYUNGA_PADDLES, BEYUNGA_FLUKE))[i // 2][1:]
        half_w = np.interp(along, np.linspace(0, 1, len(wide)), wide)
        path = spline([(*q, 0, 0, 0) for q in limbs[i]], 80)[:, :3]
        off = np.array([np.min(np.linalg.norm(path - q, axis=1)) for q in p])
        edge = step(0.66, 0.96, off / np.maximum(half_w, 0.012))
        rgb = mix(rgb, fleck, 0.45 * edge)
        rgb = mix(rgb, olive, 0.6 * step(0.05, 0.4, fbm(p * 9.0, 67, 4)) * step(0.0, 0.5, n[:, 2]) * (1 - edge))
        el.paint(ob, rgb, 0.5, 0.80 + 0.20 * np.clip(n[:, 2] + 0.6, 0, 1))
        marks(ob, i + 1, along, hold)

    # --- The reef it carries. ---------------------------------------------------------------------------
    p, n = el.points(hull)
    tree = BVHTree.FromPolygons([tuple(v) for v in p], [tuple(f.vertices) for f in hull.data.polygons])

    def ground(x, y):
        """The hull's skin straight under (x, y), and which way it faces."""
        hit, normal, _, _ = tree.ray_cast(Vector((x, y, 1.0)), Vector((0, 0, -1)))
        return (hit, normal) if hit is not None else (Vector((x, y, crown(x, y))), Vector((0, 0, 1)))

    def place(r, a, wob=0.0):
        k = 1.0 + wob
        return (cx * r * k * math.cos(a), cy + cl * r * k * math.sin(a))

    # Plates like shelf fungus, ringed, lapping over one another round its edge and here and there inside it.
    w = el.Leaves()

    def shelf(x, y, radius, lift, shade):
        root, normal = ground(x, y)
        up = (Vector(normal) * 0.5 + Vector((0, 0, 1))).normalized()
        u = up.orthogonal().normalized()
        v = up.cross(u)
        sides, bands = 26, 4
        verts, faces, colors = [], [], []
        verts.append(root + up * (lift + radius * 0.16))
        colors.append((0.130, 0.100, 0.056))
        turn0 = rng.uniform(0, math.tau)
        for b in range(1, bands + 1):
            t = b / bands
            for k in range(sides):
                a = math.tau * k / sides
                scallop = 1.0 + 0.13 * math.sin(a * 5 + turn0) * t + 0.08 * math.sin(a * 8 + turn0 * 2) * t
                droop = radius * (0.16 * (1 - t * t) + 0.05 * math.sin(a * 5 + turn0) * t)
                verts.append(root + (u * math.cos(a) + v * math.sin(a)) * radius * t * scallop + up * (lift + droop))
                band = ((0.170, 0.125, 0.065), (0.300, 0.238, 0.140), (0.115, 0.090, 0.056), (0.370, 0.325, 0.220))[b - 1]
                colors.append(tuple(np.array(band) * shade))
        for k in range(sides):
            faces.append((0, 1 + k, 1 + (k + 1) % sides))
        for b in range(1, bands):
            for k in range(sides):
                i0, i1 = 1 + (b - 1) * sides + k, 1 + (b - 1) * sides + (k + 1) % sides
                faces.append((i0, i0 + sides, i1 + sides, i1))
        w.add(verts, faces, lambda i: colors[i], 0.02)

    for i in range(46):
        a = math.tau * (i + rng.uniform(-0.3, 0.3)) / 46
        x, y = place(rng.uniform(0.86, 1.02), a)
        shelf(x, y, rng.uniform(0.030, 0.058), rng.uniform(0.004, 0.020), rng.uniform(0.85, 1.15))
    for i in range(34):
        x, y = place(math.sqrt(rng.random()) * 0.80, rng.uniform(0, math.tau))
        shelf(x, y, rng.uniform(0.016, 0.032), rng.uniform(-0.002, 0.005), rng.uniform(0.80, 1.05))
    shelves = w.make("Shelves", 0.05)
    marks(shelves)

    # Open tubes of every age, the old ones tall, with young ones crowding their feet.
    w = el.Leaves()
    taken = []
    tries = 0
    while len(taken) < 72 and tries < 4000:
        tries += 1
        x, y = place(math.sqrt(rng.random()) * 0.83, rng.uniform(0, math.tau))
        r = rng.uniform(0.008, 0.021) * (1.15 if len(taken) < 24 else 0.80)
        if any(math.hypot(x - q, y - s) < (r + t) * 1.25 for q, s, t in taken):
            continue
        taken.append((x, y, r))
        root, normal = ground(x, y)
        lean = Vector(normal) * 0.55 + Vector((rng.uniform(-0.15, 0.15), rng.uniform(-0.15, 0.15), 0.8))
        grey = rng.uniform(0.75, 1.15)
        cup(w, root, lean, r, r * rng.uniform(1.25, 2.1), tuple(np.array((0.120, 0.108, 0.080)) * grey), (0.34, 0.31, 0.23), 13)
        for j in range(rng.randrange(0, 3)):
            a = rng.uniform(0, math.tau)
            near, nn = ground(x + math.cos(a) * r * 1.35, y + math.sin(a) * r * 1.35)
            cup(w, near, nn, r * 0.45, r * 0.60, tuple(np.array((0.135, 0.120, 0.088)) * grey), (0.31, 0.28, 0.21), 8)
    tubes = w.make("Tubes", 0.05)
    marks(tubes)

    # A fringe of straw-gold weed all round it, streaming back.
    w = el.Leaves()
    for i in range(820):
        a = rng.uniform(0, math.tau)
        r = 1.08 + rng.gauss(0.0, 0.065)
        x, y = place(r, a, 0.05 * math.sin(a * 7))
        root, normal = ground(x, y)
        if root.z < 0.035 or rng.random() < max(math.sin(a), 0.0) ** 4:      # (bare toward the snout)
            continue
        away = Vector((math.cos(a) / cx, math.sin(a) / cl, 0)).normalized()
        out_dir = away + Vector((0, -0.75, 0))
        tone = rng.random()
        w.blade(root - Vector(normal) * 0.004, out_dir, (away.x * 0.55, away.y * 0.45 - 0.55, 0.62), rng.uniform(0.040, 0.105) * (1.0 - 0.3 * max(math.sin(a), 0.0) ** 2), rng.uniform(0.0030, 0.0055),
                rng.uniform(0.7, 1.4), lambda t, j, d=tone: tuple(mix((0.095, 0.085, 0.012), (0.390, 0.245, 0.028), np.array([d]))[0] * (0.55 + 0.75 * t)),
                lambda t: 0.6, 5, 0.2)
    straps = w.make("Weed", 0.0)
    marks(straps, 0, 0, 0, 0.9)

    # Baleen: a pale comb hanging from the upper lip, all round the front of the head.
    w = el.Leaves()
    for side in (-1, 1):
        y = 0.565
        while y < 1.052:
            gape = float(np.interp(y, gap_y, gap_z))
            z = float(np.interp(y, lip_y, lip_z))
            x = side_x(y, z) * 0.955 * side
            long = gape * rng.uniform(0.92, 1.12) + 0.006
            path = [Vector((x, y, z)), Vector((x * 0.975, y - 0.004, z - long * 0.55)), Vector((x * 0.935, y - 0.012, z - long))]
            tone = rng.uniform(0.8, 1.15)
            w.stalk(path, [0.0042, 0.0030, 0.0005], lambda t, k=tone: tuple(mix((0.230, 0.140, 0.045), (0.780, 0.610, 0.310), np.array([min(t * 1.6, 1.0)]))[0] * k),
                    lambda t: 0.85, 4)
            y += 0.0052 if y < 0.99 else 0.0030
    for i in range(1, 14):      # ..and across the very front
        t = i / 14 * 2 - 1
        y, z = 1.052 - 0.006 * t * t, 0.056
        x = 0.046 * t
        w.stalk([Vector((x, y, z)), Vector((x, y - 0.004, z - 0.018)), Vector((x, y - 0.012, z - 0.032))], [0.0032, 0.0024, 0.0004],
                lambda t: (0.70, 0.63, 0.44), lambda t: 0.85, 4)
    baleen = w.make("Baleen")
    marks(baleen)
    return [hull, shelves, tubes, straps, baleen] + parts


# The rimbore's middle line from the tail stock to the snout: (y, z, half width, half depth over, under).
RIMBORE_LINE = ((-0.875, 0.000, 0.026, 0.026, 0.026), (-0.760, 0.000, 0.048, 0.048, 0.046), (-0.600, -0.002, 0.092, 0.092, 0.088),
                (-0.400, -0.006, 0.160, 0.160, 0.158), (-0.160, -0.012, 0.228, 0.222, 0.230), (0.080, -0.016, 0.268, 0.252, 0.272),
                (0.300, -0.016, 0.272, 0.246, 0.272), (0.470, -0.004, 0.234, 0.212, 0.238), (0.610, 0.010, 0.214, 0.196, 0.210),
                (0.760, 0.012, 0.202, 0.184, 0.184), (0.880, 0.006, 0.180, 0.158, 0.154), (0.955, -0.004, 0.138, 0.118, 0.116),
                (0.995, -0.010, 0.078, 0.066, 0.066))
RIMBORE_LIMBS = (      # the right one of each pair: its path, then along it the half width and half thickness
    (((0.170, 0.430, -0.140), (0.345, 0.360, -0.205), (0.520, 0.215, -0.262), (0.665, 0.020, -0.300), (0.765, -0.170, -0.318)),
     (0.090, 0.135, 0.182, 0.180, 0.132, 0.034), (0.062, 0.040, 0.024, 0.017, 0.011, 0.004)),
    (((0.016, -0.815, 0.000), (0.062, -0.900, 0.006), (0.128, -0.975, 0.018), (0.196, -1.050, 0.034)),
     (0.030, 0.038, 0.062, 0.090, 0.098, 0.064), (0.024, 0.017, 0.012, 0.009, 0.007, 0.003)))
# Where the lips meet along the side of the head: (y, z).
RIMBORE_LIP = ((0.585, -0.098), (0.680, -0.092), (0.780, -0.072), (0.875, -0.048), (0.945, -0.030), (1.010, -0.020))
# How high the pale of the belly comes up the flank: (y, z).
RIMBORE_BELLY = ((-0.90, 0.006), (-0.55, 0.000), (-0.20, -0.004), (0.15, -0.010), (0.40, 0.004), (0.60, 0.022), (0.85, -0.004), (1.02, 0.000))
RIMBORE_EYE = (0.752, 0.040)      # y, z
RIMBORE_BROW = Vector((0.0, 0.755, -0.035))      # the armour is laid out round this point inside the head


def rimbore_flipper(name, path, wide, deep, side, ribs=0, rows=92, cols=72):
    """A broad paddle with a blunt end; with `ribs`, a seal's hind flipper, its toes standing as ridges and its end
    scalloped between them. Gives the object, and for each point how far out it lies, how far to its leading
    edge (-1 to 1) and whether it is on top (-1 to 1)."""
    line = spline([(*q, 0, 0, 0) for q in path], rows)[:, :3]
    verts, faces, at = [], [], []
    for r in range(rows):
        t = r / (rows - 1)
        d = Vector(line[min(r + 1, rows - 1)] - line[max(r - 1, 0)]).normalized()
        flat = d.cross(Vector((0, 0, 1))).normalized()
        up = flat.cross(d).normalized()
        over_end = float(step(0.90 if ribs else 0.78, 1.0, np.array([t]))[0])
        end = math.sqrt(max(1.0 - over_end ** 2 * (0.82 if ribs else 1.0), 0.008))
        w = float(np.interp(t, (0.0, 0.18, 0.45, 0.70, 0.90, 1.0), wide[:-1] + (wide[-2],))) * end
        h = float(np.interp(t, (0.0, 0.18, 0.45, 0.70, 0.90, 1.0), deep)) * (0.55 + 0.45 * end)
        for k in range(cols):
            a = math.tau * k / cols
            c, s = math.cos(a), math.sin(a)
            u = math.copysign(abs(c) ** 0.8, c)
            ridge = abs(math.cos(u * ribs * math.pi / 2)) ** 3 if ribs else 0.0
            thick = h * (1.0 + (1.3 * ridge - 0.35 if ribs else 0.0) * min(t * 2.0, 1.0))
            q = Vector(line[r]) + flat * w * u + up * thick * s
            if ribs:
                q += d * 0.046 * (ridge - 0.45) * t ** 6
            verts.append((q.x * side, q.y, q.z))
            at.append((t, -c, s))
            if r:
                j, m = (r - 1) * cols + k, (r - 1) * cols + (k + 1) % cols
                faces.append((j, m, m + cols, j + cols)[::-side])
    faces.append(tuple(range((rows - 1) * cols, rows * cols))[::side])
    faces.append(tuple(range(cols))[::-side])
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.update()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    el.smooth(ob)
    return (ob, *np.array(at).T)


def rimbore_coat(p, pale):
    """Grey-white and blotched, `pale` (0 to 1) where the belly's cream has taken over."""
    grey, dark = np.array((0.185, 0.210, 0.232)), np.array((0.055, 0.070, 0.096))
    cream = np.array((0.520, 0.505, 0.430))
    warp = p + 0.030 * np.stack([fbm(p * 9.0, 71, 3), fbm(p * 9.0, 72, 3), fbm(p * 9.0, 73, 3)], axis=1)
    rgb = mix(grey, (0.330, 0.352, 0.356), np.clip(0.3 + 1.3 * fbm(warp * 5.0, 74, 4), 0, 1))
    # great soft blotches, drawn out down and back along the flank
    slant = np.stack([warp[:, 0] * 9.0, (warp[:, 1] + 0.9 * warp[:, 2]) * 15.0, warp[:, 2] * 4.0], axis=1)
    rgb = mix(rgb, dark, 0.80 * step(0.02, 0.34, fbm(slant, 75, 4)))
    rgb = mix(rgb, cream, pale)
    # ..and a scatter of spots and flecks over both
    d1, _, own = cells(warp, 0.017, 76)
    rgb = mix(rgb, dark, 0.55 * step(0.50, 0.22, d1) * (own > 0.66) * (1.0 - 0.75 * pale))
    d1, _, own = cells(warp, 0.011, 77)
    return mix(rgb, cream, 0.45 * step(0.45, 0.20, d1) * (own > 0.80))


def rimbore():
    """A vast, slow grazer of the winter ice: blubber-thick and grey-white, its forehead plated to strike the ice
    from below, with two very broad paddles and a seal's two hind flippers to drive it."""
    rng = el.rng_of("rimbore")
    lip_y, lip_z = np.array(RIMBORE_LIP).T
    belly_y, belly_z = np.array(RIMBORE_BELLY).T

    # --- The body and head: one heavy shape. ---------------------------------------------------------------
    s = Solid((0, -0.91, -0.34), (0.34, 1.04, 0.28), 0.0052)
    s.tube([(0, y, z, w, a, b) for y, z, w, a, b in RIMBORE_LINE], 0.03, 90)
    s.ball((0, 0.800, -0.072), (0.176, 0.185, 0.104), 0.035)                  # the deep lower jaw
    s.ball((0, 0.735, 0.085), (0.160, 0.180, 0.110), 0.045)                   # the boss of the forehead
    s.ball((0.150, 0.430, -0.120), (0.095, 0.105, 0.085), 0.075)              # the shoulders the paddles hang from
    s.ball((0.170, 0.752, 0.072), (0.034, 0.048, 0.022), 0.022, (0, 30, 0))   # the heavy lid over the eye
    s.work()
    s.ball((0.203, *RIMBORE_EYE), (0.020, 0.028, 0.019), 0.006, cut=True)
    ob = meshed(s, "rimbore")
    p, n = el.points(ob)
    side = step(0.45, 0.15, np.abs(n[:, 2]))
    # the mouth: a long crease, the upper lip standing over it
    gap = p[:, 2] - np.interp(p[:, 1], lip_y, lip_z)
    mouth = step(0.575, 0.62, p[:, 1])
    out = -0.0085 * np.exp(-(gap / 0.0055) ** 2) * mouth + 0.0045 * np.exp(-((gap - 0.016) / 0.010) ** 2) * mouth
    # folds of skin round the short neck and behind the flipper, and finer ones everywhere
    hang = p[:, 1] - 0.16 * (p[:, 2] + 0.10) ** 2 * 12.0 + 0.040 * fbm(p * 7.0, 4, 3)
    neck = step(0.36, 0.46, p[:, 1]) * step(0.70, 0.56, p[:, 1]) * step(0.13, -0.03, p[:, 2])
    broken = np.clip(0.75 + 1.4 * fbm(p * 15.0, 5, 3), 0.15, 1.2)
    out += 0.0060 * neck * broken * (np.abs(np.sin(hang * 112.0 + 1.6 * fbm(p * 22.0, 15, 3))) ** 0.45 - 0.72)
    throat = step(0.52, 0.62, p[:, 1]) * step(0.95, 0.80, p[:, 1]) * step(-0.09, -0.15, p[:, 2])
    out += 0.0030 * throat * (np.abs(np.sin(p[:, 0] * 120.0 + 2.0 * fbm(p * 12.0, 16, 3))) ** 0.5 - 0.7)
    eye = np.linalg.norm(np.stack([p[:, 1] - RIMBORE_EYE[0], (p[:, 2] - RIMBORE_EYE[1]) * 1.4], 1), axis=1) + 10.0 * (np.abs(p[:, 0]) < 0.12)
    out += 0.0022 * step(0.080, 0.050, eye) * step(0.026, 0.034, eye) * np.sin(eye * 420.0 + 1.5 * fbm(p * 30.0, 6, 3))
    tail = step(-0.66, -0.76, p[:, 1])
    out += 0.0025 * tail * np.sin(p[:, 1] * 260.0 + 2.0 * fbm(p * 14.0, 8, 3))
    out += 0.0022 * fbm(p * np.array([17.0, 34.0, 17.0]), 9, 4) + 0.0009 * fbm(p * 70.0, 10, 3) + 0.0028 * fbm(p * 6.0, 11, 3) * side
    swell(ob, out)
    fewer(ob, 88000)
    p, n = el.points(ob)
    zb = np.interp(p[:, 1], belly_y, belly_z)
    jag = 0.085 * fbm(np.stack([p[:, 0] * 11.0, (p[:, 1] + 1.1 * p[:, 2]) * 24.0, p[:, 2] * 7.0], 1), 12, 4) + 0.030 * fbm(p * 26.0, 13, 3)
    pale = step(0.030, -0.026, p[:, 2] - zb + jag)
    gap = p[:, 2] - np.interp(p[:, 1], lip_y, lip_z)
    mouth = step(0.575, 0.62, p[:, 1])
    pale = np.maximum(pale, mouth * step(0.004, -0.004, gap))                   # the whole lower jaw
    rgb = rimbore_coat(p, pale)
    # the face is darker above the mouth
    rgb = mix(rgb, (0.200, 0.210, 0.215), 0.55 * step(0.60, 0.74, p[:, 1]) * step(0.020, 0.075, gap + 0.02 * fbm(p * 30, 14, 3)))
    rgb = mix(rgb, (0.035, 0.032, 0.032), 0.92 * np.exp(-(gap / 0.0058) ** 2) * mouth)
    # the creases hold shadow
    eye = np.linalg.norm(np.stack([p[:, 1] - RIMBORE_EYE[0], (p[:, 2] - RIMBORE_EYE[1]) * 1.4], 1), axis=1) + 10.0 * (np.abs(p[:, 0]) < 0.12)
    rgb = mix(rgb, (0.060, 0.064, 0.070), 0.80 * step(0.046, 0.024, eye))
    # old scars: pale raked lines, most on the back and the head
    for i in range(26):
        a = np.array((rng.uniform(-0.2, 0.2), rng.uniform(-0.55, 0.62), rng.uniform(0.05, 0.25)))
        way = np.array((rng.uniform(-0.3, 0.3), rng.uniform(-1.0, 1.0), rng.uniform(-0.5, 0.5)))
        way *= rng.uniform(0.04, 0.16) / np.linalg.norm(way)
        t = np.clip(((p - a) @ way) / (way @ way), 0, 1)
        far = np.linalg.norm(p - (a + t[:, None] * way), axis=1)
        rgb = mix(rgb, (0.560, 0.545, 0.500), 0.55 * step(0.0048, 0.0016, far) * np.sin(math.pi * np.clip(t, 0.02, 0.98)) ** 0.4)
    shade = el.open_sky(ob, 0.22, 34)
    el.paint(ob, rgb, 0.5, np.maximum(0.52 + 0.48 * shade, 0.82 * pale))
    marks(ob)
    out_obs = [ob]
    tree = BVHTree.FromPolygons([tuple(v) for v in p], [tuple(f.vertices) for f in ob.data.polygons])

    def skin(direction, origin=RIMBORE_BROW):
        """The skin seen from outside along a ray back toward `origin`."""
        hit, _, _, _ = tree.ray_cast(origin + direction * 1.2, -direction)
        return hit if hit is not None else origin + direction * 0.2

    # --- The armour: heavy plates lapped across the forehead, the front one lying over the next. ----------------
    w = el.Leaves()

    def brow_way(lean, roll):
        """From inside the head: `lean` forward of straight up, `roll` to the side (radians)."""
        return Vector((math.sin(roll), math.cos(roll) * math.sin(lean), math.cos(roll) * math.cos(lean))).normalized()

    def plate(front, back, left, right, lift, shade, wear):
        us, vs = 21, 17
        verts, faces, colors = [], [], []
        ragged = [rng.uniform(-1.0, 1.0) for _ in range(us)]
        for i in range(vs):
            v = i / (vs - 1)
            for j in range(us):
                u = j / (us - 1) * 2 - 1
                roll = left + (right - left) * j / (us - 1)
                lean = front + (back - front) * v - math.radians(1.3) * ragged[j // 3] * v ** 3 + math.radians(5.0) * u * u * (v - 0.5)
                way = brow_way(lean, roll)
                rim = min(1.0, (1.0 - abs(u)) / 0.20 + 0.15) * min(1.0, v / 0.10 + 0.25) * min(1.0, (1.0 - v) / 0.10 + 0.45)
                # thick at its front lip and along two ridges, thinning to where it runs under the next
                high = (lift * (1.0 - 0.62 * v) + 0.0050 * max(math.cos(v * math.pi * 4.4), 0.0) ** 2) * rim ** 0.6
                root_ = skin(way)
                rough = np.array([root_[:]]) * 55.0
                pit = float(fbm(rough, 61, 4)[0])
                seam = max(1.0 - abs(float(noise(rough * np.array([1.0, 0.35, 0.35]), 62)[0])) * 5.0, 0.0)
                verts.append(root_ + way * (high + 0.0012 + (0.0030 * pit - 0.0022 * seam) * rim))
                grain = 0.5 + 0.5 * math.sin(u * 23.0 + shade * 40.0) * math.sin(u * 7.0 - v * 5.0 + shade * 11.0)
                c = mix((0.030, 0.029, 0.030), (0.082, 0.074, 0.068), np.array([0.30 * grain + 0.45 * (1.0 - v)]))[0] * shade
                if v < 0.12 or abs(u) > 0.86:
                    c = mix(c, (0.150, 0.138, 0.120), wear)
                c = mix(c, (0.022, 0.018, 0.017), 0.85 * seam)
                c = mix(c, (0.135, 0.122, 0.106), float(np.clip(2.2 * pit - 0.15, 0.0, 0.8)))
                if rng.random() < 0.03:
                    c = mix(c, (0.240, 0.235, 0.215), 0.7)
                colors.append(tuple(c))
                if i and j:
                    q = i * us + j
                    faces.append((q - us - 1, q - us, q, q - 1))
        # the rim, down to the skin
        ring = [j for j in range(us)] + [i * us + us - 1 for i in range(1, vs)] + [(vs - 1) * us + j for j in range(us - 2, -1, -1)] + [i * us for i in range(vs - 2, 0, -1)]
        base = len(verts)
        for q in ring:
            way = (verts[q] - RIMBORE_BROW).normalized()
            verts.append(skin(way) - way * 0.004)
            colors.append((0.030, 0.026, 0.025))
        for k in range(len(ring)):
            m = (k + 1) % len(ring)
            faces.append((ring[m], ring[k], base + k, base + m))
        w.add(verts, faces, lambda i: colors[i], 0.02)

    deg = math.radians
    rows = ((84, 68, 0.60), (71, 55, 0.78), (58, 41, 0.90), (44, 27, 0.98), (30, 12, 1.02), (15, -3, 1.04), (0, -17, 0.96), (-14, -30, 0.82), (-27, -41, 0.58))
    for k, (front, back, half) in enumerate(rows):
        seam = (-0.24, 0.30, -0.22, 0.26, -0.32, 0.24, -0.18, 0.22, -0.10)[k]
        for left, right in ((-half, seam - 0.012), (seam + 0.012, half)):
            plate(deg(front), deg(back), left, right, 0.022 - 0.0013 * abs(k - 4), rng.uniform(0.85, 1.15), rng.uniform(0.35, 0.85))
    armour = w.make("Armour", 0.03)
    marks(armour)
    out_obs.append(armour)

    # --- The eyes, small and dark. ---------------------------------------------------------------------------
    w = el.Leaves()
    for side_ in (1, -1):
        eye_at = skin(Vector((side_, 0, 0)), Vector((0.0, RIMBORE_EYE[0], RIMBORE_EYE[1])))
        look_ = Vector((side_, 0.25, 0.0)).normalized()
        ball = eye_at + Vector((side_ * 0.002, 0, 0))
        w.bead(ball, 0.0150, (0.060, 0.030, 0.014), 0.5, 1.0, look_, 3)
        w.bead(ball + look_ * 0.0118, 0.0080, (0.002, 0.002, 0.003), 0.5, 0.6, look_, 2)
        w.bead(ball + look_ * 0.0148 + Vector((0, 0.004, 0.005)), 0.0026, (0.90, 0.92, 0.95), 0.5, level=1)
    eyes = w.make("Eyes")
    marks(eyes)
    out_obs.append(eyes)

    # --- The paddles and the hind flippers. -----------------------------------------------------------------
    for i, (path, wide, deep) in enumerate(RIMBORE_LIMBS):
        for side_ in (1, -1):
            limb, t, lead, top = rimbore_flipper("Flipper%d%d" % (i, side_ > 0), path, wide, deep, side_, ribs=0 if i == 0 else 5)
            p, n = el.points(limb)
            swell(limb, 0.0016 * fbm(p * np.array([30.0, 30.0, 12.0]), 41 + i, 4) * step(0.02, 0.2, t))
            p, n = el.points(limb)
            under = step(0.0, -0.45, top)
            jag = 0.9 * fbm(np.stack([p[:, 0] * 20.0, p[:, 1] * 20.0, p[:, 2] * 8.0], 1), 43, 4)
            if i == 0:      # the grey comes down from the shoulder over the top, and ends ragged
                grey_here = (1.0 - under) * step(0.75, 0.35, t + 0.55 * jag) * step(0.80, 0.35, lead + 0.35 * jag)
                rgb = rimbore_coat(p, 1.0 - 0.90 * grey_here)
            else:
                rgb = rimbore_coat(p, 0.45 * under)
                rgb = mix(rgb, (0.085, 0.092, 0.100), 0.45 * step(0.55, 0.92, np.abs(np.sin(lead * 2.5 * math.pi))) * step(0.3, 0.8, t))
            rgb = mix(rgb, (0.680, 0.665, 0.560), 0.80 * step(0.70, 0.96, lead) * step(0.05, 0.2, t))
            el.paint(limb, rgb, 0.5, 0.62 + 0.38 * el.open_sky(limb, 0.14, 24))
            marks(limb, 2 * i + (1 if side_ > 0 else 2), t, step(0.0, 0.30, t))
            out_obs.append(limb)
    return out_obs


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


KINDS = {f.__name__: f for f in (furrowback, trenchweaver, floewinder, veilwing, mirewallow, ornadon, gloamstrider, beyunga, rimbore, cave_mouth, bones)}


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
    ob = el.join(obs, name) if len(obs) > 1 else obs[0]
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
