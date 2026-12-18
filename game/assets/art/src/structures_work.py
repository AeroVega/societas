# Built From Every Age: where people make things and grow food, from a smouldering charcoal clamp
# to rows of panels drinking the sun. Each shows the power it runs on (hands, beasts, water, wind,
# steam, oil, the sun) and the trade it serves.
import math

from societas_art import _rect
from structures_kit import (wsh, poly, block, footing, openings, doorway, gable, hip, pent, slab, lathe, dome, vault,
                            cone, cylinder, column, chimney, stack, fence_line, sign, awning, ring_pts)


# --- Shared machinery ---------------------------------------------------------------------

def water_wheel(p, lod, cx, cy, cz, r, width, paddles=12, slot="timber"):
    # A wheel turning on an axle along x: two rims, spokes and paddles.
    n = 12 if lod == 0 else 8
    for sx in ((-width / 2, width / 2) if lod == 0 else (0.0,)):
        for k in range(n):
            a0, a1 = k / n * math.tau, (k + 1) / n * math.tau
            p.box((cx + sx, cy + math.cos((a0 + a1) / 2) * r, cz + math.sin((a0 + a1) / 2) * r),
                  (0.14 if lod == 0 else width, 2 * r * math.sin(math.pi / n) + 0.05, 0.22), slot, 0.8, tilt=((a0 + a1) / 2, 'X'))
    if lod == 0:
        for k in range(paddles):
            a = k / paddles * math.tau
            p.box((cx, cy + math.cos(a) * (r + 0.15), cz + math.sin(a) * (r + 0.15)), (width, 0.08, 0.6), slot, 0.75, tilt=(a, 'X'))
        for k in range(4):
            a = k / 4 * math.pi
            p.tube((cx, cy - math.cos(a) * r, cz - math.sin(a) * r), (cx, cy + math.cos(a) * r, cz + math.sin(a) * r), 0.07, 0.07, 3, slot, 0.7,
                   cap=False)
    p.tube((cx - width / 2 - 0.4, cy, cz), (cx + width / 2 + 0.4, cy, cz), 0.16, 0.16, 6 if lod == 0 else 4, "char", 0.6)


def mill_sails(p, lod, cx, cy, cz, L, w=1.6, n=4, turn=0.35, slot="cloth"):
    # Sails on a hub facing -y: stocks (timber) and sailcloth on the trailing side of each.
    for k in range(n):
        a = turn + k / n * math.tau
        ca, sa = math.cos(a), math.sin(a)
        tip = (cx + ca * L, cy, cz + sa * L)
        p.tube((cx, cy, cz), tip, 0.12, 0.08, 4 if lod == 0 else 3, "timber", 0.8, cap=False)
        # Cloth from 0.25 L to L, offset to one side.
        px, pz = -sa, ca
        r0, r1 = 0.25 * L, L
        q = [(cx + ca * r0, cy - 0.05, cz + sa * r0), (cx + ca * r1, cy - 0.05, cz + sa * r1),
             (cx + ca * r1 + px * w, cy - 0.05, cz + sa * r1 + pz * w), (cx + ca * r0 + px * w, cy - 0.05, cz + sa * r0 + pz * w)]
        p.quad(*q, slot, 0.95, both=False)
        if lod == 0:
            for t in (0.45, 0.7):
                r = L * t
                p.tube((cx + ca * r, cy - 0.08, cz + sa * r), (cx + ca * r + px * w, cy - 0.08, cz + sa * r + pz * w), 0.03, 0.03, 3,
                       "timber", 0.7, cap=False)
    p.tube((cx, cy + 0.6, cz), (cx, cy - 0.4, cz), 0.3, 0.25, 6 if lod == 0 else 4, "char", 0.6)


def water(p, pts, z=0.05):
    # Still water (a race, a pool, a vat): glazed blue so it reads as water in any land.
    with p.made_of("glaze"):
        p.prism(pts, z - 0.1, z, "cloth", 0.9)


def log_pile(p, x, y, n, L=4.0, r=0.28, along_x=True, slot="bark", lod=0):
    k = 0
    for row in range(3):
        for j in range(n - row):
            off = (j - (n - row - 1) / 2) * 2 * r
            z = r + row * r * 1.7
            if along_x:
                p.tube((x - L / 2, y + off, z), (x + L / 2, y + off, z), r, r, 6 if lod == 0 else 4, slot, 0.75)
            else:
                p.tube((x + off, y - L / 2, z), (x + off, y + L / 2, z), r, r, 6 if lod == 0 else 4, slot, 0.75)
            k += 1
            if lod != 0 and k >= 3:
                return


# --- Industry -------------------------------------------------------------------------

def charcoal_clamp(p, lod):
    # A charcoal burner's clearing: a turf-covered clamp of stacked wood smouldering for days, a
    # stack of cut wood waiting, the burner's lean-to of poles and bark. Where metal begins.
    with p.made_of("turf"):
        dome(p, 0, 0, -0.2, 2.8, "soil", n=12 if lod == 0 else 8, rings=3, h=1.9)
    p.tube((0, 0, 1.5), (0, 0, 1.9), 0.25, 0.18, 5 if lod == 0 else 3, "char", 0.5)
    for a in ((0.6, 2.0, 3.8) if lod == 0 else (0.6,)):
        p.box((math.cos(a) * 2.6, math.sin(a) * 2.6, 0.25), (0.35, 0.35, 0.3), "char", 0.6)
    log_pile(p, 5.0, -1.5, 4, 3.6, 0.22, along_x=False, lod=lod)
    p.quad((-5.5, 1.0, 0.0), (-3.5, 1.0, 0.0), (-3.5, 2.5, 2.2), (-5.5, 2.5, 2.2), "bark", 0.85)
    if lod == 0:
        p.blob((-2.5, -3.2, 0.0), 0.8, 1, "char", squash=0.4, rough=0.3, smooth=False)   # the last burn's charcoal
        for x in (-5.4, -3.6):
            p.tube((x, 1.0, 0.0), (x, 2.5, 2.2), 0.06, 0.05, 3, "timber", 0.7, cap=False)


def tannery(p, lod):
    # A tannery (14 x 10 m): stone vats of bark liquor and lime sunk in the yard, hides stretched on
    # frames to dry, a long shed for the finished leather. Kept downwind and downstream of everyone.
    with p.made_of("ashlar"):
        block(p, 0, 0, 14.0, 10.0, -0.4, 0.15, "stone", 0.6)
    cols = ((0.45, 0.28, 0.14), (0.75, 0.72, 0.62), (0.32, 0.18, 0.1))
    for i in range(3 if lod == 0 else 2):
        for j in range(2):
            x, y = -5.0 + i * 2.4, -3.2 + j * 2.4
            with p.made_of("ashlar"):
                p.prism([(x + a, y + b) for a, b in _rect(1.9, 1.9)], 0.15, 0.55, "stone", 0.8, top=False)
            with p.made_of("mud" if (i + j) % 2 else "hide"):
                p.prism([(x + a, y + b) for a, b in _rect(1.7, 1.7)], 0.0, 0.42, "cloth", 0.7)
    with p.made_of("boards"):
        block(p, 3.0, 2.8, 7.5, 4.0, -0.3, 2.6, "daub", top=False)
    gable(p, 3.0, 2.8, 7.5, 4.0, 2.6, 2.0, over=0.4, slot="thatch")
    openings(p, 3.0, 2.8, 7.5, 4.0, [0.9], 1.4, 0.8, 4, sides=(0,))
    doorway(p, 0.5, 0.8, 1.2, 2.0)
    for k in range(3 if lod == 0 else 2):   # hides stretched on frames
        x, y = -5.0 + k * 2.6, 3.6
        p.tube((x - 0.9, y, 0.0), (x - 0.9, y, 2.2), 0.05, 0.05, 3, "timber", 0.75, cap=False)
        p.tube((x + 0.9, y, 0.0), (x + 0.9, y, 2.2), 0.05, 0.05, 3, "timber", 0.75, cap=False)
        with p.made_of("hide"):
            poly(p, [(x - 0.8, y, 0.6), (x + 0.8, y, 0.5), (x + 0.75, y, 2.0), (x, y, 2.15), (x - 0.75, y, 2.0)], "cloth", 0.9)


