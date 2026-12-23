# The settlement kit: what a village, a farm, a market and a waterfront are made of beyond the single
# houses of societas_art.py. Same conventions: metres, z up, standing on z = 0, the door (or the side
# toward the street or the water) facing -y, a palette slot on every face. Placed by TownDresser
# (game/scripts/town_dresser.gd).
#
# - homestead: five house plans, each under the four roof forms a people may build (PeopleLook.Roof);
#   the round form is made of round rooms.
# - farmyard: barns, sheds and what stands in a yard.
# - closes: what bounds a plot and grows in it. Runs are RUN metres along x, to be laid end to end.
# - waterfront: what reaches the water. A jetty runs out along -y from its root at the origin.
# - stalls: a market's pitches.
import math

import bmesh

from societas_art import _rect, _ring, _stack, _wall_shade, door

RUN = 6.0
SOLE = -0.12   # a building's lowest: it stands on the plinth the game levels under it


# --- Rooms and roofs -------------------------------------------------------------------

def _roof(p, lod, x, y, w, d, h, form, wall, across=False, over=0.45, rise=None):
    # A roof over a w x d room at (x, y) whose walls end at h; the ridge runs along x, or along y with `across`.
    if form == "flat":
        top = h + 0.22
        p.box((x, y, h + 0.08), (w + 0.4, d + 0.4, 0.28), "thatch", 0.95)
        pts = [(x + a, y + b) for a, b in _rect(w, d, 0.12)]
        p.prism(pts, top, top + 0.42, wall, 0.86, top=False)
        p.prism(pts[::-1], top, top + 0.42, wall, 0.5, top=False)
        if lod == 0:
            for sx in (-1, 1):
                p.tube((x + sx * w * 0.28, y - d / 2, h - 0.12), (x + sx * w * 0.28, y - d / 2 - 0.55, h - 0.16), 0.07, 0.07, 4, "timber", 0.7)
        return top + 0.42
    span = (w if across else d) / 2
    length = (d if across else w) / 2
    rise = rise if rise is not None else span * (1.75 if form == "steep" else 0.92)
    z0, z1 = h - 0.24, h + rise

    def at(a, b, z):   # a along the ridge, b across it
        return (x + b, y + a, z) if across else (x + a, y + b, z)
    s, l = span + over, length + over * 0.8
    flip = -1 if across else 1
    for side in (-1, 1):
        q = [at(-l, side * s, z0), at(l, side * s, z0), at(l, 0, z1), at(-l, 0, z1)]
        if side * flip > 0:
            q.reverse()
        p.quad(*q, "thatch", 1.0 if side < 0 else 0.93)
        if lod == 0:
            p.quad(*q[::-1], "thatch", 0.4)
            # Courses across the slope.
            for f in (0.3, 0.62):
                b, z = side * s * (1 - f), z0 + (z1 - z0) * f
                size = (0.16, 2 * l, 0.1) if across else (2 * l, 0.16, 0.1)
                cx, cy, cz = at(0, b, z)
                p.box((cx, cy, cz + 0.05), size, "thatch", 0.74)
    for end in (-1, 1):
        p.tri(at(end * length, -span, h), at(end * length, span, h), at(end * length, 0, z1 - 0.12), wall, 0.8, both=True)
    if lod == 0:
        a, b = at(-l, 0, z1 + 0.04), at(l, 0, z1 + 0.04)
        p.tube(a, b, 0.13, 0.13, 4, "timber" if form == "gable" else "paint", 0.8)
        if form == "steep":
            for end in (-1, 1):
                p.tube(at(end * l, 0, z1 - 0.1), at(end * (l + 0.4), 0, z1 + 0.85), 0.09, 0.03, 4, "paint", 0.9)
    return z1


def _room(p, lod, x, y, w, d, h, form, wall="daub", across=False, foot=0.3, rise=None):
    # Four walls on a footing, under a roof. Returns the top of the roof.
    if form == "round":
        r = math.sqrt(w * d / math.pi) * 0.98
        n = 12 if lod == 0 else 8
        ring = [(x + a, y + b) for a, b in _ring(r, n)]
        p.prism([(x + a, y + b) for a, b in _ring(r + 0.14, n)], SOLE, foot, "stone", 0.72)
        p.prism(ring, 0.0, h, wall, _wall_shade(h), top=False)
        eave = [(x + a, y + b) for a, b in _ring(r + 0.5, n)]
        z0, z1 = h - 0.22, h + r * 1.05
        for k in range(n):
            a, b = eave[k], eave[(k + 1) % n]
            p.tri((a[0], a[1], z0), (b[0], b[1], z0), (x, y, z1), "thatch", 1.0 if k % 2 else 0.93)
            if lod == 0:
                p.tri((b[0], b[1], z0), (a[0], a[1], z0), (x, y, z1), "thatch", 0.4)
        if lod == 0:
            p.tube((x, y, z1 - 0.1), (x, y, z1 + 0.6), 0.12, 0.03, 4, "paint", 0.9)
        return z1
    p.prism([(x + a, y + b) for a, b in _rect(w, d, 0.14)], SOLE, foot, "stone", 0.72)
    p.prism([(x + a, y + b) for a, b in _rect(w, d)], 0.0, h, wall, _wall_shade(h), top=False)
    top = _roof(p, lod, x, y, w, d, h, form, wall, across, rise=rise)
    if lod == 0:   # corner posts
        for a, b in _rect(w, d, 0.02):
            p.box((x + a, y + b, h / 2 + 0.05), (0.2, 0.2, h - 0.1), "bark" if form != "flat" else wall, 0.66)
    return top


def _front(form, y, w, d):
    # Where a room's front wall stands (its door is set on it).
    return y - (math.sqrt(w * d / math.pi) * 0.98 * math.cos(math.pi / 12) if form == "round" else d / 2) - 0.03


def _window(p, x, y, z, w=0.6, h=0.7, side=0, shutter=True):
    # On a front wall (side 0, looking -y) or an end wall (side 1: +x, -1: -x).
    if side == 0:
        p.box((x, y, z), (w, 0.07, h), "char", 0.72)
        if shutter:
            p.box((x - w * 0.82, y, z), (w * 0.5, 0.08, h), "paint", 0.86)
    else:
        p.box((x + side * 0.03, y, z), (0.07, w, h), "char", 0.72)


# --- Houses ----------------------------------------------------------------------------

