# The grazers of the age of life (scripts/life/life_grazer.gd), built by early_life.py:
#
#   blender --background --factory-startup --python game/assets/art/src/early_life.py -- grazers
#
# A light antelope of open country, one skin over one skeleton. The body is a solid: tubes with an
# oval section along the spine, the neck and every bone, muscles as flattened balls on them, run
# together where flesh does and cut where it folds (Solid below). It is then meshed, thinned, painted
# and bound to the bones. Metres, Z up, facing +Y, standing on z = 0; the withers are 1.0 m high.
#
# What the shader (life_coat.gdshader) reads:
#   Col     the coat's colour, square-rooted, times the open sky; alpha as in life_body.gdshader
#   UV, UV2.x   where the point stands at rest (y, z and x), so the hair moves with the hide
#   UV2.y   how long the hair is
import math
from concurrent.futures import ThreadPoolExecutor

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

import early_life as el

STEP = 0.0032      # the grid the solid is worked out on


# --- Solids ----------------------------------------------------------------------------------------

def smin(a, b, k):
    if k <= 0:
        return np.minimum(a, b)
    h = np.maximum(k - np.abs(a - b), 0) / k
    return np.minimum(a, b) - h * h * h * k / 6


def spline(rows, n):
    """Through rows of numbers, smoothly (Catmull-Rom), n samples in all."""
    r = np.asarray(rows, float)
    d = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(r[:, :3], axis=0), axis=1))])
    out = []
    for t in np.linspace(0, d[-1], n):
        i = min(max(np.searchsorted(d, t, 'right') - 1, 0), len(r) - 2)
        u = (t - d[i]) / max(d[i + 1] - d[i], 1e-9)
        p0, p1, p2, p3 = r[max(i - 1, 0)], r[i], r[i + 1], r[min(i + 2, len(r) - 1)]
        out.append(0.5 * (2 * p1 + (p2 - p0) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u ** 2 + (3 * p1 - p0 - 3 * p2 + p3) * u ** 3))
    return np.array(out)


class Solid:
    """A signed distance on a grid over x >= 0 (the other half is its mirror)."""

    def __init__(self, low, high, step=STEP):
        self.step = step
        self.low = np.array(low, float)
        self.n = np.ceil((np.array(high) - self.low) / step).astype(int) + 1
        self.d = np.full(self.n, 0.2, np.float32)
        self.parts = []          # worked out side by side, laid on in order (work)

    def _box(self, low, high):
        a = np.clip(np.floor((np.asarray(low) - self.low) / self.step).astype(int), 0, self.n)
        b = np.clip(np.ceil((np.asarray(high) - self.low) / self.step).astype(int) + 1, 0, self.n)
        ax = [self.low[i] + np.arange(a[i], b[i]) * self.step for i in range(3)]
        g = np.meshgrid(*ax, indexing='ij', sparse=True)
        return tuple(slice(a[i], b[i]) for i in range(3)), [x.astype(np.float32) for x in g]

    def _lay(self, at, d, k, cut):
        old = self.d[at]
        self.d[at] = -smin(-old, d, k) if cut else smin(old, d, k)

    def work(self):
        with ThreadPoolExecutor(6) as pool:
            for at, d, k, cut in pool.map(lambda f: f[0](*f[1:]), self.parts):
                self._lay(at, d, k, cut)
        self.parts = []

    def tube(self, *a, **b):
        self.parts.append((lambda: self._tube(*a, **b),))
        return self

    def ball(self, *a, **b):
        self.parts.append((lambda: self._ball(*a, **b),))
        return self

    def _tube(self, rows, k=0.02, n=28, cut=False):
        """Rows of (x, y, z, half width, half depth above, below): the oval lies across the path, its
        width toward x. "Above" is to the left of the way the path runs, seen from +x."""
        r = spline(rows, n)
        big = r[:, 3:].max() + max(k * 1.5, 0.012)
        at, (X, Y, Z) = self._box(r[:, :3].min(0) - big, r[:, :3].max(0) + big)
        best = np.full(np.broadcast_shapes(X.shape, Y.shape, Z.shape), 1e9, np.float32)
        out = best.copy()
        for a, b in zip(r[:-1], r[1:]):
            e = b[:3] - a[:3]
            ll = max(float(e @ e), 1e-12)
            t = np.clip(((X - a[0]) * e[0] + (Y - a[1]) * e[1] + (Z - a[2]) * e[2]) / ll, 0, 1)
            dx = X - (a[0] + e[0] * t)
            dy = Y - (a[1] + e[1] * t)
            dz = Z - (a[2] + e[2] * t)
            far = dx * dx + dy * dy + dz * dz
            ln = math.hypot(e[1], e[2]) or 1.0
            ny, nz = -e[2] / ln, e[1] / ln            # across the path, in the plane of the body
            v = dy * ny + dz * nz
            along = dy * e[1] / ln + dz * e[2] / ln   # past the ends
            w = a[3] + (b[3] - a[3]) * t
            h = np.where(v > 0, a[4] + (b[4] - a[4]) * t, a[5] + (b[5] - a[5]) * t)
            m = np.minimum(w, h)
            q2 = (dx / w) ** 2 + (v / h) ** 2 + (along / m) ** 2
            k0 = np.sqrt(q2)
            k1 = np.sqrt((dx / w ** 2) ** 2 + (v / h ** 2) ** 2 + (along / m ** 2) ** 2)
            d = np.where(k0 > 1e-4, k0 * (k0 - 1) / np.maximum(k1, 1e-6), -m)
            take = far < best
            out = np.where(take, d, out)
            best = np.minimum(best, far)
        return at, out, k, cut

    def _ball(self, c, r, k=0.03, turn=(0, 0, 0), cut=False):
        """An egg at c with half axes r, turned about x, y, z (degrees)."""
        big = max(r) + max(k * 1.5, 0.012)
        at, (X, Y, Z) = self._box(np.array(c) - big, np.array(c) + big)
        m = np.array((Matrix.Rotation(math.radians(turn[2]), 3, 'Z') @ Matrix.Rotation(math.radians(turn[1]), 3, 'Y') @ Matrix.Rotation(math.radians(turn[0]), 3, 'X')).transposed())
        dx, dy, dz = X - c[0], Y - c[1], Z - c[2]
        q = [m[i, 0] * dx + m[i, 1] * dy + m[i, 2] * dz for i in range(3)]
        k0 = np.sqrt(sum((q[i] / r[i]) ** 2 for i in range(3)))
        k1 = np.sqrt(sum((q[i] / r[i] ** 2) ** 2 for i in range(3)))
        return at, np.where(k0 > 1e-4, k0 * (k0 - 1) / np.maximum(k1, 1e-6), -min(r)), k, cut

    def floor(self, z=0.0):
        self.work()
        zs = self.low[2] + np.arange(self.n[2]) * self.step
        self.d = np.maximum(self.d, (z - zs).astype(np.float32)[None, None, :])
        return self

    def mesh(self, name):
        import openvdb
        # The middle plane is the grid's first layer: the mirror shares it.
        whole = np.concatenate([self.d[:0:-1], self.d], axis=0)
        g = openvdb.FloatGrid(0.2)
        g.copyFromArray(whole.astype(np.float32))
        g.transform = openvdb.createLinearTransform(self.step)
        pts, quads = g.convertToQuads(0.0)
        pts = pts + np.array([self.low[0] - (self.n[0] - 1) * self.step, self.low[1], self.low[2]])
        me = bpy.data.meshes.new(name)
        me.from_pydata(pts.tolist(), [], quads[:, ::-1].tolist())
        me.update()
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        # Only the skin, not a bubble left inside.
        left, parts = set(bm.verts), []
        while left:
            todo, part = [left.pop()], []
            while todo:
                v = todo.pop()
                part.append(v)
                for e in v.link_edges:
                    w = e.other_vert(v)
                    if w in left:
                        left.remove(w)
                        todo.append(w)
            parts.append(part)
        parts.sort(key=len)
        for part in parts[:-1]:
            bmesh.ops.delete(bm, geom=part, context='VERTS')
        bm.to_mesh(me)
        bm.free()
        el.smooth(ob)
        return ob


