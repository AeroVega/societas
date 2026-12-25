# The life of the seas of the age of life, and what first came out of them (life_scenes/life_landfall.gd),
# built by early_life.py:
#
#   blender --background --factory-startup --python game/assets/art/src/early_life.py -- seafloor swimmers scuttler
#
# None of it is a copy of one creature of the Earth: these are plans of body that a sea arrives at, each
# with its own outline, so that it is known by its shadow alone. Every swimmer is one unit long from nose to
# tail, faces +Y and swims along it; what stands on the floor is in metres, on z = 0.
#
# What the shader (life_swim.gdshader) reads: Col, the colour square-rooted times the open sky; its alpha is
# how far a point gives way to the water: fins, side lobes, arms and threads (0 is firm).
import math

import bpy
import numpy as np
from mathutils import Vector

import early_life as el
import early_animals as ea

st = el.step


def col(rgb, n):
    return np.broadcast_to(np.asarray(rgb, float), (n, 3)).copy()


def grid(name, nu, nv, f, rgb, alpha=0.0, close=False, sky=0.0):
    """A sheet of nu by nv points: f, rgb and alpha take u and v, 0 to 1. Closed round u if asked."""
    u, v = np.meshgrid(np.arange(nu) / (nu if close else nu - 1), np.linspace(0, 1, nv), indexing='ij')
    u, v = u.ravel(), v.ravel()
    p = np.asarray(f(u, v), float).T
    faces = []
    for i in range(nu if close else nu - 1):
        j = (i + 1) % nu
        for k in range(nv - 1):
            faces.append((i * nv + k, j * nv + k, j * nv + k + 1, i * nv + k + 1))
    me = bpy.data.meshes.new(name)
    me.from_pydata(p.tolist(), [], faces)
    me.update()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    el.smooth(ob)
    c = rgb(u, v) if callable(rgb) else col(rgb, len(p))
    a = alpha(u, v) if callable(alpha) else alpha
    el.paint(ob, c, a, 0.35 + 0.65 * el.open_sky(ob, sky, 24) if sky > 0 else None)
    return ob


def whole(name, *obs):
    return el.join([o for o in obs if o is not None], name)


def mirrored(ob):
    """The same on the other side."""
    me = ob.data.copy()
    other = bpy.data.objects.new(ob.name + "_", me)
    bpy.context.scene.collection.objects.link(other)
    p, _ = el.points(other)
    el.put(other, p * np.array([-1, 1, 1]))
    me.flip_normals()
    return other


def solid(name, s, rgb, alpha=0.0, sky=0.12, tris=9000):
    s.work()
    ob = s.mesh(name)
    el.apply(ob, tris)
    p, n = el.points(ob)
    el.paint(ob, rgb(p, n), alpha(p, n) if callable(alpha) else alpha, 0.35 + 0.65 * el.open_sky(ob, sky, 32))
    return ob


def fin(name, root_a, root_b, tip_a, tip_b, rgb, rays=11, bow=0.0, flex=1.0, nu=26, nv=9, ragged=0.10, thick=0.0, sweep=0.0, swell=0.12):
    """A web between rays, from its root line to its tip line."""
    ra, rb, ta, tb = [np.array(x, float) for x in (root_a, root_b, tip_a, tip_b)]
    across = np.cross(rb - ra, ta - ra)
    across /= max(np.linalg.norm(across), 1e-9)

    def f(u, v):
        # It narrows to a rounded end, and is swept back on its way there.
        far = v * (1 - ragged * (0.5 + 0.5 * np.cos(u * rays * math.tau)) * v)
        mid = ((ra + rb) * 0.5)[:, None] * (1 - far) + ((ta + tb) * 0.5)[:, None] * far
        wide = ((rb - ra)[:, None] * (1 - far) + (tb - ta)[:, None] * far) * np.sqrt(np.clip(1 - 0.94 * far ** 5, 0, 1)) * (1 + swell * np.sin(math.pi * np.clip(far * 1.1, 0, 1)))
        back = (rb - ra) / max(np.linalg.norm(rb - ra), 1e-9)
        p = mid + (u - 0.5) * wide + back[:, None] * sweep * (far * far - 0.0)
        return p + across[:, None] * (bow * np.sin(math.pi * v * 0.5) + thick * np.cos(u * rays * math.tau))

    def paint(u, v):
        ray = 0.5 + 0.5 * np.cos(u * rays * math.tau)
        a, b = np.asarray(rgb[0], float), np.asarray(rgb[1], float)
        return el.mix(a, b, np.clip(v, 0, 1)) * (0.65 + 0.5 * ray)[:, None]
    return grid(name, nu, nv, f, paint, lambda u, v: flex * v ** 1.4)


def eye(name, at, r, rgb=(0.015, 0.012, 0.010), ring=None):
    L = el.Leaves()
    L.bead(at, r, rgb, 0.0, 1.0, level=3)
    ob = L.make(name)
    if ring is not None:
        M = el.Leaves()
        M.bead((at[0] - math.copysign(r * 0.35, at[0]) if at[0] else 0, at[1], at[2]), r * 1.22, ring, 0.0, 1.0, level=3)
        ob = whole(name, M.make(name + "r"), ob)
    return ob


# --- What stands on the floor -----------------------------------------------------------------------------