def house_ell(p, lod, form):
    # A house and its wing round two sides of a small court: 9 x 8.6 m.
    _room(p, lod, 0.9, 1.7, 6.8, 4.6, 2.9, form)
    _room(p, lod, -2.6, -1.6, 3.5, 4.4, 2.5, form, across=True)
    y = _front(form, 1.7, 6.8, 4.6)
    door(p, 1.6, y, 0.0, 1.0, 2.0, 0.0)
    if form != "round":
        _stack(p, 3.2, 2.3, 2.6, 5.4 if form == "gable" else 7.0 if form == "steep" else 4.4, lod)
    if lod == 0:
        _window(p, 3.3, y, 1.6)
        _window(p, -2.6, _front(form, -1.6, 3.5, 4.4), 1.45, shutter=False)
        for k in range(4):   # the wood stacked in the angle
            p.box((0.0 + 0.32 * k, y - 0.4, 0.28 + 0.24 * (k % 2)), (0.28, 0.7, 0.3), "timber", 0.72)
        p.box((3.6, y - 0.5, 0.35), (1.3, 0.36, 0.1), "timber", 0.8)
        for s in (-0.5, 0.5):
            p.box((3.6 + s, y - 0.5, 0.15), (0.1, 0.3, 0.34), "timber", 0.7)


def house_outshot(p, lod, form):
    # One range with a lean-to down its back and a porch at the door: 7 x 8 m.
    w, d, h = 6.8, 4.6, 3.0
    top = _room(p, lod, 0.0, 0.0, w, d, h, form)
    if form == "round":
        _room(p, lod, 2.0, 2.9, 2.6, 2.6, 2.1, form)
    else:
        b = d / 2 + 2.3
        p.prism([(-w / 2 + 0.3, d / 2), (w / 2 - 0.3, d / 2), (w / 2 - 0.3, b), (-w / 2 + 0.3, b)], SOLE, 1.75, "timber", _wall_shade(1.75), top=False)
        p.quad((w / 2, b + 0.35, 1.7), (-w / 2, b + 0.35, 1.7), (-w / 2, d / 2 - 0.05, 2.85), (w / 2, d / 2 - 0.05, 2.85), "thatch", 0.9)
        for sx in (-1, 1):
            x = sx * (w / 2 - 0.3)
            p.tri((x, d / 2, 1.75), (x, b, 1.75), (x, d / 2, 2.75), "timber", 0.7, both=True)
        _stack(p, -w / 2 + 0.8, 0.4, h - 0.2, top + 0.5 if form != "steep" else top - 0.8, lod)
    y = _front(form, 0.0, w, d)
    door(p, 0.6, y, 0.0, 1.05, 2.05, 0.0)
    p.quad((-0.5, y - 1.3, 2.15), (1.7, y - 1.3, 2.15), (1.7, y + 0.05, 2.65), (-0.5, y + 0.05, 2.65), "thatch", 0.86, both=True)
    if lod == 0:
        for x in (-0.4, 1.6):
            p.box((x, y - 1.2, 1.05), (0.14, 0.14, 2.2), "bark", 0.7)
        _window(p, -1.9, y, 1.6)
        _window(p, 2.6, y, 1.6)
        p.box((0.6, y - 0.75, 0.08), (2.2, 1.4, 0.24), "stone", 0.78)


def house_front_gable(p, lod, form):
    # A town house end on to its street: 5.4 m wide, 9 deep, two floors, the upper one oversailing.
    w, d, h1, h2 = 5.2, 8.4, 2.7, 2.4
    H = h1 + h2
    if form == "round":
        _room(p, lod, 0.0, -1.6, 5.4, 4.6, H - 0.4, form)
        _room(p, lod, 0.0, 2.6, 4.2, 3.6, 2.5, form)
        y = _front(form, -1.6, 5.4, 4.6)
    else:
        p.prism(_rect(w, d, 0.14), SOLE, 0.3, "stone", 0.72)
        p.prism(_rect(w, d), 0.0, h1, "stone", _wall_shade(h1), top=False)
        W, D = w + 0.5, d + 0.5
        p.prism(_rect(W, D), h1 - 0.2, h1, "timber", 0.6, top=False, bottom=True)
        p.prism(_rect(W, D), h1, H, "daub", lambda co: 0.62 + 0.38 * max(0.0, min(1.0, (co.z - h1) / h2)), top=False)
        top = _roof(p, lod, 0.0, 0.0, W, D, H, form, "daub", across=True, over=0.4)
        _stack(p, 0.9, 1.8, H, top + 0.4 if form != "steep" else top - 0.9, lod)
        y = -d / 2 - 0.03
        up = -D / 2 - 0.03
        for x in ((-1.4, 0.0, 1.4) if lod == 0 else (0.0,)):
            _window(p, x, up, h1 + 1.2, 0.62, 0.85, shutter=False)
        if lod == 0:
            for x in (-W / 2, -0.7, 0.7, W / 2):
                p.box((x, up, h1 + h2 / 2), (0.18, 0.1, h2), "bark", 0.64)
            p.box((0, up, h1 + 0.5), (W, 0.1, 0.16), "bark", 0.64)
            if form != "flat":
                _window(p, 0.0, up - 0.02, H + 0.75, 0.5, 0.6, shutter=False)
    door(p, -1.2, y, 0.0, 1.1, 2.1, 0.0)
    if lod == 0 and form != "round":
        p.box((1.1, y - 0.25, 0.95), (1.9, 0.5, 0.12), "timber", 0.84)   # a shop board let down under its window
        p.box((1.1, y, 1.65), (1.8, 0.07, 1.1), "char", 0.7)
        p.quad((0.0, y - 0.9, 2.2), (2.2, y - 0.9, 2.2), (2.2, y, 2.55), (0.0, y, 2.55), "cloth", 0.9, both=True)


def house_byre(p, lod, form):
    # A farmhouse and its byre under one roof: 11 x 5 m, a door for the people and a wide one for the beasts.
    w, d, h = 10.8, 4.7, 2.6
    if form == "round":
        _room(p, lod, -2.7, 0.0, 5.0, 4.8, 2.5, form)
        _room(p, lod, 2.9, 0.4, 4.2, 4.2, 2.1, form, wall="timber")
        p.box((0.2, 0.3, 0.9), (1.8, 0.4, 1.9), "daub", 0.75)
        y0, y1 = _front(form, 0.0, 5.0, 4.8), _front(form, 0.4, 4.2, 4.2)
        door(p, -2.7, y0, 0.0, 1.0, 1.9, 0.0)
        door(p, 2.9, y1, 0.0, 1.3, 1.7, 0.0)
        return
    p.prism(_rect(w, d, 0.14), SOLE, 0.28, "stone", 0.72)
    p.prism([(-w / 2, -d / 2), (0.6, -d / 2), (0.6, d / 2), (-w / 2, d / 2)], 0.0, h, "daub", _wall_shade(h), top=False)
    p.prism([(0.6, -d / 2 + 0.06), (w / 2, -d / 2 + 0.06), (w / 2, d / 2 - 0.06), (0.6, d / 2 - 0.06)], 0.0, h, "timber", _wall_shade(h), top=False)
    top = _roof(p, lod, 0.0, 0.0, w, d, h, form, "timber")
    _stack(p, -1.4, 0.0, h, top + 0.55, lod)
    y = -d / 2 - 0.03
    door(p, -2.4, y, 0.0, 1.0, 1.95, 0.0)
    door(p, 3.1, y + 0.05, 0.0, 1.9, 2.1, 0.0)
    if lod == 0:
        _window(p, -4.2, y, 1.5)
        for x in (0.6, 1.9, 4.3, w / 2):
            p.box((x, y + 0.02, h / 2), (0.2, 0.16, h), "bark", 0.64)
        p.box((3.1, y - 1.0, 0.03), (3.4, 2.0, 0.14), "soil", 0.8)
        p.blob((4.9, y - 1.6, 0.25), 0.8, 1, "soil", squash=0.55)