# --- The body ----------------------------------------------------------------------------------------

# The joints, in the plane of the leg (y, z), and how far out each stands (x).
JOINTS = {
    "withers": (0, 0.250, 0.965), "chest": (0, 0.300, 0.800), "mid": (0, -0.020, 0.885), "loin": (0, -0.240, 0.905),
    "pelvis": (0, -0.380, 0.880), "tail": (0, -0.545, 0.885), "tail2": (0, -0.578, 0.800), "tail3": (0, -0.572, 0.700),
    "neck1": (0, 0.360, 0.865), "neck2": (0, 0.470, 1.010), "neck3": (0, 0.545, 1.160), "poll": (0, 0.600, 1.300),
    "nose": (0, 0.845, 1.170), "jaw": (0, 0.640, 1.262), "chin": (0, 0.815, 1.150),
    "ear": (0.046, 0.592, 1.335), "ear_tip": (0.135, 0.560, 1.420),
    "scapula": (0.062, 0.255, 0.905), "shoulder": (0.090, 0.410, 0.735), "elbow": (0.088, 0.300, 0.630), "carpus": (0.080, 0.322, 0.372),
    "fore_fetlock": (0.076, 0.318, 0.118), "fore_hoof": (0.076, 0.350, 0.040), "fore_toe": (0.076, 0.385, 0.0),
    "hip": (0.080, -0.385, 0.800), "stifle": (0.108, -0.215, 0.610), "hock": (0.086, -0.480, 0.405),
    "hind_fetlock": (0.080, -0.452, 0.118), "hind_hoof": (0.080, -0.420, 0.040), "hind_toe": (0.080, -0.385, 0.0),
}


def foot(s, y0, x0):
    """Pastern, two toes with their hooves, and the dew claws behind."""
    s.tube([(x0, y0, 0.135, 0.0165, 0.018, 0.020), (x0, y0 + 0.004, 0.112, 0.0185, 0.019, 0.022), (x0, y0 + 0.022, 0.070, 0.0150, 0.0140, 0.0140), (x0, y0 + 0.034, 0.046, 0.0165, 0.0150, 0.0150)], 0.012, 14)
    for side in (-1, 1):
        x = x0 + side * 0.0105
        s.tube([(x, y0 + 0.024, 0.052, 0.0095, 0.018, 0.017), (x, y0 + 0.036, 0.026, 0.0104, 0.027, 0.024), (x + side * 0.001, y0 + 0.043, -0.004, 0.0112, 0.036, 0.030)], 0.003, 12)
        s.ball((x0 + side * 0.012, y0 - 0.024, 0.088), (0.0060, 0.0070, 0.0105), 0.006, (-25, 0, 0))


