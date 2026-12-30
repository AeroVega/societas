# What shows that a village holds a way: its mills and wells, drains and kilns, its signs of sickness, and
# the places where it counts, pays, teaches and remembers. Same conventions as settlement_kit.py: metres,
# z up, standing on z = 0, the front toward -y, a palette slot on every face. Placed by
# TownDresser.lay_civic and lay_mills (game/scripts/town_dresser.gd).
#
# The corner colour's blue channel carries motion (scenery_body.gdshaderinc): under the SPIN flag it is the
# height of the axle a corner turns about, divided by 16, with the axle along y through x = 0; under SMOKE
# it is the phase of a rising puff. Corners with none stand still.
import math

from societas_art import _rect, _ring

SOLE = -0.12


def _n(lod, fine, far=5):
    return fine if lod == 0 else far


def _posts(p, lod, pts, h, r=0.08, slot="timber", shade=0.8):
    for x, y in pts:
        p.tube((x, y, -0.2), (x, y, h), r * 1.15, r, _n(lod, 6, 4), slot, shade, cap=lod == 0)


def _slopes(p, lod, w, d, z0, z1, slot="thatch", shade=1.0, cx=0.0, cy=0.0):
    # A pitched roof with its ridge along x, and courses laid across its slopes.
    for s in (-1, 1):
        a, b = (cx - w / 2, cy + s * d / 2, z0), (cx + w / 2, cy + s * d / 2, z0)
        c, e = (cx + w / 2, cy, z1), (cx - w / 2, cy, z1)
        q = [a, b, c, e] if s < 0 else [e, c, b, a]
        p.quad(*q, slot, shade if s < 0 else shade * 0.92)
        p.quad(*q[::-1], slot, 0.4)
        if lod == 0:
            for f in (0.02, 0.36, 0.68):
                y, z = cy + s * d / 2 * (1 - f), z0 + (z1 - z0) * f
                p.box((cx, y, z + 0.06), (w + 0.04, 0.16, 0.11), slot, shade * 0.75)
    if lod == 0:
        p.tube((cx - w / 2 - 0.08, cy, z1 + 0.05), (cx + w / 2 + 0.08, cy, z1 + 0.05), 0.11, 0.11, 6, "timber", 0.8)


def _cone(p, lod, x, y, r, z0, z1, slot="thatch"):
    n = _n(lod, 12, 7)
    p.tube((x, y, z0), (x, y, z1), r, 0.04, n, slot, 1.0, cap=False)
    if lod == 0:
        p.tube((x, y, z0 + (z1 - z0) * 0.34), (x, y, z1 + 0.04), r * 0.7, 0.04, n, slot, 0.84, cap=False)


def _water(p, x, y, w, d, z):
    p.box((x, y, z), (w, d, 0.04), "cloth", 0.5)


def _pot(p, lod, x, y, z, r, slot="daub"):
    p.blob((x, y, z + r), r, 2 if lod == 0 else 1, slot, squash=1.1, rough=0.03)
    p.tube((x, y, z + r * 1.9), (x, y, z + r * 2.35), r * 0.45, r * 0.6, _n(lod, 7), slot, 0.8)