def house_twin(p, lod, form):
    # Two houses built against one another at different times, one higher than the other: 10.6 x 5.4 m.
    _room(p, lod, -2.75, 0.0, 5.1, 5.0, 4.6, form, across=form == "gable")
    _room(p, lod, 2.7, 0.3, 5.2, 4.5, 2.8, form, wall="timber" if form != "flat" else "daub")
    y0, y1 = _front(form, 0.0, 5.1, 5.0), _front(form, 0.3, 5.2, 4.5)
    door(p, -3.4, y0, 0.0, 1.05, 2.1, 0.0)
    door(p, 2.0, y1, 0.0, 1.0, 1.95, 0.0)
    if form != "round":
        _stack(p, 0.1, 0.6, 2.6, 6.0 if form == "flat" else 6.9, lod)
    if lod == 0:
        _window(p, -1.9, y0, 1.5)
        for x in (-3.6, -1.9):
            _window(p, x, y0, 3.6, shutter=False)
        _window(p, 3.7, y1, 1.55)
        if form == "flat":   # a stair to the lower roof
            for k in range(7):
                p.box((5.55, 1.6 - 0.42 * k, 0.2 + 0.2 * k), (0.8, 0.44, 0.44 + 0.4 * k), "daub", 0.8)


# --- Farmyards -------------------------------------------------------------------------

def _poles(p, xs, ys, h, lod, slot="bark", r=0.13):
    for x in xs:
        for y in ys:
            p.tube((x, y, -0.4), (x, y, h), r, r * 0.85, 5 if lod == 0 else 3, slot, 0.75, cap=False)


def _slopes(p, w, d, z0, z1, lod, slot="thatch"):
    for side in (-1, 1):
        q = [(-w / 2, side * d / 2, z0), (w / 2, side * d / 2, z0), (w / 2, 0, z1), (-w / 2, 0, z1)]
        if side > 0:
            q.reverse()
        p.quad(*q, slot, 1.0 if side < 0 else 0.92)
        p.quad(*q[::-1], slot, 0.4)


def barn_great(p, lod):
    # A boarded barn with cart doors in the middle of its long side: 13 x 7 m.
    w, d, h = 12.4, 6.6, 3.2
    p.prism(_rect(w, d, 0.15), SOLE, 0.45, "stone", 0.72)
    p.prism(_rect(w, d), 0.2, h, "timber", _wall_shade(h), top=False)
    _roof(p, lod, 0, 0, w, d, h, "gable", "timber", over=0.6, rise=3.9)
    _roof(p, 1, 0, -d / 2 - 0.4, 3.6, 1.6, h + 0.2, "gable", "timber", across=True, over=0.25, rise=1.7)
    for sx in (-1, 1):
        p.box((sx * 1.7, -d / 2 - 0.9, h / 2), (0.24, 0.3, h + 0.4), "bark", 0.68)
    p.box((0, -d / 2 - 0.06, 1.5), (3.0, 0.1, 3.0), "char", 0.5)
    for sx in (-1, 1):   # the leaves of the door, standing open
        p.box((sx * 2.35, -d / 2 - 0.55, 1.45), (0.12, 1.4, 2.7), "timber", 0.82, rot_z=sx * 0.5)
    if lod == 0:
        for k in range(7):
            x = -w / 2 + k * w / 6
            if abs(x) > 2.0:
                p.box((x, -d / 2 - 0.05, h / 2 + 0.2), (0.22, 0.16, h - 0.2), "bark", 0.64)
            p.box((x, d / 2 + 0.05, h / 2 + 0.2), (0.22, 0.16, h - 0.2), "bark", 0.64)
        for sx in (-1, 1):
            p.box((sx * 4.2, -d / 2 - 0.03, 2.2), (0.3, 0.06, 0.8), "char", 0.7)
        p.blob((3.9, -d / 2 - 1.1, 0.15), 0.9, 1, "grain", squash=0.5)


def barn_mud(p, lod):
    # A walled store of the dry lands, straw stacked on its flat roof, jars along the wall: 10 x 6 m.
    w, d, h = 9.6, 5.8, 3.3
    p.prism(_rect(w, d, 0.2), SOLE, 0.35, "stone", 0.7)
    p.prism(_rect(w, d), 0.0, h, "daub", _wall_shade(h), top=False)
    top = _roof(p, lod, 0, 0, w, d, h, "flat", "daub")
    door(p, -1.6, -d / 2 - 0.03, 0.0, 1.9, 2.3, 0.0)
    p.blob((1.8, 0.6, top - 0.1), 1.9, 1, "grain", squash=0.42, stretch=(1.35, 0.9))
    if lod == 0:
        for k in range(4):
            x = 1.2 + k * 0.95
            p.blob((x, -d / 2 - 0.55, 0.42), 0.42, 1, "daub", squash=1.15)
            p.tube((x, -d / 2 - 0.55, 0.8), (x, -d / 2 - 0.55, 1.0), 0.2, 0.24, 6, "daub", 0.8)
        for sx in (-1, 1):
            p.box((w / 2 - 0.3 if sx > 0 else -w / 2 + 0.3, -d / 2 - 0.16, h / 2), (0.7, 0.4, h), "daub", 0.82)


def cart_shed(p, lod):
    # Three open bays under a lean-to roof, a cart in one: 9 x 4.4 m.
    w, d = 8.8, 4.2
    _poles(p, [-w / 2 + k * w / 3 for k in range(4)], [-d / 2], 2.5, lod)
    p.prism([(-w / 2, d / 2 - 0.15), (w / 2, d / 2 - 0.15), (w / 2, d / 2), (-w / 2, d / 2)], -0.4, 3.5, "timber", _wall_shade(3.5))
    for sx in (-1, 1):
        x = sx * w / 2
        p.quad((x, -d / 2, -0.3), (x, d / 2, -0.3), (x, d / 2, 3.5), (x, -d / 2, 2.5), "timber", 0.7, both=True)
    q = [(-w / 2 - 0.3, -d / 2 - 0.5, 2.4), (w / 2 + 0.3, -d / 2 - 0.5, 2.4), (w / 2 + 0.3, d / 2 + 0.3, 3.75), (-w / 2 - 0.3, d / 2 + 0.3, 3.75)]
    p.quad(*q, "thatch", 1.0)
    p.quad(*q[::-1], "thatch", 0.4)
    p.box((-w / 3, 0.1, 0.95), (1.5, 2.6, 0.2), "timber", 0.8)
    if lod == 0:
        for sx in (-1, 1):
            p.tube((-w / 3 + sx * 0.86, 0.2, 0.6), (-w / 3 + sx * 0.98, 0.2, 0.6), 0.6, 0.6, 10, "bark", 0.7)
            p.box((-w / 3 + sx * 0.72, 0.1, 1.2), (0.08, 2.6, 0.45), "timber", 0.84)
        p.box((0.0, 0.7, 0.5), (1.8, 1.0, 1.0), "timber", 0.66)
        for k in range(3):
            p.tube((w / 3 - 0.6 + 0.5 * k, 1.3, 0.0), (w / 3 - 0.5 + 0.5 * k, 1.75, 2.1), 0.05, 0.04, 4, "timber", 0.8)


