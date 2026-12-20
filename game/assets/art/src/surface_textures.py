# Close-range surface detail for the ground and the models: twenty seamless
# materials built in Blender and rendered straight down into texture arrays.
#
#   blender --background --factory-startup --python game/assets/art/src/surface_textures.py
#   blender ... --python surface_textures.py -- grass gravel     (rebuild some layers, keep the rest)
#
# From a live Blender (the MCP add-on), without touching the open scene:
#
#   import sys; sys.path.insert(0, r"<repo>/game/assets/art/src")
#   import surface_textures; surface_textures.build(["grass"])
#
# Each layer is a tile `period` metres square. Grass blades, pebbles, leaves,
# twigs and straw are real geometry; soil, rock, plaster, weave and the like
# are procedural shading whose noise runs on a 4D torus, so every layer repeats
# without a seam. Elements near an edge are repeated across it for the same
# reason. One orthographic camera looks down on the tile, and five emission
# renders read out its albedo, shading normal, height, ambient occlusion and
# roughness (Cycles, linear EXR).
#
# Output (game/assets/textures/):
#   surface_albedo.png  RGB the albedo divided by the layer's mean and halved (0.5 means the colour the
#                       game already paints), A height 0..1. Linear data, not sRGB.
#   surface_normal.png  RG tangent normal (x east, y north) * 0.5 + 0.5, B ambient occlusion over its
#                       mean, halved like the colour, A roughness.
#   surface_layers.json the layers in order with their period and mean colour.
# Both PNGs stack the layers vertically, LAYER_SIZE pixels each; Godot imports
# them as Texture2DArray. The order is the shaders' (surface_detail.gdshaderinc).
import json
import math
import os
import random
import struct
import sys
import zlib

import bpy
import bmesh
import numpy as np
from mathutils import Matrix, Vector, noise as mnoise

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "textures"))
WORK = os.path.join(OUT, ".work")
LAYER_SIZE = 512
SCENE = "SurfaceBake"
MODES = ("albedo", "normal", "height", "ao", "rough")
TAU = 2.0 * math.pi


# --- Node helpers ---------------------------------------------------------------------------

class Graph:
    """A material's node tree with small arithmetic helpers that accept numbers or sockets."""

    def __init__(self, mat):
        mat.use_nodes = True
        self.tree = mat.node_tree
        self.tree.nodes.clear()
        self.nodes = self.tree.nodes
        self.links = self.tree.links

    def node(self, kind, inputs=None, out=None, **props):
        n = self.nodes.new(kind)
        for k, v in props.items():
            setattr(n, k, v)
        for key, val in (inputs or {}).items():
            sock = n.inputs[key]
            if isinstance(val, bpy.types.NodeSocket):
                self.links.new(val, sock)
            else:
                sock.default_value = val
        if out is None:
            return n
        return n.outputs[out]

    def m(self, op, a, b=0.0, c=0.0):
        return self.node("ShaderNodeMath", {0: a, 1: b, 2: c}, 0, operation=op)

    def add(self, a, b): return self.m("ADD", a, b)
    def sub(self, a, b): return self.m("SUBTRACT", a, b)
    def mul(self, a, b): return self.m("MULTIPLY", a, b)
    def mad(self, a, b, c): return self.m("MULTIPLY_ADD", a, b, c)
    def sin(self, a): return self.m("SINE", a)
    def cos(self, a): return self.m("COSINE", a)
    def fract(self, a): return self.m("FRACT", a)
    def floor(self, a): return self.m("FLOOR", a)
    def absv(self, a): return self.m("ABSOLUTE", a)
    def mn(self, a, b): return self.m("MINIMUM", a, b)
    def mx(self, a, b): return self.m("MAXIMUM", a, b)
    def pw(self, a, b): return self.m("POWER", a, b)

    def smooth(self, lo, hi, x):
        return self.node("ShaderNodeMapRange", {"Value": x, "From Min": lo, "From Max": hi,
                                                 "To Min": 0.0, "To Max": 1.0}, "Result",
                         interpolation_type="SMOOTHSTEP", clamp=True)

    def vec(self, x, y, z):
        return self.node("ShaderNodeCombineXYZ", {0: x, 1: y, 2: z}, 0)

    def xyz(self, v):
        n = self.node("ShaderNodeSeparateXYZ", {0: v})
        return n.outputs[0], n.outputs[1], n.outputs[2]

    def vm(self, op, a, b=None, scale=None):
        ins = {0: a}
        if b is not None:
            ins[1] = b
        if scale is not None:
            ins["Scale"] = scale
        return self.node("ShaderNodeVectorMath", ins, 0, operation=op)

    def ramp(self, fac, stops):
        n = self.node("ShaderNodeValToRGB", {"Fac": fac})
        els = n.color_ramp.elements
        while len(els) > 2:
            els.remove(els[-1])
        for i, (pos, col) in enumerate(stops):
            e = els[i] if i < 2 else els.new(pos)
            e.position = pos
            e.color = (*col, 1.0)
        return n.outputs["Color"]

    def mixc(self, fac, a, b):
        # a + (b - a) * fac, on colours as vectors.
        d = self.vm("SUBTRACT", b, a)
        return self.vm("ADD", a, self.vm("SCALE", d, scale=fac))

    def position(self):
        return self.node("ShaderNodeNewGeometry").outputs["Position"]

    def torus(self, period, kx=1.0, ky=1.0, seed=0):
        """A 4D point for the tile's (x, y) that wraps every `period` metres. One unit of 4D distance is
        a metre of ground, stretched kx times across x and ky times across y (features elongate
        along the axis with the smaller factor). `seed` moves the torus to another part of the noise."""
        x, y, _ = self.xyz(self.position())
        a = self.mul(x, TAU / period)
        b = self.mul(y, TAU / period)
        rx = kx * period / TAU
        ry = ky * period / TAU
        rnd = random.Random(seed * 7919 + 13)
        o = [rnd.uniform(-90.0, 90.0) for _ in range(4)]
        v = self.vec(self.mad(self.cos(a), rx, o[0]), self.mad(self.sin(a), rx, o[1]), self.mad(self.cos(b), ry, o[2]))
        w = self.mad(self.sin(b), ry, o[3])
        return v, w

    def noise(self, t, scale, detail=4.0, rough=0.5, kind="FBM", distortion=0.0, out="Fac"):
        v, w = t
        return self.node("ShaderNodeTexNoise", {"Vector": v, "W": w, "Scale": scale, "Detail": detail,
                                                 "Roughness": rough, "Distortion": distortion}, out,
                         noise_dimensions="4D", noise_type=kind)

    def voronoi(self, t, scale, feature="F1", out="Distance", rand=1.0, smooth=0.0, metric="EUCLIDEAN"):
        v, w = t
        ins = {"Vector": v, "W": w, "Scale": scale, "Randomness": rand}
        if feature == "SMOOTH_F1":
            ins["Smoothness"] = smooth
        return self.node("ShaderNodeTexVoronoi", ins, out, voronoi_dimensions="4D", feature=feature,
                         distance=metric)

    def attr(self, name, out="Color"):
        return self.node("ShaderNodeAttribute", None, out, attribute_name=name)

    def finish(self, albedo, rough, height=None, ao_distance=0.05):
        """The five read-outs, chosen by the MODE value node (set per render).
        `height` is a bump height in metres above the geometry (None: flat shading)."""
        geo = self.node("ShaderNodeNewGeometry")
        normal = geo.outputs["Normal"]
        z = self.xyz(geo.outputs["Position"])[2]
        if height is not None:
            normal = self.node("ShaderNodeBump", {"Strength": 1.0, "Distance": 1.0, "Height": height}, "Normal")
            z = self.add(z, height)
        ao = self.node("ShaderNodeAmbientOcclusion", {"Distance": ao_distance, "Normal": normal}, "AO",
                       samples=16)
        mode = self.node("ShaderNodeValue", None, None)
        mode.name = mode.label = "MODE"
        choices = [
            albedo,
            self.node("ShaderNodeVectorMath", {0: normal, 1: (0.5, 0.5, 0.5), 2: (0.5, 0.5, 0.5)}, 0,
                      operation="MULTIPLY_ADD"),
            self.vec(z, z, z),
            self.vec(ao, ao, ao),
            self.vec(rough, rough, rough),
        ]
        total = None
        for i, c in enumerate(choices):
            pick = self.m("COMPARE", mode.outputs[0], float(i), 0.25)
            term = self.vm("SCALE", c, scale=pick)
            total = term if total is None else self.vm("ADD", total, term)
        em = self.node("ShaderNodeEmission", {"Color": total, "Strength": 1.0})
        out = self.node("ShaderNodeOutputMaterial")
        self.links.new(em.outputs[0], out.inputs["Surface"])


