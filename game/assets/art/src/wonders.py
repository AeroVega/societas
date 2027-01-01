# The growths and stones of the legendary biomes (docs/legendary-biomes.md), sculpted in code:
#   blender --background --factory-startup --python game/assets/art/src/wonders.py [-- family ...]
# writes game/assets/art/wonders/<family>.glb, one mesh a variant and LOD, as scenery_assets.gd reads them.
#
# The vertex colour is glasswood.gdshader's: r what it is made of (0 stem, 0.5 twig, 1 pane, or salt),
# g how open to the sky, b how far the wind moves it, a a number of the face's own.
import math
import os
import random
import sys
import zlib

import bmesh
import bpy
from mathutils import Matrix, Vector

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "wonders")
UP = Vector((0.0, 0.0, 1.0))


class Part:
    def __init__(self, seed):
        self.r = random.Random(seed)
        self.verts, self.faces, self.cols = [], [], []

    def face(self, points, made, open_, sway, own):
        at = len(self.verts)
        self.verts += [tuple(p) for p in points]
        self.faces.append(tuple(range(at, at + len(points))))
        self.cols.append([(made, open_, s, own) for s in (sway if isinstance(sway, (list, tuple)) else [sway] * len(points))])

    # A stem along points with a radius at each, its ribs twisting as it rises.
    def stem(self, path, radii, sides, made, sway, twist=0.0):
        own = self.r.random()
        rings = []
        for i, p in enumerate(path):
            way = (path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]).normalized()
            a = way.cross(Vector((0.31, 0.95, 0.0))).normalized()
            b = way.cross(a)
            rings.append([p + (a * math.cos(t) + b * math.sin(t)) * radii[i] * (1.0 if k % 2 or sides < 5 else 0.72)
                          for k in range(sides) for t in [2.0 * math.pi * k / sides + twist * i]])
        high = max(path[-1].z, 0.1)
        for i in range(len(path) - 1):
            for k in range(sides):
                n = (k + 1) % sides
                self.face([rings[i][k], rings[i][n], rings[i + 1][n], rings[i + 1][k]], made, 0.45 + 0.5 * path[i].z / high,
                          [sway * (path[j].z / high) ** 2 for j in (i, i, i + 1, i + 1)], own)

    # One pane: a long thin leaf of glass, folded a little along its midrib, from `at` along `way`.
    def pane(self, at, way, long, wide, open_, sway, fold=0.16, simple=False):
        way = way.normalized()
        side = way.cross(UP)
        side = (side if side.length > 1e-3 else Vector((1.0, 0.0, 0.0))).normalized()
        side = (Matrix.Rotation(self.r.uniform(-0.5, 0.5), 3, way) @ side)
        top = side.cross(way)
        own = self.r.random()
        tip, mid = at + way * long, at + way * long * self.r.uniform(0.42, 0.62) - top * wide * fold
        left, right = mid + side * wide * 0.5 + top * wide * fold * 1.6, mid - side * wide * 0.5 + top * wide * fold * 1.6
        if simple:
            self.face([at, right, tip, left], 1.0, open_, [sway * 0.8, sway, sway * 1.1, sway], own)
            return
        self.face([at, right, tip], 1.0, open_, [sway * 0.8, sway, sway * 1.1], own)
        self.face([at, tip, left], 1.0, open_, [sway * 0.8, sway * 1.1, sway], min(own + 0.03, 1.0))

    def finish(self, name, coll):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(self.verts, [], self.faces)
        attr = mesh.color_attributes.new("Col", 'FLOAT_COLOR', 'CORNER')
        for poly, cols in zip(mesh.polygons, self.cols):
            for li, c in zip(poly.loop_indices, cols):
                attr.data[li].color = c
            poly.use_smooth = False
        ob = bpy.data.objects.new(name, mesh)
        coll.objects.link(ob)
        return ob


def limb(r, start, way, long, steps, rise, wander):
    path, p, w = [start], start.copy(), way.normalized()
    for _ in range(steps):
        w = (w + UP * rise + Vector((r.uniform(-1, 1), r.uniform(-1, 1), 0.0)) * wander).normalized()
        p = p + w * long / steps
        path.append(p.copy())
    return path