def hay_barn(p, lod):
    # A roof on six posts over the hay: 7.4 x 5 m.
    w, d = 7.0, 4.6
    _poles(p, (-w / 2, 0, w / 2), (-d / 2, d / 2), 3.4, lod, r=0.16)
    _slopes(p, w + 1.0, d + 1.2, 3.15, 5.0, lod)
    p.prism(_rect(w - 1.0, d - 1.0), -0.2, 2.1, "grain", lambda co: 0.62 + 0.18 * co.z)
    p.prism(_rect(w - 2.4, d - 1.8), 2.1, 3.1, "grain", 0.9)
    if lod == 0:
        for sy in (-1, 1):
            p.box((0, sy * d / 2, 3.2), (w + 0.4, 0.2, 0.22), "bark", 0.7)
        p.tube((w / 2 + 0.5, -1.2, 0.0), (w / 2 - 0.2, -1.0, 3.0), 0.05, 0.05, 4, "timber", 0.8)
        p.tube((w / 2 + 0.5, -0.6, 0.0), (w / 2 - 0.2, -0.4, 3.0), 0.05, 0.05, 4, "timber", 0.8)


def rick_round(p, lod):
    # A corn rick on its staddle of stones and brushwood, thatched to a point: 4 m across.
    n = 12 if lod == 0 else 7
    p.prism(_ring(1.75, n), -0.3, 0.35, "bark", 0.6)
    rings = [(1.7, 0.35), (2.05, 1.9), (1.95, 2.3)]
    for (r0, z0), (r1, z1) in zip(rings, rings[1:]):
        a, b = _ring(r0, n), _ring(r1, n)
        for k in range(n):
            j = (k + 1) % n
            p.quad((*a[k], z0), (*a[j], z0), (*b[j], z1), (*b[k], z1), "grain", 0.7 + 0.12 * z1)
    eave = _ring(2.2, n)
    for k in range(n):
        p.tri((*eave[k], 2.15), (*eave[(k + 1) % n], 2.15), (0, 0, 4.4), "thatch", 1.0 if k % 2 else 0.92)
    if lod == 0:
        p.tube((0, 0, 4.3), (0, 0, 4.9), 0.1, 0.03, 4, "timber", 0.8)
        band = _ring(1.32, n)
        for k in range(n):
            p.tube((*band[k], 3.12), (*band[(k + 1) % n], 3.12), 0.04, 0.04, 3, "rope", 0.7, cap=False)


def rick_long(p, lod):
    # A long haystack cut away at one end: 6 x 3 m.
    prof = [(-1.5, 0.0), (-1.7, 1.3), (-1.25, 2.3), (0.0, 3.1), (1.25, 2.3), (1.7, 1.3), (1.5, 0.0)]
    x0, x1 = -3.0, 2.4
    for (y0, z0), (y1, z1) in zip(prof, prof[1:]):
        p.quad((x1, y0, z0), (x0, y0, z0), (x0, y1, z1), (x1, y1, z1), "grain" if z0 + z1 < 4.0 else "thatch", 0.72 + 0.09 * (z0 + z1) / 2)
    for x, order in ((x0, 1), (x1, -1)):
        f = p.bm.faces.new([p.bm.verts.new((x, y, z)) for y, z in prof[::order]])
        p.paint([f], "grain", 0.76)
    if lod == 0:
        p.prism([(x1, -1.3), (x1 + 1.1, -1.2), (x1 + 1.0, 1.1), (x1, 1.2)], 0.0, 0.8, "grain", 0.82)
        for x in (-2.0, -0.4, 1.2):
            for s in (-1, 1):
                p.tube((x, 0, 3.14), (x, s * 1.32, 2.25), 0.04, 0.04, 3, "rope", 0.7, cap=False)


def woodpile(p, lod):
    # Split wood between two stakes under a strip of bark: 3 x 1 m.
    if lod:
        p.box((0, 0, 0.6), (2.8, 0.8, 1.25), "timber", 0.72)
    else:
        for row in range(5):
            for k in range(8 - row % 2):
                log = p.tube((-1.24 + 0.34 * k + 0.17 * (row % 2), -0.42, 0.16 + 0.24 * row),
                             (-1.24 + 0.34 * k + 0.17 * (row % 2), 0.42, 0.16 + 0.24 * row), 0.16, 0.16, 5, "timber", 0.62 + 0.07 * ((k * 3 + row) % 5))
                if 0 < k < 7 - row % 2:
                    _unseen(p, log, lambda n, c: abs(n.y) < 0.5)   # inside the stack only its ends show
        p.box((0, 0, 0.62), (2.5, 0.7, 1.1), "bark", 0.5)          # the dark between them
        for x in (-1.5, 1.5):
            p.box((x, 0, 0.65), (0.12, 0.12, 1.6), "bark", 0.7)
    p.box((0, 0, 1.36), (3.2, 1.1, 0.1), "bark", 0.86, tilt=(0.1, 'X'))


def trough(p, lod):
    # A hollowed log on two stones, for the beasts: 2.4 m.
    p.box((0, 0, 0.45), (2.4, 0.62, 0.44), "timber", 0.7)
    p.box((0, 0, 0.62), (2.1, 0.4, 0.14), "char", 0.9)
    for x in (-0.8, 0.8):
        p.box((x, 0, 0.1), (0.36, 0.7, 0.36), "stone", 0.7)


def hives(p, lod):
    # Straw skeps on a bench under a board roof: 3 m.
    p.box((0, 0, 0.55), (2.8, 0.7, 0.1), "timber", 0.8)
    for x in (-1.2, 1.2):
        p.box((x, 0, 0.2), (0.14, 0.6, 0.75), "timber", 0.7)
    for k in range(4):
        p.blob((-1.02 + 0.68 * k, 0, 0.78), 0.28, 1, "grain", squash=1.05)
    if lod == 0:
        for x in (-1.4, 1.4):
            p.box((x, 0.25, 0.8), (0.1, 0.1, 1.9), "timber", 0.7)
    p.box((0, 0.05, 1.6), (3.1, 1.0, 0.08), "timber", 0.86, tilt=(0.2, 'X'))