def smithy_stone(p, lod):
    # A smithy of stone (8 x 6 m): a forge hearth under a great hood and chimney, the front open
    # on two posts, an anvil, a quench trough, horseshoes over the door. Iron for the whole village.
    with p.made_of("ashlar"):
        footing(p, 8.0, 6.0, 0.2, "stone", e=0.1)
        for x, y, w, d in ((0, 3.0, 8.0, 0.5), (-4.0, 0, 0.5, 6.0), (4.0, 0, 0.5, 6.0)):
            block(p, x, y, w, d, -0.3, 3.0, "daub", top=False)
        block(p, -2.4, 2.0, 2.4, 1.6, 0.0, 1.0, "stone", 0.8)               # the hearth
        block(p, -2.4, 2.3, 2.0, 1.0, 1.0, 2.6, "stone", 0.75)              # the hood
        chimney(p, -2.4, 2.6, 2.6, 6.6, 1.1, "stone")
        p.tube((3.2, -3.0, 0.0), (3.2, -3.0, 3.0), 0.22, 0.22, 6 if lod == 0 else 4, "stone", 0.8, cap=False)
    with p.made_of("slate"):
        gable(p, 0, 0, 8.0, 6.0, 3.0, 2.2, over=0.45, slot="thatch", ends="daub")
    p.box((-2.4, 1.8, 1.04), (1.4, 0.9, 0.08), "char", 0.8)   # the coals (glow when lived in)
    if lod == 0:
        with p.made_of("iron"):
            p.box((0.0, 0.4, 0.4), (0.3, 0.3, 0.8), "stone", 0.7)
            p.box((0.0, 0.4, 0.85), (0.9, 0.32, 0.18), "stone", 0.8)        # the anvil
            for k in range(3):
                p.box((-1.0 + k * 0.4, -3.15, 3.2), (0.22, 0.04, 0.26), "stone", 0.9)
        with p.made_of("boards"):
            block(p, 1.6, -0.8, 1.6, 0.6, 0.0, 0.6, "timber", 0.8)          # the quench trough
        water(p, [(1.6 + a, -0.8 + b) for a, b in _rect(1.4, 0.45)], 0.58)
        p.blob((-0.5, 2.4, 0.4), 0.55, 1, "rope", squash=0.6, rough=0.1)   # bellows
        sign(p, 3.6, -3.0, 2.0, 0.8, 0.6, "paint")


def watermill(p, lod):
    # A water mill (9 x 7 m): a stone mill house over the race, an undershot wheel turning in it,
    # a hoist door for the sacks, a slate roof. Grinds a whole valley's grain.
    with p.made_of("ashlar"):
        footing(p, 9.0, 7.0, 0.3, "stone", e=0.15)
        block(p, 0, 0, 9.0, 7.0, -0.3, 6.2, "daub", top=False)
    with p.made_of("slate"):
        gable(p, 0, 0, 9.0, 7.0, 6.2, 3.0, over=0.4, slot="thatch", ends="daub")
    water(p, [(5.0, -6.0), (7.6, -6.0), (7.6, 6.0), (5.0, 6.0)], 0.05)
    with p.made_of("ashlar"):
        for x in (4.9, 7.7):
            block(p, x, 0, 0.3, 12.0, -0.4, 0.4, "stone", 0.75)
    water_wheel(p, lod, 6.3, 0.0, 2.2, 2.4, 1.8)
    doorway(p, -2.0, -3.5, 1.2, 2.2)
    openings(p, 0, 0, 9.0, 7.0, [1.2, 3.8], 0.8, 1.0, 3, 2, sides=(0, 3) if lod == 0 else (0,), skip={(0, 0)})
    p.quad((0.6, -3.55, 4.4), (1.8, -3.55, 4.4), (1.8, -3.55, 5.8), (0.6, -3.55, 5.8), "char", 0.5)   # the hoist door
    if lod == 0:
        p.tube((1.2, -3.5, 6.0), (1.2, -4.6, 6.0), 0.1, 0.08, 4, "timber", 0.8)
        for k in range(3):
            p.blob((-3.4 + k * 0.7, -4.2, 0.3), 0.36, 1, "cloth", squash=0.9, rough=0.12)   # sacks of flour


def post_mill(p, lod):
    # A post mill: the whole wooden body turned into the wind on one great post, set on a trestle,
    # by the long tail pole; four sails; steps up to the door at the back.
    with p.made_of("ashlar"):
        for x, y in ((-1.6, 0), (1.6, 0), (0, -1.6), (0, 1.6)):
            block(p, x, y, 0.8, 0.8, -0.3, 0.6, "stone", 0.75)
    for x, y in ((-1.6, 0), (1.6, 0), (0, -1.6), (0, 1.6)):
        p.tube((x, y, 0.5), (x * 0.2, y * 0.2, 2.6), 0.12, 0.1, 4 if lod == 0 else 3, "timber", 0.75, cap=False)
    p.tube((0, 0, 0.3), (0, 0, 3.4), 0.3, 0.28, 6 if lod == 0 else 4, "timber", 0.8)
    with p.made_of("boards"):
        block(p, 0, 0.3, 3.6, 4.4, 3.2, 8.2, "daub", wsh(8.2, 0.7, 3.0))
        gable(p, 0, 0.3, 3.6, 4.4, 8.2, 1.4, over=0.2, slot="thatch", ends="daub", across=True)
    mill_sails(p, lod, 0, -2.3, 7.4, 8.0, 1.5)
    p.tube((0, 2.5, 3.3), (0, 8.0, 0.2), 0.12, 0.1, 4 if lod == 0 else 3, "timber", 0.8)   # the tail pole
    p.quad((-0.6, 2.5, 3.2), (0.6, 2.5, 3.2), (0.6, 5.5, 0.0), (-0.6, 5.5, 0.0), "timber", 0.8)  # the steps
    p.quad((-0.4, 2.56, 3.3), (0.4, 2.56, 3.3), (0.4, 2.56, 5.0), (-0.4, 2.56, 5.0), "char", 0.5)


def tower_mill(p, lod):
    # A tower mill (6 m across, 13 m to the cap): a tapering brick tower, a reefing stage round
    # it, a turning cap with the fantail behind, four great sails.
    n = 12 if lod == 0 else 8
    with p.made_of("brick"):
        cylinder(p, 0, 0, -0.4, 11.0, 3.1, "daub", n=n, cap=False, taper=0.72)
    with p.made_of("boards"):
        dome(p, 0, 0, 10.9, 2.5, "thatch", n=n, rings=3, h=2.4)
        if lod == 0:
            lathe(p, 0, 0, [(3.9, 4.0), (3.9, 4.2)], n, "timber", cap=False)
            lathe(p, 0, 0, [(2.95, 4.0), (3.9, 4.0)], n, "timber", cap=False)
            p.box((0, 3.0, 12.2), (1.6, 0.1, 1.6), "timber", 0.8)   # the fantail
    mill_sails(p, lod, 0, -2.7, 12.0, 10.0, 1.8)
    doorway(p, 0, -3.0, 1.1, 2.1)
    openings(p, 0, 0, 4.6, 4.6, [5.5, 8.5], 0.6, 0.8, 1, sides=(0, 1) if lod == 0 else (0,), out=0.3)


