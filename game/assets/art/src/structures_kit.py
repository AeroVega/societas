# Built From Every Age: the shapes the structures (structures.py) are made of: walls with rows of
# openings, roofs (gable, hip, pent, flat with a parapet), lathed forms (domes, onions, cones,
# spires, silos, towers), columns, steps and battlements. Same conventions as societas_art.py:
# metres, z up, standing on z = 0, the door side facing -y; every face carries a palette slot
# (what it is for) and, inside `with p.made_of(...)`, a fixed material (what it is made of).
import math

from mathutils import Vector

from societas_art import _rect


def wsh(h, lo=0.55, z0=0.0):
    # Wall shade: darker at the foot, open at the top.
    return lambda co: lo + (1.0 - lo) * max(0.0, min(1.0, (co.z - z0) / max(h - z0, 0.1)))


def poly(p, pts, slot, shade=1.0):
    # One face from 3-D points.
    f = p.bm.faces.new([p.bm.verts.new(v) for v in pts])
    return p.paint([f], slot, shade)


def block(p, x, y, w, d, z0, z1, slot, shade=None, top=True):
    # An upright box with no floor: walls (and a top) from z0 to z1, w along x, d along y.
    pts = [(x + a, y + b) for a, b in _rect(w, d)]
    return p.prism(pts, z0, z1, slot, shade if shade is not None else wsh(z1, z0=z0 - 0.3), top=top)


def footing(p, w, d, h=0.3, slot="stone", e=0.25, round_r=None, n=12):
    # A plinth the walls stand on, sunk into the ground so a slope never shows under it.
    if round_r:
        pts = [(math.cos(k / n * math.tau) * (round_r + e), math.sin(k / n * math.tau) * (round_r + e)) for k in range(n)]
        p.prism(pts, -0.6, h, slot, 0.72)
    else:
        p.prism(_rect(w, d, e), -0.6, h, slot, 0.72)


def openings(p, cx, cy, w, d, zs, ww, wh, nx, ny=None, slot="char", sides=(0, 1, 2, 3), skip=(), out=0.04, shade=0.6):
    # Rows of windows (or arrow slits, shutters, shop fronts) on a box's faces at heights zs:
    # side 0 the front (-y), 1 the right (+x), 2 the back (+y), 3 the left (-x).
    # `skip` holds (side, index) pairs left blank (where a door goes).
    ny = nx if ny is None else ny
    for z in zs:
        for s in sides:
            n = nx if s in (0, 2) else ny
            L = w if s in (0, 2) else d
            for k in range(n):
                if (s, k) in skip:
                    continue
                t = (k + 0.5) / n * L - L / 2
                if s == 0:
                    a, b = (cx + t - ww / 2, cy - d / 2 - out), (cx + t + ww / 2, cy - d / 2 - out)
                elif s == 2:
                    a, b = (cx - t + ww / 2, cy + d / 2 + out), (cx - t - ww / 2, cy + d / 2 + out)
                elif s == 1:
                    a, b = (cx + w / 2 + out, cy + t - ww / 2), (cx + w / 2 + out, cy + t + ww / 2)
                else:
                    a, b = (cx - w / 2 - out, cy - t + ww / 2), (cx - w / 2 - out, cy - t - ww / 2)
                p.quad((a[0], a[1], z), (b[0], b[1], z), (b[0], b[1], z + wh), (a[0], a[1], z + wh), slot, shade)


def doorway(p, x, y, w, h, slot="char", arch=False, side=0, out=0.05):
    # A door on the front (side 0, at y) or the right (side 1, at x); with `arch`, a round head.
    if side == 0:
        P = lambda u, z: (x + u, y - out, z)
    else:
        P = lambda u, z: (x + out, y + u, z)
    p.quad(P(-w / 2, 0.0), P(w / 2, 0.0), P(w / 2, h), P(-w / 2, h), slot, 0.5)
    if arch:
        n = 4
        for k in range(n):
            a0, a1 = math.pi * k / n, math.pi * (k + 1) / n
            p.tri(P(0.0, h), P(math.cos(a0) * w / 2, h + math.sin(a0) * w / 2),
                  P(math.cos(a1) * w / 2, h + math.sin(a1) * w / 2), slot, 0.5)


