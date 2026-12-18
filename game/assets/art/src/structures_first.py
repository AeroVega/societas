# Built From Every Age: the first peoples. Bands that hunt, fish and gather build from what the
# land around the camp gives them that season: brush and boughs, bark and reed, grass, hides, bone
# and antler, turf, snow and the rock itself. What they raise still says where they live and how:
# a desert band's windbreaks, a plains camp of painted cones, a whaling house roofed on jawbones, a
# house in a rainforest tree, a cave with a wall across its mouth. Every purpose a later town has
# a building for, a band has a place for: a knapping floor, a fish weir, a cache out of the bears'
# reach, a painted cave, a sweat lodge, a council fire, a dance ground, a canoe landing.
#
# Natural stone uses the "stone" slot (the land's own stone): on a building, "rock" is roofing.
# "cloth" and "paint" take the people's accent and trim colours, so a band's streamers, masks and
# painted hides are its own.
import math

from societas_art import _rect
from structures_kit import wsh, poly, block, gable, lathe, dome, vault, cone, cylinder, ring_pts
from structures_work import water
from structures_civic import palisade_ring


# --- Shared parts -------------------------------------------------------------------------------

class At:
    # A local frame at (x, y) turned by a: u across, v back (the front faces -v), z up.
    def __init__(self, x, y, a=0.0):
        self.x, self.y, self.c, self.s = x, y, math.cos(a), math.sin(a)

    def __call__(self, u, v, z=0.0):
        return (self.x + u * self.c - v * self.s, self.y + u * self.s + v * self.c, z)


def facing_in(t):
    # The turn for a frame placed at angle t round a centre so that its front faces the centre.
    return t - math.pi / 2


def hearth(p, x, y, lod, r=0.6, stones=5):
    # A fire: a ring of stones round the embers (which glow where people live) and a few sticks.
    p.prism(ring_pts(x, y, r, 6), -0.05, 0.06, "char", 0.6)
    if lod == 0:
        for k in range(stones):
            a = k / stones * math.tau
            p.box((x + math.cos(a) * (r + 0.12), y + math.sin(a) * (r + 0.12), 0.08), (0.32, 0.26, 0.2), "stone", 0.75, rot_z=a)
        for k in range(3):
            a = k / 3 * math.tau + 0.4
            p.tube((x + math.cos(a) * r * 0.9, y + math.sin(a) * r * 0.9, 0.05), (x - math.cos(a) * 0.1, y - math.sin(a) * 0.1, 0.3), 0.05, 0.04, 3,
                   "bark", 0.6, cap=False)


def stone(p, x, y, w, d, h, slot="stone", shade=0.78, a=0.0):
    # A boulder or laid stone: a block with no floor (10 triangles).
    c, s = math.cos(a), math.sin(a)
    p.prism([(x + u * c - v * s, y + u * s + v * c) for u, v in _rect(w, d)], -0.1, h, slot, shade)


def cairn(p, x, y, h, lod, slot="stone"):
    # Stones piled to mark a place: three blocks, each smaller (one at LOD1).
    stone(p, x, y, 0.9, 0.8, h * 0.45, slot, 0.72)
    if lod == 0:
        stone(p, x + 0.05, y - 0.03, 0.65, 0.6, h * 0.8, slot, 0.8, a=0.4)
        stone(p, x - 0.03, y, 0.4, 0.38, h, slot, 0.88, a=0.9)


def arc_wall(p, cx, cy, r, a0, a1, h, n, slot="leaf2", lean=0.35, jag=0.25):
    # A crescent of piled brush (a windbreak, a thorn hedge): a leaning band, lower at its ends,
    # its top ragged; seen from both sides.
    pts = []
    for i in range(n + 1):
        a = a0 + (a1 - a0) * i / n
        hh = h * (1.0 - jag * ((i * 7) % 3) / 2.0)
        taper = math.sin(math.pi * i / n) ** 0.4 if (a1 - a0) < math.tau - 0.01 else 1.0
        pts.append((cx + math.cos(a) * r, cy + math.sin(a) * r, cx + math.cos(a) * (r - lean), cy + math.sin(a) * (r - lean), max(0.25, hh * taper)))
    for (x0, y0, tx0, ty0, h0), (x1, y1, tx1, ty1, h1) in zip(pts, pts[1:]):
        p.quad((x0, y0, -0.1), (x1, y1, -0.1), (tx1, ty1, h1), (tx0, ty0, h0), slot, wsh(h, 0.5), both=True)


def rack(p, x0, x1, y, h, lod, n=6, slot="rope", size=(0.26, 0.06, 0.8)):
    # A drying rack: two posts, a rail, and what hangs from it (fish, meat, hides, roots).
    for x in (x0, x1):
        p.tube((x, y, -0.2), (x, y, h), 0.06, 0.05, 3, "timber", 0.75, cap=False)
    p.tube((x0, y, h - 0.1), (x1, y, h - 0.1), 0.04, 0.04, 3, "timber", 0.75, cap=False)
    if lod == 0:
        for k in range(n):
            x = x0 + (x1 - x0) * (k + 0.5) / n
            p.box((x, y, h - 0.15 - size[2] / 2), size, slot, 0.85, sway=0.25)


def skull(p, x, y, z, r=0.22):
    # A skull or a horned head on a post: bone, a squashed ball (20 triangles).
    with p.made_of("bone"):
        p.blob((x, y, z), r, 0, "daub", squash=0.8, rough=0.12)


def hull(p, f, L, W, H, slot, inside="char", z=0.0):
    # A small boat in frame f (bow along +u), its keel at z: pointed ends, the hollow shown dark.
    hl, hw = L / 2, W / 2
    pts = [(-hl, 0.0), (-hl * 0.7, -hw), (hl * 0.7, -hw), (hl, 0.0), (hl * 0.7, hw), (-hl * 0.7, hw)]
    p.prism([f(u, v)[:2] for u, v in pts], z - 0.05, z + H, slot, wsh(z + H, 0.6, z - 0.05), bottom=z > 0.0)
    top = z + H + 0.01
    p.quad(f(-hl * 0.6, -hw * 0.7, top), f(hl * 0.6, -hw * 0.7, top), f(hl * 0.6, hw * 0.7, top), f(-hl * 0.6, hw * 0.7, top), inside, 0.5)


def rock_wall(p, x0, x1, y, depth, h0, h1, n, slot="stone", jag=0.7):
    # A face of living rock along x, its front near y: n columns of uneven height and reach, so the
    # skyline and the foot are ragged (10 triangles a column).
    for k in range(n):
        xa, xb = x0 + (x1 - x0) * k / n, x0 + (x1 - x0) * (k + 1) / n
        f = (k * 0.618) % 1.0
        h = h0 + (h1 - h0) * f
        ya, yb = y + jag * (((k * 5) % 3) / 2.0 - 0.5), y + jag * ((((k + 1) * 5) % 3) / 2.0 - 0.5) * 0.6
        p.prism([(xa, ya), (xb, yb), (xb, y + depth), (xa, y + depth)], -0.4, h, slot, wsh(h, 0.5))


def crag(p, x, y, z, r, lod, slot="stone", squash=0.75):
    # A rounded mass of rock (a hilltop, a boulder): a rough ball, finer close up.
    p.blob((x, y, z), r, 1 if lod == 0 else 0, slot, squash=squash, rough=0.3)


def tipi(p, x, y, r, h, lod, band="tile", n=None, door_a=-math.pi / 2):
    # A cone of hides over poles: a painted band, the door, smoke flaps and the poles crossed above.
    n = n or (10 if lod == 0 else 7)
    rad = lambda z: r * (1.0 - (z + 0.1) / h) + 0.03
    with p.made_of("hide"):
        cone(p, x, y, -0.1, r, h, "daub", n=n)
    if band:
        with p.made_of(band):
            lathe(p, x, y, [(rad(0.5), 0.5), (rad(1.2), 1.2)], n, "paint", 0.9, cap=False)
    if lod == 0:
        with p.made_of("tar"):
            lathe(p, x, y, [(rad(h * 0.62), h * 0.62), (rad(h * 0.7), h * 0.7)], n, "paint", 0.9, cap=False)
    c, s = math.cos(door_a), math.sin(door_a)
    tx, ty = -s, c
    d0, d1 = rad(0.0) + 0.02, rad(1.4) + 0.02
    p.quad((x + c * d0 - tx * 0.45, y + s * d0 - ty * 0.45, 0.0), (x + c * d0 + tx * 0.45, y + s * d0 + ty * 0.45, 0.0),
           (x + c * d1 + tx * 0.3, y + s * d1 + ty * 0.3, 1.4), (x + c * d1 - tx * 0.3, y + s * d1 - ty * 0.3, 1.4), "char", 0.5)
    for k in range(6 if lod == 0 else 3):
        a = k / (6 if lod == 0 else 3) * math.tau + 0.3
        ca, sa = math.cos(a), math.sin(a)
        p.tube((x + ca * rad(h * 0.8), y + sa * rad(h * 0.8), h * 0.8), (x - ca * 0.35, y - sa * 0.35, h + 1.0), 0.04, 0.03, 3, "timber", 0.8,
               cap=False)


def beehive(p, x, y, r, lod, mat="reed", door_a=-math.pi / 2):
    # A tall domed hut of grass or reed thatch on a frame of bent poles, a low door.
    n = 10 if lod == 0 else 6
    H = r * 1.55
    prof = [(r, -0.2), (r * 1.02, H * 0.22), (r * 0.9, H * 0.48), (r * 0.66, H * 0.72), (r * 0.3, H * 0.92), (0.0, H)]
    with p.made_of(mat):
        lathe(p, x, y, prof, n, "thatch")
    if lod == 0:
        lathe(p, x, y, [(r * 0.92, H * 0.45), (r * 0.9, H * 0.5)], n, "rope", 0.75, cap=False)
    c, s = math.cos(door_a), math.sin(door_a)
    tx, ty = -s, c
    d = r * math.cos(math.pi / n) + 0.04
    p.quad((x + c * d - tx * 0.4, y + s * d - ty * 0.4, 0.0), (x + c * d + tx * 0.4, y + s * d + ty * 0.4, 0.0),
           (x + c * d + tx * 0.3, y + s * d + ty * 0.3, 1.1), (x + c * d - tx * 0.3, y + s * d - ty * 0.3, 1.1), "char", 0.5)