def frond(name, high, wide, tone, lean=0.12, ribs=19):
    """A quilted leaf that is no plant: it takes its food out of the water that passes."""
    rng = el.rng_of(name)
    a, b = np.array(tone[0]), np.array(tone[1])

    def outline(v):
        return wide * np.sin(math.pi * np.clip(v * 0.93 + 0.07, 0, 1)) ** 0.72 * (1 - 0.35 * v)

    def f(u, v):
        x = (u * 2 - 1)
        s = np.abs(x)
        # The quilts climb from the middle outward.
        ph = (v - 0.20 * s) * ribs
        puff = np.abs(np.sin(ph * math.pi)) ** 0.7
        edge = 1 + 0.05 * np.abs(np.sin(ph * math.pi))
        y = -lean * high * v * v + 0.16 * wide * (s ** 2) * 1.2 + 0.035 * wide * puff * (1 - s ** 6)
        return np.array([x * outline(v) * edge, y, 0.10 * high + 0.90 * high * v + 0.10 * high * s * (1 - v)])

    def rgb(u, v):
        s = np.abs(u * 2 - 1)
        ph = (v - 0.20 * s) * ribs
        puff = np.abs(np.sin(ph * math.pi)) ** 0.6
        return el.mix(a, b, 0.25 + 0.75 * s) * (0.40 + 0.75 * puff)[:, None] * (0.75 + 0.35 * v)[:, None]
    leaf = grid(name + "l", 41, 96, f, rgb, lambda u, v: v ** 1.5 * 0.9)
    L = el.Leaves()
    path = [Vector((0, 0.004 - lean * high * t * t, high * (0.0 + 0.96 * t))) for t in np.linspace(0, 1, 12)]
    L.stalk(path, [wide * 0.075 * (1.15 - 0.95 * t) for t in np.linspace(0, 1, 12)], lambda t: Vector(a * 0.8), lambda t: 0.9 * t ** 1.5, 8)
    L.bead((0, 0, 0.0), wide * 0.24, a * 0.6, 0.0, 0.35, level=3)
    return whole(name, leaf, L.make(name + "s"))


def cup(name, vessels, tone, tris_u=56):
    """Vessels that draw the sea in through their walls and let it out at the top."""
    a, b = np.array(tone[0]), np.array(tone[1])
    obs = []
    for i, (x, y, high, wide, lean) in enumerate(vessels):
        def f(u, v, x=x, y=y, high=high, wide=wide, lean=lean, i=i):
            w = u * math.tau
            # Up the outside, over the lip, down the inside.
            out = np.clip(v / 0.72, 0, 1)
            inn = np.clip((v - 0.72) / 0.28, 0, 1)
            z = np.where(v < 0.72, out, 1 - 0.55 * inn)
            r = wide * (0.34 + 0.66 * out ** 0.62 - 0.10 * out ** 5) * np.where(v < 0.72, 1.0, 0.86 - 0.25 * inn)
            rib = 0.055 * np.cos(w * 13) * np.where(v < 0.72, 1, 0.3)
            band = 0.05 * np.sin(z * 26 + i)
            r = r * (1 + rib + band * 0.6)
            return np.array([x + np.cos(w) * r + lean * z * z * high, y + np.sin(w) * r, z * high])

        def rgb(u, v, i=i):
            out = np.clip(v / 0.72, 0, 1)
            c = el.mix(a, b, out ** 1.5) * (0.62 + 0.38 * np.cos(u * math.tau * 13))[:, None]
            return c * np.where(v < 0.72, 1.0, 0.25 + 0.4 * (1 - np.clip((v - 0.72) / 0.28, 0, 1)))[:, None]
        obs.append(grid(name + str(i), tris_u, 44, f, rgb, lambda u, v: 0.10 * np.clip(v / 0.72, 0, 1), True))
    return whole(name, *obs)


def bush(name, count, high, tone):
    """Branches that fork, each ending in a round tip."""
    rng = el.rng_of(name)
    L = el.Leaves()
    a, b = Vector(tone[0]), Vector(tone[1])

    def grow(p, d, long, r, left, far):
        q = [p + d * long * t + Vector((0, 0, 0.12 * long * t * t)) for t in np.linspace(0, 1, 5)]
        L.stalk(q, [r * (1 - 0.18 * t) for t in np.linspace(0, 1, 5)], lambda t: a.lerp(b, min((far + t * long) / high, 1)), lambda t: 0.5 * min((far + t * long) / high, 1) ** 1.5, 7)
        if left == 0:
            L.bead(q[-1], r * 1.05, b * 1.15, 0.5, 1.1, d, 2)
            return
        for s in range(2 if rng.random() < 0.8 else 3):
            turn = Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(0.0, 0.7)))
            grow(q[-1], (d + turn * 0.62).normalized(), long * rng.uniform(0.70, 0.95), r * 0.78, left - 1, far + long)
    for i in range(count):
        w = i / count * math.tau + rng.uniform(-0.4, 0.4)
        grow(Vector((math.cos(w) * 0.02, math.sin(w) * 0.02, -0.01)), Vector((math.cos(w) * 0.5, math.sin(w) * 0.5, 1)).normalized(), high * 0.27, high * 0.052, 3, 0.0)
    return L.make(name, high * 0.15)


def lily(name, high, arms, reach, tone):
    """A stalk of beads with a crown of feathered arms held open to the water."""
    rng = el.rng_of(name)
    a, b = Vector(tone[0]), Vector(tone[1])
    L = el.Leaves()
    n = 46
    path = [Vector((0.05 * high * math.sin(t * 2.4), 0.03 * high * math.sin(t * 3.1), high * t)) for t in np.linspace(0, 1, n)]
    L.stalk(path, [reach * (0.034 + 0.012 * (k % 2)) for k in range(n)], lambda t: a * (0.7 + 0.5 * t), lambda t: 0.55 * t * t, 8)
    top = path[-1]
    L.bead(top + Vector((0, 0, reach * 0.05)), reach * 0.13, a, 0.55, 1.1, level=3)
    for i in range(arms):
        w = i / arms * math.tau
        out, up = Vector((math.cos(w), math.sin(w), 0)), Vector((0, 0, 1))
        side = Vector((-out.y, out.x, 0))
        open_ = rng.uniform(0.75, 1.05)
        m = 22
        pts = [top + out * reach * (0.10 + open_ * (0.80 * t - 0.10 * t * t)) + up * reach * (0.10 + 0.30 * t + 0.95 * t * t - 0.30 * t ** 3) for t in np.linspace(0, 1, m)]
        L.stalk(pts, [reach * 0.026 * (1.05 - 0.8 * k / (m - 1)) for k in range(m)], lambda t: a.lerp(b, t), lambda t: 0.55 + 0.45 * t, 5)
        for k in range(2, m):
            t = k / (m - 1)
            along = (pts[k] - pts[k - 1]).normalized()
            inward = (up * 0.7 - out * 0.7).normalized()
            for s in (-1, 1):
                L.blade(pts[k], side * s, (side * s * 0.8 + along * 0.55 + inward * 0.25).normalized(), reach * 0.24 * math.sin(math.pi * min(0.15 + t * 0.85, 1)) ** 0.7 + 0.002, reach * 0.011, 0.2,
                        lambda u, q: a.lerp(b, 0.4 + 0.6 * u) * 1.05, lambda u, t=t: min(0.55 + 0.45 * t + 0.1 * u, 1), 3, 0.1)
    return L.make(name)