def body():
    s = Solid((0, -0.66, -0.012), (0.205, 0.90, 1.40))
    # The barrel, from the breast to the rump: deep at the heart, drawn up at the flank.
    s.tube([(0, 0.425, 0.790, 0.062, 0.085, 0.075), (0, 0.350, 0.800, 0.094, 0.130, 0.135), (0, 0.240, 0.805, 0.112, 0.155, 0.190), (0, 0.110, 0.808, 0.128, 0.150, 0.188),
            (0, -0.030, 0.815, 0.134, 0.145, 0.172), (0, -0.160, 0.828, 0.124, 0.138, 0.146), (0, -0.270, 0.842, 0.110, 0.130, 0.120), (0, -0.380, 0.850, 0.104, 0.122, 0.112),
            (0, -0.480, 0.840, 0.080, 0.096, 0.090), (0, -0.540, 0.830, 0.050, 0.066, 0.060)][::-1], 0.02, 44)
    # The ridge of the back: withers, spine and the points of the hips.
    s.tube([(0, -0.520, 0.900, 0.030, 0.022, 0.03), (0, -0.400, 0.955, 0.040, 0.020, 0.03), (0, -0.240, 0.958, 0.034, 0.018, 0.03), (0, -0.040, 0.944, 0.028, 0.018, 0.03),
            (0, 0.120, 0.958, 0.026, 0.022, 0.03), (0, 0.235, 0.982, 0.024, 0.026, 0.04), (0, 0.340, 0.950, 0.030, 0.026, 0.04)], 0.06, 30)
    s.ball((0.078, -0.300, 0.925), (0.026, 0.040, 0.022), 0.05, (0, 0, 20))
    # The rump and the thigh.
    s.ball((0.056, -0.405, 0.850), (0.070, 0.135, 0.095), 0.12, (12, 0, 0))
    s.ball((0.076, -0.390, 0.745), (0.054, 0.118, 0.155), 0.12, (20, 0, 0))
    s.ball((0.066, -0.470, 0.735), (0.044, 0.062, 0.150), 0.10, (2, 0, 0))
    s.ball((0.088, -0.280, 0.680), (0.040, 0.060, 0.100), 0.10, (34, 0, 0))
    s.ball((0.106, -0.222, 0.618), (0.022, 0.026, 0.034), 0.05, (20, 0, 0))
    # The gaskin, with the great tendon standing clear behind it, and the hock.
    s.tube([(0.100, -0.262, 0.640, 0.040, 0.070, 0.058), (0.098, -0.335, 0.555, 0.031, 0.054, 0.042), (0.092, -0.410, 0.470, 0.0205, 0.034, 0.024), (0.087, -0.462, 0.418, 0.0185, 0.026, 0.022)][::-1], 0.05, 20)
    s.tube([(0.084, -0.440, 0.620, 0.022, 0.030, 0.030), (0.088, -0.462, 0.545, 0.0125, 0.017, 0.017), (0.088, -0.492, 0.485, 0.0080, 0.010, 0.010), (0.086, -0.519, 0.436, 0.0110, 0.012, 0.012)], 0.05, 18)
    s.tube([(0.090, -0.375, 0.605, 0.020, 0.050, 0.050), (0.090, -0.425, 0.530, 0.0085, 0.040, 0.040), (0.088, -0.470, 0.470, 0.0050, 0.026, 0.026), (0.087, -0.488, 0.436, 0.0060, 0.016, 0.016)], 0.025, 20)
    s.tube([(0.086, -0.520, 0.440, 0.0125, 0.013, 0.013), (0.086, -0.490, 0.402, 0.0185, 0.024, 0.024), (0.084, -0.477, 0.355, 0.0155, 0.018, 0.021), (0.083, -0.468, 0.250, 0.0125, 0.0145, 0.0165),
            (0.081, -0.458, 0.160, 0.0130, 0.0150, 0.0170), (0.080, -0.452, 0.120, 0.0165, 0.0180, 0.0210)], 0.014, 26)
    foot(s, -0.452, 0.080)
    # The shoulder: the blade under its muscles, the point of the shoulder, the triceps behind the arm.
    s.ball((0.070, 0.305, 0.840), (0.034, 0.062, 0.140), 0.12, (24, 8, 0))
    s.ball((0.074, 0.385, 0.755), (0.036, 0.050, 0.066), 0.11, (24, 0, 0))
    s.ball((0.080, 0.275, 0.725), (0.036, 0.070, 0.092), 0.11, (24, 0, 0))
    s.ball((0.034, 0.385, 0.700), (0.040, 0.056, 0.070), 0.11)
    s.tube([(0.084, 0.325, 0.690, 0.036, 0.056, 0.052), (0.088, 0.302, 0.620, 0.030, 0.043, 0.036), (0.085, 0.308, 0.540, 0.0235, 0.034, 0.025), (0.082, 0.318, 0.450, 0.0165, 0.0200, 0.0175),
            (0.080, 0.324, 0.390, 0.0190, 0.0190, 0.0190), (0.080, 0.325, 0.360, 0.0185, 0.0190, 0.0190), (0.079, 0.320, 0.325, 0.0140, 0.0145, 0.0165), (0.078, 0.318, 0.230, 0.0118, 0.0130, 0.0150),
            (0.077, 0.317, 0.160, 0.0122, 0.0140, 0.0160), (0.076, 0.318, 0.120, 0.0160, 0.0175, 0.0200)][::-1], 0.05, 46)
    s.ball((0.086, 0.262, 0.640), (0.016, 0.018, 0.024), 0.02)
    foot(s, 0.318, 0.076)
    # The neck: deep where it leaves the shoulders, slim under the jaw, the windpipe in front.
    s.tube([(0, 0.290, 0.850, 0.072, 0.125, 0.120), (0, 0.385, 0.920, 0.060, 0.100, 0.108), (0, 0.470, 1.015, 0.048, 0.066, 0.082), (0, 0.535, 1.130, 0.041, 0.052, 0.062),
            (0, 0.578, 1.232, 0.037, 0.043, 0.048), (0, 0.604, 1.284, 0.032, 0.028, 0.036)], 0.055, 32)
    s.tube([(0.000, 0.478, 0.925, 0.018, 0.018, 0.018), (0, 0.540, 1.050, 0.016, 0.016, 0.016), (0, 0.592, 1.175, 0.017, 0.017, 0.017)], 0.05, 14)
    s.tube([(0.034, 0.445, 0.870, 0.018, 0.022, 0.022), (0.036, 0.520, 1.000, 0.014, 0.018, 0.018), (0.032, 0.585, 1.150, 0.011, 0.015, 0.015), (0.030, 0.612, 1.240, 0.010, 0.012, 0.012)], 0.05, 18)
    head(s)
    return s.floor(0.0)