# --- Closes ----------------------------------------------------------------------------

def wattle(p, lod):
    # Hurdles woven between stakes, 1.2 m high.
    n = 7 if lod == 0 else 3
    for k in range(n):
        x = -RUN / 2 + (k + 0.5) * RUN / n
        p.box((x, 0, 0.5), (0.09, 0.09, 1.7), "timber", 0.58)
    rows = 4 if lod == 0 else 1
    for r in range(rows):
        z = 0.12 + (r + 0.5) * 1.0 / rows
        for k in range(n if lod == 0 else 1):
            w = RUN / n if lod == 0 else RUN
            x = -RUN / 2 + (k + 0.5) * w
            off = 0.05 * (1 if (k + r) % 2 else -1) if lod == 0 else 0.0
            p.box((x, off, z), (w + 0.04, 0.06, 1.0 / rows - 0.02), "timber", 0.60 + 0.09 * ((k * 5 + r * 3) % 4))


def rails(p, lod):
    # Posts and two split rails, 1.1 m high.
    for k in range(3):
        p.box((-RUN / 2 + 0.1 + k * (RUN - 0.2) / 2, 0, 0.4), (0.15, 0.15, 1.6), "timber", 0.62)
    for z in (0.5, 0.95):
        for s in ((-1, 1) if lod == 0 else (0,)):
            p.box((s * RUN / 4, 0.03 * s, z + 0.03 * s), (RUN / 2 + 0.15 if s else RUN, 0.08, 0.13), "timber", 0.82)


def _unseen(p, faces, hidden):
    # Leaves out the faces nobody can see: a wall is drawn by the hundred, and cast into four shadow maps.
    gone = []
    for f in faces:
        f.normal_update()
        if hidden(f.normal, f.calc_center_median()):
            gone.append(f)
    bmesh.ops.delete(p.bm, geom=gone, context='FACES')


def drystone(p, lod):
    # A field-stone wall, 1.1 m high, its cope set on edge.
    p.prism([(-RUN / 2, -0.34), (RUN / 2, -0.34), (RUN / 2, 0.34), (-RUN / 2, 0.34)], -0.7, 0.55, "stone", 0.68)
    p.prism([(-RUN / 2, -0.26), (RUN / 2, -0.26), (RUN / 2, 0.26), (-RUN / 2, 0.26)], 0.55, 1.0, "stone", 0.86)
    if lod == 0:
        rng = p.plan(3)
        for k in range(10):
            x = -RUN / 2 + (k + 0.5) * RUN / 10
            _unseen(p, p.box((x, 0, 1.06), (0.5, 0.46, 0.2 + 0.12 * rng.random()), "stone", 0.62 + 0.3 * rng.random(),
                             tilt=(0.3 * (rng.random() - 0.5), 'Y')), lambda n, c: n.z < -0.9)
        for k in range(12):
            x, z, s = rng.uniform(-2.7, 2.7), rng.uniform(0.05, 0.85), 1 if k % 2 else -1
            _unseen(p, p.box((x, s * (0.35 if z < 0.5 else 0.27), z), (0.55, 0.1, 0.26), "stone", 0.66 + 0.24 * rng.random()),
                    lambda n, c, s=s: n.y * s < -0.9 or n.z < -0.9)


def mud_wall(p, lod):
    # A rammed earth wall under a coping, 1.7 m high.
    p.prism([(-RUN / 2, -0.24), (RUN / 2, -0.24), (RUN / 2, 0.24), (-RUN / 2, 0.24)], -0.7, 0.3, "stone", 0.68)
    with p.made_of("mud"):
        p.prism([(-RUN / 2, -0.2), (RUN / 2, -0.2), (RUN / 2, 0.2), (-RUN / 2, 0.2)], 0.3, 1.55, "daub", lambda co: 0.6 + 0.2 * co.z)
        p.prism([(-RUN / 2, -0.28), (RUN / 2, -0.28), (RUN / 2, 0.28), (-RUN / 2, 0.28)], 1.55, 1.7, "daub", 0.84, bottom=lod == 0)


def hedge(p, lod):
    # A laid hedge on a low bank, 1.7 m high.
    p.prism([(-RUN / 2, -0.7), (RUN / 2, -0.7), (RUN / 2, 0.7), (-RUN / 2, 0.7)], -0.5, 0.16, "moss", 0.7)
    rng = p.plan(5)
    for k in range(5 if lod == 0 else 2):
        n = 5 if lod == 0 else 2
        x = -RUN / 2 + (k + 0.5) * RUN / n
        p.blob((x, rng.uniform(-0.1, 0.1), 0.85), rng.uniform(0.78, 0.95), 1, "leaf" if k % 2 else "leaf2",
               squash=1.0, stretch=(RUN / n / 1.24, 0.8), rough=0.35)


def gate(p, lod):
    # A field gate between two posts: 3 m.
    for x in (-1.5, 1.5):
        p.box((x, 0, 0.6), (0.24, 0.24, 1.9), "timber", 0.62)
    for z in (0.35, 0.7, 1.05, 1.35) if lod == 0 else (0.45, 1.2):
        p.box((0, 0.05, z), (2.8, 0.06, 0.12), "timber", 0.84)
    if lod == 0:
        p.box((0, 0.1, 0.85), (2.9, 0.06, 0.1), "timber", 0.78, tilt=(0.34, 'Y'))


def _beds(p, lod, w, d, n, draw):
    for k in range(n):
        y = -d / 2 + (k + 0.5) * d / n
        p.box((0, y, 0.02), (w, d / n * 0.68, 0.3), "soil", 0.86)
        draw(k, y)


def beds(p, lod):
    # A kitchen garden: four beds of greens and roots, 6 x 5 m.
    rng = p.plan(7)

    def plants(k, y):
        slot = ("leaf2", "leaf", "crop", "leaf2")[k]
        for j in range(8 if lod == 0 else 2):
            n = 8 if lod == 0 else 2
            x = -2.9 + (j + 0.5) * 5.8 / n
            if lod == 0:
                _unseen(p, p.blob((x, y + rng.uniform(-0.08, 0.08), 0.26), rng.uniform(0.24, 0.34), 1, slot, squash=0.8),
                        lambda n, c: c.z < 0.2)   # below the soil
            else:
                p.box((x, y, 0.28), (2.7, 0.55, 0.24), slot, 0.86)
    _beds(p, lod, 6.0, 5.0, 4, plants)


