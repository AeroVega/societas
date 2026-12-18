# Built From Every Age: homes, from a hole dug against the cold to a tower of glass. Each shows how
# its people live (herding, fishing, farming, trade, wage work) and what they can build with.
import math

from societas_art import door, _rect
from structures_kit import (wsh, poly, block, footing, openings, doorway, gable, hip, pent, slab, lathe, dome, vault,
                            cylinder, column, colonnade, chimney, fence_line, sign, awning, ring_pts)


def dugout(p, lod):
    # A dug-out (4 x 3 m pit): poor but warm where the winters kill. Only a low turf roof shows above
    # the spoil bank, with a ramp down to the door and a smoke hole.
    n = 12 if lod == 0 else 8
    with p.made_of("mud"):
        lathe(p, 0, 0.2, [(3.5, -0.4), (3.1, 0.3), (2.6, 0.42), (2.2, 0.15)], n, "soil", cap=False)
    with p.made_of("turf"):
        gable(p, 0, 0.2, 4.0, 3.0, 0.2, 1.0, over=0.35, slot="thatch")
    p.quad((-0.55, -3.6, 0.2), (0.55, -3.6, 0.2), (0.55, -1.5, -0.8), (-0.55, -1.5, -0.8), "soil", 0.5)
    p.quad((-0.5, -1.45, -0.8), (0.5, -1.45, -0.8), (0.5, -1.45, 0.45), (-0.5, -1.45, 0.45), "char", 0.5)
    p.tube((0.9, 0.6, 0.9), (0.9, 0.6, 1.6), 0.16, 0.14, 4 if lod == 0 else 3, "char", 0.6)
    if lod == 0:
        for s in (-1, 1):  # the ridge poles' ends
            p.tube((s * 2.3, 0.2, 1.1), (s * 2.6, 0.2, 1.4), 0.06, 0.05, 3, "timber", 0.7)
        p.blob((1.9, -2.2, 0.1), 0.5, 1, "timber", squash=0.5, rough=0.3, smooth=False)  # a pile of fuel


def bone_hut(p, lod):
    # A hunters' house of the great beasts (5 m across): hides over a frame of tusks and long bones,
    # the foot held down by a ring of jawbones and skulls; tusks arch over the door.
    n = 12 if lod == 0 else 8
    with p.made_of("hide"):
        dome(p, 0, 0, 0.0, 2.6, "thatch", n=n, rings=4 if lod == 0 else 3, h=2.5)
    with p.made_of("bone"):
        for k in range(14 if lod == 0 else 8):
            a = k / (14 if lod == 0 else 8) * math.tau + 0.2
            if abs(math.sin(a) + 1.0) < 0.35:
                continue
            p.blob((math.cos(a) * 2.6, math.sin(a) * 2.6, 0.2), 0.42, 1, "stone", squash=0.75, rough=0.25, smooth=False)
        for s in (-1, 1):  # the tusk arch
            pts = [(s * (0.95 - 0.95 * t * t), -2.75 - 0.4 * math.sin(t * math.pi), 2.2 * math.sin(t * math.pi / 2) + 0.0)
                   for t in (0.0, 0.35, 0.7, 1.0)]
            for a, b in zip(pts, pts[1:]):
                p.tube(a, b, 0.16, 0.12, 5 if lod == 0 else 3, "stone", 0.95)
        if lod == 0:
            for k in range(6):  # long bones strapping the hide
                a = k / 6 * math.tau + 0.5
                p.tube((math.cos(a) * 2.45, math.sin(a) * 2.45, 0.6), (math.cos(a) * 1.3, math.sin(a) * 1.3, 2.25), 0.07, 0.06, 3, "stone", 0.9)
    doorway(p, 0, -2.5, 1.0, 1.3)
    p.tube((0, 0, 2.3), (0, 0, 2.75), 0.18, 0.1, 4, "char", 0.6, cap=False)


def _tunnel(p, lod, y0, y1, R, H, slot):
    vault(p, y0, y1, 0.0, R, H, 4 if lod == 0 else 3, slot, axis="y", cx=0.0)