# The head lies along a line from the poll to the nose; u runs down it, v stands up from it.
POLL, NOSE = np.array([0.0, 0.600, 1.318]), np.array([0.0, 0.842, 1.176])
ALONG = (NOSE - POLL) / np.linalg.norm(NOSE - POLL)
OVER = np.array([0.0, -ALONG[2], ALONG[1]])
TILT = math.degrees(math.atan2(ALONG[2], ALONG[1]))


SHORT = 0.84       # the muzzle's length to what it is drawn at, from the eyes on


def at_face(x, u, v):
    p = POLL + ALONG * (u if u < 0.1 else 0.1 + (u - 0.1) * SHORT) + OVER * v
    return (x, float(p[1]), float(p[2]))


def on_face(p):
    """How far down the face points lie, and how far over its middle, as at_face takes them."""
    u = (p - POLL) @ ALONG
    return np.where(u < 0.1, u, 0.1 + (u - 0.1) / SHORT), (p - POLL) @ OVER


EYE = at_face(0.0375, 0.090, 0.0085)


def head(s):
    f = at_face
    # The skull and the long face above, the jaw below.
    s.tube([(*f(0, -0.004, -0.004), 0.034, 0.028, 0.034), (*f(0, 0.035, 0.002), 0.0425, 0.036, 0.040), (*f(0, 0.080, 0.002), 0.0410, 0.035, 0.034), (*f(0, 0.125, -0.003), 0.0315, 0.031, 0.027),
            (*f(0, 0.175, -0.007), 0.0280, 0.0285, 0.0270), (*f(0, 0.220, -0.010), 0.0290, 0.0280, 0.0270), (*f(0, 0.250, -0.011), 0.0305, 0.0270, 0.0255), (*f(0, 0.268, -0.013), 0.0265, 0.0230, 0.0220)], 0.022, 40)
    s.tube([(*f(0, 0.050, -0.042), 0.030, 0.022, 0.020), (*f(0, 0.095, -0.042), 0.0245, 0.020, 0.0165), (*f(0, 0.150, -0.035), 0.0190, 0.016, 0.0145), (*f(0, 0.215, -0.030), 0.0185, 0.012, 0.0130), (*f(0, 0.256, -0.029), 0.0190, 0.011, 0.0125)], 0.014, 24)
    s.ball(f(0.0270, 0.066, -0.028), (0.0125, 0.034, 0.029), 0.018, (TILT, 0, 0))            # the cheek
    s.ball(f(0.0335, 0.087, 0.0230), (0.0095, 0.021, 0.0075), 0.014, (TILT, 0, -8))           # the brow
    s.tube([(*f(0.029, 0.096, -0.010), 0.007, 0.007, 0.007), (*f(0.022, 0.150, -0.012), 0.005, 0.005, 0.005)], 0.03, 8)   # the cheekbone
    s.ball(f(0.0, 0.030, 0.026), (0.026, 0.030, 0.014), 0.02, (TILT, 0, 0))                   # the crown the horns stand on
    s.ball(EYE, (0.0150, 0.0185, 0.0160), 0.014, (TILT, 0, 0))
    s.ball((EYE[0] + 0.0085, EYE[1], EYE[2]), (0.0110, 0.0120, 0.0082), 0.003, (TILT - 6, 0, 0), cut=True)
    # Nostrils, the line of the mouth, the pad of the nose.
    s.ball(f(0.0135, 0.268, 0.0020), (0.0110, 0.012, 0.010), 0.008)
    s.ball(f(0.0212, 0.2725, 0.0025), (0.0065, 0.0072, 0.0034), 0.002, (TILT + 38, 0, -28), cut=True)
    s.tube([(*f(0.0295, 0.200, -0.0275), 0.0085, 0.0011, 0.0011), (*f(0.0265, 0.240, -0.0265), 0.0095, 0.0013, 0.0013), (*f(0.0180, 0.272, -0.0245), 0.0115, 0.0013, 0.0013), (*f(0.0, 0.284, -0.0235), 0.0120, 0.0013, 0.0013)], 0.002, 16, cut=True)