def seafloor():
    rose, sand, violet, ochre, bone = ((0.36, 0.10, 0.12), (0.62, 0.30, 0.26)), ((0.40, 0.30, 0.17), (0.66, 0.54, 0.34)), ((0.20, 0.10, 0.28), (0.46, 0.30, 0.52)), ((0.42, 0.18, 0.05), (0.74, 0.44, 0.14)), ((0.44, 0.38, 0.30), (0.74, 0.68, 0.56))
    frond("Frond_A", 0.95, 0.155, rose)
    frond("Frond_B", 0.55, 0.13, sand, 0.22, 13)
    cup("Cup_A", [(0, 0, 0.42, 0.115, 0.04), (0.17, 0.05, 0.30, 0.085, 0.10), (-0.12, 0.13, 0.24, 0.075, -0.12), (0.03, -0.17, 0.17, 0.06, 0.0)], ochre)
    cup("Cup_B", [(0, 0, 0.72, 0.062, 0.03), (0.11, 0.03, 0.56, 0.055, 0.08), (-0.09, 0.07, 0.62, 0.052, -0.06), (0.04, -0.10, 0.40, 0.05, 0.05), (-0.05, -0.09, 0.30, 0.045, -0.10)], violet)
    bush("Bush_A", 5, 0.42, ((0.34, 0.06, 0.05), (0.72, 0.22, 0.12)))
    bush("Bush_B", 7, 0.26, ((0.25, 0.24, 0.10), (0.60, 0.58, 0.28)))
    lily("Lily_A", 0.95, 12, 0.30, ((0.40, 0.12, 0.10), (0.80, 0.46, 0.30)))
    lily("Lily_B", 0.60, 10, 0.22, bone)


# --- What swims, and what crawls under it --------------------------------------------------------------------

def darter():
    """Small, slim and quick, with no jaw yet: a round mouth, a row of gill holes, a tail."""
    s = ea.Solid((0, -0.56, -0.20), (0.13, 0.52, 0.20), 0.0048)
    s.tube([(0, -0.44, 0.012, 0.010, 0.020, 0.020), (0, -0.32, 0.008, 0.022, 0.036, 0.034), (0, -0.14, 0.003, 0.046, 0.066, 0.066), (0, 0.06, 0.0, 0.064, 0.090, 0.088),
            (0, 0.24, 0.0, 0.070, 0.092, 0.084), (0, 0.38, -0.004, 0.058, 0.068, 0.060), (0, 0.465, -0.012, 0.034, 0.034, 0.030)], 0.01, 36)
    s.ball((0, 0.495, -0.022), (0.018, 0.022, 0.013), 0.006, cut=True)
    s.ball((0.060, 0.352, 0.022), (0.020, 0.030, 0.030), 0.012)
    for i in range(6):
        s.ball((0.074 - 0.0015 * i, 0.255 - 0.034 * i, -0.012 - 0.003 * i), (0.012, 0.0075, 0.012), 0.003, cut=True)

    def rgb(p, n):
        x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
        c = el.mix((0.62, 0.66, 0.62), (0.055, 0.130, 0.165), st(-0.030, 0.045, z + 0.01 * el.noise(p * 14, 3)))
        band = np.exp(-((z - 0.004 - 0.02 * np.sin(y * 3)) / 0.012) ** 2) * st(-0.42, -0.2, y) * st(0.32, 0.20, y)
        c = el.mix(c, (0.85, 0.42, 0.10), 0.85 * band)
        c = c * (1 - 0.35 * np.clip(np.cos(y * 55 + z * 30), 0, 1) * st(0.01, 0.06, z))[:, None]
        return c
    body = solid("Darter", s, rgb, 0.0, 0.10, 3000)
    web = ((0.10, 0.17, 0.19), (0.55, 0.42, 0.22))
    tail = whole("t", fin("t1", (0, -0.42, 0.018), (0, -0.44, 0.010), (0, -0.60, 0.150), (0, -0.52, 0.004), web, 7, 0, 0.8, 16, 5), fin("t2", (0, -0.42, -0.010), (0, -0.44, 0.008), (0, -0.585, -0.110), (0, -0.52, 0.004), web, 7, 0, 0.8, 16, 5))
    back = fin("b", (0, 0.06, 0.082), (0, -0.20, 0.058), (0, -0.06, 0.150), (0, -0.27, 0.085), web, 8, 0, 0.5, 18, 4)
    return whole("Darter", body, tail, back, eye("eL", (-0.074, 0.352, 0.024), 0.0175, ring=(0.75, 0.62, 0.25)), eye("eR", (0.074, 0.352, 0.024), 0.0175, ring=(0.75, 0.62, 0.25)))