def snow_house(p, lod):
    # A snow house (4.4 m across): a dome of cut blocks, a low entrance tunnel that keeps the
    # wind out, and a pane of clear ice over the door. Built in an afternoon, gone in the thaw.
    with p.made_of("ice"):
        dome(p, 0, 0.4, -0.2, 2.2, "daub", n=14 if lod == 0 else 9, rings=5 if lod == 0 else 3, h=2.3)
        _tunnel(p, lod, -3.3, -1.5, 0.75, 1.1, "daub")
        if lod == 0:
            lathe(p, 0, 0.4, [(2.6, -0.4), (2.35, 0.25), (2.2, 0.3)], 14, "soil", cap=False)   # the banked snow at its foot
            p.quad((-0.35, -1.62, 1.7), (0.35, -1.62, 1.7), (0.3, -1.25, 2.15), (-0.3, -1.25, 2.15), "cloth", 1.0)
    p.quad((-0.5, -3.32, -0.1), (0.5, -3.32, -0.1), (0.5, -3.32, 0.75), (-0.5, -3.32, 0.75), "char", 0.5)
    if lod == 0:
        p.box((1.6, -2.6, 0.5), (0.1, 0.1, 1.6), "timber", 0.7)   # a lance planted by the door
        p.blob((-1.6, -2.4, 0.1), 0.45, 1, "cloth", squash=0.5, rough=0.2)  # a sledge load under a hide


def reed_house(p, lod):
    # A marsh house of reeds (8 x 4.4 m): bundles bent into pointed arches under woven mats,
    # the front a lattice between two great bundle pillars. Nothing in it but reed and mud.
    with p.made_of("reed"):
        vault(p, -4.0, 4.0, 0.0, 2.2, 3.6, 6 if lod == 0 else 4, "thatch", point=0.75)
        for x in (-4.0, 4.0):
            poly(p, [(x, -2.2, 0.0), (x, 2.2, 0.0), (x, 1.1, 2.7), (x, 0.0, 3.6), (x, -1.1, 2.7)], "daub", 0.85)
        for s in (-1, 1):
            p.tube((-4.15, s * 2.35, -0.2), (-4.15, s * 2.35, 4.3), 0.32, 0.26, 6 if lod == 0 else 4, "rope", 0.9)
            p.blob((-4.15, s * 2.35, 4.4), 0.38, 1, "rope", squash=0.9, rough=0.3)
        if lod == 0:
            for k in range(1, 7):   # the arch ribs
                x = -4.0 + k * 8.0 / 7
                vault(p, x - 0.08, x + 0.08, 0.0, 2.26, 3.68, 6, "rope", point=0.75)
            for k in range(5):      # the lattice
                y = -1.4 + k * 0.7
                p.box((-4.05, y, 1.6), (0.05, 0.08, 2.4), "rope", 0.8)
    with p.made_of("mud"):
        footing(p, 8.0, 4.4, 0.2, "soil", e=0.15)
    doorway(p, -4.08, 0.0, 1.0, 1.9, side=1, out=-0.1)
    if lod == 0:
        p.blob((3.0, -2.8, 0.0), 0.9, 1, "crop", squash=0.5, rough=0.3)   # cut reed stacked to dry


def sod_house(p, lod):
    # A turf farm (three gables side by side, 9.6 x 7 m): thick sloping walls and roofs of turf, the
    # gable fronts of boards, painted, one with the door. Warm where no trees grow.
    with p.made_of("turf"):
        # The turf walls: banks that lean in.
        p.prism([(-5.6, -3.6), (5.6, -3.6), (5.6, 4.2), (-5.6, 4.2)], -0.4, 0.2, "soil", 0.6)
        for s in (-1, 1):
            p.quad((s * 5.6, -3.4, 0.2), (s * 5.6, 4.0, 0.2), (s * 4.8, 4.0, 1.9), (s * 4.8, -3.4, 1.9), "soil", 0.8)
        p.quad((-5.6, 4.1, 0.2), (5.6, 4.1, 0.2), (4.8, 3.4, 1.9), (-4.8, 3.4, 1.9), "soil", 0.75)
        for k in range(3):
            x = -3.2 + k * 3.2
            gable(p, x, 0.3, 3.2, 7.0, 1.9, 2.2, over=0.25, slot="thatch", across=True)
    with p.made_of("boards"):
        for k in range(3):
            x = -3.2 + k * 3.2
            poly(p, [(x - 1.6, -3.32, 0.0), (x + 1.6, -3.32, 0.0), (x + 1.6, -3.32, 1.9), (x, -3.32, 4.0), (x - 1.6, -3.32, 1.9)],
                 "daub", wsh(4.0))
            if lod == 0:
                p.box((x, -3.4, 2.0), (3.3, 0.1, 0.14), "paint", 0.9)
                p.tube((x, -3.4, 3.95), (x, -3.4, 4.5), 0.05, 0.04, 3, "paint", 0.9, cap=False)
    doorway(p, 0.0, -3.34, 0.9, 1.8)
    openings(p, 0, -3.34, 9.6, 0.0, [0.9], 0.55, 0.6, 3, sides=(0,), skip={(0, 1)}, out=0.06)
    openings(p, 0, -3.34, 9.6, 0.0, [2.4], 0.45, 0.5, 3, sides=(0,), out=0.06)
    with p.made_of("iron"):
        p.tube((3.6, 1.5, 3.0), (3.6, 1.5, 4.6), 0.12, 0.12, 4 if lod == 0 else 3, "char", 0.7)


