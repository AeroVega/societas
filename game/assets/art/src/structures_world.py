# Built From Every Age, the second round continued: the landmarks that say whose tradition a town
# follows (a shikhara or a temple cut in the rock, a tenshu or a kasbah, a court of water), the places
# a people gathers to watch and learn, the works that carry water, goods and travellers, and the
# homes and farms of the far ends of the ages (a herder's yurt, an arcology, a farm under glass).
import math

from societas_art import _rect
from structures_kit import (wsh, poly, block, openings, doorway, gable, hip, pent, slab, lathe, dome, vault, cone, cylinder,
                            column, colonnade, steps, crenels, round_crenels, ring_pts)
from structures_work import water, water_wheel
from structures_civic import curved_roof, flag, rose, tower


# --- Shared parts -----------------------------------------------------------------------------

def arcade(p, x0, x1, y, t, z_spring, z_top, bays, pier, slot, lod, seg=None, point=1.0, deck=True, z0=-0.4):
    # A wall of round (or, with point < 1, pointed) arches along x from x0 to x1, t thick, centred
    # on y: piers `pier` wide standing on z0 between `bays` openings springing at z_spring, the
    # wall up to z_top.
    seg = seg or (6 if lod == 0 else 3)
    span = (x1 - x0 - pier * (bays + 1)) / bays
    rr = span / 2
    for i in range(bays + 1):
        px = x0 + pier / 2 + i * (span + pier)
        block(p, px, y, pier, t, z0, z_spring, slot, wsh(z_spring, 0.6, z0), top=False)
    for i in range(bays):
        cx = x0 + pier + rr + i * (span + pier)
        arc = []
        for k in range(seg + 1):
            a = math.pi * k / seg
            s = math.sin(a)
            arc.append((cx - rr * math.cos(a), z_spring + rr * (s ** point if s > 0 else 0.0)))
        for sy, rev in ((-t / 2, False), (t / 2, True)):
            pts = [(cx - rr - pier / 2, y + sy, z_spring)] + [(u, y + sy, z) for u, z in arc] + [(cx + rr + pier / 2, y + sy, z_spring),
                                                                                                    (cx + rr + pier / 2, y + sy, z_top),
                                                                                                    (cx - rr - pier / 2, y + sy, z_top)]
            poly(p, pts[::-1] if not rev else pts, slot, 0.85 if not rev else 0.75)
        for (u0, za), (u1, zb) in zip(arc, arc[1:]):
            p.quad((u0, y - t / 2, za), (u0, y + t / 2, za), (u1, y + t / 2, zb), (u1, y - t / 2, zb), slot, 0.55)
    if deck:
        p.prism([(x0, y - t / 2), (x1, y - t / 2), (x1, y + t / 2), (x0, y + t / 2)], z_top - 0.01, z_top, slot, 0.95, top=True)
        for xe, rev in ((x0, False), (x1, True)):
            q = [(xe, y - t / 2, z0), (xe, y + t / 2, z0), (xe, y + t / 2, z_top), (xe, y - t / 2, z_top)]
            poly(p, q if rev else q[::-1], slot, 0.8)


# --- Homes and farms at the ends of the ages --------------------------------------------------

def yurt(p, lod):
    # Herders' yurts (7 m across): a lattice wall wrapped in white felt, a low roof of felt over
    # radiating poles, the crown ring open to the sky, a painted door; a smaller yurt beside it, a
    # tethering line for the horses, a cart.
    n = 12 if lod == 0 else 8
    turn = math.pi / n
    for x, y, r in ((0.0, 0.0, 3.5), (7.5, 2.0, 2.6)):
        zc = 1.5 + r * 0.42
        with p.made_of("felt"):
            lathe(p, x, y, [(r, -0.2), (r, 1.6)], n, "daub", wsh(1.6, 0.7, -0.2), cap=False, turn=turn)
            lathe(p, x, y, [(r + 0.15, 1.5), (r * 0.25, zc)], n, "thatch", cap=False, turn=turn)
        with p.made_of("boards"):
            lathe(p, x, y, [(r * 0.25, zc), (r * 0.25, zc + 0.15)], n, "timber", 0.8, cap=False, turn=turn)
        p.prism(ring_pts(x, y, r * 0.24, n, turn=turn), zc - 0.05, zc, "char", 0.5)
        yf = y - r * math.cos(turn) - 0.03
        with p.made_of("lacquer"):
            p.quad((x - 0.45, yf, 0.0), (x + 0.45, yf, 0.0), (x + 0.45, yf, 1.4), (x - 0.45, yf, 1.4), "paint", 0.9)
        if lod == 0:
            for z in (0.5, 1.2):
                lathe(p, x, y, [(r + 0.03, z), (r + 0.03, z + 0.08)], n, "rope", 0.8, cap=False, turn=turn)
    for x in (-6.0, -1.0):
        p.tube((x, -6.0, -0.2), (x, -6.0, 1.3), 0.06, 0.06, 3, "timber", 0.75, cap=False)
    p.tube((-6.0, -6.0, 1.2), (-1.0, -6.0, 1.2), 0.02, 0.02, 3, "rope", 0.8, cap=False)
    if lod == 0:
        with p.made_of("boards"):
            block(p, 6.0, -5.0, 3.0, 1.6, 0.6, 1.1, "timber", 0.85)
            for sx in (4.8, 7.2):
                p.tube((sx, -5.95, 0.6), (sx, -4.05, 0.6), 0.6, 0.6, 8, "timber", 0.75)
            p.tube((4.5, -5.0, 0.8), (2.0, -5.0, 0.2), 0.05, 0.05, 3, "timber", 0.75, cap=False)
        with p.made_of("felt"):
            p.prism([(a + 2.0, b - 5.2) for a, b in _rect(2.0, 1.4)], -0.1, 0.05, "cloth", 0.95)