def gable(p, cx, cy, w, d, z0, rise, over=0.4, slot="thatch", ends=None, across=False, shade=1.0):
    # A gable roof over w x d from the eave z0, ridge along x (along y with `across`); `ends` fills
    # the gable triangles with that slot (in the current material).
    if across:
        p.gable_roof(cx, cy, d, w, z0, z0 + rise, slot, over=over, rot=math.pi / 2, shade=shade)
    else:
        p.gable_roof(cx, cy, w, d, z0, z0 + rise, slot, over=over, shade=shade)
    if ends:
        span = (w if across else d) / 2
        z_wall = z0 + rise * over / (span + over)
        L = (d if across else w) / 2
        for s in (-1, 1):
            if across:
                yy = cy + s * L
                pts = [(cx - span, yy, z0), (cx + span, yy, z0), (cx + span, yy, z_wall), (cx, yy, z0 + rise), (cx - span, yy, z_wall)]
            else:
                xx = cx + s * L
                pts = [(xx, cy - span, z0), (xx, cy + span, z0), (xx, cy + span, z_wall), (xx, cy, z0 + rise), (xx, cy - span, z_wall)]
            poly(p, pts, ends, 0.8)
    return z0 + rise


def hip(p, cx, cy, w, d, z0, rise, over=0.4, slot="thatch", shade=1.0):
    # A hipped roof (a pyramid when square), the ridge along the longer side.
    hw, hd = w / 2 + over, d / 2 + over
    z1 = z0 + rise
    if w >= d:
        r = max(hw - hd, 0.0)
        r0, r1 = (cx - r, cy, z1), (cx + r, cy, z1)
    else:
        r = max(hd - hw, 0.0)
        r0, r1 = (cx, cy - r, z1), (cx, cy + r, z1)
    e0, e1, e2, e3 = (cx - hw, cy - hd, z0), (cx + hw, cy - hd, z0), (cx + hw, cy + hd, z0), (cx - hw, cy + hd, z0)
    if w >= d:
        p.quad(e0, e1, r1, r0, slot, shade)
        p.quad(e2, e3, r0, r1, slot, shade * 0.92)
        p.tri(e1, e2, r1, slot, shade * 0.96)
        p.tri(e3, e0, r0, slot, shade * 0.88)
    else:
        p.tri(e0, e1, r0, slot, shade)
        p.quad(e1, e2, r1, r0, slot, shade * 0.96)
        p.tri(e2, e3, r1, slot, shade * 0.92)
        p.quad(e3, e0, r0, r1, slot, shade * 0.88)
    return z1


def pent(p, cx, cy, w, d, z_low, z_high, over=0.3, slot="thatch", shade=1.0):
    # A lean-to (pent) roof falling to the front (-y).
    hw, hd = w / 2 + over, d / 2 + over
    p.quad((cx - hw, cy - hd, z_low), (cx + hw, cy - hd, z_low), (cx + hw, cy + hd, z_high), (cx - hw, cy + hd, z_high), slot, shade)


def slab(p, cx, cy, w, d, z, t=0.3, slot="thatch", parapet=0.0, wall="daub", lod=0):
    # A flat roof slab, with a parapet of height `parapet` in the wall's slot.
    block(p, cx, cy, w, d, z, z + t, slot, 0.9)
    if parapet > 0.0:
        pts = [(cx + a, cy + b) for a, b in _rect(w, d)]
        p.prism(pts, z + t, z + t + parapet, wall, 0.85, top=False)
        if lod == 0:
            p.prism([(cx + a, cy + b) for a, b in _rect(w - 0.3, d - 0.3)][::-1], z + t, z + t + parapet, wall, 0.6, top=False)
    return z + t + parapet


def lathe(p, cx, cy, prof, n, slot, shade=None, cap=True, turn=0.0):
    # A surface of revolution about the upright through (cx, cy): `prof` is [(radius, z)] from the bottom up.
    # A last radius of 0 closes it to a point; otherwise `cap` closes the top flat.
    z_lo = prof[0][1]
    z_hi = max(z for _, z in prof)
    sh = shade if shade is not None else (lambda co: 0.6 + 0.4 * max(0.0, min(1.0, (co.z - z_lo) / max(z_hi - z_lo, 0.1))))
    rings = []
    for r, z in prof:
        if r <= 1e-6:
            rings.append([p.bm.verts.new((cx, cy, z))])
        else:
            rings.append([p.bm.verts.new((cx + math.cos(turn + k / n * math.tau) * r, cy + math.sin(turn + k / n * math.tau) * r, z))
                          for k in range(n)])
    faces = []
    for a, b in zip(rings, rings[1:]):
        for k in range(n):
            if len(a) == 1 and len(b) == 1:
                continue
            if len(b) == 1:
                faces.append(p.bm.faces.new((a[k], a[(k + 1) % n], b[0])))
            elif len(a) == 1:
                faces.append(p.bm.faces.new((a[0], b[(k + 1) % n], b[k])))
            else:
                faces.append(p.bm.faces.new((a[k], a[(k + 1) % n], b[(k + 1) % n], b[k])))
    if cap and len(rings[-1]) > 1:
        faces.append(p.bm.faces.new(rings[-1]))
    return p.paint(faces, slot, sh)


