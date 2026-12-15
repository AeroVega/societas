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
        grown = solid.filter(ImageFilter.MaxFilter(2 * int(halo * 0.5 * self.n) // 2 * 2 + 1))
        g = np.array(grown) > 0
        a = np.where((a == 0) & g, HALO, a)
        n, s = self.size, SS
        out = np.zeros((n, n, 4), np.float32)
        for k, ch in enumerate((INK, PAPER, ACCENT)):
            out[:, :, k] = (a == ch).reshape(n, s, n, s).mean(axis=(1, 3))
        out[:, :, 3] = (a > 0).reshape(n, s, n, s).mean(axis=(1, 3))
        return out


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
# 7 marsh reeds, 8 shrub, 9 acacia, 10 waves, 11 tundra and grass tufts.
# Channels: ink = the outline (and the waves' crest), paper = the lit side, accent = the shaded side;
# the shader gives each glyph its own three colours.

def arc_pts(cx, cy, rx, ry, a0, a1, n=24):
    return [(cx + math.cos(a0 + (a1 - a0) * i / n) * rx, cy + math.sin(a0 + (a1 - a0) * i / n) * ry) for i in range(n + 1)]


def glyph_cells(size=128):
    cells = []

    # 0 Conifer: three tiers of boughs, the right side in shade.
    c = Cell(size, 30)
    c.poly([(-0.07, 0.62), (0.07, 0.62), (0.07, 0.92), (-0.07, 0.92)], INK, None, 0.0, 0.004)
    for top, half, base in ((-0.95, 0.46, -0.30), (-0.58, 0.62, 0.12), (-0.20, 0.80, 0.68)):
        c.poly([(0.0, top), (-half, base), (half, base)], PAPER, INK, 0.07, 0.01)
        c.poly([(0.0, top), (half, base), (0.04, base)], ACCENT, None, 0.0, 0.004)
        c.stroke([(0.0, top), (half, base), (-half, base), (0.0, top)], 0.07)
    cells.append(c.finish(0.0))

    # 1 Broadleaf: a round crown of three lobes on a short trunk.
    c = Cell(size, 31)
    c.poly([(-0.09, 0.5), (0.09, 0.5), (0.11, 0.92), (-0.11, 0.92)], INK, None, 0.0, 0.004)
    for cx, cy, r in ((-0.40, 0.02, 0.44), (0.40, 0.04, 0.44), (0.0, -0.40, 0.52), (0.0, 0.18, 0.5)):
        c.blob(cx, cy, r, r * 0.92, ACCENT, None, 0.0, 0.03)
    for cx, cy, r in ((-0.40, -0.04, 0.34), (0.02, -0.44, 0.42), (-0.02, 0.1, 0.38)):
        c.blob(cx, cy, r, r * 0.92, PAPER, None, 0.0, 0.03)
    for cx, cy, r in ((-0.40, 0.02, 0.44), (0.40, 0.04, 0.44), (0.0, -0.40, 0.52)):
        pts = c.blob_pts(cx, cy, r, r * 0.92, 0.03)
        c.stroke_px(pts[len(pts) // 2 - 4: len(pts) - 4] if cx <= 0 else pts[:len(pts) // 2], 0.06)
    cells.append(c.finish(0.0))

    # 2 Palm: a leaning trunk and a fan of fronds.
    c = Cell(size, 32)
    c.stroke([(-0.05, 0.92), (0.02, 0.4), (0.14, -0.1)], 0.1)
    for ang in (-2.7, -2.1, -1.5, -0.9, -0.3, 0.3):
        a = ang
        tip = (0.14 + math.cos(a) * 0.82, -0.1 + math.sin(a) * 0.55 + 0.18)
        mid = (0.14 + math.cos(a) * 0.4, -0.1 + math.sin(a) * 0.4 - 0.1)
        c.poly([(0.14, -0.1), (mid[0] - 0.1 * math.sin(a), mid[1] + 0.1 * math.cos(a)), tip,
                (mid[0] + 0.1 * math.sin(a), mid[1] - 0.1 * math.cos(a))], PAPER if ang < -1.5 else ACCENT, INK, 0.05, 0.006)
    cells.append(c.finish(0.0))

    # 3 Peak: a big and a small summit, the right faces in shade.
    c = Cell(size, 33)
    c.poly([(-0.95, 0.82), (-0.22, -0.88), (0.24, -0.1), (0.46, -0.4), (0.98, 0.82)], PAPER, INK, 0.075, 0.01)
    c.poly([(-0.22, -0.88), (0.24, -0.1), (0.46, -0.4), (0.98, 0.82), (0.12, 0.82), (-0.02, 0.2)], ACCENT, None, 0.0, 0.004)
    c.stroke([(-0.22, -0.88), (-0.02, 0.2), (0.12, 0.82)], 0.05)
    c.stroke([(0.46, -0.4), (0.52, 0.2), (0.36, 0.82)], 0.04)
    c.stroke([(-0.95, 0.82), (-0.22, -0.88), (0.24, -0.1), (0.46, -0.4), (0.98, 0.82), (-0.95, 0.82)], 0.075)
    cells.append(c.finish(0.05))

    # 4 Snowy peak: the same, capped in snow (the lit channel is snow here, the shade channel rock).
    c = Cell(size, 34)
    c.poly([(-0.95, 0.82), (-0.22, -0.88), (0.24, -0.1), (0.46, -0.4), (0.98, 0.82)], ACCENT, INK, 0.075, 0.01)
    c.poly([(-0.22, -0.88), (-0.52, -0.3), (-0.36, -0.14), (-0.24, -0.34), (-0.1, -0.1), (0.04, -0.3), (0.24, -0.1)], PAPER, None, 0.0, 0.004)
    c.poly([(0.46, -0.4), (0.3, -0.05), (0.42, 0.04), (0.5, -0.12), (0.62, 0.02), (0.7, -0.04)], PAPER, None, 0.0, 0.004)
    c.stroke([(-0.22, -0.88), (-0.02, 0.2), (0.12, 0.82)], 0.05)
    c.stroke([(-0.95, 0.82), (-0.22, -0.88), (0.24, -0.1), (0.46, -0.4), (0.98, 0.82), (-0.95, 0.82)], 0.075)
    cells.append(c.finish(0.05))

    # 5 Hills: two rounded swells with a few strokes of hachure on the shaded sides.
    c = Cell(size, 35)
    c.poly(arc_pts(-0.28, 0.7, 0.72, 0.9, math.pi, math.tau) + [(0.44, 0.7)], PAPER, None, 0.0, 0.004)
    c.poly(arc_pts(0.4, 0.74, 0.58, 0.62, math.pi, math.tau) + [(0.98, 0.74)], ACCENT, None, 0.0, 0.004)
    c.stroke(arc_pts(-0.28, 0.7, 0.72, 0.9, math.pi, math.tau), 0.075)
    c.stroke(arc_pts(0.4, 0.74, 0.58, 0.62, math.pi + 0.25, math.tau), 0.07)
    for k in range(4):
        x = 0.05 + k * 0.17
        c.stroke([(x, -0.1 + abs(x - 0.05) * 0.3), (x + 0.06, 0.34)], 0.04)
    cells.append(c.finish(0.0))

    # 6 Dunes: three crescents of sand with a dark lee edge.
    c = Cell(size, 36)
    for cx, cy, rx, ry in ((-0.2, -0.45, 0.72, 0.34), (0.25, 0.05, 0.78, 0.36), (-0.15, 0.55, 0.72, 0.32)):
        top = arc_pts(cx, cy, rx, ry, math.pi, math.tau)
        low = arc_pts(cx, cy + 0.03, rx, ry * 0.55, math.tau, math.pi)
        c.poly(top + low, PAPER, None, 0.0, 0.004)
        c.poly(arc_pts(cx, cy, rx, ry, math.pi * 1.55, math.tau) + arc_pts(cx, cy + 0.03, rx, ry * 0.55, math.tau, math.pi * 1.55), ACCENT, None, 0.0, 0.004)
        c.stroke(top, 0.05)
    cells.append(c.finish(0.0))

    # 7 Marsh: reeds and a few ripples.
    c = Cell(size, 37)
    for x, h, lean in ((-0.55, 0.7, -0.12), (-0.28, 1.0, 0.08), (0.0, 1.25, -0.05), (0.3, 0.95, 0.1), (0.58, 0.65, 0.14)):
        c.poly([(x - 0.07, 0.62), (x + lean, 0.62 - h), (x + 0.07, 0.62)], PAPER if lean < 0 else ACCENT, INK, 0.045, 0.004)
    for y, x0, x1 in ((0.78, -0.9, -0.3), (0.8, 0.25, 0.9), (0.92, -0.4, 0.3)):
        c.stroke([(x0, y), ((x0 + x1) / 2, y - 0.06), (x1, y)], 0.045)
    cells.append(c.finish(0.0))

    # 8 Shrub: low rounded bushes with a stipple.
    c = Cell(size, 38)
    for cx, cy, r in ((-0.38, 0.38, 0.4), (0.38, 0.4, 0.38), (0.0, 0.18, 0.46)):
        c.blob(cx, cy, r, r * 0.8, ACCENT, INK, 0.06, 0.04)
        c.blob(cx - r * 0.2, cy - r * 0.2, r * 0.55, r * 0.42, PAPER, None, 0.0, 0.04)
    cells.append(c.finish(0.0))

    # 9 Acacia: a flat-topped crown on a thin trunk (the savanna's tree).
    c = Cell(size, 39)
    c.stroke([(0.0, 0.92), (0.03, 0.2), (-0.1, -0.1)], 0.1)
    c.stroke([(0.03, 0.2), (0.28, -0.12)], 0.07)
    c.blob(0.0, -0.32, 0.92, 0.3, ACCENT, INK, 0.06, 0.03)
    c.blob(-0.1, -0.4, 0.66, 0.18, PAPER, None, 0.0, 0.03)
    cells.append(c.finish(0.0))

    # 10 Waves: two long swells and a short one, each a slow S of a crest.
    c = Cell(size, 40)
    for y, x0, w in ((-0.48, -0.9, 1.5), (0.02, -0.5, 1.4), (0.52, -0.85, 0.9)):
        pts = []
        for i in range(31):
            t = i / 30.0
            pts.append((x0 + w * t, y - math.sin(t * math.pi * 1.5) * 0.16 * (1.0 - abs(2.0 * t - 1.0) * 0.35)))
        c.stroke(pts, 0.05)
    cells.append(c.finish(0.0))

    # 11 Tufts: three small clumps of grass (tundra, grassland).
    c = Cell(size, 41)
    for cx, cy, sc in ((-0.5, 0.35, 0.8), (0.1, 0.1, 1.0), (0.58, 0.5, 0.7)):
        for dx, h in ((-0.2, 0.5), (0.0, 0.75), (0.2, 0.5)):
            c.stroke([(cx + dx * sc * 0.5, cy + 0.3 * sc), (cx + dx * sc * 1.4, cy + 0.3 * sc - h * sc * 0.8)], 0.06)
    cells.append(c.finish(0.0))

    return cells


def main():
    atlas(settlement_cells(), 4, 256, "settlement_symbols.png")
    atlas(glyph_cells(), 4, 128, "land_glyphs.png")


if __name__ == "__main__":
    main()