def sawmill(p, lod):
    # A water-powered sawmill (14 x 6 m): an open-sided shed over the saw frame, the wheel in the
    # race behind, logs waiting at one end and sawn planks stacked to season at the other.
    with p.made_of("boards"):
        for x in (-6.5, -2.2, 2.2, 6.5):
            for y in (-2.8, 2.8):
                p.box((x, y, 1.6), (0.3, 0.3, 3.6), "timber", wsh(3.4, 0.6))
        block(p, 0, 2.6, 13.6, 0.3, -0.3, 3.2, "daub", top=False)
    gable(p, 0, 0, 14.0, 6.0, 3.4, 2.2, over=0.5, slot="thatch")
    water(p, [(-7.0, 3.2), (7.0, 3.2), (7.0, 5.6), (-7.0, 5.6)], 0.05)
    # The wheel turns along the race (axle across it).
    for k in range(8 if lod == 0 else 6):
        a = k / (8 if lod == 0 else 6) * math.tau
        p.box((-1.0 + math.cos(a) * 1.8, 4.4, 1.6 + math.sin(a) * 1.8), (0.9, 1.3, 0.12), "timber", 0.8, tilt=(a + math.pi / 2, 'Y'))
    p.tube((-1.0, 2.6, 1.6), (-1.0, 5.4, 1.6), 0.15, 0.15, 5 if lod == 0 else 3, "char", 0.6)
    with p.made_of("iron"):
        block(p, 0.0, 0.0, 1.6, 0.4, 0.0, 2.6, "stone", 0.75, top=True)   # the saw frame
    log_pile(p, -9.5, 0.0, 4, 5.0, 0.32, along_x=False, lod=lod)
    with p.made_of("boards"):
        for k in range(3 if lod == 0 else 1):
            block(p, 9.5, -1.6 + k * 1.6, 3.6, 1.2, 0.0, 0.9 + 0.3 * k, "timber", 0.85)


def adit_mine(p, lod):
    # A mine driven into the hill: a timbered mouth in a spoil bank, rails out to the tip, an ore
    # cart, a winch shed and stacked pit props. Copper, tin, silver, coal: what the hill holds.
    with p.made_of("mud"):
        lathe(p, 0, 6.5, [(9.0, -0.4), (7.5, 2.8), (4.5, 4.8), (1.5, 5.8), (0.0, 6.0)], 12 if lod == 0 else 8, "soil", cap=False)
    for x in (-1.2, 1.2):
        p.box((x, -1.8, 1.2), (0.35, 0.35, 2.6), "timber", 0.8)
    p.box((0, -1.8, 2.6), (3.2, 0.4, 0.4), "timber", 0.8)
    p.quad((-1.0, -1.65, 0.0), (1.0, -1.65, 0.0), (1.0, -1.65, 2.4), (-1.0, -1.65, 2.4), "char", 0.45)
    with p.made_of("iron"):
        for x in (-0.45, 0.45):
            p.box((x, -6.0, 0.06), (0.08, 8.5, 0.08), "stone", 0.8)
    with p.made_of("boards"):
        block(p, 0, -6.0, 1.2, 1.6, 0.25, 1.0, "timber", 0.8)
    with p.made_of("basalt"):
        lathe(p, 4.5, -8.5, [(3.2, -0.3), (1.8, 1.4), (0.0, 1.9)], 9 if lod == 0 else 6, "rock", cap=False)   # the spoil tip
    with p.made_of("boards"):
        block(p, -5.5, -5.0, 3.6, 3.0, -0.3, 2.4, "daub", top=False)
    pent(p, -5.5, -5.0, 3.6, 3.0, 2.2, 3.0, slot="thatch")
    doorway(p, -5.5, -6.5, 1.0, 1.9)
    if lod == 0:
        log_pile(p, -5.5, -9.0, 3, 3.0, 0.15, lod=lod)


def bottle_kiln(p, lod):
    # A glassworks (12 x 10 m): a great brick cone over the furnace, the glassblowers' sheds against
    # it, cullet heaped by the door, sheets of glass leaning in racks.
    with p.made_of("brick"):
        lathe(p, 0, 1.0, [(5.0, -0.4), (5.0, 3.0), (3.6, 8.5), (1.6, 13.0), (1.3, 15.0)], 14 if lod == 0 else 8, "daub", cap=True)
        for s in (-1, 1):
            block(p, s * 5.8, -1.2, 3.0, 6.0, -0.3, 3.6, "daub", top=False)
    with p.made_of("slate"):
        for s in (-1, 1):
            gable(p, s * 5.8, -1.2, 3.0, 6.0, 3.6, 1.4, over=0.3, slot="thatch", ends="daub", across=True)
    doorway(p, 0, -4.0, 1.6, 2.6, arch=True)
    p.box((0, 1.0, 15.1), (1.2, 1.2, 0.2), "char", 0.5)
    openings(p, 0, -1.2, 14.6, 6.0, [1.0], 0.9, 1.0, 2, sides=(0,), out=0.05)
    if lod == 0:
        with p.made_of("glass"):
            for k in range(3):
                p.quad((-3.5 + k * 0.5, -5.5, 0.0), (-2.6 + k * 0.5, -5.5, 0.0), (-2.5 + k * 0.5, -5.1, 1.6), (-3.4 + k * 0.5, -5.1, 1.6), "cloth", 1.0)
            p.blob((3.0, -5.3, 0.0), 0.8, 1, "cloth", squash=0.45, rough=0.35, smooth=False)


def brickworks(p, lod):
    # A brickworks (24 x 10 m): a long ring kiln burning round the clock under one tall chimney,
    # drying sheds with clay bricks set out in hacks, the finished bricks stacked in blocks.
    with p.made_of("brick"):
        block(p, 0, 0, 18.0, 7.0, -0.4, 2.8, "daub", top=False)
        openings(p, 0, 0, 18.0, 7.0, [0.0], 1.1, 1.8, 7, sides=(0, 2) if lod == 0 else (0,), slot="char", shade=0.4)
    with p.made_of("slate"):
        gable(p, 0, 0, 18.0, 7.0, 2.8, 1.6, over=0.4, slot="thatch", ends="daub")
    with p.made_of("brick"):
        stack(p, 0, 0, 22.0, 1.4, 0.8, "daub", n=10 if lod == 0 else 6)
    with p.made_of("boards"):
        for x in (-6.0, 6.0):
            for y in (-7.5,):
                for k in (-1, 1):
                    p.box((x + k * 2.8, y - 1.4, 1.0), (0.2, 0.2, 2.2), "timber", 0.75)
                    p.box((x + k * 2.8, y + 1.4, 1.0), (0.2, 0.2, 2.2), "timber", 0.75)
    with p.made_of("tar"):
        for x in (-6.0, 6.0):
            gable(p, x, -7.5, 6.0, 3.2, 2.1, 0.7, over=0.3, slot="thatch")
    with p.made_of("mud"):
        for x in (-6.0, 6.0):
            block(p, x, -7.5, 5.0, 0.6, 0.0, 1.0, "soil", 0.8)   # green bricks drying
    with p.made_of("brick"):
        for k in range(4 if lod == 0 else 2):
            block(p, -8.0 + k * 2.2, 6.0, 1.6, 1.6, 0.0, 1.4, "daub", 0.85)


