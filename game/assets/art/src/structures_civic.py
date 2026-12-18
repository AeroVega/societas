# Built From Every Age: where a people rules, worships, trades, heals, teaches and defends itself,
# from an elders' lodge to a capitol, a ring of stones to a cathedral, a palisade to a radar dome.
# A people's faith and wealth show here first: gold where it is rich, glazed tile, lacquer and
# marble where its builders are masters, earth and timber where it is young.
import math

from societas_art import _rect
from structures_kit import (wsh, poly, block, footing, openings, doorway, gable, hip, pent, slab, lathe, dome, vault,
                            cone, cylinder, column, colonnade, steps, crenels, round_crenels, chimney, stack, fence_line,
                            sign, awning, ring_pts)
from structures_work import water, log_pile


# --- Shared parts -----------------------------------------------------------------------------

def curved_roof(p, cx, cy, w, d, z0, rise, over, lift, slot="thatch", top=0.35, cap=True):
    # A roof whose eaves sweep up at the corners (the East's timber halls): the eave ring lifted
    # `lift` at the corners, drawn in to a top `top` of its size at z0 + rise; `cap` closes the top.
    hw, hd = w / 2 + over, d / 2 + over
    tw, td = hw * top, hd * top
    eave = [(-hw, -hd, z0 + lift), (0.0, -hd, z0), (hw, -hd, z0 + lift), (hw, 0.0, z0), (hw, hd, z0 + lift), (0.0, hd, z0),
            (-hw, hd, z0 + lift), (-hw, 0.0, z0)]
    inner = [(-tw, -td), (0.0, -td), (tw, -td), (tw, 0.0), (tw, td), (0.0, td), (-tw, td), (-tw, 0.0)]
    zt = z0 + rise
    for k in range(8):
        a, b = eave[k], eave[(k + 1) % 8]
        ia, ib = inner[k], inner[(k + 1) % 8]
        p.quad((cx + a[0], cy + a[1], a[2]), (cx + b[0], cy + b[1], b[2]), (cx + ib[0], cy + ib[1], zt), (cx + ia[0], cy + ia[1], zt), slot,
               1.0 if k < 2 else (0.95 if k < 4 else (0.9 if k < 6 else 0.86)))
    if cap:
        p.prism([(cx + x, cy + y) for x, y in inner[::2]], zt - 0.05, zt + 0.15, slot, 0.9)
    return zt


def rose(p, cx, y, cz, r, n=12, slot="char"):
    # A round window in a wall facing -y.
    poly(p, [(cx + math.cos(k / n * math.tau) * r, y, cz + math.sin(k / n * math.tau) * r) for k in range(n)], slot, 0.7)


def spire(p, cx, cy, z0, r, h, n=8, slot="thatch"):
    return cone(p, cx, cy, z0, r, h, slot, n=n)


def flag(p, x, y, z_top, slot="cloth", h=1.2, w=1.8):
    p.tube((x, y, 0.0), (x, y, z_top), 0.06, 0.05, 4, "stone", 0.8, cap=False)
    p.quad((x, y, z_top - h), (x + w, y, z_top - h), (x + w, y, z_top - 0.05), (x, y, z_top - 0.05), slot, 0.95, sway=0.5)


def tower(p, lod, cx, cy, r, h, roof="cone", n=10, slot="daub", cap_h=None, crenel=False):
    cylinder(p, cx, cy, -0.4, h, r, slot, n=n, cap=False)
    if crenel:
        round_crenels(p, cx, cy, r + 0.2, h, 0.9, 8 if lod == 0 else 6, slot, lod)
    if roof == "cone":
        cone(p, cx, cy, h, r + 0.4, cap_h or r * 2.2, "thatch", n=n)


# --- Rule ------------------------------------------------------------------------------------

def elders_lodge(p, lod):
    # An earth lodge where the elders meet (14 m across): a great low dome of earth and sod over
    # posts, a long timbered entry, the smoke hole, painted poles before it and log benches.
    n = 14 if lod == 0 else 9
    with p.made_of("turf"):
        dome(p, 0, 0, -0.3, 7.0, "thatch", n=n, rings=4 if lod == 0 else 3, h=4.0)
        vault(p, -10.5, -6.0, 0.0, 1.4, 2.2, 4 if lod == 0 else 3, "thatch", axis="y")
    p.quad((-0.9, -10.55, 0.0), (0.9, -10.55, 0.0), (0.9, -10.55, 1.9), (-0.9, -10.55, 1.9), "char", 0.5)
    p.tube((0, 0, 3.4), (0, 0, 4.2), 0.6, 0.5, 6 if lod == 0 else 4, "timber", 0.7, cap=False)
    for k, x in enumerate((-3.0, 3.0)):
        p.tube((x, -10.5, 0.0), (x, -10.5, 6.0), 0.22, 0.18, 6 if lod == 0 else 4, "paint" if k else "timber", 0.9)
        p.box((x, -10.5, 5.2), (1.6, 0.25, 0.5), "cloth", 0.9)
    if lod == 0:
        for k in range(5):
            a = -math.pi / 2 + (k - 2) * 0.35
            p.tube((math.cos(a) * 9.5 - 1.0, math.sin(a) * 9.5, 0.3), (math.cos(a) * 9.5 + 1.0, math.sin(a) * 9.5, 0.3), 0.25, 0.25, 5, "bark", 0.8)


def mud_palace(p, lod):
    # A ruler's palace of the dry lands (22 x 14 m, 10 m high): mud brick plastered smooth, the front
    # a row of tapering buttresses crowned with pinnacles, beams left jutting to hold the scaffolds
    # for each year's replastering. Earth, raised as high as earth can go.
    W, D, H = 22.0, 14.0, 7.5
    with p.made_of("mud"):
        p.prism([(-W / 2, -D / 2), (W / 2, -D / 2), (W / 2 - 0.6, D / 2), (-W / 2 + 0.6, D / 2)], -0.4, H, "daub", wsh(H), top=True)
        for k in range(7):
            x = -W / 2 + k * W / 6
            hh = H + (3.5 if k in (0, 3, 6) else 1.8)
            p.prism([(x - 0.9, -D / 2 - 1.2), (x + 0.9, -D / 2 - 1.2), (x + 0.6, -D / 2 + 0.2), (x - 0.6, -D / 2 + 0.2)], -0.4, hh, "daub", wsh(hh), top=True)
            cone(p, x, -D / 2 - 0.5, hh, 0.7, 1.6 if k in (0, 3, 6) else 1.0, "daub", n=6 if lod == 0 else 4)
            if lod == 0:
                for z in (2.4, 4.8, 7.2):
                    if z < hh - 0.5:
                        p.box((x, -D / 2 - 1.45, z), (0.14, 0.9, 0.14), "timber", 0.8)
        block(p, 4.0, 2.0, 8.0, 6.0, H, H + 3.0, "daub", 0.85)   # the upper rooms
        slab(p, 4.0, 2.0, 8.0, 6.0, H + 3.0, 0.2, "thatch", parapet=0.6, wall="daub", lod=lod)
    doorway(p, 0, -D / 2 - 1.3, 2.0, 3.0, arch=False)
    openings(p, 0, 0, W, D, [4.4], 0.5, 0.9, 6, sides=(0,), out=0.05, skip={(0, 2), (0, 3)})
    if lod == 0:
        with p.made_of("hide"):
            p.quad((-1.1, -D / 2 - 1.34, 3.0), (1.1, -D / 2 - 1.34, 3.0), (1.1, -D / 2 - 1.34, 3.4), (-1.1, -D / 2 - 1.34, 3.4), "paint", 0.9)


def town_hall(p, lod):
    # A town hall (18 x 10 m): the council chamber over an open market arcade, tall traceried
    # windows, a steep slate roof, a belfry tower with a clock and a copper spire. Where a town
    # governs itself.
    W, D = 18.0, 10.0
    with p.made_of("ashlar"):
        for k in range(6):
            x = -W / 2 + 1.0 + k * (W - 2.0) / 5
            for y in (-D / 2 + 0.5, D / 2 - 0.5):
                block(p, x, y, 1.0, 1.0, -0.4, 4.0, "stone", wsh(4.0, 0.6))
        block(p, 0, 0, W, D, 4.0, 10.0, "daub", wsh(10.0, 0.7, 3.5), top=False)
        block(p, 0, 0, W + 0.3, D + 0.3, 3.8, 4.2, "stone", 0.85)
        block(p, W / 2 + 2.5, 0, 5.0, 5.0, -0.4, 20.0, "daub", wsh(20.0, 0.6))
        crenels(p, W / 2 + 2.5, 0, 5.4, 5.4, 20.0, 0.8, 0.6, "stone", lod)
    p.prism([(a, b) for a, b in _rect(W - 1.6, D - 1.6)], 0.0, 0.1, "stone", 0.6)   # the arcade floor
    with p.made_of("slate"):
        gable(p, 0, 0, W, D, 10.0, 6.0, over=0.4, slot="thatch", ends="daub")
    with p.made_of("verdigris"):
        spire(p, W / 2 + 2.5, 0, 20.5, 2.2, 9.0, n=8 if lod == 0 else 4)
    with p.made_of("glass"):
        openings(p, 0, 0, W, D, [5.4], 1.1, 3.4, 5, 2, sides=(0, 2, 3) if lod == 0 else (0,), slot="char")
    with p.made_of("plaster"):
        rose(p, W / 2 + 2.5, -2.55, 16.5, 1.1, 12 if lod == 0 else 8, "cloth")
    p.box((W / 2 + 2.5, -2.62, 16.6), (0.12, 0.04, 0.9), "char", 0.5)
    p.box((W / 2 + 2.8, -2.62, 16.5), (0.7, 0.04, 0.12), "char", 0.5)
    openings(p, W / 2 + 2.5, 0, 5.0, 5.0, [18.0], 0.8, 1.5, 1, sides=(0, 1, 2) if lod == 0 else (0,), slot="char")
    doorway(p, W / 2 + 2.5, -2.5, 1.6, 2.8, arch=True)


def guildhall(p, lod):
    # A guildhall of the merchants (16 x 12 m): brick with dressed stone dressings, a tall
    # scrolled gable to the square, great windows to light the trading floor, a gilded ship on the
    # gable for the trade that pays for it.
    W, D, H = 16.0, 12.0, 11.0
    with p.made_of("brick"):
        block(p, 0, 0, W, D, -0.4, H, "daub", wsh(H, 0.6), top=False)
        y = -D / 2
        pts = [(-W / 2, H), (-W / 2 + 2.0, H + 2.4), (-W / 2 + 2.0, H + 3.0), (-3.0, H + 5.0), (-2.0, H + 7.4), (2.0, H + 7.4), (3.0, H + 5.0),
               (W / 2 - 2.0, H + 3.0), (W / 2 - 2.0, H + 2.4), (W / 2, H)]
        poly(p, [(x, y, z) for x, z in pts], "daub", 0.88)
        poly(p, [(x, D / 2, z) for x, z in reversed(pts)], "daub", 0.8)
    with p.made_of("slate"):
        gable(p, 0, 0, W - 3.4, D, H + 2.0, 5.4, over=0.0, slot="thatch", across=True)
        for s in (-1, 1):
            p.quad((s * W / 2, -D / 2, H), (s * W / 2, D / 2, H), (s * (W / 2 - 1.8), D / 2, H + 2.1), (s * (W / 2 - 1.8), -D / 2, H + 2.1), "thatch", 0.9)
    with p.made_of("ashlar"):
        block(p, 0, 0, W + 0.2, D + 0.2, -0.4, 1.2, "stone", 0.75, top=False)
        if lod == 0:
            for z in (4.0, 7.6):
                block(p, 0, 0, W + 0.12, D + 0.12, z, z + 0.25, "stone", 0.9, top=False)
            for x in (-W / 2, W / 2):
                block(p, x, -D / 2, 0.6, 0.6, -0.4, H + 0.3, "stone", 0.9)
    with p.made_of("glass"):
        openings(p, 0, 0, W, D, [1.6, 4.7, 8.2], 1.6, 2.4, 4, 3, sides=(0, 1, 3) if lod == 0 else (0,),
                 slot="char")
        openings(p, 0, 0, W, D, [H + 2.6], 1.0, 1.8, 2, sides=(0,), slot="char")
    doorway(p, 0, -D / 2, 2.0, 3.2, arch=True)
    with p.made_of("gold"):
        p.box((0, -D / 2 - 0.1, H + 7.9), (1.6, 0.2, 0.8), "paint", 1.0)
        p.tube((0, -D / 2 - 0.1, H + 7.4), (0, -D / 2 - 0.1, H + 9.2), 0.06, 0.06, 4, "paint", 1.0, cap=False)
        p.tri((0, -D / 2 - 0.1, H + 9.1), (0, -D / 2 - 0.1, H + 8.4), (0.9, -D / 2 - 0.1, H + 8.5), "paint", 1.0, both=True)