# --- Geometry helpers -----------------------------------------------------------------------

class Scatter:
    """One mesh of small elements with a per-corner colour (rgb, alpha = roughness)."""

    def __init__(self, period):
        self.period = period
        self.bm = bmesh.new()
        self.col = self.bm.loops.layers.float_color.new("Col")

    def _paint(self, faces, colour, rough):
        c = (*colour, rough)
        for f in faces:
            for loop in f.loops:
                loop[self.col] = c

    def _place(self, radius, xy, make):
        """Calls make(dx, dy) for the element and for its copies across any edge it overlaps."""
        P = self.period
        for dx in (-P, 0.0, P):
            for dy in (-P, 0.0, P):
                x, y = xy[0] + dx, xy[1] + dy
                if -radius <= x <= P + radius and -radius <= y <= P + radius:
                    make(dx, dy)

    def _transform(self, verts, mat):
        bmesh.ops.transform(self.bm, matrix=mat, verts=verts)

    def pebble(self, xy, r, squash, colour, rough, rng, lumpy=0.18, sink=0.35, subdiv=2):
        rot = rng.uniform(0, TAU)
        tilt = rng.uniform(-0.25, 0.25)
        sx, sy = rng.uniform(0.8, 1.25), rng.uniform(0.75, 1.1)
        seed = Vector((rng.uniform(0, 50), rng.uniform(0, 50), rng.uniform(0, 50)))

        def make(dx, dy):
            res = bmesh.ops.create_icosphere(self.bm, subdivisions=subdiv, radius=1.0)
            verts = res["verts"]
            for v in verts:
                d = v.co.normalized()
                v.co = d * (1.0 + lumpy * (mnoise.noise(d * 1.7 + seed)))
            m = (Matrix.Translation((xy[0] + dx, xy[1] + dy, r * squash * (1.0 - 2.0 * sink)))
                 @ Matrix.Rotation(rot, 4, "Z") @ Matrix.Rotation(tilt, 4, "X")
                 @ Matrix.Diagonal((r * sx, r * sy, r * squash, 1.0)))
            self._transform(verts, m)
            faces = {f for v in verts for f in v.link_faces}
            for f in faces:
                f.smooth = True
            self._paint(faces, colour, rough)

        self._place(r * 1.4, xy, make)

    def blade(self, xy, h, w, lean, colour, rough, rng, segs=4, droop=0.0):
        ang = rng.uniform(0, TAU)
        d = Vector((math.cos(ang), math.sin(ang), 0.0))
        side = Vector((-d.y, d.x, 0.0))
        twist = rng.uniform(-0.6, 0.6)

        def make(dx, dy):
            base = Vector((xy[0] + dx, xy[1] + dy, 0.0))
            verts = []
            for i in range(segs + 1):
                t = i / segs
                # Rises, then bends over along d (more at the tip); droop pulls the tip back down.
                p = base + d * (lean * h * t ** 1.5) + Vector((0, 0, h * t * (1.0 - droop * t * t)))
                half = 0.5 * w * (1.0 - t) ** 0.8
                s = (side * math.cos(twist * t) + Vector((0, 0, 1)) * math.sin(twist * t) * 0.2).normalized()
                if i < segs:
                    verts.append((self.bm.verts.new(p - s * half), self.bm.verts.new(p + s * half)))
                else:
                    verts.append((self.bm.verts.new(p),))
            faces = []
            for i in range(segs - 1):
                a, b = verts[i]
                c, e = verts[i + 1]
                faces.append(self.bm.faces.new((a, b, e, c)))
            a, b = verts[segs - 1]
            faces.append(self.bm.faces.new((a, b, verts[segs][0])))
            self._paint(faces, colour, rough)

        self._place(h * (1.0 + lean), xy, make)

    def leaf(self, xy, z, length, width, ang, colour, rough, rng, cup=0.25, tilt=0.3, points=10, stalk=True):
        tx, ty = rng.uniform(-tilt, tilt), rng.uniform(-tilt, tilt)
        curl = rng.uniform(-0.3, 0.3)

        def make(dx, dy):
            verts = [self.bm.verts.new((0.0, 0.0, cup * width * 0.3))]
            for i in range(points):
                a = TAU * i / points
                # A pointed oval: narrower toward the tip (+x).
                x = math.cos(a) * length * 0.5
                y = math.sin(a) * width * 0.5 * (1.0 - 0.35 * max(0.0, math.cos(a)) ** 2)
                zz = cup * width * (0.3 - 0.6 * (y / (width * 0.5 + 1e-6)) ** 2) + curl * (x / length) ** 2 * length * 0.3
                verts.append(self.bm.verts.new((x + length * 0.5, y, zz)))
            faces = [self.bm.faces.new((verts[0], verts[1 + i], verts[1 + (i + 1) % points])) for i in range(points)]
            m = (Matrix.Translation((xy[0] + dx, xy[1] + dy, z)) @ Matrix.Rotation(ang, 4, "Z")
                 @ Matrix.Rotation(tx, 4, "X") @ Matrix.Rotation(ty, 4, "Y"))
            self._transform(verts, m)
            for f in faces:
                f.smooth = True
            self._paint(faces, colour, rough)

        self._place(length * 1.2, xy, make)

    def stick(self, a, b, r0, r1, colour, rough, sides=5):
        a, b = Vector(a), Vector(b)
        axis = b - a
        L = axis.length
        if L < 1e-5:
            return
        mid = (a + b) * 0.5

        def make(dx, dy):
            res = bmesh.ops.create_cone(self.bm, cap_ends=True, cap_tris=False, segments=sides,
                                        radius1=r0, radius2=r1, depth=L)
            verts = res["verts"]
            rot = axis.normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
            self._transform(verts, Matrix.Translation(mid + Vector((dx, dy, 0.0))) @ rot)
            faces = {f for v in verts for f in v.link_faces}
            for f in faces:
                f.smooth = True
            self._paint(faces, colour, rough)

        reach = max(abs(axis.x), abs(axis.y)) * 0.5 + r0
        self._place(reach, (mid.x, mid.y), make)

    def to_object(self, scene, name, mat):
        me = bpy.data.meshes.new(name)
        self.bm.to_mesh(me)
        self.bm.free()
        me.materials.append(mat)
        ob = bpy.data.objects.new(name, me)
        scene.collection.objects.link(ob)
        return ob


def jitter(rng, colour, amount):
    k = rng.uniform(1.0 - amount, 1.0 + amount)
    return tuple(max(0.0, min(1.0, c * k * rng.uniform(0.95, 1.05))) for c in colour)


def pick(rng, palette):
    return palette[rng.randrange(len(palette))]


def element_material(name, bump=0.0, bump_scale=200.0, ao=0.02):
    """Albedo and roughness from the elements' corner colour; a little grain over it."""
    mat = bpy.data.materials.new(name)
    g = Graph(mat)
    col = g.attr("Col", "Color")
    rough = g.attr("Col", "Alpha")
    pos = g.position()
    fine = g.node("ShaderNodeTexNoise", {"Vector": pos, "Scale": bump_scale, "Detail": 3.0}, "Fac")
    albedo = g.vm("SCALE", col, scale=g.mad(fine, 0.3, 0.85))
    height = g.mul(g.sub(fine, 0.5), bump) if bump > 0.0 else None
    g.finish(albedo, rough, height, ao)
    return mat