def tree(p, x, y, h, r, lod, crowns=2):
    # A great tree: a trunk, two boughs and a crown of leaf clumps.
    p.tube((x, y, -0.3), (x, y, h), r, r * 0.55, 7 if lod == 0 else 5, "bark", wsh(h, 0.55))
    for k in range(2 if lod == 0 else 0):
        a = k * math.pi + 0.6
        p.tube((x, y, h * 0.62), (x + math.cos(a) * h * 0.28, y + math.sin(a) * h * 0.28, h * 0.86), r * 0.4, r * 0.22, 4, "bark", 0.7)
    for k in range(crowns if lod == 0 else 1):
        a = k / max(crowns, 1) * math.tau
        o = h * 0.18 if crowns > 1 else 0.0
        p.blob((x + math.cos(a) * o, y + math.sin(a) * o, h + 0.6 - k * 0.5), h * 0.3, 1, "leaf", squash=0.75, rough=0.25, sway=0.15)


def beast(p, x, y, z, s, mat):
    # A painted animal on a wall facing -y: body, neck and head, four legs (flat, a hand's breadth proud).
    with p.made_of(mat):
        q = lambda u, w: (x + u * s, y, z + w * s)
        poly(p, [q(-1.0, 0.0), q(0.8, 0.0), q(1.0, 0.45), q(0.6, 0.75), q(-0.5, 0.8), q(-1.0, 0.5)], "paint", 0.95)
        poly(p, [q(0.8, 0.35), q(1.45, 0.45), q(1.5, 0.75), q(1.0, 0.8)], "paint", 0.95)
        for u in (-0.85, -0.55, 0.45, 0.7):
            poly(p, [q(u - 0.08, -0.55), q(u + 0.08, -0.55), q(u + 0.1, 0.05), q(u - 0.1, 0.05)], "paint", 0.95)


# --- Homes --------------------------------------------------------------------------------------

def windbreak_camp(p, lod):
    # A desert band's camp (22 m): crescents of piled brush against the wind, each sheltering a
    # family's sleeping hollows and its fire, a shade of boughs on four forked posts for the heat of
    # the day, wooden dishes and digging sticks, spears on a rest.
    for k, (x, y, r, a) in enumerate(((-5.5, 1.0, 3.2, 0.2), (4.0, 3.0, 2.8, 0.5), (1.0, -5.0, 2.6, -0.3))):
        arc_wall(p, x, y, r, a + 0.15 * math.pi, a + 0.95 * math.pi, 1.4, 8 if lod == 0 else 4, "leaf2" if k % 2 else "bark")
        if lod == 0:
            arc_wall(p, x, y, r + 0.4, a + 0.25 * math.pi, a + 0.85 * math.pi, 0.9, 5, "bark" if k % 2 else "leaf2", lean=0.2)
        for j in range(2 if lod == 0 else 1):
            p.prism(ring_pts(x - 0.8 + j * 1.6, y + 0.6, 0.75, 6), -0.1, 0.03, "soil", 0.55)
        hearth(p, x + math.cos(a - 0.5 * math.pi) * 1.4, y + math.sin(a - 0.5 * math.pi) * 1.4, lod, r=0.4, stones=0)
    # The shade.
    for sx in (-1.6, 1.6):
        for sy in (-1.3, 1.3):
            p.tube((8.0 + sx, -4.0 + sy, -0.2), (8.0 + sx, -4.0 + sy, 2.0), 0.07, 0.06, 3, "bark", 0.7, cap=False)
    p.quad((6.0, -5.6, 2.0), (10.0, -5.6, 2.0), (10.0, -2.4, 2.05), (6.0, -2.4, 2.05), "leaf2", 0.9, both=True)
    if lod == 0:
        for k in range(4):
            p.tube((6.2 + k * 1.2, -5.8, 2.1), (6.4 + k * 1.2, -2.2, 2.15), 0.05, 0.05, 3, "bark", 0.7, cap=False)
        for k in range(3):
            p.box((-1.0 + k * 0.7, -1.4, 0.06), (0.5, 0.25, 0.1), "timber", 0.85, rot_z=0.3 * k)
        for k in range(4):
            p.tube((-8.6 + k * 0.15, -3.0, 0.0), (-8.0 + k * 0.1, -3.4, 2.4), 0.025, 0.02, 3, "timber", 0.8, cap=False)


def bark_lean_to(p, lod):
    # A forest camp (14 m): three lean-tos of bark sheets on a ridge pole and forked posts, open to a
    # shared fire, their sides closed with boughs, beds of fir tips, a log at the back of each.
    hearth(p, 0, 0, lod, r=0.7)
    for k in range(3):
        t = -math.pi / 2 + k * math.tau / 3
        f = At(math.cos(t) * 3.6, math.sin(t) * 3.6, facing_in(t))
        for u in (-1.4, 1.4):
            p.tube(f(u, 0.0, -0.2), f(u, 0.0, 1.95), 0.07, 0.06, 3, "bark", 0.7, cap=False)
        p.tube(f(-1.8, 0.0, 1.85), f(1.8, 0.0, 1.85), 0.07, 0.07, 3, "bark", 0.75, cap=False)
        strips = 3 if lod == 0 else 1
        for i in range(strips):
            u0, u1 = -1.7 + 3.4 * i / strips, -1.7 + 3.4 * (i + 1) / strips
            lift = 0.04 * (i % 2)
            p.quad(f(u0, -0.05, 1.9 + lift), f(u1, -0.05, 1.9 + lift), f(u1, 2.6, -0.05), f(u0, 2.6, -0.05), "bark", 0.95 - 0.06 * (i % 2), both=True)
        for u in (-1.7, 1.7):
            p.tri(f(u, 0.0, 1.85), f(u, 2.6, -0.05), f(u, 0.2, -0.05), "leaf2", 0.85, both=True)
        p.quad(f(-1.4, 0.3, 0.06), f(1.4, 0.3, 0.06), f(1.4, 2.0, 0.06), f(-1.4, 2.0, 0.06), "leaf", 0.7)
        if lod == 0:
            with p.made_of("logs"):
                p.tube(f(-1.9, 2.9, 0.3), f(1.9, 2.9, 0.3), 0.3, 0.3, 6, "timber", 0.8)


def rock_shelter(p, lod):
    # A rock shelter (20 m of cliff): a band's home under an overhang, a low wall of stones laid
    # across the front, hides hung against the wind, the hearth's soot on the ceiling, hand prints
    # in red earth on the back wall, sleeping hides on the floor.
    with p.made_of("sandstone"):
        rock_wall(p, -11.0, 11.0, 2.2, 7.0, 6.5, 10.5, 7 if lod == 0 else 4, jag=0.3)
        p.prism([(-8.5, -1.6), (-4.5, -2.5), (-0.5, -1.8), (3.5, -2.6), (8.0, -1.5), (8.5, 2.6), (-8.5, 2.6)], 4.4, 6.6, "stone", wsh(6.6, 0.6, 4.4),
                bottom=True)
        p.quad((-8.0, 2.1, 3.6), (8.0, 2.1, 3.6), (8.0, -1.6, 4.38), (-8.0, -1.6, 4.38), "stone", 0.4)
        p.prism([(-10.0, -4.0), (10.0, -4.4), (10.5, 2.2), (-10.5, 2.2)], -0.4, 0.3, "stone", 0.7)
        if lod == 0:
            crag(p, -9.5, -3.5, 0.6, 1.4, lod)
            crag(p, 10.0, -2.5, 0.8, 1.8, lod)
    p.quad((-3.0, 1.0, 4.4), (3.0, 1.0, 4.4), (2.0, -1.5, 4.55), (-2.0, -1.5, 4.55), "char", 0.5, both=True)
    for x0, x1 in ((-7.0, -2.0), (2.5, 7.0)):
        n = 4 if lod == 0 else 1
        for k in range(n):
            x = x0 + (x1 - x0) * (k + 0.5) / n
            stone(p, x, -3.2, (x1 - x0) / n * 0.95, 0.8, 1.1 - 0.15 * (k % 2), a=0.05 * k)
    with p.made_of("hide"):
        for x in (-1.4, 1.4):
            p.tube((x, -2.0, 0.3), (x, -2.0, 4.6), 0.05, 0.05, 3, "timber", 0.7, cap=False)
        p.quad((-1.4, -2.0, 0.6), (1.4, -2.0, 0.6), (1.4, -2.0, 3.0), (-1.4, -2.0, 3.0), "daub", 0.85, sway=0.15, both=True)
        p.quad((-5.0, -0.5, 0.32), (-3.0, -0.6, 0.32), (-3.0, 1.5, 0.32), (-5.0, 1.4, 0.32), "daub", 0.8)
        p.quad((3.2, -0.4, 0.32), (5.2, -0.4, 0.32), (5.2, 1.6, 0.32), (3.2, 1.6, 0.32), "daub", 0.75)
    hearth(p, 0.0, 0.2, lod)
    if lod == 0:
        with p.made_of("tile"):
            for k in range(6):
                x, z = -5.0 + k * 1.7, 1.4 + (k % 2) * 0.6
                p.quad((x, 1.98, z), (x + 0.32, 2.0, z), (x + 0.32, 2.0, z + 0.4), (x, 1.98, z + 0.4), "paint", 0.95)
        rack(p, 5.5, 8.0, -1.0, 1.8, lod, 4)


def cave_dwelling(p, lod):
    # A cave in a mountainside: a wall of stacked stones half across its mouth, a hide over the rest,
    # soot blackening the rock above, bones from many meals in a heap, a fire outside on the
    # trodden slope of rubble.
    block(p, 0.0, -2.0, 9.0, 8.0, -0.4, 8.0, "stone", wsh(8.0, 0.5))
    rock_wall(p, -13.0, -4.5, -5.6, 8.0, 5.0, 9.5, 3 if lod == 0 else 2, jag=1.2)
    rock_wall(p, 4.5, 13.0, -5.4, 8.0, 4.5, 9.0, 3 if lod == 0 else 2, jag=1.2)
    crag(p, 0.0, 7.0, 6.0, 11.0, lod)
    crag(p, -10.0, 5.0, 3.0, 7.5, lod)
    crag(p, 10.5, 4.0, 2.5, 7.0, lod)
    n = 6 if lod == 0 else 4
    arch = [(-3.2 * math.cos(math.pi * k / n), 1.0 + 4.0 * math.sin(math.pi * k / n)) for k in range(n + 1)]
    poly(p, [(-3.2, -6.03, 0.0)] + [(u, -6.03, z) for u, z in arch] + [(3.2, -6.03, 0.0)], "char", 0.35)
    p.tri((-2.0, -6.04, 4.6), (2.0, -6.04, 4.6), (0.0, -6.04, 7.8), "char", 0.6)
    for k in range(3 if lod == 0 else 1):
        stone(p, -2.6 + k * 0.9, -6.4, 0.95, 0.8, 1.5 - 0.2 * k, a=0.1 * k)
    if lod == 0:
        for k in range(2):
            stone(p, -2.2 + k * 0.9, -6.4, 0.85, 0.7, 2.1 - 0.3 * k, a=-0.1 * k)
    with p.made_of("hide"):
        p.quad((0.0, -6.15, 0.0), (2.8, -6.15, 0.0), (2.6, -6.15, 3.2), (0.2, -6.15, 3.6), "daub", 0.8, sway=0.1)
    p.quad((-6.0, -6.0, 0.02), (6.0, -6.0, 0.02), (7.0, -12.0, -0.3), (-7.0, -12.0, -0.3), "soil", 0.7)
    hearth(p, 1.5, -9.0, lod)
    if lod == 0:
        with p.made_of("bone"):
            for k in range(5):
                p.tube((-5.0 + k * 0.3, -8.0 + 0.2 * k, 0.1), (-4.0 + k * 0.2, -8.6 + 0.3 * k, 0.15), 0.07, 0.05, 3, "daub", 0.85)
        skull(p, -4.4, -7.6, 0.3, 0.3)