def cob_cottage(p, lod):
    # A cob cottage (7 x 4.6 m): walls of mud and straw built up by hand, rounded at the corners,
    # under a deep thatch hip; small windows, a mud-brick chimney, a bread oven by the wall.
    w, d, h = 7.0, 4.6, 2.3
    with p.made_of("mud"):
        r = 0.6
        pts = []
        for cx, cy, a0 in ((w / 2 - r, -d / 2 + r, -math.pi / 2), (w / 2 - r, d / 2 - r, 0.0), (-w / 2 + r, d / 2 - r, math.pi / 2),
                           (-w / 2 + r, -d / 2 + r, math.pi)):
            for k in range(3 if lod == 0 else 2):
                a = a0 + k * (math.pi / 2) / (2 if lod == 0 else 1)
                pts.append((cx + math.cos(a) * r, cy + math.sin(a) * r))
        p.prism(pts, -0.3, h, "daub", wsh(h), top=False)
        chimney(p, w / 2 - 0.4, 0.6, 0.0, h + 3.3, 0.8, "daub")
        if lod == 0:
            dome(p, -w / 2 - 0.9, 1.0, 0.0, 0.85, "daub", n=8, rings=2, h=0.9)   # the bread oven
    hip(p, 0, 0, w, d, h - 0.2, 3.0, over=0.7, slot="thatch")
    doorway(p, -0.8, -d / 2, 0.95, 1.85)
    openings(p, 0, 0, w, d, [1.0], 0.6, 0.6, 3, 2, sides=(0, 2, 3) if lod == 0 else (0,), skip={(0, 1)})


def stilt_fisher(p, lod):
    # A fisher's house on piles over the shallows (6 x 4.5 m): bamboo walls, a steep thatch,
    # a deck all round, nets hung to dry, a ladder down to the boat.
    with p.made_of("bamboo"):
        for x in (-3.3, -1.1, 1.1, 3.3):
            for y in (-3.2, -0.2, 2.6):
                p.tube((x, y, -1.2), (x, y, 2.1), 0.13, 0.11, 5 if lod == 0 else 3, "timber", wsh(2.1, 0.5), cap=False)
        block(p, 0, -0.3, 7.0, 6.2, 1.9, 2.1, "timber", 0.8)   # the deck
        block(p, 0, 0.3, 6.0, 4.5, 2.1, 4.1, "daub", wsh(4.1, 0.6, 1.8), top=False)
        if lod == 0:
            fence_line(p, -3.5, -3.4, 3.5, -3.4, 6, h=0.9, slot="timber", lod=lod)
            for k in range(7):   # the ladder
                z = 2.0 - k * 0.42
                p.box((2.2, -3.6 - 0.05 * k, z), (0.7, 0.06, 0.06), "timber", 0.8)
            for s in (-0.35, 0.35):
                p.tube((2.2 + s, -3.5, 2.1), (2.2 + s, -3.85, -1.0), 0.04, 0.04, 3, "timber", 0.8, cap=False)
    gable(p, 0, 0.3, 6.0, 4.5, 4.1, 2.9, over=0.7, slot="thatch", across=True)
    doorway(p, -1.0, -1.95, 0.9, 1.75)
    p.quad((-1.4, -1.97, 2.8), (-0.6, -1.97, 2.8), (-0.6, -1.97, 3.4), (-1.4, -1.97, 3.4), "char", 0.5)
    openings(p, 0, 0.3, 6.0, 4.5, [2.9], 0.7, 0.6, 2, 2, sides=(1, 3))
    # Nets on poles beside it, and the catch drying.
    for x in (4.3, 6.3):
        p.tube((x, -1.0, -1.2), (x, -1.0, 3.0), 0.06, 0.05, 3, "timber", 0.7, cap=False)
    p.quad((4.3, -1.0, 2.9), (6.3, -1.0, 2.9), (6.3, -1.0, 0.8), (4.3, -1.0, 1.1), "rope", 0.85, sway=0.4)
    if lod == 0:
        p.quad((4.3, -1.05, 1.6), (6.3, -1.05, 1.6), (6.3, -1.05, 1.2), (4.3, -1.05, 1.2), "cloth", 0.8)