def textile_mill(p, lod):
    # A cotton or wool mill (34 x 13 m, five storeys): long rows of tall windows to light the looms,
    # a stair tower with a water tank, the engine house and its chimney. Hundreds of hands.
    W, D, F, n = 34.0, 13.0, 3.6, 5
    H = F * n
    with p.made_of("brick"):
        block(p, 0, 0, W, D, -0.4, H, "daub", wsh(H, 0.6), top=False)
        block(p, -W / 2 - 2.0, -1.5, 4.5, 4.5, -0.4, H + 4.5, "daub", wsh(H + 4.5, 0.6))
        block(p, W / 2 + 3.5, 0, 7.0, 8.0, -0.4, 9.0, "daub", top=False)
        stack(p, W / 2 + 9.0, 3.0, 34.0, 1.8, 1.0, "daub", n=10 if lod == 0 else 6)
    with p.made_of("slate"):
        gable(p, 0, 0, W, D, H, 3.0, over=0.4, slot="thatch", ends="daub")
        gable(p, W / 2 + 3.5, 0, 7.0, 8.0, 9.0, 2.6, over=0.3, slot="thatch", ends="daub", across=True)
    with p.made_of("verdigris"):
        hip(p, -W / 2 - 2.0, -1.5, 4.5, 4.5, H + 4.5, 2.2, over=0.2, slot="thatch")
    zs = [0.9 + F * i for i in range(n)]
    openings(p, 0, 0, W, D, zs, 1.6, 2.2, 11, 4, sides=(0, 1, 2, 3) if lod == 0 else (0,))
    openings(p, W / 2 + 3.5, 0, 7.0, 8.0, [2.0], 1.4, 4.0, 2, sides=(0,), slot="char")
    doorway(p, -W / 2 - 2.0, -3.75, 1.8, 2.6, arch=True)
    if lod == 0:
        with p.made_of("ashlar"):
            for z in zs[1:]:
                block(p, 0, 0, W + 0.12, D + 0.12, z - 0.42, z - 0.25, "stone", 0.9, top=False)


def blast_furnace(p, lod):
    # An ironworks (30 x 20 m): the blast furnace, its hot-blast stoves in a row, the skip incline
    # that charges ore and coke from the top, the casting house of corrugated iron, a slag tip.
    n = 12 if lod == 0 else 8
    with p.made_of("steel"):
        lathe(p, 0, 0, [(4.0, -0.4), (4.0, 3.0), (5.0, 8.0), (3.4, 18.0), (2.2, 22.0), (2.2, 24.0)], n, "stone", cap=True)
        if lod == 0:
            block(p, 0, 0, 9.0, 9.0, 21.5, 22.0, "char", 0.7)
        for k in range(3):
            x = -8.0 - k * 5.0
            cylinder(p, x, 6.0, -0.4, 22.0, 2.0, "stone", n=n, cap=False)
            dome(p, x, 6.0, 22.0, 2.0, "stone", n=n, rings=2)
        p.tube((0, 0, 24.0), (-14.0, 6.0, 25.0), 0.6, 0.6, 6 if lod == 0 else 4, "stone", 0.8)
        p.quad((2.5, -1.0, 23.0), (2.5, 1.0, 23.0), (16.0, 1.0, 0.0), (16.0, -1.0, 0.0), "char", 0.7)   # the skip incline
        p.tube((-2.0, -2.0, 22.0), (-2.0, -2.0, 30.0), 0.5, 0.5, 6 if lod == 0 else 4, "stone", 0.75)
    with p.made_of("iron"):
        block(p, 0, -10.0, 18.0, 9.0, -0.3, 7.0, "daub", top=False)
        gable(p, 0, -10.0, 18.0, 9.0, 7.0, 2.2, over=0.3, slot="thatch", ends="daub")
    p.box((0, -4.0, 0.8), (3.0, 3.0, 1.6), "char", 0.8)   # the tap (glows when worked)
    with p.made_of("basalt"):
        lathe(p, 14.0, -12.0, [(5.0, -0.4), (2.5, 2.6), (0.0, 3.0)], 9 if lod == 0 else 6, "rock", cap=False)
    openings(p, 0, -10.0, 18.0, 9.0, [0.0], 3.6, 4.4, 2, sides=(0,), slot="char", shade=0.4)


def pithead(p, lod):
    # A colliery's pithead: the steel headframe with its two sheave wheels over the shaft, the
    # brick winding-engine house and its chimney, coal wagons, a black spoil heap.
    with p.made_of("steel"):
        for sx in (-1.6, 1.6):
            p.tube((sx, -1.5, -0.3), (sx * 0.6, 0.0, 18.0), 0.25, 0.2, 4, "stone", 0.75, cap=False)
            p.tube((sx, 1.5, -0.3), (sx * 0.6, 0.0, 18.0), 0.25, 0.2, 4, "stone", 0.75, cap=False)
            p.tube((sx, -1.5, 0.0), (sx * 0.8, 9.0, 14.0), 0.22, 0.2, 4, "stone", 0.75, cap=False)   # the back legs
        if lod == 0:
            for z in (6.0, 12.0):
                block(p, 0, 0, 3.0, 3.0, z, z + 0.25, "stone", 0.8, top=False)
        for x in (-0.6, 0.6):
            for k in range(10 if lod == 0 else 6):
                a = k / (10 if lod == 0 else 6) * math.tau
                p.box((x, math.cos(a) * 1.8, 18.0 + math.sin(a) * 1.8), (0.15, 1.2, 0.15), "char", 0.7, tilt=(a + math.pi / 2, 'X'))
    with p.made_of("brick"):
        block(p, 0, 13.0, 10.0, 7.0, -0.4, 9.0, "daub", top=False)
        stack(p, 6.5, 16.0, 26.0, 1.4, 0.8, "daub", n=10 if lod == 0 else 6)
    with p.made_of("slate"):
        gable(p, 0, 13.0, 10.0, 7.0, 9.0, 2.6, over=0.3, slot="thatch", ends="daub", across=True)
    openings(p, 0, 13.0, 10.0, 7.0, [3.0], 1.4, 4.0, 3, 2, sides=(0, 1, 3) if lod == 0 else (0,))
    with p.made_of("basalt"):
        lathe(p, -12.0, 4.0, [(7.0, -0.4), (3.0, 5.5), (0.0, 6.4)], 10 if lod == 0 else 6, "rock", cap=False)
    with p.made_of("iron"):
        for k in range(2 if lod == 0 else 1):
            block(p, 6.0, -5.0 + k * 3.0, 2.6, 1.6, 0.4, 1.6, "stone", 0.75)
            block(p, 6.0, -5.0 + k * 3.0, 2.2, 1.2, 1.5, 1.8, "char", 0.5)