def whalebone_house(p, lod):
    # A whaling people's winter house (9 m across): dug into the shore, a roof of turf over rafters
    # of whale jaws and ribs that show at the entrance, a long cold-trap tunnel, a whale skull by the
    # door, a skin boat up on a rack out of the dogs' reach.
    n = 10 if lod == 0 else 7
    with p.made_of("turf"):
        dome(p, 0, 0, -0.4, 4.6, "thatch", n=n, rings=3 if lod == 0 else 2, h=2.6)
        vault(p, -8.0, -4.0, 0.0, 1.1, 1.5, 4 if lod == 0 else 2, "thatch", axis="y")
    p.quad((-0.6, -8.03, 0.0), (0.6, -8.03, 0.0), (0.6, -8.03, 1.1), (-0.6, -8.03, 1.1), "char", 0.5)
    with p.made_of("bone"):
        # Jawbones arching over the tunnel mouth and up through the roof.
        seg = 6 if lod == 0 else 4
        for k, (y, r, h, across) in enumerate(((-8.15, 1.25, 1.65, False), (-4.1, 1.25, 1.6, False), (-1.6, 4.75, 2.75, False), (1.6, 4.75, 2.75, False),
                                               (0.0, 4.75, 2.75, True))):
            if lod != 0 and k in (1, 3):
                continue
            rr = math.sqrt(max(r * r - y * y, 0.5)) if k >= 2 and not across else r
            hh = h * rr / r if k >= 2 and not across else h
            if across:
                pts = [(0.0, -rr * math.cos(math.pi * i / seg), -0.4 + hh * math.sin(math.pi * i / seg)) for i in range(seg + 1)]
            else:
                pts = [(-rr * math.cos(math.pi * i / seg), y, -0.4 + hh * math.sin(math.pi * i / seg)) for i in range(seg + 1)]
            for a, b in zip(pts, pts[1:]):
                p.tube(a, b, 0.14, 0.12, 4, "daub", 0.9, cap=False)
        p.blob((3.6, -7.2, 0.4), 1.3, 1 if lod == 0 else 0, "daub", squash=0.45, rough=0.2, stretch=(1.0, 0.6))
        for x in (5.5, 8.5):
            for y in (-2.5, -1.5):
                p.tube((x, y, -0.2), (x, y, 2.2), 0.1, 0.09, 4, "daub", 0.85, cap=False)
            p.tube((x, -2.6, 2.15), (x, -1.4, 2.15), 0.07, 0.07, 3, "daub", 0.85, cap=False)
    with p.made_of("hide"):
        hull(p, At(7.0, -2.0), 6.0, 0.9, 0.4, "daub", z=2.2)
    if lod == 0:
        for x in (-5.0, -1.4):
            p.tube((x, 5.4, -0.2), (x, 5.4, 1.9), 0.05, 0.05, 3, "timber", 0.75, cap=False)
        p.tube((-5.0, 5.4, 1.85), (-1.4, 5.4, 1.85), 0.04, 0.04, 3, "timber", 0.75, cap=False)
        with p.made_of("hide"):
            for k in range(3):
                p.box((-4.4 + k * 1.2, 5.4, 1.2), (0.9, 0.05, 1.2), "daub", 0.85, sway=0.1)


def tipi_camp(p, lod):
    # A plains camp (22 m): cones of painted hides on long poles in a ring facing the sunrise, meat
    # drying on racks, a travois leaning on a tipi, hides pegged out to dry, a fire in the middle.
    for k, (x, y, r, band) in enumerate(((-5.0, 2.0, 2.8, "tile"), (3.5, 4.0, 2.5, "lacquer"), (5.5, -3.5, 2.2, "tile"), (-4.0, -5.0, 2.0, None))):
        if lod != 0 and k == 3:
            continue
        tipi(p, x, y, r, r * 2.1, lod, band=band, door_a=math.atan2(-y, -x))
    hearth(p, 0.0, 0.0, lod)
    rack(p, -9.0, -6.0, -7.0, 2.0, lod, 5, "cloth")
    p.tube((-2.6, 3.6, 0.0), (-3.4, 0.6, 3.4), 0.05, 0.05, 3, "timber", 0.8, cap=False)
    p.tube((-1.8, 3.2, 0.0), (-3.0, 0.4, 3.4), 0.05, 0.05, 3, "timber", 0.8, cap=False)
    if lod == 0:
        p.box((-2.4, 2.4, 0.9), (1.0, 0.8, 0.06), "timber", 0.8, tilt=(0.8, 'X'))
        with p.made_of("hide"):
            for k, (x, y) in enumerate(((8.0, 2.0), (9.0, -7.0))):
                poly(p, [(x - 1.1, y - 0.6, 0.03), (x, y - 0.9, 0.03), (x + 1.1, y - 0.5, 0.03), (x + 1.0, y + 0.6, 0.03), (x, y + 0.9, 0.03),
                         (x - 1.0, y + 0.5, 0.03)], "daub", 0.85)


def bark_wigwam(p, lod):
    # A woodland camp of wigwams (16 m): domes of bent saplings sheathed in bark sheets, the lower
    # course of woven reed mats, hoops binding them, a hide over the door; a bark canoe turned over
    # beside them and fish on a rack.
    n = 10 if lod == 0 else 7
    for k, (x, y, r) in enumerate(((-3.0, 1.0, 2.6), (3.5, 2.0, 2.2))):
        dome(p, x, y, -0.2, r, "bark", n=n, rings=3 if lod == 0 else 2, h=r * 1.05)
        with p.made_of("reed"):
            lathe(p, x, y, [(r + 0.06, -0.2), (r * math.cos(0.4) + 0.06, -0.2 + r * 1.05 * math.sin(0.4))], n, "thatch", 0.85, cap=False)
        if lod == 0:
            for f in (0.6, 0.95):
                lathe(p, x, y, [(r * math.cos(f) + 0.05, -0.2 + r * 1.05 * math.sin(f)), (r * math.cos(f + 0.05) + 0.05, -0.2 + r * 1.05 * math.sin(f + 0.05))],
                      n, "timber", 0.75, cap=False)
        p.prism(ring_pts(x, y, r * 0.18, 5), -0.2 + r * 1.05 - 0.02, -0.2 + r * 1.05 + 0.03, "char", 0.5)
        with p.made_of("hide"):
            p.quad((x - 0.45, y - r - 0.05, -0.1), (x + 0.45, y - r - 0.05, -0.1), (x + 0.4, y - r + 0.2, 1.3), (x - 0.4, y - r + 0.2, 1.3), "daub", 0.8)
    hull(p, At(0.0, -4.0, 0.2), 5.0, 0.9, 0.45, "bark")
    rack(p, 6.0, 8.5, -2.0, 1.8, lod, 4)
    hearth(p, 0.5, -1.5, lod, r=0.5)


def grass_huts(p, lod):
    # A savanna camp (18 m): tall beehive huts of grass on bent poles round a fire, a low thorn hedge
    # round them all, a grinding stone and an ostrich-egg water store in a pit.
    for k in range(4 if lod == 0 else 3):
        t = math.pi / 2 + k * math.tau / 4
        x, y = math.cos(t) * 4.2, math.sin(t) * 4.2
        beehive(p, x, y, 1.6 + 0.2 * (k % 2), lod, door_a=t + math.pi)
    hearth(p, 0, 0, lod, r=0.5)
    arc_wall(p, 0, 0, 8.0, -math.pi / 2 + 0.3, 1.5 * math.pi - 0.3, 1.1, 16 if lod == 0 else 8, "leaf2", lean=0.25, jag=0.4)
    if lod == 0:
        stone(p, 2.0, -2.0, 0.9, 0.6, 0.35)
        stone(p, 2.1, -2.0, 0.35, 0.25, 0.5, a=0.3)
        with p.made_of("bone"):
            for k in range(3):
                p.blob((-2.0 + 0.4 * k, -2.4, 0.1), 0.16, 0, "daub", squash=1.2, rough=0.05)


def tree_house(p, lod):
    # A rainforest house (5 x 4 m) built 9 m up among the trunks, out of the floods, the insects
    # and the raiders' reach: a floor of split palm on cross beams, walls of palm leaf, a steep
    # thatched roof, one long notched pole for a ladder.
    tree(p, 0.0, 2.5, 17.0, 0.6, lod, crowns=2)
    with p.made_of("bamboo"):
        for sx in (-2.4, 2.4):
            for sy in (-2.0, 2.0):
                p.tube((sx, sy, -0.2), (sx * 0.95, sy * 0.95, 9.0), 0.12, 0.1, 4, "timber", 0.75, cap=False)
        block(p, 0, 0, 5.4, 4.6, 9.0, 9.25, "timber", 0.8)
    with p.made_of("reed"):
        block(p, 0, 0, 4.6, 3.8, 9.25, 11.0, "daub", wsh(11.0, 0.7, 9.0), top=False)
        gable(p, 0, 0, 4.6, 3.8, 11.0, 2.2, over=0.7, slot="thatch", ends="daub")
    p.quad((-0.5, -1.95, 9.25), (0.5, -1.95, 9.25), (0.5, -1.95, 10.8), (-0.5, -1.95, 10.8), "char", 0.5)
    p.tube((1.5, -7.0, -0.2), (1.0, -2.3, 9.2), 0.1, 0.09, 4, "timber", 0.8, cap=False)
    if lod == 0:
        for k in range(6):
            t = (k + 1) / 7
            p.box((1.5 - 0.5 * t, -7.0 + 4.7 * t, 9.4 * t), (0.3, 0.12, 0.08), "timber", 0.8)
        for k in range(3):
            p.blob((-5.0 + k * 1.6, -4.0 + (k % 2) * 6.0, 1.2), 1.3, 1, "leaf2", squash=0.9, rough=0.3, sway=0.2)