def ground_material(name, build):
    """`build(g)` returns (albedo socket, roughness, height in metres or None, ao distance)."""
    mat = bpy.data.materials.new(name)
    g = Graph(mat)
    albedo, rough, height, ao = build(g)
    g.finish(albedo, rough, height, ao)
    return mat


def ground_plane(scene, period, mat, name="ground"):
    me = bpy.data.meshes.new(name)
    m = 0.02 * period
    me.from_pydata([(-m, -m, 0), (period + m, -m, 0), (period + m, period + m, 0), (-m, period + m, 0)],
                   [], [(0, 1, 2, 3)])
    me.materials.append(mat)
    ob = bpy.data.objects.new(name, me)
    scene.collection.objects.link(ob)
    return ob


def tile_noise_value(period, x, y, scale, seed):
    """mathutils noise on the same 4D-torus idea, for placing elements (python side, 3D + mix)."""
    a, b = TAU * x / period, TAU * y / period
    r = period / TAU
    p = Vector((r * math.cos(a), r * math.sin(a), r * math.cos(b)))
    q = r * math.sin(b)
    return 0.5 + 0.5 * mnoise.noise(Vector((p.x, p.y, p.z + q * 0.7071)) * scale + Vector((seed, seed * 0.3, 0)))


# --- The layers -------------------------------------------------------------------------------
# Each builder fills the scene for a tile `period` metres across and returns the AO distance hint.

def soil_shading(g, period, base=(0.20, 0.14, 0.09), dark=(0.11, 0.075, 0.05), seed=0, bump=0.004, grain=60.0):
    t = g.torus(period, seed=seed)
    broad = g.noise(t, 1.6, 5.0, 0.55)
    patch = g.noise(g.torus(period, seed=seed + 50), 4.0, 3.0, 0.5)
    crumbs = g.voronoi(t, grain, "F1", "Distance")
    fine = g.noise(t, 140.0, 3.0, 0.6)
    col = g.ramp(g.add(g.add(g.mul(broad, 0.45), g.mul(patch, 0.45)), g.mul(fine, 0.2)), [(0.3, dark), (0.72, base)])
    h = g.add(g.mul(g.sub(1.0, crumbs), bump), g.mul(broad, bump * 1.5))
    return col, h


def build_dry_grass(scene, P, rng):
    mat = ground_material("dry_soil", lambda g: (soil_shading(g, P, (0.40, 0.31, 0.20), (0.27, 0.20, 0.13), 4)[0],
                                                0.95, soil_shading(g, P, seed=4)[1], 0.05))
    ground_plane(scene, P, mat)
    s = Scatter(P)
    straw = [(0.62, 0.53, 0.32), (0.55, 0.47, 0.28), (0.48, 0.45, 0.30), (0.40, 0.38, 0.22), (0.66, 0.58, 0.38)]
    for _ in range(170):
        cx, cy = rng.uniform(0, P), rng.uniform(0, P)
        base = pick(rng, straw)
        for _ in range(rng.randint(14, 34)):
            r = abs(rng.gauss(0.0, 0.025))
            a = rng.uniform(0, TAU)
            s.blade((cx + r * math.cos(a), cy + r * math.sin(a)), rng.uniform(0.06, 0.16), rng.uniform(0.003, 0.005),
                    rng.uniform(0.5, 1.4), jitter(rng, base, 0.18), 0.85, rng, droop=0.3)
    for _ in range(1300):   # loose dry stems lying flat
        x, y = rng.uniform(0, P), rng.uniform(0, P)
        a = rng.uniform(0, TAU)
        L = rng.uniform(0.03, 0.09)
        s.stick((x, y, 0.002), (x + L * math.cos(a), y + L * math.sin(a), 0.004), 0.0012, 0.0008,
                jitter(rng, pick(rng, straw), 0.2), 0.9, sides=4)
    for _ in range(260):
        x, y = rng.uniform(0, P), rng.uniform(0, P)
        s.pebble((x, y), rng.uniform(0.004, 0.016), 0.55, jitter(rng, (0.50, 0.45, 0.38), 0.2), 0.8, rng, subdiv=1)
    s.to_object(scene, "tufts", element_material("dry_blade"))
    return 0.04


def build_soil(scene, P, rng):
    mat = ground_material("loam", lambda g: (soil_shading(g, P, (0.27, 0.19, 0.12), (0.14, 0.10, 0.065), 7)[0],
                                            0.95, soil_shading(g, P, seed=7, bump=0.006)[1], 0.05))
    ground_plane(scene, P, mat)
    s = Scatter(P)
    for _ in range(1400):   # clods: flat, broken crumbs of the same earth
        x, y = rng.uniform(0, P), rng.uniform(0, P)
        s.pebble((x, y), rng.uniform(0.006, 0.03), rng.uniform(0.25, 0.4), jitter(rng, (0.26, 0.19, 0.12), 0.18), 0.95,
                 rng, lumpy=0.5, sink=0.45, subdiv=2)
    for _ in range(160):    # stones
        x, y = rng.uniform(0, P), rng.uniform(0, P)
        s.pebble((x, y), rng.uniform(0.006, 0.02), 0.6, jitter(rng, pick(rng, [(0.36, 0.33, 0.30), (0.40, 0.35, 0.29)]), 0.2), 0.7, rng)
    for _ in range(90):     # rootlets and straw
        x, y = rng.uniform(0, P), rng.uniform(0, P)
        a = rng.uniform(0, TAU)
        L = rng.uniform(0.02, 0.07)
        s.stick((x, y, 0.004), (x + L * math.cos(a), y + L * math.sin(a), 0.006), 0.0015, 0.001,
                jitter(rng, (0.55, 0.46, 0.30), 0.2), 0.9, sides=4)
    s.to_object(scene, "clods", element_material("clod", bump=0.002, bump_scale=300.0))
    return 0.05


def build_sand(scene, P, rng):
    def shade(g):
        t = g.torus(P, seed=11)
        grains = g.voronoi(t, 420.0, "F1", "Color")
        fine = g.noise(t, 300.0, 2.0, 0.5)
        broad = g.noise(t, 0.9, 4.0, 0.5)
        warp = g.noise(g.torus(P, seed=12), 1.3, 3.0, 0.5)
        x, y, _ = g.xyz(g.position())
        # Ripples along an integer direction so they repeat with the tile: 13 by 5 waves per tile.
        phase = g.add(g.mul(g.add(g.mul(x, 13.0), g.mul(y, 5.0)), TAU / P), g.mul(warp, 9.0))
        crest = g.sin(phase)
        calm = g.smooth(0.35, 0.65, g.noise(g.torus(P, seed=13), 0.8, 2.0, 0.5))   # patches of flat sand
        ripple = g.mul(g.pw(g.mad(crest, 0.5, 0.5), 1.6), g.mul(calm, 0.009))
        base = g.ramp(broad, [(0.3, (0.62, 0.52, 0.36)), (0.7, (0.72, 0.62, 0.45))])
        speck = g.ramp(g.xyz(grains)[0], [(0.0, (0.55, 0.50, 0.44)), (0.5, (0.86, 0.80, 0.68)), (0.92, (0.80, 0.70, 0.52)),
                                          (0.96, (0.30, 0.27, 0.24))])
        col = g.mixc(0.45, base, speck)
        col = g.vm("SCALE", col, scale=g.mad(g.mul(crest, calm), 0.05, 0.98))
        h = g.add(ripple, g.mul(fine, 0.0012))
        return col, 0.95, h, 0.04
    ground_plane(scene, P, ground_material("sand", shade))
    s = Scatter(P)
    for _ in range(70):
        x, y = rng.uniform(0, P), rng.uniform(0, P)
        s.pebble((x, y), rng.uniform(0.004, 0.012), 0.5, jitter(rng, pick(rng, [(0.86, 0.82, 0.74), (0.48, 0.42, 0.36)]), 0.15), 0.6, rng, subdiv=1)
    s.to_object(scene, "shells", element_material("shell"))
    return 0.04