def dome(p, cx, cy, z0, r, slot, n=12, rings=4, h=None, onion=0.0, tip=0.0):
    # A dome on a ring of radius r at z0, height h (r: a hemisphere). `onion` swells it past the
    # ring and draws it to a point (an onion dome); `tip` adds a spike.
    h = r if h is None else h
    if onion:
        shape = [(1.0, 0.0), (1.0 + onion, 0.22), (1.0 + onion * 0.85, 0.42), (0.72, 0.64), (0.3, 0.86), (0.0, 1.0)]
        prof = [(r * f, z0 + h * t) for f, t in shape]
    else:
        prof = [(r * math.cos(i / rings * math.pi / 2), z0 + h * math.sin(i / rings * math.pi / 2)) for i in range(rings + 1)]
    if tip:
        prof[-1] = (r * 0.06, prof[-1][1])
        prof.append((0.0, z0 + h + tip))
    return lathe(p, cx, cy, prof, n, slot)


def vault(p, x0, x1, cy, R, H, n, slot, z0=0.0, ends=None, axis="x", cx=0.0, point=1.0, shade=None):
    # A barrel vault from x0 to x1 (along y with axis="y", centred on cx), half-width R, crown H above z0;
    # `point` < 1 sharpens the crown (a pointed arch); `ends` closes both ends in that slot.
    arc = []
    for k in range(n + 1):
        a = math.pi * k / n
        s = math.sin(a)
        arc.append((-R * math.cos(a), z0 + H * (s ** point if s > 0 else 0.0)))
    P = (lambda t, u, z: (t, cy + u, z)) if axis == "x" else (lambda t, u, z: (cx + u, t, z))
    sh = shade if shade is not None else (lambda co: 0.62 + 0.38 * max(0.0, min(1.0, (co.z - z0) / max(H, 0.1))))
    for (u0, za), (u1, zb) in zip(arc, arc[1:]):
        p.quad(P(x0, u0, za), P(x1, u0, za), P(x1, u1, zb), P(x0, u1, zb), slot, sh)
    if ends:
        for t in (x0, x1):
            poly(p, [P(t, u, z) for u, z in arc], ends, 0.8)


def sphere(p, cx, cy, cz, r, n, rings, slot):
    # A ball of radius r centred at height cz.
    prof = [(r * math.sin(math.pi * i / rings), cz - r * math.cos(math.pi * i / rings)) for i in range(rings + 1)]
    prof[0], prof[-1] = (0.0, cz - r), (0.0, cz + r)
    return lathe(p, cx, cy, prof, n, slot, cap=False)


def cone(p, cx, cy, z0, r, h, slot, n=10, over=0.0):
    return lathe(p, cx, cy, [(r + over, z0), (0.0, z0 + h)], n, slot)


def cylinder(p, cx, cy, z0, z1, r, slot, n=12, cap=True, shade=None, taper=1.0):
    return lathe(p, cx, cy, [(r, z0), (r * taper, z1)], n, slot, shade=shade if shade is not None else wsh(z1, z0=z0), cap=cap)


def column(p, x, y, z0, z1, r, slot="stone", n=6, capital=True):
    p.tube((x, y, z0), (x, y, z1), r, r * 0.88, n, slot, wsh(z1, 0.6, z0), cap=False)
    if capital:
        p.box((x, y, z1 + 0.09), (r * 2.8, r * 2.8, 0.18), slot, 0.9)
        p.box((x, y, z0 + 0.09), (r * 2.6, r * 2.6, 0.18), slot, 0.7)


def colonnade(p, x0, x1, y, z0, z1, n, r, slot="stone", lod=0):
    for k in range(n):
        x = x0 + (x1 - x0) * k / max(n - 1, 1)
        column(p, x, y, z0, z1, r, slot, 6 if lod == 0 else 4, capital=lod == 0)


def steps(p, cx, cy, w, d, n, rise, shrink, slot, front=None):
    # Stacked terraces, each `shrink` narrower a side: a stepped platform, ziggurat or pyramid.
    z = -0.4
    for i in range(n):
        ww, dd = w - 2 * shrink * i, d - 2 * shrink * i
        if ww <= 0 or dd <= 0:
            break
        block(p, cx, cy, ww, dd, z, (i + 1) * rise, slot, wsh((i + 1) * rise, 0.65, z))
        z = (i + 1) * rise
    if front:
        # A stair up the front, the full height.
        H = n * rise
        L = n * shrink
        p.quad((cx - front / 2, cy - d / 2 - 0.3, 0.0), (cx + front / 2, cy - d / 2 - 0.3, 0.0),
               (cx + front / 2, cy - d / 2 + L, H + 0.02), (cx - front / 2, cy - d / 2 + L, H + 0.02), slot, 0.95)
    return n * rise