def skin_tent(p, lod):
    # A summer camp on the arctic shore: a ridge tent of sealskins over crossed poles, its skirt held
    # down by a ring of stones, a skin boat on stones, char drying on lines, a sealskin pegged out.
    f = At(0.0, 0.0)
    with p.made_of("hide"):
        p.quad(f(-2.4, -1.9, -0.1), f(2.4, -1.9, -0.1), f(2.6, 0.0, 2.2), f(-2.4, 0.0, 2.2), "daub", 0.8)
        p.quad(f(2.4, 1.9, -0.1), f(-2.4, 1.9, -0.1), f(-2.4, 0.0, 2.2), f(2.6, 0.0, 2.2), "daub", 0.95)
        poly(p, [f(2.4, -1.9, -0.1), f(4.0, 0.0, -0.1), f(2.4, 1.9, -0.1), f(2.6, 0.0, 2.2)], "daub", 0.85)
        p.tri(f(-2.4, -1.9, -0.1), f(-2.4, -0.4, -0.1), f(-2.4, 0.0, 2.2), "daub", 0.75)
        p.tri(f(-2.4, 1.9, -0.1), f(-2.4, 0.0, 2.2), f(-2.4, 0.4, -0.1), "daub", 0.75)
    p.tri(f(-2.42, -0.4, -0.1), f(-2.42, 0.4, -0.1), f(-2.42, 0.0, 1.9), "char", 0.5)
    for s in (-1, 1):
        p.tube(f(-2.6, s * 0.8, -0.1), f(-2.4, -s * 0.3, 2.6), 0.04, 0.04, 3, "timber", 0.8, cap=False)
    if lod == 0:
        for k in range(12):
            a = k / 12 * math.tau
            stone(p, math.cos(a) * 3.1 + 0.4, math.sin(a) * 2.2, 0.5, 0.4, 0.35, a=a)
    with p.made_of("hide"):
        hull(p, At(1.0, -5.5, 0.1), 5.6, 0.7, 0.35, "daub")
        p.quad((-6.0, 2.0, 0.03), (-4.4, 1.8, 0.03), (-4.2, 3.6, 0.03), (-6.0, 3.8, 0.03), "daub", 0.85)
    rack(p, -7.0, -4.0, -3.0, 1.6, lod, 6, "paint", (0.16, 0.05, 0.6))


def pit_house(p, lod):
    # A plateau winter house (12 m across): a round pit roofed with poles and a thick cone of earth,
    # entered down a notched log through the smoke hole at the top; caches and a sweat bath by it.
    n = 12 if lod == 0 else 7
    with p.made_of("mud"):
        lathe(p, 0, 0, [(6.0, -0.3), (5.4, 0.5), (4.2, 1.7), (1.1, 3.4)], n, "soil", cap=False)
    p.prism(ring_pts(0, 0, 1.1, n), 3.3, 3.42, "char", 0.5)
    with p.made_of("logs"):
        p.tube((-0.4, 0.2, 1.0), (0.3, -0.4, 6.0), 0.14, 0.12, 5 if lod == 0 else 3, "timber", 0.8)
        if lod == 0:
            for k in range(4):
                a = k / 4 * math.tau + 0.4
                p.tube((math.cos(a) * 0.95, math.sin(a) * 0.95, 3.3), (math.cos(a) * 1.6, math.sin(a) * 1.6, 3.9), 0.1, 0.1, 4, "timber", 0.8)
    with p.made_of("mud"):
        dome(p, 7.5, -3.5, -0.2, 1.2, "soil", n=8 if lod == 0 else 5, rings=2, h=1.1)
    for x in (-7.0, -5.0):
        p.tube((x, -4.0, -0.2), (x, -4.0, 2.4), 0.1, 0.1, 4, "timber", 0.75, cap=False)
    with p.made_of("logs"):
        block(p, -6.0, -4.0, 2.6, 1.6, 2.4, 3.4, "timber", 0.85)
    gable(p, -6.0, -4.0, 2.6, 1.6, 3.4, 0.8, over=0.2, slot="bark")


# --- Work ---------------------------------------------------------------------------------------

def knapping_floor(p, lod):
    # A flint working ground: pits dug to the good stone with their spoil heaped round them,
    # boulders to sit at, a scatter of flakes and spent cores, antler hammers, finished blades laid
    # out on a hide, a brush windbreak.
    for k, (x, y, r) in enumerate(((-4.0, 3.0, 1.6), (2.0, 4.0, 1.3), (5.0, -1.0, 1.1))):
        if lod != 0 and k == 2:
            continue
        p.prism(ring_pts(x, y, r, 7), -0.1, 0.02, "char", 0.4)
        lathe(p, x, y, [(r + 1.2, -0.2), (r + 0.5, 0.5), (r, 0.0)], 8 if lod == 0 else 5, "soil", cap=False)
    for k, (x, y) in enumerate(((-2.0, -2.0), (1.5, -2.5), (-0.5, 0.0))):
        stone(p, x, y, 0.8, 0.7, 0.5, a=0.7 * k)
    with p.made_of("basalt"):
        for k in range(14 if lod == 0 else 4):
            a = k * 2.4
            r = 0.6 + (k % 5) * 0.45
            p.box((math.cos(a) * r - 0.5, math.sin(a) * r - 1.2, 0.03), (0.22, 0.16, 0.05), "stone", 0.7, rot_z=a)
        for k in range(3 if lod == 0 else 1):
            p.blob((3.0 + 0.6 * k, -4.0, 0.25), 0.35, 0, "stone", squash=0.8, rough=0.25)
    with p.made_of("hide"):
        p.quad((-6.0, -4.0, 0.03), (-3.6, -4.2, 0.03), (-3.5, -2.6, 0.03), (-6.0, -2.4, 0.03), "daub", 0.85)
    if lod == 0:
        with p.made_of("basalt"):
            for k in range(5):
                p.box((-5.5 + k * 0.45, -3.3, 0.06), (0.1, 0.7, 0.04), "stone", 0.9)
        with p.made_of("bone"):
            for k in range(2):
                p.tube((-1.6 + k * 2.8, -1.4, 0.06), (-1.1 + k * 2.8, -1.0, 0.1), 0.06, 0.04, 3, "daub", 0.9)
    arc_wall(p, -1.0, -1.0, 7.0, 3.8, 5.0, 1.3, 6 if lod == 0 else 3, "leaf2")


def hide_frames(p, lod):
    # A hide working ground: hides laced into upright pole frames, others pegged out on the grass to
    # scrape, a scraping beam, a little smoke tent of old dark hide over a smouldering fire to cure
    # them, bundles of finished leather.
    for k in range(3 if lod == 0 else 2):
        f = At(-5.0 + k * 3.4, 2.0, 0.15 * (k - 1))
        for u in (-1.2, 1.2):
            p.tube(f(u, 0, -0.2), f(u, 0, 2.6), 0.06, 0.06, 3, "timber", 0.75, cap=False)
        for z in (0.3, 2.4):
            p.tube(f(-1.3, 0, z), f(1.3, 0, z), 0.04, 0.04, 3, "timber", 0.75, cap=False)
        with p.made_of("hide"):
            poly(p, [f(-0.9, 0, 0.5), f(0.0, 0, 0.4), f(0.9, 0, 0.55), f(1.0, 0, 1.6), f(0.8, 0, 2.25), f(-0.8, 0, 2.2), f(-1.0, 0, 1.4)],
                 "daub", 0.9 - 0.05 * k)
    with p.made_of("hide"):
        for k, (x, y) in enumerate(((4.0, -2.0), (1.0, -4.0))):
            poly(p, [(x - 1.2, y - 0.5, 0.03), (x, y - 0.8, 0.03), (x + 1.2, y - 0.4, 0.03), (x + 1.0, y + 0.7, 0.03), (x - 1.0, y + 0.6, 0.03)],
                 "daub", 0.8)
            if lod == 0:
                for u, v in ((-1.2, -0.5), (1.2, -0.4), (1.0, 0.7), (-1.0, 0.6)):
                    p.tube((x + u, y + v, -0.1), (x + u, y + v, 0.2), 0.03, 0.03, 3, "timber", 0.7, cap=False)
    with p.made_of("tar"):
        cone(p, -4.0, -3.0, -0.1, 1.0, 2.4, "daub", n=6 if lod == 0 else 4)
    p.prism(ring_pts(-4.0, -3.0, 0.4, 5), -0.05, 0.05, "char", 0.5)
    with p.made_of("logs"):
        p.tube((6.0, 2.5, 0.0), (7.8, 1.5, 1.1), 0.18, 0.15, 5 if lod == 0 else 3, "timber", 0.8)
        p.tube((7.4, 1.7, -0.2), (7.4, 1.7, 0.95), 0.08, 0.08, 3, "timber", 0.75, cap=False)
    if lod == 0:
        with p.made_of("hide"):
            for k in range(3):
                p.tube((-1.0 + k * 0.6, -6.0, 0.25), (-0.4 + k * 0.6, -6.0, 0.25), 0.25, 0.25, 6, "daub", 0.8)


def fish_weir(p, lod):
    # A fish weir across a river (28 m): two fences of stakes and woven withies set in a V pointing
    # downstream, leading the fish into a long basket trap at the point; a platform of poles on the
    # bank to work it from, a basket of the catch.
    water(p, [(-14.0, -6.0), (14.0, -6.0), (14.0, 6.0), (-14.0, 6.0)])
    for s in (-1, 1):
        n = 6 if lod == 0 else 3
        ends = [(-8.0 + 8.0 * k / n, s * 6.0 * (1.0 - k / n)) for k in range(n + 1)]
        for x, y in ends:
            p.tube((x, y, -0.4), (x, y, 1.1), 0.06, 0.05, 3, "timber", 0.75, cap=False)
        with p.made_of("reed"):
            for (x0, y0), (x1, y1) in zip(ends, ends[1:]):
                p.quad((x0, y0, 0.0), (x1, y1, 0.0), (x1, y1, 0.8), (x0, y0, 0.8), "daub", 0.85, both=True)
    with p.made_of("reed"):
        p.tube((0.2, 0.0, 0.45), (3.6, 0.0, 0.4), 0.6, 0.15, 6 if lod == 0 else 4, "daub", 0.85)
        if lod == 0:
            lathe(p, 7.0, 8.0, [(0.5, 0.0), (0.6, 0.5), (0.45, 0.7)], 6, "daub", 0.85, cap=False)
    for sx in (5.0, 7.5):
        for sy in (4.5, 6.5):
            p.tube((sx, sy, -0.4), (sx, sy, 1.0), 0.07, 0.07, 3, "timber", 0.7, cap=False)
    with p.made_of("logs"):
        for k in range(5 if lod == 0 else 2):
            y = 4.4 + k * (2.2 / (4 if lod == 0 else 1))
            p.tube((4.8, y, 1.05), (7.7, y, 1.05), 0.12, 0.12, 4, "timber", 0.8)