def arcology(p, lod):
    # An arcology (64 m square, 78 m tall): a whole town in one stepped mountain of glass and
    # concrete, every terrace a garden, a great atrium open through the middle, a crown of solar
    # panels and a sky garden at the top. Where a people of the sun age chooses to live.
    tiers = 9 if lod == 0 else 5
    H = 78.0
    th = H / tiers
    for i in range(tiers):
        w = 64.0 - i * (52.0 / tiers)
        z0, z1 = i * th, (i + 1) * th
        hole = 18.0 - i * 1.2
        with p.made_of("glass"):
            block(p, 0, 0, w - 3.0, w - 3.0, z0 - (0.5 if i == 0 else 0.0), z1 - 1.0, "daub", 0.9, top=False)
            if lod == 0:
                # The atrium's inner walls, glass facing the void.
                p.prism([(a, b) for a, b in _rect(hole, hole)][::-1], z0, z1, "daub", 0.7, top=False)
        with p.made_of("concrete"):
            ring = [(a, b) for a, b in _rect(w - 1.0, w - 1.0)]
            inner = [(a, b) for a, b in _rect(hole, hole)]
            p.prism(ring, z1 - 1.0, z1, "stone", 0.9, top=False)
            for k in range(4):
                a0, a1, b0, b1 = ring[k], ring[(k + 1) % 4], inner[k], inner[(k + 1) % 4]
                p.quad((a0[0], a0[1], z1), (a1[0], a1[1], z1), (b1[0], b1[1], z1), (b0[0], b0[1], z1), "stone", 0.95)
        with p.made_of("turf"):
            # The terrace garden ringing each step back.
            if i > 0:
                g = 64.0 - (i - 1) * (52.0 / tiers) - 1.0
                for k in range(4 if lod == 0 else 2):
                    a = k * math.pi / 2
                    c, s = math.cos(a), math.sin(a)
                    pts = [(-g / 2 + 0.5, -g / 2 + 0.5), (g / 2 - 0.5, -g / 2 + 0.5), (w / 2 - 1.0, -w / 2 + 1.5), (-w / 2 + 1.0, -w / 2 + 1.5)]
                    p.prism([(x * c - y * s, x * s + y * c) for x, y in pts], z0, z0 + 0.4, "leaf", 0.95, top=True)
        if lod == 0 and i % 2 == 1:
            # Trees on two corners of the terrace (between this tier and the one below).
            m = (w + 64.0 - (i - 1) * (52.0 / tiers)) / 4
            for sx, sy in (((1, 1), (-1, -1)) if (i // 2) % 2 == 0 else ((1, -1), (-1, 1))):
                p.blob((sx * m, sy * m, z0 + 1.6), 1.6, 1, "leaf2", squash=0.9, rough=0.25)
    with p.made_of("solar"):
        for s in (-1, 1):
            p.quad((-8.0, s * 4.5, H + 0.4), (8.0, s * 4.5, H + 0.4), (8.0, s * 8.5, H + 1.6), (-8.0, s * 8.5, H + 1.6), "thatch", 1.0)
    with p.made_of("glass"):
        dome(p, 0, 0, H, 4.0, "daub", n=10 if lod == 0 else 6, rings=3 if lod == 0 else 2)


def terraced_paddies(p, lod):
    # Rice terraces climbing a valley side: flooded steps edged with earthen bunds, each pool a
    # mirror of the sky, a thatched field hut on stilts and the water led down from step to step.
    levels = 6 if lod == 0 else 4
    with p.made_of("mud"):
        for i in range(levels):
            y0 = -14.0 + i * 5.0
            z1 = i * 1.4 + 0.4
            bow = 2.0 * math.sin(i * 1.3)
            front = [(-16.0, y0 + bow * 0.2), (-8.0, y0 - 1.2 + bow), (0.0, y0 - 1.8), (8.0, y0 - 1.0 - bow), (16.0, y0 + 0.4)]
            pts = front + [(16.0, 16.0), (-16.0, 16.0)]
            p.prism(pts, -0.4, z1, "soil", wsh(z1, 0.6))
    for i in range(levels):
        y0 = -14.0 + i * 5.0
        z1 = i * 1.4 + 0.4
        bow = 2.0 * math.sin(i * 1.3)
        front = [(-15.6, y0 + 0.3 + bow * 0.2), (-8.0, y0 - 0.8 + bow), (0.0, y0 - 1.4), (8.0, y0 - 0.6 - bow), (15.6, y0 + 0.7)]
        back = [(15.6, y0 + 4.2), (-15.6, y0 + 4.2)]
        water(p, front + back, z1 + 0.05)
        if lod == 0:
            for k in range(6):
                p.box((-12.0 + k * 4.6, y0 + 2.4, z1 + 0.2), (2.6, 0.6, 0.3), "crop", 0.9)
    with p.made_of("reed"):
        x, y, z = 12.0, -10.0, 1.8
        for sx in (-1.2, 1.2):
            for sy in (-1.0, 1.0):
                p.tube((x + sx, y + sy, 0.0), (x + sx, y + sy, z), 0.08, 0.08, 3, "timber", 0.75, cap=False)
        block(p, x, y, 2.6, 2.2, z, z + 0.15, "timber", 0.8)
        gable(p, x, y, 2.6, 2.2, z + 0.15, 1.8, over=0.5, slot="thatch", ends="daub")


def vertical_farm(p, lod):
    # A vertical farm (22 m across, 44 m tall): a glass drum of growing floors under grow-lights,
    # a planted ledge round every floor, a glass dome for the orchard on top, solar on the annexe.
    n = 16 if lod == 0 else 8
    floors = 10 if lod == 0 else 5
    fh = 40.0 / floors
    with p.made_of("concrete"):
        cylinder(p, 0, 0, -0.5, 1.0, 12.0, "stone", n=n, cap=False)
    for i in range(floors):
        z0 = 1.0 + i * fh
        with p.made_of("glass"):
            cylinder(p, 0, 0, z0, z0 + fh - 0.5, 10.5, "daub", n=n, cap=False, shade=0.9)
        with p.made_of("steel"):
            lathe(p, 0, 0, [(12.0, z0 + fh - 0.5), (12.0, z0 + fh)], n, "stone", 0.85, cap=False)
        p.prism(ring_pts(0, 0, 11.7, n), z0 + fh, z0 + fh + 0.45, "leaf" if i % 2 else "crop", 0.9, top=True)
    with p.made_of("glass"):
        dome(p, 0, 0, 41.0, 10.5, "daub", n=n, rings=3 if lod == 0 else 2, h=7.0)
    with p.made_of("concrete"):
        block(p, 18.0, 0, 10.0, 14.0, -0.4, 6.0, "daub", 0.85)
    with p.made_of("solar"):
        p.quad((13.4, -6.6, 6.2), (22.6, -6.6, 6.2), (22.6, 6.6, 7.6), (13.4, 6.6, 7.6), "thatch", 1.0)


def biodome(p, lod):
    # Biodomes: geodesic domes of glass panes on steel, each a climate of its own (a rainforest, a
    # desert, an orchard), linked by glass tunnels, solar fields round them.
    n = 10 if lod == 0 else 6
    rings = 4 if lod == 0 else 2
    for (x, y, r) in ((0.0, 0.0, 13.0), (-20.0, 6.0, 9.0), (17.0, 8.0, 7.0)):
        with p.made_of("glass"):
            dome(p, x, y, -0.3, r, "daub", n=n, rings=rings, h=r * 0.85)
        if lod == 0:
            with p.made_of("steel"):
                for f in (0.35, 0.7):
                    z = r * 0.85 * math.sin(f * math.pi / 2) - 0.3
                    rr = r * math.cos(f * math.pi / 2) + 0.06
                    lathe(p, x, y, [(rr, z - 0.12), (rr, z + 0.12)], n, "stone", 0.8, cap=False)
            p.blob((x, y, r * 0.3), r * 0.4, 1, "leaf", squash=0.9, rough=0.3)
    with p.made_of("glass"):
        vault(p, -14.0, -9.0, 3.2, 1.6, 2.6, 4 if lod == 0 else 2, "daub")
        vault(p, 10.0, 14.0, 4.0, 1.6, 2.6, 4 if lod == 0 else 2, "daub")
    with p.made_of("solar"):
        for k in range(4 if lod == 0 else 2):
            x = -18.0 + k * 9.0
            p.quad((x - 4.0, -20.0, 0.4), (x + 4.0, -20.0, 0.4), (x + 4.0, -17.0, 1.8), (x - 4.0, -17.0, 1.8), "thatch", 1.0)


# --- Faith -------------------------------------------------------------------------------------

def shikhara_temple(p, lod):
    # A temple of the southern tradition (34 x 18 m): a stepped plinth, the sanctum's curving
    # tower (the shikhara) ribbed and crowned with a fluted stone wheel and a golden pot, a
    # pillared hall before it under a stepped pyramid roof, a flag on the tower.
    n = 8 if lod == 0 else 4
    with p.made_of("sandstone"):
        steps(p, 0, 0, 34.0, 18.0, 3, 0.7, 1.0, "stone", front=4.0)
        top = 2.1
        prof = [(6.0, top), (6.0, top + 7.0), (5.6, top + 11.0), (4.8, top + 15.0), (3.6, top + 18.5), (2.2, top + 21.0), (1.4, top + 22.0)]
        lathe(p, 7.0, 0, prof, n, "stone", turn=math.pi / n, cap=False)
        if lod == 0:
            # The ribs: smaller towers clinging to the main one.
            for k in range(4):
                a = k / 4 * math.tau
                cx, cy = 7.0 + math.cos(a) * 4.6, math.sin(a) * 4.6
                lathe(p, cx, cy, [(2.0, top + 4.0), (1.8, top + 10.0), (1.0, top + 13.0), (0.0, top + 14.5)], 4, "stone", turn=math.pi / 4 + a)
        lathe(p, 7.0, 0, [(1.4, top + 22.0), (2.3, top + 22.4), (2.3, top + 22.9), (1.0, top + 23.3)], 10 if lod == 0 else 5, "stone", cap=True)
        # The pillared hall and its stepped pyramid roof.
        block(p, -5.0, 0, 12.0, 11.0, top, top + 4.6, "stone", top=False)
        for i in range(4 if lod == 0 else 2):
            w = 13.0 - i * 2.6
            block(p, -5.0, 0, w, w * 0.9, top + 4.6 + i * 1.4, top + 4.6 + (i + 1) * 1.4, "stone", 0.88 - i * 0.03)
        cone(p, -5.0, 0, top + 4.6 + (4 if lod == 0 else 2) * 1.4, 2.0, 2.0, "stone", n=8 if lod == 0 else 4)
    colonnade(p, -10.0, 0.0, -6.0, top, top + 4.4, 5, 0.35, "stone", lod)
    doorway(p, -5.0, -5.5, 2.0, 3.0)
    with p.made_of("gold"):
        lathe(p, 7.0, 0, [(0.8, top + 23.3), (1.0, top + 23.9), (0.3, top + 24.6), (0.0, top + 25.6)], 8 if lod == 0 else 4, "paint")
    flag(p, 8.6, 0.0, top + 26.0, "cloth", 1.2, 2.2)


def rock_temple(p, lod):
    # A temple cut into a cliff of rose sandstone (the cliff 40 m wide): a two-storey front carved
    # out of the living rock, columns under a broken pediment below, a round pavilion between
    # half-pediments above, the dark doorway into the god's chamber, an urn on the top.
    with p.made_of("sandstone"):
        p.prism([(-20.0, 0.0), (20.0, 0.0), (20.0, 14.0), (-20.0, 14.0)], -0.4, 34.0, "rock", wsh(34.0, 0.55))
        for s in (-1, 1):
            p.prism([(s * 20.0, -6.0), (s * 11.0, -4.0), (s * 11.0, 0.0), (s * 20.0, 0.0)][:: s], -0.4, 30.0, "rock", wsh(30.0, 0.55))
        # The lower storey: a platform, six columns, an entablature, a pediment broken at the middle.
        block(p, 0, -1.0, 21.0, 2.4, -0.4, 1.0, "stone", 0.85)
        colonnade(p, -9.0, 9.0, -1.4, 1.0, 11.0, 6 if lod == 0 else 4, 0.5, "stone", lod)
        block(p, 0, -1.2, 21.0, 2.0, 11.0, 13.0, "stone", 0.9)
        poly(p, [(-10.5, -2.2, 13.0), (10.5, -2.2, 13.0), (0.0, -2.2, 16.0)], "stone", 0.88)
        # The upper storey: a round pavilion (tholos) between two half-pediments on columns.
        block(p, 0, -0.5, 21.0, 1.0, 16.0, 17.0, "stone", 0.85)
        cylinder(p, 0, -1.5, 17.0, 26.0, 3.2, "stone", n=10 if lod == 0 else 6, cap=False)
        cone(p, 0, -1.5, 26.0, 3.6, 2.0, "stone", n=10 if lod == 0 else 6)
        lathe(p, 0, -1.5, [(0.6, 28.0), (0.9, 28.8), (0.0, 30.0)], 6 if lod == 0 else 4, "stone")
        for s in (-1, 1):
            for x in (6.0, 9.5):
                column(p, s * x, -1.4, 17.0, 25.0, 0.45, "stone", 6 if lod == 0 else 4, capital=lod == 0)
            block(p, s * 7.75, -1.0, 5.5, 1.8, 25.0, 26.4, "stone", 0.9)
            q = [(s * 5.0, -1.95, 26.4), (s * 10.5, -1.95, 26.4), (s * 5.0, -1.95, 28.6)]
            poly(p, q if s > 0 else q[::-1], "stone", 0.85)
    p.quad((-1.8, -0.06, 1.0), (1.8, -0.06, 1.0), (1.8, -0.06, 7.0), (-1.8, -0.06, 7.0), "char", 0.4)
    p.quad((-1.0, -4.6, 18.0), (1.0, -4.6, 18.0), (1.0, -4.6, 21.5), (-1.0, -4.6, 21.5), "char", 0.5)
    if lod == 0:
        for x in (-6.0, 6.0):
            p.quad((x - 0.9, -0.06, 2.0), (x + 0.9, -0.06, 2.0), (x + 0.9, -0.06, 5.0), (x - 0.9, -0.06, 5.0), "char", 0.5)


def monastery(p, lod):
    # A monastery (46 x 36 m): the church with its apse and bell tower, a cloister of arcaded walks
    # round a garth with a well, the ranges where the brothers sleep, eat and copy books, a walled
    # garden of herbs.
    with p.made_of("ashlar"):
        block(p, 0, 12.0, 30.0, 10.0, -0.4, 10.0, "daub", wsh(10.0, 0.6), top=False)
        lathe(p, 15.0, 12.0, [(5.0, -0.4), (5.0, 8.0)], 8 if lod == 0 else 5, "daub", wsh(8.0, 0.6), cap=False)
        block(p, -13.0, 12.0, 6.0, 6.0, -0.4, 22.0, "daub", wsh(22.0, 0.6))
        openings(p, 0, 12.0, 30.0, 10.0, [4.0], 1.0, 4.0, 6, sides=(0, 2) if lod == 0 else (0,), skip={(0, 0)})
        openings(p, -13.0, 12.0, 6.0, 6.0, [18.0], 1.2, 2.2, 1, sides=(0, 1, 2, 3) if lod == 0 else (0,))
        # The three ranges round the cloister.
        for (x, y, w, d) in ((-14.0, -6.0, 8.0, 26.0), (14.0, -6.0, 8.0, 26.0), (0.0, -15.0, 20.0, 8.0)):
            block(p, x, y, w, d, -0.4, 7.0, "daub", wsh(7.0, 0.6), top=False)
            openings(p, x, y, w, d, [1.5, 4.5], 0.8, 1.4, max(2, int(w / 3)), max(2, int(d / 3)), sides=(0, 1, 3) if lod == 0 else (0,))
    with p.made_of("slate"):
        gable(p, 0, 12.0, 30.0, 10.0, 10.0, 5.0, over=0.4, slot="thatch", ends="daub")
        dome(p, 15.0, 12.0, 8.0, 5.3, "thatch", n=8 if lod == 0 else 5, rings=2, h=3.6)
        hip(p, -13.0, 12.0, 6.0, 6.0, 22.0, 5.0, over=0.3, slot="thatch")
    with p.made_of("tile"):
        for (x, y, w, d, across) in ((-14.0, -6.0, 8.0, 26.0, True), (14.0, -6.0, 8.0, 26.0, True), (0.0, -15.0, 20.0, 8.0, False)):
            gable(p, x, y, w, d, 7.0, 3.0, over=0.3, slot="thatch", across=across)
        # The cloister walks: lean-to roofs on arcades round the garth.
        for s in (-1, 1):
            p.quad((s * 10.0, -11.0, 4.0), (s * 10.0, 7.0, 4.0), (s * 7.0, 7.0, 3.0), (s * 7.0, -11.0, 3.0), "thatch", 0.95, both=True)
        p.quad((-10.0, 7.0, 4.0), (10.0, 7.0, 4.0), (10.0, 4.0, 3.0), (-10.0, 4.0, 3.0), "thatch", 0.95, both=True)
    with p.made_of("ashlar"):
        for s in (-1, 1):
            for k in range(6 if lod == 0 else 3):
                y = -10.0 + k * (16.0 / (5 if lod == 0 else 2))
                column(p, s * 7.0, y, 0.0, 3.0, 0.2, "stone", 6 if lod == 0 else 4, capital=lod == 0)
        cylinder(p, 0, -2.0, -0.3, 0.8, 0.9, "stone", n=8 if lod == 0 else 5, cap=False)
    with p.made_of("turf"):
        p.prism([(a, b - 2.0) for a, b in _rect(13.0, 15.0)], -0.3, 0.06, "leaf", 0.9)
    doorway(p, -10.0, 7.0, 2.0, 3.4, arch=True)
    p.tube((0, 12.0, 15.0), (0, 12.0, 17.0), 0.1, 0.1, 4, "stone", 0.8, cap=False)
    p.box((0, 12.0, 16.4), (1.4, 0.15, 0.2), "stone", 0.8)


def shinto_shrine(p, lod):
    # A shrine of the eastern kami: a path of red gates up to the hall raised on posts, its deep
    # roof of cypress bark crossed with forked finials and logs along the ridge, a fence of boards,
    # stone lanterns, a sacred rope.
    with p.made_of("lacquer"):
        for k in range(5 if lod == 0 else 2):
            y = -22.0 + k * 3.0
            for s in (-1, 1):
                p.tube((s * 1.7, y, -0.2), (s * 1.6, y, 4.2), 0.2, 0.18, 6 if lod == 0 else 4, "paint", 0.9, cap=False)
            p.box((0, y, 3.6), (4.2, 0.3, 0.3), "paint", 0.9)
    with p.made_of("tar"):
        for k in range(5 if lod == 0 else 2):
            y = -22.0 + k * 3.0
            block(p, 0, y, 5.4, 0.5, 4.15, 4.55, "char", 0.7)
    with p.made_of("ashlar"):
        block(p, 0, 2.0, 12.0, 10.0, -0.4, 0.6, "stone", 0.8)
        if lod == 0:
            for s in (-1, 1):
                for y in (-8.0, -5.0):
                    p.box((s * 3.0, y, 0.6), (0.5, 0.5, 1.2), "stone", 0.8)
                    p.box((s * 3.0, y, 1.45), (0.9, 0.9, 0.5), "stone", 0.8)
    with p.made_of("boards"):
        for sx in (-2.6, 0.0, 2.6):
            for sy in (0.0, 4.0):
                p.tube((sx, sy, 0.6), (sx, sy, 2.2), 0.15, 0.15, 4, "timber", 0.7, cap=False)
        block(p, 0, 2.0, 5.6, 4.4, 2.0, 2.2, "timber", 0.85)
        block(p, 0, 2.0, 5.2, 4.0, 2.2, 4.8, "daub", wsh(4.8, 0.65, 2.0), top=False)
        p.prism([(a, b + 2.0) for a, b in _rect(12.0, 10.0)], 0.6, 1.6, "daub", 0.8, top=False)
    with p.made_of("reed"):
        gable(p, 0, 2.0, 5.2, 4.0, 4.8, 2.8, over=1.0, slot="thatch", ends="daub", across=True)
    with p.made_of("boards"):
        for s in (-1, 1):
            y = 2.0 + s * 3.0
            p.tube((-1.4, y, 7.2), (1.4, y, 8.6), 0.08, 0.08, 3, "timber", 0.8, cap=False)
            p.tube((1.4, y, 7.2), (-1.4, y, 8.6), 0.08, 0.08, 3, "timber", 0.8, cap=False)
        if lod == 0:
            for k in range(3):
                p.tube((-0.7, 0.5 + k * 1.5, 7.72), (0.7, 0.5 + k * 1.5, 7.72), 0.18, 0.18, 5, "timber", 0.85)
    p.quad((-0.7, -0.02, 2.3), (0.7, -0.02, 2.3), (0.7, -0.02, 4.2), (-0.7, -0.02, 4.2), "char", 0.5)
    if lod == 0:
        p.tube((-2.0, -0.1, 4.5), (2.0, -0.1, 4.5), 0.09, 0.09, 4, "rope", 0.9, cap=False)


# --- Rule, defence and works -----------------------------------------------------------------------

def city_gate(p, lod):
    # A city gate (30 m across): two round towers with battlements flanking a vaulted gateway, the
    # gatehouse room over the arch, a portcullis half raised, stubs of the town wall either side
    # and the town's banner over the gate.
    with p.made_of("ashlar"):
        for s in (-1, 1):
            tower(p, lod, s * 6.5, 0.0, 4.0, 15.0, roof=None, n=12 if lod == 0 else 8, slot="daub", crenel=True)
            block(p, s * 15.0, 1.0, 10.0, 3.0, -0.4, 9.0, "daub", wsh(9.0, 0.6))
            crenels(p, s * 15.0, 1.0, 10.0, 3.0, 9.0, 0.9, 0.7, "daub", lod)
            openings(p, s * 6.5, -4.0, 0.0, 0.0, [6.0, 10.0], 0.3, 1.2, 1, sides=(0,), slot="char", out=0.02)
        arcade(p, -3.0, 3.0, 0.0, 8.0, 3.6, 12.0, 1, 0.01, "daub", lod, point=0.85, deck=False)
        crenels(p, 0, 0.0, 6.0, 8.0, 12.0, 0.9, 0.7, "daub", lod)
        p.prism([(-3.0, -4.0), (3.0, -4.0), (3.0, 4.0), (-3.0, 4.0)], 11.95, 12.0, "stone", 0.9)
        openings(p, 0, 0.0, 6.0, 8.0, [8.0], 0.8, 1.4, 2, sides=(0,), slot="char", out=0.03)
    with p.made_of("iron"):
        # The portcullis, half raised.
        for k in range(5):
            x = -2.4 + k * 1.2
            p.box((x, -3.2, 4.6), (0.1, 0.1, 3.6), "char", 0.7)
        for z in (3.4, 4.6, 5.8):
            p.box((0, -3.2, z), (5.4, 0.1, 0.1), "char", 0.7)
    with p.made_of("lacquer"):
        p.quad((-1.2, -4.08, 11.6), (1.2, -4.08, 11.6), (1.2, -4.08, 9.0), (-1.2, -4.08, 9.0), "paint", 0.95, sway=0.2)
    flag(p, 6.5, 0.0, 19.0, "cloth")


def tenshu(p, lod):
    # A castle keep of the eastern islands (24 m base, 34 m tall): a battered base of fitted stone,
    # four storeys of white plaster each smaller than the last under grey tiled roofs that sweep up
    # at the corners, gabled dormers, black-boarded window bands, golden fish on the ridge.
    with p.made_of("ashlar"):
        lathe(p, 0, 0, [(17.5, -0.5), (16.0, 3.0), (14.9, 7.0)], 4, "stone", wsh(7.0, 0.6), cap=True, turn=math.pi / 4)
    z = 7.0
    tiers = ((20.0, 17.0, 5.0), (16.0, 13.5, 4.4), (12.0, 10.0, 4.0), (8.0, 7.0, 4.0))
    for i, (w, d, h) in enumerate(tiers):
        with p.made_of("plaster"):
            block(p, 0, 0, w, d, z, z + h, "daub", 0.95, top=False)
        with p.made_of("tar"):
            p.prism([(a, b) for a, b in _rect(w + 0.06, d + 0.06)], z + 0.2, z + 1.0, "char", 0.6, top=False)
            openings(p, 0, 0, w, d, [z + 2.0], 0.9, 1.1, max(2, int(w / 3.2)), max(2, int(d / 3.2)), sides=(0, 1, 2, 3) if lod == 0 else (0,), slot="char")
        with p.made_of("slate"):
            last = i == len(tiers) - 1
            curved_roof(p, 0, 0, w, d, z + h, 2.6 if last else 1.6, 1.8, 0.9, "thatch", top=0.42 if last else 0.6, cap=last)
            if lod == 0 and not last:
                # A gabled dormer on the front slope of each roof.
                gx, gy, gz = 0.0, -d / 2 - 0.4, z + h + 0.4
                p.tri((gx - 2.2, gy, gz), (gx + 2.2, gy, gz), (gx, gy + 0.8, gz + 2.0), "thatch", 0.95)
                with p.made_of("plaster"):
                    p.tri((gx - 1.8, gy - 0.05, gz + 0.1), (gx + 1.8, gy - 0.05, gz + 0.1), (gx, gy + 0.5, gz + 1.6), "daub", 0.9)
        z += h + (1.6 if i < len(tiers) - 1 else 2.6)
    with p.made_of("gold"):
        for s in (-1, 1):
            p.box((s * 1.6, 0, z - 0.05), (0.3, 0.5, 1.0), "paint", 0.9, rot_z=0.0)
            p.tri((s * 1.6, -0.2, z + 0.4), (s * 1.6, 0.2, z + 0.4), (s * 2.2, 0.0, z + 1.1), "paint", 0.9, both=True)


def kasbah(p, lod):
    # A kasbah (32 x 28 m): high walls of rammed earth round a family's fortified house, tapering
    # corner towers with patterned tops and toothed crenels, a single decorated gate, a palm.
    def tower_sq(x, y, h):
        lathe(p, x, y, [(4.2, -0.4), (3.3, h)], 4, "daub", wsh(h, 0.6), cap=True, turn=math.pi / 4)

    with p.made_of("mud"):
        for sx in (-1, 1):
            for sy in (-1, 1):
                tower_sq(sx * 14.0, sy * 12.0, 17.0)
        for (x, y, w, d) in ((0.0, -12.0, 26.0, 1.6), (0.0, 12.0, 26.0, 1.6), (-14.0, 0.0, 1.6, 22.0), (14.0, 0.0, 1.6, 22.0)):
            block(p, x, y, w, d, -0.4, 11.0, "daub", wsh(11.0, 0.6))
        block(p, 2.0, 3.0, 14.0, 12.0, -0.4, 14.0, "daub", wsh(14.0, 0.6))
        openings(p, 2.0, 3.0, 14.0, 12.0, [8.0, 11.0], 0.6, 0.9, 4, sides=(0, 1) if lod == 0 else (0,), slot="char")
    with p.made_of("sandstone"):
        # Patterned bands at the tower tops (relief lighter than the wall) and toothed crenels.
        for sx in (-1, 1):
            for sy in (-1, 1):
                x, y = sx * 14.0, sy * 12.0
                hs = (4.2 - 0.9 * 13.4 / 17.4) * math.cos(math.pi / 4) + 0.04
                p.prism([(x + a, y + b) for a, b in _rect(2 * hs, 2 * hs)], 13.0, 15.6, "daub", 0.95, top=False)
                if lod == 0:
                    for a2, b2 in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                        p.prism([(x + a2 * (hs - 0.3) + u, y + b2 * (hs - 0.3) + w) for u, w in _rect(0.6, 0.6)], 17.0, 18.2, "daub", 0.95)
        crenels(p, 2.0, 3.0, 14.0, 12.0, 14.0, 1.0, 0.6, "daub", lod)
    with p.made_of("boards"):
        p.quad((-2.0, -12.85, 0.0), (2.0, -12.85, 0.0), (2.0, -12.85, 4.6), (-2.0, -12.85, 4.6), "char", 0.6)
    with p.made_of("glaze"):
        p.prism([(-2.8, -12.82), (2.8, -12.82), (2.8, -12.9), (-2.8, -12.9)], 4.6, 5.6, "paint", 0.95, top=False)
    p.tube((-8.0, -6.0, 0.0), (-7.6, -6.0, 9.0), 0.25, 0.2, 5 if lod == 0 else 3, "bark", wsh(9.0, 0.6))
    for k in range(6 if lod == 0 else 3):
        a = k / (6 if lod == 0 else 3) * math.tau
        p.quad((-7.6, -6.0 - 0.3, 9.0), (-7.6, -6.0 + 0.3, 9.0), (-7.6 + math.cos(a) * 3.0, -6.0 + math.sin(a) * 3.0 + 0.3, 7.8),
               (-7.6 + math.cos(a) * 3.0, -6.0 + math.sin(a) * 3.0 - 0.3, 7.8), "leaf", 0.95, sway=0.4, both=True)


def great_wall(p, lod):
    # A frontier wall (64 m of it): a wall of brick on a stone footing wide enough for a road on
    # top, crenels on the outer side, a two-storey watchtower astride it and a beacon platform.
    with p.made_of("ashlar"):
        block(p, 0, 0, 64.0, 7.0, -0.6, 2.0, "stone", wsh(2.0, 0.6, -0.6), top=False)
    with p.made_of("brick"):
        block(p, 0, 0, 64.0, 6.4, 2.0, 8.0, "daub", wsh(8.0, 0.7, 2.0), top=False)
        p.prism([(a, b) for a, b in _rect(64.0, 6.4)], 7.98, 8.0, "stone", 0.95)
        p.prism([(-32.0, -3.2), (32.0, -3.2), (32.0, -2.8), (-32.0, -2.8)], 8.0, 8.6, "daub", 0.9)
        if lod == 0:
            for k in range(30):
                x = -30.5 + k * 2.1
                if abs(x) < 6.0:
                    continue
                p.prism([(x - 0.5, -3.2), (x + 0.5, -3.2), (x + 0.5, -2.8), (x - 0.5, -2.8)], 8.6, 9.6, "daub", 0.92)
        p.prism([(-32.0, 2.8), (32.0, 2.8), (32.0, 3.2), (-32.0, 3.2)], 8.0, 9.0, "daub", 0.85)
        # The watchtower.
        block(p, 0, 0, 11.0, 9.0, -0.4, 15.0, "daub", wsh(15.0, 0.65))
        openings(p, 0, 0, 11.0, 9.0, [10.0], 0.8, 1.6, 3, 2, sides=(0, 1, 2, 3) if lod == 0 else (0,), slot="char")
        crenels(p, 0, 0, 11.0, 9.0, 15.0, 1.0, 0.7, "daub", lod)
        # The beacon platform with its fire stack.
        block(p, 24.0, -6.5, 5.0, 5.0, -0.4, 6.0, "daub", wsh(6.0, 0.65))
        cylinder(p, 24.0, -6.5, 6.0, 7.2, 1.4, "char", n=6 if lod == 0 else 4)
    with p.made_of("tile"):
        hip(p, 0, 0, 7.0, 5.0, 15.0, 3.0, over=0.6, slot="thatch")


def aqueduct(p, lod):
    # An aqueduct (64 m of it): two tiers of stone arches carrying a covered water channel across a
    # valley, the river under the middle arch.
    bays = 7 if lod == 0 else 4
    with p.made_of("ashlar"):
        arcade(p, -32.0, 32.0, 0.0, 4.0, 9.0, 13.0, bays, 2.4, "stone", lod)
        arcade(p, -32.0, 32.0, 0.0, 3.2, 17.0, 20.0, bays * 2 if lod == 0 else bays, 1.4, "stone", lod, z0=13.0)
        block(p, 0, 0, 64.0, 2.4, 20.0, 21.6, "daub", 0.9)
    with p.made_of("tile"):
        p.prism([(a, b) for a, b in _rect(64.0, 2.8)], 21.6, 21.9, "thatch", 0.9)
    water(p, [(-5.0, -16.0), (5.0, -16.0), (5.0, 16.0), (-5.0, 16.0)])


def stone_bridge(p, lod):
    # A bridge of three stone arches over a river (52 m long): cutwaters on the piers, parapets
    # along the road, a small chapel at the middle for travellers' prayers and a toll house at the
    # end.
    with p.made_of("ashlar"):
        arcade(p, -26.0, 26.0, 0.0, 7.0, 0.5, 8.0, 3, 3.0, "stone", lod)
        pier_x = 26.0 - 1.5 - (52.0 - 12.0) / 3 - 3.0
        for x in (-pier_x, pier_x):
            for sy in (-1, 1):
                p.prism([(x - 1.5, sy * 3.5), (x, sy * 6.0), (x + 1.5, sy * 3.5)][::sy], -0.4, 4.0, "stone", wsh(4.0, 0.6), top=True)
        for s in (-1, 1):
            p.prism([(-26.0, s * 3.4 - 0.2), (26.0, s * 3.4 - 0.2), (26.0, s * 3.4 + 0.2), (-26.0, s * 3.4 + 0.2)], 8.0, 9.0, "stone", 0.9)
        # The ramps down to the banks.
        for s in (-1, 1):
            q = [(s * 26.0, -3.5, 8.0), (s * 34.0, -3.5, 0.0), (s * 34.0, 3.5, 0.0), (s * 26.0, 3.5, 8.0)]
            p.quad(*(q if s > 0 else q[::-1]), "stone", 0.9)
            for sy in (-1, 1):
                tri = [(s * 26.0, sy * 3.5, -0.4), (s * 34.0, sy * 3.5, -0.4), (s * 26.0, sy * 3.5, 8.0)]
                poly(p, tri if (s * sy) < 0 else tri[::-1], "stone", 0.8)
        block(p, 0, 0, 5.0, 4.0, 8.0, 12.0, "daub", wsh(12.0, 0.65, 8.0), top=False)
        block(p, -30.0, 6.5, 5.0, 4.0, -0.4, 4.0, "daub", wsh(4.0, 0.6), top=False)
    with p.made_of("slate"):
        gable(p, 0, 0, 5.0, 4.0, 12.0, 2.4, over=0.3, slot="thatch", ends="daub")
        gable(p, -30.0, 6.5, 5.0, 4.0, 4.0, 2.0, over=0.3, slot="thatch", ends="daub")
    rose(p, 0, -2.04, 10.2, 0.6, 8, "char")
    doorway(p, -30.0, 4.5, 1.0, 2.0)
    water(p, [(-24.0, -16.0), (24.0, -16.0), (24.0, 16.0), (-24.0, 16.0)])


def treadwheel_crane(p, lod):
    # A harbour crane worked by men walking inside a great wheel: the crane house of timber on the
    # quay, the jib swung out over a moored boat, a bale on the rope, a warehouse behind.
    water(p, [(-14.0, -16.0), (14.0, -16.0), (14.0, -6.0), (-14.0, -6.0)])
    with p.made_of("ashlar"):
        p.prism([(-14.0, -6.0), (14.0, -6.0), (14.0, 8.0), (-14.0, 8.0)], -1.0, 0.4, "stone", 0.8)
    with p.made_of("boards"):
        # An open crane house, so the wheel inside shows: corner posts under a pyramid roof.
        for sx in (-3.0, 3.0):
            for sy in (-5.0, 1.0):
                p.box((sx, sy, 3.7), (0.4, 0.4, 6.6), "timber", 0.8)
        block(p, 0, -2.0, 6.4, 6.4, 6.6, 7.0, "timber", 0.8)
        cone(p, 0, -2.0, 7.0, 4.6, 4.0, "thatch", n=8 if lod == 0 else 4)
        water_wheel(p, lod, 0.0, -2.0, 3.6, 3.0, 1.6, paddles=0)
        p.tube((0.0, -2.0, 9.4), (0.0, -11.0, 12.0), 0.3, 0.2, 5 if lod == 0 else 3, "timber", 0.8)
        p.tube((0.0, -11.0, 12.0), (0.0, -11.0, 3.0), 0.03, 0.03, 3, "rope", 0.8, cap=False)
        p.prism([(-4.0, -12.0), (3.6, -12.0), (5.0, -10.5), (3.6, -9.0), (-4.0, -9.0)], -0.6, 0.6, "timber", 0.8)
    with p.made_of("hide"):
        p.box((0.0, -11.0, 2.4), (1.4, 1.4, 1.2), "cloth", 0.9)
    with p.made_of("brick"):
        block(p, -6.0, 4.5, 12.0, 6.0, 0.4, 7.0, "daub", wsh(7.0, 0.65, 0.4), top=False)
        openings(p, -6.0, 4.5, 12.0, 6.0, [1.0], 1.8, 2.6, 3, sides=(0,), slot="char")
    with p.made_of("tile"):
        gable(p, -6.0, 4.5, 12.0, 6.0, 7.0, 2.6, over=0.3, slot="thatch", ends="daub")


def canal_warehouses(p, lod):
    # Canal warehouses (24 m of frontage): four tall narrow brick houses of five storeys with
    # stepped and bell gables to the water, a hoist beam over stacked loading doors in each, a
    # barge at the quay.
    water(p, [(-14.0, -14.0), (14.0, -14.0), (14.0, -6.0), (-14.0, -6.0)])
    with p.made_of("ashlar"):
        p.prism([(-14.0, -6.0), (14.0, -6.0), (14.0, 8.0), (-14.0, 8.0)], -1.0, 0.2, "stone", 0.8)
    for k in range(4):
        x = -9.0 + k * 6.0
        H = 14.0 + (k % 2) * 1.6
        with p.made_of("brick"):
            block(p, x, 3.0, 5.8, 10.0, -0.4, H, "daub", wsh(H, 0.65), top=False)
            # The stepped gable (or a bell-shaped one) to the water.
            if k % 2 == 0:
                pts = [(x - 2.9, H), (x + 2.9, H), (x + 2.9, H + 1.6), (x + 2.0, H + 1.6), (x + 2.0, H + 3.2), (x + 1.1, H + 3.2), (x + 1.1, H + 4.8),
                       (x - 1.1, H + 4.8), (x - 1.1, H + 3.2), (x - 2.0, H + 3.2), (x - 2.0, H + 1.6), (x - 2.9, H + 1.6)]
            else:
                pts = [(x - 2.9, H), (x + 2.9, H), (x + 2.6, H + 1.2), (x + 1.4, H + 2.4), (x + 1.4, H + 4.0), (x, H + 5.2), (x - 1.4, H + 4.0),
                       (x - 1.4, H + 2.4), (x - 2.6, H + 1.2)]
            # Stood in front of the roof's overhang and rising above its ridge.
            poly(p, [(u, -2.15, z) for u, z in pts], "daub", 0.9)
            p.quad((x - 2.9, -2.15, H), (x + 2.9, -2.15, H), (x + 2.9, -2.0, H), (x - 2.9, -2.0, H), "daub", 0.8)
            poly(p, [(x + 2.9, 8.0, H), (x - 2.9, 8.0, H), (x, 8.0, H + 3.4)], "daub", 0.75)
        with p.made_of("tile" if k % 2 else "slate"):
            gable(p, x, 3.0, 5.8, 10.0, H, 3.4, over=0.1, slot="thatch", across=True)
        with p.made_of("boards"):
            for z in (1.0, 4.0, 7.0, 10.0) if lod == 0 else (1.0, 7.0):
                p.quad((x - 0.8, -2.05, z), (x + 0.8, -2.05, z), (x + 0.8, -2.05, z + 2.0), (x - 0.8, -2.05, z + 2.0), "paint", 0.85)
            p.box((x, -2.9, H + 2.2), (0.3, 1.6, 0.3), "timber", 0.8)
        if lod == 0:
            openings(p, x, 3.0, 5.8, 10.0, [1.6, 4.6, 7.6, 10.6], 0.8, 1.4, 2, sides=(0,), slot="char")
    with p.made_of("boards"):
        p.prism([(-10.0, -11.5), (8.0, -11.5), (10.0, -10.0), (8.0, -8.5), (-10.0, -8.5)], -0.4, 0.5, "timber", 0.8)
    with p.made_of("hide"):
        for k in range(3 if lod == 0 else 1):
            p.box((-6.0 + k * 3.0, -10.0, 1.0), (2.4, 2.0, 1.0), "cloth", 0.9)


# --- Gathering and learning --------------------------------------------------------------------

def moorish_palace(p, lod):
    # A palace of courts and water (52 x 40 m): plain outer walls with square towers, inside a long
    # court with a reflecting pool between orange trees, arcades of slender columns and pointed
    # arches at either end, a pavilion with a pyramid roof of green tile, a dado of glazed tile.
    with p.made_of("sandstone"):
        for (x, y, w, d) in ((0.0, -18.5, 52.0, 3.0), (0.0, 18.5, 52.0, 3.0), (-24.5, 0.0, 3.0, 34.0), (24.5, 0.0, 3.0, 34.0)):
            block(p, x, y, w, d, -0.4, 10.0, "daub", wsh(10.0, 0.6))
        for sx in (-1, 1):
            for sy in (-1, 1):
                block(p, sx * 24.5, sy * 18.5, 7.0, 7.0, -0.4, 15.0, "daub", wsh(15.0, 0.6))
                crenels(p, sx * 24.5, sy * 18.5, 7.0, 7.0, 15.0, 0.9, 0.6, "daub", lod)
        crenels(p, 0, 0, 52.0, 40.0, 10.0, 0.8, 0.6, "daub", 1)
    with p.made_of("plaster"):
        # The court: arcades at either end, the halls behind them, the long sides plain.
        for s in (-1, 1):
            y = s * 11.0
            arcade(p, -12.0, 12.0, y, 1.0, 4.4, 7.4, 7 if lod == 0 else 4, 0.45, "daub", lod, point=0.75)
            block(p, 0, s * 14.5, 24.0, 6.0, -0.4, 8.6, "daub", wsh(8.6, 0.7), top=False)
        for s in (-1, 1):
            block(p, s * 18.0, 0, 6.0, 22.0, -0.4, 8.0, "daub", wsh(8.0, 0.7), top=False)
            openings(p, s * 18.0, 0, 6.0, 22.0, [1.4], 1.2, 2.6, 2, 5, sides=(1,) if s < 0 else (3,), slot="char")
        block(p, 0, 14.5, 8.0, 6.4, 8.6, 12.6, "daub", wsh(12.6, 0.75, 8.6), top=False)
    with p.made_of("glaze"):
        for s in (-1, 1):
            p.prism([(s * 18.0 + a, b) for a, b in _rect(6.04, 22.04)], 0.0, 1.2, "paint", 0.9, top=False)
    with p.made_of("jade"):
        for s in (-1, 1):
            hip(p, 0, s * 14.5, 24.0, 6.0, 8.6, 2.4, over=0.5, slot="thatch")
            gable(p, s * 18.0, 0, 6.0, 22.0, 8.0, 2.2, over=0.5, slot="thatch", across=True)
        hip(p, 0, 14.5, 8.0, 6.4, 12.6, 3.6, over=0.6, slot="thatch")
    with p.made_of("marble"):
        p.prism([(a, b) for a, b in _rect(24.0, 22.0)], -0.3, 0.05, "stone", 0.95)
    water(p, [(a, b) for a, b in _rect(4.0, 18.0)], 0.12)
    for s in (-1, 1):
        for k in range(4 if lod == 0 else 2):
            y = -7.0 + k * (14.0 / (3 if lod == 0 else 1))
            p.tube((s * 4.0, y, 0.0), (s * 4.0, y, 1.2), 0.1, 0.1, 3, "bark", 0.7, cap=False)
            p.blob((s * 4.0, y, 1.9), 0.9, 1, "leaf", squash=0.9, rough=0.2)
    doorway(p, 0, -20.0, 2.6, 4.0, arch=True)


def amphitheatre(p, lod):
    # An amphitheatre (76 x 62 m): an oval of three tiers of stone arches round banks of seats
    # falling to a sanded arena, awning masts along the top.
    n = 24 if lod == 0 else 12
    A, B = 38.0, 31.0

    def ring(f, z):
        return [(math.cos(k / n * math.tau) * A * f, math.sin(k / n * math.tau) * B * f, z) for k in range(n)]

    def band(r0, r1, slot, shade):
        for k in range(n):
            a0, a1, b0, b1 = r0[k], r0[(k + 1) % n], r1[k], r1[(k + 1) % n]
            p.quad(a0, a1, b1, b0, slot, shade)

    with p.made_of("ashlar"):
        band(ring(1.0, -0.4), ring(1.0, 24.0), "daub", wsh(24.0, 0.6))
        band(ring(1.0, 24.0), ring(0.96, 24.0), "daub", 0.9)
        # The seating falls from the top to the arena wall.
        band(ring(0.96, 24.0), ring(0.6, 4.0), "stone", 0.85)
        band(ring(0.6, 4.0), ring(0.58, 4.0), "stone", 0.9)
        band(ring(0.58, 4.0), ring(0.58, 0.0), "stone", 0.7)
    with p.made_of("sandstone"):
        p.prism([(x, y) for x, y, _ in ring(0.58, 0.0)], -0.2, 0.0, "soil", 0.95)
    # The arches: three tiers of openings round the outside.
    for k in range(n):
        a = (k + 0.5) / n * math.tau
        if lod != 0 and k % 2:
            continue
        c, s = math.cos(a), math.sin(a)
        x, y = c * A * math.cos(math.pi / n) + c * 0.05, s * B * math.cos(math.pi / n) + s * 0.05
        nx, ny = -s * A, c * B
        L = math.hypot(nx, ny)
        tx, ty = nx / L * 1.6, ny / L * 1.6
        for z0 in (0.0, 8.0, 16.0) if lod == 0 else (0.0, 8.0):
            p.quad((x - tx, y - ty, z0), (x + tx, y + ty, z0), (x + tx, y + ty, z0 + 5.4), (x - tx, y - ty, z0 + 5.4), "char", 0.5)
        if lod == 0 and k % 3 == 0:
            p.tube((x * 1.004, y * 1.004, 22.0), (x * 1.004, y * 1.004, 28.0), 0.12, 0.1, 3, "timber", 0.8, cap=False)


def timber_theatre(p, lod):
    # A playhouse (26 m across): a ring of three timber-framed galleries round an open yard, a
    # thatched roof all round, the stage thrust into the yard under its painted canopy, the flag
    # that says a play is on today.
    n = 16 if lod == 0 else 10
    R, r, H = 13.0, 8.0, 10.0
    turn = math.pi / n
    with p.made_of("plaster"):
        lathe(p, 0, 0, [(R, -0.3), (R, H)], n, "daub", wsh(H, 0.65), cap=False, turn=turn)
        lathe(p, 0, 0, [(r, H), (r, 0.0)], n, "daub", 0.6, cap=False, turn=turn)
    with p.made_of("reed"):
        lathe(p, 0, 0, [(R + 0.8, H - 0.4), ((R + r) / 2, H + 3.2), (r - 0.6, H - 0.5)], n, "thatch", cap=False, turn=turn)
    with p.made_of("boards"):
        Rf, rf = R * math.cos(turn) + 0.03, r * math.cos(turn) - 0.03
        for k in range(n):
            a = k / n * math.tau
            ux, uy, tx, ty = math.cos(a), math.sin(a), -math.sin(a), math.cos(a)
            half = R * math.sin(turn)
            for z in ((3.3, 6.6) if lod == 0 else (3.3,)):
                p.quad((ux * Rf - tx * half, uy * Rf - ty * half, z), (ux * Rf + tx * half, uy * Rf + ty * half, z),
                       (ux * Rf + tx * half, uy * Rf + ty * half, z + 0.25), (ux * Rf - tx * half, uy * Rf - ty * half, z + 0.25), "timber", 0.7)
            # The galleries open to the yard.
            hw = r * math.sin(turn) * 0.8
            for z in ((0.6, 3.9, 7.2) if lod == 0 else (3.9,)):
                p.quad((ux * rf + tx * hw, uy * rf + ty * hw, z), (ux * rf - tx * hw, uy * rf - ty * hw, z), (ux * rf - tx * hw, uy * rf - ty * hw, z + 2.2),
                       (ux * rf + tx * hw, uy * rf + ty * hw, z + 2.2), "char", 0.45)
        # The stage and the heavens over it.
        block(p, 0, 4.4, 8.0, 5.0, -0.3, 1.5, "timber", 0.8)
        for sx in (-2.8, 2.8):
            column(p, sx, 2.6, 1.5, 7.5, 0.2, "paint", 6 if lod == 0 else 4, capital=lod == 0)
    with p.made_of("tile"):
        gable(p, 0, 5.0, 7.0, 5.0, 7.5, 2.0, over=0.4, slot="thatch", across=True)
    doorway(p, 0, -R * math.cos(turn), 1.6, 2.4)
    flag(p, 0.0, 7.6, 15.0, "paint", 1.2, 2.0)


def stadium(p, lod):
    # A stadium (112 x 84 m): an oval bowl of concrete stands round a grass pitch, a cantilevered
    # steel roof over the upper seats, floodlight towers at the corners.
    n = 24 if lod == 0 else 12
    A, B = 56.0, 42.0

    def ring(f, z):
        return [(math.cos(k / n * math.tau) * A * f, math.sin(k / n * math.tau) * B * f, z) for k in range(n)]

    def band(r0, r1, slot, shade):
        for k in range(n):
            p.quad(r0[k], r0[(k + 1) % n], r1[(k + 1) % n], r1[k], slot, shade)

    with p.made_of("concrete"):
        band(ring(1.0, -0.4), ring(1.0, 22.0), "daub", wsh(22.0, 0.65))
        band(ring(0.97, 22.0), ring(0.66, 2.0), "stone", 0.85)
        band(ring(0.66, 2.0), ring(0.66, 0.0), "stone", 0.7)
    with p.made_of("steel"):
        band(ring(1.02, 26.0), ring(0.82, 24.0), "thatch", 0.95)
        band(ring(1.0, 22.0), ring(1.02, 26.0), "thatch", 0.85)
    with p.made_of("turf"):
        p.prism([(x, y) for x, y, _ in ring(0.66, 0.0)], -0.2, 0.02, "leaf", 0.95)
    with p.made_of("plaster"):
        if lod == 0:
            p.prism([(a, b) for a, b in _rect(0.4, 2 * B * 0.6)], 0.02, 0.05, "stone", 1.0)
    with p.made_of("glass"):
        p.prism([(x, y) for x, y, _ in ring(1.005, 0.0)], 6.0, 9.0, "char", 0.75, top=False)
    with p.made_of("steel"):
        for sx in (-1, 1):
            for sy in (-1, 1):
                x, y = sx * A * 0.8, sy * B * 0.8
                p.tube((x, y, -0.4), (x, y, 44.0), 0.8, 0.5, 6 if lod == 0 else 4, "stone", wsh(44.0, 0.6), cap=False)
                p.box((x, y, 44.0), (6.0, 1.0, 3.0), "stone", 0.9, rot_z=math.atan2(sy * B, sx * A) + math.pi / 2)


def university(p, lod):
    # A college (48 x 40 m): four ranges of stone round a lawned quadrangle, a gate tower with
    # corner turrets on the street, the chapel's tall windows along one side, the hall's lantern.
    with p.made_of("ashlar"):
        for (x, y, w, d) in ((0.0, -16.0, 48.0, 8.0), (0.0, 16.0, 48.0, 8.0), (-20.0, 0.0, 8.0, 24.0), (20.0, 0.0, 8.0, 24.0)):
            block(p, x, y, w, d, -0.4, 10.0, "daub", wsh(10.0, 0.6), top=False)
        openings(p, 0, -16.0, 48.0, 8.0, [1.6, 5.6], 1.2, 2.0, 10, sides=(0,), skip={(0, 4), (0, 5)})
        openings(p, 0, 16.0, 48.0, 8.0, [2.0], 1.4, 6.0, 8, sides=(0, 2) if lod == 0 else (2,))
        openings(p, 0, 0, 48.0, 24.0, [1.6, 5.6], 1.2, 2.0, 10, 6, sides=(1, 3) if lod == 0 else (), slot="char")
        block(p, 0, -16.0, 9.0, 10.0, -0.4, 20.0, "daub", wsh(20.0, 0.6))
        crenels(p, 0, -16.0, 9.0, 10.0, 20.0, 1.0, 0.7, "daub", lod)
        for sx in (-1, 1):
            for sy in (-1, 1):
                x, y = sx * 4.5, -16.0 + sy * 5.0
                cylinder(p, x, y, -0.4, 22.0, 1.0, "daub", n=8 if lod == 0 else 4, cap=False)
                cone(p, x, y, 22.0, 1.2, 2.4, "daub", n=8 if lod == 0 else 4)
        openings(p, 0, -16.0, 9.0, 10.0, [12.0], 2.4, 4.0, 1, sides=(0,))
    with p.made_of("slate"):
        for (x, y, w, d, across) in ((0.0, -16.0, 48.0, 8.0, False), (0.0, 16.0, 48.0, 8.0, False), (-20.0, 0.0, 8.0, 24.0, True),
                                     (20.0, 0.0, 8.0, 24.0, True)):
            gable(p, x, y, w, d, 10.0, 4.0, over=0.3, slot="thatch", across=across)
    with p.made_of("verdigris"):
        lathe(p, 12.0, 16.0, [(1.6, 13.5), (1.6, 15.5), (1.8, 15.5), (0.0, 18.5)], 8 if lod == 0 else 4, "thatch")
    with p.made_of("turf"):
        p.prism([(a, b) for a, b in _rect(31.0, 23.0)], -0.3, 0.05, "leaf", 0.9)
    doorway(p, 0, -21.0, 3.0, 4.0, arch=True)


def museum(p, lod):
    # A museum (56 x 30 m): a temple front of tall columns under a pediment raised on a flight of
    # steps, long galleries lit from the roof either side, a copper-green dome over the great hall.
    with p.made_of("marble"):
        H = steps(p, 0, 0, 56.0, 30.0, 3, 0.6, 0.6, "stone")
        block(p, 0, 2.0, 52.0, 24.0, H, H + 12.0, "daub", wsh(H + 12.0, 0.7, H), top=False)
        slab(p, 0, 2.0, 52.4, 24.4, H + 12.0, 0.8, "stone", parapet=1.0, wall="daub", lod=lod)
        openings(p, 0, 2.0, 52.0, 24.0, [H + 3.0], 1.6, 4.0, 10, 4, sides=(0, 1, 3) if lod == 0 else (0,), skip={(0, 4), (0, 5)})
        colonnade(p, -10.0, 10.0, -12.6, H, H + 11.4, 8 if lod == 0 else 4, 0.6, "daub", lod)
        block(p, 0, -12.0, 22.0, 3.6, H + 11.4, H + 13.0, "daub", 0.9)
        poly(p, [(-11.0, -13.8, H + 13.0), (11.0, -13.8, H + 13.0), (0.0, -13.8, H + 17.0)], "daub", 0.9)
        gable(p, 0, -12.0, 22.0, 3.6, H + 13.0, 4.0, over=0.2, slot="stone", across=True)
        cylinder(p, 0, 4.0, H + 13.8, H + 18.0, 8.0, "daub", n=16 if lod == 0 else 8, cap=False)
    with p.made_of("verdigris"):
        dome(p, 0, 4.0, H + 18.0, 8.4, "thatch", n=16 if lod == 0 else 8, rings=4 if lod == 0 else 2)
        lathe(p, 0, 4.0, [(1.4, H + 26.0), (1.4, H + 28.0), (0.0, H + 29.0)], 8 if lod == 0 else 4, "thatch")
    with p.made_of("glass"):
        for s in (-1, 1):
            p.prism([(s * 16.0 + a, 2.0 + b) for a, b in _rect(14.0, 16.0)], H + 12.8, H + 14.2, "char", 0.8)
    doorway(p, 0, -10.0, 3.0, 5.0)


def opera_house(p, lod):
    # A concert hall of the modern age (90 x 60 m): white shell roofs like sails on a great stone
    # podium by the water, their open ends glazed toward the square and its broad steps.
    with p.made_of("sandstone"):
        block(p, 0, 0, 90.0, 60.0, -0.4, 6.0, "stone", wsh(6.0, 0.6))
        p.quad((-20.0, -36.0, 0.0), (20.0, -36.0, 0.0), (20.0, -30.0, 6.02), (-20.0, -30.0, 6.02), "stone", 0.9)
    m, seg = (5, 6) if lod == 0 else (3, 4)

    def shell(cx, y0, y1, W, Hs):
        # A sail: its ridge rises from the back (y1) to its open front (y0); its sides sweep down.
        rows = []
        for i in range(m + 1):
            t = i / m
            y = y1 + (y0 - y1) * t
            h = Hs * (0.25 + 0.75 * t ** 0.8)
            w = W * (0.55 + 0.45 * math.sin(math.pi * 0.5 * t))
            # A peaked section, like two sails leaning together.
            rows.append([(cx - w * math.cos(math.pi * k / seg), y, 6.0 + h * (1.0 - abs(math.cos(math.pi * k / seg))) ** 0.85)
                         for k in range(seg + 1)])
        with p.made_of("plaster"):
            for ra, rb in zip(rows, rows[1:]):
                for k in range(seg):
                    p.quad(ra[k], ra[k + 1], rb[k + 1], rb[k], "thatch", 0.95, both=True)
        with p.made_of("glass"):
            poly(p, rows[-1], "daub", 0.8)

    shell(-18.0, -22.0, 12.0, 12.0, 34.0)
    shell(-18.0, -2.0, 26.0, 9.0, 22.0)
    shell(18.0, -18.0, 12.0, 10.0, 28.0)
    if lod == 0:
        shell(18.0, 0.0, 24.0, 7.0, 18.0)
    water(p, [(-50.0, 30.0), (50.0, 30.0), (50.0, 44.0), (-50.0, 44.0)])


# --- The tropics in the age of the first cities ---------------------------------------------------
# The island and river-forest chiefdoms of the bronze age built their faith, rule and gatherings in
# earth, stone, timber and thatch: terraced sanctuaries of standing stones, great houses raised on
# posts under saddle roofs, courts of earth and lime for the ball game.

def saddle_roof(p, lod, cx, cy, X, Y, ze, zr, ce, cr, slot="thatch"):
    # A saddle roof along x centred on (cx, cy): the ridge (zr at the middle) and the eaves (ze, at
    # y = cy +- Y) rise toward the ends by cr and ce at x = cx +- X, so the gables jut up like prows.
    # Returns the ridge height at an offset along x.
    n = 8 if lod == 0 else 4
    xs = [-X + 2 * X * i / n for i in range(n + 1)]
    E = lambda x, sy: (cx + x, cy + sy * Y, ze + ce * (x / X) ** 2)
    R = lambda x: (cx + x, cy, zr + cr * (x / X) ** 2)
    for x0, x1 in zip(xs, xs[1:]):
        p.quad(E(x0, -1), E(x1, -1), R(x1), R(x0), slot, 0.96)
        p.quad(E(x1, 1), E(x0, 1), R(x0), R(x1), slot, 0.88)
        p.quad(R(x0), R(x1), E(x1, -1), E(x0, -1), slot, 0.35)
        p.quad(R(x1), R(x0), E(x0, 1), E(x1, 1), slot, 0.35)
    return lambda x: zr + cr * (x / X) ** 2


def ridge_house(p, lod, cx, cy, w, d, fz, h, X, rise, prow):
    # A house raised on posts (floor at fz) with walls of split bamboo under a thatched saddle roof
    # whose ends sweep up `prow`; its gable triangles in the people's colours, its door to -y.
    xs = (-w / 2 + 0.2, 0.0, w / 2 - 0.2) if lod == 0 else (-w / 2 + 0.2, w / 2 - 0.2)
    for x in xs:
        for y in (-d / 2 + 0.2, d / 2 - 0.2):
            p.tube((cx + x, cy + y, -0.4), (cx + x, cy + y, fz), 0.16, 0.14, 4 if lod == 0 else 3, "timber", wsh(fz, 0.45), cap=False)
    p.box((cx, cy, fz), (w + 0.4, d + 0.4, 0.24), "timber", 0.78)
    with p.made_of("bamboo"):
        p.prism([(cx + a, cy + b) for a, b in _rect(w, d)], fz, fz + h, "timber", wsh(fz + h, 0.55, fz), top=False)
    with p.made_of("reed"):
        ridge = saddle_roof(p, lod, cx, cy, X, d / 2 + 0.9, fz + h - 0.15, fz + h + rise, prow * 0.6, prow)
    for sx in (-1, 1):
        x = sx * w / 2
        p.tri((cx + x, cy - d / 2, fz + h), (cx + x, cy + d / 2, fz + h), (cx + x, cy, ridge(x) - 0.1), "paint", 0.85, both=True)
    yf = cy - d / 2 - 0.03
    p.quad((cx - 0.5, yf, fz + 0.15), (cx + 0.5, yf, fz + 0.15), (cx + 0.5, yf, fz + 1.55), (cx - 0.5, yf, fz + 1.55), "char", 0.5)
    return ridge


def _menhir(p, x, y, h, z=0.0, a=0.0, lean=0.0):
    # A standing stone of dark rock on ground at z, a little out of true.
    with p.made_of("basalt"):
        p.box((x, y, z + h / 2 - 0.15), (0.55, 0.4, h + 0.3), "stone", 0.8, rot_z=a, tilt=(lean, 'X'))


def terrace_sanctuary(p, lod):
    # A terraced sanctuary of the forest islands (28 m): three terraces of earth faced with dark
    # stone climb to a shrine house under a saddle roof, standing stones in rows on each terrace for
    # the ancestors, a stair up the middle, spirit poles with streamers, a great tree behind, an
    # offering stone at the foot.
    W, D, rise, shrink = 24.0, 20.0, 1.5, 3.0
    for i in range(3):
        w, d = W - 2 * shrink * i, D - 2 * shrink * i
        z0, z1 = (-0.4 if i == 0 else i * rise), (i + 1) * rise
        with p.made_of("basalt"):
            block(p, 0, 2.0, w, d, z0, z1, "stone", wsh(z1, 0.6, z0), top=False)
        with p.made_of("turf"):
            p.prism([(a, b + 2.0) for a, b in _rect(w, d)], z1 - 0.02, z1 + 0.02, "soil", 0.9)
    H = 3 * rise
    # The stair from the ground to the top terrace's front, in steps of stone.
    y0, y1 = -8.3, -2.0
    with p.made_of("basalt"):
        if lod == 0:
            n = 9
            for k in range(n):
                p.box((0, y0 + (k + 0.5) * (y1 - y0) / n, (k + 0.5) * H / n - 0.2), (2.4, (y1 - y0) / n + 0.02, H / n + 0.4), "stone",
                      0.9 - 0.04 * (k % 2))
        else:
            p.quad((-1.2, y0, 0.0), (1.2, y0, 0.0), (1.2, y1, H + 0.02), (-1.2, y1, H + 0.02), "stone", 0.9)
    # Standing stones in rows on the two lower terraces' fronts, two great ones flanking the shrine.
    rows = ((8, 10.5, -6.5, rise), (5, 7.5, -3.5, 2 * rise)) if lod == 0 else ((4, 10.5, -6.5, rise),)
    for n, half, y, z in rows:
        for k in range(n):
            x = -half + 2 * half * (k + 0.5) / n
            if abs(x) < 1.8:
                continue
            _menhir(p, x, y, 1.4 + 0.3 * ((k * 7) % 3), z=z, a=0.2 * k, lean=0.06 * ((k % 3) - 1))
    for s in (-1, 1):
        _menhir(p, s * 3.6, -1.0, 3.2, z=H, a=0.3 * s)
    # The shrine house on the top terrace.
    ridge_house(p, lod, 0.0, 3.5, 4.8, 3.2, H + 1.4, 1.6, 3.6, 1.8, 1.6)
    # Spirit poles with streamers either side of the stair head.
    for s in (-1, 1):
        p.tube((s * 1.9, -0.6, H - 0.2), (s * 1.9, -0.6, H + 6.0), 0.08, 0.06, 4 if lod == 0 else 3, "timber", 0.8, cap=False)
        p.box((s * 1.9 + 0.35, -0.6, H + 5.2), (0.7, 0.04, 1.4), "cloth", 0.95, sway=0.5)
    # The great tree behind.
    p.tube((-9.5, 10.0, -0.3), (-9.5, 10.0, 9.0), 0.9, 0.5, 7 if lod == 0 else 5, "bark", wsh(9.0, 0.55))
    p.blob((-9.5, 10.0, 10.5), 4.2, 1 if lod == 0 else 0, "leaf", squash=0.7, rough=0.25, sway=0.15)
    if lod == 0:
        p.blob((-7.0, 8.5, 9.0), 3.0, 1, "leaf2", squash=0.7, rough=0.25, sway=0.15)
    # The offering stone at the foot of the stair.
    with p.made_of("basalt"):
        p.box((0, -10.6, 0.25), (2.2, 1.2, 0.5), "stone", 0.75)
    if lod == 0:
        for k in range(3):
            p.box((-0.6 + 0.6 * k, -10.6, 0.6), (0.3, 0.3, 0.2), "paint" if k % 2 else "crop", 0.9)



def council_longhouse(p, lod):
    # The great house where a chief and the lineage heads sit in council (24 m): a long hall raised
    # high on posts under a saddle roof whose ends sweep up like prows, its gables painted, a
    # veranda and a notched-log stair at the front, carved posts either side; before it a plaza of
    # beaten earth with a ring of stone seats round a flat stone table, and a slit drum on its frame
    # to call the council.
    fz = 2.6
    ridge = ridge_house(p, lod, 0.0, 4.0, 14.0, 6.0, fz, 2.4, 10.0, 4.2, 4.0)
    for sx in (-1, 1):
        # Props under the jutting prows.
        x = sx * 8.6
        p.tube((x, 4.0, -0.4), (x, 4.0, ridge(x) - 0.2), 0.16, 0.13, 4 if lod == 0 else 3, "timber", 0.7, cap=False)
    # The veranda and its stair.
    with p.made_of("boards"):
        p.box((0.0, -0.4, fz - 0.5), (6.0, 2.8, 0.22), "timber", 0.82)
        for x in (-2.8, 2.8):
            p.tube((x, -1.6, -0.4), (x, -1.6, fz - 0.4), 0.12, 0.12, 4, "timber", 0.7, cap=False)
    with p.made_of("logs"):
        p.tube((0.4, -5.2, -0.2), (0.0, -1.8, fz - 0.3), 0.2, 0.18, 5 if lod == 0 else 3, "timber", 0.8)
    if lod == 0:
        for k in range(5):
            t = (k + 0.5) / 5
            p.box((0.4 - 0.4 * t, -5.2 + 3.4 * t, (fz - 0.1) * t), (0.6, 0.22, 0.08), "char", 0.55)
    # Carved posts with painted bands.
    for s in (-1, 1):
        x = s * 3.6
        p.tube((x, -2.2, -0.4), (x, -2.2, 6.4), 0.22, 0.18, 6 if lod == 0 else 4, "timber", wsh(6.4, 0.55), cap=False)
        for k, mat in enumerate(("tile", "tar", "tile")):
            if lod != 0 and k == 1:
                continue
            with p.made_of(mat):
                p.tube((x, -2.2, 2.6 + k * 1.1), (x, -2.2, 3.1 + k * 1.1), 0.24, 0.22, 6 if lod == 0 else 4, "paint", 0.95, cap=False)
    # The plaza, the seats and the table stone.
    with p.made_of("mud"):
        p.prism(ring_pts(0.0, -11.0, 7.5, 12 if lod == 0 else 8), -0.2, 0.03, "soil", 0.9)
    n = 9 if lod == 0 else 5
    for k in range(n):
        a = math.pi * 0.15 + math.pi * 0.7 * k / (n - 1) + math.pi
        x, y = math.cos(a) * 5.2, -11.0 + math.sin(a) * 5.2
        with p.made_of("basalt"):
            p.box((x, y, 0.2), (1.1, 0.6, 0.45), "stone", 0.78, rot_z=a + math.pi / 2)
    with p.made_of("basalt"):
        for x in (-0.7, 0.7):
            p.box((x, -11.0, 0.3), (0.35, 0.9, 0.7), "stone", 0.7)
        p.box((0.0, -11.0, 0.75), (2.4, 1.5, 0.25), "stone", 0.85)
    # The slit drum on its frame.
    with p.made_of("logs"):
        p.tube((5.0, -4.0, 0.9), (8.4, -4.0, 0.9), 0.5, 0.45, 8 if lod == 0 else 5, "timber", 0.85)
        for x in (5.6, 7.8):
            for sy in (-1, 1):
                p.tube((x, -4.0 + sy * 0.6, -0.2), (x, -4.0 - sy * 0.1, 0.8), 0.07, 0.07, 3, "timber", 0.75, cap=False)
    p.quad((5.4, -4.12, 1.36), (8.0, -4.12, 1.36), (8.0, -3.88, 1.36), (5.4, -3.88, 1.36), "char", 0.4)


def ball_court(p, lod):
    # A court for the ball game (40 m): a long alley of beaten earth between two banks whose lime-
    # plastered faces slope down to it (where the ball is struck off the hip), flat tops where the
    # crowd stands under thatched shades, wider end zones closed by low walls, a stepped shrine
    # platform at the head with its house, three marker stones set in the alley, the rubber ball.
    L = 11.0
    with p.made_of("mud"):
        p.prism(_rect(4.0, 2 * L), -0.2, 0.04, "soil", 0.85)
        for s in (-1, 1):
            p.prism([(a, s * (L + 2.6) + b) for a, b in _rect(14.0, 5.2)], -0.2, 0.04, "soil", 0.8)
    sec = [(2.0, -0.3), (2.0, 0.9), (5.0, 3.0), (8.0, 3.0), (8.5, -0.3)]
    for sx in (-1, 1):
        P = lambda u, z, y: (sx * u, y, z)
        for (u0, z0), (u1, z1) in zip(sec, sec[1:]):
            mat = "mud" if z0 == z1 else "plaster"
            with p.made_of(mat):
                a, b, c, d = P(u0, z0, -L), P(u1, z1, -L), P(u1, z1, L), P(u0, z0, L)
                if sx > 0:
                    p.quad(a, b, c, d, "daub" if mat == "plaster" else "soil", 0.75 + 0.2 * (z1 > z0) if mat == "plaster" else 0.85)
                else:
                    p.quad(d, c, b, a, "daub" if mat == "plaster" else "soil", 0.75 + 0.2 * (z1 > z0) if mat == "plaster" else 0.85)
        with p.made_of("plaster"):
            for y in (-L, L):
                pts = [P(u, z, y) for u, z in sec]
                poly(p, pts if (sx > 0) == (y > 0) else pts[::-1], "daub", 0.7)
        # Shades on the bank top.
        for y in ((-5.5, 5.5) if lod == 0 else (0.0,)):
            for u in (5.6, 7.6):
                for dy in (-1.6, 1.6):
                    p.tube((sx * u, y + dy, 2.9), (sx * u, y + dy, 5.0), 0.07, 0.07, 3, "timber", 0.75, cap=False)
            with p.made_of("reed"):
                gable(p, sx * 6.6, y, 2.6, 4.0, 5.0, 1.1, over=0.4, slot="thatch", ends="thatch", across=True)
    # The end zones' low walls.
    with p.made_of("mud"):
        for s in (-1, 1):
            y = s * (L + 5.2)
            block(p, 0, y, 14.0, 0.6, -0.3, 1.2, "daub", 0.8)
            for x in (-7.0, 7.0):
                block(p, x, s * (L + 2.6), 0.6, 5.2, -0.3, 1.2, "daub", 0.8)
    # The shrine platform at the head and its house.
    with p.made_of("sandstone"):
        steps(p, 0, L + 9.0, 9.0, 7.0, 3, 1.0, 1.0, "stone", front=2.0)
    with p.made_of("reed"):
        block(p, 0, L + 9.0, 3.4, 2.4, 3.0, 4.8, "daub", wsh(4.8, 0.6, 3.0), top=False)
        cone(p, 0, L + 9.0, 4.7, 2.6, 2.6, "thatch", n=8 if lod == 0 else 5)
    p.quad((-0.5, L + 7.77, 3.0), (0.5, L + 7.77, 3.0), (0.5, L + 7.77, 4.3), (-0.5, L + 7.77, 4.3), "char", 0.5)
    # The markers and the ball.
    with p.made_of("basalt"):
        for y in ((-L * 0.6, 0.0, L * 0.6) if lod == 0 else (0.0,)):
            cylinder(p, 0, y, -0.1, 0.07, 0.6, "stone", n=8, shade=0.7)
    if lod == 0:
        with p.made_of("tar"):
            p.blob((0.8, -3.0, 0.25), 0.22, 0, "char", squash=1.0, rough=0.05)