def build_rock(scene, P, rng):
    def shade(g):
        t = g.torus(P, seed=21)
        # Faces: broken blocks of slightly different tone and tilt, weathered by ridged noise; a few
        # open joints between some of them; lichen on the tops.
        facet = g.voronoi(t, 1.1, "F1", "Color")
        fr, fg, fb = g.xyz(facet)
        edge = g.voronoi(t, 1.1, "DISTANCE_TO_EDGE")
        joint_on = g.smooth(0.45, 0.6, g.noise(g.torus(P, seed=22), 1.2, 2.0))
        joint = g.sub(1.0, g.mul(g.sub(1.0, g.smooth(0.0, 0.025, edge)), joint_on))
        x, y, _ = g.xyz(g.position())
        tilt = g.add(g.mul(g.sub(fr, 0.5), g.m("SINE", g.mul(x, TAU / P))), g.mul(g.sub(fg, 0.5), g.m("COSINE", g.mul(y, TAU / P))))
        weather = g.noise(t, 3.0, 8.0, 0.62, "RIDGED_MULTIFRACTAL")
        fine = g.noise(t, 45.0, 4.0, 0.6)
        lichen = g.noise(g.torus(P, seed=23), 5.0, 4.0, 0.6)
        tone = g.add(g.mul(fb, 0.16), g.add(g.mul(weather, 0.56), g.mul(fine, 0.28)))
        base = g.ramp(tone, [(0.2, (0.28, 0.27, 0.25)), (0.5, (0.43, 0.41, 0.38)), (0.85, (0.58, 0.55, 0.50))])
        col = g.vm("SCALE", base, scale=g.mad(joint, 0.6, 0.4))
        spots = g.mul(g.smooth(0.6, 0.66, lichen), g.smooth(0.3, 0.7, weather))
        col = g.mixc(g.mul(spots, 0.75), col, g.ramp(fine, [(0.3, (0.55, 0.58, 0.40)), (0.7, (0.74, 0.64, 0.34))]))
        h = g.add(g.add(g.mul(weather, 0.07), g.mul(fine, 0.005)), g.add(g.mul(joint, 0.03), g.mul(tilt, 0.02)))
        rough = g.mad(spots, 0.1, 0.8)
        return col, rough, h, 0.12
    ground_plane(scene, P, ground_material("rock", shade))
    s = Scatter(P)
    for _ in range(60):     # loose chips
        x, y = rng.uniform(0, P), rng.uniform(0, P)
        s.pebble((x, y), rng.uniform(0.01, 0.04), 0.4, jitter(rng, (0.42, 0.40, 0.37), 0.2), 0.8, rng, lumpy=0.4)
    s.to_object(scene, "chips", element_material("chip"))
    return 0.12


def build_gravel(scene, P, rng):
    def shade(g):
        t = g.torus(P, seed=31)
        return g.ramp(g.noise(t, 30.0, 3.0), [(0.3, (0.18, 0.17, 0.16)), (0.7, (0.26, 0.24, 0.21))]), 0.9, None, 0.02
    ground_plane(scene, P, ground_material("grit", shade))
    s = Scatter(P)
    stones = [(0.52, 0.50, 0.47), (0.42, 0.40, 0.38), (0.60, 0.56, 0.50), (0.48, 0.40, 0.32), (0.34, 0.33, 0.33),
              (0.66, 0.62, 0.56), (0.55, 0.46, 0.36)]
    for layer, count, lo, hi in ((0, 650, 0.010, 0.030), (1, 900, 0.006, 0.018), (2, 500, 0.003, 0.008)):
        for _ in range(count):
            x, y = rng.uniform(0, P), rng.uniform(0, P)
            s.pebble((x, y), rng.uniform(lo, hi), rng.uniform(0.45, 0.7), jitter(rng, pick(rng, stones), 0.15),
                     rng.uniform(0.45, 0.75), rng, lumpy=0.12, sink=0.3 + 0.1 * layer)
    s.to_object(scene, "pebbles", element_material("pebble", bump=0.0006, bump_scale=600.0))
    return 0.02


def build_mud(scene, P, rng):
    def shade(g):
        t = g.torus(P, seed=41)
        cells = g.voronoi(t, 2.6, "DISTANCE_TO_EDGE")
        small = g.voronoi(g.torus(P, seed=42), 9.0, "DISTANCE_TO_EDGE")
        wet = g.noise(g.torus(P, seed=43), 0.7, 3.0, 0.5)
        fine = g.noise(t, 90.0, 3.0, 0.5)
        crack = g.mul(g.smooth(0.0, 0.025, cells), g.mad(g.smooth(0.0, 0.01, small), 0.5, 0.5))
        silt = g.smooth(0.62, 0.76, wet)   # smooth wet silt where it is low and wet
        crack = g.add(crack, g.mul(g.sub(1.0, crack), silt))
        curl = g.smooth(0.0, 0.12, cells)
        base = g.ramp(g.add(g.mul(wet, 0.6), g.mul(fine, 0.3)), [(0.3, (0.36, 0.30, 0.22)), (0.7, (0.44, 0.37, 0.27))])
        col = g.vm("SCALE", base, scale=g.mad(crack, 0.65, 0.3))
        col = g.mixc(g.mul(silt, 0.7), col, (0.22, 0.18, 0.13))
        h = g.add(g.mul(crack, 0.012), g.mul(g.sub(1.0, curl), g.mul(g.sub(1.0, silt), 0.003)))
        h = g.add(h, g.mul(fine, 0.001))
        rough = g.sub(0.92, g.mul(silt, 0.5))
        return col, rough, h, 0.05
    ground_plane(scene, P, ground_material("mud", shade))
    return 0.05


def build_snow(scene, P, rng):
    def shade(g):
        t = g.torus(P, seed=51)
        drift = g.noise(t, 0.8, 5.0, 0.55)
        pits = g.voronoi(g.torus(P, seed=52), 7.0, "SMOOTH_F1", "Distance", smooth=0.6)
        grain = g.voronoi(t, 500.0, "F1", "Color")
        fine = g.noise(t, 60.0, 3.0, 0.5)
        h = g.add(g.mul(drift, 0.05), g.add(g.mul(pits, 0.01), g.mul(fine, 0.0015)))
        col = g.ramp(g.add(g.mul(drift, 0.7), g.mul(pits, 0.3)), [(0.2, (0.80, 0.84, 0.90)), (0.7, (0.94, 0.95, 0.97))])
        sparkle = g.smooth(0.97, 0.99, g.xyz(grain)[0])
        col = g.vm("ADD", col, g.vec(g.mul(sparkle, 0.08), g.mul(sparkle, 0.08), g.mul(sparkle, 0.08)))
        rough = g.sub(0.75, g.mul(sparkle, 0.4))
        return col, rough, h, 0.08
    ground_plane(scene, P, ground_material("snow", shade))
    return 0.08