def canoe_making(p, lod):
    # A canoe maker's ground: a great log on trestles being hollowed with fire and stone adzes, a
    # finished dugout beside it, a bark canoe on its frame being sewn, chips everywhere.
    with p.made_of("logs"):
        p.tube((-4.0, 0.0, 1.0), (4.0, 0.0, 1.0), 0.7, 0.65, 8 if lod == 0 else 5, "timber", 0.85)
        for x in (-2.6, 2.6):
            for s in (-1, 1):
                p.tube((x, s * 0.7, -0.2), (x, -s * 0.2, 0.6), 0.07, 0.07, 3, "timber", 0.75, cap=False)
        p.quad((-3.2, -0.4, 1.7), (3.2, -0.4, 1.7), (3.2, 0.4, 1.7), (-3.2, 0.4, 1.7), "char", 0.45)
        hull(p, At(0.0, -4.0, 0.05), 7.0, 1.1, 0.6, "timber")
    p.prism(ring_pts(2.0, 0.0, 0.3, 5), 1.69, 1.73, "char", 0.6)
    hull(p, At(1.0, 4.5, -0.1), 5.4, 1.0, 0.55, "bark")
    if lod == 0:
        for k in range(4):
            u = -2.0 + k * 1.3
            p.tube((1.0 + u, 3.9, 0.55), (1.0 + u, 5.1, 0.55), 0.04, 0.04, 3, "timber", 0.75, cap=False)
        for k in range(10):
            a = k * 2.2
            p.box((math.cos(a) * (1.5 + k * 0.2), math.sin(a) * (1.5 + k * 0.2) + 0.2, 0.03), (0.2, 0.1, 0.04), "timber", 0.9, rot_z=a)
        with p.made_of("basalt"):
            p.blob((-5.0, 1.4, 0.2), 0.25, 0, "stone", squash=0.8)
    hearth(p, -6.0, -1.0, lod, r=0.5)


def ochre_pit(p, lod):
    # Where the band digs its colours: a shallow pit stepped down into bands of red and yellow
    # earth, the spoil and the dug ochre heaped apart by colour with white clay beside, flat stones to
    # grind it on, a painted pole that tells whose it is.
    n = 10 if lod == 0 else 6
    with p.made_of("sandstone"):
        lathe(p, 0, 0, [(7.0, -0.2), (6.2, 0.4), (5.6, 0.1)], n, "soil", cap=False)
        p.prism(ring_pts(0, 0, 5.7, n), -0.3, -0.05, "soil", 0.75)
    with p.made_of("tile"):
        p.prism(ring_pts(-1.0, 0.4, 3.4, n), -0.3, 0.0, "soil", 0.85)
    with p.made_of("lacquer"):
        p.prism(ring_pts(-1.5, 0.8, 1.6, 6), -0.3, 0.04, "soil", 0.8)
    for k, (x, y, mat) in enumerate(((8.5, 2.0, "tile"), (9.5, -1.5, "sandstone"), (7.5, -4.0, "bone"))):
        with p.made_of(mat):
            cone(p, x, y, -0.2, 1.1 - 0.15 * k, 1.0, "soil", n=7 if lod == 0 else 5)
    for k in range(3 if lod == 0 else 1):
        stone(p, 4.0 + k * 1.5, -6.5, 1.1, 0.8, 0.25, a=0.3 * k)
        if lod == 0:
            with p.made_of("tile"):
                p.quad((3.7 + k * 1.5, -6.7, 0.27), (4.3 + k * 1.5, -6.7, 0.27), (4.3 + k * 1.5, -6.3, 0.27), (3.7 + k * 1.5, -6.3, 0.27), "paint", 0.9)
    p.tube((-6.5, -6.5, -0.2), (-6.5, -6.5, 3.4), 0.12, 0.1, 5 if lod == 0 else 3, "timber", 0.8, cap=False)
    for k, mat in enumerate(("tile", "bone", "tar")):
        with p.made_of(mat):
            p.tube((-6.5, -6.5, 1.6 + k * 0.5), (-6.5, -6.5, 1.95 + k * 0.5), 0.14, 0.13, 5 if lod == 0 else 3, "paint", 0.95, cap=False)


# --- Food: caches, ovens, drives ------------------------------------------------------------------

def cache_platform(p, lod):
    # Caches out of the bears' and wolverines' reach: a log storehouse on four tall posts wrapped
    # with bark the claws slip on, a notched log for a ladder, a second open platform stacked with
    # bundles under hides.
    for sx in (-1.0, 1.0):
        for sy in (-0.8, 0.8):
            p.tube((sx, sy, -0.2), (sx, sy, 3.6), 0.14, 0.12, 5 if lod == 0 else 3, "timber", 0.75, cap=False)
            if lod == 0:
                p.tube((sx, sy, 1.6), (sx, sy, 2.4), 0.2, 0.2, 5, "bark", 0.9, cap=False)
    with p.made_of("logs"):
        block(p, 0, 0, 2.6, 2.0, 3.6, 5.2, "timber", wsh(5.2, 0.7, 3.4))
        gable(p, 0, 0, 2.6, 2.0, 5.2, 0.9, over=0.3, slot="bark", ends="timber")
        p.tube((2.2, -2.6, -0.1), (1.3, -0.6, 3.7), 0.15, 0.13, 5 if lod == 0 else 3, "timber", 0.8)
    for sx in (4.0, 6.4):
        for sy in (-1.0, 1.0):
            p.tube((sx, sy, -0.2), (sx, sy, 2.4), 0.1, 0.1, 4 if lod == 0 else 3, "timber", 0.75, cap=False)
    with p.made_of("logs"):
        block(p, 5.2, 0, 3.0, 2.6, 2.4, 2.6, "timber", 0.8)
    with p.made_of("hide"):
        p.box((5.2, 0, 3.1), (2.4, 2.0, 1.0), "daub", 0.85)
        if lod == 0:
            p.quad((3.9, -1.1, 3.65), (6.5, -1.1, 3.65), (6.5, -1.4, 2.6), (3.9, -1.4, 2.6), "daub", 0.8)


def acorn_granaries(p, lod):
    # An oak-country camp's stores: tall woven granaries for the acorn harvest on short legs, capped
    # with thatch; a bedrock outcrop worn with mortar holes and stone pestles; a sand basin where the
    # meal is leached sweet; a brush shelter for the grinders.
    for k in range(4 if lod == 0 else 2):
        x, y = -5.0 + k * 2.6, 3.0 + (k % 2) * 0.8
        for a in (0.3, 2.4, 4.5):
            p.tube((x + math.cos(a) * 0.6, y + math.sin(a) * 0.6, -0.2), (x + math.cos(a) * 0.5, y + math.sin(a) * 0.5, 0.9), 0.05, 0.05, 3, "timber", 0.7,
                   cap=False)
        with p.made_of("reed"):
            lathe(p, x, y, [(0.5, 0.8), (1.0, 1.5), (1.05, 2.4), (0.8, 3.1)], 8 if lod == 0 else 5, "daub", cap=False)
            cone(p, x, y, 3.0, 1.0, 0.9, "thatch", n=8 if lod == 0 else 5)
    stone(p, 0.0, -3.0, 4.0, 2.6, 0.6, a=0.15)
    for k in range(4 if lod == 0 else 1):
        p.prism(ring_pts(-1.2 + k * 0.8, -3.0 + (k % 2) * 0.6, 0.22, 5), 0.6, 0.62, "char", 0.4)
    if lod == 0:
        for k in range(2):
            p.tube((-0.8 + k * 1.6, -2.6, 0.62), (-0.6 + k * 1.6, -2.4, 1.2), 0.08, 0.06, 4, "stone", 0.8)
    with p.made_of("sandstone"):
        p.prism(ring_pts(5.0, -3.0, 1.2, 7), -0.1, 0.12, "soil", 0.85)
    dome(p, 5.0, 3.5, -0.2, 1.8, "leaf2", n=7 if lod == 0 else 5, rings=2, h=1.6)


def shell_midden(p, lod):
    # A shore camp on its midden (20 m): the heap of a thousand years of shellfish suppers, pale
    # with shells, black streaks of old fires through it, today's fires and windbreak on top, baskets
    # of clams and mussels, digging sticks.
    n = 12 if lod == 0 else 7
    with p.made_of("turf"):
        lathe(p, 0, 0, [(10.0, -0.3), (8.4, 0.8)], n, "soil", cap=False)
    with p.made_of("bone"):
        lathe(p, 0, 0, [(8.4, 0.8), (5.0, 1.9), (2.0, 2.3)], n, "daub", 0.8, cap=True)
    if lod == 0:
        for k in range(5):
            a = k * 1.3
            r = 6.0 + (k % 2) * 1.5
            z = 2.3 - (r - 2.0) / 6.4 * 1.5
            p.quad((math.cos(a) * r - 0.8, math.sin(a) * r, z), (math.cos(a) * r + 0.8, math.sin(a) * r, z - 0.1),
                   (math.cos(a) * (r - 0.4) + 0.8, math.sin(a) * (r - 0.4), z + 0.15), (math.cos(a) * (r - 0.4) - 0.8, math.sin(a) * (r - 0.4), z + 0.25),
                   "char", 0.55)
    p.prism(ring_pts(0.5, -0.5, 0.6, 6), 2.25, 2.36, "char", 0.6)
    arc_wall(p, 0.5, -0.5, 2.2, 0.3, 2.4, 1.2, 5 if lod == 0 else 3, "bark")
    with p.made_of("reed"):
        for k in range(3 if lod == 0 else 1):
            lathe(p, -1.5 + k * 0.8, -1.5, [(0.25, 2.25), (0.35, 2.6), (0.32, 2.75)], 6, "daub", 0.85, cap=True)
    for k in range(2):
        p.tube((2.0 + k * 0.3, 1.0, 2.2), (2.2 + k * 0.3, 1.2, 3.6), 0.03, 0.02, 3, "timber", 0.8, cap=False)