def beans(p, lod):
    # Climbers on two rows of tied poles and a bed of low plants: 6 x 4.4 m.
    def row(k, y):
        if k == 2:
            p.box((0, y, 0.26), (5.6, 0.6, 0.3), "crop", 0.86)
            return
        for j in range(7 if lod == 0 else 3):
            x = -2.7 + j * 5.4 / (6 if lod == 0 else 2)
            for s in (-1, 1):
                p.tube((x, y + s * 0.42, 0.0), (x, y, 2.0), 0.04, 0.03, 3, "timber", 0.8, cap=False)
            if lod == 0:
                p.blob((x, y, 1.0), 0.42, 1, "leaf2" if j % 2 else "leaf", squash=1.75, rough=0.3)
        if lod:
            p.box((0, y, 1.0), (5.6, 0.5, 1.4), "leaf", 0.8)
        p.box((0, y, 1.98), (5.6, 0.06, 0.06), "timber", 0.8)
    _beds(p, lod, 6.0, 4.4, 3, row)


def retaining(p, lod):
    # A battered wall holding up a plot on a slope: 6 m long, showing 1.5 m to the downhill side (-y).
    p.prism([(-RUN / 2, -0.75), (RUN / 2, -0.75), (RUN / 2, 0.4), (-RUN / 2, 0.4)], -2.6, -1.0, "stone", 0.62)
    lo, hi = -0.75, -0.42
    p.quad((-RUN / 2, lo, -1.0), (RUN / 2, lo, -1.0), (RUN / 2, hi, 0.2), (-RUN / 2, hi, 0.2), "stone", lambda co: 0.62 + 0.22 * (co.z + 1.0))
    p.prism([(-RUN / 2, hi - 0.08), (RUN / 2, hi - 0.08), (RUN / 2, 0.4), (-RUN / 2, 0.4)], 0.2, 0.42, "stone", 0.9)
    for s in (-1, 1):
        x = s * RUN / 2
        q = [(x, lo, -1.0), (x, 0.4, -1.0), (x, 0.4, 0.2), (x, hi, 0.2)]
        p.quad(*(q if s > 0 else q[::-1]), "stone", 0.66)
    if lod == 0:
        rng = p.plan(9)
        for k in range(16):
            x, t = rng.uniform(-2.7, 2.7), rng.random()
            p.box((x, lo + (hi - lo) * t - 0.02, -1.0 + 1.15 * t), (0.62, 0.1, 0.3), "stone" if k % 3 else "stone", 0.64 + 0.24 * rng.random())


def steps(p, lod):
    # Stone steps from a street up to a walled plot: 2 m wide, falling 1 m toward -y.
    n = 6 if lod == 0 else 3
    for k in range(n):
        z = -1.0 * k / n
        y = -0.3 * 6 / n * k
        p.box((0, y - 0.15 * 6 / n, z - 0.45), (2.0 if k else 2.2, 0.3 * 6 / n + 0.04, 1.0), "stone", 0.74 - 0.05 * (k % 3))
    for s in (-1, 1):
        p.box((s * 1.12, -0.55, -0.55), (0.26, 1.5, 1.2), "stone", 0.76)


# --- Waterfronts -----------------------------------------------------------------------

def _deck(p, lod, w, y0, y1, z, plank=0.5):
    # A deck w wide from y0 out to y1 (y1 < y0), planked across.
    length = y0 - y1
    if lod:
        p.box((0, (y0 + y1) / 2, z), (w, length, 0.16), "timber", 0.84)
        return
    n = int(length / plank)
    for k in range(n):
        p.box((0, y0 - (k + 0.5) * length / n, z), (w, length / n - 0.05, 0.12), "timber", 0.74 + 0.05 * (k * 7 % 5))
    for sx in (-1, 1):
        p.box((sx * w * 0.36, (y0 + y1) / 2, z - 0.16), (0.2, length, 0.22), "bark", 0.6)


def jetty(p, lod):
    # A village's jetty: 1.9 m wide, 13 m out, a ladder at its end.
    z = 0.75
    _deck(p, lod, 1.9, 2.4, -11.0, z)
    for k in range(5 if lod == 0 else 3):
        y = 0.6 - k * (11.2 / (4 if lod == 0 else 2))
        for sx in (-1, 1):
            p.tube((sx * 0.95, y, -2.4), (sx * 0.95, y, 1.35 if k else 0.9), 0.13, 0.11, 6 if lod == 0 else 4, "bark", 0.7)
    if lod == 0:
        for sx in (-0.25, 0.25):
            p.box((sx, -11.1, -0.2), (0.08, 0.08, 2.2), "timber", 0.75)
        for k in range(5):
            p.box((0, -11.12, -1.0 + 0.4 * k), (0.56, 0.07, 0.07), "timber", 0.8)
        p.tube((0.95, -8.0, 1.0), (0.95, -8.0, 1.2), 0.2, 0.2, 7, "rope", 0.8)


def wharf(p, lod):
    # A town's timber wharf along the bank: 15 m of it, 4.6 deep, on piles, with bollards and a crane arm.
    z = 0.95
    w = 15.0
    if lod:
        p.box((0, -1.6, z), (w, 4.8, 0.2), "timber", 0.84)
    else:
        for k in range(20):
            p.box((-w / 2 + (k + 0.5) * w / 20, -1.6, z), (w / 20 - 0.05, 4.8, 0.14), "timber", 0.72 + 0.05 * (k * 7 % 5))
        for y in (-3.6, -1.4, 0.4):
            p.box((0, y, z - 0.2), (w, 0.24, 0.26), "bark", 0.58)
    for k in range(6 if lod == 0 else 4):
        x = -w / 2 + 0.3 + k * (w - 0.6) / (5 if lod == 0 else 3)
        p.tube((x, -3.8, -2.8), (x, -3.8, 1.55), 0.17, 0.15, 6 if lod == 0 else 4, "bark", 0.7)
        if lod == 0:
            p.tube((x, -1.4, -2.2), (x, -1.4, z), 0.15, 0.15, 5, "bark", 0.6, cap=False)
    p.box((4.6, -2.2, 2.3), (0.26, 0.26, 3.0), "bark", 0.7)
    p.tube((4.6, -2.0, 2.2), (4.6, -5.4, 4.3), 0.13, 0.09, 5, "timber", 0.8)
    if lod == 0:
        p.tube((4.6, -5.35, 4.2), (4.6, -5.35, 1.7), 0.03, 0.03, 3, "rope", 0.8, cap=False)
        p.box((4.6, -5.35, 1.45), (0.7, 0.6, 0.5), "rope", 0.8)
        for x, y in ((-5.6, -0.6), (-4.7, -0.3), (-5.1, -1.5)):
            p.tube((x, y, z), (x, y, z + 0.95), 0.36, 0.36, 8, "timber", 0.8)
        p.box((-1.2, -0.4, z + 0.42), (1.2, 0.9, 0.8), "timber", 0.72)
        p.box((0.2, -0.5, z + 0.35), (1.1, 1.0, 0.62), "cloth", 0.78)


