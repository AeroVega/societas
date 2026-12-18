# Built From Every Age, the second round: homes of the world's building traditions (so two peoples
# of one age still look unlike each other), workplaces of particular livings (fishers, salt boilers,
# quarrymen, shipwrights, dyers, vintners), the ways goods and people travel, and the landmarks a
# people raises when it is rich, devout or proud.
import math

from societas_art import _rect
from structures_kit import (wsh, poly, block, footing, openings, doorway, gable, hip, pent, slab, lathe, dome, vault,
                            cone, cylinder, column, colonnade, steps, crenels, round_crenels, chimney, stack, fence_line,
                            sign, awning, ring_pts, sphere)
from structures_work import water, log_pile, water_wheel
from structures_civic import curved_roof, flag, rose, spire, palisade_ring


# --- Homes of the world's traditions -----------------------------------------------------

def brush_shelter(p, lod):
    # A foragers' camp: brush shelters of bent saplings thatched with leafy boughs round a shared
    # fire, a drying rack of fish or meat, a windbreak. Built in an hour, left with the season.
    n = 8 if lod == 0 else 6
    for k, (x, y, r) in enumerate(((-3.0, 1.0, 1.8), (2.6, 1.6, 1.6), (0.0, -3.4, 1.5))):
        dome(p, x, y, -0.2, r, "leaf2" if k % 2 else "leaf", n=n, rings=2, h=1.6)
        p.quad((x - 0.4, y - r + 0.05, 0.0), (x + 0.4, y - r + 0.05, 0.0), (x + 0.3, y - r + 0.3, 0.9), (x - 0.3, y - r + 0.3, 0.9), "char", 0.5)
    p.prism(ring_pts(0, 0, 0.6, 6), -0.1, 0.1, "char", 0.6)
    for k in range(5):
        a = k / 5 * math.tau
        p.box((math.cos(a) * 0.75, math.sin(a) * 0.75, 0.1), (0.3, 0.3, 0.25), "stone", 0.75)
    p.tube((4.0, -2.0, 0.0), (4.0, -2.0, 1.8), 0.05, 0.05, 3, "timber", 0.75, cap=False)
    p.tube((6.0, -2.0, 0.0), (6.0, -2.0, 1.8), 0.05, 0.05, 3, "timber", 0.75, cap=False)
    p.tube((4.0, -2.0, 1.7), (6.0, -2.0, 1.7), 0.04, 0.04, 3, "timber", 0.75, cap=False)
    if lod == 0:
        for k in range(4):
            p.box((4.3 + k * 0.45, -2.0, 1.3), (0.15, 0.05, 0.6), "paint", 0.8, sway=0.2)
        p.quad((-6.0, -1.5, 0.0), (-4.5, 3.5, 0.0), (-4.5, 3.5, 1.4), (-6.0, -1.5, 1.2), "bark", 0.8)


def cliff_dwelling(p, lod):
    # Houses in a cliff (44 m of rock face): rooms of laid mud tucked under an overhang, a round
    # tower, ladders between the terraces, the dark mouths of doorways. Safe from raids and floods.
    with p.made_of("sandstone"):
        # The cliff: a ragged top, flanking buttresses of rock, the overhang sheltering a ledge.
        for x0, x1, h in ((-22.0, -6.0, 22.0), (-6.0, 8.0, 24.0), (8.0, 22.0, 21.0)):
            p.prism([(x0, 3.0), (x1, 3.0), (x1, 14.0), (x0, 14.0)], -0.4, h, "rock", wsh(h, 0.55))
        p.prism([(-22.0, -7.0), (-17.0, -5.0), (-14.0, -1.0), (-14.0, 3.0), (-22.0, 3.0)], -0.4, 20.0, "rock", wsh(20.0, 0.55))
        p.prism([(14.0, 3.0), (14.0, -1.0), (17.0, -6.0), (22.0, -5.0), (22.0, 3.0)], -0.4, 19.0, "rock", wsh(19.0, 0.55))
        p.quad((-14.0, 3.0, 9.0), (14.0, 3.0, 9.0), (14.0, -2.0, 11.0), (-14.0, -2.0, 11.0), "rock", 0.45)   # the overhang's underside
        p.prism([(-14.0, -2.0), (14.0, -2.0), (14.0, 3.0), (-14.0, 3.0)], 11.0, 21.0, "rock", wsh(21.0, 0.6, 11.0))
        p.prism([(-14.0, -4.0), (14.0, -4.0), (14.0, 3.0), (-14.0, 3.0)], -0.4, 2.0, "rock", 0.75)
    with p.made_of("mud"):
        for k, (x, w, h) in enumerate(((-9.0, 5.0, 5.0), (-3.5, 4.0, 6.5), (2.0, 5.0, 4.5), (8.0, 5.0, 6.0))):
            block(p, x, 0.5, w, 4.0, 2.0, 2.0 + h, "daub", wsh(2.0 + h, 0.65, 1.6))
            p.quad((x - 0.4, -1.55, 2.0), (x + 0.4, -1.55, 2.0), (x + 0.4, -1.55, 3.3), (x - 0.4, -1.55, 3.3), "char", 0.5)
            if lod == 0:
                p.quad((x - 1.4, -1.55, 4.0), (x - 0.9, -1.55, 4.0), (x - 0.9, -1.55, 4.6), (x - 1.4, -1.55, 4.6), "char", 0.5)
        cylinder(p, 12.0, -0.5, 2.0, 9.0, 1.8, "daub", n=10 if lod == 0 else 6)
    for x in (-6.0, 5.0):
        for s in (-0.25, 0.25):
            p.tube((x + s, -4.6, -0.2), (x + s, -2.2, 4.2), 0.05, 0.05, 3, "timber", 0.8, cap=False)


def pueblo(p, lod):
    # A pueblo (26 x 18 m): flat-roofed adobe rooms stacked in terraces up to four storeys, each
    # roof the yard of the rooms above, ladders up through roof hatches, roof beams jutting out.
    with p.made_of("mud"):
        for i, (w, d, y) in enumerate(((26.0, 18.0, 0.0), (20.0, 12.0, 3.0), (13.0, 8.0, 5.0), (7.0, 5.0, 6.5))):
            z0, z1 = i * 2.8, (i + 1) * 2.8
            block(p, -i * 1.5, y, w, d, z0 - (0.4 if i == 0 else 0.0), z1, "daub", wsh(z1, 0.65, z0 - 0.4))
            if lod == 0:
                for k in range(int(w / 2.5)):
                    p.box((-i * 1.5 - w / 2 + 1.0 + k * 2.5, y - d / 2 - 0.3, z1 - 0.25), (0.15, 0.7, 0.15), "timber", 0.8)
            openings(p, -i * 1.5, y, w, d, [z0 + 0.1], 0.8, 1.6, max(2, int(w / 6)), sides=(0,), slot="char")
    for i in range(3 if lod == 0 else 1):
        x, y = -i * 1.5 + 4.0, -9.5 + i * 3.5
        for s in (-0.3, 0.3):
            p.tube((x + s, y - 1.0, i * 2.8), (x + s, y, (i + 1) * 2.8 + 1.4), 0.05, 0.05, 3, "timber", 0.8, cap=False)
    if lod == 0:
        dome(p, 10.0, -13.0, 0.0, 1.0, "daub", n=8, rings=2, h=1.1)   # a bread oven