def earth_ovens(p, lod):
    # Root-baking ground: pit ovens heaped with earth over hot rocks and the season's camas roots,
    # one opened and steaming, a heap of fire-cracked rock from years of baking, a fire heating the
    # next stones, baskets of roots, digging sticks, a bark shade.
    with p.made_of("mud"):
        for k, (x, y, r) in enumerate(((-3.0, 1.0, 2.2), (2.5, 2.0, 1.8))):
            dome(p, x, y, -0.2, r, "soil", n=8 if lod == 0 else 5, rings=2, h=0.7)
    p.prism(ring_pts(1.0, -3.0, 1.4, 7), -0.1, 0.04, "char", 0.5)
    if lod == 0:
        for k in range(6):
            a = k * 1.05
            p.blob((1.0 + math.cos(a) * 0.8, -3.0 + math.sin(a) * 0.8, 0.12), 0.25, 0, "stone", squash=0.7, rough=0.25)
    with p.made_of("basalt"):
        lathe(p, -6.5, -3.0, [(2.4, -0.2), (1.4, 0.7), (0.0, 1.0)], 8 if lod == 0 else 5, "stone", cap=False)
    hearth(p, 5.5, -2.5, lod, r=0.8, stones=6)
    with p.made_of("reed"):
        for k in range(3 if lod == 0 else 1):
            lathe(p, -1.0 + k * 0.9, -6.0, [(0.3, 0.0), (0.42, 0.45), (0.4, 0.6)], 6, "daub", 0.85, cap=True)
    for sx in (5.0, 8.0):
        p.tube((sx, 3.0, -0.2), (sx, 3.0, 1.8), 0.06, 0.05, 3, "bark", 0.7, cap=False)
    p.quad((4.8, 2.6, 1.8), (8.2, 2.6, 1.8), (8.2, 4.6, 0.6), (4.8, 4.6, 0.6), "bark", 0.85, both=True)
    if lod == 0:
        for k in range(3):
            p.tube((4.5 + k * 0.2, -6.0, 0.0), (4.9 + k * 0.2, -5.6, 1.5), 0.03, 0.02, 3, "timber", 0.8, cap=False)


def game_drive(p, lod):
    # A game drive across a valley (64 m): two long lines of cairns converging, set so the herd,
    # pushed by the hunters, runs between them into a pound of stakes and brush; a hunters' blind
    # of brush beside the mouth.
    n = 8 if lod == 0 else 4
    for s in (-1, 1):
        for k in range(n):
            t = k / (n - 1)
            x, y = -30.0 + 22.0 * t, s * (22.0 - 18.5 * t)
            cairn(p, x, y, 1.1 + 0.2 * (k % 2), lod)
    palisade_ring(p, lod, 2.0, 0.0, 6.0, 1.8, 26 if lod == 0 else 10, gap=math.pi)
    arc_wall(p, 2.0, 0.0, 6.6, -math.pi + 0.4, math.pi - 0.4, 1.2, 12 if lod == 0 else 6, "bark", lean=0.3)
    arc_wall(p, -12.0, -9.0, 1.6, 0.2, 2.8, 1.2, 4 if lod == 0 else 2, "leaf2")


def grain_pits(p, lod):
    # Wild-grain harvesters' stores: pits lined with stones and closed with slabs and clay, one open,
    # sheaves of wild wheat heaped from the stands, the grinding slabs and their stones, a round
    # brush hut on a stone footing.
    for k, (x, y) in enumerate(((-3.0, 2.0), (0.0, 3.0), (3.0, 1.5), (-1.0, -0.5))):
        if lod != 0 and k > 1:
            continue
        p.prism(ring_pts(x, y, 0.9, 6), -0.1, 0.03, "char" if k == 1 else "soil", 0.45 if k == 1 else 0.7)
        if lod == 0:
            for j in range(6):
                a = j / 6 * math.tau
                p.box((x + math.cos(a) * 1.05, y + math.sin(a) * 1.05, 0.05), (0.35, 0.25, 0.15), "stone", 0.8, rot_z=a)
        if k != 1:
            stone(p, x, y, 1.3, 1.1, 0.12, a=0.4 * k)
    for k in range(3 if lod == 0 else 1):
        cone(p, -6.0 + k * 1.1, -3.0 + (k % 2) * 0.8, -0.1, 0.7, 1.4, "grain", n=6 if lod == 0 else 4)
    stone(p, 4.0, -3.5, 1.4, 0.9, 0.3, a=0.2)
    if lod == 0:
        stone(p, 4.0, -3.5, 0.5, 0.35, 0.5, a=0.6)
    with p.made_of("mud"):
        cylinder(p, 7.5, 3.0, -0.2, 0.6, 2.2, "stone", n=8 if lod == 0 else 5, cap=False)
    dome(p, 7.5, 3.0, 0.6, 2.25, "leaf2", n=8 if lod == 0 else 5, rings=2, h=1.6)
    p.quad((6.95, 0.72, 0.0), (8.05, 0.72, 0.0), (8.05, 0.72, 1.4), (6.95, 0.72, 1.4), "char", 0.5)


# --- Faith ----------------------------------------------------------------------------------------

def painted_cave(p, lod):
    # A painted rock (a 16 m outcrop): its sheltered face covered with herds in red and black and
    # white, hand prints round them, offerings of antler and skulls at its foot, an ochre bowl.
    with p.made_of("sandstone"):
        block(p, 0.0, 0.0, 16.0, 6.0, -0.4, 6.2, "stone", wsh(6.2, 0.6))
        p.prism([(-8.5, -3.6), (-3.0, -4.4), (2.0, -3.4), (8.5, -4.0), (8.5, 2.0), (-8.5, 2.0)], 6.2, 7.6, "stone", wsh(7.6, 0.6, 6.2), bottom=True)
        rock_wall(p, -9.5, 9.5, 1.5, 5.0, 8.0, 11.0, 5 if lod == 0 else 3, jag=1.0)
        crag(p, -10.5, -0.5, 1.5, 3.2, lod)
        crag(p, 10.5, 0.5, 2.0, 3.6, lod)
    y = -3.03
    beast(p, -4.5, y, 3.0, 1.1, "tile")
    beast(p, 1.0, y, 3.6, 1.3, "tar")
    if lod == 0:
        beast(p, 5.0, y, 2.2, 0.9, "tile")
        beast(p, -1.5, y, 1.4, 0.8, "bone")
        with p.made_of("lacquer"):
            for k in range(7):
                x, z = -7.0 + k * 2.2, 5.0 + (k % 3) * 0.3
                p.quad((x, y, z), (x + 0.3, y, z), (x + 0.3, y, z + 0.38), (x, y, z + 0.38), "paint", 0.95)
    with p.made_of("bone"):
        for s in (-1, 1):
            p.tube((s * 1.5, -3.6, 0.0), (s * 2.2, -3.4, 1.2), 0.06, 0.04, 3, "daub", 0.9)
            if lod == 0:
                p.tube((s * 2.0, -3.45, 0.8), (s * 2.6, -3.5, 1.3), 0.04, 0.03, 3, "daub", 0.9)
    skull(p, 0.0, -3.8, 0.2, 0.3)
    if lod == 0:
        skull(p, -0.8, -3.9, 0.15, 0.22)
        with p.made_of("tile"):
            lathe(p, 1.0, -4.0, [(0.3, 0.0), (0.35, 0.2)], 6, "paint", 0.9, cap=True)


def skull_shrine(p, lod):
    # A bear shrine in the forest: a ring of posts each crowned with the skull of a bear the band has
    # honoured, a taller carved and painted pole in the middle, a platform of flat stones for the
    # offerings, bones laid in order.
    n = 8 if lod == 0 else 5
    for k in range(n):
        a = k / n * math.tau + 0.2
        x, y = math.cos(a) * 4.0, math.sin(a) * 4.0
        with p.made_of("logs"):
            p.tube((x, y, -0.2), (x, y, 2.2), 0.12, 0.1, 5 if lod == 0 else 3, "timber", 0.8, cap=False)
        skull(p, x, y, 2.35, 0.26)
    with p.made_of("logs"):
        p.tube((0, 0, -0.2), (0, 0, 4.6), 0.25, 0.2, 6 if lod == 0 else 4, "timber", wsh(4.6, 0.6))
    for k, mat in enumerate(("tile", "tar", "tile")):
        with p.made_of(mat):
            p.tube((0, 0, 2.4 + k * 0.7), (0, 0, 2.75 + k * 0.7), 0.27, 0.25, 6 if lod == 0 else 4, "paint", 0.95, cap=False)
    skull(p, 0, 0, 4.8, 0.32)
    stone(p, 0.0, -1.8, 2.4, 1.4, 0.3, a=0.1)
    if lod == 0:
        with p.made_of("bone"):
            for k in range(4):
                p.tube((-0.9 + k * 0.6, -2.2, 0.35), (-0.9 + k * 0.6, -1.4, 0.35), 0.05, 0.05, 3, "daub", 0.9)


def scaffold_burial(p, lod):
    # A burial scaffold on the plains: the dead wrapped in a painted robe on a platform of poles
    # between four forked posts, out of the wolves' reach and nearer the sky; a shield and a bundle
    # beside, streamers moving in the wind; a smaller scaffold for a child; a ring of stones.
    for k, (x, y, s, h) in enumerate(((0.0, 0.0, 1.0, 2.8), (4.5, 2.5, 0.65, 2.2))):
        if lod != 0 and k == 1:
            continue
        for sx in (-1.0, 1.0):
            for sy in (-0.6, 0.6):
                p.tube((x + sx * 1.2 * s, y + sy * s, -0.2), (x + sx * 1.2 * s, y + sy * s, h + 0.4), 0.07, 0.06, 3, "timber", 0.75, cap=False)
        for sy in (-0.5, 0.0, 0.5):
            p.tube((x - 1.4 * s, y + sy * s, h), (x + 1.4 * s, y + sy * s, h), 0.05, 0.05, 3, "timber", 0.8, cap=False)
        with p.made_of("hide"):
            p.tube((x - 1.0 * s, y, h + 0.25 * s), (x + 1.0 * s, y, h + 0.25 * s), 0.28 * s, 0.25 * s, 6 if lod == 0 else 4, "daub", 0.85)
        p.box((x, y - 0.6 * s, h + 0.7), (0.15, 0.04, 1.0), "cloth", 0.95, sway=0.5)
    if lod == 0:
        with p.made_of("hide"):
            p.tube((1.4, -0.65, 2.2), (1.4, -0.75, 2.2), 0.45, 0.45, 8, "paint", 0.9)
        for k in range(10):
            a = k / 10 * math.tau
            stone(p, math.cos(a) * 5.5, math.sin(a) * 4.5, 0.5, 0.4, 0.3, a=a)