def giant():
    """The largest thing alive: it swims with its mouth open and strains the sea through its throat."""
    s = ea.Solid((0, -0.52, -0.17), (0.16, 0.54, 0.16), 0.0032)
    s.tube([(0, -0.445, 0.010, 0.0075, 0.016, 0.015), (0, -0.36, 0.008, 0.017, 0.030, 0.028), (0, -0.22, 0.004, 0.038, 0.054, 0.052), (0, -0.05, 0.0, 0.064, 0.082, 0.082), (0, 0.12, 0.0, 0.084, 0.098, 0.104),
            (0, 0.26, 0.0, 0.094, 0.096, 0.112), (0, 0.38, 0.002, 0.096, 0.080, 0.100), (0, 0.46, 0.006, 0.086, 0.056, 0.074), (0, 0.505, 0.010, 0.066, 0.034, 0.044)], 0.01, 48)
    s.tube([(0, -0.30, 0.048, 0.010, 0.012, 0.01), (0, -0.05, 0.082, 0.014, 0.014, 0.01), (0, 0.20, 0.100, 0.018, 0.010, 0.01), (0, 0.38, 0.080, 0.02, 0.008, 0.01)], 0.05, 20)
    # The mouth, wide and never shut, and the throat behind it.
    s.tube([(0, 0.30, -0.030, 0.050, 0.030, 0.034), (0, 0.42, -0.022, 0.072, 0.036, 0.044), (0, 0.54, -0.014, 0.080, 0.034, 0.046)], 0.012, 14, cut=True)
    s.ball((0.088, 0.415, 0.032), (0.012, 0.018, 0.015), 0.02)
    for i in range(5):
        y = 0.270 - 0.040 * i
        s.tube([(0.080, y + 0.018, -0.078, 0.030, 0.0034, 0.0034), (0.100, y, -0.030, 0.026, 0.0040, 0.0040), (0.098, y - 0.006, 0.030, 0.022, 0.0030, 0.0030)], 0.004, 12, cut=True)
    s.tube([(0.080, 0.34, -0.050, 0.012, 0.010, 0.010), (0.098, 0.40, -0.040, 0.010, 0.009, 0.009), (0.080, 0.488, -0.048, 0.009, 0.008, 0.008), (0, 0.522, -0.058, 0.010, 0.008, 0.008)], 0.02, 20)

    def rgb(p, n):
        x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
        wild = el.fbm(p * 7, 21, 3)
        c = el.mix((0.60, 0.62, 0.58), (0.050, 0.085, 0.105), st(-0.062, -0.012, z + 0.018 * wild))
        # Pale spots in rows over a dark back: no two alike.
        q = p * np.array([34, 24, 34])
        cell = np.floor(q + 0.5)
        h = el.hash3(cell[:, 0].astype(np.int64), cell[:, 1].astype(np.int64), cell[:, 2].astype(np.int64), 7)
        r = 0.20 + 0.20 * ((h & 255) / 255.0)
        dot = st(r + 0.05, r - 0.05, np.linalg.norm(q - cell, axis=1)) * ((h >> 9 & 255) / 255.0 > 0.35)
        c = el.mix(c, (0.52, 0.62, 0.62), 0.75 * dot * st(-0.045, -0.005, z))
        bar = np.clip(np.cos(y * 62 + 2 * wild), 0, 1) ** 6 * st(-0.02, 0.03, z)
        c = el.mix(c, (0.30, 0.40, 0.42), 0.35 * bar)
        pleat = np.clip(np.cos(x * 420), 0, 1) ** 2 * st(-0.045, -0.075, z) * st(-0.02, 0.06, y) * st(0.42, 0.36, y)
        c = c * (1 - 0.55 * pleat)[:, None]
        c = el.mix(c, (0.20, 0.24, 0.25), 0.5 * st(0.05, 0.35, wild) * st(-0.04, -0.07, z))
        throat = st(0.30, 0.36, y) * (x < 0.082) * (np.abs(z + 0.018) < 0.045) * st(0.7, 0.2, np.abs(n[:, 0]))
        c = el.mix(c, (0.40, 0.17, 0.15), 0.75 * throat * st(0.52, 0.44, y))
        return c
    body = solid("Giant", s, rgb, 0.0, 0.14, 22000)
    web = ((0.055, 0.085, 0.10), (0.16, 0.20, 0.21))
    pec = fin("p", (0.085, 0.215, -0.058), (0.074, 0.095, -0.062), (0.300, 0.060, -0.140), (0.285, 0.015, -0.135), web, 9, 0.016, 0.45, 40, 18, 0.03, 0.0010, 0.075, 0.25)
    vent = fin("v", (0.050, -0.10, -0.060), (0.040, -0.17, -0.052), (0.120, -0.200, -0.105), (0.080, -0.225, -0.090), web, 6, 0.004, 0.4, 22, 7, 0.05)
    up = fin("u", (0, -0.42, 0.026), (0, -0.462, 0.010), (0, -0.545, 0.195), (0, -0.560, 0.160), web, 9, 0, 0.5, 34, 14, 0.03, 0.0010, 0.03, 0.2)
    lo = fin("l", (0, -0.42, -0.010), (0, -0.462, 0.010), (0, -0.530, -0.130), (0, -0.545, -0.100), web, 8, 0, 0.5, 30, 12, 0.03, 0.0010, 0.02, 0.2)
    back = fin("b", (0, -0.02, 0.088), (0, -0.13, 0.066), (0, -0.115, 0.165), (0, -0.165, 0.120), web, 8, 0, 0.3, 26, 9, 0.05)
    return whole("Giant", body, pec, mirrored(pec), vent, mirrored(vent), up, lo, back, eye("eL", (-0.0965, 0.418, 0.032), 0.0090, ring=(0.20, 0.22, 0.20)), eye("eR", (0.0965, 0.418, 0.032), 0.0090, ring=(0.20, 0.22, 0.20)))