def factory_sawtooth(p, lod):
    # A factory of the electric age (30 x 22 m): a north-light sawtooth roof glazed on its steep
    # faces, brick walls, a loading bay with steel doors, an office block, a water tower.
    W, D, H = 30.0, 22.0, 6.0
    with p.made_of("brick"):
        block(p, 0, 0, W, D, -0.4, H, "daub", top=False)
        block(p, -W / 2 + 4.0, -D / 2 - 3.0, 8.0, 6.0, -0.4, 8.5, "daub", top=False)
        slab(p, -W / 2 + 4.0, -D / 2 - 3.0, 8.0, 6.0, 8.5, 0.3, "thatch", parapet=0.5, wall="daub", lod=lod)
    n = 6
    for k in range(n):
        y0 = -D / 2 + k * D / n
        y1 = y0 + D / n
        with p.made_of("slate"):
            p.quad((-W / 2, y0, H), (W / 2, y0, H), (W / 2, y1, H + 3.0), (-W / 2, y1, H + 3.0), "thatch", 0.95)
        with p.made_of("glass"):
            p.quad((-W / 2, y1, H), (W / 2, y1, H), (W / 2, y1, H + 3.0), (-W / 2, y1, H + 3.0), "char", 0.8)
        with p.made_of("brick"):
            for x in (-W / 2, W / 2):
                p.tri((x, y0, H), (x, y1, H), (x, y1, H + 3.0), "daub", 0.8)
    openings(p, 0, 0, W, D, [1.2], 2.4, 3.0, 7, 5, sides=(1, 3) if lod == 0 else (1,))
    openings(p, -W / 2 + 4.0, -D / 2 - 3.0, 8.0, 6.0, [1.2, 4.8], 1.6, 2.0, 3, sides=(0,))
    with p.made_of("steel"):
        for k in range(2):
            p.quad((4.0 + k * 6.0, -D / 2 - 0.05, 0.0), (8.5 + k * 6.0, -D / 2 - 0.05, 0.0), (8.5 + k * 6.0, -D / 2 - 0.05, 4.4),
                   (4.0 + k * 6.0, -D / 2 - 0.05, 4.4), "paint", 0.8)
        for sx in (-1.2, 1.2):
            for sy in (-1.2, 1.2):
                p.tube((W / 2 + 4.0 + sx, D / 2 - 3.0 + sy, 0.0), (W / 2 + 4.0 + sx * 0.8, D / 2 - 3.0 + sy * 0.8, 14.0), 0.15, 0.15, 4, "stone", 0.75,
                       cap=False)
        cylinder(p, W / 2 + 4.0, D / 2 - 3.0, 14.0, 17.5, 2.0, "stone", n=10 if lod == 0 else 6)
        cone(p, W / 2 + 4.0, D / 2 - 3.0, 17.5, 2.1, 1.2, "stone", n=10 if lod == 0 else 6)
    with p.made_of("brick"):
        stack(p, -W / 2 + 2.0, D / 2 - 2.0, 24.0, 1.1, 0.7, "daub", n=8 if lod == 0 else 6)


def power_station(p, lod):
    # A power station (40 x 18 m turbine hall): concrete and brick, two chimneys, coal or gas
    # brought by rail, and a cooling tower breathing steam. A whole city's light.
    with p.made_of("brick"):
        block(p, 0, 0, 40.0, 18.0, -0.4, 16.0, "daub", wsh(16.0, 0.6), top=False)
        block(p, 0, -13.0, 30.0, 8.0, -0.4, 10.0, "daub", top=False)
    with p.made_of("concrete"):
        slab(p, 0, 0, 40.2, 18.2, 16.0, 0.4, "thatch", parapet=0.8, wall="stone", lod=lod)
        slab(p, 0, -13.0, 30.2, 8.2, 10.0, 0.4, "thatch", parapet=0.6, wall="stone", lod=lod)
        for x in (-12.0, 12.0):
            stack(p, x, 2.0, 60.0, 2.6, 2.0, "stone", n=12 if lod == 0 else 8, band="paint")
        n = 16 if lod == 0 else 10
        lathe(p, 0, 34.0, [(15.0, -0.4), (12.5, 10.0), (9.8, 22.0), (9.4, 28.0), (10.4, 36.0)], n, "stone", cap=False)
        if lod == 0:
            lathe(p, 0, 34.0, [(9.9, 35.8), (9.0, 30.0)], n, "stone", 0.45, cap=False)
    with p.made_of("glass"):
        openings(p, 0, 0, 40.0, 18.0, [3.0], 3.0, 11.0, 8, 4, sides=(0, 1, 3) if lod == 0 else (0,))
    with p.made_of("steel"):
        if lod == 0:
            for x in (-16.0, -8.0, 0.0, 8.0, 16.0):
                block(p, x, -24.0, 0.6, 0.6, 0.0, 14.0, "stone", 0.75)   # pylons of the lines out
                block(p, x, -24.0, 5.0, 0.4, 13.0, 13.4, "stone", 0.75)


def oil_pumpjack(p, lod):
    # An oil well: the nodding beam of a pump jack on its steel frame, the counterweights and
    # motor, a pair of tanks with a ladder, a pipe to the gathering line.
    with p.made_of("concrete"):
        block(p, 0, 0, 8.0, 3.0, -0.3, 0.4, "stone", 0.7)
    with p.made_of("steel"):
        p.tube((-0.8, -0.8, 0.4), (0.0, 0.0, 5.0), 0.15, 0.12, 4, "stone", 0.8, cap=False)
        p.tube((-0.8, 0.8, 0.4), (0.0, 0.0, 5.0), 0.15, 0.12, 4, "stone", 0.8, cap=False)
        p.tube((0.8, 0.0, 0.4), (0.0, 0.0, 5.0), 0.15, 0.12, 4, "stone", 0.8, cap=False)
        p.box((0.2, 0.0, 5.3), (7.0, 0.5, 0.6), "paint", 0.9, tilt=(0.12, 'Y'))   # the walking beam
        p.box((-3.4, 0.0, 5.0), (0.6, 0.8, 2.0), "paint", 0.9)                      # the horse head
        p.tube((-3.6, 0.0, 4.0), (-3.6, 0.0, 0.4), 0.05, 0.05, 3, "char", 0.6, cap=False)
        for s in (-0.7, 0.7):
            p.box((3.0, s, 2.6), (1.6, 0.25, 1.8), "char", 0.7)                     # the counterweights
        block(p, 3.4, 0.0, 1.4, 1.2, 0.4, 1.6, "stone", 0.8)
        for k in range(2):
            cylinder(p, -1.5 + k * 3.4, 6.0, -0.3, 3.6, 1.2, "stone", n=10 if lod == 0 else 6)
        p.tube((-3.6, 0.0, 0.6), (-3.6, 6.0, 0.6), 0.12, 0.12, 4, "char", 0.6)


def wind_turbine(p, lod):
    # A wind turbine: a tapering white tower, the nacelle turned to the wind, three long blades.
    # Power from the air, as the old mills had it, a thousand times over.
    with p.made_of("concrete"):
        block(p, 0, 0, 6.0, 6.0, -0.5, 0.3, "stone", 0.7)
    with p.made_of("marble"):
        cylinder(p, 0, 0, 0.3, 60.0, 2.0, "daub", n=10 if lod == 0 else 6, cap=False, taper=0.55)
        p.box((0, 0.8, 60.8), (2.4, 6.0, 2.4), "daub", 0.9)
        p.blob((0, -2.4, 60.8), 1.0, 1, "daub", squash=1.0, rough=0.0, stretch=(1.0, 1.4))
        for k in range(3):
            a = 0.4 + k / 3 * math.tau
            ca, sa = math.cos(a), math.sin(a)
            p.quad((ca * 1.0, -2.7, 60.8 + sa * 1.0), (ca * 28.0, -2.7, 60.8 + sa * 28.0),
                   (ca * 28.0 - sa * 0.6, -2.7, 60.8 + sa * 28.0 + ca * 0.6), (ca * 1.0 - sa * 2.2, -2.7, 60.8 + sa * 1.0 + ca * 2.2), "daub", 0.95)
    with p.made_of("steel"):
        doorway(p, 0, -1.95, 1.0, 2.2, slot="stone")