def courtyard_house(p, lod):
    # A courtyard house (13 x 12 m) of the warm dry coasts: plastered rooms round a court, roofs of
    # fired tile falling inward to catch the rain, one corner raised a storey, shuttered windows.
    W, D = 13.0, 12.0
    t = 3.6
    with p.made_of("plaster"):
        footing(p, W, D, 0.25, "stone", e=0.15)
        for x, y, w, d in ((0, -D / 2 + t / 2, W, t), (0, D / 2 - t / 2, W, t), (-W / 2 + t / 2, 0, t, D - 2 * t), (W / 2 - t / 2, 0, t, D - 2 * t)):
            block(p, x, y, w, d, -0.3, 3.2, "daub", top=False)
        block(p, W / 2 - 2.4, D / 2 - 2.4, 4.8, 4.8, 3.2, 6.0, "daub")   # the raised corner (the family's rooms)
        chimney(p, -W / 2 + 0.8, D / 2 - 0.8, 3.0, 4.6, 0.7, "daub")
    with p.made_of("tile"):
        # Each wing's roof leans in to the court.
        hw, hd = W / 2 + 0.4, D / 2 + 0.4
        ih, idd = W / 2 - t, D / 2 - t
        z_out, z_in = 4.3, 3.1
        p.quad((-hw, -hd, z_out), (hw, -hd, z_out), (ih, -idd, z_in), (-ih, -idd, z_in), "thatch", 1.0)
        p.quad((hw, hd, z_out), (-hw, hd, z_out), (-ih, idd, z_in), (ih, idd, z_in), "thatch", 0.92)
        p.quad((hw, -hd, z_out), (hw, hd, z_out), (ih, idd, z_in), (ih, -idd, z_in), "thatch", 0.96)
        p.quad((-hw, hd, z_out), (-hw, -hd, z_out), (-ih, -idd, z_in), (-ih, idd, z_in), "thatch", 0.88)
        hip(p, W / 2 - 2.4, D / 2 - 2.4, 4.8, 4.8, 6.0, 1.6, over=0.4, slot="thatch")
    with p.made_of("plaster"):
        # Close the gap under the outer eaves (the outer walls rise to meet the roof).
        p.prism([(a, b) for a, b in _rect(W, D)], 3.2, z_out - 0.1, "daub", 0.85, top=False)
    doorway(p, 0, -D / 2, 1.4, 2.3, arch=True)
    openings(p, 0, 0, W, D, [1.3], 0.8, 1.1, 4, 4, sides=(0, 1, 2, 3) if lod == 0 else (0,), skip={(0, 1), (0, 2)}, slot="char")
    if lod == 0:
        openings(p, 0, 0, W, D, [1.3], 0.35, 1.1, 4, 4, sides=(0, 1), skip={(0, 1), (0, 2)}, slot="paint", out=0.07)  # shutters
        p.blob((-1.0, 0.5, 1.6), 1.0, 1, "leaf", squash=1.6, rough=0.2)   # the court's tree
        p.tube((-1.0, 0.5, 0.0), (-1.0, 0.5, 1.0), 0.12, 0.1, 4, "bark", 0.7)


def insula(p, lod):
    # A city block of flats (16 x 10 m, four storeys): shops open to the street below, rooms let
    # above, brick below and plaster over it, balconies of boards, a low tiled roof.
    W, D, H = 16.0, 10.0, 12.4
    with p.made_of("brick"):
        block(p, 0, 0, W, D, -0.4, 3.4, "daub", top=False)
    with p.made_of("plaster"):
        block(p, 0, 0, W, D, 3.4, H, "daub", wsh(H, 0.7, 3.0), top=False)
    with p.made_of("tile"):
        hip(p, 0, 0, W, D, H, 2.2, over=0.5, slot="thatch")
    # The shops: wide openings with awnings.
    openings(p, 0, 0, W, D, [0.0], 2.4, 2.6, 5, 3, sides=(0, 1) if lod == 0 else (0,), slot="char")
    if lod == 0:
        for k in range(5):
            awning(p, -W / 2 + (k + 0.5) * W / 5, -D / 2 - 0.05, 2.6, 3.1, 1.3, 0.5, "cloth")
    openings(p, 0, 0, W, D, [4.4, 7.4, 10.2], 0.9, 1.4, 6, 4, sides=(0, 1, 2, 3) if lod == 0 else (0, 2))
    if lod == 0:
        with p.made_of("boards"):
            for z in (4.2, 7.2):
                block(p, -3.0, -D / 2 - 0.55, 6.0, 1.1, z - 0.15, z, "timber", 0.85)
                fence_line(p, -6.0, -D / 2 - 1.1, 0.0, -D / 2 - 1.1, 6, h=0.9, slot="timber", lod=1)