def paddler():
    """A hunter that rows with the lobes of its sides, its eyes on stalks, two jointed arms before its mouth."""
    s = ea.Solid((0, -0.40, -0.10), (0.17, 0.42, 0.13), 0.0036)
    rows = []
    for i in range(12):
        t = i / 11
        y = -0.34 + 0.56 * t
        w = 0.020 + 0.098 * math.sin(math.pi * min(0.10 + 0.72 * t, 1)) ** 0.9
        s.ball((0, y, 0.006 * math.sin(math.pi * t)), (w, 0.034, 0.030 + 0.026 * math.sin(math.pi * min(t + 0.08, 1))), 0.012, (-14, 0, 0))
        rows.append((y, w))
    s.ball((0, 0.275, 0.004), (0.098, 0.090, 0.050), 0.02, (-4, 0, 0))
    s.ball((0, 0.27, 0.036), (0.066, 0.075, 0.024), 0.02, (-6, 0, 0))
    s.tube([(0.050, 0.300, 0.030, 0.016, 0.016, 0.016), (0.098, 0.318, 0.058, 0.013, 0.013, 0.013), (0.122, 0.324, 0.068, 0.020, 0.020, 0.020)], 0.015, 12)
    s.ball((0, 0.285, -0.050), (0.034, 0.030, 0.018), 0.006, cut=True)

    def rgb(p, n):
        x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
        c = el.mix((0.62, 0.50, 0.38), (0.36, 0.085, 0.050), st(-0.020, 0.015, z))
        c = el.mix(c, (0.100, 0.035, 0.040), 0.75 * np.clip(np.cos((y + 0.34) / 0.56 * 11 * math.tau), 0, 1) ** 2 * st(0.0, 0.02, z) * (y < 0.22))
        c = el.mix(c, (0.80, 0.52, 0.20), 0.7 * np.exp(-((x - 0.045) / 0.010) ** 2) * st(0.0, 0.02, z))
        return c
    body = solid("Paddler", s, rgb, 0.0, 0.10, 9000)
    obs = [body]
    web = ((0.42, 0.12, 0.07), (0.88, 0.58, 0.28))
    for i, (y, w) in enumerate(rows[1:]):
        k = (i + 1) / 11
        far = 0.055 + 0.125 * math.sin(math.pi * min(0.14 + 0.78 * k, 1)) ** 0.8
        f = fin("f%d" % i, (w * 0.80, y + 0.030, -0.004), (w * 0.80, y - 0.026, -0.002), (w + far, y - 0.030, -0.018), (w + far * 0.72, y - 0.075, -0.014), web, 5, 0.010, 0.75, 14, 7, 0.04, 0.0012)
        obs += [f, mirrored(f)]
    for i, (dx, dz) in enumerate(((0.10, 0.02), (0.155, 0.055), (0.175, 0.10))):
        f = fin("t%d" % i, (0.010, -0.325 + 0.012 * i, 0.012), (0.012, -0.350, 0.008), (dx, -0.455 + 0.035 * i, dz + 0.02), (dx * 0.72, -0.485 + 0.03 * i, dz), web, 5, 0.004, 0.4, 12, 6, 0.04)
        obs += [f, mirrored(f)]
    L = el.Leaves()
    for sx in (-1, 1):
        path = [Vector((sx * (0.036 - 0.012 * t), 0.345 + 0.135 * math.sin(t * 2.2), -0.022 - 0.120 * (1 - math.cos(t * 2.2)) * 0.55)) for t in np.linspace(0, 1, 23)]
        L.stalk(path, [0.0165 * (1.08 - 0.75 * k / 22) * (1.0 + 0.22 * (k % 2)) for k in range(23)], lambda t: Vector((0.46, 0.13, 0.07)).lerp(Vector((0.80, 0.42, 0.18)), t), lambda t: 0.10 * t, 9)
        for k in range(3, 22, 2):
            d = (path[k + 1] - path[k]).normalized()
            inn = Vector((0, d.z, -d.y))
            if inn.y > 0:
                inn = -inn
            L.stalk([path[k], path[k] + inn * 0.026 + d * 0.004, path[k] + inn * 0.042 + d * 0.014], [0.0048, 0.0032, 0.0008], lambda t: Vector((0.80, 0.52, 0.28)), lambda t: 0.1, 5)
    obs.append(L.make("arms", 0.05))
    for sx in (-1, 1):
        obs.append(eye("e%d" % sx, (sx * 0.129, 0.330, 0.071), 0.0215, (0.022, 0.018, 0.022)))
    return whole("Paddler", *obs)


def shield():
    """A dome of plates in three lobes, that walks on its many legs and rolls up when it is touched."""
    def edge(y):
        head = np.sqrt(np.clip(1 - ((y - 0.20) / 0.30) ** 2, 0, 1)) * 0.345
        body = 0.300 * np.clip(1 - ((0.20 - y) / 0.72) ** 2.2, 0, 1) ** 0.62
        return np.where(y > 0.20, head, np.where(y > 0.12, 0.345, body))

    def f(u, v):
        y = 0.499 - 0.985 * v
        x = u * 2 - 1
        w = edge(y) + 0.004
        s = np.abs(x)
        axis = 0.36 * (1 - 0.35 * v)
        dome = 0.125 * np.clip(1 - (y / 0.52) ** 4, 0, 1) ** 0.6 * np.clip(1 - s ** 2.4, 0, 1) ** 0.75
        lobe = 0.060 * np.clip(1 - (s / axis) ** 2, 0, 1) ** 0.6 * st(0.42, 0.33, y) * st(-0.44, -0.30, y)
        seg = (0.12 - y + 0.05 * s * s) * 24
        mid = st(0.125, 0.10, y) * st(-0.35, -0.30, y)
        ridge = 0.0125 * (seg - np.floor(seg)) ** 1.5 * mid * (1 - s ** 8)
        brow = 0.030 * np.exp(-(((s - 0.47) / 0.10) ** 2 + ((y - 0.235) / 0.060) ** 2))
        groove = -0.012 * np.exp(-((s - axis) / 0.045) ** 2) * np.clip(1 - (y / 0.5) ** 6, 0, 1)
        # Spines at the corners of the head and the ends of the plates.
        tooth = 0.045 * mid * (seg - np.floor(seg)) * s ** 10 * (1 - 0.4 * v)
        horn = 0.17 * np.clip(1 - np.abs(y - 0.125) / 0.035, 0, 1) * s ** 14
        return np.array([np.sign(x) * (s * w + tooth * 0.6 + horn * 0.12), y - tooth * 0.9 - horn, 0.030 + dome + lobe + ridge + brow + groove - 0.012 * s ** 6])

    def rgb(u, v):
        y = 0.499 - 0.985 * v
        s = np.abs(u * 2 - 1)
        seg = (0.12 - y + 0.05 * s * s) * 24
        cut = st(0.80, 0.98, seg - np.floor(seg)) * st(0.125, 0.10, y) * st(-0.35, -0.30, y)
        c = el.mix((0.17, 0.115, 0.055), (0.33, 0.235, 0.110), st(0.2, 0.9, s))
        c = el.mix(c, (0.52, 0.40, 0.20), 0.6 * st(0.90, 1.0, s))
        blot = el.fbm(np.stack([s * 3, y * 9, s * 0], 1), 41, 3)
        c = c * (0.85 + 0.4 * blot)[:, None]
        return c * (1 - 0.65 * cut)[:, None]
    top = grid("Shield", 81, 170, f, rgb, 0.0, sky=0.12)
    L = el.Leaves()
    for i in range(11):
        y = 0.24 - 0.052 * i
        long = 0.34 * (1 - 0.045 * i) if i else 0.30
        for sx in (-1, 1):
            q = [(sx * 0.05, y, 0.050), (sx * (0.10 + long * 0.40), y - 0.01, 0.080), (sx * (0.10 + long * 0.75), y - 0.03, 0.050), (sx * (0.10 + long * 0.92), y - 0.045, 0.0)]
            L.stalk(q, [0.0125, 0.0105, 0.0075, 0.0030], lambda t: Vector((0.30, 0.19, 0.08)), lambda t: 0.10 + 0.90 * t, 5)
    legs = L.make("Shield_Legs")
    M = el.Leaves()
    for sx in (-1, 1):
        q = [Vector((sx * (0.07 + 0.20 * t + 0.10 * t * t), 0.44 + 0.46 * t - 0.16 * t * t, 0.045 + 0.06 * math.sin(t * 3))) for t in np.linspace(0, 1, 16)]
        M.stalk(q, [0.0085 * (1.1 - t) + 0.0012 * (k % 2) for k, t in enumerate(np.linspace(0, 1, 16))], lambda t: Vector((0.36, 0.22, 0.09)), lambda t: 0.5 * t * t, 5)
    return whole("Shield", top, M.make("feelers"), eye("eL", (-0.158, 0.232, 0.158), 0.026, (0.045, 0.030, 0.018)), eye("eR", (0.158, 0.232, 0.158), 0.026, (0.045, 0.030, 0.018))), legs