def solar_array(p, lod):
    # A field of solar panels (30 x 20 m): rows tilted to the sun on steel legs, an inverter house
    # and a fence. Power from the sky, silent.
    rows = 5 if lod == 0 else 3
    for r in range(rows):
        y = -8.0 + r * 16.0 / max(rows - 1, 1)
        with p.made_of("solar"):
            p.quad((-14.0, y - 1.2, 0.8), (14.0, y - 1.2, 0.8), (14.0, y + 1.2, 2.4), (-14.0, y + 1.2, 2.4), "thatch", 1.0)
        if lod == 0:
            with p.made_of("steel"):
                for x in (-12.0, -6.0, 0.0, 6.0, 12.0):
                    p.tube((x, y + 0.6, 0.0), (x, y + 0.6, 2.0), 0.06, 0.06, 3, "stone", 0.75, cap=False)
    with p.made_of("concrete"):
        block(p, 17.0, -6.0, 3.0, 2.4, -0.3, 2.6, "daub", 0.85)
    if lod == 0:
        with p.made_of("steel"):
            fence_line(p, -16.0, -12.0, 16.0, -12.0, 10, h=2.0, slot="stone", lod=1, post_r=0.05)


# --- Farms --------------------------------------------------------------------------

def shaduf(p, lod):
    # A riverside plot watered by a shaduf: the counterweighted sweep lifting a bucket from the
    # channel to the field, a mud-walled garden of beds, a palm for shade.
    with p.made_of("mud"):
        for x in (-0.3, 0.3):
            block(p, x, 0, 0.3, 0.5, -0.2, 2.2, "daub", 0.8)
        block(p, 3.0, 2.0, 8.0, 0.4, -0.2, 0.8, "daub", 0.8)
        block(p, 7.0, -1.0, 0.4, 6.4, -0.2, 0.8, "daub", 0.8)
    p.tube((-2.8, 0.0, 3.6), (2.4, 0.0, 1.4), 0.08, 0.06, 4 if lod == 0 else 3, "timber", 0.8)
    p.blob((2.4, 0.0, 1.2), 0.35, 1, "soil", squash=0.8, rough=0.2)   # the counterweight of mud
    p.tube((-2.8, 0.0, 3.6), (-2.8, 0.0, 1.0), 0.02, 0.02, 3, "rope", 0.8, cap=False)
    p.tube((-2.8, 0.0, 1.0), (-2.8, 0.0, 0.5), 0.25, 0.3, 5 if lod == 0 else 3, "rope", 0.8)
    water(p, [(-5.0, -5.0), (-3.4, -5.0), (-3.4, 5.0), (-5.0, 5.0)], 0.0)
    for k in range(3 if lod == 0 else 2):
        p.quad((0.5 + k * 2.0, -3.6, 0.05), (2.0 + k * 2.0, -3.6, 0.05), (2.0 + k * 2.0, 1.5, 0.05), (0.5 + k * 2.0, 1.5, 0.05), "crop", 0.9)
    p.tube((-1.5, 3.5, 0.0), (-1.2, 3.6, 5.5), 0.16, 0.12, 5 if lod == 0 else 3, "bark", 0.75)
    for k in range(6 if lod == 0 else 4):
        a = k / (6 if lod == 0 else 4) * math.tau
        p.quad((-1.2, 3.6, 5.5), (-1.2 + math.cos(a) * 2.2, 3.6 + math.sin(a) * 2.2, 4.4), (-1.2 + math.cos(a + 0.4) * 2.0, 3.6 + math.sin(a + 0.4) * 2.0, 4.6),
               (-1.2, 3.6, 5.6), "leaf", 0.95, sway=0.5)


def threshing_floor(p, lod):
    # A threshing floor: a round paved floor where the sheaves are beaten and trodden, the grain
    # winnowed in the wind; a rick of sheaves waiting and a heap of straw.
    with p.made_of("ashlar"):
        p.prism(ring_pts(0, 0, 5.0, 14 if lod == 0 else 8), -0.3, 0.12, "stone", 0.85)
    p.prism(ring_pts(0, 0, 3.2, 12 if lod == 0 else 8), 0.12, 0.2, "grain", 0.95)
    lathe(p, 7.5, 2.0, [(2.0, -0.2), (2.2, 2.2), (1.6, 3.4), (0.0, 4.4)], 10 if lod == 0 else 6, "grain", cap=False)
    p.blob((-7.0, -1.0, 0.0), 1.6, 1, "grain", squash=0.5, rough=0.2)
    if lod == 0:
        p.box((0.6, -0.8, 0.35), (1.6, 0.7, 0.2), "timber", 0.8)   # the threshing sledge
        p.tube((1.2, 1.2, 0.2), (2.6, 2.6, 1.4), 0.04, 0.03, 3, "timber", 0.8)   # a winnowing fork


def apiary(p, lod):
    # Bee skeps of coiled straw on a bench under a little roof, a wattle fence, flowers about.
    with p.made_of("boards"):
        block(p, 0, 0, 5.0, 1.2, 0.6, 0.75, "timber", 0.85)
        for x in (-2.2, 2.2):
            p.box((x, 0, 0.3), (0.15, 1.0, 0.6), "timber", 0.75)
            p.tube((x, 0.6, 0.0), (x, 0.6, 2.4), 0.06, 0.06, 3, "timber", 0.75, cap=False)
        pent(p, 0, 0.1, 5.0, 1.6, 2.0, 2.5, over=0.2, slot="thatch")
    with p.made_of("reed"):
        for k in range(5 if lod == 0 else 3):
            x = -1.9 + k * (3.8 / ((5 if lod == 0 else 3) - 1))
            dome(p, x, 0, 0.75, 0.38, "rope", n=8 if lod == 0 else 6, rings=2, h=0.55)
    if lod == 0:
        fence_line(p, -3.5, -2.5, 3.5, -2.5, 7, h=0.8, slot="timber", lod=1)
        for k in range(6):
            p.blob((-3.0 + k * 1.2, -1.6, 0.0), 0.3, 1, "leaf2", squash=0.35, rough=0.3)
            p.blob((-3.0 + k * 1.2, -1.6, 0.12), 0.14, 1, "paint", squash=0.5, rough=0.2)


def dovecote(p, lod):
    # A dovecote: a round stone tower with a cone roof and a lantern for the birds, nest holes
    # ringing its upper wall. Pigeons for the table and their dung for the fields: a lord's right.
    n = 12 if lod == 0 else 8
    with p.made_of("ashlar"):
        cylinder(p, 0, 0, -0.4, 6.0, 2.6, "daub", n=n, cap=False)
        lathe(p, 0, 0, [(2.72, 3.6), (2.72, 3.85)], n, "stone", 0.9, cap=False)
    with p.made_of("tile"):
        cone(p, 0, 0, 6.0, 2.6, 3.2, "thatch", n=n, over=0.3)
    with p.made_of("boards"):
        cylinder(p, 0, 0, 8.4, 9.4, 0.5, "timber", n=6, cap=False)
        cone(p, 0, 0, 9.4, 0.6, 0.8, "thatch", n=6)
    doorway(p, 0, -2.55, 0.9, 1.9)
    if lod == 0:
        for z in (4.4, 5.2):
            for k in range(10):
                a = k / 10 * math.tau + (0.3 if z > 5 else 0.0)
                p.box((math.cos(a) * 2.62, math.sin(a) * 2.62, z), (0.18, 0.22, 0.22), "char", 0.5, rot_z=a)