def tower_house_mud(p, lod):
    # A tower house of the mountain deserts (9 x 9 m, seven storeys): mud brick rising in courses,
    # the upper floors whitewashed round the windows, a parapet with crenels of white plaster.
    def half(z):
        # Half the wall's width at height z: the walls lean in as they rise.
        return (6.4 - 0.8 * (z + 0.4) / 22.4) * math.cos(math.pi / 4)

    sides = (0, 1, 2, 3) if lod == 0 else (0,)
    with p.made_of("mud"):
        lathe(p, 0, 0, [(6.4, -0.4), (5.6, 22.0)], 4, "daub", wsh(22.0, 0.6), cap=False, turn=math.pi / 4)
    with p.made_of("plaster"):
        p.prism(ring_pts(0, 0, 5.6, 4, turn=math.pi / 4), 22.0, 22.4, "daub", 0.95)
        crenels(p, 0, 0, 2 * half(22.0), 2 * half(22.0), 22.4, h=0.9, mw=0.5, slot="daub", lod=lod)
        for z in (11.0, 14.2, 17.4, 20.2):
            openings(p, 0, 0, 2 * half(z), 2 * half(z), [z - 0.3], 1.6, 1.8, 2, sides=sides, slot="daub", out=0.04)
    for z in (5.0, 8.0, 11.0, 14.2, 17.4, 20.2):
        openings(p, 0, 0, 2 * half(z), 2 * half(z), [z], 0.9, 1.2, 2, sides=sides, slot="char", out=0.08)
    doorway(p, 0, -half(0.0), 1.2, 2.2)


def tulou(p, lod):
    # A round fortress house of rammed earth (34 m across, four storeys): one family's rooms in
    # every bay round a great ring, a single gate, a tiled roof all round, the ancestral hall in the
    # middle of the courtyard.
    # n facets round, one facing the gate (-y); the inner wall faces the courtyard.
    n = 20 if lod == 0 else 12
    R, r, H = 17.0, 11.0, 12.0
    turn = math.pi / n
    Rf, rf = R * math.cos(turn), r * math.cos(turn)
    with p.made_of("mud"):
        lathe(p, 0, 0, [(R, -0.4), (R, H)], n, "daub", wsh(H, 0.6), cap=False, turn=turn)
        lathe(p, 0, 0, [(r, H), (r, 0.0)], n, "daub", 0.65, cap=False, turn=turn)
    with p.made_of("tile"):
        lathe(p, 0, 0, [(R + 1.2, H - 0.4), ((R + r) / 2, H + 3.0), (r - 1.0, H - 0.6)], n, "thatch", cap=False, turn=turn)
    for k in range(n):
        a = k / n * math.tau
        ux, uy, tx, ty = math.cos(a), math.sin(a), -math.sin(a), math.cos(a)
        gate = abs(math.atan2(uy, ux) + math.pi / 2) < 0.1
        if not gate:
            # A small high window to every family's top room, outside.
            x, y = ux * (Rf + 0.03), uy * (Rf + 0.03)
            p.quad((x - tx * 0.35, y - ty * 0.35, 8.4), (x + tx * 0.35, y + ty * 0.35, 8.4), (x + tx * 0.35, y + ty * 0.35, 9.4),
                   (x - tx * 0.35, y - ty * 0.35, 9.4), "char", 0.5)
        # Inside, the doors and shutters of every bay on every floor open to the courtyard.
        x, y = ux * (rf - 0.03), uy * (rf - 0.03)
        for z in ((0.0, 3.4, 6.4, 9.4) if lod == 0 else (0.0, 6.4)):
            w, h = (0.6, 1.9) if z == 0.0 else (0.8, 1.4)
            p.quad((x + tx * w, y + ty * w, z), (x - tx * w, y - ty * w, z), (x - tx * w, y - ty * w, z + h), (x + tx * w, y + ty * w, z + h),
                   "char", 0.5)
    p.quad((-1.4, -Rf - 0.05, 0.0), (1.4, -Rf - 0.05, 0.0), (1.4, -Rf - 0.05, 3.6), (-1.4, -Rf - 0.05, 3.6), "char", 0.5)
    with p.made_of("plaster"):
        block(p, 0, 2.0, 7.0, 5.0, -0.3, 4.0, "daub", top=False)
    with p.made_of("tile"):
        curved_roof(p, 0, 2.0, 7.0, 5.0, 4.0, 2.0, 0.6, 0.5, "thatch", top=0.3)


def trullo(p, lod):
    # Trulli: whitewashed round rooms under cones of dry-laid grey stone, each cone with its painted
    # sign and a pinnacle, joined into one farmhouse. Built without mortar, so no tax was owed.
    n = 12 if lod == 0 else 8
    for k, (x, y, r) in enumerate(((0.0, 0.0, 2.6), (5.0, 0.6, 2.2), (-4.6, 0.8, 2.2), (1.0, 5.0, 2.0))):
        with p.made_of("plaster"):
            cylinder(p, x, y, -0.4, 2.6, r, "daub", n=n, cap=False)
        with p.made_of("slate"):
            cone(p, x, y, 2.6, r + 0.1, r * 1.8, "thatch", n=n)
        with p.made_of("plaster"):
            lathe(p, x, y, [(0.25, 2.6 + r * 1.8 - 0.3), (0.3, 2.6 + r * 1.8 + 0.3), (0.0, 2.6 + r * 1.8 + 0.7)], 6 if lod == 0 else 4, "daub")
        if lod == 0:
            # The painted sign on the cone's front, just proud of the stone.
            rad = lambda z: (r + 0.1) * (1.0 - (z - 2.6) / (r * 1.8)) + 0.05
            p.quad((x - 0.35, y - rad(3.4), 3.4), (x + 0.35, y - rad(3.4), 3.4), (x + 0.35, y - rad(4.0), 4.0), (x - 0.35, y - rad(4.0), 4.0),
                   "daub", 1.0)
    with p.made_of("plaster"):
        block(p, 0.2, 0.4, 9.0, 3.0, -0.4, 2.4, "daub", top=False)
        slab(p, 0.2, 0.4, 9.0, 3.0, 2.4, 0.2, "daub")
    doorway(p, 0, -2.62, 1.0, 1.9, arch=True)
    openings(p, 0.2, 0.4, 9.0, 3.0, [0.9], 0.6, 0.7, 3, sides=(0,), skip={(0, 1)})