def ear(sign):
    """A long leaf, rolled at its root and open to the front, with a thickness."""
    root, tip = Vector((0.033, *at_face(0, 0.000, 0.008)[1:])), Vector((0.150, 0.560, 1.428))
    way = tip - root
    long = way.length
    way.normalize()
    front = (Vector((0.45, 0.85, -0.15)) - way * Vector((0.45, 0.85, -0.15)).dot(way)).normalized()
    side = way.cross(front).normalized()
    n, m = 16, 11
    grid = {}
    for face in (0, 1):
        for i in range(n + 1):
            t = i / n
            wide = 0.0305 * (math.sin(math.pi * min(t * 0.80 + 0.17, 1.0)) ** 0.75) * (1.0 if t < 1 else 0.02) + 0.0015
            roll = 1.9 - 1.05 * min(t * 2.2, 1.0)
            for j in range(m):
                a = (j / (m - 1) * 2 - 1)
                ang = a * roll
                r = wide / max(math.sin(min(roll, math.pi / 2)), 0.5)
                p = root + way * (long * t - 0.004) + side * math.sin(ang) * r + front * (1 - math.cos(ang)) * r * 0.9 - front * 0.012 * math.sin(math.pi * t)
                off = -front * math.cos(ang) + side * math.sin(ang)
                thick = 0.0021 * (1 - abs(a) ** 6) * (1 - t ** 8)
                grid[face, i, j] = p + (off * thick if face else -off * thick)
    verts, faces, idx = [], [], {}
    for key, p in grid.items():
        idx[key] = len(verts)
        verts.append((p.x * sign, p.y, p.z))
    for face in (0, 1):
        for i in range(n):
            for j in range(m - 1):
                q = (idx[face, i, j], idx[face, i, j + 1], idx[face, i + 1, j + 1], idx[face, i + 1, j])
                faces.append(q if (face == 1) != (sign > 0) else q[::-1])
    for i in range(n):
        for j, flip in ((0, False), (m - 1, True)):
            q = (idx[0, i, j], idx[1, i, j], idx[1, i + 1, j], idx[0, i + 1, j])
            faces.append(q if flip != (sign > 0) else q[::-1])
    me = bpy.data.meshes.new("Ear")
    me.from_pydata(verts, [], faces)
    me.update()
    ob = bpy.data.objects.new("Ear", me)
    bpy.context.scene.collection.objects.link(ob)
    el.smooth(ob)
    inner = np.array([1.0 if k[0] == 0 else 0.0 for k in grid])
    along = np.array([k[1] / n for k in grid])
    edge = np.array([abs(k[2] / (m - 1) * 2 - 1) for k in grid])
    return ob, inner, along, edge


def horn_path(sign, n=60, long=0.40):
    """A lyre: up and back, out, and in again at the tips."""
    out = []
    root = np.array(at_face(0.0215, 0.026, 0.030))
    for i in range(n + 1):
        t = i / n
        back = -0.10 * math.sin(t * math.pi * 0.62) * 1.0 + 0.045 * max(t - 0.55, 0) ** 1.2 * 2
        wide = 0.062 * math.sin(t * math.pi * 0.78) ** 1.2 + 0.010 * t
        up = long * (t - 0.10 * t * t)
        p = root + ALONG * (back * 1.15) + np.array([wide, 0, 0]) + np.array([0, -0.10 * t, 0.98 * up])
        out.append(Vector((p[0] * sign, p[1], p[2])))
    return out


def horn(sign):
    path = horn_path(sign)
    n, sides = len(path) - 1, 14
    verts, faces = [], []
    shade = []
    for i, p in enumerate(path):
        t = i / n
        d = (path[min(i + 1, n)] - path[max(i - 1, 0)]).normalized()
        a = d.cross(Vector((0, 1, 0))).normalized()
        b = d.cross(a)
        ring = (t * 17.0) % 1.0
        ridged = 1.0 - el.step(0.55, 0.72, np.array([t]))[0]
        bump = (0.5 + 0.5 * math.cos(ring * math.tau)) ** 0.6
        r = 0.0158 * (1 - t) ** 0.62 + 0.0012
        r *= 1.0 + 0.16 * ridged * (bump - 0.5)
        for k in range(sides):
            c = k / sides * math.tau
            verts.append(p + (a * math.cos(c) * 0.86 + b * math.sin(c)) * r)
            shade.append((1 - 0.55 * ridged * (1 - bump)) * (0.8 + 0.5 * t))
    for i in range(n):
        for k in range(sides):
            j = (k + 1) % sides
            q = (i * sides + k, i * sides + j, (i + 1) * sides + j, (i + 1) * sides + k)
            faces.append(q)
    faces.append(tuple(range(n * sides, (n + 1) * sides)))
    return [tuple(v) for v in verts], faces, shade