def palace(p, lod):
    # A royal palace (44 x 22 m, three storeys): plastered walls in the ruler's colours, a central
    # pavilion under a gilded dome, corner pavilions with gilded cupolas, a parterre garden and a
    # fountain before it, the gates picked out in gold. Wealth meant to be seen from afar.
    W, D, H = 44.0, 16.0, 12.0
    with p.made_of("marble"):
        footing(p, W, D, 0.8, "stone", e=0.4)
        steps(p, 0, -D / 2 - 2.0, 12.0, 4.0, 3, 0.3, 0.6, "stone")
    with p.made_of("plaster"):
        block(p, 0, 0, W, D, -0.3, H, "daub", wsh(H, 0.75), top=False)
        block(p, 0, -1.0, 12.0, 18.0, -0.3, H + 3.0, "daub", wsh(H + 3.0, 0.75), top=False)
        for s in (-1, 1):
            block(p, s * (W / 2 - 3.0), -1.0, 7.0, 18.0, -0.3, H + 2.0, "daub", wsh(H + 2.0, 0.75), top=False)
    with p.made_of("slate"):
        hip(p, 0, 0, W - 14.0, D, H, 3.0, over=0.4, slot="thatch")
        for s in (-1, 1):
            hip(p, s * (W / 2 - 3.0), -1.0, 7.0, 18.0, H + 2.0, 2.4, over=0.3, slot="thatch")
    with p.made_of("marble"):
        slab(p, 0, -1.0, 12.4, 18.4, H + 3.0, 0.4, "thatch", parapet=0.9, wall="stone", lod=lod)
        cylinder(p, 0, -1.0, H + 3.4, H + 7.0, 4.4, "stone", n=16 if lod == 0 else 8, cap=False)
        colonnade(p, -4.5, 4.5, -10.4, 0.8, H - 1.0, 6, 0.45, "stone", lod)
        block(p, 0, -10.0, 11.0, 1.6, H - 1.0, H + 0.3, "stone", 0.9)
    with p.made_of("gold"):
        dome(p, 0, -1.0, H + 7.0, 4.6, "thatch", n=16 if lod == 0 else 8, rings=4 if lod == 0 else 3, h=5.0, tip=2.4)
        for s in (-1, 1):
            dome(p, s * (W / 2 - 3.0), -1.0, H + 4.4, 1.8, "thatch", n=10 if lod == 0 else 6, rings=2, h=2.6, onion=0.25, tip=1.0)
    with p.made_of("glass"):
        openings(p, 0, 0, W, D, [1.8, 5.6, 9.2], 1.3, 2.6, 14, 4, sides=(0, 2) if lod == 0 else (0,), skip={(0, 6), (0, 7)}, slot="char")
    doorway(p, 0, -10.0, 2.4, 4.0, arch=True)
    if lod == 0:
        for s in (-1, 1):
            p.prism([(s * 9.0 + a, -21.0 + b) for a, b in _rect(10.0, 6.0)], 0.0, 0.25, "leaf2", 0.9)   # the parterre beds
            p.prism([(s * 9.0 + a, -21.0 + b) for a, b in _rect(6.0, 2.0)], 0.0, 0.3, "paint", 0.9)
        with p.made_of("marble"):
            cylinder(p, 0, -21.0, -0.2, 0.7, 3.0, "stone", n=12, cap=False)
            p.tube((0, -21.0, 0.5), (0, -21.0, 3.0), 0.3, 0.2, 6, "stone", 0.9)
        water(p, ring_pts(0, -21.0, 2.8, 12), 0.6)
        with p.made_of("gold"):
            for x in (-3.0, 3.0):
                p.box((x, -27.0, 1.6), (0.4, 0.4, 3.2), "paint", 1.0)
            p.box((0, -27.0, 2.2), (5.6, 0.12, 2.2), "paint", 0.9)


def capitol(p, lod):
    # A capitol (50 x 22 m): a marble legislature with a high dome on a colonnaded drum, a
    # pedimented portico of eight columns over broad steps, and a chamber in each wing.
    W, D, H = 50.0, 18.0, 13.0
    n = 16 if lod == 0 else 8
    with p.made_of("marble"):
        footing(p, W, D, 1.4, "stone", e=0.5)
        steps(p, 0, -D / 2 - 4.0, 22.0, 6.0, 4, 0.36, 0.8, "stone")
        block(p, 0, 0, W, D, 0.0, H, "daub", wsh(H, 0.8), top=False)
        slab(p, 0, 0, W + 0.4, D + 0.4, H, 0.5, "thatch", parapet=1.0, wall="stone", lod=lod)
        colonnade(p, -9.5, 9.5, -D / 2 - 3.4, 1.4, H - 0.6, 8, 0.6, "stone", lod)
        block(p, 0, -D / 2 - 2.6, 21.0, 5.6, H - 0.6, H + 0.6, "stone", 0.9)
        poly(p, [(-10.5, -D / 2 - 5.4, H + 0.6), (10.5, -D / 2 - 5.4, H + 0.6), (0, -D / 2 - 5.4, H + 4.0)], "stone", 0.95)
        gable(p, 0, -D / 2 - 2.6, 21.0, 5.6, H + 0.6, 3.4, over=0.1, slot="thatch", across=True)
        cylinder(p, 0, 0, H + 1.5, H + 3.0, 9.5, "stone", n=n)
        cylinder(p, 0, 0, H + 3.0, H + 11.0, 7.4, "daub", n=n, cap=False)
        if lod == 0:
            for k in range(16):
                a = k / 16 * math.tau
                column(p, math.cos(a) * 8.2, math.sin(a) * 8.2, H + 3.0, H + 10.4, 0.36, "stone", 6, capital=False)
            lathe(p, 0, 0, [(8.7, H + 10.4), (8.7, H + 11.2), (7.4, H + 11.2)], n, "stone", 0.9, cap=False)
        dome(p, 0, 0, H + 11.0, 7.4, "thatch", n=n, rings=5 if lod == 0 else 3, h=8.0)
        cylinder(p, 0, 0, H + 18.8, H + 22.0, 1.4, "daub", n=8 if lod == 0 else 4)
        dome(p, 0, 0, H + 22.0, 1.5, "thatch", n=8 if lod == 0 else 4, rings=2)
    with p.made_of("bronze"):
        p.tube((0, 0, H + 23.4), (0, 0, H + 26.0), 0.3, 0.12, 6, "paint", 1.0)
    with p.made_of("glass"):
        openings(p, 0, 0, W, D, [2.4, 7.4], 1.4, 3.2, 14, 4, sides=(0, 1, 2, 3) if lod == 0 else (0,), skip={(0, 5), (0, 6), (0, 7), (0, 8)}, slot="char")
    doorway(p, 0, -D / 2, 3.0, 5.0, arch=True)


def courthouse(p, lod):
    # A county courthouse (20 x 16 m): red brick with a white pedimented portico, tall windows,
    # a hipped roof and a clock cupola. Where the law sits.
    W, D, H = 20.0, 16.0, 9.0
    with p.made_of("brick"):
        footing(p, W, D, 0.9, "stone", e=0.3)
        block(p, 0, 0, W, D, 0.0, H, "daub", wsh(H, 0.65), top=False)
    with p.made_of("slate"):
        hip(p, 0, 0, W, D, H, 4.0, over=0.5, slot="thatch")
    with p.made_of("plaster"):
        colonnade(p, -5.0, 5.0, -D / 2 - 2.6, 0.9, H - 0.4, 4, 0.48, "stone", lod)
        block(p, 0, -D / 2 - 1.4, 11.6, 3.2, H - 0.4, H + 0.4, "stone", 0.9)
        gable(p, 0, -D / 2 - 1.4, 11.6, 3.2, H + 0.4, 2.6, over=0.1, slot="thatch", across=True)
        poly(p, [(-5.8, -D / 2 - 3.0, H + 0.4), (5.8, -D / 2 - 3.0, H + 0.4), (0, -D / 2 - 3.0, H + 3.0)], "stone", 0.95)
        block(p, 0, 0, 3.4, 3.4, H + 3.0, H + 7.0, "stone", 0.9)
        rose(p, 0, -1.72, H + 5.2, 0.9, 10 if lod == 0 else 6, "cloth")
    with p.made_of("verdigris"):
        dome(p, 0, 0, H + 7.0, 1.9, "thatch", n=10 if lod == 0 else 6, rings=3, tip=1.2)
    with p.made_of("glass"):
        openings(p, 0, 0, W, D, [1.6, 5.2], 1.2, 2.6, 6, 5, sides=(0, 1, 2, 3) if lod == 0 else (0,), skip={(0, 2), (0, 3)}, slot="char")
    doorway(p, 0, -D / 2, 2.0, 3.0, arch=True)
    if lod == 0:
        flag(p, -7.0, -D / 2 - 6.0, 10.0)


def civic_centre(p, lod):
    # A modern city hall (34 x 20 m): a slab of offices in glass and concrete raised on columns, the
    # round council chamber under a shallow dome beside it, a paved plaza with a row of flags.
    with p.made_of("concrete"):
        for x in (-12.0, -6.0, 0.0, 6.0, 12.0):
            for y in (-4.0, 4.0):
                block(p, x, y, 0.8, 0.8, -0.3, 5.0, "stone", 0.8)
        block(p, 0, 0, 32.0, 10.0, 5.0, 6.0, "stone", 0.8)
        slab(p, 0, 0, 32.4, 10.4, 26.0, 0.5, "thatch", parapet=1.2, wall="stone", lod=lod)
        cylinder(p, 0, -13.0, -0.4, 7.0, 7.5, "daub", n=16 if lod == 0 else 8, cap=False)
        dome(p, 0, -13.0, 7.0, 7.8, "thatch", n=16 if lod == 0 else 8, rings=3, h=2.6)
        p.prism([(a, b - 9.0) for a, b in _rect(46.0, 34.0)], -0.3, 0.06, "stone", 0.9)
        if lod == 0:
            for k in range(4):
                block(p, -12.0 + k * 8.0, 0, 0.4, 10.0, 6.0, 26.0, "stone", 0.85)
    with p.made_of("glass"):
        block(p, 0, 0, 32.0, 10.0, 6.0, 26.0, "daub", 0.9, top=False)
        block(p, 0, 0, 14.0, 6.0, 0.0, 5.0, "char", 0.75, top=False)
        openings(p, 0, -13.0, 15.0, 15.0, [2.0], 3.0, 3.6, 3, sides=(0,), slot="char", out=0.6)
    if lod == 0:
        with p.made_of("steel"):
            for k in range(5):
                flag(p, -16.0 + k * 3.0, -24.0, 9.0, "cloth" if k % 2 else "paint", 1.0, 1.6)


# --- Faith -----------------------------------------------------------------------------

def standing_stones(p, lod):
    # A great ring of standing stones (24 m across) with three trilithons inside facing the
    # midsummer sunrise, an altar stone and a fire pit. Raised by people who had only rope,
    # timber rollers and time.
    n = 14 if lod == 0 else 10
    rng = p.plan(3)
    for k in range(n):
        a = k / n * math.tau
        h = rng.uniform(3.2, 4.4)
        p.stone((math.cos(a) * 12.0, math.sin(a) * 12.0, h / 2), (0.7, 0.45, h / 2), 10 if lod == 0 else 7, "stone", rng=rng, rot=a,
                floor=0.0, sink=0.3, jitter=0.1)
        if lod == 0 and k % 2 == 0:
            b = (k + 1) / n * math.tau
            p.box((math.cos((a + b) / 2) * 12.0, math.sin((a + b) / 2) * 12.0, h + 0.3), (0.7, 5.8, 0.6), "stone", 0.9,
                  rot_z=(a + b) / 2)
    for k in range(3):
        a = -math.pi / 2 + (k - 1) * 0.9
        cxx, cyy = math.cos(a) * 6.0, math.sin(a) * 6.0
        for s in (-1, 1):
            p.box((cxx + math.cos(a + math.pi / 2) * s * 1.0, cyy + math.sin(a + math.pi / 2) * s * 1.0, 3.0), (0.9, 1.0, 6.2), "stone", 0.82, rot_z=a)
        p.box((cxx, cyy, 6.4), (1.0, 3.4, 0.8), "stone", 0.92, rot_z=a)
    p.box((0, 2.0, 0.3), (3.0, 1.0, 0.7), "stone", 0.8)
    p.prism(ring_pts(0, -1.5, 0.8, 8), -0.2, 0.08, "char", 0.6)


def ziggurat(p, lod):
    # A ziggurat (34 x 26 m): three terraces of mud brick faced with fired brick, a triple stair
    # up the front, the god's house on the summit glazed blue with gilded horns.
    with p.made_of("mud"):
        h = steps(p, 0, 0, 34.0, 26.0, 3, 5.0, 4.0, "daub")
    with p.made_of("brick"):
        p.quad((-2.0, -24.0, 0.0), (2.0, -24.0, 0.0), (2.0, -9.0, 10.0), (-2.0, -9.0, 10.0), "stone", 0.95)
        p.quad((-2.0, -9.0, 10.0), (2.0, -9.0, 10.0), (2.0, -5.0, 15.0), (-2.0, -5.0, 15.0), "stone", 0.95)
        for s in (-1, 1):   # side stairs climbing along the front face to the first terrace
            p.quad((s * 16.0, -15.6, 0.0), (s * 16.0, -13.0, 0.0), (s * 4.0, -13.0, 5.0), (s * 4.0, -15.6, 5.0), "stone", 0.9)
    with p.made_of("glaze"):
        block(p, 0, 0, 8.0, 6.0, h, h + 4.0, "daub", 0.9)
    with p.made_of("gold"):
        for s in (-1, 1):
            p.tube((s * 3.6, -2.6, h + 4.0), (s * 4.2, -2.6, h + 5.6), 0.18, 0.06, 5 if lod == 0 else 3, "paint", 1.0)
    p.quad((-0.8, -3.06, h), (0.8, -3.06, h), (0.8, -3.06, h + 2.6), (-0.8, -3.06, h + 2.6), "char", 0.5)


def step_pyramid(p, lod):
    # A stepped temple pyramid (28 x 28 m, 20 m high): nine terraces of plastered stone, a steep
    # stair up the front between balustrades, a temple on top painted red with a roof comb.
    with p.made_of("ashlar"):
        h = steps(p, 0, 0, 28.0, 28.0, 9 if lod == 0 else 5, 18.0 / (9 if lod == 0 else 5), 1.2 if lod == 0 else 2.2, "daub")
        p.quad((-2.6, -14.6, 0.0), (2.6, -14.6, 0.0), (2.6, -3.4, h + 0.05), (-2.6, -3.4, h + 0.05), "stone", 1.0)
        for s in (-1, 1):
            p.quad((s * 2.6, -14.6, 0.6), (s * 3.3, -14.6, 0.6), (s * 3.3, -3.4, h + 0.6), (s * 2.6, -3.4, h + 0.6), "stone", 0.85)
    with p.made_of("plaster"):
        block(p, 0, 0.5, 7.0, 5.0, h, h + 3.6, "paint", 0.9)
        block(p, 0, 0.5, 7.6, 5.6, h + 3.6, h + 4.2, "daub", 0.9)
        block(p, 0, 1.5, 5.0, 1.0, h + 4.2, h + 8.0, "paint", 0.85)   # the roof comb
    p.quad((-1.0, -2.05, h), (1.0, -2.05, h), (1.0, -2.05, h + 2.6), (-1.0, -2.05, h + 2.6), "char", 0.5)