def jettied_house(p, lod):
    # A merchant's timber-framed town house (6 x 9 m, three storeys): each floor juts out over the
    # street, dark posts and braces over plastered panels, a steep gable to the street, a shop below.
    w, d = 6.0, 9.0
    zs = (0.0, 3.0, 5.7, 8.3)
    with p.made_of("ashlar"):
        block(p, 0, 0, w, d, -0.5, 0.4, "stone", 0.72)
    for i in range(3):
        j = 0.35 * i
        with p.made_of("plaster"):
            block(p, 0, -j / 2, w + j * 0.6, d + j, zs[i], zs[i + 1], "daub", wsh(zs[i + 1], 0.75, zs[i] - 0.5), top=False)
        if lod == 0:
            fy = -(d + j) / 2 - j / 2 - 0.04
            hw = (w + j * 0.6) / 2
            for k in range(5):
                x = -hw + k * hw / 2
                p.box((x, fy, (zs[i] + zs[i + 1]) / 2), (0.2, 0.08, zs[i + 1] - zs[i]), "bark", 0.65)
            p.box((0, fy, zs[i + 1] - 0.1), (2 * hw, 0.1, 0.22), "bark", 0.6)
            p.box((0, fy, (zs[i] + zs[i + 1]) / 2 + 0.2), (2 * hw, 0.08, 0.14), "bark", 0.6)
    jw = w + 0.7 * 0.6
    with p.made_of("slate"):
        gable(p, 0, -0.35, jw, d + 0.7, zs[3], 5.2, over=0.35, slot="thatch", across=True)
    with p.made_of("plaster"):
        for s in (-1, 1):
            y = -0.35 + s * (d + 0.7) / 2
            poly(p, [(-jw / 2, y, zs[3]), (jw / 2, y, zs[3]), (0, y, zs[3] + 5.2)], "daub", 0.85)
    chimney(p, 1.8, 2.5, zs[3], zs[3] + 5.0, 0.7, "stone")
    openings(p, 0, -0.35, w + 0.4, d + 0.7, [3.8, 6.4], 0.9, 1.2, 3, sides=(0,), out=0.1)
    openings(p, 0, -0.35, jw, d + 0.7, [9.4], 0.7, 1.0, 1, sides=(0,), out=0.1)
    doorway(p, -1.6, -d / 2, 1.1, 2.3)
    p.quad((-0.6, -d / 2 - 0.05, 0.9), (2.4, -d / 2 - 0.05, 0.9), (2.4, -d / 2 - 0.05, 2.4), (-0.6, -d / 2 - 0.05, 2.4), "char", 0.55)
    if lod == 0:
        sign(p, 2.6, -d / 2 - 0.3, 2.2, 0.8, 0.6, "paint")


def merchant_house(p, lod):
    # A canal-side merchant house (5.4 x 11 m, four storeys under the gable): brick, tall windows,
    # a stepped gable to the street with a hoist beam for lifting goods to the lofts.
    w, d, H = 5.4, 11.0, 11.0
    with p.made_of("brick"):
        block(p, 0, 0, w, d, -0.5, H, "daub", top=False)
        steps_n = 5
        y = -d / 2
        for i in range(steps_n):
            x0 = w / 2 * (1 - i / steps_n)
            p.quad((-x0, y, H + i * 0.9), (x0, y, H + i * 0.9), (x0, y, H + (i + 1) * 0.9), (-x0, y, H + (i + 1) * 0.9), "daub", 0.85)
            if lod == 0:
                p.box((x0 - 0.2, y + 0.1, H + (i + 1) * 0.9 + 0.08), (0.45, 0.3, 0.16), "stone", 0.9)
                p.box((-x0 + 0.2, y + 0.1, H + (i + 1) * 0.9 + 0.08), (0.45, 0.3, 0.16), "stone", 0.9)
    with p.made_of("tile"):
        gable(p, 0, 0, w, d, H, 4.5, over=0.15, slot="thatch", across=True)
    with p.made_of("brick"):
        poly(p, [(-w / 2, d / 2, H), (w / 2, d / 2, H), (0, d / 2, H + 4.5)], "daub", 0.8)
    openings(p, 0, 0, w, d, [1.0, 3.9, 6.6, 9.2], 1.0, 1.7, 2, sides=(0,), slot="char")
    openings(p, 0, 0, w, d, [12.0], 0.9, 1.3, 1, sides=(0,))
    if lod == 0:
        openings(p, 0, 0, w, d, [0.86, 3.76, 6.46, 9.06], 1.2, 0.14, 2, sides=(0,), slot="stone", out=0.07)   # the sills
        p.tube((0, -d / 2 + 0.2, H + 3.6), (0, -d / 2 - 1.0, H + 3.6), 0.12, 0.1, 4, "timber", 0.8)
        p.tube((0, -d / 2 - 0.95, H + 3.5), (0, -d / 2 - 0.95, H + 1.6), 0.02, 0.02, 3, "rope", 0.8, cap=False)
        for k in range(3):
            p.box((0, -d / 2 - 0.4 - 0.3 * k, 0.12 + 0.15 * k), (1.8, 0.3, 0.25 + 0.3 * k), "stone", 0.8)
    doorway(p, 0, -d / 2, 1.1, 2.4)