def build_litter(scene, P, rng):
    mat = ground_material("humus", lambda g: (soil_shading(g, P, (0.13, 0.09, 0.06), (0.06, 0.045, 0.03), 61)[0],
                                             0.95, soil_shading(g, P, seed=61)[1], 0.04))
    ground_plane(scene, P, mat)
    s = Scatter(P)
    leaves = [(0.42, 0.24, 0.10), (0.55, 0.33, 0.12), (0.30, 0.18, 0.08), (0.62, 0.45, 0.18), (0.24, 0.15, 0.08),
              (0.48, 0.38, 0.20), (0.35, 0.30, 0.15)]
    z = 0.002
    for _ in range(1900):
        x, y = rng.uniform(0, P), rng.uniform(0, P)
        L = rng.uniform(0.03, 0.075)
        z += 0.0000045
        s.leaf((x, y), z + rng.uniform(0, 0.006), L, L * rng.uniform(0.45, 0.7), rng.uniform(0, TAU),
               jitter(rng, pick(rng, leaves), 0.18), 0.8, rng, cup=0.35, tilt=0.25)
    for _ in range(900):    # needles
        x, y = rng.uniform(0, P), rng.uniform(0, P)
        a = rng.uniform(0, TAU)
        L = rng.uniform(0.02, 0.04)
        zz = rng.uniform(0.002, 0.014)
        s.stick((x, y, zz), (x + L * math.cos(a), y + L * math.sin(a), zz + 0.002), 0.0008, 0.0006,
                jitter(rng, (0.45, 0.32, 0.16), 0.25), 0.85, sides=3)
    for _ in range(70):     # twigs
        x, y = rng.uniform(0, P), rng.uniform(0, P)
        a = rng.uniform(0, TAU)
        L = rng.uniform(0.06, 0.22)
        r = rng.uniform(0.002, 0.006)
        s.stick((x, y, 0.01), (x + L * math.cos(a), y + L * math.sin(a), 0.012), r, r * 0.6,
                jitter(rng, (0.26, 0.19, 0.12), 0.2), 0.9, sides=6)
    s.to_object(scene, "litter", element_material("litter"))
    return 0.03


def build_moss(scene, P, rng):
    def shade(g):
        t = g.torus(P, seed=71)
        cushions = g.voronoi(t, 9.0, "SMOOTH_F1", "Distance", smooth=0.4)
        tone = g.noise(g.torus(P, seed=72), 2.0, 4.0, 0.5)
        dome = g.sub(1.0, g.smooth(0.0, 0.55, cushions))
        col = g.ramp(g.add(g.mul(tone, 0.6), g.mul(dome, 0.4)), [(0.25, (0.06, 0.10, 0.03)), (0.85, (0.14, 0.20, 0.05))])
        return col, 0.95, g.mul(dome, 0.02), 0.03
    ground_plane(scene, P, ground_material("moss", shade))
    s = Scatter(P)
    greens = [(0.20, 0.30, 0.07), (0.28, 0.36, 0.09), (0.16, 0.26, 0.06), (0.36, 0.40, 0.12), (0.24, 0.34, 0.10)]
    n = 0
    while n < 16000:
        x, y = rng.uniform(0, P), rng.uniform(0, P)
        dense = tile_noise_value(P, x, y, 9.0, 5.0)
        if rng.random() > 0.2 + dense:
            continue
        n += 1
        s.blade((x, y), rng.uniform(0.01, 0.025), rng.uniform(0.003, 0.005), rng.uniform(0.6, 1.6),
                jitter(rng, pick(rng, greens), 0.15), 0.9, rng, segs=2)
    s.to_object(scene, "sprigs", element_material("sprig"))
    return 0.03


def build_bark(scene, P, rng):
    def shade(g):
        # Deep furrows running up the trunk (y) between broad, flaking ridges.
        t = g.torus(P, kx=1.0, ky=0.18, seed=81)
        plates = g.voronoi(t, 9.0, "DISTANCE_TO_EDGE")
        furrow = g.noise(g.torus(P, kx=1.0, ky=0.12, seed=84), 9.0, 5.0, 0.6)
        fibre = g.noise(g.torus(P, kx=1.0, ky=0.3, seed=82), 25.0, 4.0, 0.6)
        lichen = g.noise(g.torus(P, seed=83), 6.0, 3.0, 0.5)
        ridge = g.mul(g.smooth(0.0, 0.09, plates), g.smooth(0.3, 0.6, furrow))
        base = g.ramp(fibre, [(0.3, (0.22, 0.17, 0.12)), (0.7, (0.36, 0.29, 0.21))])
        col = g.vm("SCALE", base, scale=g.mad(ridge, 0.8, 0.2))
        spots = g.mul(g.smooth(0.64, 0.7, lichen), ridge)
        col = g.mixc(g.mul(spots, 0.7), col, (0.44, 0.48, 0.38))
        h = g.add(g.mul(ridge, 0.02), g.mul(fibre, 0.002))
        return col, 0.9, h, 0.03
    ground_plane(scene, P, ground_material("bark", shade))
    return 0.03


def build_foliage(scene, P, rng):
    def shade(g):
        t = g.torus(P, seed=91)
        return g.ramp(g.noise(t, 6.0, 3.0), [(0.3, (0.02, 0.04, 0.015)), (0.7, (0.05, 0.08, 0.03))]), 0.8, None, 0.08
    ground_plane(scene, P, ground_material("canopy_shadow", shade))
    s = Scatter(P)
    greens = [(0.16, 0.30, 0.08), (0.22, 0.36, 0.10), (0.12, 0.25, 0.06), (0.28, 0.40, 0.12), (0.18, 0.33, 0.12)]
    for _ in range(46):
        cx, cy = rng.uniform(0, P), rng.uniform(0, P)
        top = rng.uniform(0.02, 0.07)
        spray = rng.uniform(0.85, 1.2)      # a lit spray or one in shade
        for _ in range(rng.randint(45, 75)):
            r = abs(rng.gauss(0.0, 0.055))
            a = rng.uniform(0, TAU)
            x, y = cx + r * math.cos(a), cy + r * math.sin(a)
            L = rng.uniform(0.045, 0.085)
            c = tuple(ci * spray for ci in jitter(rng, pick(rng, greens), 0.15))
            # Outer leaves droop: lower and tilted away from the spray's centre.
            s.leaf((x, y), top - 0.35 * r + rng.uniform(0.0, 0.012), L, L * rng.uniform(0.45, 0.6),
                   a + rng.uniform(-0.6, 0.6), c, 0.55, rng, cup=0.4, tilt=0.5)
    s.to_object(scene, "leaves", element_material("leaf"))
    return 0.08


def build_wood(scene, P, rng):
    def shade(g):
        x, y, _ = g.xyz(g.position())
        boards = 5.0                                  # boards across a tile; their grain runs along x
        row = g.floor(g.mul(y, boards / P))
        board_tone = g.node("ShaderNodeTexWhiteNoise", {"Vector": g.vec(row, 3.0, 0.0)}, "Value",
                            noise_dimensions="3D")
        across = g.fract(g.mul(y, boards / P))
        seam = g.mul(g.smooth(0.0, 0.035, across), g.smooth(1.0, 0.965, across))
        # One butt joint per board, at a random place along it.
        endj = g.fract(g.add(g.mul(x, 1.0 / P), board_tone))
        butt = g.mul(g.smooth(0.0, 0.006, endj), g.smooth(1.0, 0.994, endj))
        warp = g.noise(g.torus(P, kx=0.15, ky=1.0, seed=101), 6.0, 3.0, 0.5)
        rings = g.sin(g.add(g.mul(y, 60.0 * TAU / P), g.mul(warp, 14.0)))
        fibre = g.noise(g.torus(P, kx=0.04, ky=1.0, seed=102), 30.0, 4.0, 0.6)
        tone = g.ramp(g.add(g.mul(board_tone, 0.6), g.mul(fibre, 0.4)), [(0.2, (0.30, 0.20, 0.12)), (0.8, (0.48, 0.34, 0.21))])
        col = g.vm("SCALE", tone, scale=g.mad(rings, 0.08, 0.95))
        gap = g.mul(seam, butt)
        col = g.vm("SCALE", col, scale=g.mad(gap, 0.75, 0.25))
        h = g.add(g.mul(gap, 0.004), g.add(g.mul(rings, 0.0003), g.mul(fibre, 0.0008)))
        rough = g.mad(fibre, 0.15, 0.7)
        return col, rough, h, 0.02
    ground_plane(scene, P, ground_material("wood", shade))
    return 0.02