def columned_temple(p, lod):
    # A temple of the classical age (14 x 26 m): a marble podium, a colonnade on every side, a
    # pediment at each end, a roof of fired tile over the god's chamber.
    W, D, H = 14.0, 26.0, 8.0
    with p.made_of("marble"):
        steps(p, 0, 0, W + 2.4, D + 2.4, 3, 0.4, 0.4, "stone")
        z0 = 1.2
        nx, ny = (6, 11) if lod == 0 else (4, 6)
        for k in range(nx):
            x = -W / 2 + k * W / (nx - 1)
            for y in (-D / 2, D / 2):
                column(p, x, y, z0, z0 + H, 0.55, "stone", 8 if lod == 0 else 4, capital=lod == 0)
        for k in range(1, ny - 1):
            y = -D / 2 + k * D / (ny - 1)
            for x in (-W / 2, W / 2):
                column(p, x, y, z0, z0 + H, 0.55, "stone", 8 if lod == 0 else 4, capital=lod == 0)
        block(p, 0, 1.0, W - 4.0, D - 6.0, z0, z0 + H, "daub", wsh(z0 + H, 0.7, z0), top=False)
        block(p, 0, 0, W + 1.2, D + 1.2, z0 + H, z0 + H + 1.2, "stone", 0.92)
        for y in (-D / 2 - 0.6, D / 2 + 0.6):
            poly(p, [(-W / 2 - 0.6, y, z0 + H + 1.2), (W / 2 + 0.6, y, z0 + H + 1.2), (0, y, z0 + H + 3.6)], "stone", 0.95)
    with p.made_of("tile"):
        gable(p, 0, 0, W + 1.2, D + 1.2, z0 + H + 1.2, 2.4, over=0.3, slot="thatch", across=True)
    p.quad((-1.5, -D / 2 + 2.95, z0), (1.5, -D / 2 + 2.95, z0), (1.5, -D / 2 + 2.95, z0 + 5.5), (-1.5, -D / 2 + 2.95, z0 + 5.5), "char", 0.5)
    if lod == 0:
        with p.made_of("gold"):
            p.blob((0, -D / 2 - 0.6, z0 + H + 3.7), 0.4, 1, "paint", squash=1.2, rough=0.1)


def stupa(p, lod):
    # A stupa (22 m across): a whitewashed dome over relics on stepped square terraces, a gilded
    # spire of stacked parasols, a stone railing round the walk with a gate at each quarter.
    n = 16 if lod == 0 else 8
    with p.made_of("plaster"):
        steps(p, 0, 0, 20.0, 20.0, 2, 1.4, 1.2, "daub")
        cylinder(p, 0, 0, 2.8, 4.0, 7.2, "daub", n=n)
        dome(p, 0, 0, 4.0, 7.0, "thatch", n=n, rings=5 if lod == 0 else 3, h=6.6)
    with p.made_of("gold"):
        block(p, 0, 0, 2.4, 2.4, 10.4, 11.8, "paint", 0.95)
        lathe(p, 0, 0, [(1.0, 11.8), (0.25, 17.0), (0.0, 18.4)], 8 if lod == 0 else 4, "paint")
        for k in range(5 if lod == 0 else 3):
            z = 12.4 + k * 1.0
            r = 1.6 - k * 0.25
            lathe(p, 0, 0, [(r, z), (0.2, z + 0.25)], 8 if lod == 0 else 4, "paint", 1.0, cap=False)
    with p.made_of("sandstone"):
        if lod == 0:
            for k in range(24):
                a = k / 24 * math.tau
                if k % 6 == 3:
                    continue
                p.box((math.cos(a) * 13.5, math.sin(a) * 13.5, 0.9), (0.3, 3.4, 1.8), "stone", 0.85, rot_z=a)
        for k in range(4):
            a = k / 4 * math.tau + math.pi / 4 + math.pi / 4
            x, y = math.cos(a) * 13.5, math.sin(a) * 13.5
            for s in (-1, 1):
                p.box((x + math.cos(a + math.pi / 2) * s * 1.4, y + math.sin(a + math.pi / 2) * s * 1.4, 2.4), (0.45, 0.45, 4.8), "stone", 0.85)
            p.box((x, y, 4.9), (0.5 if abs(math.cos(a)) > 0.5 else 3.8, 3.8 if abs(math.cos(a)) > 0.5 else 0.5, 0.35), "stone", 0.9)
            p.box((x, y, 5.6), (0.5 if abs(math.cos(a)) > 0.5 else 3.4, 3.4 if abs(math.cos(a)) > 0.5 else 0.5, 0.35), "stone", 0.9)


def pagoda(p, lod):
    # A five-storey pagoda (9 m square, 32 m to the finial): lacquered posts, each storey under a
    # roof of glazed tile whose eaves sweep up at the corners, a gilded spire of rings at the top.
    tiers = 5
    z = 0.0
    with p.made_of("ashlar"):
        block(p, 0, 0, 11.0, 11.0, -0.4, 1.0, "stone", 0.8)
    z = 1.0
    for i in range(tiers):
        s = 8.0 - i * 0.9
        h = 4.2 if i == 0 else 3.4
        with p.made_of("lacquer"):
            block(p, 0, 0, s, s, z, z + h, "daub", wsh(z + h, 0.7, z), top=False)
            if lod == 0:
                for sx in (-1, 1):
                    for sy in (-1, 1):
                        p.box((sx * s / 2, sy * s / 2, z + h / 2), (0.4, 0.4, h), "paint", 0.9)
        with p.made_of("plaster"):
            openings(p, 0, 0, s, s, [z + 0.8 if i else z + 0.2], s * 0.35, h * 0.55, 1, sides=(0, 1, 2, 3) if lod == 0 else (0,), slot="cloth")
        with p.made_of("jade"):
            z = curved_roof(p, 0, 0, s, s, z + h - 0.1, 1.2, 1.8 - i * 0.15, 0.9, "thatch", top=0.62 - i * 0.02, cap=True)
    with p.made_of("gold"):
        lathe(p, 0, 0, [(0.5, z), (0.35, z + 6.5), (0.0, z + 7.5)], 6 if lod == 0 else 4, "paint")
        for k in range(7 if lod == 0 else 3):
            lathe(p, 0, 0, [(0.9, z + 1.0 + k * 0.7), (0.4, z + 1.2 + k * 0.7)], 6 if lod == 0 else 4, "paint", 1.0, cap=False)
    p.quad((-1.0, -4.05, 1.0), (1.0, -4.05, 1.0), (1.0, -4.05, 3.6), (-1.0, -4.05, 3.6), "char", 0.5)


def stave_church(p, lod):
    # A stave church of the northern forests: walls of upright staves tarred black, roof upon
    # roof of shingle stepping up to a tower spire, a low gallery round the foot, carved beasts
    # on the gables.
    with p.made_of("logs"):
        block(p, 0, 0, 8.0, 12.0, -0.3, 2.6, "daub", top=False)
    with p.made_of("tar"):
        hip(p, 0, 0, 8.0, 12.0, 2.4, 1.0, over=1.0, slot="thatch")
        block(p, 0, 0.5, 6.0, 9.0, 2.6, 8.0, "daub", wsh(8.0, 0.7, 2.0), top=False)
        gable(p, 0, 0.5, 6.0, 9.0, 8.0, 3.8, over=0.4, slot="thatch", ends="daub", across=True)
        block(p, 0, 0.5, 3.2, 3.2, 11.8, 14.6, "daub", 0.85)
        hip(p, 0, 0.5, 3.2, 3.2, 14.6, 0.6, over=0.6, slot="thatch")
        spire(p, 0, 0.5, 15.2, 1.4, 6.0, n=6 if lod == 0 else 4)
        block(p, 0, 6.0, 3.6, 3.0, -0.3, 6.0, "daub", top=False)
        gable(p, 0, 6.0, 3.6, 3.0, 6.0, 2.6, over=0.3, slot="thatch", ends="daub")
    if lod == 0:
        for y in (-4.0 + 0.5 - 0.4, 5.0 + 0.4):
            for s in (-1, 1):
                p.tube((0.0, y, 11.6), (s * 0.9, y + (0.9 if y > 0 else -0.9), 12.6), 0.12, 0.08, 4, "paint", 0.9)
    doorway(p, 0, -6.0, 1.2, 2.2, arch=True)


