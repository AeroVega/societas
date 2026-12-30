# Buildings in the states a place's fortunes leave them in, made from the whole ones. A state is a pass over a
# finished model, whatever built it: it finds the roof by its palette slot, opens the same ragged hole in it for
# every state, and dresses the hole. So any family can be given any state by naming it in STATES below, and one
# home keeps its own hole from the storm to the patch.
#
# - torn: the roof stripped to its rafters, some of them broken, what came down lying under the eave.
# - mending: whole rafters and battens, the lower courses laid afresh, a ladder up and timber stacked by.
# - patched: closed again, the new covering still pale and held down by poles.
#
#   blender --background --factory-startup --python game/assets/art/src/build.py -- homestead_torn homestead_mending
#
# "<family>_<state>" holds the variants of <family> that have a roof to lose, under the same names
# (art/damage/<family>_<state>.glb; the game swaps "homestead/ell" for "homestead_torn/ell", building_states.gd).
import math
import random
import zlib

import bmesh
from mathutils import Vector
from mathutils.bvhtree import BVHTree

SLABS = {"commons": "rock"}      # roofs are of the "thatch" slot, but the lodge is roofed in slabs of another
ONE_HOUSE = {"quarters": 1.55}   # of three under one model the storm opens the one east of this
SIDES = 11                     # corners of the hole
STATES = {
    "torn": ("hut", "town_house", "homestead", "quarters", "commons", "dwellings", "farmyard"),
    "mending": ("hut", "town_house", "homestead", "quarters", "commons", "dwellings", "farmyard"),
    "patched": ("hut", "town_house", "homestead", "quarters", "commons", "dwellings", "farmyard"),
}
# Not given states: already worn or left, not lived in, or with no roof a storm would open.
LEFT_OUT = {
    "hut": {"worn", "abandoned"}, "commons": {"garden", "market", "hall"},
    "farmyard": {"rick_round", "rick_long", "woodpile", "trough", "hives"},
    "dwellings": {"glass_tower", "cliff_dwelling", "apartment_block", "houseboat", "nomad_camp"},
}


def families(whole):
    out = {}
    for state, names in STATES.items():
        for name in names:
            variants = [(v, _in_state(name, v, fn, state)) for v, fn in whole[name][1] if v not in LEFT_OUT.get(name, ())]
            out["%s_%s" % (name, state)] = ("damage", variants, None)
    return out


def _in_state(family, variant, fn, state):
    def build(p, lod):
        # As the whole one was drawn: its own seed, not this family's.
        p.seed = zlib.crc32(("%s/%s" % (family, variant)).encode()) & 0xFFFF
        p.rng = random.Random(p.seed)
        fn(p, lod)
        p.mat = None
        return _Roof(p, lod, SLABS.get(family, "thatch"), ONE_HOUSE.get(family)).put_in(state)
    return build


def _clip(poly, co, no):
    # The part of a polygon on the side `no` points to.
    out = []
    for i, a in enumerate(poly):
        b = poly[(i + 1) % len(poly)]
        da, db = (a - co).dot(no), (b - co).dot(no)
        if da >= 0:
            out.append(a)
        if (da >= 0) != (db >= 0):
            out.append(a.lerp(b, da / (da - db)))
    return out if len(out) > 2 else []


