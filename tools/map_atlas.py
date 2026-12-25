"""Draws the hand-inked map atlases the high views use (settlement symbols and land glyphs).

    py -3.12 tools/map_atlas.py            writes game/assets/art/map/settlement_symbols.png
                                           and game/assets/art/map/land_glyphs.png

Both atlases keep four coverage channels instead of a colour, so the shaders can
paint them in any people's colour and in the light of the day:

    R  ink      dark brown linework
    G  paper    the body of a symbol (cream, or the hunger colour for a settlement)
    B  accent   roofs, flags, banners: a people's colour
    A  shape    everything drawn, including a pale halo that keeps the ink readable on any ground

The channels are premultiplied (R + G + B + halo = A), so mipmaps and filtering stay correct.
The halo is A - (R + G + B). Every shape is drawn at 4x size and averaged down,
with a small seeded wobble on outlines, so the marks look drawn by hand but come out the same every run.
"""
import math
import os
import random
import sys

import numpy as np
from PIL import Image, ImageDraw

OUT = os.path.join(os.path.dirname(__file__), "..", "game", "assets", "art", "map")
SS = 4            # supersampling
HALO, PAPER, ACCENT, INK = 1, 2, 3, 4


class Cell:
    """One atlas cell: draws into a label image (0 none, then halo, paper, accent, ink) at SS x resolution."""

    def __init__(self, size, seed):
        self.n = size * SS
        self.img = Image.new("L", (self.n, self.n), 0)
        self.d = ImageDraw.Draw(self.img)
        self.rng = random.Random(seed)
        self.size = size

    def u(self, v):
        """Unit coordinates (-1..1 across the cell) to pixels."""
        return (v + 1.0) * 0.5 * self.n

    def _wob(self, k=3):
        return [(self.rng.uniform(0, math.tau), self.rng.uniform(0.6, 1.0) / (i + 1)) for i in range(k)]

    def blob_pts(self, cx, cy, rx, ry, wob=0.025, steps=72):
        ph = self._wob()
        pts = []
        for i in range(steps):
            a = math.tau * i / steps
            w = 1.0 + wob * sum(amp * math.sin((j + 2) * a + p) for j, (p, amp) in enumerate(ph))
            pts.append((self.u(cx + math.cos(a) * rx * w), self.u(cy + math.sin(a) * ry * w)))
        return pts

    def blob(self, cx, cy, rx, ry, paper=PAPER, edge=INK, line=0.07, wob=0.025):
        pts = self.blob_pts(cx, cy, rx, ry, wob)
        self.d.polygon(pts, fill=paper)
        if edge:
            self.stroke_px(pts + [pts[0]], line, edge)

    def stroke(self, pts, width, value=INK):
        """A round-ended line along points in unit coordinates."""
        self.stroke_px([(self.u(x), self.u(y)) for x, y in pts], width, value)

    def stroke_px(self, pts, width, value=INK):
        w = max(1, int(width * 0.5 * self.n))
        r = w / 2.0
        for a, b in zip(pts, pts[1:]):
            self.d.line([a, b], fill=value, width=w)
        for x, y in pts:
            self.d.ellipse((x - r, y - r, x + r, y + r), fill=value)

    def poly(self, pts, paper=PAPER, edge=INK, line=0.07, jitter=0.012):
        p = [(self.u(x + self.rng.uniform(-jitter, jitter)), self.u(y + self.rng.uniform(-jitter, jitter))) for x, y in pts]
        self.d.polygon(p, fill=paper)
        if edge:
            self.stroke_px(p + [p[0]], line, edge)

    def house(self, cx, cy, w, roof=ACCENT, line=0.05, tall=1.0):
        """A little house: paper walls under an accent roof."""
        h = w * 0.62 * tall
        self.poly([(cx - w / 2, cy), (cx + w / 2, cy), (cx + w / 2, cy - h), (cx - w / 2, cy - h)], PAPER, INK, line)
        rh = w * 0.62
        self.poly([(cx - w * 0.64, cy - h + w * 0.04), (cx + w * 0.64, cy - h + w * 0.04), (cx, cy - h - rh)], roof, INK, line)

    def tower(self, cx, cy, w, line=0.045):
        self.poly([(cx - w / 2, cy + w * 0.5), (cx + w / 2, cy + w * 0.5), (cx + w / 2, cy - w * 0.5), (cx - w / 2, cy - w * 0.5)],
                  PAPER, INK, line, 0.006)
        self.poly([(cx - w * 0.62, cy - w * 0.46), (cx + w * 0.62, cy - w * 0.46), (cx, cy - w * 1.15)], ACCENT, INK, line * 0.9, 0.006)

    def finish(self, halo=0.075):
        """Add the halo (a grown copy of what is drawn) and return premultiplied float channels at 1x."""
        a = np.array(self.img)
        solid = Image.fromarray(((a > 0) * 255).astype(np.uint8))
        from PIL import ImageFilter
        grown = solid
        for step in halo_steps(2 * int(halo * 0.5 * self.n) // 2 * 2 + 1):
            grown = grown.filter(ImageFilter.MaxFilter(step))
        g = np.array(grown) > 0
        a = np.where((a == 0) & g, HALO, a)
        n, s = self.size, SS
        out = np.zeros((n, n, 4), np.float32)
        for k, ch in enumerate((INK, PAPER, ACCENT)):
            out[:, :, k] = (a == ch).reshape(n, s, n, s).mean(axis=(1, 3))
        out[:, :, 3] = (a > 0).reshape(n, s, n, s).mean(axis=(1, 3))
        return out


def halo_steps(width):
    """The small square filters that together grow a shape as one of this (odd) width does, far sooner."""
    reach = width // 2
    return [5] * (reach // 2) + [3] * (reach % 2)


def atlas(cells, cols, size, name):
    rows = (len(cells) + cols - 1) // cols
    out = np.zeros((rows * size, cols * size, 4), np.float32)
    for i, c in enumerate(cells):
        r, k = divmod(i, cols)
        out[r * size:(r + 1) * size, k * size:(k + 1) * size] = c
    img = Image.fromarray((np.clip(out, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA")
    os.makedirs(OUT, exist_ok=True)
    path = os.path.join(OUT, name)
    img.save(path, optimize=True)
    print("wrote", os.path.normpath(path), img.size)


# --- settlement symbols --------------------------------------------------------------------------

def ring(c, r, line, value=INK, wob=0.02):
    pts = c.blob_pts(0, 0, r, r, wob, 96)
    c.stroke_px(pts + [pts[0]], line, value)


def wall_disc(c, r, line=0.085):
    """The round wall of a town: a paper band between two ink rings."""
    pts = c.blob_pts(0, 0, r, r, 0.018, 96)
    c.d.polygon(pts, fill=PAPER)
    c.stroke_px(pts + [pts[0]], line, INK)


def settlement_cells(size=256):
    cells = []

    # 0 Farmsteads: a single house.
    c = Cell(size, 10)
    c.house(0, 0.30, 0.78, line=0.075)
    cells.append(c.finish(0.09))

    # 1 Hamlet: two houses.
    c = Cell(size, 11)
    c.house(-0.30, 0.42, 0.58, line=0.062)
    c.house(0.32, 0.34, 0.62, line=0.062)
    cells.append(c.finish(0.085))

    # 2 Village: a cluster of four houses, the near two larger.
    c = Cell(size, 12)
    c.house(-0.36, 0.05, 0.46, line=0.048)
    c.house(0.36, 0.02, 0.46, line=0.048)
    c.house(-0.16, 0.50, 0.55, line=0.05)
    c.house(0.30, 0.58, 0.55, line=0.05)
    cells.append(c.finish(0.075))

    # 3 Town: a walled round with four bastions, two big houses inside, a gate at the foot.
    c = Cell(size, 13)
    wall_disc(c, 0.74, 0.105)
    for k in range(4):
        a = math.tau * (k + 0.5) / 4.0
        c.poly([(math.cos(a) * 0.76 + dx * 0.15, math.sin(a) * 0.76 + dy * 0.15) for dx, dy in ((-1, -1), (1, -1), (1, 1), (-1, 1))],
               PAPER, INK, 0.05, 0.006)
    c.house(-0.27, 0.12, 0.50, line=0.05)
    c.house(0.27, 0.06, 0.46, line=0.05)
    c.house(0.0, 0.55, 0.36, line=0.045)
    c.poly([(-0.12, 0.86), (0.12, 0.86), (0.12, 0.66), (-0.12, 0.66)], INK, None)
    cells.append(c.finish(0.065))

    # 4 City: a thick wall with six towers, a keep with a roof of its own, houses around it.
    c = Cell(size, 14)
    wall_disc(c, 0.76, 0.12)
    for k in range(6):
        a = math.tau * (k + 0.5) / 6.0
        c.tower(math.cos(a) * 0.78, math.sin(a) * 0.78, 0.22)
    for ang, rad in ((0.7, 0.44), (2.4, 0.46), (3.9, 0.46), (5.3, 0.44)):
        c.house(math.cos(ang) * rad, math.sin(ang) * rad + 0.14, 0.27, line=0.034)
    c.house(0.0, 0.16, 0.40, line=0.045, tall=1.6)
    cells.append(c.finish(0.06))

    # 5 Great city: a double wall, eight towers, a keep crowned in the people's colour.
    c = Cell(size, 15)
    wall_disc(c, 0.80, 0.12)
    ring(c, 0.56, 0.07)
    for k in range(8):
        a = math.tau * (k + 0.5) / 8.0
        c.tower(math.cos(a) * 0.82, math.sin(a) * 0.82, 0.21)
    for k in range(5):
        a = math.tau * (k + 0.2) / 5.0
        c.house(math.cos(a) * 0.40, math.sin(a) * 0.40 + 0.12, 0.20, line=0.03)
    c.poly([(-0.20, 0.26), (0.20, 0.26), (0.20, -0.06), (-0.20, -0.06)], PAPER, INK, 0.05, 0.006)
    c.poly([(-0.25, -0.04), (-0.25, -0.34), (-0.12, -0.18), (0.0, -0.40), (0.12, -0.18), (0.25, -0.34), (0.25, -0.04)],
           ACCENT, INK, 0.05, 0.006)
    cells.append(c.finish(0.055))

    # 6 Herders' camp: two tents, the near one striped in the people's colour.
    c = Cell(size, 16)
    c.poly([(0.06, 0.34), (0.62, 0.34), (0.42, -0.30), (0.30, -0.30)], PAPER, INK, 0.055)
    c.poly([(-0.72, 0.52), (0.10, 0.52), (-0.31, -0.50)], ACCENT, INK, 0.07, 0.006)
    c.poly([(-0.31, -0.50), (-0.13, 0.52), (-0.49, 0.52)], PAPER, INK, 0.0, 0.0)
    c.poly([(-0.46, 0.52), (-0.31, 0.04), (-0.16, 0.52)], INK, None, 0.0, 0.006)
    c.stroke([(-0.31, -0.50), (-0.31, -0.66)], 0.06)
    cells.append(c.finish(0.075))

    # 7 Foragers' band: a hearth, three logs under a flame.
    c = Cell(size, 17)
    c.stroke([(-0.55, 0.52), (0.50, 0.32)], 0.17, INK)
    c.stroke([(-0.50, 0.32), (0.55, 0.52)], 0.17, INK)
    flame = [(0.0, -0.74), (0.22, -0.38), (0.40, 0.02), (0.26, 0.34), (0.0, 0.40), (-0.26, 0.34), (-0.40, 0.02), (-0.20, -0.38)]
    c.poly(flame, ACCENT, INK, 0.075, 0.01)
    inner = [(0.0, -0.22), (0.14, 0.04), (0.08, 0.26), (-0.08, 0.26), (-0.14, 0.04)]
    c.poly(inner, PAPER, None, 0.0, 0.005)
    cells.append(c.finish(0.08))

    return cells


# --- land glyphs ---------------------------------------------------------------------------------
# Cells (see map_glyphs.gd): 0 conifer, 1 broadleaf, 2 palm, 3 peak, 4 snowy peak, 5 hills, 6 dunes,
# 7 marsh reeds, 8 shrub, 9 acacia, 10 waves, 11 tundra and grass tufts. The twelve are drawn GLYPH_VARIANTS
# times over, one block under the other, no two alike: map_glyph.gdshader picks one by the place, so a
# range or a wood is not one stamp repeated.
# Drawn as an engraver would on an old map, to sit with the settlement symbols: one thin ink line, a pale
# wash on the lit side (left), hatching on the shaded side, and no line along the foot, where the land goes on.
# Channels: ink = the lines, paper = the lit wash, accent = the shaded wash; the shader gives each glyph
# its own three colours.

GLYPH_VARIANTS = 3
LINE = 0.052


def arc_pts(cx, cy, rx, ry, a0, a1, n=24):
    return [(cx + math.cos(a0 + (a1 - a0) * i / n) * rx, cy + math.sin(a0 + (a1 - a0) * i / n) * ry) for i in range(n + 1)]


def rough_line(c, a, b, amount, depth=3):
    """The way from a to b as a hand draws a slope: broken in halves, each set a little aside."""
    if depth == 0:
        return [a, b]
    m = ((a[0] + b[0]) / 2 + c.rng.uniform(-amount, amount), (a[1] + b[1]) / 2 + c.rng.uniform(-amount, amount) * 0.7)
    return rough_line(c, a, m, amount * 0.5, depth - 1)[:-1] + rough_line(c, m, b, amount * 0.5, depth - 1)


def along(pts, t):
    """The point a share t along a line of points, by the points' own spacing."""
    k = t * (len(pts) - 1)
    i = min(int(k), len(pts) - 2)
    f = k - i
    return (pts[i][0] * (1 - f) + pts[i + 1][0] * f, pts[i][1] * (1 - f) + pts[i + 1][1] * f)


def mountain(c, x, top, foot, left, right, snow=False, hatches=5):
    """One summit: a lit face, a shaded face hatched down the slope, and the ridge that parts them."""
    peak = (x, top)
    lit = rough_line(c, peak, (x - left, foot), 0.055)
    dark = rough_line(c, peak, (x + right, foot), 0.055)
    spur = rough_line(c, peak, (x + right * c.rng.uniform(0.05, 0.22), foot * 0.92 + top * 0.08), 0.07)
    c.d.polygon([(c.u(px), c.u(py)) for px, py in lit + spur[::-1]], fill=PAPER)
    c.d.polygon([(c.u(px), c.u(py)) for px, py in dark + spur[::-1]], fill=ACCENT)
    if snow:
        line = 0.36 + c.rng.uniform(-0.04, 0.05)
        edge = [along(lit, line)]
        for k in range(1, 5):
            s = k / 5.0
            a, b = along(lit, line), along(dark, line)
            edge.append((a[0] * (1 - s) + b[0] * s, a[1] * (1 - s) + b[1] * s + (0.10 if k % 2 else -0.07)))
        edge.append(along(dark, line))
        cap = [along(lit, line * i / 6) for i in range(7)] + edge[1:-1] + [along(dark, line * i / 6) for i in range(6, -1, -1)]
        c.d.polygon([(c.u(px), c.u(py)) for px, py in cap], fill=PAPER)
    first = 0.46 if snow else 0.20
    for k in range(hatches):
        s = first + (0.94 - first) * (k + 0.3 * c.rng.random()) / hatches
        a = along(dark, s)
        b = along(spur, min(s + 0.20, 1.0))
        reach = c.rng.uniform(0.40, 0.62)
        c.stroke([a, (a[0] * (1 - reach) + b[0] * reach, a[1] * (1 - reach) + b[1] * reach + 0.03)], LINE * 0.66)
    c.stroke(spur[: max(2, int(len(spur) * 0.72))], LINE * 0.72)
    c.stroke(lit, LINE)
    c.stroke(dark, LINE * 1.25)


def fir(c, x, foot, tall, wide):
    """A slim fir: ragged boughs either side of its trunk, the right side in shade."""
    top = foot - tall
    tiers = 4
    lit, dark = [(x, top)], [(x, top)]
    for k in range(1, tiers + 1):
        y = top + (tall * 0.88) * k / tiers
        w = wide * (0.30 + 0.70 * k / tiers) * c.rng.uniform(0.90, 1.08)
        lit += [(x - w, y), (x - w * 0.46, y - tall * 0.03)]
        dark += [(x + w, y), (x + w * 0.46, y - tall * 0.03)]
    lit, dark = lit[:-1], dark[:-1]
    c.stroke([(x, foot - tall * 0.14), (x, foot)], LINE * 1.2)
    c.d.polygon([(c.u(px), c.u(py)) for px, py in lit + [(x, lit[-1][1])]], fill=PAPER)
    c.d.polygon([(c.u(px), c.u(py)) for px, py in dark + [(x, dark[-1][1])]], fill=ACCENT)
    c.stroke(lit, LINE * 0.8)
    c.stroke(dark, LINE)
    c.stroke([lit[-1], (x, lit[-1][1] + 0.025), dark[-1]], LINE * 0.8)


def crown(c, x, y, r, foot):
    """A round-headed tree: a scalloped crown on a short trunk, a few leaf strokes on its shaded side."""
    c.stroke([(x, y + r * 0.6), (x + c.rng.uniform(-0.02, 0.02), foot)], LINE * 1.3)
    lobes = c.rng.choice((6, 7, 8))
    turn = c.rng.uniform(0, math.tau)
    pts = []
    for i in range(72):
        a = math.tau * i / 72
        w = 1.0 + 0.085 * abs(math.sin(lobes * 0.5 * a + turn)) - 0.04
        pts.append((x + math.cos(a) * r * w, y + math.sin(a) * r * 0.90 * w))
    c.d.polygon([(c.u(px), c.u(py)) for px, py in pts], fill=ACCENT)
    c.blob(x - r * 0.20, y - r * 0.16, r * 0.70, r * 0.66, PAPER, None, 0.0, 0.05)
    c.stroke(pts + [pts[0]], LINE)
    for k in range(3):
        a = 0.05 + 0.50 * k + c.rng.uniform(-0.08, 0.08)
        c.stroke(arc_pts(x, y, r * 0.66, r * 0.60, a, a + 0.34, 6), LINE * 0.7)


def glyph_cells(size=128):
    cells = []
    for variant in range(GLYPH_VARIANTS):
        cells += glyph_block(size, variant)
    return cells


def glyph_block(size, v):
    cells = []
    seed = 100 * v

    # 0 Conifers: a few slim firs of unlike heights.
    c = Cell(size, 30 + seed)
    for x, foot, tall, wide in (((-0.42, 0.70, 1.10, 0.27), (0.40, 0.72, 1.24, 0.29), (0.0, 0.90, 1.52, 0.33)),
                                ((0.34, 0.68, 1.44, 0.31), (-0.26, 0.88, 1.24, 0.31)),
                                ((-0.44, 0.74, 1.36, 0.29), (0.06, 0.66, 1.02, 0.25), (0.44, 0.90, 1.34, 0.31)))[v]:
        fir(c, x, foot, tall, wide)
    cells.append(c.finish(0.0))

    # 1 Broadleaves: two or three round crowns, the near one in front.
    c = Cell(size, 31 + seed)
    for x, y, r, foot in (((-0.42, 0.02, 0.36, 0.72), (0.44, -0.04, 0.38, 0.70), (0.0, 0.18, 0.44, 0.90)),
                          ((0.30, -0.12, 0.48, 0.74), (-0.34, 0.20, 0.42, 0.90)),
                          ((0.02, -0.26, 0.40, 0.60), (-0.46, 0.14, 0.36, 0.82), (0.42, 0.18, 0.42, 0.90)))[v]:
        crown(c, x, y, r, foot)
    cells.append(c.finish(0.0))

    # 2 Palms: a leaning trunk and a fan of fronds, or a pair.
    c = Cell(size, 32 + seed)
    for x, foot, tall, lean, sc in (((-0.05, 0.92, 1.0, 0.20, 1.0),), ((0.05, 0.92, 1.05, -0.22, 0.95),),
                                    ((-0.34, 0.80, 0.85, -0.10, 0.70), (0.26, 0.92, 1.15, 0.12, 0.80)))[v]:
        hx, hy = x + lean, foot - tall
        c.stroke([(x, foot), (x + lean * 0.35, foot - tall * 0.5), (hx, hy)], LINE * 1.7)
        for ang in (-2.75, -2.15, -1.5, -0.9, -0.35, 0.25):
            tip = (hx + math.cos(ang) * 0.70 * sc, hy + math.sin(ang) * 0.42 * sc + 0.24 * sc)
            mid = (hx + math.cos(ang) * 0.42 * sc, hy + math.sin(ang) * 0.42 * sc - 0.06)
            wide = 0.085 * sc
            c.poly([(hx, hy), (mid[0] - wide * math.sin(ang), mid[1] + wide * math.cos(ang)), tip,
                    (mid[0] + wide * math.sin(ang), mid[1] - wide * math.cos(ang))], PAPER if ang < -1.5 else ACCENT, INK, LINE * 0.8, 0.006)
    cells.append(c.finish(0.0))

    # 3 Peaks, and 4 the same ranges under snow: a main summit with its shoulders.
    for cell, snow in ((33, False), (34, True)):
        c = Cell(size, cell + seed)
        for m in (((0.50, 0.02, 0.70, 0.44, 0.42), (-0.14, -0.52, 0.78, 0.78, 0.70)),
                  ((-0.52, -0.08, 0.68, 0.40, 0.46), (0.18, -0.46, 0.80, 0.70, 0.74)),
                  ((-0.42, -0.20, 0.66, 0.50, 0.44), (0.58, 0.08, 0.68, 0.38, 0.36), (0.08, -0.56, 0.78, 0.60, 0.62)))[v]:
            mountain(c, *m, snow=snow, hatches=5 if m[1] < -0.3 else 3)
        cells.append(c.finish(0.05))

    # 5 Hills: rounded swells, hatched on the far side.
    c = Cell(size, 35 + seed)
    for cx, foot, rx, ry in (((0.40, 0.66, 0.52, 0.56), (-0.24, 0.74, 0.66, 0.80)), ((-0.40, 0.64, 0.52, 0.52), (0.26, 0.74, 0.66, 0.76)),
                             ((0.0, 0.70, 0.84, 0.72),))[v]:
        whole = arc_pts(cx, foot, rx, ry, math.pi, math.tau)
        c.poly(whole, PAPER, None, 0.0, 0.0)
        c.poly(arc_pts(cx, foot, rx, ry, math.pi * 1.62, math.tau) + [(cx + rx * 0.30, foot)], ACCENT, None, 0.0, 0.0)
        for k in range(4):
            a = math.pi * (1.64 + 0.085 * k)
            x, y = cx + math.cos(a) * rx, foot + math.sin(a) * ry
            c.stroke([(x, y), (x - 0.02, y + ry * (0.34 - 0.03 * k))], LINE * 0.66)
        c.stroke(whole, LINE)
    cells.append(c.finish(0.0))

    # 6 Dunes: crescents of sand with a dark lee edge.
    c = Cell(size, 36 + seed)
    for cx, cy, rx, ry in (((-0.2, -0.45, 0.72, 0.34), (0.25, 0.05, 0.78, 0.36), (-0.15, 0.55, 0.72, 0.32)),
                           ((0.2, -0.32, 0.74, 0.36), (-0.2, 0.30, 0.76, 0.36)), ((-0.05, -0.38, 0.62, 0.30), (0.1, 0.24, 0.84, 0.40)))[v]:
        top = arc_pts(cx, cy, rx, ry, math.pi, math.tau)
        c.poly(top + arc_pts(cx, cy + 0.03, rx, ry * 0.55, math.tau, math.pi), PAPER, None, 0.0, 0.004)
        c.poly(arc_pts(cx, cy, rx, ry, math.pi * 1.55, math.tau) + arc_pts(cx, cy + 0.03, rx, ry * 0.55, math.tau, math.pi * 1.55), ACCENT, None, 0.0, 0.004)
        c.stroke(top, LINE * 0.9)
    cells.append(c.finish(0.0))

    # 7 Marsh: reeds and a few ripples.
    c = Cell(size, 37 + seed)
    for x, h, lean in ((-0.55, 0.7, -0.12), (-0.28, 1.0, 0.08), (0.0, 1.25, -0.05), (0.3, 0.95, 0.1), (0.58, 0.65, 0.14)):
        x, h = x + c.rng.uniform(-0.05, 0.05), h * c.rng.uniform(0.82, 1.08)
        c.poly([(x - 0.06, 0.62), (x + lean, 0.62 - h), (x + 0.06, 0.62)], PAPER if lean < 0 else ACCENT, INK, LINE * 0.8, 0.004)
    for y, x0, x1 in ((0.78, -0.9, -0.3), (0.8, 0.25, 0.9), (0.92, -0.4, 0.3)):
        c.stroke([(x0, y), ((x0 + x1) / 2, y - 0.06), (x1, y)], LINE * 0.8)
    cells.append(c.finish(0.0))

    # 8 Shrub: low rounded bushes, hatched on the far side.
    c = Cell(size, 38 + seed)
    for cx, cy, r in (((-0.40, 0.34, 0.34), (0.40, 0.36, 0.32), (0.0, 0.50, 0.38)), ((0.30, 0.34, 0.38), (-0.30, 0.50, 0.36)),
                      ((0.0, 0.30, 0.34), (-0.46, 0.50, 0.30), (0.44, 0.52, 0.34)))[v]:
        c.blob(cx, cy, r, r * 0.78, ACCENT, None, 0.0, 0.05)
        c.blob(cx - r * 0.22, cy - r * 0.18, r * 0.66, r * 0.50, PAPER, None, 0.0, 0.05)
        c.stroke(arc_pts(cx, cy, r, r * 0.78, math.pi * 0.86, math.tau * 1.07), LINE)
        c.stroke(arc_pts(cx, cy, r * 0.62, r * 0.48, 0.0, 0.7, 6), LINE * 0.7)
    cells.append(c.finish(0.0))

    # 9 Acacia: a flat-topped crown on a thin trunk (the savanna's tree).
    c = Cell(size, 39 + seed)
    for x, foot, top, rx in (((0.0, 0.90, -0.30, 0.82),), ((-0.40, 0.76, -0.02, 0.50), (0.32, 0.92, -0.36, 0.62)), ((0.08, 0.90, -0.20, 0.72),))[v]:
        fork = foot + (top - foot) * 0.58
        c.stroke([(x, foot), (x + 0.03, fork), (x - rx * 0.26, top)], LINE * 1.5)
        c.stroke([(x + 0.03, fork), (x + rx * 0.34, top)], LINE * 1.2)
        c.blob(x, top, rx, rx * 0.30, ACCENT, INK, LINE, 0.04)
        c.blob(x - rx * 0.12, top - rx * 0.07, rx * 0.66, rx * 0.16, PAPER, None, 0.0, 0.03)
    cells.append(c.finish(0.0))

    # 10 Waves: a few swells, each a slow S of a crest.
    c = Cell(size, 40 + seed)
    for y, x0, w in (((-0.48, -0.9, 1.5), (0.02, -0.5, 1.4), (0.52, -0.85, 0.9)), ((-0.25, -0.7, 1.4), (0.30, -0.3, 1.1)),
                     ((-0.40, -0.2, 1.0), (0.05, -0.85, 1.5), (0.50, -0.2, 0.9)))[v]:
        pts = []
        for i in range(31):
            t = i / 30.0
            pts.append((x0 + w * t, y - math.sin(t * math.pi * 1.5) * 0.16 * (1.0 - abs(2.0 * t - 1.0) * 0.35)))
        c.stroke(pts, LINE * 0.95)
    cells.append(c.finish(0.0))

    # 11 Tufts: small clumps of grass (tundra, grassland).
    c = Cell(size, 41 + seed)
    for cx, cy, sc in (((-0.5, 0.35, 0.8), (0.1, 0.1, 1.0), (0.58, 0.5, 0.7)), ((-0.3, 0.2, 1.0), (0.4, 0.45, 0.8)),
                       ((-0.55, 0.15, 0.7), (0.0, 0.5, 0.9), (0.5, 0.2, 0.8)))[v]:
        for dx, h in ((-0.2, 0.5), (0.0, 0.75), (0.2, 0.5)):
            c.stroke([(cx + dx * sc * 0.5, cy + 0.3 * sc), (cx + dx * sc * 1.4, cy + 0.3 * sc - h * sc * 0.8)], LINE)
    cells.append(c.finish(0.0))

    return cells


def main():
    atlas(settlement_cells(), 4, 256, "settlement_symbols.png")
    atlas(glyph_cells(), 4, 128, "land_glyphs.png")


if __name__ == "__main__":
    main()