def river_stairs(p, lod):
    # A stone quay with a stair down to the water in its middle: 18 m along the bank.
    w, z = 18.0, 1.05
    gap = 2.6
    for s in (-1, 1):
        x0, x1 = sorted((s * gap, s * w / 2))
        p.prism([(x0, -3.0), (x1, -3.0), (x1, 1.8), (x0, 1.8)], -2.6, z - 0.22, "stone", lambda co: 0.62 + 0.1 * (co.z + 2.6))
        p.prism([(x0, -3.18), (x1, -3.18), (x1, 1.8), (x0, 1.8)], z - 0.22, z, "stone", 1.0)
    p.prism([(-gap, 0.6), (gap, 0.6), (gap, 1.8), (-gap, 1.8)], -2.6, z, "stone", 0.96)
    n = 7 if lod == 0 else 3
    for k in range(n):
        t = (k + 1) / (n + 1)
        y1 = 0.6 - 3.6 * k / n
        p.prism([(-gap, y1 - 3.6 / n), (gap, y1 - 3.6 / n), (gap, y1), (-gap, y1)], -2.6, z - t * (z + 0.75), "stone", 0.62 - 0.2 * t)
    if lod == 0:
        for x in (-7.6, -4.6, 4.6, 7.6):
            p.tube((x, -2.6, z - 0.1), (x, -2.6, z + 0.6), 0.22, 0.17, 7, "stone", 0.8)
        for x in (-6.1, 6.1):   # rings and the courses of the wall
            p.box((x, -3.02, 0.35), (0.3, 0.06, 0.3), "char", 0.7)
        for z1 in (-0.15, 0.4):
            for s in (-1, 1):
                p.box((s * (gap + w / 2) / 2, -3.02, z1), (w / 2 - gap, 0.05, 0.05), "stone", 0.6)
        for x, y in ((-5.4, -0.4), (-6.4, 0.3)):
            p.tube((x, y, z), (x, y, z + 0.95), 0.36, 0.36, 8, "timber", 0.8)
        p.box((5.8, 0.2, z + 0.45), (1.6, 1.0, 0.9), "cloth", 0.8)


def net_racks(p, lod):
    # Nets hung to dry on a row of poles, floats along the foot: 8 x 2 m.
    for k in range(4):
        x = -3.9 + k * 2.6
        p.tube((x, 0, -0.4), (x + 0.1, 0, 2.5), 0.09, 0.07, 5 if lod == 0 else 3, "bark", 0.75)
    p.tube((-4.1, 0, 2.35), (4.2, 0, 2.4), 0.06, 0.06, 4 if lod == 0 else 3, "timber", 0.8)
    for k in range(3):
        x0, x1 = -3.8 + 2.6 * k, -1.35 + 2.6 * k
        m = 4 if lod == 0 else 1
        for j in range(m):
            a, b = x0 + (x1 - x0) * j / m, x0 + (x1 - x0) * (j + 1) / m
            sag = lambda t: 2.3 - 0.5 * 4 * t * (1 - t)
            za, zb = sag(j / m) if m > 1 else 2.2, sag((j + 1) / m) if m > 1 else 2.2
            p.quad((a, 0.02, 0.5), (b, 0.02, 0.5), (b, 0.02, zb), (a, 0.02, za), "rope", 0.62 + 0.1 * (j % 2), both=True,
                   sway=lambda co: 0.25 * max(0.0, 1.0 - co.z / 2.3))
        if lod == 0:
            for j in range(4):
                p.blob((x0 + 0.3 + 0.62 * j, 0.02, 0.5), 0.1, 1, "timber")
    if lod == 0:
        p.tube((2.9, -1.1, 0.0), (2.9, -1.1, 0.6), 0.34, 0.42, 7, "rope", 0.8)
        p.tube((3.7, -0.9, 0.0), (3.7, -0.9, 0.5), 0.3, 0.38, 7, "rope", 0.74)


def boat_hard(p, lod):
    # Boats drawn up on log rollers, one turned over to be tarred: 7 x 5 m.
    for k in range(4 if lod == 0 else 2):
        p.tube((-3.2, -1.8 + 1.2 * k, 0.1), (0.4, -1.8 + 1.2 * k, 0.1), 0.13, 0.13, 6 if lod == 0 else 4, "bark", 0.7)
    n = 6 if lod == 0 else 3
    # The upturned hull: half an ellipse in section along y.
    for i in range(n):
        for j in range(5 if lod == 0 else 3):
            m = 5 if lod == 0 else 3

            def at(u, v):
                t = -1 + 2 * u
                a = math.pi * v
                k = math.sqrt(max(0.0, 1 - t * t * 0.96))
                return (2.6 + math.cos(a) * 0.85 * k, 2.3 * t, 0.35 + math.sin(a) * 0.75 * (0.45 + 0.55 * k))
            p.quad(at(i / n, j / m), at(i / n, (j + 1) / m), at((i + 1) / n, (j + 1) / m), at((i + 1) / n, j / m), "timber", 0.62 + 0.09 * j, both=True)
    for y in (-1.3, 1.3):
        p.box((2.6, y, 0.2), (2.1, 0.2, 0.36), "bark", 0.65)
    for i in range(n):   # and one the right way up on the rollers
        for j in range(4 if lod == 0 else 2):
            m = 4 if lod == 0 else 2

            def at(u, v):
                t = -1 + 2 * u
                a = math.pi * (1 + v)
                k = math.sqrt(max(0.0, 1 - t * t * 0.96))
                return (-1.4 + math.cos(a) * 0.8 * k, 2.4 * t, 0.95 + math.sin(a) * 0.68 * (0.5 + 0.5 * k) + 0.2 * t * t)
            p.quad(at(i / n, j / m), at(i / n, (j + 1) / m), at((i + 1) / n, (j + 1) / m), at((i + 1) / n, j / m), "timber", 0.7 + 0.06 * j, both=True)
    if lod == 0:
        for y in (-0.9, 0.3, 1.3):
            p.box((-1.4, y, 0.86), (1.4, 0.24, 0.07), "timber", 0.84)
        p.tube((0.9, -1.9, 0.0), (0.9, -1.9, 0.5), 0.3, 0.26, 7, "char", 0.8)


# --- Markets ---------------------------------------------------------------------------

def _goods(p, x0, x1, y, z, slots, lod):
    n = len(slots)
    for k, slot in enumerate(slots):
        x = x0 + (k + 0.5) * (x1 - x0) / n
        p.box((x, y, z + 0.1), ((x1 - x0) / n - 0.08, 0.7, 0.2), "rope", 0.78)
        if lod == 0:
            p.blob((x, y, z + 0.22), 0.27, 1, slot, squash=0.7)


