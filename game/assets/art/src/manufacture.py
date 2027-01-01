# Industry and networks (the technology web's eighth phase): workshops, a water forge, a blast furnace,
# an engine house, and what runs on a line or a sea: station, track, locomotive, wagon, steamer. Same
# conventions as civic_works.py: metres, z up, standing on z = 0, the front toward -y, SPIN and SMOKE read
# from the corner colour. Placed by TownDresser.lay_works and IndustryView.
import math

from civic_works import _cone, _n, _posts, _slopes, _wheel
from societas_art import _rect


def _smoke(p, x, y, z, r=0.6):
    for k in range(6):
        p.blob((x, y, z), r, 1, "rock", squash=0.85, rough=0.25, shade=0.9, sway=0.02 + k / 6.0, smooth=False)


def _chimney(p, lod, x, y, z0, z1, r, smoking, slot="daub"):
    with p.made_of("brick"):
        p.tube((x, y, z0), (x, y, z1), r, r * 0.68, _n(lod, 10, 6), slot, 0.85)
    p.tube((x, y, z1 - 0.25), (x, y, z1 + 0.05), r * 0.82, r * 0.82, _n(lod, 10, 6), "char", 0.7)
    if smoking:
        _smoke(p, x, y, z1 + 0.5, r * 0.95)