def cone():
    """A long shell with something clever living in the mouth of it."""
    n = 40

    def f(u, v):
        w = u * math.tau
        r = 0.098 * (v * 0.99 + 0.01) ** 0.92 * (1 + 0.018 * np.sin(v * 92))
        r = np.where(v > 0.965, r * (1 - 0.35 * (v - 0.965) / 0.035), r)
        return np.array([np.cos(w) * r, -0.62 + 0.80 * v, np.sin(w) * r])

    def rgb(u, v):
        w = u * math.tau
        up = 0.5 + 0.5 * np.sin(w)
        zig = np.cos(v * 46 + 1.6 * np.cos(w * 4))
        c = el.mix((0.70, 0.62, 0.48), (0.42, 0.13, 0.045), st(-0.1, 0.35, zig) * (0.25 + 0.75 * up))
        return c * (0.65 + 0.35 * up)[:, None]
    shell = grid("Cone", n, 120, f, rgb, 0.0, True)
    s = ea.Solid((0, 0.08, -0.12), (0.13, 0.42, 0.12), 0.005)
    s.tube([(0, 0.12, 0, 0.078, 0.080, 0.080), (0, 0.22, 0, 0.072, 0.074, 0.074), (0, 0.29, 0, 0.050, 0.054, 0.054)], 0.01, 12)
    s.ball((0.062, 0.215, 0.012), (0.026, 0.032, 0.030), 0.015)
    head = solid("h", s, lambda p, n: el.mix((0.60, 0.42, 0.34), (0.38, 0.11, 0.09), st(-0.04, 0.04, p[:, 2] + 0.02 * el.noise(p * 40, 5))), 0.0, 0.08, 3000)
    rng = el.rng_of("cone")
    L = el.Leaves()
    for i in range(14):
        w = i / 14 * math.tau
        out = Vector((math.cos(w), 0, math.sin(w)))
        long = rng.uniform(0.20, 0.34)
        curl = rng.uniform(-0.6, 0.9)
        q = [Vector((0, 0.27, 0)) + out * (0.034 + long * (0.30 * t + 0.20 * curl * t * t)) + Vector((0, long * (t - 0.18 * t * t), 0)) for t in np.linspace(0, 1, 14)]
        L.stalk(q, [0.0125 * (1.08 - t) + 0.001 for t in np.linspace(0, 1, 14)], lambda t: Vector((0.42, 0.13, 0.10)).lerp(Vector((0.80, 0.55, 0.42)), t), lambda t: 0.8 * t ** 1.3, 6)
    return whole("Cone", shell, head, L.make("arms", 0.05), eye("eL", (-0.084, 0.218, 0.014), 0.0165, ring=(0.70, 0.50, 0.18)), eye("eR", (0.084, 0.218, 0.014), 0.0165, ring=(0.70, 0.50, 0.18)))


def jelly():
    """A bell with a fringe, hung with threads (life_jelly.gdshader: alpha is how far down it hangs)."""
    def f(u, v):
        w = u * math.tau
        out = np.clip(v / 0.62, 0, 1)
        inn = np.clip((v - 0.62) / 0.38, 0, 1)
        a = out * 1.72
        r = np.where(v < 0.62, np.sin(np.minimum(a, 1.62)) * 0.50, 0.485 - 0.30 * inn)
        z = np.where(v < 0.62, 0.40 * np.cos(a) + 0.02, 0.40 * math.cos(1.72) + 0.02 + 0.22 * inn)
        frill = st(0.42, 0.62, v) * (1 - st(0.62, 0.70, v))
        r = r * (1 + 0.035 * frill * np.cos(w * 16))
        z = z - 0.045 * frill * (0.5 + 0.5 * np.cos(w * 16))
        return np.array([np.cos(w) * r, np.sin(w) * r, z])

    def rgb(u, v):
        w = u * math.tau
        rib = np.clip(np.cos(w * 16), 0, 1) ** 4
        c = el.mix((0.72, 0.60, 0.74), (0.86, 0.46, 0.44), st(0.1, 0.55, v))
        return el.mix(c, (0.98, 0.86, 0.70), 0.7 * rib * st(0.05, 0.2, v))
    bell = grid("Jelly", 96, 34, f, rgb, 0.0, True)
    rng = el.rng_of("jelly")
    L = el.Leaves()
    for i in range(32):
        w = i / 32 * math.tau
        long = rng.uniform(0.9, 1.7)
        q = [Vector((math.cos(w) * 0.485 * (1 - 0.25 * t), math.sin(w) * 0.485 * (1 - 0.25 * t), -0.055 - long * t)) + Vector((math.sin(t * 5 + i), math.cos(t * 4 + i * 2), 0)) * 0.035 * t for t in np.linspace(0, 1, 18)]
        L.stalk(q, [0.0060 * (1.1 - t) + 0.0008 for t in np.linspace(0, 1, 18)], lambda t: Vector((0.90, 0.62, 0.56)), lambda t: 0.05 + 0.95 * t, 4)
    obs = [bell, L.make("threads")]
    for i in range(4):
        w0 = i / 4 * math.tau + 0.4

        def g(u, v, w0=w0):
            wide = 0.10 * np.sin(math.pi * np.clip(0.12 + 0.80 * v, 0, 1)) + 0.012
            fold = 0.050 * np.sin(v * 24 + u * 4) * (u * 2 - 1)
            a, b = math.cos(w0), math.sin(w0)
            x = 0.09 * (1 + 0.6 * v) + fold
            y = (u - 0.5) * 2 * wide
            return np.array([a * x - b * y, b * x + a * y, 0.16 - 1.05 * v + 0.015 * np.cos(u * 22)])
        obs.append(grid("arm%d" % i, 9, 46, g, lambda u, v: el.mix((0.92, 0.70, 0.66), (0.96, 0.84, 0.78), np.abs(u * 2 - 1)), lambda u, v: 0.02 + 0.62 * v))
    return whole("Jelly", *obs)