def brick_terrace(p, lod):
    # A row of four workers' houses (18 x 7.5 m), two up and two down, built at once by a mill or a
    # mine for its hands: brick, slate, a chimney stack between each, the doors in a row.
    W, D, H = 18.0, 7.5, 5.8
    with p.made_of("brick"):
        block(p, 0, 0, W, D, -0.4, H, "daub", top=False)
        for k in range(5):
            x = -W / 2 + k * W / 4
            if lod == 0 or k % 2 == 0:
                chimney(p, x, 0.4, H, H + 3.4, 0.8, "daub")
    with p.made_of("slate"):
        gable(p, 0, 0, W, D, H, 2.9, over=0.3, slot="thatch", ends="daub")
    for k in range(4):
        x = -W / 2 + (k + 0.5) * W / 4
        doorway(p, x - 1.2, -D / 2, 0.95, 2.1)
        p.quad((x + 0.1, -D / 2 - 0.04, 0.9), (x + 1.4, -D / 2 - 0.04, 0.9), (x + 1.4, -D / 2 - 0.04, 2.3), (x + 0.1, -D / 2 - 0.04, 2.3),
               "char", 0.55)
    openings(p, 0, 0, W, D, [3.6], 1.0, 1.3, 8, sides=(0, 2) if lod == 0 else (0,))
    if lod == 0:
        with p.made_of("brick"):
            for k in range(5):   # the back-yard walls
                x = -W / 2 + k * W / 4
                block(p, x, D / 2 + 2.0, 0.25, 4.0, -0.2, 1.8, "daub", 0.75)
            block(p, 0, D / 2 + 4.0, W, 0.25, -0.2, 1.8, "daub", 0.75)
        for k in range(4):
            p.box((-W / 2 + (k + 0.5) * W / 4, -D / 2 - 0.06, 2.3), (1.5, 0.1, 0.16), "stone", 0.9)


def tenement(p, lod):
    # A tenement (14 x 11 m, five storeys of rented rooms over a corner shop): brick, flat roof behind
    # a cornice, an iron fire escape zigzagging down the front.
    W, D, H = 14.0, 11.0, 16.0
    with p.made_of("brick"):
        block(p, 0, 0, W, D, -0.4, H, "daub", wsh(H, 0.6), top=False)
        slab(p, 0, 0, W, D, H, 0.3, "thatch", parapet=0.9, wall="daub", lod=lod)
        for x in (-4.0, 4.5):
            chimney(p, x, 3.5, H, H + 2.4, 0.9, "daub")
    with p.made_of("ashlar"):
        block(p, 0, 0, W + 0.5, D + 0.5, H - 0.2, H + 0.25, "stone", 0.85)   # the cornice
        block(p, 0, 0, W + 0.1, D + 0.1, -0.4, 3.6, "stone", wsh(3.6, 0.6), top=False)
    with p.made_of("glass"):
        openings(p, 0, 0, W, D, [0.3], 2.6, 2.6, 3, 3, sides=(0, 1), slot="char")   # the shop windows
    openings(p, 0, 0, W, D, [4.4, 7.2, 10.0, 12.8], 1.0, 1.6, 6, 5, sides=(0, 1, 2, 3) if lod == 0 else (0, 1))
    with p.made_of("tar"):
        awning(p, 0, -D / 2 - 0.06, W - 1.0, 3.5, 1.2, 0.4, "cloth")
    if lod == 0:
        with p.made_of("iron"):
            for z in (4.2, 7.0, 9.8, 12.6):
                block(p, -2.6, -D / 2 - 0.65, 4.6, 1.2, z - 0.08, z, "char", 0.7)
                fence_line(p, -4.9, -D / 2 - 1.25, -0.3, -D / 2 - 1.25, 4, h=1.0, slot="char", lod=1, post_r=0.03)
            for z0, z1, x0, x1 in ((4.2, 7.0, -4.6, -0.6), (7.0, 9.8, -0.6, -4.6), (9.8, 12.6, -4.6, -0.6), (1.6, 4.2, -0.6, -4.6)):
                p.quad((x0, -D / 2 - 0.4, z0), (x0, -D / 2 - 0.9, z0), (x1, -D / 2 - 0.9, z1), (x1, -D / 2 - 0.4, z1), "char", 0.6)