def sacred_tree(p, lod):
    # A sacred tree: a great old tree hung with strips of hide and coloured cord, the skulls of game
    # on stakes round it, a ring of stones on the ground, an offering stone with gifts on it.
    tree(p, 0.0, 0.0, 9.0, 1.0, lod, crowns=3)
    if lod == 0:
        for k in range(10):
            a = k / 10 * math.tau
            r = 2.0 + (k % 3) * 0.5
            p.box((math.cos(a) * r, math.sin(a) * r, 5.4 - (k % 3) * 0.4), (0.08, 0.04, 1.2), "cloth" if k % 2 else "paint", 0.95, sway=0.5)
    for k in range(4 if lod == 0 else 2):
        a = k / 4 * math.tau + 0.5
        x, y = math.cos(a) * 3.5, math.sin(a) * 3.5
        p.tube((x, y, -0.2), (x, y, 1.6), 0.05, 0.05, 3, "timber", 0.75, cap=False)
        skull(p, x, y, 1.75, 0.22)
    if lod == 0:
        for k in range(12):
            a = k / 12 * math.tau
            stone(p, math.cos(a) * 5.0, math.sin(a) * 5.0, 0.45, 0.4, 0.25, a=a)
    stone(p, 0.0, -2.6, 1.2, 0.8, 0.45, a=0.1)
    if lod == 0:
        with p.made_of("tile"):
            p.box((0.2, -2.6, 0.55), (0.3, 0.3, 0.2), "paint", 0.9)


def medicine_wheel(p, lod):
    # A wheel of stones on a hilltop (24 m): a great cairn at its hub, spokes of laid stones out to a
    # ring, small cairns where the spokes meet it, set to the risings of the sun and stars.
    lathe(p, 0, 0, [(2.2, -0.2), (1.4, 0.9), (0.0, 1.4)], 8 if lod == 0 else 5, "stone", cap=False)
    spokes = 6 if lod == 0 else 4
    for k in range(spokes):
        a = k / spokes * math.tau + 0.15
        c, s = math.cos(a), math.sin(a)
        for j in range(3 if lod == 0 else 1):
            r = 3.5 + j * 2.6
            stone(p, c * r, s * r, 1.2, 0.5, 0.2, a=a)
        cairn(p, c * 11.5, s * 11.5, 0.8, lod)
    for k in range(20 if lod == 0 else 8):
        a = (k + 0.5) / (20 if lod == 0 else 8) * math.tau
        stone(p, math.cos(a) * 11.0, math.sin(a) * 11.0, 1.0, 0.45, 0.2, a=a + math.pi / 2)


# --- Trade, care, defence, council, dance, travel ------------------------------------------------

def trading_ground(p, lod):
    # A trading ground where bands meet in the season (24 m): each band's own shelter round the
    # cleared ground (a cone of hides, a lean-to of bark, a dome of boughs), the goods laid out on
    # hides between them: furs, shell strings, black glass for blades, ochre, baskets; poles with
    # streamers mark the ground.
    hearth(p, 0, 0, lod, r=0.9, stones=7)
    tipi(p, -7.0, 4.0, 2.3, 4.8, lod, band="lacquer", door_a=math.atan2(-4.0, 7.0))
    dome(p, 7.0, 5.0, -0.2, 2.2, "leaf2", n=8 if lod == 0 else 5, rings=2, h=1.9)
    f = At(0.0, 8.0)
    p.quad(f(-1.8, 0.0, 1.9), f(1.8, 0.0, 1.9), f(1.8, 2.4, -0.05), f(-1.8, 2.4, -0.05), "bark", 0.95, both=True)
    for u in (-1.5, 1.5):
        p.tube(f(u, 0.0, -0.2), f(u, 0.0, 1.95), 0.06, 0.06, 3, "bark", 0.7, cap=False)
    goods = (("hide", -4.0, -3.0), ("bone", 0.0, -4.5), ("basalt", 4.0, -3.0), ("tile", 4.5, 1.0))
    for k, (mat, x, y) in enumerate(goods):
        with p.made_of("hide"):
            p.quad((x - 1.2, y - 0.8, 0.03), (x + 1.2, y - 0.8, 0.03), (x + 1.2, y + 0.8, 0.03), (x - 1.2, y + 0.8, 0.03), "daub", 0.75)
        with p.made_of(mat):
            if mat == "tile":
                cone(p, x, y, 0.03, 0.5, 0.5, "paint", n=6)
            else:
                for j in range(3 if lod == 0 else 1):
                    p.box((x - 0.6 + j * 0.6, y, 0.15), (0.45, 0.6, 0.22), "paint" if mat == "bone" else "daub", 0.85)
    if lod == 0:
        with p.made_of("reed"):
            for k in range(2):
                lathe(p, -1.5 + k * 0.9, 3.0, [(0.3, 0.0), (0.4, 0.45), (0.36, 0.55)], 6, "daub", 0.85, cap=True)
    for x, y in ((-10.0, -6.0), (10.0, -6.0)):
        p.tube((x, y, -0.2), (x, y, 3.8), 0.06, 0.05, 3, "timber", 0.8, cap=False)
        p.box((x + 0.3, y, 3.3), (0.6, 0.04, 0.9), "cloth", 0.95, sway=0.5)


def sweat_lodge(p, lod):
    # A sweat lodge: a low dome of bent willow covered with hides, its door to the east, a fire
    # outside heating the stones that will be carried in, a small earth altar with a skull between,
    # water skins, a path of sage.
    n = 10 if lod == 0 else 6
    with p.made_of("hide"):
        dome(p, 0, 0, -0.2, 2.2, "daub", n=n, rings=3 if lod == 0 else 2, h=1.5)
    p.quad((-0.45, -2.15, -0.1), (0.45, -2.15, -0.1), (0.4, -1.95, 0.85), (-0.4, -1.95, 0.85), "char", 0.5)
    with p.made_of("mud"):
        lathe(p, 0, -3.6, [(0.7, -0.1), (0.5, 0.35), (0.0, 0.45)], 6 if lod == 0 else 4, "soil", cap=False)
    skull(p, 0, -3.6, 0.6, 0.22)
    hearth(p, 0, -6.0, lod, r=0.9, stones=0)
    if lod == 0:
        for k in range(7):
            a = k * 0.9
            p.blob((math.cos(a) * 0.45, -6.0 + math.sin(a) * 0.45, 0.22), 0.22, 0, "stone", squash=0.75, rough=0.2)
        for k in range(5):
            p.box((-0.6 + (k % 2) * 1.2, -2.6 - k * 0.9, 0.05), (0.4, 0.4, 0.12), "leaf2", 0.85)
        with p.made_of("hide"):
            for k in range(2):
                p.blob((2.4 + k * 0.5, -1.6, 0.25), 0.28, 0, "daub", squash=1.1, rough=0.1)


def hot_spring(p, lod):
    # A hot spring the band winters by: a steaming pool in a basin of pale mineral terraces rimmed
    # with dark stones, a brush windbreak, hides drying on poles, a stepping stone path.
    with p.made_of("bone"):
        for k, (r, z) in enumerate(((6.5, 0.2), (5.2, 0.45), (4.0, 0.7))):
            p.prism(ring_pts(0.6 * k, 0.4 * k, r, 10 if lod == 0 else 6), -0.3, z, "daub", 0.9 - 0.04 * k)
    water(p, ring_pts(1.2, 0.8, 2.8, 9 if lod == 0 else 6), 0.78)
    with p.made_of("basalt"):
        for k in range(9 if lod == 0 else 4):
            a = k / (9 if lod == 0 else 4) * math.tau
            stone(p, 1.2 + math.cos(a) * 3.1, 0.8 + math.sin(a) * 3.1, 0.7, 0.55, 1.0, "stone", 0.8, a=a)
    arc_wall(p, 1.0, 0.8, 7.5, 0.4, 2.3, 1.4, 6 if lod == 0 else 3, "leaf2")
    for x in (-8.0, -5.0):
        p.tube((x, -5.0, -0.2), (x, -5.0, 1.9), 0.06, 0.05, 3, "timber", 0.75, cap=False)
    p.tube((-8.0, -5.0, 1.8), (-5.0, -5.0, 1.8), 0.04, 0.04, 3, "timber", 0.75, cap=False)
    with p.made_of("hide"):
        for k in range(2 if lod == 0 else 1):
            p.quad((-7.8 + k * 1.4, -5.0, 1.75), (-6.6 + k * 1.4, -5.0, 1.75), (-6.6 + k * 1.4, -5.0, 0.6), (-7.8 + k * 1.4, -5.0, 0.6), "daub",
                   0.85, sway=0.2, both=True)


def thorn_boma(p, lod):
    # A thorn camp (24 m): a ring of cut thorn bushes piled chest high against lions and raiders,
    # one gap closed at night with a thorn bundle, grass huts inside round the fire.
    arc_wall(p, 0, 0, 11.0, -math.pi / 2 + 0.18, 1.5 * math.pi - 0.18, 1.6, 18 if lod == 0 else 9, "leaf2", lean=0.6, jag=0.5)
    if lod == 0:
        arc_wall(p, 0, 0, 11.6, -math.pi / 2 + 0.3, 1.5 * math.pi - 0.3, 1.1, 14, "bark", lean=0.4, jag=0.5)
    p.blob((2.2, -11.4, 0.6), 0.9, 0, "bark", squash=0.7, rough=0.4)
    for k in range(3 if lod == 0 else 2):
        t = math.pi / 2 + (k - 1) * 1.2
        beehive(p, math.cos(t) * 5.0, math.sin(t) * 5.0, 1.5, lod, door_a=t + math.pi)
    hearth(p, 0, -1.0, lod, r=0.6)