# A glasswood: a ribbed stem that forks low into rising limbs like a candlestick's, each limb crowned with
# tiers of panes that open upward to the light, and the oldest tier hanging, chipped, beneath.
def glasswood(tall, forks, tiers, spread, old):
    def build(p, lod):
        r = p.r
        if lod == 2:      # far off: a stem and a few great panes, crossed
            p.stem([Vector((0, 0, 0)), Vector((0, 0, tall * 0.5))], [tall * 0.014, tall * 0.008], 3, 0.0, 0.0)
            for t in range(tiers):
                z = tall * (0.42 + 0.44 * t / max(tiers - 1, 1))
                for k in range(3):
                    a = 2.0 * math.pi * (k / 3.0 + 0.17 * t)
                    out = Vector((math.cos(a), math.sin(a), 0.0))
                    p.pane(Vector((0, 0, z * 0.86)), out * spread * (1.0 - 0.28 * t) + UP * tall * 0.17, spread * (1.12 - 0.2 * t), spread * 0.78, 0.6 + 0.12 * t, 0.2, simple=True)
            return
        sides = 6 if lod == 0 else 4
        fork_z = tall * r.uniform(0.24, 0.32)
        lean = Vector((r.uniform(-0.06, 0.06), r.uniform(-0.06, 0.06), 0.0))
        trunk = [Vector((0, 0, -0.5)), Vector((0, 0, fork_z * 0.35)) + lean * fork_z * 0.3, Vector((0, 0, fork_z)) + lean * fork_z]
        wide = tall * 0.024
        p.stem(trunk, [wide * 1.7, wide * 1.05, wide * 0.92], sides, 0.0, 0.0, 0.18)
        if lod == 0:      # flared feet, where the roots draw the silica up
            for k in range(5):
                a = 2.0 * math.pi * (k + r.random() * 0.5) / 5.0
                out = Vector((math.cos(a), math.sin(a), 0.0))
                p.stem([Vector((0, 0, fork_z * 0.22)) + out * wide * 0.6, out * wide * 2.0 + UP * 0.15, out * wide * 3.6 - UP * 0.4], [wide * 0.4, wide * 0.42, wide * 0.18], 3, 0.0, 0.0)
        for f in range(forks):
            a = 2.0 * math.pi * (f + r.uniform(-0.22, 0.22)) / forks
            out = Vector((math.cos(a), math.sin(a), 0.0))
            reach = tall - fork_z
            up_to = r.uniform(0.76, 1.0) if f else 1.0
            path = limb(r, trunk[-1], out * (0.72 if f else 0.18) + UP, reach * up_to * 0.92, 5 if lod == 0 else 3, 0.30, 0.10)
            n = len(path)
            p.stem(path, [wide * (0.72 - 0.62 * i / (n - 1)) for i in range(n)], 5 if lod == 0 else 3, 0.0, 0.25, 0.25)
            for t in range(tiers):
                along = 0.40 + 0.60 * (t + 1) / tiers
                at_i = along * (n - 1)
                i = min(int(at_i), n - 2)
                at = path[i].lerp(path[i + 1], at_i - i)
                young = t / max(tiers - 1, 1)
                ring = (9 if lod == 0 else 4) + (2 if lod == 0 and t == 0 else 0)
                long = spread * (0.62 - 0.30 * young) * r.uniform(0.85, 1.15)
                for k in range(ring):
                    if old and lod == 0 and r.random() < 0.16:      # a pane it has shed
                        continue
                    b = 2.0 * math.pi * (k + r.uniform(-0.3, 0.3)) / ring + t
                    away = Vector((math.cos(b), math.sin(b), 0.0))
                    lift = 0.18 + 0.95 * young + r.uniform(-0.12, 0.12) - (0.55 if old and t == 0 else 0.0)
                    way = (away + UP * lift).normalized()
                    foot = at + UP * r.uniform(-0.25, 0.25)
                    if lod == 0:
                        p.stem([foot, foot + way * long * 0.34], [wide * 0.13, wide * 0.05], 3, 0.5, 0.5)
                    p.pane(foot + way * long * (0.22 if lod == 0 else 0.0), way, long * (0.92 if lod == 0 else 1.1), long * r.uniform(0.34, 0.50) * (1.0 if lod == 0 else 1.5),
                           0.50 + 0.5 * along * (0.7 + 0.3 * young), 0.35 + 0.65 * young, simple=lod == 1)
    return build