def build_thatch(scene, P, rng):
    mat = ground_material("thatch_shadow", lambda g: ((0.10, 0.08, 0.05), 0.9, None, 0.05))
    ground_plane(scene, P, mat)
    s = Scatter(P)
    straw = [(0.62, 0.52, 0.30), (0.55, 0.45, 0.26), (0.70, 0.60, 0.38), (0.48, 0.40, 0.24), (0.58, 0.50, 0.33)]
    courses = 4
    for c in range(courses):
        y_top = P * (c + 1) / courses
        for _ in range(1500):
            x = rng.uniform(0, P)
            L = rng.uniform(0.18, 0.34)
            y1 = y_top + rng.uniform(-0.02, 0.06)
            y0 = y1 - L
            lean = rng.uniform(-0.03, 0.03)
            z0 = 0.004 + 0.02 * c / courses + rng.uniform(0.0, 0.012)
            r = rng.uniform(0.0015, 0.0028)
            bundle = tile_noise_value(P, x, y1 - 0.1, 6.0, 11.0 + c)
            col = tuple(ci * (0.7 + 0.55 * bundle) for ci in jitter(rng, pick(rng, straw), 0.14))
            # Butt ends low (y0), lying on the course below: each course overlaps the one beneath it.
            s.stick((x + lean, y0, z0 + 0.012), (x, y1, z0), r, r * 0.6, col, 0.85, sides=4)
    s.to_object(scene, "straw", element_material("straw"))
    return 0.04


def build_plaster(scene, P, rng):
    def shade(g):
        t = g.torus(P, seed=121)
        smear = g.noise(g.torus(P, kx=1.0, ky=0.45, seed=122), 2.2, 4.0, 0.55)
        grit = g.noise(t, 260.0, 2.0, 0.5)
        stain = g.noise(g.torus(P, seed=123), 1.2, 5.0, 0.6)
        streak = g.noise(g.torus(P, kx=1.0, ky=0.12, seed=126), 5.0, 4.0, 0.6)   # long down the wall (y)
        cracks = g.voronoi(g.torus(P, seed=124), 3.2, "DISTANCE_TO_EDGE")
        crack_mask = g.smooth(0.55, 0.7, g.noise(g.torus(P, seed=125), 1.5, 2.0))
        crack = g.sub(1.0, g.mul(g.sub(1.0, g.smooth(0.0, 0.004, cracks)), crack_mask))
        spall_n = g.noise(g.torus(P, seed=127), 2.6, 4.0, 0.6)
        spall = g.smooth(0.66, 0.68, spall_n)
        col = g.ramp(g.add(g.mul(stain, 0.6), g.mul(smear, 0.4)), [(0.25, (0.50, 0.45, 0.37)), (0.75, (0.80, 0.75, 0.65))])
        col = g.vm("SCALE", col, scale=g.mad(g.smooth(0.45, 0.75, streak), -0.22, 1.0))
        col = g.vm("SCALE", col, scale=g.mul(g.mad(grit, 0.28, 0.86), g.mad(crack, 0.55, 0.45)))
        under = g.ramp(g.noise(t, 18.0, 3.0), [(0.3, (0.36, 0.30, 0.24)), (0.7, (0.46, 0.40, 0.32))])
        col = g.mixc(spall, col, under)
        h = g.add(g.mul(smear, 0.01), g.add(g.mul(grit, 0.0012), g.mul(crack, 0.0015)))
        h = g.sub(h, g.mul(spall, 0.006))
        return col, g.mad(spall, 0.05, 0.92), h, 0.03
    ground_plane(scene, P, ground_material("plaster", shade))
    return 0.03


def weave(g, P, threads, gap, lift):
    """Over-and-under plain weave: `threads` threads each way per tile. Returns (height 0..1, which:
    1 where the warp (along y) is on top, 0 where the weft is)."""
    x, y, _ = g.xyz(g.position())
    u = g.mul(x, threads / P)
    v = g.mul(y, threads / P)
    fu, fv = g.fract(u), g.fract(v)
    pu = g.sin(g.mul(fu, math.pi))     # across a warp thread
    pv = g.sin(g.mul(fv, math.pi))     # across a weft thread
    parity = g.m("MODULO", g.add(g.floor(u), g.floor(v)), 2.0)
    over = g.m("ABSOLUTE", g.sub(parity, 0.0))
    # The thread on top arches over its crossing.
    warp_h = g.mul(g.smooth(gap, gap + 0.15, pu), g.mad(pv, lift, 1.0 - lift))
    weft_h = g.mul(g.smooth(gap, gap + 0.15, pv), g.mad(pu, lift, 1.0 - lift))
    h = g.add(g.mul(over, warp_h), g.mul(g.sub(1.0, over), weft_h))
    return h, over


def build_cloth(scene, P, rng):
    def shade(g):
        h, over = weave(g, P, 120.0, 0.05, 0.5)
        slub = g.noise(g.torus(P, kx=0.1, ky=1.0, seed=131), 40.0, 3.0, 0.5)
        dirt = g.noise(g.torus(P, seed=132), 5.0, 4.0, 0.6)
        folds = g.noise(g.torus(P, kx=0.25, ky=1.0, seed=133), 6.0, 2.0, 0.4)
        col = g.ramp(g.add(g.mul(dirt, 0.6), g.mul(slub, 0.4)), [(0.3, (0.52, 0.48, 0.40)), (0.7, (0.76, 0.72, 0.64))])
        col = g.vm("SCALE", col, scale=g.mul(g.mad(h, 0.35, 0.65), g.mad(folds, 0.3, 0.85)))
        return col, 0.95, g.add(g.mul(h, 0.0008), g.mul(folds, 0.01)), 0.01
    ground_plane(scene, P, ground_material("cloth", shade))
    return 0.004


def build_stone(scene, P, rng):
    def shade(g):
        t = g.torus(P, seed=141)
        grains = g.voronoi(t, 160.0, "F1", "Color")
        fine = g.noise(t, 50.0, 5.0, 0.6)
        broad = g.noise(g.torus(P, seed=142), 1.5, 4.0, 0.5)
        x, y, _ = g.xyz(g.position())
        # Tool marks: fine parallel strokes on an integer slant (7 by 3 per tile, then many more).
        strokes = g.sin(g.add(g.mul(g.add(g.mul(x, 70.0), g.mul(y, 30.0)), TAU / P), g.mul(fine, 6.0)))
        strokes = g.mul(strokes, g.smooth(0.4, 0.7, g.noise(g.torus(P, seed=143), 4.0, 2.0)))
        faces = g.xyz(g.voronoi(g.torus(P, kx=1.0, ky=1.6, seed=144), 3.0, "F1", "Color"))[0]
        face_edge = g.voronoi(g.torus(P, kx=1.0, ky=1.6, seed=144), 3.0, "DISTANCE_TO_EDGE")
        base = g.ramp(g.add(g.add(g.mul(broad, 0.3), g.mul(faces, 0.5)), g.mul(fine, 0.2)),
                      [(0.2, (0.42, 0.40, 0.37)), (0.8, (0.72, 0.70, 0.66))])
        base = g.vm("SCALE", base, scale=g.mad(g.smooth(0.0, 0.03, face_edge), 0.25, 0.75))
        speck = g.ramp(g.xyz(grains)[0], [(0.0, (0.40, 0.39, 0.38)), (0.4, (0.66, 0.64, 0.60)), (0.9, (0.75, 0.73, 0.70)),
                                          (0.95, (0.22, 0.21, 0.21))])
        col = g.mixc(0.35, base, speck)
        col = g.vm("SCALE", col, scale=g.mad(strokes, 0.04, 1.0))
        h = g.add(g.add(g.mul(fine, 0.003), g.mul(strokes, 0.0004)), g.mul(g.smooth(0.0, 0.03, face_edge), 0.004))
        return col, 0.82, h, 0.02
    ground_plane(scene, P, ground_material("stone", shade))
    return 0.02