def _wheel(p, lod, hub, radius, width, paddles, spokes, buckets=False, rim="bark"):
    # A wheel in the x-z plane, turning about the y axis at `hub` (x must be 0).
    spin = hub[2] / 16.0
    cx, cy, cz = hub
    n = paddles if lod == 0 else max(6, paddles // 2)

    def at(a, r, y=0.0):
        return (cx + math.cos(a) * r, cy + y, cz + math.sin(a) * r)
    for k in range(n):
        a, b = k / n * math.tau, (k + 1) / n * math.tau
        for y in ((-width / 2, width / 2) if lod == 0 else (0.0,)):
            for r in ((radius, radius * 0.82) if lod == 0 else (radius,)):
                p.tube(at(a, r, y), at(b, r, y), 0.07, 0.07, 4, rim, 0.85, sway=spin, cap=False)
        tilt = (math.pi / 2 - a, 'Y')
        if buckets:
            p.tube(at(a, radius + 0.02, -width * 0.2), at(a, radius + 0.02, width * 0.55), 0.17, 0.2, _n(lod, 6, 4), "daub", 0.9, sway=spin)
        else:
            p.box(at(a, radius + 0.12), (0.12, width + 0.22, 0.5), "timber", 0.95, tilt=tilt, sway=spin)
    for k in range(spokes):
        a = k / spokes * math.tau
        p.tube(at(a, 0.15), at(a, radius * 0.95), 0.09, 0.07, 4, "timber", 0.9, sway=spin, cap=False)
    p.tube((cx, cy - width / 2 - 0.16, cz), (cx, cy + width / 2 + 0.16, cz), 0.24, 0.24, _n(lod, 10, 6), "bark", 0.7, sway=spin)


# --- Power ----------------------------------------------------------------------------

def water_mill(p, lod):
    # A stone undercroft and a timber loft under thatch; the wheel stands proud of its front, in the water.
    with p.made_of("ashlar"):
        p.prism([(x, y + 1.1) for x, y in _rect(6.2, 4.6)], -0.6, 2.2, "stone", 0.85)
    with p.made_of("boards"):
        p.prism([(x, y + 1.1) for x, y in _rect(5.8, 4.2)], 2.2, 4.3, "timber", 0.95)
    _slopes(p, lod, 6.8, 5.6, 4.0, 6.2, cy=1.1)
    for x in (-2.9, 2.9):
        p.tri((x, -1.0, 4.3), (x, 3.2, 4.3), (x, 1.1, 5.85), "timber", 0.8, both=True)
    if lod == 0:
        for x in (-2.9, -1.0, 1.0, 2.9):
            p.box((x, -1.02, 3.25), (0.18, 0.1, 2.1), "bark", 0.7)
        p.box((0, -1.02, 2.25), (6.0, 0.14, 0.18), "bark", 0.7)
        for x in (-2.0, 2.0):
            p.box((x, -1.03, 3.4), (0.7, 0.08, 0.7), "char", 0.7)
        p.box((3.12, 1.4, 1.1), (0.1, 1.1, 2.0), "char", 0.6)       # the door, on the landward end
        for k in range(3):
            p.blob((3.6, -0.2 + 0.55 * k, 0.35), 0.34, 1, "cloth", squash=1.15, rough=0.06)   # sacks
    _wheel(p, lod, (0.0, -2.0, 2.5), 2.75, 0.9, 16, 8)
    p.box((0, -1.2, 2.5), (0.34, 1.1, 0.34), "bark", 0.7)
    for x in (-3.3, 3.3):
        p.box((x, -2.0, 0.5), (0.45, 1.4, 2.6), "stone", 0.7)


def windmill(p, lod):
    # A tapering tower of daub on a stone ring, a gallery door, a thatched cap and four cloth sails.
    n = _n(lod, 14, 8)
    with p.made_of("ashlar"):
        p.tube((0, 0, -0.4), (0, 0, 1.2), 2.75, 2.55, n, "stone", 0.82)
    p.tube((0, 0, 1.2), (0, 0, 6.9), 2.4, 1.7, n, "daub", 0.98, cap=False)
    if lod == 0:
        for z, r in ((3.0, 2.2), (6.8, 1.78)):
            p.tube((0, 0, z), (0, 0, z + 0.18), r + 0.08, r + 0.06, n, "timber", 0.75)
        p.box((0, -2.55, 0.85), (1.1, 0.3, 1.9), "char", 0.6)
        p.box((0, -2.62, 1.86), (1.4, 0.3, 0.2), "timber", 0.8)
        p.box((0, -2.08, 4.4), (0.6, 0.2, 0.8), "char", 0.7)
    _cone(p, lod, 0.0, 0.0, 2.25, 6.9, 8.9)
    hub = (0.0, -2.3, 6.9)
    spin = hub[2] / 16.0
    p.tube((0, -2.55, 6.9), (0, -1.2, 6.9), 0.24, 0.24, _n(lod, 8), "bark", 0.7, sway=spin)
    for k in range(4):
        a = (k + 0.5) / 4.0 * math.tau
        d, side = (math.cos(a), math.sin(a)), (-math.sin(a), math.cos(a))

        def at(r, s, y=-2.45):
            return (d[0] * r + side[0] * s, y, hub[2] + d[1] * r + side[1] * s)
        p.tube(at(0.1, 0.0), at(5.0, 0.0), 0.11, 0.07, 4, "timber", 0.95, sway=spin, cap=False)
        p.quad(at(1.0, 0.1, -2.42), at(4.9, 0.1, -2.42), at(4.9, 1.15, -2.42), at(1.0, 0.9, -2.42), "cloth", 1.0, sway=spin, both=True)
        if lod == 0:
            for r in (1.0, 2.3, 3.6, 4.9):
                p.tube(at(r, 0.0), at(r, 1.18), 0.05, 0.05, 4, "timber", 0.8, sway=spin, cap=False)
            p.tube(at(1.0, 1.18), at(4.9, 1.18), 0.05, 0.05, 4, "timber", 0.8, sway=spin, cap=False)


def lifting_wheel(p, lod):
    # A wheel of pots in the stream, emptying into a trough carried on trestles to the fields behind it.
    _wheel(p, lod, (0.0, 0.0, 2.7), 2.7, 0.7, 14, 7, buckets=True)
    for x in (-3.3, 3.3):
        for y in (-0.75, 0.75):
            p.tube((x * 1.08, y * 1.25, -0.6), (x * 0.16, y, 2.75), 0.14, 0.11, _n(lod, 6, 4), "timber", 0.75)
    p.box((0, 0.75, 2.72), (1.2, 0.22, 0.22), "bark", 0.7)
    for side in (-0.3, 0.3):
        p.box((1.9 + side * 0.0, 0.75 + side, 4.75), (2.8, 0.08, 0.34), "timber", 0.85)
    p.box((1.9, 0.75, 4.6), (2.8, 0.62, 0.08), "timber", 0.7)
    _water(p, 1.9, 0.75, 2.7, 0.46, 4.68)
    for x, y in ((3.2, 0.8), (3.2, 2.6), (3.2, 4.4)):
        _posts(p, lod, [(x - 0.3, y), (x + 0.3, y)], 4.5 - (y - 0.8) * 0.45, 0.09)
    p.box((3.2, 2.7, 3.55), (0.6, 4.1, 0.1), "timber", 0.7, tilt=(-0.43, 'X'))
    p.box((3.2, 2.7, 3.64), (0.4, 4.0, 0.04), "cloth", 0.5, tilt=(-0.43, 'X'))


def sweep(p, lod):
    # A weighted beam on a mud pillar, its bucket over the water's edge, and the basin it fills.
    with p.made_of("mud"):
        p.tube((0, 0.6, -0.2), (0, 0.6, 2.6), 0.62, 0.42, _n(lod, 9), "daub", 0.9)
    p.tube((0, 2.7, 1.9), (0, -2.0, 4.2), 0.11, 0.08, _n(lod, 6, 4), "timber", 0.85)
    p.blob((0, 2.75, 1.85), 0.48, 2 if lod == 0 else 1, "rock", squash=0.9, rough=0.12)
    p.tube((0, -2.0, 4.2), (0, -2.0, 1.2), 0.025, 0.025, 4, "rope", 0.8, cap=False)
    p.tube((0, -2.0, 0.75), (0, -2.0, 1.25), 0.2, 0.32, _n(lod, 8), "daub", 0.85)
    for x in (-0.85, 0.85):
        p.box((x, -0.9, 0.16), (0.2, 1.5, 0.44), "stone", 0.85)
    for y in (-1.65, -0.15):
        p.box((0, y, 0.16), (1.9, 0.2, 0.44), "stone", 0.9)
    _water(p, 0, -0.9, 1.5, 1.3, 0.28)


def pump(p, lod):
    # A headframe over a shaft: a turning wheel draws a chain of water up and spills it into a launder.
    with p.made_of("ashlar"):
        p.tube((0, 0, -0.3), (0, 0, 0.7), 1.3, 1.2, _n(lod, 10, 7), "stone", 0.85)
    p.tube((0, 0, 0.71), (0, 0, 0.74), 0.9, 0.9, _n(lod, 10, 7), "char", 0.6)
    for x in (-1.75, 1.75):
        for y in (-0.9, 0.9):
            p.tube((x, y * 1.35, -0.3), (x * 0.2, y * 0.7, 4.3), 0.13, 0.1, _n(lod, 6, 4), "timber", 0.8)
    for y in (-0.63, 0.63):
        p.box((0, y, 4.2), (1.0, 0.18, 0.2), "bark", 0.7)
    _wheel(p, lod, (0.0, 0.0, 4.2), 1.6, 0.34, 10, 6)
    for x in (-0.45, 0.45):
        p.tube((x, 0, 4.1), (x, 0, 0.7), 0.035, 0.035, 4, "rope", 0.75, cap=False)
    p.box((2.1, 0, 0.62), (2.6, 0.62, 0.1), "timber", 0.75)
    for y in (-0.34, 0.34):
        p.box((2.1, y, 0.8), (2.6, 0.09, 0.3), "timber", 0.85)
    _water(p, 2.1, 0, 2.5, 0.5, 0.72)
    _posts(p, lod, [(3.2, -0.25), (3.2, 0.25)], 0.6, 0.08)
    if lod == 0:
        for k in range(3):
            _pot(p, lod, -2.3, -0.8 + 0.8 * k, -0.02, 0.28)


# --- Water and health -----------------------------------------------------------------

def well(p, lod):
    # A stone curb, a windlass between two posts, a thatched hood, and the pots set down beside it.
    n = _n(lod, 12, 7)
    with p.made_of("ashlar"):
        p.tube((0, 0, -0.2), (0, 0, 0.95), 1.3, 1.22, n, "stone", 0.95)
        p.tube((0, 0, 0.95), (0, 0, 1.1), 1.4, 1.4, n, "stone", 1.0)
    p.tube((0, 0, 1.11), (0, 0, 1.13), 0.95, 0.95, n, "char", 0.55)
    _posts(p, lod, [(-1.15, 0), (1.15, 0)], 3.2, 0.11)
    p.tube((-1.3, 0, 2.3), (1.3, 0, 2.3), 0.14, 0.14, _n(lod, 8), "bark", 0.85)
    p.tube((0.3, 0, 2.2), (0.3, 0, 1.75), 0.025, 0.025, 4, "rope", 0.8, cap=False)
    p.tube((0.3, 0, 1.3), (0.3, 0, 1.75), 0.2, 0.26, _n(lod, 8), "timber", 0.95)
    _slopes(p, lod, 3.0, 2.3, 3.0, 4.0)
    if lod == 0:
        p.tube((1.3, 0, 2.3), (1.55, 0, 2.55), 0.04, 0.04, 4, "timber", 0.8)
        _pot(p, lod, 1.75, -0.7, -0.02, 0.3)
        _pot(p, lod, 1.9, -0.05, -0.02, 0.22)


def drain(p, lod):
    # Four metres of stone-lined drain along y, with a slab to step over it.
    p.box((0, 0, 0.2), (0.55, 4.0, 0.12), "char", 0.85)
    for x in (-0.43, 0.43):
        if lod == 0:
            for k in range(5):
                p.box((x, -1.6 + 0.8 * k, 0.22), (0.32, 0.78, 0.56 - 0.03 * (k % 2)), "stone", 0.66 - 0.06 * (k % 3))
        else:
            p.box((x, 0, 0.22), (0.32, 4.0, 0.55), "stone", 0.63)
    p.box((0, 0.4, 0.54), (1.25, 0.85, 0.12), "stone", 0.6)


def spring_house(p, lod):
    # A vaulted stone house over the spring, its basin open at the front and a lip that spills.
    with p.made_of("ashlar"):
        p.box((0, 1.35, 1.0), (3.4, 0.45, 2.3), "stone", 0.95)
        for x in (-1.5, 1.5):
            p.box((x, 0.1, 1.0), (0.42, 2.6, 2.3), "stone", 0.9)
    _slopes(p, lod, 3.9, 3.4, 2.05, 3.25, slot="rock", cy=0.15)
    for x in (-1.95, 1.95):
        p.tri((x * 0.86, -1.2, 2.15), (x * 0.86, 1.5, 2.15), (x * 0.86, 0.15, 3.05), "stone", 0.75, both=True)
    with p.made_of("ashlar"):
        p.box((0, -1.25, 0.28), (2.6, 0.28, 0.7), "stone", 1.0)
    _water(p, 0, -0.15, 2.55, 2.0, 0.5)
    if lod == 0:
        p.box((0, 1.1, 1.15), (0.5, 0.12, 0.5), "moss", 0.9)
        p.tube((0, 1.12, 1.05), (0, 0.75, 0.95), 0.07, 0.06, 6, "stone", 0.7)
        for x in (-1.2, 1.2):
            p.blob((x, -1.5, 0.1), 0.3, 1, "moss", squash=0.55)


def _kiln(p, lod, lit):
    # A domed updraft kiln with its stoke-hole, its chimney, and the fuel stacked beside it.
    n = _n(lod, 12, 7)
    with p.made_of("brick"):
        p.tube((0, 0, -0.2), (0, 0, 1.25), 2.3, 2.2, n, "daub", 0.85)
        p.tube((0, 0, 1.25), (0, 0, 2.25), 2.2, 1.45, n, "daub", 0.95)
        p.tube((0, 0, 2.25), (0, 0, 2.85), 1.45, 0.55, n, "daub", 1.0)
        p.tube((0, 0, 2.8), (0, 0, 4.4), 0.55, 0.4, _n(lod, 8, 6), "daub", 0.8)
        p.box((0, -2.3, 0.55), (1.5, 0.6, 1.4), "daub", 0.75)
    p.box((0, -2.63, 0.5), (0.8, 0.1, 0.85), "paint" if lit else "char", 1.0)
    p.tube((0, 0, 4.4), (0, 0, 4.5), 0.46, 0.46, _n(lod, 8, 6), "char", 0.6)
    if lod == 0:
        for k in range(9):
            row, col = k // 3, k % 3
            y = -0.9 + 0.3 * col + 0.15 * row
            p.tube((2.25, y, 0.14 + 0.26 * row), (3.35, y, 0.14 + 0.26 * row), 0.14, 0.14, 6, "bark", 0.75)
        for k in range(3):
            _pot(p, lod, -2.5 - 0.25 * (k % 2), -1.0 + 0.75 * k, -0.02, 0.3, "paint" if k == 1 else "daub")
    if lit:
        for k in range(5):
            # (A puff with no phase would stand still, so the first starts just above none.)
            p.blob((0, 0, 4.9), 0.5, 1, "rock", squash=0.85, rough=0.25, shade=1.0, sway=0.02 + k / 5.0, smooth=False)


def kiln(p, lod):
    _kiln(p, lod, False)


def kiln_lit(p, lod):
    _kiln(p, lod, True)


def _furnace(p, lod, lit):
    # A tall draught furnace with a pair of bellows, a slag heap and the ingots cooled from it.
    n = _n(lod, 10, 7)
    with p.made_of("ashlar"):
        p.box((0, 0, 0.2), (3.4, 3.4, 0.7), "stone", 0.75)
    with p.made_of("mud"):
        p.tube((0, 0, 0.5), (0, 0, 2.6), 1.35, 1.0, n, "daub", 0.82)
        p.tube((0, 0, 2.6), (0, 0, 4.6), 1.0, 0.55, n, "daub", 0.72)
    if lod == 0:
        for z, r in ((1.1, 1.3), (2.4, 1.05), (3.7, 0.8)):
            with p.made_of("iron"):
                p.tube((0, 0, z), (0, 0, z + 0.14), r + 0.04, r, n, "timber", 0.7, cap=False)
    p.tube((0, 0, 4.6), (0, 0, 4.72), 0.6, 0.6, n, "char", 0.5)
    p.box((0, -1.34, 0.95), (0.62, 0.2, 0.75), "paint" if lit else "char", 1.0)
    for x in (-1.0, 1.0):
        p.box((x * 1.95, 0.1, 0.75), (1.2, 0.85, 0.24), "timber", 0.85, tilt=(x * 0.14, 'Y'))
        p.box((x * 1.95, 0.1, 0.5), (1.05, 0.72, 0.3), "rope", 0.7)
        p.tube((x * 1.4, 0.1, 0.55), (x * 0.9, 0.0, 0.7), 0.09, 0.07, 5, "daub", 0.7)
    if lod == 0:
        p.stone((-1.7, 1.7, 0.2), (0.9, 0.8, 0.55), 22, "char")
        with p.made_of("bronze"):
            for k in range(6):
                p.box((1.3 + 0.45 * (k % 3), -1.9 - 0.3 * (k // 3), 0.1), (0.36, 0.2, 0.18), "paint", 0.9)
    if lit:
        for k in range(5):
            p.blob((0, 0, 5.1), 0.55, 1, "rock", squash=0.85, rough=0.25, shade=1.0, sway=0.02 + k / 5.0, smooth=False)


def furnace(p, lod):
    _furnace(p, lod, False)


def furnace_lit(p, lod):
    _furnace(p, lod, True)


def sick_mark(p, lod):
    # A pole with a long red cloth, set at a door with sickness behind it.
    p.tube((0, 0, -0.9), (0, 0, 4.6), 0.14, 0.09, _n(lod, 6, 4), "timber", 0.85)
    p.tube((0, 0, 4.45), (1.75, 0, 4.45), 0.06, 0.05, 4, "timber", 0.8)
    for k in range(3 if lod == 0 else 1):
        w = 1.55 / (3 if lod == 0 else 1)
        x = 0.15 + w * k
        drop = 1.9 - 0.25 * (k % 2) if lod == 0 else 1.7
        p.quad((x, 0, 4.4), (x + w - 0.03, 0, 4.4), (x + w - 0.03, 0.05 * k, 4.4 - drop), (x, 0.05 * k, 4.4 - drop), "paint", 1.0, both=True,
               sway=0.0)
    if lod == 0:
        _pot(p, lod, -0.55, -0.2, -0.02, 0.24, "paint")


def barrier(p, lod):
    # A shut gate across a road, 7 m wide along x, with a red cloth on it and a watch fire's stones.
    for x in (-3.45, 3.45):
        p.tube((x, 0, -0.8), (x, 0, 2.4), 0.26, 0.22, _n(lod, 7, 4), "bark", 0.85)
    for z in (0.55, 1.2, 1.85):
        p.tube((-3.4, 0, z), (3.4, 0, z), 0.11, 0.11, _n(lod, 6, 4), "timber", 0.95)
    for s in (-1, 1):
        p.tube((s * 3.3, -0.14, 0.4), (s * 0.15, -0.14, 1.9), 0.08, 0.08, 4, "timber", 0.8)
    p.quad((-0.65, -0.25, 2.1), (0.65, -0.25, 2.1), (0.65, -0.25, 1.05), (-0.65, -0.25, 1.05), "paint", 1.0, both=True)
    if lod == 0:
        for k in range(7):
            x = -2.9 + 0.95 * k
            p.tube((x, 0.0, 1.85), (x, 0.0, 2.35), 0.08, 0.01, 5, "bark", 0.8)
        for a in range(6):
            p.stone((4.4 + 0.42 * math.cos(a), -0.5 + 0.42 * math.sin(a), 0.05), (0.18, 0.18, 0.14), 12, "rock")


def sick_house(p, lod):
    # A long white awning on posts, pallets under it, water jars and a fire for boiling.
    _posts(p, lod, [(x, y) for x in (-3.3, 0.0, 3.3) for y in (-1.8, 1.8)], 2.4, 0.11)
    for s in (-1, 1):
        q = [(-3.8, s * 2.2, 2.25), (3.8, s * 2.2, 2.25), (3.8, 0, 3.3), (-3.8, 0, 3.3)]
        if s > 0:
            q.reverse()
        p.quad(*q, "cloth", 1.0 if s < 0 else 0.9, both=True, sway=0.0)
    p.tube((-3.9, 0, 3.32), (3.9, 0, 3.32), 0.08, 0.08, 5, "timber", 0.8)
    for x in (-2.2, 0.0, 2.2):
        p.box((x, 0.1, 0.2), (0.95, 2.4, 0.3), "timber", 0.7)
        p.box((x, 0.1, 0.42), (0.85, 2.3, 0.16), "rope", 0.95)
        if lod == 0:
            p.box((x, 0.95, 0.55), (0.6, 0.4, 0.14), "cloth", 0.85)
    if lod == 0:
        for k in range(3):
            _pot(p, lod, 4.0, -1.2 + 0.65 * k, -0.02, 0.28)
        for a in range(7):
            p.stone((-4.3 + 0.45 * math.cos(a * 0.9), -0.9 + 0.45 * math.sin(a * 0.9), 0.05), (0.17, 0.17, 0.13), 12, "rock")
        _pot(p, lod, -4.3, -0.9, 0.12, 0.32, "char")


# --- Counting -------------------------------------------------------------------------

def tally_post(p, lod):
    # Notched sticks hung in bundles on a frame, and a board of counted stones.
    _posts(p, lod, [(-1.3, 0), (1.3, 0)], 2.3, 0.11)
    p.tube((-1.45, 0, 2.2), (1.45, 0, 2.2), 0.08, 0.08, 6, "bark", 0.85)
    n = 12 if lod == 0 else 5
    for k in range(n):
        x = -1.1 + 2.2 * k / (n - 1)
        low = 0.9 + 0.35 * ((k * 5) % 4) / 3
        p.tube((x, 0, 2.15), (x, 0, 1.75), 0.015, 0.015, 3, "rope", 0.8, cap=False)
        p.box((x, 0, (1.75 + low) / 2), (0.11, 0.08, 1.75 - low), "timber", 1.0)
        if lod == 0:
            for j in range(3):
                p.box((x, -0.045, low + 0.14 + 0.17 * j), (0.12, 0.02, 0.03), "char", 0.8)
    p.box((0, -0.95, 0.5), (1.9, 0.75, 0.1), "timber", 0.85)
    for x in (-0.85, 0.85):
        p.box((x, -0.95, 0.22), (0.12, 0.6, 0.5), "bark", 0.75)
    if lod == 0:
        for k in range(14):
            p.stone((-0.75 + 0.22 * (k % 7), -1.1 + 0.3 * (k // 7), 0.6), (0.08, 0.08, 0.06), 10, "stone" if k % 5 else "paint", floor=0.55)


def calendar_stones(p, lod):
    # A ring of standing stones round a gnomon, the two that mark the turning days taller and capped.
    n = 12
    for k in range(n):
        a = k / n * math.tau
        tall = k in (0, 6)
        h = 1.9 if tall else 1.05
        p.stone((3.6 * math.cos(a), 3.6 * math.sin(a), h * 0.45), (0.34, 0.26, h * 0.55), 18 if lod == 0 else 9, "stone",
                flat_top=0.2, rot=a, sink=0.8)
        if tall:
            p.blob((3.6 * math.cos(a), 3.6 * math.sin(a), h + 0.18), 0.17, 1, "paint", rough=0.02)
    with p.made_of("ashlar"):
        p.tube((0, 0, -0.8), (0, 0, 0.14), 2.2, 2.2, _n(lod, 16, 8), "stone", 0.9)
    p.tube((0, 0, 0.1), (0, 0, 2.6), 0.18, 0.05, _n(lod, 6, 4), "rock", 0.95)
    if lod == 0:
        for k in range(7):
            a = math.pi * (0.2 + 0.1 * k)
            p.box((1.65 * math.cos(a), 1.65 * math.sin(a), 0.17), (0.34, 0.07, 0.05), "char", 0.8, rot_z=a)


def knot_frame(p, lod):
    # Accounts knotted into cords, hung from a beam in three colours under a little roof.
    _posts(p, lod, [(-1.6, 0), (1.6, 0)], 2.7, 0.12)
    p.tube((-1.75, 0, 2.3), (1.75, 0, 2.3), 0.09, 0.09, 6, "timber", 0.9)
    n = 15 if lod == 0 else 6
    for k in range(n):
        x = -1.4 + 2.8 * k / (n - 1)
        low = 0.55 + 0.6 * ((k * 7) % 5) / 4
        slot = ("cloth", "paint", "grain")[k % 3]
        p.tube((x, 0, 2.25), (x, 0, low), 0.035, 0.035, 4, slot, 0.95, cap=False)
        if lod == 0:
            for j in range(1 + k % 3):
                p.blob((x, 0, low + 0.22 + 0.3 * j), 0.075, 1, slot, rough=0.0)
    _slopes(p, lod, 3.9, 1.3, 2.6, 3.15)
    p.box((0, 0.7, 0.3), (1.6, 0.5, 0.12), "timber", 0.8)


def scribe_house(p, lod):
    # A plastered house of records: a deep porch on columns, racks of tablets, and a painted sign.
    with p.made_of("plaster"):
        p.prism([(x, y + 0.9) for x, y in _rect(5.0, 3.4)], -0.2, 2.8, "daub", 0.98)
    with p.made_of("tile"):
        _slopes(p, lod, 5.7, 4.2, 2.65, 4.1, cy=0.9)
    for x in (-2.5, 2.5):
        p.tri((x, -0.8, 2.8), (x, 2.6, 2.8), (x, 0.9, 3.9), "daub", 0.85, both=True)
    _posts(p, lod, [(-2.25, -1.95), (-0.75, -1.95), (0.75, -1.95), (2.25, -1.95)], 2.35, 0.13, "daub", 0.95)
    p.box((0, -1.4, 2.45), (5.2, 1.35, 0.16), "timber", 0.85)
    p.box((0, -0.82, 1.0), (1.0, 0.08, 1.9), "char", 0.6)
    p.box((0, -2.02, 2.72), (1.5, 0.1, 0.45), "paint", 1.0)
    if lod == 0:
        for k in range(3):
            p.box((0, -2.09, 2.6 + 0.11 * k), (1.1, 0.03, 0.04), "cloth", 1.0)
        for s in (-1.7, 1.7):
            for z in (0.45, 0.95, 1.45):
                p.box((s, -1.0, z), (1.2, 0.36, 0.07), "timber", 0.9)
                for k in range(5):
                    p.box((s - 0.44 + 0.22 * k, -1.02, z + 0.17), (0.14, 0.24, 0.27), "daub" if k % 2 else "thatch", 1.0)
        p.box((-1.9, -2.6, 0.35), (0.9, 0.7, 0.1), "timber", 0.9)
        p.box((-1.9, -2.6, 0.44), (0.5, 0.36, 0.06), "daub", 1.0)


def scales(p, lod):
    # The common stone and jar: a great beam balance on a post, the stamped weights, the measure.
    p.box((0, 0, 0.05), (3.6, 2.2, 0.16), "stone", 0.85)
    p.tube((0, 0, 0.1), (0, 0, 3.0), 0.16, 0.11, _n(lod, 8), "timber", 0.85)
    p.tube((-1.45, 0, 2.95), (1.45, 0, 2.75), 0.07, 0.07, 6, "bark", 0.9)
    with p.made_of("bronze"):
        for x, z in ((-1.4, 1.55), (1.4, 1.1)):
            top = 2.93 if x < 0 else 2.76
            for y in (-0.3, 0.3):
                p.tube((x, 0, top), (x, y, z + 0.1), 0.015, 0.015, 3, "rope", 0.8, cap=False)
            p.tube((x, 0, z), (x, 0, z + 0.12), 0.42, 0.5, _n(lod, 10, 6), "grain", 0.95)
    p.blob((1.4, 0, 1.38), 0.26, 1, "stone", squash=0.8)
    p.blob((-1.4, 0, 1.78), 0.27, 1, "grain", squash=0.7)
    for k, r in enumerate((0.34, 0.26, 0.19, 0.13)):
        p.tube((-0.9 + 0.55 * k, -0.75, 0.12), (-0.9 + 0.55 * k, -0.75, 0.12 + r * 1.4), r, r * 0.75, _n(lod, 8), "rock", 0.95)
    _pot(p, lod, 1.1, 0.7, 0.1, 0.42, "paint")


def shell_stall(p, lod):
    # A money-changer's mat under a striped cloth: baskets of shells and strings of beads.
    p.box((0, 0, 0.03), (3.0, 2.2, 0.08), "rope", 0.8)
    _posts(p, lod, [(-1.45, 1.05), (1.45, 1.05), (-1.45, -0.95), (1.45, -0.95)], 2.0, 0.07)
    n = 5 if lod == 0 else 1
    for k in range(n):
        a, b = -1.65 + 3.3 * k / n, -1.65 + 3.3 * (k + 1) / n
        p.quad((a, -1.2, 1.95), (b, -1.2, 1.95), (b, 1.3, 2.5), (a, 1.3, 2.5), "grain" if k % 2 == 0 else "cloth", 0.95, both=True)
    for k, x in enumerate((-0.95, 0.0, 0.95)):
        p.tube((x, -0.35, 0.06), (x, -0.35, 0.34), 0.28, 0.38, _n(lod, 9), "rope", 0.85)
        p.blob((x, -0.35, 0.36), 0.31, 1, ("cloth", "paint", "cloth")[k], squash=0.45, rough=0.35, smooth=False)
    p.tube((-1.4, 0.75, 1.55), (1.4, 0.75, 1.55), 0.035, 0.035, 4, "timber", 0.8)
    if lod == 0:
        for s in range(9):
            x = -1.2 + 0.3 * s
            for j in range(4 + s % 3):
                p.blob((x, 0.75, 1.45 - 0.13 * j), 0.065, 1, "cloth" if (j + s) % 3 else "paint", rough=0.0)


def mint(p, lod):
    # Where coin is struck: a small stone strong-room, an anvil block and dies under a lean-to.
    with p.made_of("ashlar"):
        p.prism([(x - 0.9, y + 0.5) for x, y in _rect(3.0, 2.8)], -0.2, 2.6, "stone", 0.9)
    with p.made_of("slate"):
        _slopes(p, lod, 3.6, 3.5, 2.45, 3.6, slot="rock", cx=-0.9, cy=0.5)
    for x in (-2.4, 0.6):
        p.tri((x, -0.9, 2.6), (x, 1.9, 2.6), (x, 0.5, 3.45), "stone", 0.75, both=True)
    p.box((-0.9, -0.93, 0.9), (0.85, 0.1, 1.7), "char", 0.6)
    _posts(p, lod, [(2.7, -1.1), (2.7, 1.3)], 1.9)
    p.quad((0.5, -1.35, 2.5), (2.95, -1.35, 1.95), (2.95, 1.55, 1.95), (0.5, 1.55, 2.5), "thatch", 0.95, both=True)
    p.tube((1.6, -0.3, 0.0), (1.6, -0.3, 0.75), 0.36, 0.3, _n(lod, 9), "bark", 0.8)
    with p.made_of("iron"):
        p.box((1.6, -0.3, 0.88), (0.5, 0.3, 0.26), "char", 0.9)
    with p.made_of("gold"):
        for k in range(5 if lod == 0 else 2):
            x, y = 0.75 + 0.28 * (k % 3), 0.75 + 0.3 * (k // 3)
            p.tube((x, y, 0.62), (x, y, 0.62 + 0.09 * (1 + k % 3)), 0.12, 0.12, _n(lod, 9, 6), "grain", 1.0)
    p.box((1.05, 0.9, 0.55), (1.0, 0.75, 0.12), "timber", 0.85)
    if lod == 0:
        with p.made_of("bronze"):
            p.tube((-0.9, -1.0, 2.15), (-0.9, -1.06, 2.15), 0.32, 0.32, 12, "grain", 1.0)


def lending_house(p, lod):
    # Grain lent against the harvest: a booth with the measure and the sacks going out, the debts chalked up.
    with p.made_of("boards"):
        p.prism([(x, y + 0.6) for x, y in _rect(3.8, 2.2)], -0.2, 2.4, "timber", 0.9)
    _slopes(p, lod, 4.5, 3.6, 2.25, 3.55, cy=0.2)
    for x in (-1.9, 1.9):
        p.tri((x, -0.5, 2.4), (x, 1.7, 2.4), (x, 0.6, 3.3), "timber", 0.75, both=True)
    p.box((0, -0.55, 1.45), (2.4, 0.08, 1.2), "char", 0.65)
    p.box((0, -0.85, 0.82), (2.9, 0.7, 0.12), "timber", 1.0)
    p.box((0, -0.62, 0.4), (2.7, 0.14, 0.8), "timber", 0.75)
    for k, (x, y) in enumerate(((-2.5, -0.9), (-2.45, -0.2), (-2.75, -0.55), (2.45, -1.0), (2.6, -0.3))):
        if lod == 0 or k < 3:
            p.blob((x, y, 0.42), 0.4, 1, "rope", squash=1.15, rough=0.07)
    p.tube((0.7, -0.85, 0.88), (0.7, -0.85, 1.2), 0.2, 0.25, _n(lod, 9), "timber", 0.9)
    if lod == 0:
        p.blob((0.7, -0.85, 1.2), 0.2, 1, "grain", squash=0.5)
        p.box((-1.6, -0.58, 1.6), (0.55, 0.08, 1.1), "rock", 0.55)
        for k in range(12):
            p.box((-1.77 + 0.11 * (k % 4), -0.63, 1.9 - 0.28 * (k // 4)), (0.035, 0.02, 0.2), "cloth", 1.0)


# --- Keeping, teaching and ruling -----------------------------------------------------

def keepers_circle(p, lod):
    # A carved story stone under a shade, and the ring of seats where the keepers are fed to teach.
    p.tube((0, 0, -0.8), (0, 0, 0.1), 3.3, 3.3, _n(lod, 16, 8), "soil", 0.8)
    p.stone((0, 0.5, 0.9), (0.7, 0.42, 1.05), 26 if lod == 0 else 12, "stone", flat_top=0.15, sink=0.2)
    if lod == 0:
        for k, z in enumerate((0.55, 0.95, 1.35)):
            p.box((0, 0.06, z), (0.75 - 0.12 * k, 0.06, 0.09), "paint", 0.95)
            p.blob((0.0, 0.05, z + 0.19), 0.08, 1, "paint", rough=0.0)
    for k in range(8):
        a = math.pi * (0.72 + 1.56 * k / 7.0)
        x, y = 2.55 * math.cos(a), 2.55 * math.sin(a)
        p.tube((x, y, -0.8), (x, y, 0.42), 0.34, 0.3, _n(lod, 7, 5), "bark", 0.9)
    _posts(p, lod, [(-1.6, 1.7), (1.6, 1.7)], 3.0, 0.1)
    _posts(p, lod, [(-1.6, -0.3), (1.6, -0.3)], 2.5, 0.1)
    p.quad((-1.9, -0.55, 2.45), (1.9, -0.55, 2.45), (1.9, 1.95, 3.05), (-1.9, 1.95, 3.05), "paint", 0.95, both=True)


def school(p, lod):
    # An open hall of learning: a wall with a great writing board, benches in rows, a teacher's seat.
    with p.made_of("plaster"):
        p.box((0, 2.0, 1.35), (6.4, 0.35, 2.9), "daub", 0.98)
    p.box((0, 1.78, 1.6), (3.2, 0.1, 1.5), "char", 0.75)
    if lod == 0:
        for r in range(4):
            for k in range(9 - r):
                p.box((-1.3 + 0.3 * k, 1.71, 2.1 - 0.3 * r), (0.16, 0.02, 0.05), "cloth", 1.0)
    _posts(p, lod, [(-3.0, -1.9), (0.0, -1.9), (3.0, -1.9)], 2.5, 0.12)
    with p.made_of("tile"):
        p.quad((-3.5, -2.2, 2.45), (3.5, -2.2, 2.45), (3.5, 2.25, 3.2), (-3.5, 2.25, 3.2), "thatch", 1.0, both=True)
    for y in (-1.25, -0.35, 0.55):
        for x in (-1.6, 1.6):
            p.box((x, y, 0.34), (2.4, 0.3, 0.09), "timber", 0.95)
            if lod == 0:
                for s in (-1.0, 1.0):
                    p.box((x + s, y, 0.12), (0.1, 0.26, 0.4), "bark", 0.7)
                p.box((x - 0.4, y + 0.02, 0.43), (0.3, 0.22, 0.05), "daub", 1.0)
    p.box((2.4, 1.35, 0.4), (0.8, 0.7, 0.8), "stone", 0.9)


def law_stone(p, lod):
    # What is owed, set down where all may see it: an inscribed stela on a stepped base, painted bands.
    with p.made_of("ashlar"):
        for k, (s, z) in enumerate(((3.0, 0.0), (2.2, 0.3), (1.5, 0.6))):
            p.box((0, 0, z + 0.1), (s, s, 0.32), "stone", 0.85 + 0.07 * k)
    with p.made_of("basalt"):
        p.box((0, 0, 2.05), (1.15, 0.42, 2.4), "rock", 0.95)
        p.tube((0, -0.21, 3.25), (0, 0.21, 3.25), 0.575, 0.575, _n(lod, 14, 8), "rock", 0.95)
    with p.made_of("gold"):
        p.tube((0, -0.24, 3.3), (0, -0.21, 3.3), 0.24, 0.24, _n(lod, 12, 7), "grain", 1.0)
    if lod == 0:
        for r in range(10):
            z = 2.8 - 0.2 * r
            for k in range(6):
                w = 0.07 + 0.05 * ((r * 7 + k * 3) % 3) / 2
                p.box((-0.39 + 0.156 * k, -0.22, z), (w, 0.02, 0.07), "cloth", 0.8)
    for x in (-1.75, 1.75):
        _posts(p, lod, [(x, 0)], 2.6, 0.09)
        p.quad((x, 0, 2.55), (x + (0.6 if x < 0 else -0.6), 0, 2.4), (x + (0.6 if x < 0 else -0.6), 0, 1.6), (x, 0, 1.45), "paint", 1.0, both=True)


def star_stones(p, lod):
    # A paved floor with its sighting stones set toward the stars that rise over each shore.
    with p.made_of("slate"):
        p.tube((0, 0, -0.8), (0, 0, 0.16), 3.0, 2.9, _n(lod, 16, 8), "rock", 0.8)
    for k in range(16 if lod == 0 else 8):
        a = k / (16 if lod == 0 else 8) * math.tau
        p.box((1.55 * math.cos(a), 1.55 * math.sin(a), 0.18), (2.1 if k % 2 == 0 else 1.1, 0.07, 0.04), "cloth", 0.9, rot_z=a)
    for a in (0.55, 1.45, 2.3, 3.7, 5.2):
        x, y = 2.65 * math.cos(a), 2.65 * math.sin(a)
        p.stone((x, y, 0.55), (0.22, 0.16, 0.65), 14 if lod == 0 else 8, "stone", rot=a, sink=0.8)
        if lod == 0:
            p.blob((x, y, 1.3), 0.11, 1, "grain", rough=0.0)
    p.tube((0, 0, 0.1), (0, 0, 1.1), 0.22, 0.16, _n(lod, 8), "stone", 0.95)
    with p.made_of("bronze"):
        p.tube((0, 0, 1.1), (0, 0, 1.22), 0.42, 0.42, _n(lod, 12, 7), "grain", 1.0)


VARIANTS = [water_mill, windmill, lifting_wheel, sweep, pump, well, drain, spring_house, kiln, kiln_lit, furnace,
            furnace_lit, sick_mark, barrier, sick_house, tally_post, calendar_stones, knot_frame, scribe_house, scales,
            shell_stall, mint, lending_house, keepers_circle, school, law_stone, star_stones]