def swimmers():
    darter()
    giant()
    paddler()
    shield()
    cone()
    jelly()


# --- What came out ----------------------------------------------------------------------------------------------

def leg_part(name, long, r0, r1, tone, spines=0, claw=False):
    """One joint of a leg, hanging down from where it turns."""
    L = el.Leaves()
    n = 12
    q = [Vector((0, 0.05 * long * math.sin(math.pi * t), -long * t)) for t in np.linspace(0, 1, n)]
    r = [(r0 * (1 - t) + r1 * t) * (1 + 0.30 * math.exp(-((t - 0.04) / 0.07) ** 2) + 0.12 * math.exp(-((t - 0.95) / 0.06) ** 2)) for t in np.linspace(0, 1, n)]
    a, b = Vector(tone[0]), Vector(tone[1])
    L.stalk(q, r, lambda t: a.lerp(b, t), lambda t: 0.0, 9)
    for i in range(spines):
        t = 0.25 + 0.6 * i / max(spines - 1, 1)
        L.stalk([Vector((0, 0, -long * t)), Vector((0, -0.12 * long, -long * (t + 0.10)))], [r1 * 0.5, r1 * 0.08], lambda u: b, lambda u: 0.0, 4)
    if claw:
        for s in (-1, 1):
            L.stalk([Vector((0, 0, -long * 0.97)), Vector((s * 0.05 * long, 0.10 * long, -long * 1.03)), Vector((s * 0.06 * long, 0.16 * long, -long * 1.10))], [r1 * 0.8, r1 * 0.6, r1 * 0.08], lambda u: b * 0.6, lambda u: 0.0, 5)
    return L.make(name)


def scuttler():
    """Broad and plated, one unit from brow to the root of its tail spike: heavy in the air, and slow."""
    s = ea.Solid((0, -0.62, 0.02), (0.30, 0.55, 0.34), 0.0050)
    s.ball((0, 0.27, 0.150), (0.245, 0.235, 0.105), 0.02, (-6, 0, 0))
    s.ball((0, 0.24, 0.205), (0.130, 0.150, 0.065), 0.05, (-6, 0, 0))
    s.ball((0.128, 0.330, 0.218), (0.036, 0.055, 0.030), 0.03, (0, 0, -16))
    widths = [0.225, 0.228, 0.222, 0.208, 0.188, 0.160, 0.130, 0.102, 0.078]
    y = 0.065
    for i, w in enumerate(widths):
        t = i / 8
        s.ball((0, y, 0.150 - 0.020 * t), (w, 0.050, 0.088 - 0.042 * t), 0.008, (-20, 0, 0))
        s.ball((0, y - 0.006, 0.182 - 0.030 * t), (w * 0.36, 0.044, 0.070 - 0.030 * t), 0.020, (-20, 0, 0))
        y -= 0.063
    s.tube([(0, -0.605, 0.128, 0.006, 0.006, 0.006), (0, -0.52, 0.128, 0.030, 0.020, 0.020), (0, -0.46, 0.130, 0.056, 0.030, 0.030)], 0.02, 10)

    def rgb(p, n):
        x, yy, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
        wild = el.fbm(p * 11, 31, 4)
        c = el.mix((0.115, 0.070, 0.045), (0.270, 0.150, 0.070), st(-0.3, 0.5, wild))
        seg = (0.092 - yy) / 0.063
        gap = np.exp(-((seg - np.round(seg)) / 0.10) ** 2) * st(0.10, 0.07, yy)
        c = el.mix(c, (0.045, 0.026, 0.020), 0.75 * gap)
        c = el.mix(c, (0.46, 0.27, 0.11), 0.55 * st(0.75, 1.0, x / 0.235) * (yy > 0.06))
        dots = st(0.35, 0.55, el.noise(p * 46, 5)) * st(0.12, 0.17, z)
        c = el.mix(c, (0.44, 0.29, 0.15), 0.45 * dots)
        return el.mix(c, (0.40, 0.27, 0.17), st(0.11, 0.08, z) * 0.8)
    body = solid("Scuttler", s, rgb, 0.0, 0.16, 15000)
    L = el.Leaves()
    L.stalk([Vector((0, -0.58 - 0.42 * t, 0.128 + 0.10 * t * t)) for t in np.linspace(0, 1, 10)], [0.020 * (1.02 - t) + 0.001 for t in np.linspace(0, 1, 10)], lambda t: Vector((0.17, 0.09, 0.05)), lambda t: 0.0, 9)
    for sx in (-1, 1):
        L.stalk([Vector((sx * 0.05, 0.47, 0.13)), Vector((sx * 0.09, 0.56, 0.15)), Vector((sx * 0.15, 0.66, 0.12))], [0.012, 0.008, 0.002], lambda t: Vector((0.36, 0.2, 0.09)), lambda t: 0.0, 6)
    whole("Scuttler", body, L.make("tail", 0.1), eye("eL", (-0.139, 0.352, 0.232), 0.0235, (0.012, 0.010, 0.012)), eye("eR", (0.139, 0.352, 0.232), 0.0235, (0.012, 0.010, 0.012)))
    tone = ((0.20, 0.105, 0.050), (0.36, 0.205, 0.095))
    leg_part("Leg_Upper", 0.30, 0.030, 0.022, tone, 0)
    leg_part("Leg_Lower", 0.36, 0.022, 0.007, tone, 4, True)
    # The pincers it feels its way with.
    leg_part("Arm", 0.24, 0.034, 0.028, tone, 0)
    s = ea.Solid((0, -0.10, -0.34), (0.12, 0.12, 0.05), 0.0045)
    s.tube([(0, 0, 0.0, 0.026, 0.026, 0.026), (0, 0.008, -0.07, 0.044, 0.058, 0.050), (0, 0.012, -0.13, 0.036, 0.052, 0.046)], 0.01, 14)
    s.tube([(0, 0.036, -0.12, 0.024, 0.026, 0.024), (0, 0.062, -0.20, 0.017, 0.018, 0.018), (0, 0.040, -0.285, 0.006, 0.006, 0.006)], 0.012, 14)
    s.tube([(0, -0.022, -0.12, 0.022, 0.022, 0.022), (0, -0.036, -0.19, 0.014, 0.015, 0.015), (0, -0.004, -0.268, 0.005, 0.005, 0.005)], 0.012, 14)
    solid("Pincer", s, lambda p, n: el.mix((0.24, 0.12, 0.055), (0.62, 0.40, 0.20), st(-0.12, -0.26, p[:, 2])), 0.0, 0.08, 3000)


