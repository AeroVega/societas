"""The plants close up: trees, bushes, reeds, grass and flowers built from textured leaf cards.

    py -3.12 game/assets/art/src/foliage.py            # everything, about half a minute
    py -3.12 game/assets/art/src/foliage.py tree_conifer grass   # these families (and the far cards)

Writes game/assets/art/foliage/: `leaves.png` (sprays of leaves), `far.png` (whole trees for the far
band) and a .glb a family, named as the scenery expects (<family>_<variant>_<LOD>). Needs numpy and
Pillow only.

A plant fills exactly the box of the model it stands in for (foliage_bounds.json), because the
placement keeps plants clear of each other, of houses and of rivers by those boxes.

Textures carry no colour, since a plant takes its colour from the biome palette, the season and its
own seed (foliage.gdshader): r light and dark, g how much light passes through, b blossom or seed
head, a the leaf. Vertex colour: r the palette slot / 15, g shade, b sway, a what the face shows
(1 the leaf atlas, 0.5 the far atlas, 0 plain).
"""
import json, math, os, struct, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "foliage")
BOUNDS = json.load(open(os.path.join(HERE, "foliage_bounds.json")))
BARK, LEAF, LEAF2, PALE, BLOOM = 0, 1, 2, 3, 15
CELL, GRID = 512, 4
CELLS = {n: i for i, n in enumerate(["bough", "bough2", "broad", "broad2", "birch", "willow", "palm", "small",
                                     "cypress", "grass", "dry", "reeds", "flowers", "spikes", "large", "fern"])}
UP = np.array([0.0, 1.0, 0.0])


# --- Sprays of leaves -------------------------------------------------------------------------