def stall_awning(p, lod):
    # A trestle under a striped cloth on four poles: 3.4 x 2.6 m.
    for x in (-1.55, 1.55):
        for y, h in ((-1.15, 2.1), (1.1, 2.7)):
            p.tube((x, y, -0.2), (x, y, h), 0.06, 0.05, 4 if lod == 0 else 3, "timber", 0.8, cap=False)
    n = 5 if lod == 0 else 1
    for k in range(n):
        a, b = -1.75 + 3.5 * k / n, -1.75 + 3.5 * (k + 1) / n
        slot = "paint" if k % 2 == 0 else "cloth"
        p.quad((a, -1.45, 2.0), (b, -1.45, 2.0), (b, 1.3, 2.75), (a, 1.3, 2.75), slot, 0.95, both=True)
        if lod == 0:
            p.quad((a, -1.45, 1.75), (b, -1.45, 1.75), (b, -1.45, 2.0), (a, -1.45, 2.0), slot, 0.85, both=True, sway=0.2)
    p.box((0, -0.55, 0.42), (3.0, 0.85, 0.86), "timber", 0.72)
    _goods(p, -1.45, 1.45, -0.55, 0.85, ("grain", "leaf2", "paint", "grain"), lod)


def stall_booth(p, lod):
    # A boarded booth with a pitched roof and a counter: 3.2 x 2.8 m.
    p.prism(_rect(3.0, 2.4), -0.2, 1.0, "timber", 0.76)
    p.prism([(-1.5, 1.0), (1.5, 1.0), (1.5, 1.2), (-1.5, 1.2)], 1.0, 2.3, "timber", 0.7)
    for x in (-1.45, 1.45):
        p.box((x, -1.1, 1.6), (0.12, 0.12, 1.5), "bark", 0.7)
        p.quad((x, -0.1, 1.0), (x, 1.1, 1.0), (x, 1.1, 2.3), (x, -0.1, 2.3), "timber", 0.74, both=True)
    _slopes(p, 3.7, 3.4, 2.25, 3.2, lod)
    for s in (-1, 1):
        p.tri((s * 1.5, -1.2, 2.3), (s * 1.5, 1.2, 2.3), (s * 1.5, 0, 3.05), "timber", 0.76, both=True)
    p.box((0, -1.35, 1.03), (3.3, 0.6, 0.09), "timber", 0.86)
    if lod == 0:
        _goods(p, -1.3, 1.3, -1.25, 1.06, ("cloth", "paint", "rope"), lod)


def stall_mat(p, lod):
    # Goods laid out on mats round a pole and a square of cloth: 3.4 x 3 m.
    p.box((0, 0, 0.03), (3.2, 2.7, 0.08), "rope", 0.8)
    p.tube((1.1, 0.9, -0.2), (1.1, 0.9, 2.5), 0.05, 0.05, 4, "timber", 0.8)
    p.tube((-1.1, 0.9, -0.2), (-1.1, 0.9, 2.2), 0.05, 0.05, 4, "timber", 0.8)
    p.quad((-1.5, -0.7, 1.7), (1.5, -0.7, 1.95), (1.3, 1.2, 2.45), (-1.3, 1.2, 2.15), "cloth", 0.92, both=True, sway=0.15)
    if lod == 0:
        for k in range(8):
            x, y = -1.2 + 0.8 * (k % 4), -0.85 + 0.75 * (k // 4)
            slot = ("grain", "paint", "daub", "leaf2", "daub", "grain", "crop", "paint")[k]
            if k % 3 == 2:
                p.blob((x, y, 0.3), 0.26, 1, slot, squash=1.15)
            else:
                p.tube((x, y, 0.05), (x, y, 0.24), 0.24, 0.32, 7, "rope", 0.78)
                p.blob((x, y, 0.27), 0.25, 1, slot, squash=0.6)
    else:
        p.box((0, -0.5, 0.2), (2.6, 1.3, 0.26), "grain", 0.8)


def stall_pens(p, lod):
    # Hurdles for a day's sheep and a cart of fodder at the edge of a market: 5 x 4 m.
    for x0, y0, x1, y1 in ((-2.4, -1.9, 2.4, -1.9), (-2.4, 1.9, 2.4, 1.9), (-2.4, -1.9, -2.4, 1.9), (2.4, -1.9, 2.4, 1.9), (0, -1.9, 0, 1.9)):
        length = math.hypot(x1 - x0, y1 - y0)
        size = (length, 0.07) if y0 == y1 else (0.07, length)
        for z in (0.35, 0.65, 0.95) if lod == 0 else (0.6,):
            p.box(((x0 + x1) / 2, (y0 + y1) / 2, z), (*size, 0.1 if lod == 0 else 0.6), "timber", 0.8)
    for x in (-2.4, 0, 2.4):
        for y in (-1.9, 0, 1.9) if lod == 0 else (-1.9, 1.9):
            p.box((x, y, 0.45), (0.12, 0.12, 1.4), "bark", 0.7)
    p.box((0, 0, 0.02), (4.6, 3.6, 0.1), "soil", 0.84)
    if lod == 0:
        for x, y, a in ((-1.5, -0.8, 0.3), (-1.0, 0.7, 1.4), (1.2, 0.4, 2.0), (1.5, -1.0, 0.8)):
            p.blob((x, y, 0.62), 0.42, 1, "cloth", squash=0.8, stretch=(1.25, 0.8))
            p.box((x + 0.5 * math.cos(a), y + 0.4 * math.sin(a), 0.75), (0.24, 0.2, 0.26), "char", 0.8)
            p.box((x, y, 0.2), (0.4, 0.26, 0.4), "char", 0.7)


# --- The families ----------------------------------------------------------------------

def families():
    plans = (("ell", house_ell), ("outshot", house_outshot), ("front_gable", house_front_gable), ("byre", house_byre), ("twin", house_twin))
    return {
        "homestead": ("buildings", [(name + ("" if form == "gable" else "_" + form), (lambda p, lod, fn=fn, form=form: fn(p, lod, form)))
                                    for name, fn in plans for form in ("gable", "steep", "flat", "round")], None),
        "farmyard": ("farm", [("barn_great", barn_great), ("barn_mud", barn_mud), ("cart_shed", cart_shed), ("hay_barn", hay_barn),
                              ("rick_round", rick_round), ("rick_long", rick_long), ("woodpile", woodpile), ("trough", trough),
                              ("hives", hives)], None),
        "closes": ("walls", [("wattle", wattle), ("rails", rails), ("drystone", drystone), ("mud_wall", mud_wall), ("hedge", hedge),
                             ("gate", gate), ("beds", beds), ("beans", beans), ("retaining", retaining), ("steps", steps)], None),
        "waterfront": ("harbour", [("jetty", jetty), ("wharf", wharf), ("river_stairs", river_stairs), ("net_racks", net_racks),
                                   ("boat_hard", boat_hard)], None),
        "stalls": ("props", [("awning", stall_awning), ("booth", stall_booth), ("mat", stall_mat), ("pens", stall_pens)], None),
    }