def _hall(p, lod, w, d, h, roof, slot="daub", made="brick", cx=0.0, cy=0.0, lit=False):
    # A long hall with a row of tall windows either side of its door.
    with p.made_of(made):
        p.prism([(x + cx, y + cy) for x, y in _rect(w, d)], -0.4, h, slot, 0.95)
    _slopes(p, lod, w + 0.5, d + 0.9, h - 0.15, h + roof, slot="rock", cx=cx, cy=cy)
    for s in (-1, 1):
        x = cx + s * w / 2
        p.tri((x, cy - d / 2, h), (x, cy + d / 2, h), (x, cy, h + roof - 0.25), slot, 0.8, both=True)
    if lod == 0:
        n = int(w // 2.2)
        for k in range(n):
            x = cx - w / 2 + (k + 0.5) * w / n
            p.box((x, cy - d / 2 - 0.03, h * 0.52), (0.85, 0.1, h * 0.48), "paint" if lit else "char", 0.9 if lit else 0.7)
            p.box((x, cy - d / 2 - 0.05, h * 0.78), (1.05, 0.14, 0.14), "stone", 0.9)


def _workshop(p, lod, busy):
    # Two ranges about a yard: benches under an open lean-to, bales and crates waiting to go.
    _hall(p, lod, 13.0, 5.4, 3.6, 2.0, cy=2.4, lit=busy)
    _hall(p, lod, 4.4, 5.0, 2.8, 1.5, cx=-4.3, cy=-2.6, lit=busy)
    _chimney(p, lod, 5.4, 3.6, 0.0, 8.2, 0.55, busy)
    _posts(p, lod, [(x, -2.9) for x in (-1.4, 1.6, 4.6)], 2.5, 0.12)
    p.quad((-2.0, -3.3, 2.35), (5.6, -3.3, 2.35), (5.6, -0.2, 3.2), (-2.0, -0.2, 3.2), "timber", 0.8, both=True)
    if lod == 0:
        for x in (-0.6, 1.8, 4.2):
            p.box((x, -1.6, 0.85), (1.5, 0.7, 0.14), "timber", 1.0)
            for dx in (-0.6, 0.6):
                p.box((x + dx, -1.6, 0.38), (0.12, 0.55, 0.8), "bark", 0.7)
        if busy:
            # What has been made, stacked for the road.
            for k in range(7):
                x, y, z = 0.2 + 0.85 * (k % 4), -4.6, 0.32 + 0.62 * (k // 4)
                p.box((x + 0.3 * (k // 4), y, z), (0.75, 0.75, 0.6), "timber", 0.9)
            for k in range(4):
                p.blob((4.4 + 0.5 * (k % 2), -4.4 - 0.45 * (k // 2), 0.35), 0.38, 1, "cloth", squash=1.1, rough=0.05)


def workshop(p, lod):
    _workshop(p, lod, False)


def workshop_busy(p, lod):
    _workshop(p, lod, True)


def water_forge(p, lod):
    # A stone smithy with its wheel in the stream, and the great hammer showing at the open end.
    _hall(p, lod, 6.4, 4.8, 3.2, 2.0, slot="stone", made="ashlar", cy=1.0, lit=True)
    _wheel(p, lod, (0.0, -2.1, 2.2), 2.4, 0.9, 14, 7)
    p.box((0, -1.4, 2.2), (0.34, 1.0, 0.34), "bark", 0.7)
    _chimney(p, lod, 2.4, 2.2, 3.0, 7.0, 0.5, True)
    with p.made_of("iron"):
        p.box((-3.9, 0.6, 0.55), (0.7, 0.8, 0.8), "timber", 0.6)
        p.box((-3.9, 0.6, 1.5), (0.55, 0.55, 0.6), "timber", 0.7)
    p.box((-3.4, 0.6, 1.8), (1.6, 0.26, 0.26), "bark", 0.75)


def _blast(p, lod, lit):
    # A square stone stack three men high, its charging ramp behind, the casting floor and pigs in front.
    with p.made_of("ashlar"):
        p.tube((0, 0, -0.3), (0, 0, 8.6), 2.9, 1.7, 4, "stone", 0.85)
        p.box((0, 0, 8.8), (2.7, 2.7, 0.5), "stone", 0.95)
    p.box((0, -2.05, 1.0), (1.3, 0.5, 2.0), "paint" if lit else "char", 1.0)
    p.tube((0, 0, 9.0), (0, 0, 9.5), 0.95, 1.05, _n(lod, 10, 7), "char", 0.6)
    # The ramp ore and fuel are barrowed up.
    p.quad((-1.1, 1.3, 8.6), (1.1, 1.3, 8.6), (1.1, 8.4, 0.05), (-1.1, 8.4, 0.05), "timber", 0.85, both=True)
    _posts(p, lod, [(x, y) for x in (-1.0, 1.0) for y in (3.2, 5.4)], 4.2, 0.13)
    for x in (-1.0, 1.0):
        p.box((x, 3.2, 4.4), (0.16, 0.16, 3.6), "bark", 0.7)
    _hall(p, lod, 4.6, 3.6, 2.4, 1.3, slot="timber", made="boards", cx=-4.7, cy=0.4)
    if lod == 0:
        for k in range(10):
            with p.made_of("iron"):
                p.box((1.2 + 0.32 * (k % 5), -3.6 - 0.55 * (k // 5), 0.1), (0.2, 0.5, 0.18), "paint" if lit and k < 3 else "timber", 0.8)
        p.stone((4.0, 2.4, 0.3), (1.3, 1.1, 0.8), 22, "char")
        p.stone((4.2, -0.4, 0.3), (1.1, 1.0, 0.7), 22, "rock")
    if lit:
        _smoke(p, 0.0, 0.0, 10.0, 0.95)


def blast_furnace(p, lod):
    _blast(p, lod, False)


def blast_furnace_lit(p, lod):
    _blast(p, lod, True)


def _engine_house(p, lod, running):
    # A tall brick house, the beam showing out of one gable over the pump rod, a great flywheel before it.
    _hall(p, lod, 5.2, 5.2, 6.4, 1.8, cy=1.2, lit=running)
    _chimney(p, lod, 4.4, 2.8, -0.3, 13.0, 0.85, running)
    _hall(p, lod, 3.4, 3.4, 2.6, 1.1, cx=-4.4, cy=2.0, lit=running)
    p.box((0, -2.3, 6.1), (0.45, 3.4, 0.55), "bark", 0.75, tilt=(0.12 if running else 0.0, 'X'))
    p.tube((0, -3.9, 5.9), (0, -3.9, 0.4), 0.09, 0.09, 6, "timber", 0.7)
    with p.made_of("iron"):
        _wheel(p, lod, (0.0, -1.9, 2.3), 2.15, 0.28, 16, 8, rim="char")
    for x in (-0.9, 0.9):
        p.box((x, -1.9, 0.5), (0.4, 0.9, 1.3), "stone", 0.8)
    if lod == 0:
        p.stone((3.4, -1.8, 0.35), (1.2, 1.0, 0.8), 22, "char")
        with p.made_of("iron"):
            p.tube((-2.0, -1.1, 0.7), (-3.4, -1.1, 0.7), 0.5, 0.5, 10, "timber", 0.6)


def engine_house(p, lod):
    _engine_house(p, lod, False)


def engine_house_run(p, lod):
    _engine_house(p, lod, True)


def station(p, lod):
    # A platform along x beside the line (the line runs on the -y side), a shed and its goods.
    with p.made_of("boards"):
        p.box((0, 0, 0.35), (12.0, 3.0, 0.7), "timber", 0.85)
    _hall(p, lod, 5.0, 2.8, 3.1, 1.3, slot="timber", made="boards", cx=-2.6, cy=2.4)
    _posts(p, lod, [(x, -0.9) for x in (0.4, 2.8, 5.2)], 3.1, 0.11)
    p.quad((0.0, -1.5, 3.0), (5.8, -1.5, 3.0), (5.8, 1.2, 3.5), (0.0, 1.2, 3.5), "rock", 0.85, both=True)
    p.tube((-5.6, -1.0, 0.6), (-5.6, -1.0, 4.4), 0.1, 0.1, 5, "timber", 0.8)
    p.box((-5.6, -1.35, 4.2), (0.12, 0.8, 0.34), "paint", 1.0)
    if lod == 0:
        for k in range(6):
            p.box((1.0 + 0.8 * k, 0.6, 1.0), (0.7, 0.7, 0.6), "timber", 0.9)
        for k in range(3):
            p.blob((-5.0 + 0.45 * k, 0.4, 1.0), 0.34, 1, "cloth", squash=1.1, rough=0.05)


def track(p, lod):
    # Eight metres of line along x: two iron rails on sleepers in a bed of broken stone.
    p.box((0, 0, 0.06), (8.0, 2.5, 0.12), "rock", 0.7)
    n = 12 if lod == 0 else 4
    for k in range(n):
        p.box((-4.0 + (k + 0.5) * 8.0 / n, 0, 0.17), (0.28, 2.1, 0.12), "bark", 0.65)
    with p.made_of("iron"):
        for y in (-0.75, 0.75):
            p.box((0, y, 0.3), (8.0, 0.12, 0.16), "timber", 0.55)


def _axles(p, lod, xs, r=0.5):
    for x in xs:
        for y in (-0.8, 0.8):
            p.tube((x, y - 0.09, r), (x, y + 0.09, r), r, r, _n(lod, 12, 7), "char", 0.8)


def locomotive(p, lod):
    # Along x, running toward +x: boiler, tall stack, cab and coal; standing on the rails.
    with p.made_of("iron"):
        p.tube((-0.4, 0, 1.75), (2.7, 0, 1.75), 0.82, 0.82, _n(lod, 12, 8), "timber", 0.55)
        p.tube((2.7, 0, 1.75), (2.95, 0, 1.75), 0.72, 0.55, _n(lod, 12, 8), "char", 0.7)
        p.box((0.3, 0, 0.92), (5.4, 1.5, 0.26), "char", 0.8)
        p.tube((2.15, 0, 2.4), (2.15, 0, 3.55), 0.24, 0.36, _n(lod, 8, 6), "char", 0.75)
        p.blob((0.9, 0, 2.55), 0.4, 1, "bark", squash=0.9)
    p.box((-1.5, 0, 2.05), (1.9, 1.8, 1.9), "paint", 0.75)
    p.box((-1.6, 0, 3.12), (2.4, 2.05, 0.16), "char", 0.7)
    if lod == 0:
        p.box((-1.5, -0.93, 2.4), (0.9, 0.06, 0.7), "char", 0.5)
    p.box((-3.0, 0, 1.45), (1.0, 1.7, 0.9), "timber", 0.6)
    p.stone((-3.0, 0, 1.95), (0.75, 0.6, 0.35), 14, "char")
    p.tri((3.0, -0.8, 0.9), (3.75, 0, 0.3), (3.0, 0.8, 0.9), "char", 0.8, both=True)
    _axles(p, lod, (-2.6, -1.1, 0.5), 0.55)
    _axles(p, lod, (1.8,), 0.55)
    _smoke(p, 2.15, 0.0, 4.1, 0.5)


def wagon(p, lod):
    # A goods wagon along x, heaped.
    p.box((0, 0, 0.92), (3.8, 1.6, 0.2), "char", 0.8)
    with p.made_of("boards"):
        for y in (-0.82, 0.82):
            p.box((0, y, 1.45), (3.8, 0.12, 0.9), "timber", 0.85)
        for x in (-1.87, 1.87):
            p.box((x, 0, 1.45), (0.12, 1.6, 0.9), "timber", 0.75)
    for x in (-1.0, 0.1, 1.1):
        p.stone((x, 0, 1.75), (0.75, 0.68, 0.42), 14, "rock" if x != 0.1 else "char")
    _axles(p, lod, (-1.2, 1.2), 0.45)


def steamer(p, lod):
    # A hull along x, bow toward +x, 16 m: a paddle wheel each side, a smoking funnel, a short mast.
    sides = [(-8.0, 0.0), (-7.0, 2.0), (4.0, 2.2), (8.6, 0.0), (4.0, -2.2), (-7.0, -2.0)]
    with p.made_of("boards"):
        p.prism(sides, -0.3, 1.6, "bark", 0.8)
        p.prism([(x * 0.96, y * 0.9) for x, y in sides], 1.6, 1.85, "timber", 1.0)
    p.box((-3.8, 0, 2.6), (3.6, 2.6, 1.5), "cloth", 0.85)
    p.box((-3.8, 0, 3.45), (4.0, 2.9, 0.16), "timber", 0.8)
    with p.made_of("iron"):
        p.tube((0.2, 0, 1.8), (0.2, 0, 6.0), 0.62, 0.55, _n(lod, 12, 7), "char", 0.85)
    p.tube((0.2, 0, 4.9), (0.2, 0, 5.3), 0.62, 0.62, _n(lod, 12, 7), "paint", 1.0)
    for y in (-2.45, 2.45):
        p.tube((0.0, y - 0.25, 1.4), (0.0, y + 0.25, 1.4), 1.75, 1.75, _n(lod, 14, 8), "timber", 0.55)
        p.box((0.0, y, 2.9), (3.9, 0.75, 0.28), "timber", 0.85)
    p.tube((4.8, 0, 1.8), (4.8, 0, 6.6), 0.14, 0.09, 6, "timber", 0.8)
    if lod == 0:
        for k in range(5):
            p.box((2.0 + 0.9 * (k % 3), -0.7 + 1.4 * (k // 3), 2.15), (0.75, 0.75, 0.6), "timber", 0.9)
    _smoke(p, 0.2, 0.0, 6.6, 0.75)


VARIANTS = (workshop, workshop_busy, water_forge, blast_furnace, blast_furnace_lit, engine_house, engine_house_run,
            station, track, locomotive, wagon, steamer)