def apartment_block(p, lod):
    # A block of flats (26 x 11 m, eight storeys): poured concrete, long bands of window, a balcony
    # to each flat, the lift's motor room and a water tank on the flat roof.
    W, D, F = 26.0, 11.0, 3.0
    n = 8
    H = n * F
    with p.made_of("concrete"):
        block(p, 0, 0, W, D, -0.5, H, "daub", wsh(H, 0.7), top=False)
        slab(p, 0, 0, W + 0.4, D + 0.4, H, 0.35, "thatch", parapet=0.7, wall="daub", lod=lod)
        block(p, 4.0, 1.5, 5.0, 4.0, H + 0.35, H + 3.4, "daub", 0.8)
        cylinder(p, -6.0, 2.0, H + 0.35, H + 3.0, 1.3, "stone", n=10 if lod == 0 else 6)
    with p.made_of("glass"):
        for i in range(n):
            z = i * F + 0.9
            for s, y in ((0, -D / 2 - 0.03), (2, D / 2 + 0.03)):
                if lod != 0 and s == 2:
                    continue
                p.quad((-W / 2 + 0.6, y, z), (W / 2 - 0.6, y, z), (W / 2 - 0.6, y, z + 1.5), (-W / 2 + 0.6, y, z + 1.5), "char", 0.6)
    if lod == 0:
        with p.made_of("concrete"):
            for i in range(1, n):
                for k in range(4):
                    x = -W / 2 + (k + 0.5) * W / 4
                    block(p, x, -D / 2 - 0.65, 3.6, 1.3, i * F, i * F + 0.18, "stone", 0.9)
                    block(p, x, -D / 2 - 1.28, 3.6, 0.05, i * F + 0.18, i * F + 1.1, "paint", 0.9, top=False)
    with p.made_of("glass"):
        doorway(p, 0, -D / 2, 2.6, 2.5)


def glass_tower(p, lod):
    # A tower of glass and steel (16 x 16 m, 33 m to the roof): a concrete podium, a curtain wall,
    # steel bands at every fourth floor, a setback crown and a mast. Built where land is dear.
    with p.made_of("concrete"):
        block(p, 0, 0, 24.0, 20.0, -0.5, 4.8, "daub", wsh(4.8, 0.6))
    with p.made_of("glass"):
        block(p, 0, 0, 23.6, 19.6, 0.0, 4.2, "char", 0.75, top=False)
        block(p, 0, 1.0, 16.0, 16.0, 4.8, 28.0, "daub", 0.9, top=False)
        block(p, 0, 1.0, 12.0, 12.0, 28.0, 33.0, "daub", 0.9, top=False)
    with p.made_of("steel"):
        for z in ((8.8, 13.6, 18.4, 23.2, 28.0) if lod == 0 else (13.6, 23.2)):
            block(p, 0, 1.0, 16.3, 16.3, z - 0.25, z + 0.25, "stone", 0.9, top=False)
        slab(p, 0, 1.0, 16.2, 16.2, 27.9, 0.2, "thatch")
        slab(p, 0, 1.0, 12.4, 12.4, 33.0, 0.4, "thatch", parapet=1.2, wall="stone", lod=lod)
        if lod == 0:
            for sx in (-1, 1):
                for sy in (-1, 1):
                    p.box((sx * 8.0, 1.0 + sy * 8.0, 16.4), (0.5, 0.5, 23.2), "stone", 0.9)
        p.tube((2.0, 2.0, 34.0), (2.0, 2.0, 44.0), 0.25, 0.08, 4 if lod == 0 else 3, "stone", 0.9)
    with p.made_of("glass"):
        doorway(p, 0, -10.0, 4.0, 3.2)