def mudwalker():
    """Half a fish: a flat head with eyes on top, a deep tail, and four lobes stout enough to lean on."""
    s = ea.Solid((0, -0.58, -0.02), (0.18, 0.55, 0.26), 0.0042)
    s.tube([(0, -0.50, 0.090, 0.008, 0.020, 0.020), (0, -0.36, 0.088, 0.026, 0.044, 0.044), (0, -0.18, 0.088, 0.060, 0.066, 0.070), (0, 0.02, 0.092, 0.086, 0.074, 0.084), (0, 0.18, 0.098, 0.092, 0.070, 0.084),
            (0, 0.30, 0.098, 0.090, 0.052, 0.062), (0, 0.42, 0.084, 0.076, 0.034, 0.042), (0, 0.50, 0.074, 0.046, 0.020, 0.028)], 0.01, 44)
    s.ball((0, 0.33, 0.084), (0.112, 0.090, 0.034), 0.04)
    s.ball((0.044, 0.345, 0.144), (0.024, 0.034, 0.022), 0.02)
    s.tube([(0.112, 0.335, 0.066, 0.02, 0.0024, 0.0024), (0.090, 0.435, 0.062, 0.024, 0.0026, 0.0026), (0.0, 0.520, 0.062, 0.028, 0.0026, 0.0026)], 0.003, 22, cut=True)
    s.ball((0.085, 0.165, 0.060), (0.036, 0.048, 0.036), 0.03)
    s.ball((0.058, -0.165, 0.052), (0.026, 0.036, 0.028), 0.03)
    s.tube([(0.104, 0.245, 0.10, 0.02, 0.003, 0.003), (0.112, 0.225, 0.065, 0.02, 0.003, 0.003), (0.090, 0.225, 0.034, 0.02, 0.003, 0.003)], 0.006, 12, cut=True)

    def rgb(p, n):
        x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
        wild = el.fbm(p * np.array([13, 8, 13]), 51, 4)
        c = el.mix((0.52, 0.46, 0.30), (0.125, 0.130, 0.060), st(0.055, 0.105, z + 0.02 * wild))
        blot = st(0.10, 0.32, wild) * st(0.06, 0.10, z)
        c = el.mix(c, (0.050, 0.055, 0.032), 0.75 * blot)
        scale = 0.5 + 0.5 * np.cos(y * 170) * np.cos((np.arctan2(z - 0.09, x)) * 17)
        return c * (0.82 + 0.30 * scale * st(0.30, 0.24, y))[:, None]
    body = solid("Walker", s, rgb, 0.0, 0.12, 14000)
    web = ((0.13, 0.13, 0.06), (0.36, 0.32, 0.17))
    up = fin("u", (0, -0.24, 0.138), (0, -0.49, 0.105), (0, -0.33, 0.215), (0, -0.60, 0.155), web, 14, 0, 0.35, 44, 6, 0.08, 0.001)
    lo = fin("l", (0, -0.28, 0.040), (0, -0.49, 0.075), (0, -0.36, -0.005), (0, -0.60, 0.050), web, 12, 0, 0.3, 38, 6, 0.08, 0.001)
    whole("Walker", body, up, lo, eye("eL", (-0.050, 0.352, 0.156), 0.0165, ring=(0.52, 0.36, 0.10)), eye("eR", (0.050, 0.352, 0.156), 0.0165, ring=(0.52, 0.36, 0.10)))
    # One lobe: a short stout arm with a fan of rays for a hand. It reaches along +X from its joint.
    for name, k in (("Lobe_Fore", 1.0), ("Lobe_Hind", 0.72)):
        s = ea.Solid((0, -0.10 * k, -0.06 * k), (0.20 * k, 0.10 * k, 0.06 * k), 0.0036)
        s.tube([(0.0, 0, 0, 0.030 * k, 0.030 * k, 0.030 * k), (0.060 * k, -0.004, -0.004, 0.027 * k, 0.027 * k, 0.027 * k), (0.120 * k, -0.018 * k, -0.012 * k, 0.020 * k, 0.026 * k, 0.026 * k)], 0.01, 14)
        arm = solid(name, s, rgb_of((0.17, 0.165, 0.078), (0.10, 0.10, 0.05)), 0.0, 0.06, 1500)
        # (the solid is its own mirror: keep the half that reaches out)
        p, _ = el.points(arm)
        el.put(arm, np.stack([np.maximum(p[:, 0], -0.004), p[:, 1], p[:, 2]], 1))
        f = fin(name + "f", (0.105 * k, 0.020 * k, -0.010 * k), (0.105 * k, -0.045 * k, -0.012 * k), (0.215 * k, 0.050 * k, -0.026 * k), (0.180 * k, -0.115 * k, -0.026 * k), web, 9, 0.002, 0.25, 30, 7, 0.14, 0.0016)
        whole(name, arm, f)


def rgb_of(a, b):
    return lambda p, n: el.mix(a, b, st(-0.4, 0.4, el.noise(p * 60, 8)))