def chalet(p, lod):
    # A mountain chalet (10 x 8 m): a stone ground floor for the beasts, two timber storeys over it,
    # wide eaves weighted with stones against the wind, balconies of carved boards hung with flowers.
    with p.made_of("ashlar"):
        block(p, 0, 0, 10.0, 8.0, -0.6, 3.0, "daub", top=False)
    with p.made_of("logs"):
        block(p, 0, 0, 10.0, 8.0, 3.0, 8.0, "daub", wsh(8.0, 0.75, 2.6), top=False)
        gable(p, 0, 0, 10.0, 8.0, 8.0, 3.0, over=1.6, slot="thatch", ends="daub", across=True)
    if lod == 0:
        # Stones weighting the roof boards, sitting on each slope.
        for k in range(8):
            x = (-4.4, -2.2, 2.2, 4.4)[k % 4]
            p.box((x, -1.5 + (k // 4) * 3.0, 8.0 + 3.0 * (1.0 - abs(x) / 6.6) + 0.2), (0.6, 0.6, 0.5), "rock", 0.8)
    with p.made_of("boards"):
        for z in (3.4, 6.2):
            block(p, 0, -4.6, 10.0, 1.2, z - 0.15, z, "timber", 0.85)
            p.prism([(-5.0, -5.2), (5.0, -5.2), (5.0, -5.1), (-5.0, -5.1)], z, z + 1.0, "paint", 0.9)
        if lod == 0:
            for z in (4.2, 7.0):
                p.box((0, -5.3, z), (9.6, 0.3, 0.3), "crop", 0.9)
    openings(p, 0, 0, 10.0, 8.0, [4.0, 6.8], 1.0, 1.2, 3, 2, sides=(0, 1, 3) if lod == 0 else (0,), out=0.06)
    p.quad((-1.5, -4.05, 0.0), (1.5, -4.05, 0.0), (1.5, -4.05, 2.4), (-1.5, -4.05, 2.4), "char", 0.5)


def log_izba(p, lod):
    # A log house of the northern plains (8 x 7 m): round logs notched at the corners, a steep
    # plank roof, the gable and window frames carved and painted, a great clay stove's chimney.
    with p.made_of("logs"):
        block(p, 0, 0, 8.0, 7.0, -0.3, 3.6, "daub", top=False)
        if lod == 0:
            for z in (0.3, 1.0, 1.7, 2.4, 3.1):
                for sx in (-1, 1):
                    for sy in (-1, 1):
                        p.tube((sx * 4.0, sy * 3.5 - 0.45 * sy, z), (sx * 4.0, sy * 3.5 + 0.45 * sy, z), 0.18, 0.18, 5, "daub", 0.85, cap=False)
    with p.made_of("boards"):
        gable(p, 0, 0, 8.0, 7.0, 3.6, 3.4, over=0.5, slot="thatch", ends="daub", across=True)
        p.prism([(-3.7, -3.6), (3.7, -3.6), (3.7, -3.55), (-3.7, -3.55)], 3.6, 3.85, "paint", 0.95)
        if lod == 0:
            p.tri((-1.2, -3.62, 4.4), (1.2, -3.62, 4.4), (0, -3.62, 6.4), "paint", 0.9)
    openings(p, 0, 0, 8.0, 7.0, [1.2], 0.8, 1.0, 3, 2, sides=(0, 1, 3) if lod == 0 else (0,))
    if lod == 0:
        openings(p, 0, 0, 8.0, 7.0, [1.05], 1.2, 0.12, 3, sides=(0,), slot="paint", out=0.07)
        openings(p, 0, 0, 8.0, 7.0, [2.25], 1.2, 0.16, 3, sides=(0,), slot="paint", out=0.07)
    chimney(p, 1.5, 1.0, 3.0, 7.6, 0.8, "daub")
    with p.made_of("logs"):
        block(p, 5.0, 0.5, 2.0, 3.0, -0.3, 2.4, "daub", top=False)
    pent(p, 5.0, 0.5, 2.0, 3.0, 2.2, 2.8, over=0.2, slot="thatch")
    doorway(p, 5.0, -1.0, 0.9, 1.9)


def bark_longhouse(p, lod):
    # A longhouse of the eastern woodlands (24 x 6 m): a barrel roof of elm bark sheets over bent
    # poles, a door and a smoke hole for each family's hearth along the ridge, a palisade end.
    with p.made_of("reed"):
        vault(p, -12.0, 12.0, 0.0, 3.2, 5.0, 6 if lod == 0 else 4, "thatch", ends="daub")
    with p.made_of("boards"):
        if lod == 0:
            for k in range(1, 8):
                x = -12.0 + k * 3.0
                vault(p, x - 0.07, x + 0.07, 0.0, 3.26, 5.06, 6, "timber")
    for x in (-8.0, -2.5, 3.0, 8.5):
        p.tube((x, 0, 4.7), (x, 0, 5.4), 0.35, 0.3, 5 if lod == 0 else 3, "char", 0.6, cap=False)
    for s in (-1, 1):
        x = s * 12.03
        p.quad((x, -0.6 * s, 0.0), (x, 0.6 * s, 0.0), (x, 0.6 * s, 2.0), (x, -0.6 * s, 2.0), "char", 0.5)
    if lod == 0:
        log_pile(p, 0.0, -5.0, 3, 3.0, 0.16, lod=lod)


def rorbu(p, lod):
    # Fishers' cabins on the shore: red-painted board huts half on piles over the water, sod roofs,
    # racks of cod drying in the wind, a boat drawn up. Lived in only for the winter fishing.
    with p.made_of("barn_red"):
        for k, x in enumerate((-4.0, 4.0)):
            block(p, x, 1.0, 6.0, 5.0, 0.6, 3.4, "daub", wsh(3.4, 0.7, 0.4), top=False)
    with p.made_of("turf"):
        for x in (-4.0, 4.0):
            gable(p, x, 1.0, 6.0, 5.0, 3.4, 2.0, over=0.4, slot="thatch", across=True)
    with p.made_of("barn_red"):
        for x in (-4.0, 4.0):
            poly(p, [(x - 3.0, -1.5, 3.4), (x + 3.0, -1.5, 3.4), (x, -1.5, 5.4)], "daub", 0.85)
            poly(p, [(x + 3.0, 3.5, 3.4), (x - 3.0, 3.5, 3.4), (x, 3.5, 5.4)], "daub", 0.7)
    for x in (-6.5, -1.5, 1.5, 6.5):
        p.tube((x, -1.0, -1.2), (x, -1.0, 0.6), 0.14, 0.12, 4 if lod == 0 else 3, "timber", 0.7, cap=False)
    with p.made_of("boards"):
        block(p, 0, -0.5, 15.0, 7.0, 0.4, 0.6, "timber", 0.8)
    if lod == 0:
        for x in (-5.5, 2.5):
            p.quad((x - 0.4, -1.56, 1.6), (x + 0.4, -1.56, 1.6), (x + 0.4, -1.56, 2.5), (x - 0.4, -1.56, 2.5), "paint", 0.9)
    for x in (-2.4, 5.6):
        doorway(p, x, -1.5, 0.9, 1.8)
    water(p, [(-9.0, -8.0), (9.0, -8.0), (9.0, -2.0), (-9.0, -2.0)])
    for x in (11.0, 14.0):
        p.tube((x, 0.0, -0.2), (x, 0.0, 3.0), 0.08, 0.07, 3, "timber", 0.75, cap=False)
    p.tube((11.0, 0.0, 2.9), (14.0, 0.0, 2.9), 0.05, 0.05, 3, "timber", 0.75, cap=False)
    if lod == 0:
        for k in range(6):
            p.box((11.3 + k * 0.48, 0.0, 2.3), (0.2, 0.08, 1.0), "rope", 0.85, sway=0.3)


def nomad_camp(p, lod):
    # A herders' camp of black tents: long low tents of woven goat hair pitched on poles and guy
    # ropes, side walls rolled up to the breeze, a thorn pen for the flock, saddles and water skins.
    with p.made_of("tar"):
        for k, (x, y) in enumerate(((0.0, 0.0), (9.0, 3.0))):
            p.quad((x - 4.5, y - 3.0, 0.9), (x + 4.5, y - 3.0, 0.9), (x + 4.5, y, 2.4), (x - 4.5, y, 2.4), "cloth", 0.8, sway=0.15)
            p.quad((x + 4.5, y + 3.0, 0.9), (x - 4.5, y + 3.0, 0.9), (x - 4.5, y, 2.4), (x + 4.5, y, 2.4), "cloth", 0.9, sway=0.15)
            poly(p, [(x + 4.5, y - 3.0, 0.9), (x + 4.5, y + 3.0, 0.9), (x + 4.5, y, 2.4)], "cloth", 0.75)
    for x, y in ((0.0, 0.0), (9.0, 3.0)):
        for k in (-3.0, 0.0, 3.0):
            p.tube((x + k, y, 0.0), (x + k, y, 2.4), 0.05, 0.05, 3, "timber", 0.75, cap=False)
        if lod == 0:
            for s in (-1, 1):
                p.tube((x - 4.5, y + s * 3.0, 0.9), (x - 6.0, y + s * 4.5, 0.0), 0.02, 0.02, 3, "rope", 0.8, cap=False)
                p.tube((x + 4.5, y + s * 3.0, 0.9), (x + 6.0, y + s * 4.5, 0.0), 0.02, 0.02, 3, "rope", 0.8, cap=False)
    with p.made_of("felt"):
        p.prism([(a, b) for a, b in _rect(4.0, 2.4)], -0.1, 0.05, "cloth", 0.95)
    palisade_ring(p, lod, -9.0, -3.0, 4.0, 1.1, 18 if lod == 0 else 8)
    if lod == 0:
        with p.made_of("hide"):
            for k in range(3):
                p.blob((2.0 + k * 0.7, -4.0, 0.25), 0.3, 1, "cloth", squash=0.8, rough=0.1)


def houseboat(p, lod):
    # A river family's houseboat: a long hull with a cabin of woven bamboo under an arched mat
    # roof, a stern oar, washing on a line, pots of herbs. A whole household afloat.
    water(p, [(-10.0, -4.0), (10.0, -4.0), (10.0, 4.0), (-10.0, 4.0)])
    with p.made_of("boards"):
        p.prism([(-7.0, 0.0), (-5.6, -1.6), (5.6, -1.6), (7.2, 0.0), (5.6, 1.6), (-5.6, 1.6)], -0.4, 0.6, "timber", 0.8)
    with p.made_of("reed"):
        vault(p, -4.5, 3.5, 0.0, 1.6, 1.9, 5 if lod == 0 else 3, "thatch", z0=0.6, ends="daub")
    p.tube((5.0, 0, 1.6), (8.4, 0, 0.0), 0.06, 0.05, 3, "timber", 0.8)
    p.quad((-4.55, 0.4, 0.6), (-4.55, -0.4, 0.6), (-4.55, -0.4, 1.9), (-4.55, 0.4, 1.9), "char", 0.5)
    if lod == 0:
        for x, y in ((4.0, -1.2), (6.5, 1.2)):
            p.tube((x, y, 0.6), (x, y, 2.3), 0.03, 0.03, 3, "timber", 0.75, cap=False)
        p.tube((4.0, -1.2, 2.2), (6.5, 1.2, 2.2), 0.01, 0.01, 3, "rope", 0.8, cap=False)
        for k in range(3):
            p.box((4.6 + k * 0.7, -0.6 + k * 0.6, 1.8), (0.4, 0.04, 0.6), "cloth" if k % 2 else "paint", 0.9, sway=0.4)


def shanty(p, lod):
    # A shanty quarter's houses: rooms of scrap boards, sheets of rusting corrugated iron and
    # tarpaulin stacked on each other up a slope, wires strung between them, water drums on the
    # roofs. Poor, crowded, built by the people living in it.
    boxes = ((-5.0, 0.0, 4.0, 4.0, 0.0, 2.6), (-0.6, 0.4, 4.4, 3.6, 0.0, 2.4), (3.8, -0.2, 3.6, 4.2, 0.0, 2.7), (-3.0, 0.6, 3.6, 3.2, 2.6, 4.9),
             (2.0, 0.2, 3.8, 3.4, 2.5, 4.8), (-0.4, 4.0, 4.0, 3.6, 0.0, 3.0), (4.6, 4.0, 3.0, 3.4, 0.0, 2.6), (-4.6, 4.2, 3.4, 3.4, 0.0, 2.8))
    for k, (x, y, w, d, z0, z1) in enumerate(boxes):
        if lod != 0 and k >= 6:
            break
        mat = ("boards", "iron", "concrete", "plaster")[k % 4]
        with p.made_of(mat):
            block(p, x, y, w, d, z0 - (0.3 if z0 == 0 else 0.0), z1, "daub", wsh(z1, 0.7, z0 - 0.3), top=False)
        with p.made_of("iron"):
            p.quad((x - w / 2 - 0.2, y - d / 2 - 0.3, z1 + 0.05), (x + w / 2 + 0.2, y - d / 2 - 0.3, z1 + 0.05),
                   (x + w / 2 + 0.2, y + d / 2 + 0.3, z1 + 0.45), (x - w / 2 - 0.2, y + d / 2 + 0.3, z1 + 0.45), "thatch", 0.9)
        p.quad((x - 0.4, y - d / 2 - 0.04, z0), (x + 0.4, y - d / 2 - 0.04, z0), (x + 0.4, y - d / 2 - 0.04, z0 + 1.9), (x - 0.4, y - d / 2 - 0.04, z0 + 1.9),
               "char", 0.5)
        if lod == 0 and k % 3 == 0:
            with p.made_of("glaze"):
                cylinder(p, x + w / 4, y + d / 4, z1 + 0.3, z1 + 1.2, 0.45, "cloth", n=6)
    if lod == 0:
        with p.made_of("tar"):
            p.quad((-7.0, -2.2, 2.2), (-5.5, -2.2, 2.4), (-5.5, -3.6, 1.8), (-7.0, -3.6, 1.6), "cloth", 0.9, sway=0.2)
        p.tube((-6.8, -2.0, 4.8), (5.6, -2.0, 5.0), 0.01, 0.01, 3, "char", 0.6, cap=False)


def container_homes(p, lod):
    # Homes of shipping containers: steel boxes stacked and offset three high, painted bright, cut
    # with wide windows, joined by steel stairs and decks, solar panels on the top box.
    cols = ("barn_red", "glaze", "jade", "steel", "lacquer", "iron")
    boxes = ((-3.0, 0.0, 0.0), (3.2, 0.6, 0.0), (0.0, 0.0, 2.6), (6.0, 0.0, 2.6), (2.0, 0.4, 5.2))
    for k, (x, y, z) in enumerate(boxes):
        with p.made_of(cols[k % len(cols)]):
            block(p, x, y, 6.1, 2.44, z - (0.3 if z == 0 else 0.0), z + 2.6, "daub", 0.9)
        with p.made_of("glass"):
            p.quad((x - 2.0, y - 1.25, z + 0.5), (x + 1.4, y - 1.25, z + 0.5), (x + 1.4, y - 1.25, z + 2.1), (x - 2.0, y - 1.25, z + 2.1), "char", 0.7)
    with p.made_of("solar"):
        p.quad((-0.8, -0.8, 7.9), (4.8, -0.8, 7.9), (4.8, 1.6, 8.6), (-0.8, 1.6, 8.6), "thatch", 1.0)
    with p.made_of("steel"):
        p.quad((8.0, -1.0, 0.0), (9.0, -1.0, 0.0), (9.0, 1.0, 2.6), (8.0, 1.0, 2.6), "stone", 0.85)
        if lod == 0:
            block(p, 3.0, -2.2, 6.0, 1.0, 2.5, 2.62, "stone", 0.85)
    if lod == 0:
        with p.made_of("glass"):
            p.box((3.0, -2.68, 3.1), (6.0, 0.04, 0.9), "char", 0.8)


def eco_tower(p, lod):
    # A tower of the sun age (18 x 18 m, 60 m): stacked glass floors each turned a little on the one
    # below, every terrace planted with trees, solar panels on its crown, a wind rotor on its mast.
    floors = 14 if lod == 0 else 7
    fh = 60.0 / floors
    with p.made_of("concrete"):
        block(p, 0, 0, 24.0, 24.0, -0.5, 1.0, "stone", 0.8)
    for i in range(floors):
        a = i * 0.07
        pts = [(math.cos(a) * x - math.sin(a) * y, math.sin(a) * x + math.cos(a) * y) for x, y in _rect(16.0, 16.0)]
        with p.made_of("glass"):
            p.prism(pts, 1.0 + i * fh, 1.0 + i * fh + fh - 0.6, "daub", 0.9, top=False)
        with p.made_of("concrete"):
            p.prism([(x * 1.16, y * 1.16) for x, y in pts], 1.0 + i * fh + fh - 0.6, 1.0 + (i + 1) * fh, "stone", 0.9)
        if lod == 0 and i % 2 == 0:
            for k in range(2):
                cx, cy = pts[(i + k * 2) % 4]
                p.blob((cx * 1.02, cy * 1.02, 1.0 + (i + 1) * fh + 0.6), 0.9, 1, "leaf", squash=0.9, rough=0.25)
    with p.made_of("solar"):
        top = 1.0 + floors * fh
        p.quad((-7.0, -7.0, top + 0.6), (7.0, -7.0, top + 0.6), (7.0, 7.0, top + 1.6), (-7.0, 7.0, top + 1.6), "thatch", 1.0)
    with p.made_of("marble"):
        # The mast and a vertical-axis wind rotor of three curved blades.
        p.tube((0, 0, top), (0, 0, top + 12.0), 0.3, 0.2, 6 if lod == 0 else 4, "daub", 0.9)
        for k in range(3):
            a = k / 3 * math.tau
            p.box((math.cos(a) * 1.3, math.sin(a) * 1.3, top + 9.0), (0.12, 0.7, 5.0), "daub", 0.95, rot_z=a)


# --- Particular livings ------------------------------------------------------------------

def fish_smokehouse(p, lod):
    # A fishing station: long racks of split fish drying in the wind, a smokehouse with smoke
    # seeping through its roof, barrels of salted catch, nets spread on poles.
    with p.made_of("boards"):
        block(p, 0, 3.0, 6.0, 4.0, -0.3, 2.6, "daub", top=False)
    gable(p, 0, 3.0, 6.0, 4.0, 2.6, 2.2, over=0.4, slot="thatch", ends="daub")
    p.tube((0, 3.0, 4.6), (0, 3.0, 5.2), 0.25, 0.2, 4, "char", 0.6, cap=False)
    doorway(p, 0, 1.0, 1.0, 1.9)
    for r in range(3 if lod == 0 else 1):
        y = -2.0 - r * 2.4
        for x in (-6.0, -2.0, 2.0, 6.0):
            p.tube((x, y, -0.2), (x, y, 2.4), 0.06, 0.05, 3, "timber", 0.75, cap=False)
        p.tube((-6.0, y, 2.3), (6.0, y, 2.3), 0.05, 0.05, 3, "timber", 0.75, cap=False)
        for k in range(14 if lod == 0 else 4):
            p.box((-5.6 + k * (11.2 / (13 if lod == 0 else 3)), y, 1.75), (0.32, 0.06, 1.0), "rope", 0.85, sway=0.25)
    with p.made_of("boards"):
        for k in range(4 if lod == 0 else 1):
            p.tube((5.0 + (k % 2) * 0.8, 3.0 + (k // 2) * 0.8, 0.0), (5.0 + (k % 2) * 0.8, 3.0 + (k // 2) * 0.8, 0.9), 0.35, 0.35, 8, "timber", 0.8)


def salt_works(p, lod):
    # Salt works by the shore: shallow pans where sea water dries to a white crust, a boiling house
    # with its chimney and lead pans, salt heaped to drain and sacked to sell.
    for i in range(3):
        for j in range(2 if lod == 0 else 1):
            x, y = -8.0 + i * 5.2, -6.0 + j * 4.6
            with p.made_of("mud"):
                p.prism([(x + a, y + b) for a, b in _rect(4.8, 4.2)], -0.3, 0.15, "soil", 0.7)
            with p.made_of("glaze" if (i + j) % 2 else "marble"):
                p.prism([(x + a, y + b) for a, b in _rect(4.2, 3.6)], 0.0, 0.18, "cloth", 1.0)
    with p.made_of("brick"):
        block(p, 8.0, 2.0, 7.0, 5.0, -0.3, 3.2, "daub", top=False)
        stack(p, 10.5, 3.5, 9.0, 0.6, 0.45, "daub", n=6 if lod == 0 else 4)
    with p.made_of("tile"):
        gable(p, 8.0, 2.0, 7.0, 5.0, 3.2, 2.0, over=0.3, slot="thatch", ends="daub")
    doorway(p, 8.0, -0.5, 1.2, 2.0)
    with p.made_of("marble"):
        for k in range(3 if lod == 0 else 1):
            cone(p, 3.0 + k * 2.0, 5.0, 0.0, 0.9, 1.3, "cloth", n=6)


def quarry(p, lod):
    # A stone quarry: benches cut down into the hillside, blocks squared and stacked, a timber
    # derrick crane to lift them, the masons' lodge where they are dressed.
    # The hill (its own rock, whatever the land), with a notch cut into it.
    p.prism([(-18.0, -4.0), (-10.0, -6.0), (-9.0, 0.0), (-9.0, 14.0), (-18.0, 14.0)], -0.4, 10.0, "stone", wsh(10.0, 0.55))
    p.prism([(9.0, 0.0), (10.0, -5.0), (18.0, -3.0), (18.0, 14.0), (9.0, 14.0)], -0.4, 9.0, "stone", wsh(9.0, 0.55))
    p.prism([(-9.0, 6.0), (9.0, 6.0), (9.0, 14.0), (-9.0, 14.0)], -0.4, 10.0, "stone", wsh(10.0, 0.55))
    with p.made_of("ashlar"):
        # The fresh-cut benches stepping down the notch, pale against the weathered hill.
        for k, (y0, h) in enumerate(((3.0, 7.0), (0.0, 4.4), (-3.0, 1.8))):
            p.prism([(-9.0, y0), (9.0, y0), (9.0, y0 + 3.0), (-9.0, y0 + 3.0)], -0.4, h, "stone", wsh(h, 0.7))
        for k in range(5 if lod == 0 else 2):
            block(p, -8.0 + k * 1.6, -12.0, 1.4, 1.0, 0.0, 1.0, "stone", 0.85)
            if k < 3:
                block(p, -7.2 + k * 1.6, -12.0, 1.4, 1.0, 1.0, 2.0, "stone", 0.9)
    p.tube((6.0, -11.0, 0.0), (6.0, -11.0, 9.0), 0.2, 0.16, 4 if lod == 0 else 3, "timber", 0.8)
    p.tube((6.0, -11.0, 8.5), (1.0, -8.0, 6.5), 0.14, 0.12, 4 if lod == 0 else 3, "timber", 0.8)
    p.tube((1.0, -8.0, 6.5), (1.0, -8.0, 2.0), 0.02, 0.02, 3, "rope", 0.8, cap=False)
    for s in (-1, 1):
        p.tube((6.0, -11.0, 9.0), (6.0 + s * 3.0, -14.0, 0.0), 0.02, 0.02, 3, "rope", 0.8, cap=False)
    with p.made_of("boards"):
        block(p, -6.0, -16.0, 5.0, 3.5, -0.3, 2.4, "daub", top=False)
    pent(p, -6.0, -16.0, 5.0, 3.5, 2.4, 3.0, over=0.3, slot="thatch")


def shipyard(p, lod):
    # A shipyard: a ship's hull in frame on the slipway shored up with props, a gantry over it, the
    # mould loft and sawpits in sheds, stacks of seasoning oak, the river beyond.
    water(p, [(-16.0, 8.0), (16.0, 8.0), (16.0, 14.0), (-16.0, 14.0)])
    with p.made_of("ashlar"):
        p.quad((-2.5, -10.0, 0.05), (2.5, -10.0, 0.05), (2.5, 9.0, -0.4), (-2.5, 9.0, -0.4), "stone", 0.8)
    with p.made_of("boards"):
        # The hull's frames, U-shaped ribs rising from the keel, fuller amidships; the planking is
        # on one side only, part way up, as the shipwrights left it.
        n, seg = (8, 6) if lod == 0 else (5, 4)

        def frame(k):
            y = -8.0 + k * 14.0 / (n - 1)
            f = math.sin(math.pi * (k + 0.5) / n) ** 0.6
            R, H = 2.6 * f + 0.3, 4.2 * f + 0.6
            return y, [(-R * math.cos(math.pi * i / seg), 0.8 + H * (1.0 - math.sin(math.pi * i / seg))) for i in range(seg + 1)]

        frames = [frame(k) for k in range(n)]
        for y, arc in frames:
            for (u0, z0), (u1, z1) in zip(arc, arc[1:]):
                p.quad((u0, y - 0.12, z0), (u1, y - 0.12, z1), (u1, y + 0.12, z1), (u0, y + 0.12, z0), "timber", 0.8, both=True)
        for (ya, arca), (yb, arcb) in zip(frames[1:], frames[2:-1]):
            for i in range(seg // 2, seg - (1 if lod == 0 else 2)):
                p.quad((arca[i][0], ya, arca[i][1]), (arcb[i][0], yb, arcb[i][1]), (arcb[i + 1][0], yb, arcb[i + 1][1]),
                       (arca[i + 1][0], ya, arca[i + 1][1]), "timber", 0.88, both=True)
        p.tube((0, -9.0, 0.8), (0, 7.5, 0.8), 0.2, 0.2, 4, "timber", 0.8)
        if lod == 0:
            for s in (-1, 1):
                for k in range(4):
                    p.tube((s * 2.4, -6.0 + k * 3.5, 2.4), (s * 4.5, -6.0 + k * 3.5, 0.0), 0.08, 0.08, 3, "timber", 0.75, cap=False)
        for x in (-4.5, 4.5):
            p.tube((x, -9.0, 0.0), (x, -9.0, 9.0), 0.2, 0.2, 4, "timber", 0.8, cap=False)
            p.tube((x, 6.0, 0.0), (x, 6.0, 9.0), 0.2, 0.2, 4, "timber", 0.8, cap=False)
        p.tube((-4.5, -9.0, 9.0), (4.5, -9.0, 9.0), 0.18, 0.18, 4, "timber", 0.8, cap=False)
        p.tube((-4.5, 6.0, 9.0), (4.5, 6.0, 9.0), 0.18, 0.18, 4, "timber", 0.8, cap=False)
        block(p, -11.0, -4.0, 6.0, 12.0, -0.3, 3.4, "daub", top=False)
    with p.made_of("tile"):
        gable(p, -11.0, -4.0, 6.0, 12.0, 3.4, 2.2, over=0.3, slot="thatch", ends="daub", across=True)
    log_pile(p, 10.0, -6.0, 4, 6.0, 0.3, along_x=False, lod=lod)


def dye_works(p, lod):
    # A dye works: rows of vats of woad blue, madder red and green, the boiling house, lengths
    # of dyed cloth hung on high frames to dry like banners. Colour sold by the bolt.
    colours = ("glaze", "lacquer", "jade", "glaze", "barn_red", "lacquer")
    for k in range(6 if lod == 0 else 3):
        x, y = -6.0 + (k % 3) * 3.0, -3.0 + (k // 3) * 3.0
        with p.made_of("boards"):
            cylinder(p, x, y, -0.3, 1.0, 1.1, "timber", n=8 if lod == 0 else 6, cap=False)
        with p.made_of(colours[k]):
            p.prism(ring_pts(x, y, 1.0, 8 if lod == 0 else 6), 0.0, 0.85, "cloth", 0.85)
    with p.made_of("brick"):
        block(p, 6.0, 0.0, 6.0, 5.0, -0.3, 3.0, "daub", top=False)
        chimney(p, 7.5, 1.0, 3.0, 6.5, 0.7, "daub")
    with p.made_of("tile"):
        gable(p, 6.0, 0.0, 6.0, 5.0, 3.0, 1.8, over=0.3, slot="thatch", ends="daub")
    doorway(p, 6.0, -2.5, 1.2, 2.0)
    for x in (-8.0, -1.0):
        p.tube((x, 5.0, 0.0), (x, 5.0, 4.4), 0.07, 0.06, 3, "timber", 0.75, cap=False)
    p.tube((-8.0, 5.0, 4.35), (-1.0, 5.0, 4.35), 0.05, 0.05, 3, "timber", 0.75, cap=False)
    for k in range(4 if lod == 0 else 2):
        x0 = -7.8 + k * 1.7
        with p.made_of(colours[k + 1]):
            p.quad((x0, 5.0, 1.0), (x0 + 1.4, 5.0, 1.0), (x0 + 1.4, 5.0, 4.3), (x0, 5.0, 4.3), "cloth", 0.95, sway=0.3)


def winery(p, lod):
    # A vineyard and its winery: rows of vines on trellis wires up the slope, the press house of
    # plastered stone with a tiled roof, the cellar door in the bank, barrels in the yard.
    for r in range(6 if lod == 0 else 3):
        y = -10.0 + r * 2.0
        for x in (-10.0, -4.0, 2.0):
            p.tube((x, y, -0.2), (x, y, 1.5), 0.04, 0.04, 3, "timber", 0.75, cap=False)
        p.tube((-10.0, y, 1.3), (2.0, y, 1.3), 0.015, 0.015, 3, "char", 0.6, cap=False)
        p.prism([(-10.0, y - 0.35), (2.0, y - 0.35), (2.0, y + 0.35), (-10.0, y + 0.35)], 0.5, 1.4, "leaf2", 0.9)
    with p.made_of("plaster"):
        block(p, 8.0, 0.0, 8.0, 6.0, -0.3, 3.6, "daub", top=False)
    with p.made_of("tile"):
        hip(p, 8.0, 0.0, 8.0, 6.0, 3.6, 1.8, over=0.4, slot="thatch")
    doorway(p, 8.0, -3.0, 2.0, 2.4, arch=True)
    openings(p, 8.0, 0.0, 8.0, 6.0, [1.2], 0.8, 1.0, 3, sides=(1,), slot="paint")
    if lod == 0:
        with p.made_of("boards"):
            for k in range(4):
                p.tube((5.0 + k * 1.0, -5.0, 0.5), (5.0 + k * 1.0, -6.1, 0.5), 0.5, 0.5, 8, "timber", 0.8)


def railway_station(p, lod):
    # A railway station of the steam age: a brick booking hall with a clock, a train shed of iron
    # and glass arching over the platforms, the rails running out, a water tower for the engines.
    with p.made_of("brick"):
        block(p, 0, -10.0, 26.0, 8.0, -0.4, 8.0, "daub", wsh(8.0, 0.65), top=False)
        block(p, 0, -10.0, 5.0, 5.0, -0.4, 16.0, "daub", wsh(16.0, 0.65))
    with p.made_of("slate"):
        hip(p, 0, -10.0, 26.0, 8.0, 8.0, 3.0, over=0.4, slot="thatch")
        hip(p, 0, -10.0, 5.0, 5.0, 16.0, 3.4, over=0.3, slot="thatch")
    with p.made_of("plaster"):
        rose(p, 0, -12.55, 13.6, 1.1, 12 if lod == 0 else 8, "cloth")
    with p.made_of("glass"):
        vault(p, -14.0, 14.0, 4.0, 10.0, 7.0, 8 if lod == 0 else 5, "thatch", z0=4.0)
        openings(p, 0, -10.0, 26.0, 8.0, [1.2, 4.6], 1.2, 2.2, 8, sides=(0,), skip={(0, 3), (0, 4)}, slot="char")
    with p.made_of("iron"):
        if lod == 0:
            for k in range(8):
                x = -14.0 + k * 4.0
                vault(p, x - 0.1, x + 0.1, 4.0, 10.06, 7.06, 8, "paint", z0=4.0)
        for x in (-14.0, -7.0, 0.0, 7.0, 14.0):
            for y in (-6.0, 14.0):
                p.box((x, y, 2.0), (0.3, 0.3, 4.0), "stone", 0.8)
    with p.made_of("ashlar"):
        for y in (0.0, 8.0):
            block(p, 0, y, 28.0, 3.0, -0.3, 0.9, "stone", 0.85)
    with p.made_of("steel"):
        for y in (4.0, 11.5):
            for s in (-0.7, 0.7):
                p.box((10.0, y + s, 0.08), (60.0, 0.12, 0.12), "stone", 0.85)
        for sx in (-1.4, 1.4):
            for sy in (-1.4, 1.4):
                p.tube((22.0 + sx, -10.0 + sy, 0.0), (22.0 + sx, -10.0 + sy, 8.0), 0.15, 0.15, 4, "stone", 0.75, cap=False)
        cylinder(p, 22.0, -10.0, 8.0, 11.0, 2.2, "stone", n=10 if lod == 0 else 6)
    doorway(p, 0, -14.0, 2.2, 3.2, arch=True)


def gasworks(p, lod):
    # A gasworks: two great telescoping gasholders in their iron frames, the retort house with
    # its chimneys where coal is baked into gas, coke heaped in the yard. Light for the streets.
    n = 16 if lod == 0 else 8
    for x, h in ((-10.0, 16.0), (10.0, 11.0)):
        with p.made_of("iron"):
            cylinder(p, x, 4.0, -0.4, h, 8.0, "daub", n=n, cap=True)
        with p.made_of("steel"):
            for k in range(8 if lod == 0 else 4):
                a = k / (8 if lod == 0 else 4) * math.tau
                p.tube((x + math.cos(a) * 8.6, 4.0 + math.sin(a) * 8.6, -0.3), (x + math.cos(a) * 8.6, 4.0 + math.sin(a) * 8.6, 20.0), 0.25, 0.22, 4,
                       "stone", 0.8, cap=False)
            lathe(p, x, 4.0, [(8.6, 19.6), (8.6, 20.0)], n, "stone", 0.8, cap=False)
            if lod == 0:
                lathe(p, x, 4.0, [(8.6, 10.0), (8.6, 10.4)], n, "stone", 0.8, cap=False)
    with p.made_of("brick"):
        block(p, 0, -14.0, 24.0, 8.0, -0.4, 8.0, "daub", top=False)
        for x in (-8.0, 8.0):
            stack(p, x, -14.0, 20.0, 0.9, 0.6, "daub", n=8 if lod == 0 else 4)
    with p.made_of("slate"):
        gable(p, 0, -14.0, 24.0, 8.0, 8.0, 2.6, over=0.3, slot="thatch", ends="daub")
    openings(p, 0, -14.0, 24.0, 8.0, [1.2], 1.8, 3.4, 6, sides=(0,), slot="char")
    with p.made_of("basalt"):
        lathe(p, 16.0, -14.0, [(4.0, -0.3), (2.0, 2.0), (0.0, 2.4)], 8 if lod == 0 else 5, "rock", cap=False)


def container_port(p, lod):
    # A container port: a ship-to-shore gantry crane straddling the quay with its boom out over a
    # ship at the berth, stacks of steel boxes in every colour. The world's trade in boxes.
    water(p, [(-30.0, 10.0), (30.0, 10.0), (30.0, 24.0), (-30.0, 24.0)])
    with p.made_of("concrete"):
        p.prism([(-30.0, -20.0), (30.0, -20.0), (30.0, 10.0), (-30.0, 10.0)], -0.4, 0.1, "stone", 0.85)
    with p.made_of("lacquer"):
        for sx in (-6.0, 6.0):
            for sy in (0.0, 9.0):
                p.box((sx, sy, 15.0), (1.0, 1.0, 30.0), "paint", 0.85)
            p.box((sx, 4.5, 30.5), (1.0, 10.0, 1.2), "paint", 0.9)
            if lod == 0:
                p.box((sx, 4.5, 12.0), (0.6, 9.0, 0.6), "paint", 0.85)
        p.box((0, 10.0, 31.6), (3.0, 40.0, 1.6), "paint", 0.9)
        block(p, 0, 0.0, 4.0, 3.0, 28.0, 30.0, "stone", 0.85)
    with p.made_of("tar"):
        # The ship at the berth, its deck stacked with boxes, the bridge at the stern.
        p.prism([(-26.0, 12.0), (18.0, 12.0), (24.0, 17.0), (18.0, 22.0), (-26.0, 22.0)], -0.6, 3.0, "daub", 0.8)
    with p.made_of("plaster"):
        block(p, -22.0, 17.0, 4.0, 9.0, 3.0, 12.0, "daub", 0.9)
    cols = ("barn_red", "glaze", "jade", "steel", "lacquer", "iron", "gold", "plaster")
    for k in range(18 if lod == 0 else 6):
        i, j = k % 6, k // 6
        x, y = -26.0 + i * 3.0 + (14.0 if i >= 3 else 0.0), -14.0 + j * 6.5
        h = 1 + (k * 7) % 3
        with p.made_of(cols[(k * 3) % len(cols)]):
            block(p, x, y, 2.44, 6.1, 0.1, 0.1 + 2.6 * h, "daub", 0.9)
    for k in range(6 if lod == 0 else 2):
        with p.made_of(cols[(k * 5 + 1) % len(cols)]):
            block(p, -15.0 + k * 6.4, 17.0, 6.1, 7.3, 3.0, 3.0 + 2.6 * (1 + k % 2), "daub", 0.9)


def airfield(p, lod):
    # An airfield: a curved hangar with its doors open on an aircraft, the control tower with its
    # glass cab, the runway marked out on the grass. The world shrinks to hours.
    n = 8 if lod == 0 else 5
    with p.made_of("iron"):
        vault(p, -12.0, 12.0, 0.0, 12.0, 10.0, n, "thatch", axis="y", cx=-18.0)
    with p.made_of("steel"):
        # The closed back end; the front (-y) stands open.
        arc = [(-12.0 * math.cos(math.pi * k / n), 10.0 * math.sin(math.pi * k / n)) for k in range(n + 1)]
        poly(p, [(-18.0 + u, 12.0, z) for u, z in reversed(arc)], "daub", 0.8)
    with p.made_of("plaster"):
        # A twin-engined aircraft, nose out of the door.
        p.box((-18.0, -2.0, 1.6), (2.0, 14.0, 1.8), "daub", 0.95)
        p.box((-18.0, -4.0, 2.0), (16.0, 2.6, 0.3), "daub", 0.95)
        p.box((-18.0, 4.2, 2.6), (5.0, 1.2, 0.2), "daub", 0.95)
        p.box((-18.0, 4.4, 3.6), (0.2, 1.2, 2.2), "paint", 0.95)
        for sx in (-4.0, 4.0):
            p.tube((-18.0 + sx, -6.0, 1.9), (-18.0 + sx, -3.0, 1.9), 0.5, 0.5, 6 if lod == 0 else 4, "daub", 0.9)
    with p.made_of("concrete"):
        block(p, 4.0, 10.0, 5.0, 5.0, -0.4, 14.0, "daub", wsh(14.0, 0.7))
        slab(p, 4.0, 10.0, 7.4, 7.4, 17.0, 0.4, "thatch")
        block(p, 4.0, 10.0, 7.0, 7.0, 14.0, 14.4, "stone", 0.85)
    with p.made_of("glass"):
        p.prism([(4.0 + a, 10.0 + b) for a, b in _rect(7.0, 7.0)], 14.4, 17.0, "char", 0.75, top=False)
    with p.made_of("tar"):
        p.prism([(a + 20.0, b) for a, b in _rect(18.0, 70.0)], -0.3, 0.05, "stone", 0.9)
        p.prism([(a - 18.0, b - 19.0) for a, b in _rect(24.0, 14.0)], -0.3, 0.05, "stone", 0.9)
        p.prism([(a + 2.0, b - 21.0) for a, b in _rect(18.0, 6.0)], -0.3, 0.05, "stone", 0.9)
    if lod == 0:
        with p.made_of("plaster"):
            for k in range(8):
                y = -30.0 + k * 8.0
                p.quad((19.7, y, 0.07), (20.3, y, 0.07), (20.3, y + 4.0, 0.07), (19.7, y + 4.0, 0.07), "stone", 1.0)


def launch_pad(p, lod):
    # A launch site: the service tower beside a tall rocket on its pad, the flame trench, the
    # spheres of fuel and oxidiser, the crawlerway from the assembly hall. A people reaching space.
    with p.made_of("concrete"):
        block(p, 0, 0, 30.0, 30.0, -0.5, 3.0, "stone", wsh(3.0, 0.6))
        p.quad((-4.0, -15.05, 0.0), (4.0, -15.05, 0.0), (4.0, -15.05, 3.0), (-4.0, -15.05, 3.0), "char", 0.4)
        block(p, -30.0, 0.0, 16.0, 20.0, -0.4, 34.0, "daub", wsh(34.0, 0.75))
        p.quad((-21.95, 4.0, 0.0), (-21.95, -4.0, 0.0), (-21.95, -4.0, 28.0), (-21.95, 4.0, 28.0), "stone", 0.7)
    with p.made_of("tar"):
        p.prism([(-18.5 + a, b) for a, b in _rect(7.0, 10.0)], -0.3, 0.05, "stone", 0.9)
    with p.made_of("plaster"):
        lathe(p, 0, 0, [(2.4, 3.0), (2.4, 38.0), (1.8, 44.0), (0.0, 48.0)], 10 if lod == 0 else 6, "daub")
        for k in range(4):
            a = k / 4 * math.tau + math.pi / 4
            p.tri((math.cos(a) * 2.3, math.sin(a) * 2.3, 3.0), (math.cos(a) * 4.0, math.sin(a) * 4.0, 3.0), (math.cos(a) * 2.3, math.sin(a) * 2.3, 9.0),
                  "daub", 0.9, both=True)
    with p.made_of("tar"):
        lathe(p, 0, 0, [(2.42, 20.0), (2.42, 21.4)], 10 if lod == 0 else 6, "stone", 0.8, cap=False)
    with p.made_of("lacquer"):
        for sx in (-1.6, 1.6):
            for sy in (-1.6, 1.6):
                p.box((7.0 + sx, sy, 24.0), (0.5, 0.5, 42.0), "paint", 0.85)
        if lod == 0:
            for z in range(6, 45, 6):
                block(p, 7.0, 0.0, 3.6, 3.6, z, z + 0.4, "paint", 0.85, top=False)
            for z in (20.0, 34.0):
                p.box((4.6, 0.0, z), (3.6, 1.2, 0.6), "paint", 0.85)
    with p.made_of("marble"):
        for y in (11.0, -11.0):
            sphere(p, 11.0, y, 6.4, 3.2, 10 if lod == 0 else 6, 5 if lod == 0 else 3, "daub")
            if lod == 0:
                for sx in (-1.6, 1.6):
                    p.tube((11.0 + sx, y, 3.0), (11.0 + sx, y, 5.0), 0.2, 0.2, 4, "stone", 0.8, cap=False)