def chapel(p, lod):
    # A parish chapel (14 x 7 m): rubble stone, a nave and a lower chancel, a bell-cote on the
    # west gable, pointed windows, slate, and a churchyard of headstones inside a low wall.
    with p.made_of("ashlar"):
        block(p, -1.5, 0, 10.0, 7.0, -0.4, 5.0, "daub", top=False)
        block(p, 5.5, 0, 4.0, 5.4, -0.4, 4.0, "daub", top=False)
        block(p, -6.5, 0, 0.6, 2.4, 9.0, 11.4, "daub", 0.9)
    with p.made_of("slate"):
        gable(p, -1.5, 0, 10.0, 7.0, 5.0, 4.0, over=0.3, slot="thatch", ends="daub")
        gable(p, 5.5, 0, 4.0, 5.4, 4.0, 3.0, over=0.3, slot="thatch", ends="daub")
        gable(p, -6.5, 0, 0.6, 2.4, 11.4, 0.8, over=0.15, slot="thatch")
    p.quad((-6.82, -0.5, 9.6), (-6.82, 0.5, 9.6), (-6.82, 0.5, 10.8), (-6.82, -0.5, 10.8), "char", 0.5)
    with p.made_of("bronze"):
        p.blob((-6.85, 0, 9.9), 0.3, 1, "paint", squash=1.0, rough=0.0)
    with p.made_of("glass"):
        openings(p, -1.5, 0, 10.0, 7.0, [1.6], 0.7, 2.4, 3, sides=(0, 2), slot="char")
        openings(p, 5.5, 0, 4.0, 5.4, [1.4], 1.4, 2.0, 1, sides=(1,), slot="char")
    p.quad((-6.55, -0.6, 0.0), (-6.55, 0.6, 0.0), (-6.55, 0.6, 2.6), (-6.55, -0.6, 2.6), "char", 0.5)
    if lod == 0:
        with p.made_of("ashlar"):
            for k in range(8):
                x, y = -4.0 + (k % 4) * 2.2, -6.0 - (k // 4) * 1.6
                p.box((x, y, 0.4), (0.6, 0.15, 0.8), "stone", 0.85)
            fence_line(p, -8.5, -9.0, 8.0, -9.0, 1, h=0.9, slot="stone", lod=1, post_r=0.2)


def cathedral(p, lod):
    # A cathedral (64 x 34 m): a high nave over lower aisles held by flying buttresses, a transept,
    # a rounded east end, twin west towers with spires, a copper spire over the crossing, a rose
    # window over the great doors. Generations of masons; the tallest thing for a hundred miles.
    L, Wn, Hn = 56.0, 12.0, 22.0
    Wa, Ha = 26.0, 11.0
    x0 = -L / 2
    with p.made_of("ashlar"):
        block(p, 0, 0, L, Wa, -0.4, Ha, "daub", wsh(Ha, 0.6), top=False)
        block(p, 0, 0, L, Wn, Ha, Hn, "daub", wsh(Hn, 0.75, Ha), top=False)
        block(p, 8.0, 0, 12.0, 46.0, -0.4, Hn, "daub", wsh(Hn, 0.6), top=False)   # the transept
        n = 8 if lod == 0 else 4
        apse = [(L / 2 + math.cos(-math.pi / 2 + k * math.pi / n) * Wa / 2, math.sin(-math.pi / 2 + k * math.pi / n) * Wa / 2) for k in range(n + 1)]
        p.prism(apse, -0.4, Ha, "daub", wsh(Ha, 0.6), top=False)
        for s in (-1, 1):   # the west towers
            block(p, x0 - 4.0, s * 8.5, 9.0, 9.0, -0.4, 38.0, "daub", wsh(38.0, 0.6))
            if lod == 0:
                crenels(p, x0 - 4.0, s * 8.5, 9.4, 9.4, 38.0, 1.0, 0.8, "stone", lod)
        block(p, x0 - 4.0, 0, 8.0, 8.0, -0.4, Hn + 2.0, "daub", wsh(Hn, 0.6))
        if lod == 0:   # the flying buttresses
            for k in range(6):
                x = x0 + 5.0 + k * 7.0
                if abs(x - 8.0) < 7.0:
                    continue
                for s in (-1, 1):
                    block(p, x, s * (Wa / 2 + 1.0), 1.2, 2.0, -0.4, Ha + 3.0, "stone", wsh(Ha + 3.0, 0.6))
                    p.quad((x - 0.4, s * (Wa / 2 + 1.0), Ha + 3.0), (x + 0.4, s * (Wa / 2 + 1.0), Ha + 3.0), (x + 0.4, s * Wn / 2, Hn - 2.0),
                           (x - 0.4, s * Wn / 2, Hn - 2.0), "stone", 0.85)
    with p.made_of("slate"):
        for s in (-1, 1):
            p.quad((x0, s * Wa / 2, Ha), (L / 2, s * Wa / 2, Ha), (L / 2, s * Wn / 2, Ha + 3.0), (x0, s * Wn / 2, Ha + 3.0), "thatch", 0.88)
        gable(p, 0, 0, L, Wn, Hn, 8.0, over=0.3, slot="thatch", ends="daub")
        gable(p, 8.0, 0, 12.0, 46.0, Hn, 8.0, over=0.3, slot="thatch", ends="daub", across=True)
        lathe(p, L / 2, 0, [(Wa / 2 + 0.3, Ha), (0.0, Ha + 6.0)], 2 * n, "thatch")
        for s in (-1, 1):
            spire(p, x0 - 4.0, s * 8.5, 38.0, 3.6, 22.0 if lod == 0 else 18.0, n=8 if lod == 0 else 4)
    with p.made_of("verdigris"):
        block(p, 8.0, 0, 6.0, 6.0, Hn + 7.0, Hn + 12.0, "daub", 0.9)
        spire(p, 8.0, 0, Hn + 12.0, 3.2, 20.0, n=8 if lod == 0 else 4)
    with p.made_of("glass"):
        poly(p, [(x0 - 8.05, math.cos(k / 16 * math.tau) * 3.4, 15.0 + math.sin(k / 16 * math.tau) * 3.4) for k in range(16 if lod == 0 else 8)][::-1],
             "char", 0.7)
        openings(p, 0, 0, L, Wa, [2.0], 1.6, 6.0, 7, sides=(0, 2) if lod == 0 else (0,), slot="char", skip={(0, 4), (2, 2)})
        openings(p, 0, 0, L, Wn, [Ha + 3.4], 1.8, 5.4, 8, sides=(0, 2) if lod == 0 else (0,), slot="char")
        openings(p, 8.0, 0, 12.0, 46.0, [6.0], 3.0, 10.0, 1, sides=(0, 2), slot="char")
    p.quad((x0 - 8.55, -2.0, 0.0), (x0 - 8.55, 2.0, 0.0), (x0 - 8.55, 2.0, 7.0), (x0 - 8.55, -2.0, 7.0), "char", 0.5)


def domed_mosque(p, lod):
    # A great domed mosque (30 x 30 m prayer hall): plastered walls, a high dome of blue glazed tile
    # on a windowed drum, half domes and small domes stepping down to the walls, two slender
    # minarets with balconies and gilded finials, an arcaded court with a fountain before it.
    W, H = 30.0, 10.0
    n = 16 if lod == 0 else 8
    with p.made_of("plaster"):
        block(p, 0, 0, W, W, -0.4, H, "daub", wsh(H, 0.75), top=False)
        slab(p, 0, 0, W, W, H, 0.4, "thatch", parapet=0.8, wall="daub", lod=lod)
        cylinder(p, 0, 0, H + 0.4, H + 5.0, 9.0, "daub", n=n, cap=False)
        # The court: arcades on three sides.
        for x, y, w, d in ((0, -W / 2 - 22.0, W, 4.0), (-W / 2 + 2.0, -W / 2 - 11.0, 4.0, 22.0), (W / 2 - 2.0, -W / 2 - 11.0, 4.0, 22.0)):
            block(p, x, y, w, d, -0.4, 5.0, "daub", top=False)
            slab(p, x, y, w, d, 5.0, 0.3, "thatch")
        for s in (-1, 1):   # the minarets
            x, y = s * (W / 2 + 2.0), -W / 2 - 1.0
            cylinder(p, x, y, -0.4, 34.0, 1.4, "daub", n=8 if lod == 0 else 6, cap=False, taper=0.85)
            for z in ((16.0, 28.0) if lod == 0 else (28.0,)):
                lathe(p, x, y, [(1.2, z - 1.0), (2.0, z), (2.0, z + 0.5)], 8 if lod == 0 else 6, "stone", 0.9)
    with p.made_of("glaze"):
        dome(p, 0, 0, H + 5.0, 9.2, "thatch", n=n, rings=5 if lod == 0 else 3, h=10.0)
        for s in (-1, 1):
            for sy in (-1, 1):
                dome(p, s * 10.5, sy * 10.5, H + 0.4, 3.2, "thatch", n=10 if lod == 0 else 6, rings=3 if lod == 0 else 2)
        if lod == 0:
            for k in range(5):
                x = -W / 2 + 3.0 + k * (W - 6.0) / 4
                dome(p, x, -W / 2 - 22.0, 5.3, 1.6, "thatch", n=8, rings=2)
        for s in (-1, 1):
            cone(p, s * (W / 2 + 2.0), -W / 2 - 1.0, 34.0, 1.3, 5.0, "thatch", n=8 if lod == 0 else 6)
        p.quad((-6.0, -W / 2 - 0.1, H - 3.0), (6.0, -W / 2 - 0.1, H - 3.0), (6.0, -W / 2 - 0.1, H + 1.0), (-6.0, -W / 2 - 0.1, H + 1.0), "paint", 0.95)
    with p.made_of("gold"):
        p.tube((0, 0, H + 15.0), (0, 0, H + 18.0), 0.25, 0.05, 6, "paint", 1.0)
        for s in (-1, 1):
            p.tube((s * (W / 2 + 2.0), -W / 2 - 1.0, 39.0), (s * (W / 2 + 2.0), -W / 2 - 1.0, 41.0), 0.16, 0.04, 5, "paint", 1.0)
    with p.made_of("glass"):
        openings(p, 0, 0, 12.6, 12.6, [H + 1.6], 1.0, 2.0, 3, sides=(0, 1, 2, 3) if lod == 0 else (0,), slot="char")
    p.quad((-3.0, -W / 2 - 0.12, 0.0), (3.0, -W / 2 - 0.12, 0.0), (3.0, -W / 2 - 0.12, 6.5), (-3.0, -W / 2 - 0.12, 6.5), "char", 0.5)
    water(p, ring_pts(0, -W / 2 - 10.0, 2.2, 8), 0.5)
    with p.made_of("marble"):
        cylinder(p, 0, -W / 2 - 10.0, -0.3, 0.45, 2.5, "stone", n=8, cap=False)


def onion_church(p, lod):
    # An onion-domed church (18 x 14 m): whitewashed walls, a tall central drum under a gilded
    # onion, four lesser drums with blue onions spangled in the old way, a tent-roofed bell tower.
    with p.made_of("plaster"):
        block(p, 0, 0, 14.0, 14.0, -0.4, 10.0, "daub", wsh(10.0, 0.75), top=False)
        block(p, 0, 0, 14.4, 14.4, 9.8, 10.4, "paint", 0.9, top=False)
        cylinder(p, 0, 0, 10.0, 18.0, 2.6, "daub", n=12 if lod == 0 else 6, cap=False)
        for sx in (-1, 1):
            for sy in (-1, 1):
                cylinder(p, sx * 4.4, sy * 4.4, 10.0, 14.0, 1.6, "daub", n=10 if lod == 0 else 6, cap=False)
        block(p, 0, -11.0, 5.0, 5.0, -0.4, 16.0, "daub", wsh(16.0, 0.7))
        block(p, 0, -11.0, 4.0, 4.0, 16.0, 19.0, "daub", 0.9)
    with p.made_of("verdigris"):
        hip(p, 0, 0, 14.0, 14.0, 10.4, 1.8, over=0.4, slot="thatch")
        cone(p, 0, -11.0, 19.0, 2.6, 8.0, "thatch", n=8 if lod == 0 else 4)
    with p.made_of("gold"):
        dome(p, 0, 0, 18.0, 2.7, "thatch", n=12 if lod == 0 else 6, h=5.0, onion=0.35, tip=2.0)
        dome(p, 0, -11.0, 27.0, 0.7, "paint", n=8 if lod == 0 else 4, h=1.4, onion=0.3, tip=0.8)
    with p.made_of("glaze"):
        for sx in (-1, 1):
            for sy in (-1, 1):
                dome(p, sx * 4.4, sy * 4.4, 14.0, 1.7, "thatch", n=10 if lod == 0 else 6, h=3.4, onion=0.35, tip=1.4)
    with p.made_of("glass"):
        openings(p, 0, 0, 14.0, 14.0, [3.0], 1.0, 2.8, 3, sides=(0, 1, 2, 3) if lod == 0 else (0,), slot="char")
        openings(p, 0, -11.0, 4.0, 4.0, [16.6], 1.4, 1.8, 1, sides=(0, 1, 3) if lod == 0 else (0,), slot="char")
    doorway(p, 0, -13.5, 1.6, 3.0, arch=True)


def golden_temple(p, lod):
    # A golden temple: a two-storey shrine clad in gilded copper above a marble ground storey,
    # standing in a square pool reached by a marble causeway, with gilded kiosks at its corners.
    # The wealth of a whole people offered up.
    water(p, [(a, b) for a, b in _rect(36.0, 36.0)], 0.0)
    with p.made_of("marble"):
        p.prism([(a, b) for a, b in _rect(38.0, 38.0)], -0.4, 0.3, "stone", 0.85, top=False)
        p.prism([(a, b) for a, b in _rect(38.0, 38.0)][::-1], -0.4, 0.3, "stone", 0.7, top=False)
        block(p, 0, -12.0, 3.0, 14.0, -0.2, 0.6, "stone", 0.9)
        block(p, 0, 0, 12.0, 12.0, -0.2, 0.8, "stone", 0.85)
        block(p, 0, 0, 10.0, 10.0, 0.8, 5.0, "daub", wsh(5.0, 0.75))
    with p.made_of("gold"):
        block(p, 0, 0, 9.0, 9.0, 5.0, 9.0, "daub", 0.95, top=False)
        slab(p, 0, 0, 9.6, 9.6, 9.0, 0.3, "thatch", parapet=0.7, wall="paint", lod=lod)
        dome(p, 0, 0, 9.8, 3.6, "thatch", n=12 if lod == 0 else 6, h=5.0, onion=0.2, tip=2.0)
        for sx in (-1, 1):
            for sy in (-1, 1):
                cylinder(p, sx * 4.2, sy * 4.2, 9.3, 10.6, 0.8, "paint", n=6 if lod == 0 else 4, cap=False)
                dome(p, sx * 4.2, sy * 4.2, 10.6, 0.9, "thatch", n=6 if lod == 0 else 4, h=1.4, onion=0.2, tip=0.6)
    with p.made_of("glass"):
        openings(p, 0, 0, 9.0, 9.0, [6.0], 1.2, 2.0, 3, sides=(0, 1, 2, 3) if lod == 0 else (0,), slot="char")
    doorway(p, 0, -5.0, 1.8, 3.0, arch=True)


def modern_church(p, lod):
    # A church of poured concrete: a steep A-frame of two great slabs meeting at the ridge, the
    # front all glass, a free-standing bell tower with a steel cross.
    with p.made_of("concrete"):
        for s in (-1, 1):
            p.quad((s * 9.0, -10.0, 0.0), (s * 9.0, 10.0, 0.0), (0, 10.0, 18.0), (0, -10.0, 18.0), "thatch", 0.95 if s > 0 else 0.85)
        poly(p, [(-9.0, 10.0, 0.0), (9.0, 10.0, 0.0), (0, 10.0, 18.0)], "daub", 0.8)
        block(p, 14.0, -8.0, 2.4, 2.4, -0.4, 26.0, "daub", wsh(26.0, 0.7))
    with p.made_of("glass"):
        poly(p, [(-9.0, -10.0, 0.0), (9.0, -10.0, 0.0), (0, -10.0, 18.0)], "daub", 0.9)
    with p.made_of("steel"):
        p.box((14.0, -8.0, 28.0), (0.3, 0.3, 4.0), "stone", 0.9)
        p.box((14.0, -8.0, 28.8), (2.0, 0.3, 0.3), "stone", 0.9)
    doorway(p, 0, -10.05, 3.0, 3.0)


# --- Trade -------------------------------------------------------------------------------

def market_stalls(p, lod):
    # A market (16 x 12 m): stalls under bright cloth awnings on poles, tables heaped with grain,
    # greens and dyed cloth, baskets and jars between them.
    goods = ("grain", "crop", "paint", "rope", "cloth", "leaf2")
    for i in range(3):
        for j in range(2):
            x, y = -5.5 + i * 5.5, -3.0 + j * 6.0
            for sx in (-1, 1):
                for sy in (-1, 1):
                    p.tube((x + sx * 1.8, y + sy * 1.3, 0.0), (x + sx * 1.8, y + sy * 1.3, 2.4 + (0.3 if sy > 0 else 0.0)), 0.05, 0.05, 3, "timber", 0.75,
                           cap=False)
            p.quad((x - 2.0, y - 1.5, 2.3), (x + 2.0, y - 1.5, 2.3), (x + 2.0, y + 1.5, 2.8), (x - 2.0, y + 1.5, 2.8), "cloth" if (i + j) % 2 else "paint", 0.95,
                   sway=0.25)
            block(p, x, y - 0.6, 3.2, 1.0, 0.0, 0.85, "timber", 0.8)
            for k in range(3 if lod == 0 else 1):
                p.blob((x - 1.0 + k, y - 0.6, 0.9), 0.32, 1, goods[(i * 2 + j + k) % len(goods)], squash=0.6, rough=0.2)
    if lod == 0:
        for k in range(6):
            lathe(p, -7.0 + k * 2.8, -6.5, [(0.25, 0.0), (0.38, 0.4), (0.2, 0.8)], 6, "rope", cap=True)


def trading_post(p, lod):
    # A frontier trading post: a log store with a porch and a painted sign, a palisaded corner, furs
    # hung on a rack, canoes upturned on a frame. Where hunters' pelts meet the traders' iron.
    with p.made_of("logs"):
        block(p, 0, 0, 10.0, 7.0, -0.3, 3.2, "daub", top=False)
        for x, y in ((-5.0, -3.5), (5.0, -3.5), (-5.0, 3.5), (5.0, 3.5)):
            p.box((x, y, 1.5), (0.4, 0.4, 3.4), "timber", 0.8)
    gable(p, 0, 0, 10.0, 7.0, 3.2, 2.4, over=0.5, slot="thatch", ends="daub")
    with p.made_of("boards"):
        block(p, 0, -4.5, 10.0, 2.0, 0.0, 0.35, "timber", 0.8)
        pent(p, 0, -4.6, 10.0, 2.0, 2.6, 3.1, over=0.1, slot="thatch")
        for x in (-4.6, 0.0, 4.6):
            p.box((x, -5.4, 1.5), (0.2, 0.2, 2.8), "timber", 0.8)
        p.box((0, -3.6, 4.4), (4.0, 0.15, 1.0), "paint", 0.95)
    doorway(p, -1.5, -3.5, 1.2, 2.2)
    openings(p, 0, 0, 10.0, 7.0, [1.0], 0.8, 0.8, 3, sides=(0,), skip={(0, 1)})
    with p.made_of("logs"):
        for k in range(14 if lod == 0 else 6):
            t = k / (13 if lod == 0 else 5)
            x, y = (6.5 + t * 6.0, 4.0) if t < 0.5 else (12.5, 4.0 - (t - 0.5) * 2 * 10.0)
            p.tube((x, y, -0.3), (x, y, 3.6), 0.2, 0.15, 4 if lod == 0 else 3, "timber", 0.8)
    with p.made_of("hide"):
        p.tube((-8.5, -2.0, 2.2), (-6.0, -2.0, 2.2), 0.05, 0.05, 3, "timber", 0.8, cap=False)
        for k in range(3):
            x = -8.2 + k * 0.9
            poly(p, [(x, -2.0, 2.2), (x + 0.7, -2.0, 2.2), (x + 0.6, -2.0, 1.0), (x + 0.1, -2.0, 0.9)], "cloth", 0.9)
    if lod == 0:
        with p.made_of("hide"):
            p.blob((-8.0, 4.0, 1.2), 0.5, 1, "cloth", squash=0.5, rough=0.0, stretch=(5.0, 1.0))


def covered_bazaar(p, lod):
    # A covered bazaar (32 x 10 m): a street of shops under a row of small brick domes, each with a
    # light hole, the shop fronts open to the lane, a tall gateway at its head.
    W, D = 32.0, 10.0
    with p.made_of("brick"):
        block(p, 0, 0, W, D, -0.4, 5.0, "daub", top=False)
        slab(p, 0, 0, W, D, 5.0, 0.3, "thatch")
        block(p, -W / 2 - 1.5, 0, 3.0, 12.0, -0.4, 9.0, "daub")
    with p.made_of("plaster"):
        for k in range(8 if lod == 0 else 4):
            x = -W / 2 + (k + 0.5) * W / (8 if lod == 0 else 4)
            dome(p, x, 0, 5.3, 1.9 if lod == 0 else 3.6, "thatch", n=8 if lod == 0 else 6, rings=2, h=1.6 if lod == 0 else 2.2)
    with p.made_of("glaze"):
        p.quad((-W / 2 - 3.05, -2.5, 6.0), (-W / 2 - 3.05, 2.5, 6.0), (-W / 2 - 3.05, 2.5, 8.4), (-W / 2 - 3.05, -2.5, 8.4), "paint", 0.95)
    p.quad((-W / 2 - 3.06, -1.5, 0.0), (-W / 2 - 3.06, 1.5, 0.0), (-W / 2 - 3.06, 1.5, 5.0), (-W / 2 - 3.06, -1.5, 5.0), "char", 0.5)
    openings(p, 0, 0, W, D, [0.0], 2.4, 2.8, 8, sides=(0, 2) if lod == 0 else (0,), slot="char")
    if lod == 0:
        for k in range(8):
            awning(p, -W / 2 + (k + 0.5) * W / 8, -D / 2 - 0.05, 2.6, 3.2, 1.2, 0.5, "cloth" if k % 2 else "paint")


def caravanserai(p, lod):
    # A caravanserai (40 x 40 m): a fortified inn for the caravans on a long-distance road, high
    # blank walls of stone with round corner towers, a monumental gate faced with glazed tile,
    # rooms round an arcaded court with a pool and stabling below.
    S, H = 40.0, 7.0
    with p.made_of("sandstone"):
        for x, y, w, d in ((0, -S / 2 + 3.0, S, 6.0), (0, S / 2 - 3.0, S, 6.0), (-S / 2 + 3.0, 0, 6.0, S - 12.0), (S / 2 - 3.0, 0, 6.0, S - 12.0)):
            block(p, x, y, w, d, -0.4, H, "daub", wsh(H, 0.65), top=False)
            slab(p, x, y, w, d, H, 0.3, "thatch", parapet=0.8, wall="daub", lod=lod)
        for sx in (-1, 1):
            for sy in (-1, 1):
                cylinder(p, sx * S / 2, sy * S / 2, -0.4, H + 1.6, 2.4, "daub", n=10 if lod == 0 else 6)
        block(p, 0, -S / 2 - 0.5, 12.0, 4.0, -0.4, H + 5.0, "daub", wsh(H + 5.0, 0.65))
    with p.made_of("glaze"):
        p.quad((-4.2, -S / 2 - 2.55, 3.0), (4.2, -S / 2 - 2.55, 3.0), (4.2, -S / 2 - 2.55, H + 4.2), (-4.2, -S / 2 - 2.55, H + 4.2), "paint", 0.95)
    p.quad((-2.6, -S / 2 - 2.6, 0.0), (2.6, -S / 2 - 2.6, 0.0), (2.6, -S / 2 - 2.6, 7.0), (-2.6, -S / 2 - 2.6, 7.0), "char", 0.5)
    openings(p, 0, 0, S - 12.0, S - 12.0, [0.0], 2.4, 3.4, 6, sides=(0, 1, 2, 3) if lod == 0 else (2,), slot="char", out=-0.05)
    water(p, [(a, b) for a, b in _rect(8.0, 8.0)], 0.3)
    with p.made_of("ashlar"):
        p.prism([(a, b) for a, b in _rect(9.0, 9.0)], -0.3, 0.4, "stone", 0.85, top=False)


def tavern(p, lod):
    # A coaching inn (16 x 8 m): two storeys of timber framing over a stone ground floor, a hanging
    # sign, a stable range with a hay loft, benches and barrels by the door. Ale, a bed, news.
    with p.made_of("ashlar"):
        block(p, 0, 0, 12.0, 8.0, -0.4, 3.0, "daub", top=False)
    with p.made_of("plaster"):
        block(p, 0, -0.2, 12.0, 8.4, 3.0, 6.0, "daub", wsh(6.0, 0.8, 2.6), top=False)
    if lod == 0:
        for k in range(7):
            p.box((-6.0 + k * 2.0, -4.45, 4.5), (0.2, 0.1, 3.0), "bark", 0.6)
        p.box((0, -4.45, 5.9), (12.2, 0.12, 0.22), "bark", 0.6)
        p.box((0, -4.45, 3.1), (12.2, 0.12, 0.22), "bark", 0.6)
    with p.made_of("tile"):
        gable(p, 0, -0.2, 12.0, 8.4, 6.0, 4.0, over=0.4, slot="thatch", ends="daub")
    chimney(p, -4.0, 1.5, 6.0, 11.0, 0.9, "stone")
    with p.made_of("boards"):
        block(p, 10.0, 1.0, 8.0, 6.0, -0.3, 3.4, "daub", top=False)
    gable(p, 10.0, 1.0, 8.0, 6.0, 3.4, 2.4, over=0.4, slot="thatch", ends="daub")
    openings(p, 10.0, 1.0, 8.0, 6.0, [0.0], 1.6, 2.4, 3, sides=(0,), slot="char")
    openings(p, 0, -0.2, 12.0, 8.4, [3.9], 1.0, 1.3, 4, sides=(0, 2, 3) if lod == 0 else (0,), out=0.06)
    openings(p, 0, 0, 12.0, 8.0, [0.9], 1.2, 1.3, 4, sides=(0,), skip={(0, 1)})
    doorway(p, -1.5, -4.0, 1.2, 2.3)
    sign(p, 1.2, -4.4, 3.2, 1.0, 0.8, "paint")
    if lod == 0:
        with p.made_of("boards"):
            for k in range(3):
                p.tube((3.5 + k * 0.8, -5.0, 0.0), (3.5 + k * 0.8, -5.0, 0.9), 0.35, 0.35, 8, "timber", 0.8)
            block(p, -4.0, -5.2, 2.6, 0.5, 0.4, 0.5, "timber", 0.8)


def teahouse(p, lod):
    # A teahouse of the East (12 x 9 m, two storeys): lacquered posts and rails, paper screens,
    # each storey under a jade-tiled roof sweeping up at the corners, lanterns along the eaves.
    with p.made_of("ashlar"):
        block(p, 0, 0, 13.0, 10.0, -0.4, 0.6, "stone", 0.8)
    with p.made_of("plaster"):
        block(p, 0, 0, 11.0, 8.0, 0.6, 3.6, "daub", wsh(3.6, 0.75, 0.4), top=False)
        block(p, 0, 0, 8.0, 6.0, 4.4, 7.2, "daub", wsh(7.2, 0.75, 4.2), top=False)
    with p.made_of("lacquer"):
        for sx in (-5.5, -1.8, 1.8, 5.5):
            for sy in (-4.0, 4.0):
                p.box((sx, sy, 2.1), (0.35, 0.35, 3.0), "paint", 0.9)
        if lod == 0:
            block(p, 0, 0, 11.3, 8.3, 1.4, 1.55, "paint", 0.9, top=False)
            for sx in (-4.0, 4.0):
                for sy in (-3.0, 3.0):
                    p.box((sx, sy, 5.8), (0.3, 0.3, 2.8), "paint", 0.9)
    with p.made_of("jade"):
        z = curved_roof(p, 0, 0, 11.0, 8.0, 3.5, 1.0, 1.4, 0.7, "thatch", top=0.7)
        curved_roof(p, 0, 0, 8.0, 6.0, 7.1, 2.2, 1.2, 0.8, "thatch", top=0.25)
    openings(p, 0, 0, 11.0, 8.0, [0.9], 2.0, 2.2, 3, 2, sides=(0, 1, 3) if lod == 0 else (0,), slot="cloth")
    doorway(p, 0, -4.0, 1.8, 2.4)
    if lod == 0:
        with p.made_of("lacquer"):
            for k in range(4):
                p.blob((-4.5 + k * 3.0, -5.0, 2.8), 0.28, 1, "char", squash=1.3, rough=0.0)


def bank(p, lod):
    # A bank (18 x 16 m): a temple of money in dressed stone, six columns under a pediment whose
    # name band is gilded, bronze doors, barred windows, a strongroom below. Built to look as if
    # it could never fail.
    W, D, H = 18.0, 16.0, 10.0
    with p.made_of("ashlar"):
        footing(p, W, D, 1.2, "stone", e=0.4)
        steps(p, 0, -D / 2 - 2.0, 14.0, 3.0, 3, 0.4, 0.5, "stone")
        block(p, 0, 0, W, D, 0.0, H, "daub", wsh(H, 0.75), top=False)
        slab(p, 0, 0, W + 0.4, D + 0.4, H, 0.5, "thatch", parapet=0.9, wall="stone", lod=lod)
    with p.made_of("marble"):
        colonnade(p, -6.0, 6.0, -D / 2 - 1.6, 1.2, H - 0.5, 6, 0.55, "stone", lod)
        block(p, 0, -D / 2 - 0.9, 14.0, 2.4, H - 0.5, H + 0.7, "stone", 0.92)
        poly(p, [(-7.0, -D / 2 - 2.12, H + 0.7), (7.0, -D / 2 - 2.12, H + 0.7), (0, -D / 2 - 2.12, H + 3.2)], "stone", 0.95)
        gable(p, 0, -D / 2 - 0.9, 14.0, 2.4, H + 0.7, 2.5, over=0.05, slot="thatch", across=True)
    with p.made_of("gold"):
        p.quad((-5.0, -D / 2 - 2.14, H - 0.2), (5.0, -D / 2 - 2.14, H - 0.2), (5.0, -D / 2 - 2.14, H + 0.5), (-5.0, -D / 2 - 2.14, H + 0.5), "paint", 1.0)
        p.blob((0, -D / 2 - 2.0, H + 3.4), 0.5, 1, "paint", squash=1.0, rough=0.05)
    with p.made_of("bronze"):
        p.quad((-1.4, -D / 2 - 0.05, 1.2), (1.4, -D / 2 - 0.05, 1.2), (1.4, -D / 2 - 0.05, 5.4), (-1.4, -D / 2 - 0.05, 5.4), "paint", 0.85)
    with p.made_of("glass"):
        openings(p, 0, 0, W, D, [2.2, 6.0], 1.3, 2.6, 5, 4, sides=(0, 1, 2, 3) if lod == 0 else (0,), skip={(0, 2), (0, 1), (0, 3)}, slot="char")
    if lod == 0:
        with p.made_of("iron"):
            openings(p, 0, 0, W, D, [2.2, 6.0], 0.08, 2.6, 5, 4, sides=(1, 3), slot="char", out=0.08)


def shopfront_row(p, lod):
    # A street of shops (20 x 10 m, three storeys): brick above, a run of plate-glass shop windows
    # below under striped awnings, each shop's name on a painted fascia.
    W, D, H = 20.0, 10.0, 10.0
    with p.made_of("brick"):
        block(p, 0, 0, W, D, -0.4, H, "daub", wsh(H, 0.65), top=False)
        slab(p, 0, 0, W, D, H, 0.3, "thatch", parapet=1.2, wall="daub", lod=lod)
        for x in (-6.0, 0.0, 6.0):
            chimney(p, x, 3.0, H, H + 2.6, 0.8, "daub")
    with p.made_of("glass"):
        openings(p, 0, 0, W, D, [0.5], 3.4, 2.6, 4, sides=(0,), slot="char")
    with p.made_of("boards"):
        for k in range(4):
            x = -W / 2 + (k + 0.5) * W / 4
            p.box((x, -D / 2 - 0.1, 3.55), (4.6, 0.12, 0.7), "paint" if k % 2 else "cloth", 0.95)
    if lod == 0:
        for k in range(4):
            x = -W / 2 + (k + 0.5) * W / 4
            awning(p, x, -D / 2 - 0.15, 4.4, 3.2, 1.6, 0.6, "cloth" if k % 2 else "paint")
    openings(p, 0, 0, W, D, [4.6, 7.4], 1.1, 1.7, 8, sides=(0, 2) if lod == 0 else (0,))


def market_hall_iron(p, lod):
    # A market hall of iron and glass (36 x 18 m): a glazed barrel vault on iron arches, brick end
    # walls with great arched windows, stalls in rows within. Fresh food for an industrial city.
    with p.made_of("brick"):
        block(p, 0, 0, 36.0, 18.0, -0.4, 4.0, "daub", top=False)
        for x in (-18.0, 18.0):
            arc = [(x, -math.cos(k / 8 * math.pi) * 9.0, 4.0 + math.sin(k / 8 * math.pi) * 8.0) for k in range(9)]
            poly(p, arc, "daub", 0.85)
    with p.made_of("glass"):
        vault(p, -18.0, 18.0, 0.0, 9.0, 8.0, 8 if lod == 0 else 5, "thatch", z0=4.0)
        for x in (-18.06, 18.06):
            arc = [(x, -math.cos(k / 6 * math.pi) * 5.0, 3.0 + math.sin(k / 6 * math.pi) * 6.0) for k in range(7)]
            poly(p, arc if x > 0 else arc[::-1], "char", 0.75)
    with p.made_of("iron"):
        if lod == 0:
            for k in range(7):
                x = -18.0 + k * 6.0
                vault(p, x - 0.12, x + 0.12, 0.0, 9.06, 8.06, 8, "paint", z0=4.0)
    openings(p, 0, 0, 36.0, 18.0, [0.0], 3.0, 3.2, 5, sides=(0, 2) if lod == 0 else (0,), slot="char")


def department_store(p, lod):
    # A department store (30 x 22 m, five storeys): stone and plate glass, a rounded corner
    # rotunda under a copper dome, the store's name in a great painted band, awnings on the street.
    W, D, F = 30.0, 22.0, 4.2
    H = 5 * F
    with p.made_of("ashlar"):
        block(p, 0, 0, W, D, -0.4, H, "daub", wsh(H, 0.75), top=False)
        slab(p, 0, 0, W + 0.4, D + 0.4, H, 0.5, "thatch", parapet=1.0, wall="stone", lod=lod)
        cylinder(p, -W / 2 + 2.0, -D / 2 + 2.0, -0.4, H + 3.0, 4.6, "daub", n=12 if lod == 0 else 6, cap=False)
    with p.made_of("glass"):
        for z in ([F * i + 1.0 for i in range(1, 5)] if lod == 0 else [F * 2 + 1.0]):
            lathe(p, -W / 2 + 2.0, -D / 2 + 2.0, [(4.66, z), (4.66, z + 2.4)], 12 if lod == 0 else 6, "char", 0.7, cap=False)
    with p.made_of("verdigris"):
        dome(p, -W / 2 + 2.0, -D / 2 + 2.0, H + 3.0, 4.8, "thatch", n=12 if lod == 0 else 6, rings=3, tip=2.0)
    with p.made_of("glass"):
        openings(p, 0, 0, W, D, [0.4], 4.2, 3.4, 5, 4, sides=(0, 1), slot="char")
        for z in [F * i + 1.0 for i in range(1, 5)]:
            for s, y in ((0, -D / 2 - 0.04),):
                p.quad((-W / 2 + 5.5, y, z), (W / 2 - 1.0, y, z), (W / 2 - 1.0, y, z + 2.4), (-W / 2 + 5.5, y, z + 2.4), "char", 0.65)
        if lod == 0:
            openings(p, 0, 0, W, D, [F * i + 1.0 for i in range(1, 5)], 2.8, 2.4, 6, 5, sides=(1, 2), slot="char")
    with p.made_of("boards"):
        p.box((3.0, -D / 2 - 0.15, 4.0), (22.0, 0.2, 0.8), "paint", 0.95)
    if lod == 0:
        for k in range(4):
            awning(p, -6.0 + k * 6.0, -D / 2 - 0.2, 5.0, 3.4, 1.8, 0.6, "cloth")


def shopping_centre(p, lod):
    # A shopping centre (60 x 36 m): a long low box of concrete with a glass atrium roof, the
    # anchor stores' signs, and a car park painted in rows.
    with p.made_of("concrete"):
        block(p, 0, 0, 60.0, 36.0, -0.4, 9.0, "daub", wsh(9.0, 0.75), top=False)
        slab(p, 0, 0, 60.4, 36.4, 9.0, 0.4, "thatch", parapet=1.0, wall="daub", lod=lod)
        for x in (-26.0, 26.0):
            block(p, x, -18.6, 10.0, 1.4, 6.0, 11.0, "paint", 0.95)
    with p.made_of("glass"):
        vault(p, -24.0, 24.0, 0.0, 4.0, 3.2, 4 if lod == 0 else 3, "daub", z0=10.0, ends="daub")
        openings(p, 0, 0, 60.0, 36.0, [0.2], 6.0, 4.0, 3, sides=(0,), slot="char")
    with p.made_of("tar"):
        p.prism([(a, b - 36.0) for a, b in _rect(70.0, 30.0)], -0.3, 0.05, "stone", 0.9)
    if lod == 0:
        with p.made_of("plaster"):
            for k in range(12):
                x = -30.0 + k * 5.5
                for y in (-30.0, -42.0):
                    p.quad((x - 0.08, y - 2.5, 0.07), (x + 0.08, y - 2.5, 0.07), (x + 0.08, y + 2.5, 0.07), (x - 0.08, y + 2.5, 0.07), "stone", 1.0)


# --- Care, learning and light ------------------------------------------------------------

def healer_hut(p, lod):
    # A healer's lodge: a small round house of hides, bundles of herbs drying on a rack by it, a
    # painted pole hung with charms, a sweat lodge's low dome and its stones.
    with p.made_of("hide"):
        cone(p, 0, 0, -0.2, 2.6, 4.6, "thatch", n=10 if lod == 0 else 6)
        dome(p, 5.0, 1.0, -0.2, 1.6, "thatch", n=8 if lod == 0 else 6, rings=2, h=1.2)
    p.quad((-0.5, -2.2, 0.0), (0.5, -2.2, 0.0), (0.4, -1.9, 1.5), (-0.4, -1.9, 1.5), "char", 0.5)
    for s in (-1, 1):
        p.tube((s * 0.3, 0.0, 3.8), (s * 0.9, 0.3, 5.6), 0.05, 0.04, 3, "timber", 0.8, cap=False)
    p.tube((-3.4, -1.5, 0.0), (-3.4, -1.5, 5.2), 0.12, 0.1, 5 if lod == 0 else 3, "paint", 0.9)
    for k in range(3):
        p.box((-3.4, -1.5, 3.6 + k * 0.5), (0.5, 0.06, 0.3), "cloth", 0.9, sway=0.3)
    p.tube((-2.5, 2.0, 1.8), (2.0, 3.2, 1.8), 0.04, 0.04, 3, "timber", 0.8, cap=False)
    for k in range(5 if lod == 0 else 2):
        x = -2.2 + k * 0.9
        p.tube((x, 2.0 + 0.27 * (k + 0.3), 1.8), (x, 2.0 + 0.27 * (k + 0.3), 1.0), 0.14, 0.06, 4, "leaf2", 0.9, sway=0.3)
    if lod == 0:
        for k in range(4):
            p.blob((6.5 + 0.3 * k, -0.6, 0.15), 0.22, 1, "stone", squash=0.8, rough=0.2)


def bathhouse(p, lod):
    # Public baths (30 x 20 m): brick halls under barrel vaults, the hot room under a dome with a
    # light hole, the furnace's smoke vents, an open pool before the colonnade.
    with p.made_of("brick"):
        block(p, 0, 4.0, 30.0, 12.0, -0.4, 6.0, "daub", wsh(6.0, 0.65), top=False)
        cylinder(p, 0, 4.0, 6.0, 8.0, 7.0, "daub", n=14 if lod == 0 else 8, cap=False)
        for x in (-10.0, 10.0):
            vault(p, x - 5.0, x + 5.0, 4.0, 6.0, 3.5, 6 if lod == 0 else 4, "thatch", z0=6.0, ends="daub")
        if lod == 0:
            stack(p, 13.0, 9.0, 10.0, 0.6, 0.5, "daub", n=6)
    with p.made_of("verdigris"):
        dome(p, 0, 4.0, 8.0, 7.0, "thatch", n=14 if lod == 0 else 8, rings=4 if lod == 0 else 3, h=5.0)
    with p.made_of("marble"):
        colonnade(p, -13.0, 13.0, -2.6, 0.0, 4.6, 9 if lod == 0 else 5, 0.35, "stone", lod)
        block(p, 0, -2.6, 27.0, 1.0, 4.6, 5.2, "stone", 0.9)
        p.prism([(a, b - 9.0) for a, b in _rect(18.0, 8.0)], -0.3, 0.3, "stone", 0.85, top=False)
    water(p, [(a, b - 9.0) for a, b in _rect(17.2, 7.2)], 0.15)
    with p.made_of("glass"):
        openings(p, 0, 4.0, 30.0, 12.0, [2.0], 1.4, 2.6, 7, sides=(0,), slot="char")


def library(p, lod):
    # A library of the classical age (22 x 14 m): a marble hall of scrolls behind a portico of six
    # columns, a reading room under a small dome, a sundial in the court.
    with p.made_of("marble"):
        footing(p, 22.0, 14.0, 1.0, "stone", e=0.4)
        block(p, 0, 0, 22.0, 14.0, 0.0, 8.0, "daub", wsh(8.0, 0.8), top=False)
        colonnade(p, -6.0, 6.0, -8.6, 1.0, 7.6, 6, 0.45, "stone", lod)
        block(p, 0, -7.8, 13.4, 2.0, 7.6, 8.6, "stone", 0.92)
        poly(p, [(-6.7, -8.82, 8.6), (6.7, -8.82, 8.6), (0, -8.82, 10.6)], "stone", 0.95)
        gable(p, 0, -7.8, 13.4, 2.0, 8.6, 2.0, over=0.05, slot="thatch", across=True)
        cylinder(p, 0, 2.0, 8.0, 10.0, 4.0, "daub", n=12 if lod == 0 else 6, cap=False)
    with p.made_of("tile"):
        hip(p, 0, 0, 22.0, 14.0, 8.0, 2.2, over=0.4, slot="thatch")
        dome(p, 0, 2.0, 10.0, 4.2, "thatch", n=12 if lod == 0 else 6, rings=3)
    p.quad((-1.4, -7.05, 1.0), (1.4, -7.05, 1.0), (1.4, -7.05, 5.0), (-1.4, -7.05, 5.0), "char", 0.5)
    openings(p, 0, 0, 22.0, 14.0, [3.4], 1.0, 3.0, 6, 4, sides=(1, 2, 3) if lod == 0 else (1,), slot="char")
    if lod == 0:
        with p.made_of("bronze"):
            p.tube((0, -14.0, 0.0), (0, -14.0, 1.0), 0.3, 0.25, 6, "stone", 0.9)
            p.tri((0, -14.0, 1.0), (0.7, -14.0, 1.0), (0, -14.0, 1.6), "paint", 0.9, both=True)


def hospice(p, lod):
    # A hospice of a religious order (26 x 22 m): stone ranges round a cloister garth, the long
    # infirmary hall with its beds, the chapel's bell-cote, a walled physic garden of beds.
    with p.made_of("ashlar"):
        for x, y, w, d in ((0, -8.0, 26.0, 6.0), (0, 8.0, 26.0, 6.0), (-10.0, 0, 6.0, 10.0), (10.0, 0, 6.0, 10.0)):
            block(p, x, y, w, d, -0.4, 5.0 if y else 4.0, "daub", top=False)
        block(p, -12.6, -8.0, 0.6, 2.4, 9.0, 11.0, "daub", 0.9)
    with p.made_of("slate"):
        gable(p, 0, -8.0, 26.0, 6.0, 5.0, 3.6, over=0.3, slot="thatch", ends="daub")
        gable(p, 0, 8.0, 26.0, 6.0, 5.0, 3.6, over=0.3, slot="thatch", ends="daub")
        for x in (-10.0, 10.0):
            gable(p, x, 0, 6.0, 10.0, 4.0, 2.6, over=0.3, slot="thatch", across=True)
    p.prism([(a, b) for a, b in _rect(13.6, 9.6)], 0.0, 0.1, "leaf2", 0.85)
    with p.made_of("glass"):
        openings(p, 0, -8.0, 26.0, 6.0, [1.6], 0.9, 2.4, 8, sides=(0,), skip={(0, 3), (0, 4)}, slot="char")
    doorway(p, 0, -11.0, 1.8, 2.8, arch=True)
    with p.made_of("bronze"):
        p.blob((-12.9, -8.0, 9.7), 0.3, 1, "paint", squash=1.0, rough=0.0)
    if lod == 0:
        for k in range(6):
            p.prism([(16.0 + (k % 2) * 3.0 + a, -6.0 + (k // 2) * 3.0 + b) for a, b in _rect(2.4, 2.0)], 0.0, 0.25, "crop" if k % 2 else "leaf2", 0.9)
        fence_line(p, 14.0, -8.0, 22.0, -8.0, 1, h=1.0, slot="stone", lod=1, post_r=0.2)


def academy(p, lod):
    # A college (30 x 30 m): ranges of dressed stone round a quadrangle, a gate tower with turrets
    # at the front, the hall's tall windows, the library's slate roof. Learning given a home.
    S = 30.0
    with p.made_of("ashlar"):
        for x, y, w, d in ((0, -S / 2 + 3.0, S, 6.0), (0, S / 2 - 3.0, S, 6.0), (-S / 2 + 3.0, 0, 6.0, S - 12.0), (S / 2 - 3.0, 0, 6.0, S - 12.0)):
            block(p, x, y, w, d, -0.4, 7.0, "daub", wsh(7.0, 0.65), top=False)
        block(p, 0, -S / 2 + 3.0, 8.0, 8.0, -0.4, 16.0, "daub", wsh(16.0, 0.65))
        crenels(p, 0, -S / 2 + 3.0, 8.2, 8.2, 16.0, 0.9, 0.7, "stone", lod)
        for sx in (-1, 1):
            cylinder(p, sx * 4.0, -S / 2 - 1.0, -0.4, 18.5, 1.1, "daub", n=8 if lod == 0 else 4, cap=False)
            cone(p, sx * 4.0, -S / 2 - 1.0, 18.5, 1.3, 2.6, "stone", n=8 if lod == 0 else 4)
    with p.made_of("slate"):
        for x, y, w, d, ac in ((0, -S / 2 + 3.0, S, 6.0, False), (0, S / 2 - 3.0, S, 6.0, False), (-S / 2 + 3.0, 0, 6.0, S - 12.0, True),
                               (S / 2 - 3.0, 0, 6.0, S - 12.0, True)):
            gable(p, x, y, w, d, 7.0, 3.6, over=0.3, slot="thatch", across=ac)
    p.prism([(a, b) for a, b in _rect(S - 12.4, S - 12.4)], 0.0, 0.08, "leaf2", 0.9)
    with p.made_of("glass"):
        openings(p, 0, 0, S, S, [1.4, 4.4], 0.9, 1.8, 9, 9, sides=(0, 1, 2, 3) if lod == 0 else (0,), skip={(0, 4)}, slot="char")
        openings(p, 0, S / 2 - 3.0, S - 4.0, 6.0, [2.0], 1.2, 4.0, 6, sides=(0,), slot="char")
    p.quad((-1.6, -S / 2 - 1.05, 0.0), (1.6, -S / 2 - 1.05, 0.0), (1.6, -S / 2 - 1.05, 4.0), (-1.6, -S / 2 - 1.05, 4.0), "char", 0.5)


def observatory(p, lod):
    # An observatory: a round stone tower under a turning dome of iron with its shutter open to the
    # sky, the astronomers' house beside it, a meridian line in the paving.
    with p.made_of("ashlar"):
        cylinder(p, 0, 0, -0.4, 12.0, 4.0, "daub", n=14 if lod == 0 else 8, cap=False)
        block(p, 7.5, 0, 8.0, 7.0, -0.4, 6.0, "daub", top=False)
    with p.made_of("slate"):
        hip(p, 7.5, 0, 8.0, 7.0, 6.0, 2.4, over=0.4, slot="thatch")
    with p.made_of("steel"):
        dome(p, 0, 0, 12.0, 4.2, "thatch", n=14 if lod == 0 else 8, rings=4 if lod == 0 else 3)
    p.quad((-0.6, -3.0, 13.2), (0.6, -3.0, 13.2), (0.6, -0.5, 16.1), (-0.6, -0.5, 16.1), "char", 0.5)
    with p.made_of("bronze"):
        p.tube((0, -1.2, 13.6), (0, -3.2, 15.4), 0.3, 0.26, 6 if lod == 0 else 4, "paint", 0.9)
    with p.made_of("glass"):
        openings(p, 0, 0, 7.6, 7.6, [3.0, 7.4], 0.8, 1.6, 1, sides=(0, 3) if lod == 0 else (0,), slot="char", out=0.1)
        openings(p, 7.5, 0, 8.0, 7.0, [1.4], 1.0, 1.6, 3, sides=(0,), slot="char")
    doorway(p, 0, -3.98, 1.2, 2.4, arch=True)


def lighthouse(p, lod):
    # A lighthouse (36 m): a tapering tower banded red and white, a gallery and a glazed lantern
    # with a copper cupola, the keepers' cottage at its foot. Its light kept the ships off the rocks.
    n = 12 if lod == 0 else 8
    for k in range(6 if lod == 0 else 3):
        z0, z1 = k * 30.0 / (6 if lod == 0 else 3), (k + 1) * 30.0 / (6 if lod == 0 else 3)
        r0, r1 = 4.0 - z0 * 0.06, 4.0 - z1 * 0.06
        with p.made_of("plaster" if k % 2 == 0 else "lacquer"):
            lathe(p, 0, 0, [(r0, z0 - (0.4 if k == 0 else 0.0)), (r1, z1)], n, "daub", wsh(30.0, 0.7), cap=False)
    with p.made_of("steel"):
        lathe(p, 0, 0, [(2.3, 30.0), (3.2, 30.2), (3.2, 30.5)], n, "stone", 0.85)
        if lod == 0:
            lathe(p, 0, 0, [(3.15, 30.5), (3.15, 31.4)], n, "char", 0.6, cap=False)
    with p.made_of("glass"):
        cylinder(p, 0, 0, 30.5, 33.5, 1.9, "char", n=8 if lod == 0 else 6, cap=False)
    with p.made_of("verdigris"):
        dome(p, 0, 0, 33.5, 2.1, "thatch", n=8 if lod == 0 else 6, rings=2, tip=1.0)
    with p.made_of("plaster"):
        block(p, 7.0, 2.0, 7.0, 5.0, -0.4, 3.0, "daub", top=False)
    with p.made_of("slate"):
        gable(p, 7.0, 2.0, 7.0, 5.0, 3.0, 2.0, over=0.3, slot="thatch", ends="daub")
    doorway(p, 0, -3.95, 1.1, 2.2)
    openings(p, 7.0, 2.0, 7.0, 5.0, [1.0], 0.8, 1.0, 2, sides=(0,))


def schoolhouse(p, lod):
    # A schoolhouse (10 x 7 m): one room of painted boards for every child in the village, tall
    # windows for light, a bell in a cupola, a porch, a flag and a swing in the yard.
    with p.made_of("boards"):
        block(p, 0, 0, 10.0, 7.0, -0.3, 3.8, "daub", top=False)
        block(p, 0, -4.2, 2.6, 1.6, -0.3, 3.0, "daub", top=False)
        block(p, 0, 1.0, 1.4, 1.4, 6.0, 7.6, "paint", 0.9)
    with p.made_of("tar"):
        gable(p, 0, 0, 10.0, 7.0, 3.8, 2.6, over=0.4, slot="thatch", ends="daub", across=True)
        gable(p, 0, -4.2, 2.6, 1.6, 3.0, 1.0, over=0.2, slot="thatch", ends="daub", across=True)
        cone(p, 0, 1.0, 7.6, 1.2, 1.4, "thatch", n=4)
    with p.made_of("glass"):
        openings(p, 0, 0, 10.0, 7.0, [1.0], 1.0, 2.0, 3, 3, sides=(1, 3), slot="char")
    doorway(p, 0, -5.0, 1.0, 2.2)
    if lod == 0:
        with p.made_of("bronze"):
            p.blob((0, 1.0, 6.6), 0.3, 1, "paint", squash=1.0, rough=0.0)
        flag(p, -6.5, -6.0, 7.5)
        p.tube((5.0, -6.0, 0.0), (5.0, -6.0, 2.6), 0.07, 0.07, 3, "timber", 0.8, cap=False)
        p.tube((7.0, -6.0, 0.0), (7.0, -6.0, 2.6), 0.07, 0.07, 3, "timber", 0.8, cap=False)
        p.tube((5.0, -6.0, 2.6), (7.0, -6.0, 2.6), 0.06, 0.06, 3, "timber", 0.8, cap=False)
        p.box((6.0, -6.0, 0.6), (0.7, 0.3, 0.06), "paint", 0.9)


def hospital(p, lod):
    # A hospital of the age of steam (44 x 30 m): brick pavilions with rows of tall windows for air
    # and light, joined by a corridor to the administration block under a clock cupola; a flag
    # bearing the healer's mark.
    with p.made_of("brick"):
        block(p, 0, -8.0, 16.0, 10.0, -0.4, 12.0, "daub", wsh(12.0, 0.65), top=False)
        for x in (-15.0, 15.0):
            block(p, x, 4.0, 8.0, 26.0, -0.4, 8.0, "daub", wsh(8.0, 0.65), top=False)
        block(p, 0, 4.0, 22.0, 3.0, -0.4, 4.0, "daub", top=False)
    with p.made_of("slate"):
        hip(p, 0, -8.0, 16.0, 10.0, 12.0, 3.4, over=0.4, slot="thatch")
        for x in (-15.0, 15.0):
            hip(p, x, 4.0, 8.0, 26.0, 8.0, 2.6, over=0.4, slot="thatch")
        slab(p, 0, 4.0, 22.0, 3.0, 4.0, 0.3, "thatch")
    with p.made_of("plaster"):
        cylinder(p, 0, -8.0, 15.0, 18.0, 1.6, "daub", n=8 if lod == 0 else 4, cap=False)
    with p.made_of("verdigris"):
        dome(p, 0, -8.0, 18.0, 1.8, "thatch", n=8 if lod == 0 else 4, rings=2, tip=1.0)
    with p.made_of("glass"):
        openings(p, 0, -8.0, 16.0, 10.0, [1.4, 5.0, 8.6], 1.2, 2.4, 5, sides=(0,), skip={(0, 2)}, slot="char")
        for x in (-15.0, 15.0):
            openings(p, x, 4.0, 8.0, 26.0, [1.4, 4.8], 1.1, 2.4, 2, 7, sides=(1, 3) if lod == 0 else (1,), slot="char")
    doorway(p, 0, -13.0, 2.2, 3.0, arch=True)
    with p.made_of("plaster"):
        flag(p, 9.0, -16.0, 12.0, "cloth", 1.6, 2.4)
        p.quad((9.85, -16.02, 10.75), (10.25, -16.02, 10.75), (10.25, -16.02, 11.85), (9.85, -16.02, 11.85), "paint", 1.0)
        p.quad((9.5, -16.02, 11.1), (10.6, -16.02, 11.1), (10.6, -16.02, 11.5), (9.5, -16.02, 11.5), "paint", 1.0)


def modern_hospital(p, lod):
    # A modern hospital: a slab of wards eight storeys high in concrete and glass on a wide podium
    # of theatres and clinics, a covered ambulance bay, a helicopter pad marked on the roof.
    with p.made_of("concrete"):
        block(p, 0, 0, 50.0, 30.0, -0.4, 8.0, "daub", wsh(8.0, 0.7), top=False)
        slab(p, 0, 0, 50.4, 30.4, 8.0, 0.4, "thatch", parapet=0.8, wall="daub", lod=lod)
        block(p, 4.0, 4.0, 36.0, 14.0, 8.0, 34.0, "daub", wsh(34.0, 0.8, 7.0), top=False)
        slab(p, 4.0, 4.0, 36.4, 14.4, 34.0, 0.4, "thatch", parapet=0.8, wall="daub", lod=lod)
        for x in (-12.0, -6.0):
            p.box((x, -17.0, 2.2), (0.5, 0.5, 4.4), "stone", 0.8)
        slab(p, -9.0, -16.0, 14.0, 6.0, 4.4, 0.3, "thatch")
    with p.made_of("glass"):
        for i in range(8 if lod == 0 else 4):
            z = 9.2 + i * (3.2 if lod == 0 else 6.4)
            p.quad((-13.6, -3.05, z), (21.6, -3.05, z), (21.6, -3.05, z + 1.8), (-13.6, -3.05, z + 1.8), "char", 0.6)
        openings(p, 0, 0, 50.0, 30.0, [1.0], 6.0, 3.6, 5, sides=(0,), slot="char")
    with p.made_of("plaster"):
        p.prism(ring_pts(4.0, 4.0, 5.0, 12 if lod == 0 else 6), 34.4, 34.55, "paint", 1.0)
        p.quad((2.6, 2.0, 34.6), (3.2, 2.0, 34.6), (3.2, 6.0, 34.6), (2.6, 6.0, 34.6), "daub", 1.0)
        p.quad((4.8, 2.0, 34.6), (5.4, 2.0, 34.6), (5.4, 6.0, 34.6), (4.8, 6.0, 34.6), "daub", 1.0)
        p.quad((3.2, 3.7, 34.6), (4.8, 3.7, 34.6), (4.8, 4.3, 34.6), (3.2, 4.3, 34.6), "daub", 1.0)


def school_modern(p, lod):
    # A modern school: low wings of concrete and glass round a hall, a playground with its lines,
    # a sports field beside it.
    with p.made_of("concrete"):
        block(p, 0, 0, 40.0, 12.0, -0.4, 7.0, "daub", wsh(7.0, 0.75), top=False)
        slab(p, 0, 0, 40.4, 12.4, 7.0, 0.3, "thatch", parapet=0.5, wall="daub", lod=lod)
        block(p, 14.0, 14.0, 12.0, 16.0, -0.4, 9.0, "daub", top=False)
        slab(p, 14.0, 14.0, 12.4, 16.4, 9.0, 0.3, "thatch")
    with p.made_of("glass"):
        for z in (1.0, 4.4):
            p.quad((-19.5, -6.05, z), (19.5, -6.05, z), (19.5, -6.05, z + 2.0), (-19.5, -6.05, z + 2.0), "char", 0.6)
    with p.made_of("tar"):
        p.prism([(a - 8.0, b + 16.0) for a, b in _rect(20.0, 16.0)], -0.3, 0.05, "stone", 0.9)
    p.prism([(a - 8.0, b - 22.0) for a, b in _rect(34.0, 18.0)], -0.3, 0.04, "leaf2", 0.95)
    if lod == 0:
        with p.made_of("plaster"):
            p.prism(ring_pts(-8.0, 16.0, 3.0, 12), 0.05, 0.08, "stone", 1.0)
            p.prism(ring_pts(-8.0, -22.0, 3.0, 12), 0.04, 0.07, "stone", 1.0)
            p.quad((-8.1, -31.0, 0.07), (-7.9, -31.0, 0.07), (-7.9, -13.0, 0.07), (-8.1, -13.0, 0.07), "stone", 1.0)


# --- Defence -----------------------------------------------------------------------------

def palisade_ring(p, lod, cx, cy, r, h, n, gap=None):
    for k in range(n):
        a = k / n * math.tau
        if gap is not None and abs(math.atan2(math.sin(a - gap), math.cos(a - gap))) < 0.16:
            continue
        p.tube((cx + math.cos(a) * r, cy + math.sin(a) * r, -0.3), (cx + math.cos(a) * r, cy + math.sin(a) * r, h), 0.18, 0.12, 4 if lod == 0 else 3,
               "timber", wsh(h, 0.6))


def ring_fort(p, lod):
    # A ring fort (34 m across): a ditch and a bank of earth crowned with a palisade, a timber gate,
    # a roundhouse and a granary inside. Where a clan held out against raiders.
    n = 18 if lod == 0 else 10
    with p.made_of("turf"):
        lathe(p, 0, 0, [(17.0, -0.6), (15.5, 2.0), (13.5, 2.4), (12.5, 0.6)], n, "soil", cap=False)
    with p.made_of("mud"):
        lathe(p, 0, 0, [(19.5, 0.0), (18.2, -0.8), (17.0, -0.6)], n, "soil", cap=False)
    palisade_ring(p, lod, 0, 0, 14.5, 4.4, 40 if lod == 0 else 16, gap=-math.pi / 2)
    for s in (-1, 1):
        p.box((s * 2.0, -14.6, 3.0), (0.6, 0.6, 6.0), "timber", 0.8)
    p.box((0, -14.6, 5.8), (4.6, 0.6, 0.5), "timber", 0.8)
    with p.made_of("reed"):
        cone(p, 0, 2.0, 2.0, 5.0, 5.0, "thatch", n=10 if lod == 0 else 6)
    cylinder(p, 0, 2.0, -0.3, 2.0, 4.4, "daub", n=10 if lod == 0 else 6, cap=False)
    doorway(p, 0, -2.4, 1.1, 1.8)


def watchtower(p, lod):
    # A timber watchtower (12 m): four leaning posts braced in X, a fighting platform with a
    # parapet of planks, a pyramid roof, a ladder, a beacon basket ready to fire.
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.tube((sx * 2.2, sy * 2.2, -0.3), (sx * 1.5, sy * 1.5, 9.0), 0.2, 0.16, 4 if lod == 0 else 3, "timber", 0.75)
    if lod == 0:
        for z0, z1 in ((0.5, 4.5), (4.5, 8.5)):
            for s in (-1, 1):
                f0, f1 = 2.2 - z0 * 0.08, 2.2 - z1 * 0.08
                p.tube((-f0, s * f0, z0), (f1, s * f1, z1), 0.08, 0.08, 3, "timber", 0.7, cap=False)
                p.tube((s * f0, -f0, z0), (s * f1, f1, z1), 0.08, 0.08, 3, "timber", 0.7, cap=False)
    with p.made_of("boards"):
        block(p, 0, 0, 4.2, 4.2, 9.0, 9.3, "timber", 0.85)
        p.prism([(a, b) for a, b in _rect(4.2, 4.2)], 9.3, 10.4, "daub", 0.85, top=False)
    hip(p, 0, 0, 3.6, 3.6, 11.8, 1.8, over=0.4, slot="thatch")
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.tube((sx * 1.9, sy * 1.9, 10.4), (sx * 1.9, sy * 1.9, 11.8), 0.08, 0.08, 3, "timber", 0.75, cap=False)
    for s in (-0.3, 0.3):
        p.tube((s, -2.6, -0.2), (s, -1.9, 9.0), 0.05, 0.05, 3, "timber", 0.75, cap=False)
    if lod == 0:
        p.tube((2.8, 0, 10.4), (2.8, 0, 11.2), 0.35, 0.45, 6, "char", 0.7)


def motte_bailey(p, lod):
    # A motte and bailey: an earth mound with a timber tower inside a palisade on its top, a bailey
    # yard below it ringed by its own palisade, a hall and stables in the bailey, a bridge between.
    n = 14 if lod == 0 else 8
    with p.made_of("turf"):
        lathe(p, 0, 8.0, [(11.0, -0.5), (8.0, 4.0), (5.0, 8.0), (4.5, 8.2), (0.0, 8.2)], n, "soil", cap=False)
    palisade_ring(p, lod, 0, 8.0, 4.6, 10.8, 22 if lod == 0 else 10)
    with p.made_of("boards"):
        block(p, 0, 8.0, 4.0, 4.0, 8.0, 15.0, "daub", wsh(15.0, 0.7, 7.5))
    hip(p, 0, 8.0, 4.0, 4.0, 15.0, 2.2, over=0.5, slot="thatch")
    palisade_ring(p, lod, 0, -12.0, 13.0, 3.6, 34 if lod == 0 else 14, gap=-math.pi / 2)
    with p.made_of("boards"):
        block(p, -4.0, -12.0, 10.0, 5.0, -0.3, 3.0, "daub", top=False)
        p.quad((-0.8, -3.0, 0.4), (0.8, -3.0, 0.4), (0.8, 4.0, 8.2), (-0.8, 4.0, 8.2), "timber", 0.85)
    gable(p, -4.0, -12.0, 10.0, 5.0, 3.0, 2.6, over=0.4, slot="thatch", ends="daub")
    doorway(p, -4.0, -14.5, 1.2, 2.0)


def stone_keep(p, lod):
    # A stone keep (14 x 14 m, 22 m): walls metres thick, corner turrets, battlements, slit windows
    # high up, the door reached by a forebuilding stair at first-floor height.
    with p.made_of("ashlar"):
        block(p, 0, 0, 14.0, 14.0, -0.4, 20.0, "daub", wsh(20.0, 0.6))
        crenels(p, 0, 0, 14.4, 14.4, 20.0, 1.2, 0.9, "stone", lod)
        for sx in (-1, 1):
            for sy in (-1, 1):
                block(p, sx * 6.6, sy * 6.6, 2.8, 2.8, -0.4, 23.0, "daub", wsh(23.0, 0.6))
                if lod == 0:
                    crenels(p, sx * 6.6, sy * 6.6, 3.0, 3.0, 23.0, 0.9, 0.5, "stone", lod)
        block(p, 3.0, -9.0, 6.0, 4.0, -0.4, 7.0, "daub", wsh(7.0, 0.6))
        p.quad((-1.0, -11.2, 0.0), (1.0, -11.2, 0.0), (1.0, -7.2, 5.0), (-1.0, -7.2, 5.0), "stone", 0.9)
    openings(p, 0, 0, 14.0, 14.0, [9.0, 14.0], 0.35, 1.6, 3, sides=(0, 1, 2, 3) if lod == 0 else (0,), slot="char")
    p.quad((-0.8, -7.05, 5.0), (0.8, -7.05, 5.0), (0.8, -7.05, 7.4), (-0.8, -7.05, 7.4), "char", 0.5)
    if lod == 0:
        flag(p, 0, 0, 27.0, "paint")


def castle(p, lod):
    # A castle (48 x 48 m): a curtain wall with a wall walk and battlements, round towers at the
    # corners under conical slate roofs, a twin-towered gatehouse, the great keep and a hall
    # within. Built to be held by few against many.
    S, H = 48.0, 10.0
    n = 10 if lod == 0 else 6
    with p.made_of("ashlar"):
        for x, y, w, d in ((0, -S / 2, S, 2.6), (0, S / 2, S, 2.6), (-S / 2, 0, 2.6, S), (S / 2, 0, 2.6, S)):
            block(p, x, y, w, d, -0.4, H, "daub", wsh(H, 0.6))
        crenels(p, 0, 0, S + 2.8, S + 2.8, H, 1.0, 1.0, "stone", lod, gap=1.2)   # on the outer face only
        for sx in (-1, 1):
            for sy in (-1, 1):
                tower(p, lod, sx * S / 2, sy * S / 2, 4.4, H + 6.0, "none", n, "daub", crenel=lod == 0)
        for sx in (-1, 1):
            tower(p, lod, sx * 5.0, -S / 2 - 1.0, 3.6, H + 5.0, "none", n, "daub", crenel=lod == 0)
        block(p, 0, -S / 2 - 1.0, 6.4, 6.0, -0.4, H + 3.0, "daub", wsh(H + 3.0, 0.6))
        crenels(p, 0, -S / 2 - 1.0, 6.6, 6.2, H + 3.0, 1.0, 0.7, "stone", lod)
        block(p, 6.0, 8.0, 14.0, 14.0, -0.4, 24.0, "daub", wsh(24.0, 0.6))
        crenels(p, 6.0, 8.0, 14.4, 14.4, 24.0, 1.2, 0.9, "stone", lod)
        block(p, -10.0, 6.0, 14.0, 8.0, -0.4, 7.0, "daub", top=False)
    with p.made_of("slate"):
        for sx in (-1, 1):
            for sy in (-1, 1):
                cone(p, sx * S / 2, sy * S / 2, H + 6.6 if lod == 0 else H + 6.0, 4.9, 7.0, "thatch", n=n)
            cone(p, sx * 5.0, -S / 2 - 1.0, H + 5.6 if lod == 0 else H + 5.0, 4.0, 6.0, "thatch", n=n)
        gable(p, -10.0, 6.0, 14.0, 8.0, 7.0, 4.0, over=0.3, slot="thatch", ends="daub")
    p.quad((-2.0, -S / 2 - 4.05, 0.0), (2.0, -S / 2 - 4.05, 0.0), (2.0, -S / 2 - 4.05, 5.6), (-2.0, -S / 2 - 4.05, 5.6), "char", 0.5)
    openings(p, 6.0, 8.0, 14.0, 14.0, [12.0, 18.0], 0.5, 1.8, 3, sides=(0, 1, 2, 3) if lod == 0 else (0,), slot="char")
    if lod == 0:
        flag(p, 6.0, 8.0, 30.0, "paint", 1.6, 2.6)


def star_fort(p, lod):
    # A star fort (90 m across): low, thick ramparts of earth faced with brick, angled into five
    # bastions so cannon can sweep every face, a ditch round them, a gate, barracks and a powder
    # magazine within. The answer to the cannon that broke the castles.
    n = 5
    R, r = 45.0, 28.0
    outer = []
    for k in range(n):
        a = -math.pi / 2 + k / n * math.tau
        b = a + math.pi / n
        outer.append((math.cos(a) * R, math.sin(a) * R))
        outer.append((math.cos(b) * r, math.sin(b) * r))
    inner = [(x * 0.82, y * 0.82) for x, y in outer]
    with p.made_of("brick"):
        p.prism(outer, -0.6, 5.0, "daub", wsh(5.0, 0.6), top=False)
    with p.made_of("turf"):
        m = len(outer)
        for i in range(m):
            a, b = outer[i], outer[(i + 1) % m]
            ia, ib = inner[i], inner[(i + 1) % m]
            p.quad((a[0], a[1], 5.0), (b[0], b[1], 5.0), (ib[0], ib[1], 5.6), (ia[0], ia[1], 5.6), "soil", 0.95)
            p.quad((ia[0], ia[1], 5.6), (ib[0], ib[1], 5.6), (ib[0] * 0.92, ib[1] * 0.92, 0.0), (ia[0] * 0.92, ia[1] * 0.92, 0.0), "soil", 0.8)
    with p.made_of("mud"):
        ditch = [(x * 1.18, y * 1.18) for x, y in outer]
        for i in range(len(outer)):
            a, b = outer[i], outer[(i + 1) % len(outer)]
            da, db = ditch[i], ditch[(i + 1) % len(outer)]
            p.quad((da[0], da[1], 0.05), (db[0], db[1], 0.05), (b[0], b[1], -0.5), (a[0], a[1], -0.5), "soil", 0.7)
    with p.made_of("brick"):
        for k in range(2):
            block(p, -10.0 + k * 20.0, 4.0, 8.0, 18.0, -0.3, 6.0, "daub", top=False)
    with p.made_of("slate"):
        for k in range(2):
            gable(p, -10.0 + k * 20.0, 4.0, 8.0, 18.0, 6.0, 2.6, over=0.3, slot="thatch", ends="daub", across=True)
    with p.made_of("ashlar"):
        block(p, 0, -15.0, 5.0, 4.0, -0.3, 4.0, "daub")
        p.quad((-2.0, -r * 0.87 - 0.1, 0.0), (2.0, -r * 0.87 - 0.1, 0.0), (2.0, -r * 0.87 - 0.1, 4.0), (-2.0, -r * 0.87 - 0.1, 4.0), "char", 0.5)
    if lod == 0:
        flag(p, 0, 0, 16.0, "paint", 2.0, 3.0)


def martello_tower(p, lod):
    # A coastal gun tower: squat and round, walls thick enough to shrug off a ship's broadside, the
    # door high up, a cannon on a turning carriage on the roof behind a parapet.
    n = 14 if lod == 0 else 8
    with p.made_of("ashlar"):
        lathe(p, 0, 0, [(7.0, -0.4), (6.4, 10.0), (6.4, 11.2)], n, "daub", wsh(11.2, 0.65), cap=True)
        if lod == 0:
            lathe(p, 0, 0, [(6.4, 11.2), (5.6, 11.2), (5.6, 10.6)], n, "stone", 0.85, cap=False)
    p.quad((-0.7, -6.6, 5.0), (0.7, -6.6, 5.0), (0.7, -6.6, 7.0), (-0.7, -6.6, 7.0), "char", 0.5)
    with p.made_of("iron"):
        p.tube((0, 0, 11.8), (0, -7.2, 12.2), 0.32, 0.25, 6 if lod == 0 else 4, "char", 0.65)
        block(p, 0, -1.0, 1.6, 2.6, 11.2, 11.9, "stone", 0.7)
    if lod == 0:
        flag(p, 3.0, 3.0, 16.0, "paint")


def barracks(p, lod):
    # Barracks (40 x 30 m): two long brick blocks facing across a gravel parade ground, an officers'
    # house at its head, a flagstaff in the middle. Soldiers kept, paid and drilled all year.
    with p.made_of("brick"):
        for y in (-11.0, 11.0):
            block(p, 0, y, 36.0, 8.0, -0.4, 7.0, "daub", wsh(7.0, 0.65), top=False)
        block(p, -22.0, 0, 8.0, 12.0, -0.4, 8.0, "daub", top=False)
    with p.made_of("slate"):
        for y in (-11.0, 11.0):
            gable(p, 0, y, 36.0, 8.0, 7.0, 2.6, over=0.3, slot="thatch", ends="daub")
        hip(p, -22.0, 0, 8.0, 12.0, 8.0, 2.6, over=0.3, slot="thatch")
    p.prism([(a + 2.0, b) for a, b in _rect(30.0, 13.0)], -0.3, 0.05, "soil", 0.95)
    with p.made_of("glass"):
        openings(p, 0, -11.0, 36.0, 8.0, [1.2, 4.4], 1.0, 1.6, 10, sides=(2,), slot="char")
        openings(p, 0, 11.0, 36.0, 8.0, [1.2, 4.4], 1.0, 1.6, 10, sides=(0,), slot="char")
    flag(p, 2.0, 0.0, 14.0, "paint", 1.6, 2.4)


def bunker(p, lod):
    # A concrete pillbox dug into a bank: a low hexagonal casemate with firing slits under a skin
    # of turf, the entrance trench behind, wire in front.
    with p.made_of("concrete"):
        p.prism(ring_pts(0, 0, 4.0, 6, turn=math.pi / 6), -0.4, 2.2, "daub", wsh(2.2, 0.6), top=False)
    with p.made_of("turf"):
        lathe(p, 0, 0, [(4.3, 2.1), (2.6, 2.8), (0.0, 3.0)], 10 if lod == 0 else 6, "soil", cap=False)
        p.quad((-6.0, 4.5, -0.2), (6.0, 4.5, -0.2), (4.0, 2.0, 2.1), (-4.0, 2.0, 2.1), "soil", 0.8)   # the bank behind
    for k in range(3):
        a = -math.pi / 2 + (k - 1) * math.pi / 3
        p.quad((math.cos(a - 0.3) * 4.05, math.sin(a - 0.3) * 4.05, 1.2), (math.cos(a + 0.3) * 4.05, math.sin(a + 0.3) * 4.05, 1.2),
               (math.cos(a + 0.3) * 4.05, math.sin(a + 0.3) * 4.05, 1.6), (math.cos(a - 0.3) * 4.05, math.sin(a - 0.3) * 4.05, 1.6), "char", 0.4)
    with p.made_of("mud"):
        p.quad((-0.8, 4.0, -0.6), (0.8, 4.0, -0.6), (0.8, 10.0, 0.0), (-0.8, 10.0, 0.0), "soil", 0.6)
    if lod == 0:
        with p.made_of("steel"):
            for k in range(8):
                x = -8.0 + k * 2.3
                p.tube((x, -8.0, 0.0), (x, -8.0, 1.2), 0.04, 0.04, 3, "char", 0.6, cap=False)
            p.tube((-8.0, -8.0, 1.0), (8.1, -8.0, 1.0), 0.02, 0.02, 3, "char", 0.6, cap=False)


def radar_station(p, lod):
    # A radar station: a white dome sheltering the turning antenna on a concrete tower, a lattice
    # mast of aerials, the operations block. Watching the sky for hundreds of miles.
    with p.made_of("concrete"):
        block(p, 0, 0, 10.0, 10.0, -0.4, 10.0, "daub", wsh(10.0, 0.7))
        block(p, 14.0, -2.0, 14.0, 8.0, -0.4, 4.0, "daub", top=False)
        slab(p, 14.0, -2.0, 14.0, 8.0, 4.0, 0.3, "thatch", parapet=0.4, wall="daub", lod=lod)
    with p.made_of("plaster"):
        lathe(p, 0, 0, [(4.4, 10.0)] + [(7.0 * math.sin(math.radians(a)), 14.0 - 7.0 * math.cos(math.radians(a))) for a in range(40, 181, 20 if lod == 0 else 35)],
              14 if lod == 0 else 8, "thatch")
    with p.made_of("steel"):
        for sx in (-1, 1):
            for sy in (-1, 1):
                p.tube((-14.0 + sx * 1.6, 6.0 + sy * 1.6, -0.3), (-14.0 + sx * 0.3, 6.0 + sy * 0.3, 30.0), 0.1, 0.08, 3, "stone", 0.8, cap=False)
        if lod == 0:
            for z in (18.0, 24.0, 29.0):
                p.box((-14.0, 6.0, z), (5.0, 0.15, 0.15), "stone", 0.8)
    with p.made_of("glass"):
        openings(p, 14.0, -2.0, 14.0, 8.0, [1.2], 2.0, 1.6, 4, sides=(0,), slot="char")