class Spray:
    """One cell, drawn at three times its size. Coordinates run 0..1, y down."""
    S = CELL * 3

    def __init__(self, seed):
        self.im = Image.new("RGBA", (self.S, self.S), (0, 0, 0, 0))
        self.d = ImageDraw.Draw(self.im)
        self.r = np.random.default_rng(seed)

    def line(self, pts, width, light, thin=0.1, bloom=0.0):
        c = tuple(int(255 * min(max(v, 0), 1)) for v in (light, thin, bloom)) + (255,)
        self.d.line([(x * self.S, y * self.S) for x, y in pts], fill=c, width=max(1, int(width * self.S)), joint="curve")

    def leaf(self, x, y, ang, length, width, light, thin=0.75, bloom=0.0, rib=True, blunt=0.5):
        """A leaf from its stalk at (x, y): two halves, one lighter, and a rib."""
        n = 9
        ca, sa = math.cos(ang), math.sin(ang)
        def edge(side):
            out = []
            for i in range(n + 1):
                t = i / n
                w = width * 0.5 * math.sin(math.pi * t ** blunt) ** 0.85 * side
                out.append(((x + (t * length) * ca - w * sa) * self.S, (y + (t * length) * sa + w * ca) * self.S))
            return out
        mid = [((x + t * length * ca) * self.S, (y + t * length * sa) * self.S) for t in (1.0, 0.0)]
        for side, k in ((1, 1.0), (-1, 0.80)):
            c = tuple(int(255 * min(max(v, 0), 1)) for v in (light * k, thin, bloom)) + (255,)
            self.d.polygon(edge(side) + mid, fill=c)
        if rib:
            c = tuple(int(255 * min(max(v, 0), 1)) for v in (light * 1.18, thin * 0.6, bloom)) + (255,)
            self.d.line([mid[1], mid[0]], fill=c, width=max(1, int(0.0022 * self.S)))

    def done(self):
        im = self.im.resize((CELL, CELL), Image.LANCZOS)
        a = np.asarray(im).astype(np.float32) / 255.0
        # Colour bleeds under the edges, so a leaf keeps its tone where it is filtered away.
        rgb, w = a[..., :3] * a[..., 3:], a[..., 3:]
        fill, fw = rgb.copy(), w.copy()
        for rad in (2, 6, 18, 60):
            b = np.stack([np.asarray(Image.fromarray((np.clip(c, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(rad))) / 255.0
                          for c in (fill[..., 0], fill[..., 1], fill[..., 2], fw[..., 0])], -1)
            miss = 1 - np.clip(fw * 4, 0, 1)
            fill, fw = fill + b[..., :3] * miss, fw + b[..., 3:] * miss
        out = np.concatenate([np.clip(fill / np.maximum(fw, 1e-3), 0, 1), w], -1)
        # Keep a clear rim so neighbouring cells never bleed in.
        m = 5
        out[:m, :, 3] = out[-m:, :, 3] = 0
        out[:, :m, 3] = out[:, -m:, 3] = 0
        return out


def bough(seed, needles, spread):
    """A conifer's bough seen from above: the stem along x from the trunk (0) to the tip (1)."""
    s = Spray(seed); r = s.r
    twigs = []
    for i in range(30):
        t = 0.04 + 0.93 * i / 29
        side = 1 if i % 2 else -1
        ln = spread * (1.0 - t) ** 0.75 * (0.75 + 0.45 * r.random()) + 0.05
        twigs.append((t, side, ln))
    r.shuffle(twigs)
    for t, side, ln in twigs:
        a = side * math.radians(52 - 22 * t + r.normal() * 7)
        base = np.array([t * 0.95 + 0.01, 0.5])
        tip = base + ln * np.array([math.cos(a), math.sin(a)])
        lt = 0.36 + 0.30 * r.random()
        s.line([base, tip], 0.006, 0.25)
        n = int(needles * ln) + 5
        for k in range(n):
            u = k / n
            p = base + (tip - base) * u
            tone = lt * (0.62 + 0.60 * u) + r.normal() * 0.05
            for sd in (1, -1):
                aa = a + sd * math.radians(48 + r.normal() * 10)
                nl = 0.042 * (1.05 - 0.45 * u) * (0.8 + 0.4 * r.random())
                s.line([p, p + nl * np.array([math.cos(aa), math.sin(aa)])], 0.0052, tone, 0.35)
        s.line([tip, tip + 0.02 * np.array([math.cos(a), math.sin(a)])], 0.010, lt * 1.35, 0.5)
    s.line([(0.0, 0.5), (0.93, 0.5)], 0.011, 0.22)
    for k in range(26):
        x = 0.70 + 0.27 * k / 26
        for sd in (1, -1):
            s.line([(x, 0.5), (x + 0.035, 0.5 + sd * 0.032 * (1.1 - (x - 0.70) * 2.6))], 0.0052, 0.60 + 0.2 * r.random(), 0.4)
    return s.done()


def cluster(seed, count, length, width, radius, blunt=0.62, droop=0.0, light=(0.30, 0.86), flowers=0):
    """A round clump of leaves, the deep ones dark and the outer ones in the light."""
    s = Spray(seed); r = s.r
    for i in range(7):
        a = r.random() * math.tau
        s.line([(0.5, 0.52), (0.5 + radius * 0.8 * math.cos(a), 0.5 + radius * 0.8 * math.sin(a))], 0.006, 0.20)
    for i in range(count):
        f = i / count
        # Knots of leaves round the rim keep the outline ragged, with sky between.
        a = r.random() * math.tau
        lobe = 0.84 + 0.10 * math.sin(3 * a + seed) + 0.09 * math.sin(5 * a + 1.7 * seed) + 0.08 * math.sin(9 * a + 2.3 * seed)
        d = radius * lobe * math.sqrt(r.random()) * (1.0 - 0.12 * f)
        x, y = 0.5 + d * math.cos(a), 0.5 + d * math.sin(a)
        out = a + r.normal() * 0.8
        if droop:
            out = out * (1 - droop) + math.pi / 2 * droop + r.normal() * 0.25
        lt = light[0] + (light[1] - light[0]) * (0.75 * f + 0.25 * r.random()) - 0.10 * (y - 0.5)
        k = 0.75 + 0.5 * r.random()
        s.leaf(x - 0.5 * length * k * math.cos(out), y - 0.5 * length * k * math.sin(out), out, length * k, width * k, lt,
               0.35 + 0.55 * f, blunt=blunt)
    for i in range(flowers):
        a, d = r.random() * math.tau, radius * 0.9 * math.sqrt(r.random())
        x, y = 0.5 + d * math.cos(a), 0.5 + d * math.sin(a)
        for k in range(5):
            s.leaf(x, y, k * math.tau / 5 + r.random(), 0.026, 0.022, 0.75 + 0.25 * r.random(), 0.7, 1.0, rib=False)
    return s.done()


def strands(seed, n, leaf, width):
    """A willow's hanging shoots, from the top of the cell down."""
    s = Spray(seed); r = s.r
    for i in range(n):
        f = i / n
        x = 0.07 + 0.86 * r.random()
        ln = 0.55 + 0.40 * r.random()
        bend = r.normal() * 0.05
        lt = 0.32 + 0.48 * f + r.normal() * 0.04
        pts = [(x + bend * (t ** 2), 0.02 + ln * t) for t in np.linspace(0, 1, 12)]
        s.line(pts, 0.004, 0.3)
        for k in range(int(ln * 46)):
            t = k / (ln * 46)
            px, py = x + bend * t * t, 0.02 + ln * t
            sd = 1 if k % 2 else -1
            s.leaf(px, py, math.pi / 2 - sd * math.radians(26 + 12 * r.random()), leaf * (1.1 - 0.4 * t), width, lt * (0.8 + 0.35 * r.random()), 0.8, rib=False)
    return s.done()


def frond(seed):
    """A palm's frond, the stem along x."""
    s = Spray(seed); r = s.r
    for i in range(74):
        t = i / 73
        x = 0.05 + 0.90 * t
        ln = 0.42 * math.sin(math.pi * (0.10 + 0.84 * t)) ** 0.7 + 0.03
        for sd in (1, -1):
            a = sd * math.radians(66 - 38 * t + r.normal() * 4)
            s.leaf(x, 0.5, a, ln * (0.88 + 0.2 * r.random()), 0.017, 0.42 + 0.36 * r.random() + 0.10 * sd, 0.7, blunt=0.55)
    s.line([(0.0, 0.5), (0.97, 0.5)], 0.012, 0.62, 0.2)
    return s.done()


def blades(seed, n, height, width, seedhead=0, light=(0.28, 0.80), lean=0.5, broad=1.0):
    """Blades from the ground (the cell's foot) up."""
    s = Spray(seed); r = s.r
    for i in range(n):
        f = i / n
        x = 0.5 + (r.random() - 0.5) * 0.74 * broad
        h = height * (0.55 + 0.45 * r.random()) * (1.0 - 0.7 * abs(x - 0.5))
        side = (x - 0.5) * lean + r.normal() * 0.10
        lt = light[0] + (light[1] - light[0]) * (0.6 * f + 0.4 * r.random())
        m = 14
        L, R = [], []
        for k in range(m + 1):
            t = k / m
            cx = x + side * t ** 1.9
            cy = 0.995 - h * (t - 0.12 * abs(side) * t * t)
            w = width * 0.5 * (1 - t) ** 0.7 * (0.75 + 0.25 * min(1, t * 5))
            L.append(((cx - w) * s.S, cy * s.S)); R.append(((cx + w) * s.S, cy * s.S))
        for k in range(m):
            t = (k + 0.5) / m
            v = lt * (0.38 + 0.72 * t)
            c = (int(255 * min(v, 1)), int(255 * (0.35 + 0.5 * t)), 0, 255)
            s.d.polygon([L[k], L[k + 1], R[k + 1], R[k]], fill=c)
        if i % max(1, int(n / max(seedhead, 1))) == 0 and seedhead:
            tx, ty = L[-1][0] / s.S, L[-1][1] / s.S
            for k in range(13):
                a = -math.pi / 2 + side * 1.4 + (0.45 if k % 2 else -0.45)
                s.leaf(tx - side * 0.004 * k, ty + 0.010 * k, a, 0.030, 0.012, 0.72 + 0.25 * r.random(), 0.6, 1.0, rib=False)
    return s


def flowers(seed, spikes):
    s = blades(seed, 60, 0.62, 0.012, light=(0.24, 0.62)); r = s.r
    for i in range(9 if spikes else 24):
        x = 0.5 + (r.random() - 0.5) * 0.72
        top = 0.995 - (0.62 + 0.33 * r.random()) * (1 - 0.5 * abs(x - 0.5))
        s.line([(0.5 + (x - 0.5) * 0.6, 0.995), (x, top)], 0.006, 0.42, 0.4)
        if spikes:
            for k in range(46):
                y = top + 0.30 * k / 46
                w = 0.030 * (0.25 + k / 46)
                s.leaf(x + (r.random() - 0.5) * w * 1.7, y, r.random() * math.tau, 0.020, 0.015, 0.55 + 0.45 * r.random(), 0.7, 1.0, rib=False)
        else:
            for k in range(7):
                s.leaf(x, top, k * math.tau / 7, 0.036, 0.024, 0.72 + 0.28 * r.random(), 0.8, 1.0, rib=False)
            s.leaf(x - 0.006, top, 0, 0.012, 0.012, 0.35, 0.3, 0.6, rib=False)
    return s.done()


def fern(seed):
    s = Spray(seed); r = s.r
    for i in range(15):
        a = -math.pi / 2 + (i - 7) * 0.19 + r.normal() * 0.06
        ln = 0.80 * (1 - 0.35 * abs(i - 7) / 7)
        lt = 0.35 + 0.40 * r.random()
        for k in range(34):
            t = k / 34
            aa = a + 0.55 * (i - 7) / 7 * t
            x, y = 0.5 + ln * t * math.cos(aa), 0.985 + ln * t * math.sin(aa)
            for sd in (1, -1):
                s.leaf(x, y, aa + sd * 1.05, 0.105 * (1 - t) + 0.012, 0.018, lt * (0.8 + 0.4 * r.random()), 0.7, rib=False)
    return s.done()


SPRAYS = {
    "bough": lambda: bough(1, 105, 0.44), "bough2": lambda: bough(2, 90, 0.38),
    "broad": lambda: cluster(3, 760, 0.074, 0.044, 0.43), "broad2": lambda: cluster(4, 640, 0.084, 0.050, 0.43),
    "birch": lambda: cluster(5, 520, 0.052, 0.036, 0.43, droop=0.35), "willow": lambda: strands(6, 34, 0.066, 0.011),
    "palm": lambda: frond(7), "small": lambda: cluster(8, 900, 0.052, 0.020, 0.43),
    "cypress": lambda: cluster(9, 780, 0.085, 0.016, 0.42, droop=-0.62), "grass": lambda: blades(10, 130, 0.90, 0.017).done(),
    "dry": lambda: blades(11, 105, 0.88, 0.011, seedhead=26).done(),
    "reeds": lambda: blades(12, 44, 0.98, 0.022, seedhead=7, lean=0.25, broad=0.8).done(),
    "flowers": lambda: flowers(13, False), "spikes": lambda: flowers(14, True),
    "large": lambda: cluster(15, 360, 0.125, 0.056, 0.42), "fern": lambda: fern(16),
}


def atlas():
    out = np.zeros((CELL * GRID, CELL * GRID, 4), np.float32)
    for name, i in CELLS.items():
        y, x = divmod(i, GRID)
        out[y * CELL:(y + 1) * CELL, x * CELL:(x + 1) * CELL] = SPRAYS[name]()
    return out


# --- Meshes -----------------------------------------------------------------------------------

def norm(v):
    v = np.asarray(v, float)
    return v / max(np.linalg.norm(v), 1e-9)


class Mesh:
    def __init__(self, seed):
        self.p, self.n, self.uv, self.c, self.i = [], [], [], [], []
        self.r = np.random.default_rng(seed)

    def vert(self, p, n, uv, slot, shade, sway, kind):
        self.p.append(np.asarray(p, float)); self.n.append(norm(n)); self.uv.append(uv)
        self.c.append((slot / 15.0, min(max(shade, 0), 1), min(max(sway, 0), 1), kind))
        return len(self.p) - 1

    def card(self, corners, uvs, normals, slot, shades, sway, kind=1.0):
        k = [self.vert(corners[j], normals[j], uvs[j], slot, shades[j], sway, kind) for j in range(4)]
        self.i += [k[0], k[1], k[2], k[0], k[2], k[3]]

    def spray(self, cell, at, right, up, normals_from, slot, shade, sway, flip=False, rect=(0, 0, 1, 1)):
        """A card centred on `at`; `right` and `up` are half its width and height."""
        at, right, up = (np.asarray(v, float) for v in (at, right, up))
        y, x = divmod(CELLS[cell], GRID)
        u0, v0, u1, v1 = rect
        if flip:
            u0, u1 = u1, u0
        q = [(at - right - up, u0, v1), (at + right - up, u1, v1), (at + right + up, u1, v0), (at - right + up, u0, v0)]
        face = norm(np.cross(right, up))
        ns, sh = [], []
        for p, _, _ in q:
            n, s = normals_from(p, face)
            ns.append(n); sh.append(shade * s)
        self.card([p for p, _, _ in q], [((x + u) / GRID, (y + v) / GRID) for _, u, v in q], ns, slot, sh, sway)

    def tube(self, pts, radii, sides, slot=BARK, shade=(0.55, 0.9), flare=0.0):
        rings = []
        for j, (p, r) in enumerate(zip(pts, radii)):
            p = np.asarray(p, float)
            d = norm(np.asarray(pts[min(j + 1, len(pts) - 1)], float) - np.asarray(pts[max(j - 1, 0)], float))
            a = norm(np.cross(d, [0.3, 0.1, 1.0])); b = np.cross(d, a)
            ring = []
            for k in range(sides + 1):
                t = k / sides * math.tau
                rr = r * (1.0 + flare * (0.5 + 0.5 * math.cos(3 * t)) * max(0, 1 - j))
                o = a * math.cos(t) + b * math.sin(t)
                f = j / max(len(pts) - 1, 1)
                ring.append(self.vert(p + o * rr, o, (k / sides, f), slot, shade[0] + (shade[1] - shade[0]) * f, 0.0, 0.0))
            rings.append(ring)
        for a, b in zip(rings, rings[1:]):
            for k in range(sides):
                self.i += [a[k], b[k], a[k + 1], a[k + 1], b[k], b[k + 1]]

    def blob(self, c, rad, slot, shade, detail=0):
        """A dark core, so a crown seen through its gaps shows depth and not the sky everywhere."""
        c, rad = np.asarray(c, float), np.asarray(rad, float) * np.ones(3)
        t = (1 + 5 ** 0.5) / 2
        v = [norm(x) for x in [(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t), (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)]]
        f = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8),
             (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]
        k = [self.vert(c + x * rad, x, (0, 0), slot, shade * (0.75 + 0.35 * x[1]), 0.3, 0.0) for x in v]
        for a, b, d in f:
            self.i += [k[a], k[b], k[d]]

    def cone(self, y0, y1, r, slot, shade, sides=7):
        tip = self.vert((0, y1, 0), UP, (0, 0), slot, shade * 1.3, 0.3, 0.0)
        ring = [self.vert((r * math.cos(k / sides * math.tau), y0, r * math.sin(k / sides * math.tau)),
                          (math.cos(k / sides * math.tau), 0.35, math.sin(k / sides * math.tau)), (0, 0), slot, shade, 0.2, 0.0) for k in range(sides)]
        for k in range(sides):
            self.i += [tip, ring[k], ring[(k + 1) % sides]]

    def fit(self, box):
        """Stretches the plant, each side of its root apart, to fill the box."""
        p = np.array(self.p)
        used = p[np.array(self.i)]
        lo, hi = used.reshape(-1, 3).min(0), used.reshape(-1, 3).max(0)
        for ax in range(3):
            a, b = box[ax], box[ax + 3]
            q = p[:, ax]
            p[:, ax] = np.where(q < 0, q * (a / lo[ax] if lo[ax] < -1e-4 else 1.0), q * (b / hi[ax] if hi[ax] > 1e-4 else 1.0))
        self.p = list(p)


def ground(m, h):
    """The trunk's foot below the soil, so a slope never shows it."""
    return -0.4


def conifer(m, H, R, whorls, per, segs=True, trunk=6, bare=0.10):
    r = m.r
    tr = 0.018 * H + 0.05
    m.tube([(0, -0.4, 0), (0, H * 0.35, 0), (0, H * 0.96, 0)], [tr * 1.25, tr * 0.8, tr * 0.12], trunk)
    m.cone(H * (bare + 0.05), H * 0.90, R * (0.30 if segs else 0.22), LEAF, 0.22)
    ang = r.random() * math.tau
    for i in range(whorls):
        f = i / (whorls - 1)
        y = H * (bare + (0.965 - bare) * f ** 0.93)
        reach = R * ((1 - f) ** 0.82 * (0.86 + 0.28 * r.random()) + 0.055)
        n = max(3, round(per * (1 - 0.35 * f)))
        for k in range(n):
            a = ang + k / n * math.tau + r.normal() * 0.14
            d = np.array([math.cos(a), 0, math.sin(a)])
            side = np.array([-d[2], 0, d[0]])
            ln = reach * (0.82 + 0.30 * r.random())
            rise = 0.10 + 0.55 * f - 0.42 * (1 - f)       # the low boughs hang, the top ones reach up
            w = ln * (0.62 if segs else 0.78) + 0.14
            root = np.array([0, y, 0]) + d * tr * 0.5
            tip = root + d * ln + UP * ln * rise * 0.62
            mid = root + d * ln * 0.52 + UP * (ln * rise * 0.42 + ln * 0.07)
            roll = r.normal() * 0.14
            fold = -0.40 * w
            light = 0.60 + 0.34 * f + 0.10 * r.random()
            cell = "bough" if r.random() < 0.6 else "bough2"
            cy, cx = divmod(CELLS[cell], GRID)
            pts = [(root, 0.0), (mid, 0.52), (tip, 1.0)] if segs else [(root, 0.0), (tip, 1.0)]
            for (p0, u0), (p1, u1) in zip(pts, pts[1:]):
                for sd in (1, -1):
                    e0 = p0 + side * sd * w + UP * (fold + sd * roll * w)
                    e1 = p1 + side * sd * w + UP * (fold + sd * roll * w)
                    q = [p0, p1, e1, e0]
                    uv = [((cx + u) / GRID, (cy + v) / GRID) for u, v in ((u0, 0.5), (u1, 0.5), (u1, 0.5 + 0.5 * sd), (u0, 0.5 + 0.5 * sd))]
                    ns = [norm(d * 0.75 * (0.4 + u) + UP * 0.62 + side * sd * z) for u, z in ((u0, 0), (u1, 0), (u1, 0.55), (u0, 0.55))]
                    sh = [light * (0.42 + 0.58 * u) * z for u, z in ((u0, 1), (u1, 1), (u1, 0.9), (u0, 0.8))]
                    m.card(q, uv, ns, LEAF if r.random() < 0.6 else LEAF2, sh, 0.25 + 0.5 * f)
        ang += 2.4


def crown_normal(centre, rad, base=0.45):
    """Normals and shade of a crown as one lit, rounded mass."""
    centre, rad = np.asarray(centre, float), np.asarray(rad, float) * np.ones(3)
    def f(p, face):
        o = (p - centre) / rad
        d = np.linalg.norm(o)
        n = norm(o / rad + 1e-6)
        s = base + (1 - base) * min(1, d) ** 1.6
        s *= 0.70 + 0.30 * min(1, max(0, 0.5 + 0.6 * o[1]))
        return n, s
    return f


def lobes_of(m, centre, rad, n, size):
    r = m.r
    out = []
    for i in range(n):
        f = (i + 0.5) / n
        y = 1 - 1.55 * f
        a = i * 2.39996 + r.normal() * 0.25
        q = math.sqrt(max(0.0, 1 - y * y))
        d = np.array([q * math.cos(a), y, q * math.sin(a)]) * (0.56 + 0.12 * r.random())
        s = size * (0.80 + 0.40 * r.random())
        out.append((centre + d * rad, rad * s))
    return out


def leafy(m, lobes, centre, rad, cells, per, scale, slot2=0.4, core=0.55, sway=0.5):
    r = m.r
    whole = crown_normal(centre, rad * 1.05)
    for c, lr in lobes:
        if core:
            m.blob(c, lr * core, LEAF, 0.24)
        own = crown_normal(c, lr, 0.62)
        def both(p, face):
            n1, s1 = whole(p, face); n2, s2 = own(p, face)
            return norm(0.45 * n1 + 0.60 * n2 + 0.10 * UP), s1 * s2
        for k in range(per):
            y = 1 - 1.7 * (k + 0.5) / per
            a = k * 2.39996 + r.random() * 0.9
            q = math.sqrt(max(0.0, 1 - y * y))
            o = np.array([q * math.cos(a), y, q * math.sin(a)])
            p = c + o * lr * (0.74 + 0.22 * r.random())
            if any(np.linalg.norm((p - c2) / l2) < 0.66 for c2, l2 in lobes if c2 is not c):
                continue
            n = norm(o + r.normal(size=3) * 0.42)
            right = norm(np.cross(n, norm(r.normal(size=3))))
            up = np.cross(n, right)
            s = float(np.mean(lr)) * scale * (0.82 + 0.36 * r.random())
            m.spray(cells[k % len(cells)], p, right * s, up * s, both, LEAF2 if r.random() < slot2 else LEAF, 1.0, sway, flip=r.random() < 0.5)


def limbs(m, H, top, lobes, tr, sides=5, forks=1.0):
    trunk_top = np.array([0.0, top, 0.0]) + np.append(m.r.normal(size=1) * 0.02 * H, [0, 0])
    m.tube([(0, -0.4, 0), (0, top * 0.35, 0), trunk_top], [tr * 1.5, tr, tr * 0.72], sides + 1)
    for c, lr in lobes:
        c = np.asarray(c)
        mid = trunk_top * 0.55 + c * 0.45 - UP * 0.05 * H
        m.tube([trunk_top - UP * top * 0.12, mid, c], [tr * 0.55 * forks, tr * 0.36 * forks, tr * 0.12], sides - 1, shade=(0.6, 0.45))


def broadleaf(m, H, R, lod, cells=("broad", "broad2"), low=0.24, nl=9, size=0.46, per=24, scale=0.60, tr=0.026, bark=BARK):
    centre = np.array([0, H * (1 + low) / 2, 0]); rad = np.array([R, H * (1 - low) / 2, R])
    if lod:
        nl, per, scale, size = max(5, nl // 2), 11, 0.92, size * 1.16
    lobes = lobes_of(m, centre, rad, nl, size)
    limbs(m, H, H * (low + 0.16), lobes[1:] if lod == 0 else lobes[1:3], tr * H, 5 if lod == 0 else 4)
    if bark != BARK:
        m.c = [(bark / 15.0,) + c[1:] for c in m.c]
    leafy(m, lobes, centre, rad, cells, per, scale)


def willow(m, H, R, lod):
    r = m.r
    centre = np.array([0, H * 0.70, 0]); rad = np.array([R * 0.84, H * 0.28, R * 0.84])
    lobes = lobes_of(m, centre, rad, 6 if lod == 0 else 4, 0.50)
    limbs(m, H, H * 0.36, lobes[1:4], 0.030 * H, 5 - lod)
    leafy(m, lobes, centre, rad, ("small",), 17 if lod == 0 else 8, 0.70 if lod == 0 else 0.95)
    whole = crown_normal((0, H * 0.45, 0), (R, H * 0.55, R), 0.62)
    n = 46 if lod == 0 else 18
    for k in range(n):
        a = k * 2.39996
        d = R * (0.50 + 0.50 * math.sqrt((k + 0.5) / n))
        top = H * (0.99 - 0.30 * (d / R) ** 2.2) + r.normal() * 0.02 * H
        ln = min(top - 0.05 * H, H * (0.36 + 0.22 * r.random()))
        o = np.array([math.cos(a), 0, math.sin(a)])
        t = norm(np.array([-o[2], 0, o[0]]) + o * r.normal() * 0.5)
        w = R * (0.20 if lod == 0 else 0.33)
        m.spray("willow", o * d + UP * (top - ln / 2), t * w, UP * ln / 2 + o * 0.05 * ln, whole, LEAF2 if r.random() < 0.55 else LEAF, 0.95, 0.9, flip=r.random() < 0.5)


def scrub(m, H, R, lod, cells=("small",), nl=6, stems=5):
    r = m.r
    centre = np.array([0, H * 0.58, 0]); rad = np.array([R, H * 0.42, R])
    lobes = lobes_of(m, centre, rad, nl if lod == 0 else 4, 0.50 if lod == 0 else 0.58)
    for c, lr in lobes[: stems if lod == 0 else 2]:
        a = r.random() * math.tau
        foot = np.array([math.cos(a), 0, math.sin(a)]) * 0.06 * R
        m.tube([foot - UP * 0.2, foot * 2 + UP * H * 0.25, c], [0.035 * H, 0.026 * H, 0.010 * H], 4)
    leafy(m, lobes, centre, rad, cells, 18 if lod == 0 else 8, 0.64 if lod == 0 else 0.95, core=0.48)


def palm(m, H, R, lod, young=False):
    r = m.r
    lean = np.array([0.12 * H, 0, 0.03 * H]) if not young else np.zeros(3)
    top = UP * H * (0.80 if not young else 0.10) + lean
    if not young:
        pts = [lean * (t ** 1.8) + UP * (-0.3 + (top[1] + 0.3) * t) for t in np.linspace(0, 1, 6 if lod == 0 else 4)]
        m.tube(pts, [0.017 * H * (1.5 if j == 0 else 1.0 - 0.06 * j) for j in range(len(pts))], 6 - lod)
    n = 17 if lod == 0 else 10
    cy, cx = divmod(CELLS["palm"], GRID)
    for k in range(n):
        a = k * 2.39996 + r.normal() * 0.1
        d = np.array([math.cos(a), 0, math.sin(a)]); side = np.array([-d[2], 0, d[0]])
        lift = 1.05 - 1.10 * (k / n) + r.normal() * 0.08
        ln = R * (0.98 + 0.12 * r.random())
        w = ln * 0.27
        segs = 4 if lod == 0 else 2
        pts = [top + d * ln * t * (1 - 0.10 * t) + UP * ln * (lift * t - 0.74 * t * t) for t in np.linspace(0, 1, segs + 1)]
        for j in range(segs):
            for sd in (1, -1):
                u0, u1 = j / segs, (j + 1) / segs
                fold = -UP * w * 0.38
                q = [pts[j], pts[j + 1], pts[j + 1] + side * sd * w + fold, pts[j] + side * sd * w + fold]
                uv = [((cx + u) / GRID, (cy + v) / GRID) for u, v in ((u0, 0.5), (u1, 0.5), (u1, 0.5 + 0.5 * sd), (u0, 0.5 + 0.5 * sd))]
                nn = [norm(UP * 0.8 + d * 0.5 * u + side * sd * z) for u, z in ((u0, 0), (u1, 0), (u1, .5), (u0, .5))]
                m.card(q, uv, nn, LEAF if k % 3 else LEAF2, [0.55 + 0.4 * u0, 0.55 + 0.4 * u1, 0.55 + 0.4 * u1, 0.5 + 0.4 * u0], 0.35 + 0.6 * u1)


def cypress(m, H, R, lod):
    r = m.r
    m.tube([(0, -0.4, 0), (0, H * 0.5, 0)], [0.022 * H, 0.012 * H], 5)
    m.blob((0, H * 0.50, 0), (R * 0.66, H * 0.45, R * 0.66), LEAF, 0.30)
    n = 64 if lod == 0 else 20
    whole = crown_normal((0, H * 0.45, 0), (R, H * 0.55, R), 0.6)
    for k in range(n):
        f = (k + 0.5) / n
        y = H * (0.06 + 0.88 * f)
        w = R * (math.sin(math.pi * min(1, 0.16 + 0.84 * f) ** 0.8) ** 0.7) * 0.72 + 0.02 * R
        a = k * 2.39996
        d = np.array([math.cos(a), 0, math.sin(a)])
        t = norm(np.array([-d[2], 0, d[0]]) + d * r.normal() * 0.3)
        s = R * (0.72 if lod == 0 else 1.0)
        m.spray("cypress", d * w + UP * y, t * s, (UP + d * 0.10) * s * 1.7, whole, LEAF if r.random() < 0.7 else LEAF2, 1.0, 0.3 + 0.4 * f, flip=r.random() < 0.5)


def baobab(m, H, R, lod):
    r = m.r
    sides = 9 if lod == 0 else 6
    m.tube([(0, -0.4, 0), (0, H * 0.12, 0), (0, H * 0.42, 0), (0, H * 0.60, 0)], [0.17 * H, 0.135 * H, 0.115 * H, 0.05 * H], sides)
    n = 9 if lod == 0 else 5
    lobes = []
    for k in range(n):
        a = k * 2.39996
        d = np.array([math.cos(a), 0, math.sin(a)])
        q = 0.50 + 0.34 * r.random()
        c = d * R * q + UP * H * (0.76 + 0.12 * r.random())
        m.tube([UP * H * 0.46 + d * 0.06 * H, d * R * q * 0.5 + UP * H * 0.62, c], [0.052 * H, 0.030 * H, 0.010 * H], 5 - lod)
        lobes.append((c, np.array([R * 0.33, H * 0.10, R * 0.33]) * (1 if lod == 0 else 1.25)))
    leafy(m, lobes, np.array([0, H * 0.72, 0]), np.array([R, H * 0.30, R]), ("small", "broad"), 11 if lod == 0 else 7, 0.72 if lod == 0 else 0.95, core=0.45)


def kapok(m, H, R, lod):
    m.tube([(0, -0.4, 0), (0, H * 0.10, 0), (0, H * 0.62, 0)], [0.062 * H, 0.030 * H, 0.020 * H], 8 - 2 * lod, shade=(0.6, 0.95), flare=0.9)
    centre = np.array([0, H * 0.80, 0]); rad = np.array([R, H * 0.20, R])
    lobes = lobes_of(m, centre, rad, 11 if lod == 0 else 5, 0.42 if lod == 0 else 0.52)
    for c, lr in lobes[1: 8 if lod == 0 else 3]:
        m.tube([UP * H * 0.55, UP * H * 0.66 + c * [0.5, 0, 0.5], c], [0.014 * H, 0.009 * H, 0.004 * H], 4)
    leafy(m, lobes, centre, rad, ("large", "broad2"), 14 if lod == 0 else 9, 0.66 if lod == 0 else 0.95)


def tuft(m, H, R, lod, cell, n, slot=LEAF, lean=0.22, shade=1.0):
    r = m.r
    n = n if lod == 0 else max(2, n // 2)
    for k in range(n):
        a = k / n * math.pi + r.normal() * 0.2
        t = np.array([math.cos(a), 0, math.sin(a)]); o = np.array([-t[2], 0, t[0]])
        off = o * r.normal() * 0.22 * R + t * r.normal() * 0.14 * R
        w, h = R * (0.72 + 0.25 * r.random()), H * (0.80 + 0.25 * r.random())
        y, x = divmod(CELLS[cell], GRID)
        top = off + UP * h + o * lean * h * (1 if k % 2 else -1)
        q = [off - t * w - UP * 0.05, off + t * w - UP * 0.05, top + t * w, top - t * w]
        uv = [((x + u) / GRID, (y + v) / GRID) for u, v in ((0, 1), (1, 1), (1, 0), (0, 0))]
        nn = [norm(UP + o * 0.15)] * 2 + [norm(UP * 0.85 + o * 0.35)] * 2
        k4 = [m.vert(q[j], nn[j], uv[j], slot, shade * (0.55 if j < 2 else 1.0), 0.0 if j < 2 else 0.9, 1.0) for j in range(4)]
        m.i += [k4[0], k4[1], k4[2], k4[0], k4[2], k4[3]]


def bush(m, H, R, lod, cells, slot2=0.4, per=13):
    centre = np.array([0, H * 0.45, 0]); rad = np.array([R, H * 0.55, R])
    lobes = lobes_of(m, centre, rad, 5 if lod == 0 else 2, 0.56 if lod == 0 else 0.85)
    leafy(m, lobes, centre, rad, cells, per if lod == 0 else 7, 0.70 if lod == 0 else 0.90, slot2=slot2, core=0.5 if lod == 0 else 0.45, sway=0.3)


def osier(m, H, R, lod):
    r = m.r
    n = 13 if lod == 0 else 6
    for k in range(n):
        a = k * 2.39996
        d = R * 0.62 * math.sqrt((k + 0.5) / n)
        at = np.array([math.cos(a), 0, math.sin(a)]) * d
        t = norm(np.array([-at[2], 0, at[0]]) + r.normal(size=3) * [0.5, 0, 0.5] + 1e-3)
        s = R * (0.42 if lod == 0 else 0.60)
        h = H * (0.40 + 0.12 * r.random())
        cell = ("fern", "small", "reeds")[k % 3]
        m.spray(cell, at + UP * (h - 0.05), t * s, UP * h + norm(at + 1e-6) * 0.12 * H, crown_normal((0, H * 0.2, 0), (R, H, R), 0.55),
                LEAF2 if k % 2 else LEAF, 1.0, 0.6, flip=r.random() < 0.5)


def cards(m, box, tile):
    """The far band: a single camera-facing normal-mapped impostor quad.

    VERTEX holds (-half..+half, y0..y1, 0) so AABBs and GroveView._card() read the true tree bounds.
    NORMAL encodes corner signs (sx, sy) and exact vertical aspect t = hy / (hy + half) in a valid unit
    vector so the vertex shader reconstructs the exact crown centre and projected height at any pitch.
    """
    x0, y0, z0, x1, y1, z1 = box
    ty, tx = divmod(tile, FAR_ACROSS)
    half = max(-x0, x1, -z0, z1)
    hy = max(0.5 * (y1 - y0), 1e-4)
    nz = min(max(hy / (hy + max(half, 1e-4)), 0.05), 0.95)
    nr = math.sqrt(max(1.0 - nz * nz, 1e-6)) * 0.70710678
    q = [(-half, y0, 0.0), (half, y0, 0.0), (half, y1, 0.0), (-half, y1, 0.0)]
    uv = [((tx + u) / FAR_ACROSS, (ty + v) / FAR_DOWN) for u, v in ((0, 1), (1, 1), (1, 0), (0, 0))]
    nn = [(-nr, -nr, nz), (nr, -nr, nz), (nr, nr, nz), (-nr, nr, nz)]
    m.card(q, uv, nn, LEAF, [1, 1, 1, 1], 0.4, 0.5)


def spruces(m, H, R, lod):
    for x, z, k in ((0, 0, 1.0), (0.50, 0.42, 0.72), (-0.55, 0.30, 0.80), (0.12, -0.62, 0.64)):
        t = Mesh(int(m.r.integers(1 << 30)))
        conifer(t, H * k, R * 0.50 * k ** 0.5, 18 if lod == 0 else 8, 5 if lod == 0 else 4, False, 5 - lod)
        base = len(m.p)
        m.p += [p + np.array([x * R, 0, z * R]) for p in t.p]; m.n += t.n; m.uv += t.uv; m.c += t.c
        m.i += [i + base for i in t.i]


def build(key, lod):
    fam, var = key.split("/")
    b = BOUNDS[key]
    H, R = b[4], (b[3] - b[0] + b[5] - b[2]) / 4
    m = Mesh(sum(ord(c) * (i + 3) for i, c in enumerate(key)) + (0 if fam in ("grass", "reeds", "flowers") else 7 * lod))
    old, young = var == "old", var == "young"
    if fam == "tree_conifer":
        w = (14 if young else (30 if old else 24)) if lod == 0 else (9 if young else 17)
        conifer(m, H, R, w, 6 if lod == 0 else 5, lod == 0, 6 - 2 * lod, bare=0.05 if young else 0.07)
    elif fam == "tree_copse": spruces(m, H, R, lod)
    elif fam == "tree_broadleaf": broadleaf(m, H, R, lod, nl=7 if young else (13 if old else 11), low=0.12 if young else 0.15)
    elif fam == "tree_birch": broadleaf(m, H, R, lod, ("birch",), low=0.18, nl=10, size=0.42, per=20, scale=0.70, tr=0.012, bark=PALE)
    elif fam == "tree_willow": willow(m, H, R, lod)
    elif fam == "tree_scrub": scrub(m, H, R, lod, ("small", "broad") if old else ("small",), nl=8 if old else 6)
    elif fam == "tree_palm": palm(m, H, R, lod, young)
    elif fam == "tree_cypress": cypress(m, H, R, lod)
    elif fam == "tree_kapok": kapok(m, H, R, lod)
    elif fam == "tree_baobab": baobab(m, H, R, lod)
    elif fam == "grass": tuft(m, H, R, lod, "dry" if var == "dry" else "grass", 6 if var == "meadow" else 5, LEAF2)
    elif fam == "flowers": tuft(m, H, R, lod, "spikes" if var == "lupin" else "flowers", 4, LEAF2, 0.12)
    elif fam == "reeds" and var == "osier": osier(m, H, R, lod)
    elif fam == "reeds": tuft(m, H, R, lod, "reeds", 5, LEAF2, 0.08)
    elif fam == "shrub": bush(m, H, R, lod, {"heather": ("fern", "small"), "bare": ("small",), "flowering": ("broad", "small")}[var])
    m.fit(b)
    return m


# --- Far cards --------------------------------------------------------------------------------

FAR_ACROSS, FAR_DOWN, FAR_W, FAR_H = 8, 4, 128, 256
HIGH_W, HIGH_H, HIGH_PITCH_DEG = 128, 128, 46.0
PICTURED = ("tree_conifer", "tree_copse", "tree_cypress")   # a spire reads best as its picture from the second band on
TREES = [k for k in sorted(BOUNDS) if k.startswith("tree_")]


def _dilate_rgba(rgb, a, fallback):
    """Bleed valid RGB values into transparent edge pixels so bilinear filtering & mipmaps stay clean."""
    fill = rgb * a
    fw = a.copy()
    for rad in (1, 3, 9):
        b = np.stack([
            np.asarray(Image.fromarray((np.clip(c, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(rad))) / 255.0
            for c in (fill[..., 0], fill[..., 1], fill[..., 2], fw[..., 0])
        ], -1)
        miss = 1.0 - np.clip(fw * 4.0, 0.0, 1.0)
        fill = fill + b[..., :3] * miss
        fw = fw + b[..., 3:] * miss
    out = np.where(fw > 1e-3, fill / np.maximum(fw, 1e-3), fallback)
    return np.clip(out, 0.0, 1.0)


def picture(m, box, leaves, pitch_deg=0.0, out_w=FAR_W, out_h=FAR_H):
    """Render a tree into an impostor albedo/AO tile + view-space normal tile at `pitch_deg` elevation.

    Camera basis around tree centre (0, yc, 0):
      cam_right = (1, 0, 0)
      cam_up    = (0, cos(pitch), -sin(pitch))
      cam_dir   = (0, sin(pitch),  cos(pitch))  (from tree toward viewer)
    Vertical half-span matches `hy * cos(pitch) + half * sin(pitch)` so the shader's tilted billboard
    aligns pixel-for-pixel at any elevation with zero clipping for every species.
    """
    half = max(-box[0], box[3], -box[2], box[5])
    yc = 0.5 * (box[1] + box[4])
    hy = max(0.5 * (box[4] - box[1]), 1e-4)
    pr = math.radians(pitch_deg)
    cp, sp = math.cos(pr), math.sin(pr)
    cam_right = np.array([1.0, 0.0, 0.0])
    cam_up = np.array([0.0, cp, -sp])
    cam_dir = np.array([0.0, sp, cp])
    v_span = hy * cp + half * sp
    W, H = out_w * 2, out_h * 2
    rgb = np.zeros((H, W, 3), np.float32)
    nrm = np.zeros((H, W, 3), np.float32)
    a = np.zeros((H, W), np.float32)
    depth = np.full((H, W), -1e9, np.float32)
    p = np.array(m.p, dtype=np.float32)
    n = np.array(m.n, dtype=np.float32)
    p_rel = p - np.array([0.0, yc, 0.0], dtype=np.float32)
    u_c = p_rel @ cam_right
    v_c = p_rel @ cam_up
    z_c = p_rel @ cam_dir
    xy = np.stack([(u_c / half * 0.5 + 0.5) * W, (0.5 - v_c / v_span * 0.5) * H], -1)
    # Transform mesh 3D crown normals into the impostor's orthonormal camera basis.
    n_cam = np.stack([n @ cam_right, n @ cam_up, n @ cam_dir], -1)
    size = leaves.shape[0]
    for t in range(0, len(m.i), 3):
        k = m.i[t:t + 3]
        q = xy[k]
        lo = np.maximum(np.floor(q.min(0)).astype(int), 0)
        hi = np.minimum(np.ceil(q.max(0)).astype(int) + 1, (W, H))
        if (hi <= lo).any():
            continue
        X, Y = np.meshgrid(np.arange(lo[0], hi[0]) + 0.5, np.arange(lo[1], hi[1]) + 0.5)
        d = (q[1, 1] - q[2, 1]) * (q[0, 0] - q[2, 0]) + (q[2, 0] - q[1, 0]) * (q[0, 1] - q[2, 1])
        if abs(d) < 1e-9:
            continue
        w0 = ((q[1, 1] - q[2, 1]) * (X - q[2, 0]) + (q[2, 0] - q[1, 0]) * (Y - q[2, 1])) / d
        w1 = ((q[2, 1] - q[0, 1]) * (X - q[2, 0]) + (q[0, 0] - q[2, 0]) * (Y - q[2, 1])) / d
        w = np.stack([w0, w1, 1.0 - w0 - w1], -1)
        z = w @ z_c[k]
        ok = (w >= -1e-6).all(-1) & (z > depth[lo[1]:hi[1], lo[0]:hi[0]])
        if not ok.any():
            continue
        c = np.array([m.c[j] for j in k], dtype=np.float32)
        shade = w @ c[:, 1]
        thin = np.zeros_like(shade)
        if c[0, 3] > 0.75:
            uv = w @ np.array([m.uv[j] for j in k], dtype=np.float32)
            ix = np.clip((uv * size).astype(int), 0, size - 1)
            s = leaves[ix[..., 1], ix[..., 0]]
            ok &= s[..., 3] > 0.50
            if not ok.any():
                continue
            shade = shade * (0.35 + 1.05 * s[..., 0])
            thin = s[..., 1]
        # Direction-neutral crown ambient occlusion + subtle sky-up exposure (no baked side sun).
        nn_w = w @ n[k]
        nn_len = np.maximum(np.linalg.norm(nn_w, axis=-1, keepdims=True), 1e-6)
        nn_w = nn_w / nn_len
        shade = shade * (0.72 + 0.28 * np.clip(nn_w[..., 1] * 0.5 + 0.5, 0.0, 1.0))
        # View-space normal for dynamic sun/sky/snow shading in the shader.
        # Soften straight-down crown normals on foliage so lower broadleaf halves keep rich shaded green
        # instead of blacking out against the ground (matches double-sided leaf scatter on LOD0).
        nv = w @ n_cam[k]
        nv_len = np.maximum(np.linalg.norm(nv, axis=-1, keepdims=True), 1e-6)
        nv = nv / nv_len
        bark = 1.0 if c[0, 0] * 15 < 0.5 or abs(c[0, 0] * 15 - PALE) < 0.5 else 0.0
        if bark < 0.5:
            nv[..., 1] = np.where(nv[..., 1] < 0.0, nv[..., 1] * 0.30, nv[..., 1]) + 0.14
        nv[..., 2] = np.maximum(nv[..., 2], 0.18)
        nv = nv / np.maximum(np.linalg.norm(nv, axis=-1, keepdims=True), 1e-6)
        sl = (slice(lo[1], hi[1]), slice(lo[0], hi[0]))
        rgb[sl][ok] = np.stack([shade, thin, np.full_like(shade, bark)], -1)[ok]
        nrm[sl][ok] = nv[ok]
        depth[sl][ok] = z[ok]
        a[sl][ok] = 1.0
    # Add subtle leaf-clump micro-normal relief from the 2x supersampled leaf brightness (zero runtime cost)
    # so mid-range broadleaf crowns keep tufted foliage texture instead of reading as smooth domes.
    lum = rgb[..., 0]
    gx = np.zeros_like(lum)
    gy = np.zeros_like(lum)
    gx[:, 1:-1] = (lum[:, 2:] - lum[:, :-2]) * 0.5
    gy[1:-1, :] = (lum[:-2, :] - lum[2:, :]) * 0.5   # +y is up in image coords
    valid_x = np.zeros_like(a)
    valid_y = np.zeros_like(a)
    valid_x[:, 1:-1] = a[:, 2:] * a[:, :-2] * a[:, 1:-1]
    valid_y[1:-1, :] = a[:-2, :] * a[2:, :] * a[1:-1, :]
    foliage_mask = (1.0 - rgb[..., 2]) * a
    bump = 1.35 * foliage_mask
    nrm[..., 0] -= gx * valid_x * bump
    nrm[..., 1] -= gy * valid_y * bump
    nrm[..., 2] = np.maximum(nrm[..., 2], 0.14)
    nrm = nrm / np.maximum(np.linalg.norm(nrm, axis=-1, keepdims=True), 1e-6)
    small = lambda v: v.reshape(out_h, 2, out_w, 2, -1).mean((1, 3))
    aa = small(a[..., None])
    col = small(rgb * a[..., None]) / np.maximum(aa, 1e-3)
    mean_col = (rgb * a[..., None]).sum((0, 1)) / max(float(a.sum()), 1.0)
    col = _dilate_rgba(np.where(aa > 0.02, col, 0.0), (aa > 0.02).astype(np.float32), mean_col)
    n_avg = small(nrm * a[..., None])
    n_len = np.linalg.norm(n_avg, axis=-1, keepdims=True)
    n_unit = np.where(n_len > 1e-3, n_avg / np.maximum(n_len, 1e-3), np.array([0.0, 0.35, 0.9367], np.float32))
    n_enc = _dilate_rgba(np.clip(n_unit * 0.5 + 0.5, 0.0, 1.0), (aa > 0.02).astype(np.float32), np.array([0.5, 0.675, 0.968], np.float32))
    # Re-normalize after blur dilation so every texel holds a valid unit normal.
    nv_d = n_enc * 2.0 - 1.0
    nv_d = nv_d / np.maximum(np.linalg.norm(nv_d, axis=-1, keepdims=True), 1e-4)
    n_out = np.concatenate([np.clip(nv_d * 0.5 + 0.5, 0.0, 1.0), np.ones_like(aa)], -1)
    pad = 2 if out_w <= 128 else 3
    aa[:pad] = 0; aa[-pad:] = 0; aa[:, :pad] = 0; aa[:, -pad:] = 0
    return np.concatenate([np.clip(col, 0.0, 1.0), aa], -1), n_out


# --- Files ------------------------------------------------------------------------------------

def glb(path, meshes):
    blob, views, accs, gm, nodes = b"", [], [], [], []
    def add(arr, target, comp, kind, normalized=False, minmax=False):
        nonlocal blob
        blob += b"\0" * (-len(blob) % 4)
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": arr.nbytes, "target": target})
        blob += arr.tobytes()
        acc = {"bufferView": len(views) - 1, "componentType": comp, "count": len(arr), "type": kind}
        if normalized: acc["normalized"] = True
        if minmax: acc["min"], acc["max"] = arr.min(0).tolist(), arr.max(0).tolist()
        accs.append(acc)
        return len(accs) - 1
    for name, m in meshes:
        at = {"POSITION": add(np.array(m.p, np.float32), 34962, 5126, "VEC3", minmax=True),
              "NORMAL": add(np.array(m.n, np.float32), 34962, 5126, "VEC3"),
              "TEXCOORD_0": add(np.array(m.uv, np.float32), 34962, 5126, "VEC2"),
              "COLOR_0": add((np.array(m.c) * 65535 + 0.5).astype(np.uint16), 34962, 5123, "VEC4", True)}
        # glTF fronts wind the other way from the way the parts above are written; both sides are drawn.
        gm.append({"name": name, "primitives": [{"attributes": at, "indices": add(np.array(m.i, np.uint32), 34963, 5125, "SCALAR")}]})
        nodes.append({"name": name, "mesh": len(gm) - 1})
    js = {"asset": {"version": "2.0", "generator": "societas foliage.py"}, "scene": 0, "scenes": [{"nodes": list(range(len(nodes)))}],
          "nodes": nodes, "meshes": gm, "accessors": accs, "bufferViews": views, "buffers": [{"byteLength": len(blob)}]}
    j = json.dumps(js, separators=(",", ":")).encode()
    j += b" " * (-len(j) % 4); blob += b"\0" * (-len(blob) % 4)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 28 + len(j) + len(blob)))
        f.write(struct.pack("<II", len(j), 0x4E4F534A) + j + struct.pack("<II", len(blob), 0x004E4942) + blob)


def save(arr, name):
    Image.fromarray((np.clip(arr, 0, 1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(OUT, name), optimize=True)


def main():
    os.makedirs(OUT, exist_ok=True)
    only = set(sys.argv[1:])
    leaves = atlas()
    save(leaves, "leaves.png")
    far = np.zeros((FAR_DOWN * FAR_H, FAR_ACROSS * FAR_W, 4), np.float32)
    far_n = np.zeros((FAR_DOWN * FAR_H, FAR_ACROSS * FAR_W, 4), np.float32)
    far_high = np.zeros((FAR_DOWN * HIGH_H, FAR_ACROSS * HIGH_W, 4), np.float32)
    far_high_n = np.zeros((FAR_DOWN * HIGH_H, FAR_ACROSS * HIGH_W, 4), np.float32)
    families = {}
    for key in sorted(BOUNDS):
        fam, var = key.split("/")
        near = build(key, 0)
        if fam in PICTURED:
            mid = Mesh(0); cards(mid, BOUNDS[key], TREES.index(key))
        else:
            mid = build(key, 1)
        items = [("LOD0", near), ("LOD1", mid)]
        if key in TREES:
            tile = TREES.index(key)
            y, x = divmod(tile, FAR_ACROSS)
            f_col, f_nrm = picture(near, BOUNDS[key], leaves, 0.0, FAR_W, FAR_H)
            far[y * FAR_H:(y + 1) * FAR_H, x * FAR_W:(x + 1) * FAR_W] = f_col
            far_n[y * FAR_H:(y + 1) * FAR_H, x * FAR_W:(x + 1) * FAR_W] = f_nrm
            h_col, h_nrm = picture(near, BOUNDS[key], leaves, HIGH_PITCH_DEG, HIGH_W, HIGH_H)
            far_high[y * HIGH_H:(y + 1) * HIGH_H, x * HIGH_W:(x + 1) * HIGH_W] = h_col
            far_high_n[y * HIGH_H:(y + 1) * HIGH_H, x * HIGH_W:(x + 1) * HIGH_W] = h_nrm
            c = Mesh(0); cards(c, BOUNDS[key], tile); items.append(("CARD", c))
        print("%-24s %s" % (key, "  ".join("%s %d" % (n, len(m.i) // 3) for n, m in items)))
        families.setdefault(fam, []).extend(("%s_%s_%s" % (fam, var, n), m) for n, m in items)
    save(far, "far.png")
    save(far_n, "far_normal.png")
    save(far_high, "far_high.png")
    save(far_high_n, "far_high_normal.png")
    for fam, meshes in families.items():
        if not only or fam in only:
            glb(os.path.join(OUT, fam + ".glb"), meshes)


if __name__ == "__main__":
    main()