class _Roof:
    def __init__(self, p, lod, covering, east_of):
        import societas_art
        self.covering, self.roof = covering, societas_art.SLOTS[covering]
        self.p, self.lod, self.bm, self.col = p, lod, p.bm, p.col
        self.rng = random.Random(p.seed * 7 + 3)   # the same draws for every state and LOD up to the hole
        self.bm.normal_update()
        self.east_of = east_of

    def _ours(self, f):
        return self.east_of is None or f.calc_center_median().x > self.east_of

    def _slot(self, f):
        return int(round(f.loops[0][self.col][0] * 15.0))

    # --- Where it opens -----------------------------------------------------------------

    def _find(self):
        tops = [f for f in self.bm.faces if self._slot(f) == self.roof and f.normal.z > 0.12 and f.calc_area() > 0.25 and self._ours(f)]
        area = sum(f.calc_area() for f in tops)
        if area < 7.0:
            return False
        # The slope it opens in: the largest that faces the street, unless another is much larger.
        def facing(f):
            return sum(g.calc_area() for g in tops if g.normal.dot(f.normal) > 0.985)
        best = max((f for f in tops if self.east_of is None or f.normal.x > -0.2), key=lambda f: round(facing(f) * (1.35 if f.normal.y < -0.2 else 1.0), 2) + 1e-4 * f.calc_area())
        slope = [f for f in tops if f.normal.dot(best.normal) > 0.985]
        # Of slopes that face one way, one room's only: those that touch the largest face's own plane.
        # The largest, and of equals the one that looks out from the building, not into its valleys.
        big = max(slope, key=lambda f: f.calc_area() * (1.0 + 0.04 * f.calc_center_median().dot(f.normal * Vector((1, 1, 0)))))
        slope = [f for f in slope if abs((f.calc_center_median() - big.calc_center_median()).dot(big.normal)) < 0.3]
        n = big.normal.copy()
        round_one = sum(f.calc_area() for f in slope) < 0.13 * area
        pts = [v.co for f in (tops if round_one else slope) for v in f.verts]
        self.turn = self.rng.uniform(-0.3, 0.3)
        side = self.rng.choice((-1, 1))
        if round_one:
            lo = Vector((min(q.x for q in pts), min(q.y for q in pts)))
            hi = Vector((max(q.x for q in pts), max(q.y for q in pts)))
            mid, r = (lo + hi) / 2, min(hi.x - lo.x, hi.y - lo.y) / 2
            a = -math.pi / 2 + side * self.rng.uniform(0.2, 0.6)
            self.out = Vector((math.cos(a), math.sin(a), 0.0))
            self.at = Vector((mid.x, mid.y, 0)) + self.out * r * 0.52
            self.radii = (min(r * 0.52, 2.2), min(r * 0.5, 2.2))
        else:
            flat = n.z > 0.97
            self.out = Vector((0, -1, 0)) if flat else Vector((n.x, n.y, 0)).normalized()
            along = Vector((-self.out.y, self.out.x, 0))
            s = [q.dot(along) for q in pts]
            t = [q.dot(self.out) for q in pts]
            long, deep = max(s) - min(s), max(t) - min(t)
            # Over the ridge, so that it shows from behind as well.
            self.at = (along * ((max(s) + min(s)) / 2 + side * long * self.rng.uniform(0.14, 0.24))
                       + self.out * (min(t) + deep * (0.24 if not flat else 0.5 if self.east_of is None else 0.72)))
            self.radii = (min(max(long * 0.25, 0.9), 2.9), min(max(deep * (0.6 if not flat else 0.3 if self.east_of is None else 0.2), 0.7), 2.7))
        self.along = Vector((-self.out.y, self.out.x, 0))
        self.hole = []
        for k in range(SIDES):
            a = math.tau * (k + 0.35 * self.rng.uniform(-1, 1)) / SIDES + self.turn
            r = self.rng.uniform(0.94, 1.14) if k % 2 else self.rng.uniform(0.68, 0.86)
            q = self.at + self.along * (math.cos(a) * r * self.radii[0]) + self.out * (math.sin(a) * r * self.radii[1])
            self.hole.append(Vector((q.x, q.y, 0)))
        self.hole.reverse()   # counter-clockwise from above
        self.sole = min(q.z for q in pts)
        # What it is roofed with: a fixed material, or the palette's own.
        self.mat = int(round((1.0 - big.loops[0][self.col][3]) * 32.0))
        self.flat = n.z > 0.97
        return True

    # --- Opening it ---------------------------------------------------------------------

    def _wedge(self, c):
        # Which side of the hole a point looks at, and whether it is within it.
        for k in range(SIDES):
            a, b = self.hole[k] - self.at, self.hole[(k + 1) % SIDES] - self.at
            q = c - self.at
            if a.x * q.y - a.y * q.x >= 0 and q.x * b.y - q.y * b.x >= 0:
                e, w = b - a, q - a
                return k, e.x * w.y - e.y * w.x >= 0
        return -1, False

    def _cut(self, faces, co, no):
        geom = list({e for f in faces for e in list(f.verts) + list(f.edges)}) + faces
        r = bmesh.ops.bisect_plane(self.bm, geom=geom, dist=1e-4, plane_co=co, plane_no=no)
        return [g for g in r["geom"] if isinstance(g, bmesh.types.BMFace)]

    def _open(self):
        self._shelter()
        # A roof's shaded underside lies on its top, face for face, sometimes facing up as well; once the two
        # are cut they would flicker through each other.
        twins, below = {}, set()
        for f in self.bm.faces:
            if self._slot(f) == self.roof:
                twins.setdefault(frozenset(tuple(round(x, 3) for x in v.co) for v in f.verts), []).append(f)
        for same in twins.values():
            below.update(sorted(same, key=lambda f: -f.loops[0][self.col][1])[1:])
        if below:
            # `split` leaves copies in place of the faces it parts, found again by what they were parted into.
            parted = bmesh.ops.split(self.bm, geom=list(below))["geom"]
            low = [f for f in parted if isinstance(f, bmesh.types.BMFace)]
            bmesh.ops.reverse_faces(self.bm, faces=[f for f in low if f.normal.z > 0])
            self.bm.normal_update()
            for v, n in {v: f.normal.copy() for f in low for v in f.verts}.items():
                v.co += n * 0.05
        reach = 1.3 * max(self.radii)
        near = []
        for f in filter(self._ours, self.bm.faces):
            low = min(v.co.z for v in f.verts)
            if low < self.sole - (0.6 if self._slot(f) == self.roof else 0.35) or (self._slot(f) != self.roof and not (low > self.sole + 0.3 and self._slot(f) in (0, 5, 15))):
                continue
            xs, ys = [v.co.x for v in f.verts], [v.co.y for v in f.verts]
            if min(xs) < self.at.x + reach and max(xs) > self.at.x - reach and min(ys) < self.at.y + reach and max(ys) > self.at.y - reach:
                near.append(f)
        z = Vector((0, 0, 1))
        for k in range(SIDES):
            near = self._cut(near, self.at, (self.hole[k] - self.at).cross(z).normalized())
        sorted_ = {}
        for f in near:
            c = f.calc_center_median()
            k, _ = self._wedge(Vector((c.x, c.y, 0)))
            sorted_.setdefault(k, []).append(f)
        gone, tops = [], []
        for k, fs in sorted_.items():
            if k < 0:
                continue
            a, b = self.hole[k], self.hole[(k + 1) % SIDES]
            for f in self._cut(fs, a, (b - a).cross(z).normalized()):
                c = f.calc_center_median()
                if self._wedge(Vector((c.x, c.y, 0)))[1]:
                    gone.append(f)
        self.bm.normal_update()
        self.pieces = []
        for f in gone:
            # Its covering, not the poles and courses laid on it.
            if self._slot(f) == self.roof and f.normal.z > 0.12 and f.calc_area() > 0.02:
                self.pieces.append(([v.co.copy() for v in f.verts], f.normal.copy()))
        if self.lod == 0:   # the thickness of what is left, seen at its edge
            lost = set(gone)
            rim = [(e.verts[0].co.copy(), e.verts[1].co.copy()) for e in self.bm.edges
                   if len(e.link_faces) == 2 and (e.link_faces[0] in lost) != (e.link_faces[1] in lost)
                   and all(self._slot(f) == self.roof and f.normal.z > 0.12 for f in e.link_faces)]
        else:
            rim = []
        bmesh.ops.delete(self.bm, geom=gone, context='FACES')
        with self._as_roof():
            for a, b in rim:
                if (a - b).length > 0.04:
                    d = Vector((0, 0, -0.2))
                    self.p.quad(a, b, b + d, a + d, self.covering, 0.5, both=True)

    def _as_roof(self):
        import societas_art
        return self.p.made_of(next((m for m, (i, _) in societas_art.MATERIALS.items() if i == self.mat), None))

    # Where there is floor to see: the ground well under the roof, in strips.
    def _shelter(self):
        tree = BVHTree.FromBMesh(self.bm)
        up = Vector((0, 0, 1))

        def under(x, y):
            hit = tree.ray_cast(Vector((x, y, self.sole - 0.3)), up)
            return hit[0] is not None

        step, self.floor = 0.7, []
        for j in range(-4, 5):
            y, start = self.at.y + j * step, None
            for i in range(-4, 6):
                x = self.at.x + i * step
                covered = i < 5 and all(under(x + a, y + b) for a in (-0.95, 0, 0.95) for b in (-0.95, 0, 0.95))
                if covered and start is None:
                    start = x
                elif not covered and start is not None:
                    self.floor.append((start - step / 2, y - step / 2, x - step / 2, y + step / 2))
                    start = None

    # What is seen through it: the backs of the walls, the floor, and a loft in shadow.
    def _inside(self):
        walls = []
        for f in list(self.bm.faces):
            if self._slot(f) == self.roof or not self._ours(f):
                continue
            c = f.calc_center_median()
            if f.normal.z > 0.9 and c.z > 1.2 and c.z < self.sole + 0.9 and f.calc_area() > 1.0:
                for l in f.loops:
                    was = l[self.col]
                    l[self.col] = (was[0], 0.30, was[2], was[3])
            elif abs(f.normal.z) < 0.25 and (c - self.at).dot(f.normal) > 0 and f.calc_area() > 1.2 and max(v.co.z for v in f.verts) > self.sole - 0.8:
                walls.append(f)
        if not walls:
            return
        if self.lod == 0:
            for f in walls:
                slot = self._slot(f)
                q = [v.co - f.normal * 0.14 for v in f.verts][::-1]
                self.p.paint([self.bm.faces.new([self.bm.verts.new(v) for v in q])], slot, 0.42)
        for x0, y0, x1, y1 in self.floor:
            self.p.quad((x0, y0, 0.06), (x1, y0, 0.06), (x1, y1, 0.06), (x0, y1, 0.06), "soil", 0.4)

    # --- What it is left with -----------------------------------------------------------

    @staticmethod
    def _axes(n):
        if n.z > 0.97:
            return Vector((0, -1, 0)), Vector((1, 0, 0))
        d = Vector((n.x * n.z, n.y * n.z, -(n.x * n.x + n.y * n.y))).normalized()
        return d, n.cross(d).normalized()

    # Lines through the lost covering, every `gap` across `over`, running along `run`: [start, end, normal].
    def _lines(self, down, gap, first):
        found = {}
        for pts, n in self.pieces:
            d, a = self._axes(n)
            run, over = (d, a) if down else (a, d)
            plane = (round(n.x, 1), round(n.y, 1), round(pts[0].dot(n) * 2.0))
            s = [q.dot(over) for q in pts]
            for k in range(math.ceil((min(s) - first) / gap), math.floor((max(s) - first) / gap) + 1):
                at = first + k * gap
                ends = []
                for i, q in enumerate(pts):
                    w = pts[(i + 1) % len(pts)]
                    u, v = q.dot(over) - at, w.dot(over) - at
                    if (u < 0) != (v < 0):
                        ends.append(q.lerp(w, u / (u - v)))
                if len(ends) < 2:
                    continue
                ends.sort(key=lambda q: q.dot(run))
                was = found.get((plane, k))
                if was:
                    ends = sorted(ends + was[:2], key=lambda q: q.dot(run))
                found[(plane, k)] = [ends[0], ends[-1], n, run]
        return [found[k] for k in sorted(found)]

    def _frame(self, broken):
        rng = random.Random(self.p.seed * 7 + 5)
        p, near = self.p, self.lod == 0
        for a, b, n, run in self._lines(True, 0.62 if near else 1.0, 0.2):
            chance = rng.random()
            tilt = Vector((0, 0, 0))
            a, b = a - run * 0.3 - n * 0.1, b + run * 0.3 - n * 0.1
            if (b - a).length < 0.75:
                continue
            if broken and chance < 0.16:
                continue
            if broken and chance < 0.42:   # snapped, and hanging in
                b = a.lerp(b, rng.uniform(0.4, 0.7))
                tilt = Vector((0, 0, -rng.uniform(0.15, 0.55)))
            p.tube(a, b + tilt, 0.075, 0.065, 4 if near else 3, "timber", 0.92 if not broken else 0.8, cap=False)
        if near:
            for a, b, n, run in self._lines(False, 0.5, 0.1):
                if broken and rng.random() < 0.6 or (b - a).length < 0.5:
                    continue
                p.tube(a - run * 0.1 - n * 0.02, b + run * 0.1 - n * 0.02, 0.035, 0.035, 3, "timber", 0.85, cap=False)

    # New covering over the lowest `share` of the hole (1: all of it), paler than the old.
    def _cover(self, share):
        fresh = "mud" if self.flat and self.mat == 0 else ("reed" if self.covering == "thatch" and self.mat in (0, 1, 2, 17) else "boards")
        d = [q.dot(self.out) for pts, _ in self.pieces for q in pts]
        if not d:
            return
        edge = min(d) + (max(d) - min(d)) * (1.0 - share)
        with self.p.made_of(fresh):
            for pts, n in self.pieces:
                q = _clip([v + n * 0.05 for v in pts], self.out * edge, self.out) if share < 1.0 else [v + n * 0.05 for v in pts]
                if q:
                    self.p.paint([self.bm.faces.new([self.bm.verts.new(v) for v in q])], "thatch", 1.0)
        return fresh

    # The ground under the eave the hole looks out over.
    def _under(self, out_by):
        far = max((v.co - self.at).dot(self.out) for v in self.bm.verts
                  if abs((v.co - self.at).dot(self.along)) < self.radii[0] + 0.4 or v.co.z > self.sole + 0.6 and abs((v.co - self.at).dot(self.along)) < 1.0)
        q = self.at + self.out * (far + out_by)
        return Vector((q.x, q.y, 0.0))

    def _fallen(self):
        rng, p = random.Random(self.p.seed * 7 + 9), self.p
        near = self.lod == 0
        foot = self._under(0.75)
        with self._as_roof():
            for k in range(3 if near else 1):
                q = foot + self.along * rng.uniform(-1.4, 1.4) * (1 if near else 0) + self.out * rng.uniform(-0.2, 0.7)
                r = rng.uniform(0.55, 0.95) * (1.0 if near else 1.3)
                p.stone((q.x, q.y, 0.1), (r, r * 0.7, 0.34 if not self.flat else 0.24), 9 if near else 6, self.covering, rng, floor=0.0, sink=0.06,
                        rot=rng.uniform(0, 3), jitter=0.3)
        for k in range(5 if near else 2):
            q = foot + self.along * rng.uniform(-1.8, 1.8) + self.out * rng.uniform(-0.1, 0.9)
            a = rng.uniform(0, math.pi)
            long = rng.uniform(1.0, 2.6) / 2
            lift = rng.choice((0.0, 0.0, 0.5, 0.8))
            v = Vector((math.cos(a) * long, math.sin(a) * long, 0))
            p.tube(q - v + Vector((0, 0, 0.12)), q + v + Vector((0, 0, 0.16 + lift)), 0.075, 0.06, 4 if near else 3, "timber", 0.72, cap=near)

    def _works(self, fresh):
        rng, p = random.Random(self.p.seed * 7 + 11), self.p
        near = self.lod == 0
        rise = [q for pts, _ in self.pieces for q in pts]
        eave = max(rise, key=lambda q: q.dot(self.out))
        foot, head = self._under(0.5), Vector((eave.x, eave.y, eave.z + 0.5))
        foot += self.along * ((head - foot).dot(self.along))
        lean = (head - foot)
        for s in (-0.24, 0.24):
            p.tube(foot + self.along * s, head + self.along * s, 0.05, 0.045, 4 if near else 3, "timber", 1.0, cap=False)
        n = int(lean.length / 0.42)
        for k in range(1, n) if near else ():
            q = foot + lean * (k / n)
            p.tube(q - self.along * 0.27, q + self.along * 0.27, 0.03, 0.03, 3, "timber", 0.9, cap=False)
        # New poles laid ready, and the covering in bundles.
        at = foot + self.along * (1.9 if rng.random() < 0.5 else -1.9) + self.out * 0.5
        for k in range(5 if near else 2):
            q = at + self.out * (0.19 * (k % 3)) + Vector((0, 0, 0.09 + 0.16 * (k // 3)))
            p.tube(q - self.along * 1.2, q + self.along * 1.2, 0.08, 0.07, 4 if near else 3, "timber", 1.0, cap=near)
        with p.made_of(fresh):
            for k in range(3 if near else 1):
                q = at + self.out * (0.95 + 0.1 * k) + self.along * (0.55 * (k - 1))
                p.box((q.x, q.y, 0.2 + (0.0 if k else 0.02)), (0.48, 0.95, 0.4), "thatch", 1.0, rot_z=math.atan2(self.out.y, self.out.x) + 0.3 * k)

    def put_in(self, state):
        if not self._find():
            return False
        self._open()
        if len(self.pieces) == 0:
            return False
        if state == "torn":
            self._inside()
            self._frame(True)
            self._fallen()
        elif state == "mending":
            self._inside()
            self._frame(False)
            self._works(self._cover(0.45))
        else:
            self._cover(1.0)
            if self.lod == 0:   # poles laid over it, against the next wind
                for a, b, n, run in self._lines(False, 0.8, 0.3):
                    if (b - a).length > 0.7:
                        self.p.tube(a - run * 0.25 + n * 0.1, b + run * 0.25 + n * 0.1, 0.045, 0.045, 3, "timber", 0.85, cap=False)
        return True