def build_clay(scene, P, rng):
    def shade(g):
        t = g.torus(P, seed=151)
        pores = g.voronoi(t, 70.0, "F1", "Distance")
        blotch = g.noise(g.torus(P, seed=152), 4.0, 5.0, 0.7)
        fine = g.noise(t, 120.0, 3.0, 0.6)
        lime = g.voronoi(g.torus(P, seed=153), 90.0, "F1", "Color")
        pit = g.sub(1.0, g.smooth(0.0, 0.12, pores))
        col = g.ramp(g.add(g.mul(blotch, 0.75), g.mul(fine, 0.25)), [(0.25, (0.40, 0.19, 0.12)), (0.5, (0.58, 0.31, 0.20)),
                                                                     (0.75, (0.70, 0.42, 0.28))])
        col = g.vm("SCALE", col, scale=g.sub(1.0, g.mul(pit, 0.45)))
        speck = g.smooth(0.988, 0.995, g.xyz(lime)[0])
        col = g.mixc(g.mul(speck, 0.7), col, (0.85, 0.80, 0.70))
        h = g.sub(g.mul(fine, 0.0012), g.mul(pit, 0.0015))
        return col, 0.85, h, 0.01
    ground_plane(scene, P, ground_material("clay", shade))
    return 0.01


def build_metal(scene, P, rng):
    def shade(g):
        brushed = g.noise(g.torus(P, kx=0.02, ky=1.0, seed=161), 120.0, 3.0, 0.5)
        pits = g.voronoi(g.torus(P, seed=162), 55.0, "F1", "Distance")
        patina = g.add(g.mul(g.noise(g.torus(P, seed=163), 2.5, 6.0, 0.65), 0.6),
                       g.mul(g.noise(g.torus(P, kx=1.0, ky=0.15, seed=164), 6.0, 4.0, 0.6), 0.4))
        pit = g.sub(1.0, g.smooth(0.0, 0.08, pits))
        oxid = g.smooth(0.5, 0.75, patina)
        col = g.vm("SCALE", g.vec(0.62, 0.62, 0.62), scale=g.mad(brushed, 0.18, 0.9))
        col = g.mixc(g.mul(oxid, 0.55), col, (0.36, 0.33, 0.30))
        col = g.vm("SCALE", col, scale=g.sub(1.0, g.mul(pit, 0.4)))
        rough = g.add(g.mad(brushed, 0.1, 0.25), g.add(g.mul(oxid, 0.35), g.mul(pit, 0.2)))
        h = g.sub(g.mul(brushed, 0.0002), g.mul(pit, 0.0006))
        return col, rough, h, 0.006
    ground_plane(scene, P, ground_material("metal", shade))
    return 0.006


def build_weave(scene, P, rng):
    def shade(g):
        h, over = weave(g, P, 16.0, 0.12, 0.35)
        fibre = g.noise(g.torus(P, kx=0.08, ky=0.08, seed=171), 30.0, 3.0, 0.5)
        tone = g.noise(g.torus(P, seed=172), 3.0, 3.0, 0.5)
        col = g.ramp(g.add(g.mul(tone, 0.5), g.mul(fibre, 0.5)), [(0.3, (0.48, 0.38, 0.22)), (0.7, (0.66, 0.54, 0.34))])
        col = g.vm("SCALE", col, scale=g.mad(h, 0.6, 0.4))
        return col, 0.85, g.mul(h, 0.004), 0.01
    ground_plane(scene, P, ground_material("weave", shade))
    return 0.01


def _grass_layer(scene, P, rng):
    ground_plane(scene, P, ground_material(
        "grass_soil", lambda g: (soil_shading(g, P, (0.11, 0.10, 0.045), (0.05, 0.05, 0.025), 1)[0], 0.9,
                                 soil_shading(g, P, seed=1)[1], 0.04)))
    return build_grass_elements(scene, P, rng)


def build_grass_elements(scene, P, rng):
    s = Scatter(P)
    greens = [(0.13, 0.25, 0.05), (0.18, 0.31, 0.07), (0.10, 0.20, 0.04), (0.22, 0.33, 0.09), (0.16, 0.28, 0.10)]
    dry = [(0.42, 0.36, 0.18), (0.36, 0.30, 0.15)]
    n = 0
    while n < 26000:
        x, y = rng.uniform(0, P), rng.uniform(0, P)
        clump = tile_noise_value(P, x, y, 2.2, 3.0)
        if rng.random() > 0.25 + 0.9 * clump:
            continue
        n += 1
        tone = tile_noise_value(P, x, y, 3.0, 7.0)
        c = pick(rng, dry) if rng.random() < 0.04 + 0.22 * max(0.0, tone - 0.55) else pick(rng, greens)
        c = tuple(ci * (0.72 + 0.5 * tone) for ci in c)
        h = rng.uniform(0.05, 0.13) * (0.7 + 0.6 * clump)
        s.blade((x, y), h, rng.uniform(0.005, 0.009), rng.uniform(0.5, 1.4), jitter(rng, c, 0.15), 0.75, rng)
    for _ in range(60):
        x, y = rng.uniform(0, P), rng.uniform(0, P)
        for k in range(3):
            s.leaf((x + 0.008 * math.cos(k * TAU / 3), y + 0.008 * math.sin(k * TAU / 3)), rng.uniform(0.01, 0.03),
                   0.012, 0.011, k * TAU / 3 + rng.uniform(-0.3, 0.3), jitter(rng, (0.12, 0.26, 0.07), 0.12), 0.6, rng,
                   cup=0.2)
    s.to_object(scene, "blades", element_material("grass_blade"))
    return 0.04


# The order is the texture arrays' and the shaders' (surface_detail.gdshaderinc). Period in metres.
LAYERS = [
    ("grass", 2.0, _grass_layer),
    ("dry_grass", 2.0, build_dry_grass),
    ("soil", 2.0, build_soil),
    ("sand", 2.0, build_sand),
    ("rock", 4.0, build_rock),
    ("gravel", 1.0, build_gravel),
    ("mud", 4.0, build_mud),
    ("snow", 4.0, build_snow),
    ("litter", 2.0, build_litter),
    ("moss", 2.0, build_moss),
    ("bark", 1.0, build_bark),
    ("foliage", 1.0, build_foliage),
    ("wood", 1.0, build_wood),
    ("thatch", 1.0, build_thatch),
    ("plaster", 2.0, build_plaster),
    ("cloth", 0.5, build_cloth),
    ("stone", 1.0, build_stone),
    ("clay", 1.0, build_clay),
    ("metal", 1.0, build_metal),
    ("weave", 0.5, build_weave),
]


# --- Rendering and packing ---------------------------------------------------------------------

def bake_scene():
    sc = bpy.data.scenes.get(SCENE) or bpy.data.scenes.new(SCENE)
    r = sc.render
    r.engine = "CYCLES"
    r.resolution_x = r.resolution_y = LAYER_SIZE
    r.resolution_percentage = 100
    r.film_transparent = False
    r.filter_size = 1.0
    r.image_settings.file_format = "OPEN_EXR"
    r.image_settings.color_depth = "32"
    r.image_settings.exr_codec = "ZIP"
    sc.cycles.samples = 24
    sc.cycles.use_denoising = False
    sc.cycles.device = "GPU"
    sc.cycles.max_bounces = 0
    sc.view_settings.view_transform = "Standard"
    if sc.world is None:
        sc.world = bpy.data.worlds.new(SCENE)
    sc.world.color = (0.0, 0.0, 0.0)
    return sc