def tithe_barn(p, lod):
    # A great tithe barn (26 x 10 m): stone walls with buttresses, a cart porch for the wagons to
    # drive in under, a steep stone-slate roof. A tenth of every harvest went in here.
    W, D, H = 26.0, 10.0, 5.0
    with p.made_of("ashlar"):
        block(p, 0, 0, W, D, -0.4, H, "daub", top=False)
        for k in range(6 if lod == 0 else 3):
            x = -W / 2 + 2.0 + k * (W - 4.0) / ((6 if lod == 0 else 3) - 1)
            for s in (-1, 1):
                p.prism([(x - 0.5, s * D / 2), (x + 0.5, s * D / 2), (x + 0.5, s * (D / 2 + 1.0)), (x - 0.5, s * (D / 2 + 1.0))][::s], -0.3, 3.5, "daub",
                        wsh(3.5, 0.6))
        block(p, 0, -D / 2 - 2.0, 5.0, 4.0, -0.4, 4.2, "daub", top=False)
    with p.made_of("slate"):
        gable(p, 0, 0, W, D, H, 6.0, over=0.5, slot="thatch", ends="daub")
        gable(p, 0, -D / 2 - 2.2, 5.0, 4.4, 4.2, 3.0, over=0.3, slot="thatch", ends="daub", across=True)
    p.quad((-1.8, -D / 2 - 4.06, 0.0), (1.8, -D / 2 - 4.06, 0.0), (1.8, -D / 2 - 4.06, 3.8), (-1.8, -D / 2 - 4.06, 3.8), "char", 0.5)
    if lod == 0:
        openings(p, 0, 0, W, D, [2.0], 0.25, 1.4, 8, sides=(0, 2), skip={(0, 3), (0, 4)}, slot="char")   # the slits


def red_barn(p, lod):
    # A dairy farm's barn (14 x 10 m): red boards and white trim under a gambrel roof, the hay-loft
    # door and its hoist, a stave silo beside it, a fenced yard.
    W, D, H = 14.0, 10.0, 4.0
    with p.made_of("concrete"):
        footing(p, W, D, 0.4, "stone", e=0.1)
    with p.made_of("barn_red"):
        block(p, 0, 0, W, D, -0.3, H, "daub", top=False)
        for y in (-D / 2, D / 2):
            poly(p, [(-W / 2, y, H), (W / 2, y, H), (W / 2 - 1.6, y, H + 3.0), (0, y, H + 4.6), (-W / 2 + 1.6, y, H + 3.0)], "daub", 0.85)
    with p.made_of("tar"):
        hw = W / 2 + 0.4
        for s in (-1, 1):
            p.quad((s * hw, -D / 2 - 0.4, H - 0.2), (s * hw, D / 2 + 0.4, H - 0.2), (s * (W / 2 - 1.6), D / 2 + 0.4, H + 3.0),
                   (s * (W / 2 - 1.6), -D / 2 - 0.4, H + 3.0), "thatch", 0.95 if s > 0 else 0.88)
            p.quad((s * (W / 2 - 1.6), -D / 2 - 0.4, H + 3.0), (s * (W / 2 - 1.6), D / 2 + 0.4, H + 3.0), (0, D / 2 + 0.4, H + 4.6),
                   (0, -D / 2 - 0.4, H + 4.6), "thatch", 1.0 if s > 0 else 0.9)
    with p.made_of("plaster"):
        p.quad((-2.0, -D / 2 - 0.05, 0.0), (2.0, -D / 2 - 0.05, 0.0), (2.0, -D / 2 - 0.05, 3.4), (-2.0, -D / 2 - 0.05, 3.4), "paint", 0.9)
        p.quad((-1.0, -D / 2 - 0.05, 5.2), (1.0, -D / 2 - 0.05, 5.2), (1.0, -D / 2 - 0.05, 6.8), (-1.0, -D / 2 - 0.05, 6.8), "paint", 0.9)
    p.quad((-1.7, -D / 2 - 0.08, 0.1), (1.7, -D / 2 - 0.08, 0.1), (1.7, -D / 2 - 0.08, 3.1), (-1.7, -D / 2 - 0.08, 3.1), "char", 0.6)
    if lod == 0:
        openings(p, 0, 0, W, D, [1.5], 0.8, 0.8, 5, sides=(1, 3), slot="paint")
        p.tube((0, -D / 2, 8.4), (0, -D / 2 - 1.2, 8.4), 0.1, 0.08, 4, "timber", 0.8)
    with p.made_of("concrete"):
        cylinder(p, W / 2 + 3.0, 2.0, -0.3, 13.0, 2.4, "daub", n=12 if lod == 0 else 8, cap=False)
    with p.made_of("verdigris"):
        dome(p, W / 2 + 3.0, 2.0, 13.0, 2.5, "thatch", n=12 if lod == 0 else 8, rings=3)
    if lod == 0:
        fence_line(p, -W / 2, -D / 2 - 8.0, W / 2, -D / 2 - 8.0, 10, h=1.3, slot="paint", lod=0)


def dutch_barn(p, lod):
    # A hay barn of the steam age (16 x 8 m): no walls, just iron columns under a curved roof of
    # corrugated iron, packed with bales to the eaves.
    with p.made_of("iron"):
        vault(p, -8.0, 8.0, 0.0, 4.4, 1.8, 6 if lod == 0 else 4, "thatch", z0=6.0)
    with p.made_of("steel"):
        for x in (-8.0, -4.0, 0.0, 4.0, 8.0):
            for y in (-4.2, 4.2):
                p.box((x, y, 3.0), (0.25, 0.25, 6.2), "stone", 0.75)
    for k in range(3 if lod == 0 else 1):
        z = k * 1.6
        block(p, -1.0, 0.0, 13.5, 7.6, z, z + 1.6, "grain", 0.9 - 0.05 * k)
    if lod == 0:
        for k in range(3):
            p.box((-6.0 + k * 1.3, -6.0, 0.55), (1.2, 0.8, 1.1), "grain", 0.85)


def grain_silos(p, lod):
    # Steel grain bins (a row of four) with cone tops, the leg of the elevator, the spouts that fill
    # them, a dryer. Where a whole district's harvest waits for the trains.
    n = 12 if lod == 0 else 8
    with p.made_of("steel"):
        for k in range(4):
            x = -9.0 + k * 6.0
            cylinder(p, x, 0, -0.3, 9.0, 2.7, "daub", n=n, cap=False)
            cone(p, x, 0, 9.0, 2.7, 1.8, "thatch", n=n, over=0.1)
            if lod == 0:
                p.tube((x, 0, 10.8), (0.0, -4.0, 22.0), 0.12, 0.12, 3, "stone", 0.75, cap=False)
        block(p, 0.0, -4.0, 2.2, 2.2, -0.3, 23.0, "stone", wsh(23.0, 0.6))
        block(p, 0.0, -4.0, 3.2, 3.2, 23.0, 25.0, "paint", 0.9)
        block(p, 10.0, -5.0, 3.0, 3.0, -0.3, 8.0, "stone", 0.8)


def greenhouse(p, lod):
    # A glasshouse (18 x 7 m): an iron-ribbed glass vault on a brick plinth, a boiler house with
    # its chimney behind, oranges and pineapples grown where the winters are cold.
    with p.made_of("brick"):
        block(p, 0, 0, 18.0, 7.0, -0.4, 0.8, "daub", 0.8)
        block(p, 0, 5.4, 4.0, 3.6, -0.4, 3.4, "daub", top=False)
        chimney(p, 1.0, 6.4, 3.0, 7.0, 0.7, "daub")
    with p.made_of("slate"):
        gable(p, 0, 5.4, 4.0, 3.6, 3.4, 1.4, over=0.2, slot="thatch", ends="daub")
    with p.made_of("glass"):
        vault(p, -9.0, 9.0, 0.0, 3.5, 3.6, 6 if lod == 0 else 4, "daub", z0=0.8, ends="daub")
    with p.made_of("iron"):
        if lod == 0:
            for k in range(7):
                x = -9.0 + k * 3.0
                vault(p, x - 0.06, x + 0.06, 0.0, 3.56, 3.66, 6, "paint", z0=0.8)
            p.box((0, 0, 4.45), (18.2, 0.16, 0.16), "paint", 0.9)
    if lod == 0:
        for k in range(4):
            p.blob((-6.0 + k * 4.0, 0, 1.4), 0.8, 1, "leaf", squash=0.8, rough=0.3)