def settle(ob, rounds=26):
    """The flesh run together under the hide: the trunk is eased, the head and the feet stay sharp.
    And the whole quarter is brought forward: the barrel of a light runner is short."""
    p, _ = el.points(ob)
    e = np.empty(len(ob.data.edges) * 2, np.int64)
    ob.data.edges.foreach_get("vertices", e)
    a, b = e[::2], e[1::2]
    n = np.bincount(np.concatenate([a, b]), minlength=len(p))[:, None]
    soft = el.step(0.46, 0.66, p[:, 2])
    soft = (0.12 + 0.88 * soft) * el.step(0.10, 0.16, p[:, 2])
    u, v = on_face(p)
    soft = np.where((u > -0.06) & (p[:, 2] > 1.12) & (v > -0.075), 1 - 0.96 * el.step(-0.012, 0.030, u), soft)[:, None]
    for i in range(rounds):
        q = np.stack([np.bincount(a, p[b, k], len(p)) + np.bincount(b, p[a, k], len(p)) for k in range(3)], axis=1) / n
        p = p + (q - p) * soft * 0.9
    el.put(ob, forward(p))


def forward(p):
    p = np.array(p, float)
    p[..., 1] += 0.095 * (1 - el.step(-0.28, 0.20, p[..., 1]))
    return p


def loose(name, verts, faces):
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts, [], faces)
    me.update()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    el.smooth(ob)
    return ob


# --- Its coat ------------------------------------------------------------------------------------------

BACK, FLANK, PALE = (0.225, 0.122, 0.057), (0.345, 0.215, 0.115), (0.700, 0.625, 0.505)
SABLE, HOOF, HORN = (0.040, 0.024, 0.016), (0.050, 0.040, 0.033), (0.085, 0.068, 0.052)


def coat(p, n):
    """The colours of the hide by where they lie, each edge broken as hair breaks it."""
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    ragged = 0.014 * el.fbm(p * 9.0, 4, 3) + 0.006 * el.noise(p * np.array([60.0, 30.0, 60.0]), 9)
    st = el.step
    rgb = el.mix(FLANK, BACK, st(0.80, 0.93, z + ragged * 2))
    rgb = el.mix(rgb, np.array(BACK) * 0.70, 0.55 * st(0.030, 0.004, x) * (z > 0.9) * (y < 0.36))              # the line of the back
    belly = 0.705 + 0.030 * st(0.0, 0.30, y) + 0.045 * st(-0.08, -0.26, y)
    trunk = st(0.36, 0.28, y) * st(-0.30, -0.22, y - 0.4 * (z - 0.70)) * st(-0.20, -0.12, y + 2.2 * (0.098 - x))
    band = np.exp(-((z + ragged - belly - 0.028) / 0.019) ** 2) * trunk * st(0.05, 0.085, x)
    rgb = el.mix(rgb, SABLE, 0.55 * band)
    under = st(belly + 0.020, belly - 0.018, z + 1.6 * ragged) * trunk
    rgb = el.mix(rgb, PALE, under)
    # The legs: warm outside, pale within, dark at the pastern.
    leg = st(0.66, 0.58, z)
    inner = st(0.02, 0.45, -n[:, 0] * np.sign(p[:, 0]))
    rgb = el.mix(rgb, np.array(FLANK) * 0.95, leg)
    rgb = el.mix(rgb, el.mix(FLANK, PALE, np.full(len(p), 0.45)), np.clip(inner * st(0.74, 0.62, z) * 0.85, 0, 1) * (z < 0.80))
    rgb = el.mix(rgb, SABLE, 0.55 * np.exp(-((z - 0.10) / 0.030) ** 2) * st(0.2, -0.4, n[:, 1]))
    rgb = el.mix(rgb, SABLE, 0.30 * np.exp(-((z - 0.375) / 0.030) ** 2) * (y > 0.1) * st(0.0, 0.5, n[:, 1]))
    # The rump: pale behind, edged with a dark stripe.
    tail = np.hypot(x / 0.075, (z - 0.800) / 0.150)
    rear = st(-0.36, -0.42, y + 0.10 * (z - 0.8))
    rgb = el.mix(rgb, SABLE, 0.75 * np.exp(-((tail + ragged * 4 - 1.06) / 0.13) ** 2) * rear * (z > 0.62))
    rgb = el.mix(rgb, PALE, 0.85 * st(1.02, 0.90, tail + ragged * 4) * rear)
    # The throat.
    fore = st(0.25, 0.75, n[:, 1]) * (y > 0.40) * (z > 0.80)
    rgb = el.mix(rgb, PALE, 0.80 * fore * st(1.05, 1.17, z + ragged * 2) * st(1.29, 1.24, z))
    rgb = el.mix(rgb, PALE, 0.45 * fore * st(0.92, 0.84, z + ragged))
    # The face: a dark blaze, a pale line over the eye to the lip, a dark one under it.
    q = p - POLL
    u, v = on_face(p)
    face = st(-0.005, 0.03, u) * (y > 0.57) * (z > 1.10) * st(-0.075, -0.060, v)
    rgb = el.mix(rgb, np.array(BACK) * 1.05, face)
    rgb = el.mix(rgb, np.array(BACK) * 0.55, face * st(0.016, 0.006, x) * st(0.06, 0.10, u) * st(0.235, 0.20, u) * (v > 0))
    line = v - 0.0145 + 0.050 * (u - 0.09)
    rgb = el.mix(rgb, PALE, 0.92 * face * np.exp(-(line / 0.0062) ** 2) * st(0.045, 0.075, u) * st(0.255, 0.225, u) * st(0.008, 0.014, x))
    rgb = el.mix(rgb, SABLE, 0.80 * face * np.exp(-((line + 0.0165) / 0.0058) ** 2) * st(0.095, 0.115, u) * st(0.250, 0.200, u))
    rgb = el.mix(rgb, PALE, face * st(-0.022, -0.034, v + 0.05 * (u - 0.1)) * st(0.03, 0.06, u))
    ring = np.linalg.norm((np.stack([x, y, z], 1) - np.array(EYE)) / np.array([0.016, 0.021, 0.016]), axis=1)
    rgb = el.mix(rgb, PALE, 0.50 * np.exp(-((ring - 1.18) / 0.12) ** 2) * face)              # a pale ring, so the eye is seen from afar
    rgb = el.mix(rgb, SABLE, st(1.06, 0.82, ring) * face)
    wet = st(0.254, 0.266, u) * st(-0.022, -0.016, v) * face
    rgb = el.mix(rgb, np.array(SABLE) * 0.8, wet)
    lip = np.exp(-((v + 0.0255) / 0.0030) ** 2) * st(0.195, 0.215, u) * face
    rgb = el.mix(rgb, SABLE, 0.8 * lip)
    hoof = st(0.044, 0.036, z)
    rgb = el.mix(rgb, HOOF, hoof)
    kind = np.where((hoof > 0.5) | (wet > 0.5) | (ring < 0.80), 1.0, 0.5)
    fur = 0.90 + 0.13 * el.fbm(p * np.array([30.0, 13.0, 22.0]), 12, 3)
    long = 0.35 + 0.35 * st(0.70, 0.62, z) * trunk + 0.4 * fore
    long = np.where(kind > 0.75, 0.0, long * (1 - 0.6 * leg) * (1 - 0.6 * face))
    return rgb * np.where(kind > 0.75, 1.0, fur)[:, None], kind, long