def clear_scene(sc):
    for ob in list(sc.collection.objects):
        data = ob.data
        bpy.data.objects.remove(ob)
        if data is not None and data.users == 0:
            if isinstance(data, bpy.types.Mesh):
                bpy.data.meshes.remove(data)
            elif isinstance(data, bpy.types.Camera):
                bpy.data.cameras.remove(data)
    for m in list(bpy.data.materials):
        if m.users == 0:
            bpy.data.materials.remove(m)


def camera(sc, period):
    cd = bpy.data.cameras.new("bake_cam")
    cd.type = "ORTHO"
    cd.ortho_scale = period
    cd.clip_start = 0.01
    cd.clip_end = 20.0
    cam = bpy.data.objects.new("bake_cam", cd)
    cam.location = (period * 0.5, period * 0.5, 5.0)
    sc.collection.objects.link(cam)
    sc.camera = cam


def render_modes(sc, name):
    os.makedirs(WORK, exist_ok=True)
    open(os.path.join(WORK, ".gdignore"), "a").close()   # keep Godot from importing the renders
    out = {}
    mats = {s.material for ob in sc.collection.objects if ob.type == "MESH" for s in ob.material_slots if s.material}
    for i, mode in enumerate(MODES):
        for m in mats:
            m.node_tree.nodes["MODE"].outputs[0].default_value = float(i)
        path = os.path.join(WORK, f"{name}_{mode}.exr")
        sc.render.filepath = path
        bpy.ops.render.render(write_still=True, scene=sc.name)
        img = bpy.data.images.load(path, check_existing=False)
        px = np.empty(LAYER_SIZE * LAYER_SIZE * 4, dtype=np.float32)
        img.pixels.foreach_get(px)
        bpy.data.images.remove(img)
        out[mode] = px.reshape(LAYER_SIZE, LAYER_SIZE, 4)[:, :, :3]   # row 0 is y = 0
    return out


def pack_layer(maps):
    alb = np.clip(maps["albedo"], 1e-4, None)
    mean = alb.reshape(-1, 3).mean(axis=0)
    ratio = np.clip(alb / mean * 0.5, 0.0, 1.0)
    z = maps["height"][:, :, 0]
    lo, hi = np.percentile(z, 1.0), np.percentile(z, 99.5)
    height = np.clip((z - lo) / max(hi - lo, 1e-6), 0.0, 1.0)
    n = maps["normal"] * 2.0 - 1.0
    n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-6)
    n[:, :, 2] = np.maximum(n[:, :, 2], 0.05)
    # Occlusion over its own mean, halved like the colour, so a layer adds
    # contrast without darkening the game's palette on average.
    ao = np.clip(maps["ao"][:, :, 0], 1e-4, 1.0)
    ao = np.clip(ao / ao.mean() * 0.5, 0.0, 1.0)
    rough = np.clip(maps["rough"][:, :, 0], 0.0, 1.0)
    a = np.dstack([ratio, height])
    b = np.dstack([n[:, :, 0] * 0.5 + 0.5, n[:, :, 1] * 0.5 + 0.5, ao, rough])
    srgb_mean = [float(c) for c in np.where(mean <= 0.0031308, mean * 12.92, 1.055 * mean ** (1 / 2.4) - 0.055)]
    return a, b, srgb_mean


def write_png(path, rgba):
    """8-bit RGBA PNG, rows top-down as given (row 0 at the top of the file)."""
    h, w, _ = rgba.shape
    data = np.clip(np.round(rgba * 255.0), 0, 255).astype(np.uint8)
    raw = b"".join(b"\x00" + data[y].tobytes() for y in range(h))

    def chunk(tag, body):
        c = struct.pack(">I", len(body)) + tag + body
        return c + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def read_png(path):
    """Reads back a PNG this module wrote (8-bit RGBA, filter 0 rows)."""
    with open(path, "rb") as f:
        data = f.read()
    pos, idat, w, h = 8, b"", 0, 0
    while pos < len(data):
        n = struct.unpack(">I", data[pos:pos + 4])[0]
        tag = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + n]
        if tag == b"IHDR":
            w, h = struct.unpack(">II", body[:8])
        elif tag == b"IDAT":
            idat += body
        pos += 12 + n
    raw = np.frombuffer(zlib.decompress(idat), dtype=np.uint8).reshape(h, w * 4 + 1)
    if raw[:, 0].any():
        raise ValueError(path + ": only unfiltered rows are read back")
    return raw[:, 1:].reshape(h, w, 4).astype(np.float32) / 255.0


def preview(names, seed=1, sun=(0.55, 0.35, 0.76)):
    """Renders layers without touching the atlases and writes WORK/<name>_preview.png: the albedo
    lit by a low sun through the baked normal and occlusion, tiled 2 x 2 to show the repeat."""
    sc = bake_scene()
    L = np.array(sun) / np.linalg.norm(sun)
    out = []
    for i, (name, period, builder) in enumerate(LAYERS):
        if name not in names:
            continue
        clear_scene(sc)
        camera(sc, period)
        builder(sc, period, random.Random(seed * 1009 + i * 37))
        maps = render_modes(sc, name)
        n = maps["normal"] * 2.0 - 1.0
        n /= np.maximum(np.linalg.norm(n, axis=2, keepdims=True), 1e-6)
        lit = 0.3 + 0.9 * np.clip((n * L).sum(axis=2), 0.0, 1.0)
        rgb = np.clip(maps["albedo"] * (lit * maps["ao"][:, :, 0])[:, :, None] * 1.6, 0.0, 1.0) ** (1 / 2.2)
        rgb = np.tile(rgb, (2, 2, 1))
        path = os.path.join(WORK, f"{name}_preview.png")
        write_png(path, np.dstack([rgb, np.ones(rgb.shape[:2])]))
        out.append(path)
    clear_scene(sc)
    return out


def build(names=None, seed=1):
    """Renders the named layers (all when None) and rewrites the atlases; layers not named are
    kept from the atlases already on disk."""
    names = [n for n, _, _ in LAYERS] if not names else list(names)
    sc = bake_scene()
    os.makedirs(OUT, exist_ok=True)
    count = len(LAYERS)
    a_path = os.path.join(OUT, "surface_albedo.png")
    b_path = os.path.join(OUT, "surface_normal.png")
    j_path = os.path.join(OUT, "surface_layers.json")
    size = LAYER_SIZE
    atlas_a = np.zeros((size * count, size, 4), dtype=np.float32)
    atlas_b = np.zeros((size * count, size, 4), dtype=np.float32)
    info = {"layer_size": size, "layers": []}
    old = {}
    if os.path.exists(a_path) and os.path.exists(b_path) and os.path.exists(j_path):
        with open(j_path) as f:
            prev = json.load(f)
        pa, pb = read_png(a_path), read_png(b_path)
        for i, layer in enumerate(prev["layers"]):
            old[layer["name"]] = (pa[i * size:(i + 1) * size], pb[i * size:(i + 1) * size], layer)
    for i, (name, period, builder) in enumerate(LAYERS):
        if name not in names and name in old:
            atlas_a[i * size:(i + 1) * size], atlas_b[i * size:(i + 1) * size], entry = old[name]
            info["layers"].append(entry)
            continue
        clear_scene(sc)
        camera(sc, period)
        rng = random.Random(seed * 1009 + i * 37)
        builder(sc, period, rng)
        maps = render_modes(sc, name)
        a, b, mean = pack_layer(maps)
        atlas_a[i * size:(i + 1) * size] = a
        atlas_b[i * size:(i + 1) * size] = b
        info["layers"].append({"name": name, "period_m": period, "mean_srgb": [round(c, 4) for c in mean]})
        print(f"surface layer {i} {name}: mean {mean}")
    clear_scene(sc)
    write_png(a_path, atlas_a)
    write_png(b_path, atlas_b)
    with open(j_path, "w", newline="") as f:
        json.dump(info, f, indent=1)
        f.write("\n")
    return info


if __name__ == "__main__" and bpy.app.background:
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    build(args or None)