def oast_house(p, lod):
    # An oast house: round brick kilns for drying hops, their cone roofs topped by white cowls that
    # turn with the wind, joined to a barn where the dried hops are pressed into pockets.
    n = 12 if lod == 0 else 8
    for x in (-3.5, 3.5):
        with p.made_of("brick"):
            cylinder(p, x, 2.0, -0.4, 5.0, 2.6, "daub", n=n, cap=False)
        with p.made_of("tile"):
            cone(p, x, 2.0, 5.0, 2.6, 5.2, "thatch", n=n, over=0.2)
        with p.made_of("boards"):
            p.box((x, 2.0, 10.6), (0.9, 0.9, 1.3), "cloth", 0.95)
            p.quad((x - 0.45, 1.5, 11.25), (x + 0.45, 1.5, 11.25), (x + 0.45, 2.5, 11.6), (x - 0.45, 2.5, 11.6), "cloth", 0.9)
    with p.made_of("boards"):
        block(p, 0, -3.0, 13.0, 5.0, -0.3, 5.0, "daub", top=False)
    with p.made_of("tile"):
        gable(p, 0, -3.0, 13.0, 5.0, 5.0, 2.4, over=0.35, slot="thatch", ends="daub")
    doorway(p, 0, -5.5, 2.0, 2.4)
    openings(p, 0, -3.0, 13.0, 5.0, [3.0], 0.8, 0.9, 4, sides=(0,), skip={(0, 1), (0, 2)})


def windpump(p, lod):
    # A wind pump: a steel lattice tower with a many-bladed wheel and a tail vane, lifting water to
    # a round tank for the stock. Opened the dry plains to the herds.
    with p.made_of("steel"):
        for sx in (-1.4, 1.4):
            for sy in (-1.4, 1.4):
                p.tube((sx, sy, -0.3), (sx * 0.2, sy * 0.2, 10.0), 0.08, 0.06, 4 if lod == 0 else 3, "stone", 0.8, cap=False)
        if lod == 0:
            for z in (3.0, 6.0, 8.5):
                f = 1.0 - z / 10.0 * 0.8
                block(p, 0, 0, 2.8 * f, 2.8 * f, z, z + 0.08, "stone", 0.8, top=False)
        n = 18 if lod == 0 else 10
        for k in range(n):
            a = k / n * math.tau
            p.quad((math.cos(a) * 0.4, -0.5, 10.3 + math.sin(a) * 0.4), (math.cos(a) * 2.6, -0.5, 10.3 + math.sin(a) * 2.6),
                   (math.cos(a + 0.22) * 2.6, -0.4, 10.3 + math.sin(a + 0.22) * 2.6), (math.cos(a + 0.22) * 0.4, -0.4, 10.3 + math.sin(a + 0.22) * 0.4),
                   "stone", 0.95)
        p.tube((0, -0.6, 10.3), (0, 3.2, 10.3), 0.08, 0.08, 3, "stone", 0.8, cap=False)
        p.quad((0, 2.6, 9.6), (0, 4.2, 9.6), (0, 4.2, 11.0), (0, 2.6, 11.0), "paint", 0.9)
        cylinder(p, 5.0, 1.0, -0.3, 1.4, 2.8, "stone", n=12 if lod == 0 else 8, cap=False)
    water(p, ring_pts(5.0, 1.0, 2.7, 12 if lod == 0 else 8), 1.25)
    with p.made_of("boards"):
        block(p, 1.0, -4.0, 6.0, 0.6, 0.0, 0.6, "timber", 0.8)   # the trough
    water(p, [(1.0 + a, -4.0 + b) for a, b in _rect(5.6, 0.4)], 0.62)


def noria(p, lod):
    # A noria: a great wheel turned by the river itself, lifting water in pots on its rim to an
    # aqueduct that carries it to the fields above the bank.
    water(p, [(-4.0, -6.0), (4.0, -6.0), (4.0, 6.0), (-4.0, 6.0)])
    n = 16 if lod == 0 else 8
    for k in range(n):
        a0, a1 = k / n * math.tau, (k + 1) / n * math.tau
        p.tube((0.0, math.cos(a0) * 6.0, 5.0 + math.sin(a0) * 6.0), (0.0, math.cos(a1) * 6.0, 5.0 + math.sin(a1) * 6.0), 0.16, 0.16, 4 if lod == 0 else 3,
               "timber", 0.8, cap=False)
        if lod == 0:
            p.tube((0.0, 0.0, 5.0), (0.0, math.cos(a0) * 6.0, 5.0 + math.sin(a0) * 6.0), 0.07, 0.07, 3, "timber", 0.75, cap=False)
            p.box((0.0, math.cos(a0) * 6.2, 5.0 + math.sin(a0) * 6.2), (0.5, 0.5, 0.5), "rope", 0.85, rot_z=0.0)
    with p.made_of("ashlar"):
        for x in (-0.8, 0.8):
            block(p, x, 0.0, 0.6, 2.0, -0.6, 5.4, "stone", 0.8)
        for k in range(3):
            y = 2.0 + k * 4.0
            block(p, 1.2, y + 2.0, 1.0, 1.0, -0.6, 10.4, "stone", wsh(10.4, 0.6))
        block(p, 1.2, 7.0, 1.4, 10.0, 10.4, 11.2, "stone", 0.85)   # the aqueduct
    water(p, [(0.8, 2.0), (1.6, 2.0), (1.6, 12.0), (0.8, 12.0)], 11.25)
    p.tube((-1.2, 0, 5.0), (1.2, 0, 5.0), 0.25, 0.25, 6 if lod == 0 else 4, "char", 0.6)


def dairy_shed(p, lod):
    # A modern dairy (30 x 14 m): a long open-sided cattle shed under a low steel roof, the milking
    # parlour with its steel tank, a feed silo, a slurry pond. A hundred cows milked by machine.
    with p.made_of("steel"):
        for x in (-15.0, -9.0, -3.0, 3.0, 9.0, 15.0):
            for y in (-7.0, 7.0):
                p.box((x, y, 2.0), (0.3, 0.3, 4.2), "stone", 0.75)
        gable(p, 0, 0, 30.0, 14.0, 4.0, 2.4, over=0.4, slot="thatch")
        cylinder(p, -19.0, 4.0, -0.3, 14.0, 2.2, "daub", n=12 if lod == 0 else 8, cap=False)
        cone(p, -19.0, 4.0, 14.0, 2.2, 1.2, "daub", n=12 if lod == 0 else 8)
        if lod == 0:
            cylinder(p, 19.0, -4.5, 0.3, 2.8, 1.1, "stone", n=10)
    with p.made_of("concrete"):
        block(p, 0, 0, 30.0, 14.0, -0.4, 1.2, "stone", 0.7, top=False)
        block(p, 19.0, 2.0, 8.0, 8.0, -0.4, 3.6, "daub", top=False)
    with p.made_of("steel"):
        gable(p, 19.0, 2.0, 8.0, 8.0, 3.6, 1.4, over=0.3, slot="thatch", ends="daub")
    openings(p, 19.0, 2.0, 8.0, 8.0, [1.2], 1.2, 1.0, 3, sides=(0, 1))
    if lod == 0:
        with p.made_of("mud"):
            p.prism(ring_pts(-6.0, -14.0, 5.0, 12), -0.4, 0.05, "soil", 0.6)