def crenels(p, cx, cy, w, d, z, h=0.7, mw=0.7, slot="stone", lod=0, gap=None):
    # Battlements round a w x d top at z: merlons every 2 mw (a plain parapet at LOD1).
    pts = [(cx + a, cy + b) for a, b in _rect(w, d)]
    p.prism(pts, z - 0.05, z + h * 0.45, slot, 0.85, top=False)
    if lod != 0:
        p.prism(pts, z + h * 0.45, z + h, slot, 0.85, top=False)
        return
    gap = mw if gap is None else gap
    for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
        L = math.hypot(x1 - x0, y1 - y0)
        n = max(1, int(L / (mw + gap)))
        for k in range(n):
            t = (k + 0.5) / n
            x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
            along_x = abs(x1 - x0) > abs(y1 - y0)
            mx, my = (mw, 0.4) if along_x else (0.4, mw)
            p.prism([(x + a, y + b) for a, b in _rect(mx, my)], z + h * 0.45, z + h, slot, 0.92)   # no hidden floor


def round_crenels(p, cx, cy, r, z, h=0.7, n=10, slot="stone", lod=0):
    cylinder(p, cx, cy, z - 0.05, z + h * 0.45, r, slot, n=max(n, 8), cap=False, shade=0.85)
    if lod != 0:
        return
    for k in range(n):
        a = k / n * math.tau
        p.box((cx + math.cos(a) * r, cy + math.sin(a) * r, z + h * 0.72), (0.4, 0.6, h * 0.55), slot, 0.92, rot_z=a)


def chimney(p, x, y, z0, z1, w=0.6, slot="stone", pot=True):
    block(p, x, y, w, w, z0, z1, slot, 0.78)
    if pot:
        block(p, x, y, w * 1.2, w * 1.2, z1, z1 + 0.15, slot, 0.85)


def stack(p, x, y, z1, r0, r1, slot="stone", n=8, band="paint"):
    # A tall round chimney (a smokestack), with a painted band near the top.
    p.tube((x, y, -0.4), (x, y, z1), r0, r1, n, slot, wsh(z1, 0.6), cap=False)
    p.tube((x, y, z1 - 1.2), (x, y, z1 - 0.6), r1 * 1.18, r1 * 1.18, n, band, 0.85, cap=False)


def fence_line(p, x0, y0, x1, y1, n, h=1.1, slot="timber", lod=0, post_r=0.07):
    for k in range(n + 1):
        t = k / n
        x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
        p.tube((x, y, -0.2), (x, y, h), post_r, post_r, 4 if lod == 0 else 3, slot, 0.75, cap=False)
    for z in ((h * 0.45, h * 0.9) if lod == 0 else (h * 0.8,)):
        p.tube((x0, y0, z), (x1, y1, z), 0.04, 0.04, 3, slot, 0.8, cap=False)


def sign(p, x, y, z, w=1.0, h=0.6, slot="paint", side=0):
    # A hanging sign on a bracket out from the front wall (at y) or the right wall (at x).
    if side == 0:
        p.tube((x, y, z + h + 0.1), (x, y - 0.9, z + h + 0.1), 0.04, 0.04, 3, "char", 0.6, cap=False)
        p.box((x, y - 0.75, z + h / 2), (w, 0.06, h), slot, 0.95)
    else:
        p.tube((x, y, z + h + 0.1), (x + 0.9, y, z + h + 0.1), 0.04, 0.04, 3, "char", 0.6, cap=False)
        p.box((x + 0.75, y, z + h / 2), (0.06, w, h), slot, 0.95)


def awning(p, x, y, w, z_hi, depth=1.2, drop=0.5, slot="cloth", side=0):
    # A sloping cloth awning out from the front wall at y.
    p.quad((x - w / 2, y, z_hi), (x + w / 2, y, z_hi), (x + w / 2, y - depth, z_hi - drop), (x - w / 2, y - depth, z_hi - drop), slot, 0.95)


def ring_pts(cx, cy, r, n, turn=0.0):
    return [(cx + math.cos(turn + k / n * math.tau) * r, cy + math.sin(turn + k / n * math.tau) * r) for k in range(n)]


def rot_pts(pts, a, cx=0.0, cy=0.0):
    c, s = math.cos(a), math.sin(a)
    return [(cx + x * c - y * s, cy + x * s + y * c) for x, y in pts]


def arch_bridge_path(x0, x1, z0, rise, n):
    return [(x0 + (x1 - x0) * k / n, z0 + rise * math.sin(math.pi * k / n)) for k in range(n + 1)]


def v(x, y, z):
    return Vector((x, y, z))