def dress(ob, rgb, kind, long, sky=None):
    """Colour, and the point's place at rest with the length of its hair in the two sets of UVs."""
    p, _ = el.points(ob)
    el.paint(ob, rgb, kind, sky)
    me = ob.data
    li = np.empty(len(me.loops), np.int64)
    me.loops.foreach_get("vertex_index", li)
    long = np.broadcast_to(np.asarray(long, float), (len(p),))
    for name, a, b in (("At", p[:, 1], p[:, 2]), ("More", p[:, 0], long)):
        uv = me.uv_layers.new(name=name)
        uv.data.foreach_set("uv", np.stack([a, 1.0 - b], 1)[li].astype(np.float32).ravel())   # (the exporter turns v over)


def thin(ob, tris, keep):
    """Fewer triangles, spared where `keep` (0 to 1 a point) says."""
    g = ob.vertex_groups.new(name="Spare")
    level = np.round(np.clip(1 - keep, 0, 1) * 8).astype(int)
    for k in range(9):
        i = np.nonzero(level == k)[0]
        if len(i):
            g.add(i.tolist(), k / 8, 'REPLACE')
    d = ob.modifiers.new("Fewer", 'DECIMATE')
    d.ratio = tris / sum(len(f.vertices) - 2 for f in ob.data.polygons)
    d.vertex_group = g.name
    d.vertex_group_factor = 1.0
    d.use_symmetry = False
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
    ob.modifiers.clear()
    ob.vertex_groups.clear()
    old, ob.data = ob.data, me
    bpy.data.meshes.remove(old)
    me.name = ob.name
    el.smooth(ob)


def tail_hair(name):
    """The brush of the tail, from its root to a dark tip."""
    rng = el.rng_of(name)
    L = el.Leaves()
    path = spline([JOINTS["tail"], JOINTS["tail2"], JOINTS["tail3"]], 24)
    for i in range(640):
        t = rng.random() ** 0.8
        q = Vector(path[int(t * 23)])
        a = rng.uniform(0, math.tau)
        out = Vector((math.cos(a), math.sin(a), 0))
        thick = 0.025 * (1 - 0.45 * t)
        dark = el.step(0.30, 0.80, np.array([t]))[0]
        c = Vector(el.mix(FLANK, SABLE, np.array([dark]))[0]) * rng.uniform(0.7, 1.3)
        down = (Vector(path[min(int(t * 23) + 1, 23)]) - Vector(path[max(int(t * 23) - 1, 0)])).normalized()
        L.blade(q + out * thick * 0.8, out + Vector((0, -0.2, 0)), down * 0.96 + out * 0.10, rng.uniform(0.050, 0.105) * (1 + 0.5 * t), 0.0021, rng.uniform(0.0, 0.2),
                lambda u, s, c=c: c * (0.55 + 0.6 * u), lambda u: 0.5, 3, 0.1)
    return L.make(name, 0.03)


# --- Its bones -----------------------------------------------------------------------------------------

BONES = [("Trunk", "mid", "loin", None), ("Hips", "loin", "pelvis", "Trunk"), ("Chest", "mid", "chest", "Trunk"),
         ("Neck1", "neck1", "neck2", "Chest"), ("Neck2", "neck2", "neck3", "Neck1"), ("Neck3", "neck3", "poll", "Neck2"), ("Head", "poll", "nose", "Neck3"),
         ("Jaw", "jaw", "chin", "Head"), ("Tail1", "tail", "tail2", "Hips"), ("Tail2", "tail2", "tail3", "Tail1")]