def suburban_house(p, lod):
    # A family house of the age of the car (11 x 8 m): painted boards, a shingle roof, wide windows,
    # a porch, a brick chimney, an attached garage, a fenced lawn.
    with p.made_of("concrete"):
        footing(p, 11.0, 8.0, 0.35, "stone", e=0.1)
    with p.made_of("boards"):
        block(p, -1.5, 0, 8.0, 8.0, -0.3, 3.0, "daub", top=False)
        block(p, 4.0, -0.5, 4.0, 7.0, -0.3, 2.7, "daub", top=False)
    with p.made_of("tar"):
        gable(p, -1.5, 0, 8.0, 8.0, 3.0, 2.6, over=0.5, slot="thatch")
        gable(p, 4.0, -0.5, 4.0, 7.0, 2.7, 1.3, over=0.4, slot="thatch", across=True)
    with p.made_of("boards"):
        for x in (-5.5, 2.5):
            poly(p, [(x, -4.0, 3.0), (x, 4.0, 3.0), (x, 0.0, 5.6)], "daub", 0.85)
        for y in (-4.0, 3.0):
            poly(p, [(2.0, y, 2.7), (6.0, y, 2.7), (4.0, y, 4.0)], "daub", 0.85)
    with p.made_of("brick"):
        chimney(p, -5.2, 1.5, 0.0, 6.6, 0.9, "stone")
    with p.made_of("glass"):
        openings(p, -1.5, 0, 8.0, 8.0, [0.9], 1.8, 1.4, 2, 2, sides=(0, 2, 3) if lod == 0 else (0,), slot="char")
    p.quad((2.6, -4.05, 0.0), (5.4, -4.05, 0.0), (5.4, -4.05, 2.3), (2.6, -4.05, 2.3), "paint", 0.8)   # the garage door
    doorway(p, -1.5, -4.0, 1.0, 2.1)
    if lod == 0:
        with p.made_of("boards"):
            block(p, -1.5, -4.8, 3.6, 1.6, 0.0, 0.3, "timber", 0.85)
            for x in (-3.1, 0.1):
                p.tube((x, -5.4, 0.3), (x, -5.4, 2.5), 0.08, 0.08, 4, "paint", 0.9)
            pent(p, -1.5, -4.8, 3.6, 1.6, 2.5, 2.9, over=0.1, slot="thatch")
            fence_line(p, -6.5, -9.0, 1.0, -9.0, 8, h=0.9, slot="paint", lod=lod)
        with p.made_of("concrete"):
            p.quad((2.6, -9.5, 0.04), (5.4, -9.5, 0.04), (5.4, -4.1, 0.04), (2.6, -4.1, 0.04), "stone", 0.8)


def manor(p, lod):
    # A manor of a wealthy house (24 x 12 m): dressed stone, a pillared porch of marble under a
    # pediment, two wings, a slate hip with dormers, gilded finials, a fountain in the forecourt.
    with p.made_of("ashlar"):
        footing(p, 24.0, 12.0, 0.6, "stone", e=0.2)
        block(p, 0, 0, 12.0, 12.0, -0.3, 9.6, "daub", top=False)
        for s in (-1, 1):
            block(p, s * 9.0, 1.0, 6.0, 10.0, -0.3, 6.6, "daub", top=False)
        block(p, 0, 0, 12.3, 12.3, 9.4, 9.8, "stone", 0.9, top=False)
        for x in (-4.0, 4.0):
            chimney(p, x, 0.0, 9.6, 13.6, 1.0, "daub")
    with p.made_of("slate"):
        hip(p, 0, 0, 12.0, 12.0, 9.6, 3.6, over=0.5, slot="thatch")
        for s in (-1, 1):
            hip(p, s * 9.0, 1.0, 6.0, 10.0, 6.6, 2.6, over=0.4, slot="thatch")
    with p.made_of("marble"):
        colonnade(p, -3.0, 3.0, -7.4, 0.6, 6.6, 4, 0.36, "stone", lod)
        block(p, 0, -6.6, 7.4, 2.2, 6.6, 7.2, "stone", 0.9)
        poly(p, [(-3.7, -7.7, 7.2), (3.7, -7.7, 7.2), (0, -7.7, 9.0)], "stone", 0.95)
        block(p, 0, -6.6, 7.4, 2.4, -0.3, 0.6, "stone", 0.75)
    openings(p, 0, 0, 12.0, 12.0, [1.4, 5.2], 1.1, 2.2, 4, 4, sides=(0, 1, 2, 3) if lod == 0 else (0,), skip={(0, 1), (0, 2)})
    for s in (-1, 1):
        openings(p, s * 9.0, 1.0, 6.0, 10.0, [1.4], 1.1, 2.2, 2, 3, sides=(0, 1 if s > 0 else 3))
    doorway(p, 0, -6.0, 1.6, 3.0, arch=True)
    if lod == 0:
        with p.made_of("slate"):
            for x in (-3.5, 3.5):   # dormers
                block(p, x, -5.5, 1.4, 1.4, 10.2, 11.4, "daub", 0.85, top=False)
                gable(p, x, -5.5, 1.4, 1.4, 11.4, 0.8, over=0.15, slot="thatch", across=True)
        with p.made_of("gold"):
            for s in (-1, 1):
                p.tube((s * 9.0, 1.0, 9.2), (s * 9.0, 1.0, 10.4), 0.12, 0.02, 5, "paint", 1.0)
            p.blob((0, 0, 13.4), 0.35, 1, "paint", squash=1.0, rough=0.05)
        with p.made_of("marble"):
            cylinder(p, 0, -15.0, -0.2, 0.6, 2.2, "stone", n=12, cap=False)
            p.tube((0, -15.0, 0.4), (0, -15.0, 2.2), 0.25, 0.15, 6, "stone", 0.9)
        p.prism([(a, b - 15.0) for a, b in ring_pts(0, 0, 2.0, 12)], 0.3, 0.45, "cloth", 1.0)   # the water