# What a fallen one leaves: a toppled, snapped stem and its panes standing in the ground like slates.
def glassfall(kind):
    def build(p, lod):
        r = p.r
        many = {"stem": 16, "slates": 26, "stump": 12}[kind]
        if kind == "stem":
            for k in range(3 if lod == 0 else 2):
                a = 0.25 * k
                way = Vector((math.cos(a), math.sin(a), 0.03))
                start = Vector((-4.2 + 3.1 * k, 0.4 * k, 0.28))
                p.stem([start, start + way * 1.4, start + way * 2.7], [0.36 - 0.07 * k, 0.33 - 0.07 * k, 0.25 - 0.06 * k], 6 if lod == 0 else 4, 0.0, 0.0, 0.2)
        if kind == "stump":
            p.stem([Vector((0, 0, -0.4)), Vector((0.05, 0, 0.9)), Vector((0.1, 0.04, 1.9))], [0.62, 0.40, 0.30], 6 if lod == 0 else 4, 0.0, 0.0, 0.2)
            for k in range(5):
                a = 2.0 * math.pi * k / 5.0
                p.pane(Vector((0.1 + 0.2 * math.cos(a), 0.2 * math.sin(a), 1.75)), UP + Vector((math.cos(a), math.sin(a), 0)) * 0.25, r.uniform(0.5, 1.3), 0.26, 0.9, 0.0)
        for _ in range(many if lod == 0 else many // 3):
            a, d = r.uniform(0, 2 * math.pi), 3.6 * math.sqrt(r.random())
            at = Vector((math.cos(a) * d * (1.5 if kind == "stem" else 1.0), math.sin(a) * d, -0.12))
            way = Vector((r.uniform(-0.8, 0.8), r.uniform(-0.8, 0.8), r.uniform(0.25, 1.1)))
            p.pane(at, way, r.uniform(0.5, 1.7), r.uniform(0.28, 0.66), r.uniform(0.6, 0.9), 0.0, simple=lod == 1)
        if lod == 2:
            return
    return build


# A lump of salt: a ring of points raised to a rough top.
def lump(p, at, wide, tall, sides, rings, rough, made):
    r = p.r
    own = r.random()
    last = None
    for i in range(rings + 1):
        t = i / rings
        size = wide * (1.0 - t) ** 0.62 if i < rings else wide * 0.10
        ring = [at + Vector((math.cos(2 * math.pi * k / sides + 0.3 * i) * size * (1.0 + r.uniform(-rough, rough)),
                             math.sin(2 * math.pi * k / sides + 0.3 * i) * size * (1.0 + r.uniform(-rough, rough)), tall * t - 0.12)) for k in range(sides)]
        if last:
            for k in range(sides):
                n = (k + 1) % sides
                p.face([last[k], last[n], ring[n], ring[k]], made, 0.55 + 0.45 * t, 0.0, own)
        last = ring
    p.face(last, made, 1.0, 0.0, own)


# Salt: the plates a drying crust thrusts up against each other, the chimneys brine springs build, and a bush
# the old shore left, grown over with crystals.
def salt(kind):
    def build(p, lod):
        r = p.r
        fine = lod == 0
        if kind == "thrust":
            n = 15 if fine else 6      # one crooked ridge: along it one side's plates ride over the other's
            crest, foot, y = [], {-1.0: [], 1.0: []}, 0.0
            for k in range(n + 1):
                t = k / n * 2.0 - 1.0
                y += r.uniform(-0.32, 0.32)
                h = (1.0 - abs(t) ** 2.5) * r.uniform(0.16, 0.62) - 0.03
                x = t * 5.2 + r.uniform(-0.16, 0.16)
                crest.append(Vector((x, y, h)))
                for s in (-1.0, 1.0):
                    foot[s].append(Vector((x + r.uniform(-0.2, 0.2), y + s * (0.30 + 1.1 * max(h, 0.0) * r.uniform(0.7, 1.4)), -0.06)))
            for k in range(n):
                over = 1.0 if math.sin(k * 0.9 + 1.0) > 0 else -1.0
                for s in (-1.0, 1.0):
                    a, b, own = foot[s][k], foot[s][k + 1], r.random()
                    c, e = crest[k + 1].copy(), crest[k].copy()
                    if s == over:                 # it stands a little proud of the crest, broken off unevenly
                        c += (c - b) * r.uniform(0.05, 0.38) + UP * 0.02
                        e += (e - a) * r.uniform(0.05, 0.38) + UP * 0.02
                    out = (b - a).cross(c - a).normalized() * s * 0.05
                    p.face([a, b, c, e] if s > 0 else [b, a, e, c], 1.0, 0.92, 0.0, own)
                    if s == over:
                        p.face([e, c, c - out - UP * 0.07, e - out - UP * 0.07], 1.0, 0.55, 0.0, own)
        elif kind == "chimney":
            for k in range(4 if fine else 2):
                a = r.uniform(0, 2 * math.pi)
                d = 0.0 if k == 0 else r.uniform(0.9, 2.2)
                h = r.uniform(2.2, 3.1) if k == 0 else r.uniform(0.5, 1.5)
                lump(p, Vector((math.cos(a) * d, math.sin(a) * d, 0.0)), h * 0.42, h, 9 if fine else 5, 7 if fine else 3, 0.14, 1.0)
            lump(p, Vector((0, 0, -0.05)), 3.2, 0.42, 12 if fine else 6, 2, 0.12, 0.5)
        else:
            for k in range(9 if fine else 4):
                a = 2.0 * math.pi * (k + r.uniform(-0.3, 0.3)) / (9 if fine else 4)
                path = limb(r, Vector((0, 0, -0.1)), Vector((math.cos(a), math.sin(a), 0.75)), r.uniform(1.1, 1.9), 4 if fine else 2, 0.05, 0.28)
                p.stem(path, [0.10 - 0.07 * i / (len(path) - 1) for i in range(len(path))], 4 if fine else 3, 1.0, 0.0)
                if fine:
                    for i in range(1, len(path)):
                        for _ in range(2):
                            p.pane(path[i], Vector((r.uniform(-1, 1), r.uniform(-1, 1), r.uniform(0.1, 1.0))), r.uniform(0.12, 0.34), 0.10, 1.0, 0.0)
            lump(p, Vector((0, 0, 0)), 0.8, 0.30, 7 if fine else 5, 2, 0.2, 1.0)
    return build


FAMILIES = {
    "tree_glasswood": ([("young", glasswood(8.0, 2, 3, 3.6, False)), ("mature", glasswood(16.0, 4, 4, 5.6, False)), ("old", glasswood(21.0, 6, 4, 7.4, True))], (0, 1, 2)),
    "glassfall": ([("stem", glassfall("stem")), ("slates", glassfall("slates")), ("stump", glassfall("stump"))], (0, 1, 2)),
    "saltform": ([("thrust", salt("thrust")), ("chimney", salt("chimney")), ("bush", salt("bush"))], (0, 1, 2)),
}


def build(name):
    bpy.ops.wm.read_homefile(use_empty=True)
    coll = bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(coll)
    variants, lods = FAMILIES[name]
    for vname, fn in variants:
        for lod in lods:
            p = Part(zlib.crc32(("%s/%s/%d" % (name, vname, 0 if lod < 2 else 2)).encode()) & 0xFFFF)
            fn(p, lod)
            tag = "CARD" if lod == 2 else "LOD%d" % lod
            ob = p.finish("%s_%s_%s" % (name, vname, tag), coll)
            size = ob.dimensions
            print("BUILT %s: %d triangles, %.1f x %.1f x %.1f m" % (ob.name, sum(len(f.vertices) - 2 for f in ob.data.polygons), size.x, size.y, size.z))
    bpy.ops.object.select_all(action='DESELECT')
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, name + ".glb"), export_format='GLB', export_yup=True, export_apply=True,
                              export_materials='NONE', export_vertex_color='NAME', export_vertex_color_name="Col",
                              export_all_vertex_colors=False, export_normals=True, export_texcoords=False, export_animations=False, export_extras=False)


if __name__ == "__main__":
    names = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    for n in names or FAMILIES:
        build(n)