SIDES = [("Ear", "ear", "ear_tip", "Head"), ("Blade", "scapula", "shoulder", "Chest"), ("Arm", "shoulder", "elbow", "Blade"), ("Fore", "elbow", "carpus", "Arm"),
         ("ForeCannon", "carpus", "fore_fetlock", "Fore"), ("ForeHoof", "fore_fetlock", "fore_toe", "ForeCannon"),
         ("Thigh", "hip", "stifle", "Hips"), ("Gaskin", "stifle", "hock", "Thigh"), ("HindCannon", "hock", "hind_fetlock", "Gaskin"), ("HindHoof", "hind_fetlock", "hind_toe", "HindCannon")]


def skeleton(name):
    arm = bpy.data.armatures.new(name)
    rig = bpy.data.objects.new(name, arm)
    bpy.context.scene.collection.objects.link(rig)
    el.only(rig)
    bpy.ops.object.mode_set(mode='EDIT')
    todo = [(n, a, b, up, 1) for n, a, b, up in BONES]
    for sign, tag in ((-1, "_L"), (1, "_R")):
        todo += [(n + tag, a, b, up if up in ("Head", "Chest", "Hips") else up + tag, sign) for n, a, b, up in SIDES]
    for n, a, b, up, sign in todo:
        e = arm.edit_bones.new(n)
        for end, j in (("head", a), ("tail", b)):
            q = forward(np.array(JOINTS[j]))
            setattr(e, end, (q[0] * sign, q[1], q[2]))
        if up:
            e.parent = arm.edit_bones[up]
    bpy.ops.object.mode_set(mode='OBJECT')
    return rig


def bind(ob, rig, bone=None, along=None):
    """To the bones: by Blender's own heat, or all of it to one bone, or shared down a chain."""
    if bone is None:
        el.only(ob, rig)
        bpy.ops.object.parent_set(type='ARMATURE_AUTO')
        bpy.ops.object.select_all(action='DESELECT')
        el.only(ob)
        bpy.ops.object.vertex_group_limit_total(group_select_mode='ALL', limit=4)
        bpy.ops.object.vertex_group_normalize_all(group_select_mode='ALL', lock_active=False)
        return
    n = len(ob.data.vertices)
    share = np.ones(n) if along is None else along
    names = [bone] if isinstance(bone, str) else bone
    for i, b in enumerate(names):
        g = ob.vertex_groups.new(name=b)
        w = share if len(names) == 1 else (share if i else 1 - share)
        for v in range(n):
            if w[v] > 0.001:
                g.add([v], float(w[v]), 'REPLACE')
    m = ob.modifiers.new("Armature", 'ARMATURE')
    m.object = rig
    ob.parent = rig


def grazers():
    rig = skeleton("Grazer")
    s = body()
    ob = s.mesh("Hide")
    settle(ob)
    p, _ = el.points(ob)
    face = el.step(0.52, 0.60, p[:, 1]) * el.step(1.12, 1.17, p[:, 2])
    feet = el.step(0.16, 0.10, p[:, 2])
    thin(ob, 36000, np.maximum(face, 0.8 * feet) * 0.45 + 0.35)
    p, n = el.points(ob)
    rgb, kind, long = coat(p, n)
    dress(ob, rgb, kind, long, 0.34 + 0.66 * el.open_sky(ob, 0.45, 40))
    bind(ob, rig)
    for sign, tag in ((-1, "L"), (1, "R")):
        e, inner, along, edge = ear(sign)
        e.name = e.data.name = "Ear" + tag
        p, _ = el.points(e)
        rgb = el.mix(el.mix(np.array(FLANK) * 0.95, SABLE, el.step(0.78, 0.98, along)), el.mix((0.46, 0.30, 0.22), PALE, el.step(0.45, 0.95, edge)), inner)
        rgb = rgb * (0.45 + 0.55 * el.step(0.0, 0.35, along))[:, None]
        dress(e, rgb, 0.5, 0.2)
        bind(e, rig, ["Head", "Ear_" + tag], el.step(0.05, 0.25, along))
        # The eye: dark and wet, the pupil lying level.
        bpy.ops.mesh.primitive_uv_sphere_add(segments=20, ring_count=14, radius=0.0128, location=(sign * (EYE[0] + 0.0015), EYE[1], EYE[2]))
        ball = bpy.context.object
        ball.name = ball.data.name = "Eye" + tag
        el.only(ball)
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        el.smooth(ball)
        p, _ = el.points(ball)
        dress(ball, (0.020, 0.010, 0.006), 1.0, 0.0)
        bind(ball, rig, "Head")
        verts, faces, shade = horn(sign)
        h = loose("Horn" + tag, verts, faces)
        dress(h, np.array(HORN) * np.array(shade)[:, None], 1.0, 0.0)
        bind(h, rig, "Head")
    t = tail_hair("Tail")
    p, _ = el.points(t)
    q = forward(p)
    el.put(t, q)
    col = np.empty(len(p) * 4, np.float32)
    t.data.color_attributes["Col"].data.foreach_get("color", col)
    col = col.reshape(-1, 4)
    dress(t, col[:, :3] ** 2, 0.5, 0.0)
    bind(t, rig, ["Tail1", "Tail2"], el.step(0.86, 0.74, p[:, 2]))
    hide = [o for o in bpy.context.scene.collection.all_objects if o.type == 'MESH' and not o.name.startswith("Horn")]
    el.join(hide, "Hide")
    el.join([bpy.data.objects["HornL"], bpy.data.objects["HornR"]], "Horns")