def lookout_tree(p, lod):
    # A lookout: a platform lashed high in a tall tree with a ladder of poles to it, where the band
    # watches for game and strangers; at its foot a beacon of piled wood ready to light, a cairn.
    tree(p, 0.0, 0.0, 16.0, 0.7, lod, crowns=2)
    with p.made_of("logs"):
        block(p, 0.0, -0.6, 3.0, 2.4, 10.0, 10.25, "timber", 0.8)
        for sx in (-1.4, 1.4):
            for sy in (-1.7, 0.5):
                p.tube((sx, sy - 0.0, 10.25), (sx, sy, 11.2), 0.05, 0.05, 3, "timber", 0.75, cap=False)
        p.tube((-1.4, -1.7, 11.1), (1.4, -1.7, 11.1), 0.04, 0.04, 3, "timber", 0.75, cap=False)
    for s in (-0.3, 0.3):
        p.tube((s, -5.0, -0.2), (s, -1.8, 10.0), 0.05, 0.05, 3, "timber", 0.8, cap=False)
    if lod == 0:
        for k in range(8):
            t = (k + 1) / 9
            p.tube((-0.3, -5.0 + 3.2 * t, 10.2 * t), (0.3, -5.0 + 3.2 * t, 10.2 * t), 0.03, 0.03, 3, "timber", 0.8, cap=False)
    with p.made_of("logs"):
        for k in range(6 if lod == 0 else 3):
            a = k / (6 if lod == 0 else 3) * math.tau
            p.tube((5.0 + math.cos(a) * 1.0, -3.0 + math.sin(a) * 1.0, -0.1), (5.0, -3.0, 2.2), 0.09, 0.07, 3, "timber", 0.8, cap=False)
    cairn(p, -4.0, -3.0, 1.4, lod)


def council_fire(p, lod):
    # The council fire (16 m): a great hearth in a ring of stones, logs for benches in two rings
    # round it (the elders nearest), the speaker's place spread with a painted hide, a carved and
    # painted pole, a hide drum.
    hearth(p, 0, 0, lod, r=1.2, stones=8)
    with p.made_of("logs"):
        for ring, (r, n) in enumerate(((3.6, 6), (6.0, 8))):
            if lod != 0 and ring == 1:
                n = 4
            for k in range(n):
                a = (k + 0.5 * ring) / n * math.tau
                c, s = math.cos(a), math.sin(a)
                L = 1.6 if ring == 0 else 2.2
                p.tube((c * r - s * L / 2, s * r + c * L / 2, 0.3), (c * r + s * L / 2, s * r - c * L / 2, 0.3), 0.28, 0.28, 6 if lod == 0 else 4,
                       "timber", 0.8)
        p.tube((0, 4.8, -0.2), (0, 4.8, 5.0), 0.25, 0.2, 6 if lod == 0 else 4, "timber", wsh(5.0, 0.6))
    for k, mat in enumerate(("tile", "bone", "tar", "tile")):
        if lod != 0 and k % 2:
            continue
        with p.made_of(mat):
            p.tube((0, 4.8, 1.8 + k * 0.7), (0, 4.8, 2.2 + k * 0.7), 0.27, 0.25, 6 if lod == 0 else 4, "paint", 0.95, cap=False)
    with p.made_of("hide"):
        p.quad((-1.0, 2.9, 0.62), (1.0, 2.9, 0.62), (1.0, 4.1, 0.62), (-1.0, 4.1, 0.62), "paint", 0.9)
    if lod == 0:
        with p.made_of("hide"):
            cylinder(p, 2.4, 2.6, 0.0, 0.5, 0.5, "daub", n=8)


def dance_ground(p, lod):
    # A dance ground (20 m): a ring of earth beaten bare by many feet, tall posts round it hung with
    # streamers and carved masks, a great hollow log drum on its rests, a fire at the centre, logs
    # for the watchers.
    with p.made_of("mud"):
        p.prism(ring_pts(0, 0, 8.0, 14 if lod == 0 else 8), -0.2, 0.03, "soil", 0.9)
    n = 10 if lod == 0 else 5
    for k in range(n):
        a = k / n * math.tau
        x, y = math.cos(a) * 8.6, math.sin(a) * 8.6
        p.tube((x, y, -0.2), (x, y, 3.6), 0.09, 0.07, 4 if lod == 0 else 3, "timber", 0.8, cap=False)
        if lod == 0:
            p.box((x, y, 3.0), (0.06, 0.06, 1.1), "cloth", 0.95, sway=0.5)
            if k % 3 == 0:
                with p.made_of("lacquer" if k % 2 else "bone"):
                    p.box((x - math.cos(a) * 0.15, y - math.sin(a) * 0.15, 2.4), (0.45, 0.45, 0.6), "paint", 0.95, rot_z=a)
    hearth(p, 0, 0, lod, r=0.8)
    with p.made_of("logs"):
        p.tube((-2.0, 4.0, 0.7), (2.0, 4.0, 0.7), 0.6, 0.6, 8 if lod == 0 else 5, "timber", 0.85)
        for x in (-1.4, 1.4):
            p.tube((x, 3.5, -0.1), (x, 4.5, -0.1), 0.15, 0.15, 4, "timber", 0.7)
    p.quad((-1.5, 3.9, 1.31), (1.5, 3.9, 1.31), (1.5, 4.1, 1.31), (-1.5, 4.1, 1.31), "char", 0.4)
    if lod == 0:
        with p.made_of("logs"):
            for k in range(3):
                a = -math.pi / 2 + (k - 1) * 0.5
                c, s = math.cos(a), math.sin(a)
                p.tube((c * 10.5 - s, s * 10.5 + c, 0.25), (c * 10.5 + s, s * 10.5 - c, 0.25), 0.25, 0.25, 5, "timber", 0.8)


def canoe_landing(p, lod):
    # A canoe landing: a beach where dugouts and a bark canoe are drawn up out of the water, paddles
    # stood in a rack, a fire to dry out by, a basket of the catch.
    water(p, [(-12.0, -14.0), (12.0, -14.0), (12.0, -5.0), (-12.0, -5.0)])
    with p.made_of("sandstone"):
        p.quad((-12.0, -5.0, 0.07), (12.0, -5.0, 0.07), (12.0, 2.0, 0.02), (-12.0, 2.0, 0.02), "soil", 0.8)
    with p.made_of("logs"):
        for k, (x, a) in enumerate(((-6.0, 1.45), (-2.5, 1.6), (1.0, 1.5))):
            if lod != 0 and k == 2:
                continue
            hull(p, At(x, -3.0, a), 6.0, 0.9, 0.55, "timber")
    hull(p, At(5.0, -2.0, 1.7), 5.0, 0.9, 0.45, "bark")
    for x in (7.0, 10.0):
        p.tube((x, 1.0, -0.2), (x, 1.0, 1.4), 0.06, 0.06, 3, "timber", 0.75, cap=False)
    p.tube((7.0, 1.0, 1.3), (10.0, 1.0, 1.3), 0.04, 0.04, 3, "timber", 0.75, cap=False)
    if lod == 0:
        for k in range(5):
            x = 7.3 + k * 0.6
            p.tube((x, 1.4, 0.0), (x, 0.9, 1.9), 0.03, 0.03, 3, "timber", 0.8, cap=False)
            p.box((x, 1.35, 0.4), (0.15, 0.05, 0.6), "timber", 0.85, tilt=(-0.26, 'X'))
        with p.made_of("reed"):
            lathe(p, -9.0, 0.0, [(0.35, 0.0), (0.45, 0.5), (0.42, 0.6)], 6, "daub", 0.85, cap=True)
    hearth(p, -8.0, 2.5, lod, r=0.5)


def log_bridge(p, lod):
    # A log bridge: a great tree felled across a stream, its root plate still on the far bank, a rope
    # of twisted bark for a handrail on forked stakes, stepping stones in the shallows beside it, a
    # cairn to show the crossing.
    water(p, [(-14.0, -3.5), (14.0, -3.5), (14.0, 3.5), (-14.0, 3.5)])
    with p.made_of("logs"):
        p.tube((0.0, -8.0, 0.55), (0.6, 8.0, 0.65), 0.55, 0.42, 8 if lod == 0 else 5, "timber", 0.85)
    p.blob((0.7, 9.0, 1.2), 1.6, 1 if lod == 0 else 0, "bark", squash=0.85, rough=0.45)
    for y in (-7.0, -3.6, 3.6, 7.0):
        x = 1.2 + y * 0.0375
        p.tube((x, y, -0.2), (x, y, 1.9), 0.05, 0.05, 3, "timber", 0.75, cap=False)
    p.tube((1.2 - 0.26, -7.0, 1.8), (1.2 + 0.26, 7.0, 1.8), 0.025, 0.025, 3, "rope", 0.8, cap=False)
    for k in range(6 if lod == 0 else 3):
        stone(p, -4.0 + (k % 2) * 0.6, -3.0 + k * (6.0 / (5 if lod == 0 else 2)), 0.8, 0.7, 0.25, a=0.4 * k)
    cairn(p, -2.5, -6.0, 1.3, lod)


def trail_cairns(p, lod):
    # Stone figures on the tundra: standing stones piled in the shape of people to say "someone has
    # been here", "this way", "the caribou cross here"; smaller cairns along the trail, a sled and a
    # travois left by them.
    def figure(x, y, s, a):
        f = At(x, y, a)
        for u in (-0.35, 0.35):
            stone(p, *f(u * s, 0)[:2], 0.35 * s, 0.3 * s, 0.9 * s, a=a)
        p.box(f(0.0, 0.0, 1.0 * s), (1.0 * s, 0.32 * s, 0.22 * s), "stone", 0.85, rot_z=a)
        p.box(f(0.0, 0.0, 1.45 * s), (0.5 * s, 0.32 * s, 0.7 * s), "stone", 0.8, rot_z=a + 0.1)
        p.box(f(0.0, 0.0, 1.9 * s), (1.6 * s, 0.25 * s, 0.18 * s), "stone", 0.88, rot_z=a)
        p.box(f(0.0, 0.0, 2.2 * s), (0.35 * s, 0.3 * s, 0.4 * s), "stone", 0.92, rot_z=a + 0.3)

    figure(0.0, 0.0, 1.7, 0.2)
    if lod == 0:
        figure(-6.0, 4.5, 1.2, -0.4)
    for k in range(4 if lod == 0 else 2):
        cairn(p, 3.5 + k * 3.0, -2.0 - k * 1.2, 1.1, lod)
    with p.made_of("logs"):
        for s in (-0.45, 0.45):
            p.tube((-4.0, -4.0 + s, 0.1), (-1.2, -4.0 + s, 0.25), 0.07, 0.07, 4, "timber", 0.8)
        if lod == 0:
            for k in range(5):
                p.box((-3.6 + k * 0.55, -4.0, 0.3), (0.12, 1.0, 0.05), "timber", 0.85)
    with p.made_of("hide"):
        p.box((-2.6, -4.0, 0.55), (1.6, 0.8, 0.5), "daub", 0.85)
