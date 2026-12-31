# Societas scenery assets (sprint 13; trees, rocks and ground cover redone in A
# Richer Landscape): every mesh the scenery draws, made in
# Blender by this script so each family can be rebuilt, reviewed and changed
# on its own. Run inside Blender (5.x):
#
#   blender --background --factory-startup --python game/assets/art/src/build.py -- <family|all>
#
# or, in a running Blender, exec this file and call build_family(name, root).
#
# Conventions the game relies on (game/scripts/scenery_view.gd,
# game/assets/shaders/scenery.gdshader):
# - Metres, Z up in Blender (exported Y up). Each object stands on z = 0 at
#   its origin; boats point their bow along +Y (Godot's -Z).
# - No textures and no materials in the export: each corner carries a colour
#   attribute "Col" that the game's shader reads as
#     R = palette slot / 15 (the SLOTS below; the game picks the colour per
#         biome and season, so one mesh serves every biome),
#     G = baked shade (1 open, lower in crevices and under crowns),
#     B = sway (0 rigid, 1 a leaf tip or a loose rope end),
#     A = 1.
# - Every variant has LOD0 and LOD1 objects (<family>_<variant>_LOD0/1);
#   trees and rocks also have a CARD for the far band (trees at most 16
#   faces, rocks 12), drawn by the variant's own function at lod 2 from the
#   same plan (Part.plan) as its LODs, so the handoffs don't pop. A CARD may
#   bend its normals (Part.bend_up) so it takes the light and the game's snow
#   as the detail it stands for does. Ground cover (game/assets/art/ground)
#   has no CARD: the terrain's ground texture is its far form.
# - Budgets (triangles; instances run to the hundreds of thousands): rocks
#   LOD0 <= 300, LOD1 <= 80, CARD <= 12; ground cover LOD0 <= 80, LOD1 <= 20.
# - Seeds come from the family and variant names (zlib.crc32), so a rebuild
#   writes the same meshes.
# - The .blend holds a preview material (a constant colour ramp over the slots,
#   the temperate palette) so the file reads in Blender; it is not exported.

import bpy
import bmesh
import math
import random
import zlib
from mathutils import Vector, Matrix

SLOTS = {
    "bark": 0, "leaf": 1, "leaf2": 2, "stone": 3, "rock": 4, "timber": 5, "thatch": 6, "daub": 7,
    "soil": 8, "crop": 9, "grain": 10, "rope": 11, "cloth": 12, "char": 13, "moss": 14, "paint": 15,
}
# The temperate palette (linear RGB), for the .blend preview only; the game's
# palettes are in game/scripts/scenery_palette.gd.
PREVIEW = [
    (0.072, 0.040, 0.020), (0.030, 0.090, 0.016), (0.080, 0.170, 0.030), (0.340, 0.310, 0.250),
    (0.140, 0.125, 0.110), (0.190, 0.095, 0.036), (0.390, 0.270, 0.085), (0.560, 0.450, 0.285),
    (0.150, 0.085, 0.040), (0.170, 0.270, 0.040), (0.680, 0.480, 0.100), (0.450, 0.320, 0.150),
    (0.780, 0.720, 0.520), (0.010, 0.007, 0.006), (0.090, 0.150, 0.033), (0.340, 0.040, 0.020),
]
# Built From Every Age: fixed materials, carried in the corner colour's alpha as 1 - index / 32
# (alpha 1, index 0: the palette slot alone, as every mesh before them). A material keeps its own
# colour in every biome; the slot still says what the part is for (roof 6, opening 13, trim 15...).
# The game's colours, roughness, patterns and flags are MAT_SRGB / MAT_PROP in
# game/assets/shaders/scenery.gdshader, in this order; the sRGB colours here are for the .blend preview.
MATERIALS = {
    "mud": (1, (0.47, 0.36, 0.25)), "reed": (2, (0.66, 0.58, 0.36)), "hide": (3, (0.58, 0.42, 0.28)),
    "brick": (4, (0.62, 0.28, 0.19)), "plaster": (5, (0.91, 0.88, 0.81)), "ashlar": (6, (0.80, 0.74, 0.62)),
    "boards": (7, (0.47, 0.33, 0.21)), "ice": (8, (0.82, 0.92, 0.98)), "steel": (9, (0.56, 0.59, 0.63)),
    "glass": (10, (0.24, 0.34, 0.42)), "gold": (11, (1.00, 0.77, 0.30)), "verdigris": (12, (0.40, 0.66, 0.57)),
    "slate": (13, (0.28, 0.30, 0.34)), "concrete": (14, (0.67, 0.66, 0.63)), "marble": (15, (0.94, 0.93, 0.90)),
    "tile": (16, (0.74, 0.35, 0.21)), "turf": (17, (0.34, 0.41, 0.21)), "bone": (18, (0.89, 0.85, 0.73)),
    "bamboo": (19, (0.72, 0.67, 0.38)), "lacquer": (20, (0.68, 0.13, 0.10)), "glaze": (21, (0.14, 0.43, 0.72)),
    "jade": (22, (0.23, 0.56, 0.43)), "sandstone": (23, (0.74, 0.46, 0.31)), "basalt": (24, (0.24, 0.23, 0.23)),
    "iron": (25, (0.56, 0.31, 0.19)), "tar": (26, (0.11, 0.11, 0.12)), "felt": (27, (0.86, 0.82, 0.72)),
    "bronze": (28, (0.66, 0.45, 0.23)), "solar": (29, (0.10, 0.14, 0.28)), "barn_red": (30, (0.58, 0.14, 0.11)),
    "logs": (31, (0.42, 0.30, 0.18)),
}


# --- A mesh under construction ---------------------------------------------------------

class Part:
    def __init__(self, seed=1):
        self.bm = bmesh.new()
        self.col = self.bm.loops.layers.float_color.new("Col")
        self.seed = seed
        self.rng = random.Random(seed)
        self.smooth = set()
        # Set (0..1): finish() tilts every normal toward +z by this much. A far
        # CARD uses it so its few steep faces take the light and the game's
        # snow (which follows the normal) as the many tiers they stand for do.
        self.bend_up = 0.0
        # The fixed material (MATERIALS) every face painted from now on is made of; None: the palette slot.
        self.mat = None

    # with p.made_of("brick"): ... paints what it draws in brick (MATERIALS), then goes back.
    def made_of(self, mat):
        part = self

        class _Using:
            def __enter__(self):
                self.prev = part.mat
                part.mat = mat
                return part

            def __exit__(self, *exc):
                part.mat = self.prev
                return False
        return _Using()

    # A random stream for a model's plan (where its tiers, lumps and stones go),
    # the same for every LOD of the variant, so LOD0, LOD1 and the CARD share
    # one silhouette however many draws each LOD makes from self.rng.
    def plan(self, salt=0):
        return random.Random(self.seed * 1009 + salt)

    def paint(self, faces, slot, shade=1.0, sway=0.0, smooth=False):
        s = SLOTS[slot] / 15.0 if isinstance(slot, str) else slot / 15.0
        a = 1.0 if self.mat is None else 1.0 - MATERIALS[self.mat][0] / 32.0
        for f in faces:
            f.smooth = smooth
            for l in f.loops:
                sh = shade(l.vert.co) if callable(shade) else shade
                sw = sway(l.vert.co) if callable(sway) else sway
                l[self.col] = (s, max(0.0, min(1.0, sh)), max(0.0, min(1.0, sw)), a)
        return faces

    @staticmethod
    def faces_of(verts):
        return list({f for v in verts for f in v.link_faces})

    def tri_count(self):
        return sum(len(f.verts) - 2 for f in self.bm.faces)

    # A tapered tube from p0 to p1 (radii r0, r1), seg sides.
    def tube(self, p0, p1, r0, r1, seg, slot, shade=1.0, sway=0.0, cap=True, smooth=False):
        p0, p1 = Vector(p0), Vector(p1)
        axis = p1 - p0
        length = axis.length
        rot = axis.normalized().to_track_quat('Z', 'Y').to_matrix().to_4x4()
        m = Matrix.Translation((p0 + p1) * 0.5) @ rot
        r = bmesh.ops.create_cone(self.bm, cap_ends=cap, cap_tris=False, segments=seg, radius1=r0, radius2=r1,
                                  depth=length, matrix=m)
        return self.paint(self.faces_of(r["verts"]), slot, shade, sway, smooth)

    def box(self, center, size, slot, shade=1.0, rot_z=0.0, tilt=None, sway=0.0):
        m = Matrix.Translation(center) @ Matrix.Rotation(rot_z, 4, 'Z')
        if tilt is not None:
            m = m @ Matrix.Rotation(tilt[0], 4, tilt[1])
        m = m @ Matrix.Diagonal((size[0], size[1], size[2], 1.0))
        r = bmesh.ops.create_cube(self.bm, size=1.0, matrix=m)
        return self.paint(self.faces_of(r["verts"]), slot, shade, sway)

    # A lumpy ball: an icosphere pushed about by noise, squashed in z.
    def blob(self, center, radius, subdiv, slot, squash=1.0, rough=0.18, shade=None, sway=0.0, smooth=True, stretch=(1.0, 1.0)):
        r = bmesh.ops.create_icosphere(self.bm, subdivisions=subdiv, radius=1.0, matrix=Matrix.Identity(4))
        c = Vector(center)
        off = Vector((self.rng.random() * 50, self.rng.random() * 50, self.rng.random() * 50))
        from mathutils import noise
        for v in r["verts"]:
            d = v.co.normalized()
            k = 1.0 + rough * noise.noise(d * 2.3 + off)
            v.co = c + Vector((d.x * radius * k * stretch[0], d.y * radius * k * stretch[1], d.z * radius * k * squash))
        if shade is None:
            shade = lambda co: 0.62 + 0.38 * max(0.0, min(1.0, (co.z - (c.z - radius * squash)) / (2 * radius * squash)))
        return self.paint(self.faces_of(r["verts"]), slot, shade, sway, smooth)

    # A faceted stone: the convex hull of n points spread evenly over an
    # ellipsoid (radii rx, ry, rz) about center, turned by rot about z. Points
    # under `floor` are lifted to it so the stone sits on the ground, and the
    # flat bottom is left out (no one sees it). `flat_top` (0..1) shaves the
    # crown into a ledge that holds snow. Shade runs dark at the foot (where
    # it meets the ground and its neighbours) to open at the top.
    # Grounding, so a rock never shows a gap under it on a slope: `sink`
    # drops the lifted points that far below `floor` (the rock runs on into
    # the ground), and `base` sends the whole lower half of the stone down to
    # that height (a block stacked on others becomes a column rooted in the
    # ground, hidden inside them where it is covered).
    def stone(self, center, radii, n, slot, rng=None, shade=None, floor=0.0, flat_top=0.0, rot=0.0, jitter=0.16, lo=0.42,
              hi=1.0, tilt=None, sink=0.0, base=None):
        rng = rng or self.rng
        c = Vector(center)
        R = Matrix.Rotation(rot, 3, 'Z')
        if tilt is not None:
            R = R @ Matrix.Rotation(tilt[0], 3, tilt[1])
        cut = 1.0 - flat_top
        tmp = bmesh.new()
        pts = []
        for i in range(n):
            k = (i + 0.5) / n
            z = 1.0 - 2.0 * k
            rr = math.sqrt(max(0.0, 1.0 - z * z))
            a = i * 2.39996 + rng.uniform(-0.3, 0.3)
            s = 1.0 + rng.uniform(-jitter, jitter * 0.5)
            d = Vector((math.cos(a) * rr * s, math.sin(a) * rr * s, z * s))
            if flat_top and d.z > cut:
                d.z = cut + (d.z - cut) * 0.12
            v = c + R @ Vector((d.x * radii[0], d.y * radii[1], d.z * radii[2]))
            if base is not None and d.z < 0.0:
                v.z = base
            elif floor is not None and v.z < floor:
                v.z = floor - sink
            pts.append(tmp.verts.new(v))
        res = bmesh.ops.convex_hull(tmp, input=pts)
        loose = list({g for g in res["geom_interior"] + res["geom_unused"] if isinstance(g, bmesh.types.BMVert)})
        if loose:
            bmesh.ops.delete(tmp, geom=loose, context='VERTS')
        bmesh.ops.recalc_face_normals(tmp, faces=tmp.faces)
        sole = base if base is not None else (floor - sink if floor is not None else None)
        if sole is not None:
            bottom = [f for f in tmp.faces if f.normal.z < -0.97 and all(abs(v.co.z - sole) < 1e-4 for v in f.verts)]
            if bottom:
                bmesh.ops.delete(tmp, geom=bottom, context='FACES_ONLY')
        z0 = min(v.co.z for v in tmp.verts)
        if floor is not None and base is None:
            z0 = max(z0, floor)  # the foot's darkness sits at the ground line, not down at the sunk sole
        z1 = max(v.co.z for v in tmp.verts)
        vmap = {v: self.bm.verts.new(v.co) for v in tmp.verts}
        faces = [self.bm.faces.new([vmap[v] for v in f.verts]) for f in tmp.faces]
        tmp.free()
        if shade is None:
            shade = lambda co: lo + (hi - lo) * max(0.0, min(1.0, (co.z - z0) / max(z1 - z0, 1e-3))) ** 0.7
        return self.paint(faces, slot, shade, 0.0, False)

    # A polygon from points, as one face (fans) or a prism to height h.
    def prism(self, pts, z0, z1, slot, shade=1.0, sway=0.0, top=True, bottom=False):
        bot = [self.bm.verts.new((p[0], p[1], z0)) for p in pts]
        tp = [self.bm.verts.new((p[0], p[1], z1)) for p in pts]
        faces = []
        n = len(pts)
        for i in range(n):
            j = (i + 1) % n
            faces.append(self.bm.faces.new((bot[i], bot[j], tp[j], tp[i])))
        if top:
            faces.append(self.bm.faces.new(tp))
        if bottom:
            faces.append(self.bm.faces.new(list(reversed(bot))))
        return self.paint(faces, slot, shade, sway)

    def quad(self, a, b, c, d, slot, shade=1.0, sway=0.0, both=False):
        vs = [self.bm.verts.new(p) for p in (a, b, c, d)]
        faces = [self.bm.faces.new(vs)]
        if both:
            vs2 = [self.bm.verts.new(p) for p in (d, c, b, a)]
            faces.append(self.bm.faces.new(vs2))
        return self.paint(faces, slot, shade, sway)

    def tri(self, a, b, c, slot, shade=1.0, sway=0.0, both=False):
        faces = [self.bm.faces.new([self.bm.verts.new(p) for p in (a, b, c)])]
        if both:
            faces.append(self.bm.faces.new([self.bm.verts.new(p) for p in (c, b, a)]))
        return self.paint(faces, slot, shade, sway)

    # A gable roof over a w (x) by d (y) footprint from eave height z0 to ridge z1, with overhang.
    def gable_roof(self, cx, cy, w, d, z0, z1, slot, over=0.4, rot=0.0, shade=1.0, holes=None):
        hw, hd = w * 0.5 + over, d * 0.5 + over
        R = Matrix.Rotation(rot, 3, 'Z')
        def P(x, y, z):
            v = R @ Vector((x, y, z))
            return (cx + v.x, cy + v.y, v.z)
        e0, e1, e2, e3 = P(-hw, -hd, z0), P(hw, -hd, z0), P(hw, hd, z0), P(-hw, hd, z0)
        r0, r1 = P(-hw, 0, z1), P(hw, 0, z1)
        faces = []
        faces += self.quad(e0, e1, r1, r0, slot, shade)
        faces += self.quad(e2, e3, r0, r1, slot, shade)
        # Undersides, darker (seen from low cameras).
        faces += self.quad(r0, r1, e1, e0, slot, 0.45)
        faces += self.quad(r1, r0, e3, e2, slot, 0.45)
        return faces

    def finish(self, name, collection, flat=True):
        me = bpy.data.meshes.new(name)
        bmesh.ops.remove_doubles(self.bm, verts=self.bm.verts, dist=1e-5)
        self.bm.to_mesh(me)
        self.bm.free()
        attr = me.color_attributes.get("Col")
        if attr is not None:
            me.color_attributes.active_color = attr
            try:
                me.color_attributes.render_color_index = me.color_attributes.find("Col")
            except Exception:
                pass
        if self.bend_up:
            me.normals_split_custom_set([(Vector(poly.normal) + Vector((0, 0, self.bend_up))).normalized()
                                         for poly in me.polygons for _ in poly.loop_indices])
        ob = bpy.data.objects.new(name, me)
        collection.objects.link(ob)
        return ob


# Shade helpers.
def ground_ao(z_full, lo=0.55):
    return lambda co: lo + (1.0 - lo) * max(0.0, min(1.0, co.z / z_full))


def tip_sway(z0, z1):
    return lambda co: max(0.0, min(1.0, (co.z - z0) / max(z1 - z0, 1e-3)))


# --- Trees ----------------------------------------------------------------------------------
#
# Each tree function takes lod 0, 1 or 2; 2 is the CARD, a crown of at most
# 16 faces for the far band. A variant's plan (tier heights, lump places)
# comes from p.plan(), so its LODs share one silhouette and the handoff
# doesn't pop. Crowns use both leaf slots: "leaf" for the shaded inside and
# underside, "leaf2" for the lit outside, so the palette gives them depth.
# Shade (G) is baked generously: under each tier, under the crown and down
# the trunk, since the scenery gets little other occlusion.


def _clamp01(x):
    return max(0.0, min(1.0, x))


def _ring_fan(p, ring, centre, slot, shade, sway=0.0, down=False):
    # Triangles from each edge of a closed ring (counter-clockwise from above) to one point.
    c = centre if isinstance(centre, bmesh.types.BMVert) else p.bm.verts.new(centre)
    n = len(ring)
    faces = [p.bm.faces.new((ring[(k + 1) % n], ring[k], c) if down else (ring[k], ring[(k + 1) % n], c)) for k in range(n)]
    return p.paint(faces, slot, shade, sway)


def _tri_up(p, a, b, c, up, slot, shade=1.0, sway=0.0):
    # One triangle wound so its normal faces `up` (the side the light and snow come from).
    a, b, c = Vector(a), Vector(b), Vector(c)
    if (b - a).cross(c - a).dot(up) < 0:
        b, c = c, b
    return p.tri(a, b, c, slot, shade, sway)


def _card_ring(n, r, z, turn=0.0, wobble=0.0):
    return [(math.cos(turn + k * math.tau / n) * r * (1.0 + (wobble if k % 2 else -wobble)),
             math.sin(turn + k * math.tau / n) * r * (1.0 + (wobble if k % 2 else -wobble)), z) for k in range(n)]


# Conifers: height, the lowest tier's tips, the widest tier's radius, the trunk's radius.
CONIFER = {0: (5.5, 0.4, 1.75, 0.16), 1: (15.0, 1.0, 3.7, 0.38), 2: (22.0, 4.0, 3.9, 0.62)}


def _conifer_plan(age, n):
    # n tiers, bottom to top, as (tips z, radius, vertical stretch, spire).
    H, base, R, _ = CONIFER[age]
    r_top = max(0.32, R * 0.15)
    tip_top = H - 2.5 * r_top
    tiers = []
    for i in range(n):
        u = i / max(n - 1, 1)
        t = 1.0 - (1.0 - u) ** 1.25
        z = base + (tip_top - base) * t
        r = r_top if i == n - 1 else R * (0.14 + 0.86 * (1.0 - t))
        if age == 2 and 0 < i < n - 1 and i % 3 == 1:
            r *= 0.6  # old: thinned, gappy tiers
        tiers.append([z, r, 1.0, i == n - 1])
    # Stretch a tier down past the tips of the one above, so no gap shows the trunk.
    for i in range(n - 1):
        z, r = tiers[i][0], tiers[i][1]
        need = (tiers[i + 1][0] - z) * 1.12
        tiers[i][2] = max(1.0, need / (1.27 * r))
    return tiers


def _conifer_tier(p, rng, z_tip, r, stretch, spire, npts, lod, t, age):
    # Each bough folds down either side of its spine, leaving sky between
    # neighbouring tips. The upper faces collect snow, the hanging shoots
    # beneath stay dark. Vary the angle and reach on the same plan at both LODs.
    f = 0.72 + 0.28 * t
    rise = r * stretch * (2.5 if spire else 1.26)
    rot = rng.uniform(0.0, math.tau)
    shade = lambda co: f * (0.46 + 0.54 * _clamp01(math.hypot(co.x, co.y) / r))
    sway = lambda co: (0.2 + 0.5 * t) * _clamp01(math.hypot(co.x, co.y) / r)
    for k in range(npts):
        a = rot + k / npts * math.tau
        out = Vector((math.cos(a), math.sin(a), 0.0))
        side = Vector((-out.y, out.x, 0.0))
        reach = r * rng.uniform(0.81, 1.16)
        if age == 2 and rng.random() < 0.18:
            reach *= 0.6
        base = Vector((0, 0, z_tip + rise))
        tip = out * reach + Vector((0, 0, z_tip + rise * rng.uniform(-0.02, 0.32)))
        elbow = base.lerp(tip, 0.55) + Vector((0, 0, r * 0.14))
        for sign in (-1, 1):
            edge = elbow + side * (sign * r * 2.6 / npts) - Vector((0, 0, r * 0.24))
            left, right = (elbow, edge) if sign > 0 else (edge, elbow)
            p.tri(base, left, right, "leaf", shade, sway)
            p.tri(right, left, tip, "leaf2", shade, sway)
            if not lod:
                for j in range(4):
                    at = base.lerp(elbow, 0.48 + 0.26 * j) if j < 2 else elbow.lerp(tip, (j - 2) * 0.41)
                    spread = sign * (0.34 - 0.047 * j) * r
                    end = at + side * spread + out * (0.34 * reach) - Vector((0, 0, 0.26 * r))
                    point = end - Vector((0, 0, r * (0.16 + 0.08 * ((k + j) % 3))))
                    p.tri(at, end, point, "leaf2", shade, sway)
                    p.tri(at, point, at.lerp(tip, 0.53), "leaf", shade, sway)
                    if j >= 2:
                        for i in range(3):
                            root = end.lerp(point, i * 0.31)
                            tuft = root + out * (0.17 * reach) + side * (0.09 * sign * r)
                            tuft.z -= r * (0.05 + 0.06 * ((i + k) % 3))
                            p.tri(root, tuft, root.lerp(at, 0.28), "leaf2", shade, sway)


def conifer(p, lod, age):
    # age 0 young, 1 mature, 2 old. Many drooping, star-edged tiers, widest
    # low down; the old tree's crown starts high, thins and ends in a dead snag.
    H, base, R, trunk_r = CONIFER[age]
    rng = p.plan(age)
    if lod == 2:
        # Four stacked four-sided pyramids, turned 45 degrees each: the tiers'
        # stepped outline in 16 faces, sloped like LOD0's tiers so they hold as much snow.
        tiers = _conifer_plan(age, 4)
        p.bend_up = 0.05  # measured: the CARD's mean colour under snow then matches LOD0's
        for i, (z, r, stretch, spire) in enumerate(tiers):
            zt = H if spire else tiers[i + 1][0] + 0.35 * (tiers[i + 1][0] - z)
            ring = _card_ring(4, r * 1.12, z, turn=math.pi / 4 * i + 0.4 * age)
            for k in range(4):
                p.tri(ring[k], ring[(k + 1) % 4], (0.0, 0.0, zt), "leaf2", (0.74 + 0.08 * i) * [1.0, 0.84, 0.94, 0.76][k])
        return
    n = [[7, 4], [13, 8], [14, 8]][age][lod]
    tiers = _conifer_plan(age, n)
    p.tube((0, 0, -0.4), (0, 0, H * 0.8), trunk_r, trunk_r * 0.3, 5 if lod == 0 else 4, "bark",
           lambda co: 0.32 + 0.33 * _clamp01(co.z / (base + 1.5)), cap=False)
    for i, (z, r, stretch, spire) in enumerate(tiers):
        if lod == 0:
            npts = 5 if spire else max(5, min(11, int(round(4.0 + r * 1.9))))
        else:
            npts = 4 if (spire or r < 1.0) else 5
        _conifer_tier(p, rng, z, r, stretch, spire, npts, lod, i / max(n - 1, 1), age)
    if age == 2 and lod == 0:
        # A dead snag above the crown and two bare branches below it.
        p.tube((0, 0, H * 0.86), (0.35, 0.1, H * 1.05), 0.16, 0.0, 4, "bark", 0.75, cap=False)
        for a, zz in ((0.6, 0.17), (3.4, 0.23)):
            p.tube((0, 0, H * zz), (math.cos(a) * 2.6, math.sin(a) * 2.6, H * zz + 0.9), 0.13, 0.0, 4, "bark", 0.7, cap=False)


# Broadleaves: height, crown centre z, crown radius across, crown half-height, trunk radius, fork height, limbs.
BROADLEAF = {0: (5.0, 3.5, 1.7, 1.45, 0.14, 1.7, 2), 1: (12.0, 8.0, 4.8, 3.6, 0.42, 3.4, 3), 2: (15.0, 10.3, 5.6, 4.1, 0.8, 3.8, 4)}


def _crown_shade(cz, rz, ctr, rad, squash):
    # A lump lit on top and dark below, inside a crown dark at its base.
    def f(co):
        local = _clamp01((co.z - (ctr.z - rad * squash)) / (2.0 * rad * squash))
        crown = _clamp01((co.z - (cz - rz)) / (1.7 * rz))
        return (0.5 + 0.5 * local) * (0.5 + 0.5 * crown)
    return f


def _leaf_sprays(p, lumps, squash, count, length, sway):
    # Fold each blade along its midrib. Place fans on the shell with a
    # separate seed so adding leaves never moves a branch or changes another LOD.
    rng = p.plan(931)
    for c, rad, slot in lumps:
        phase = rng.uniform(0, math.tau)
        size = min(length, rad * 0.68)
        for j in range(count):
            a = phase + j * 2.39996
            z = rng.uniform(-0.62, 0.98)
            reach = math.sqrt(1.0 - z * z)
            root = c + Vector((reach * math.cos(a), reach * math.sin(a), z * squash)) * rad * 0.83
            for k in range(5):
                angle = a + (k - 2) * 0.63
                span = size * rng.uniform(0.74, 1.24)
                out = Vector((math.cos(angle), math.sin(angle), z * 0.65 + rng.uniform(-0.35, 0.65)))
                across = Vector((-out.y, out.x, 0.0)) * (span * 0.27)
                tip = root + out * span
                centre = root.lerp(tip, 0.46) - Vector((0, 0, span * 0.12))
                tint = "leaf2" if k % 2 else slot
                p.tri(root, tip, centre + across, tint, 0.97, sway)
                p.tri(root, centre - across, tip, tint, 0.81, sway)


def broadleaf(p, lod, age):
    # A crown of many small lumps (a cauliflower cloud) on a trunk that forks
    # into limbs you can see beneath it.
    H, cz, rx, rz, trunk_r, fork_z, n_limbs = BROADLEAF[age]
    rng = p.plan(age)
    turn = rng.uniform(0, math.tau)
    if lod == 2:
        # A six-sided double cone over a three-sided trunk: 15 faces. Its
        # normals lean down a little: measured, its mean colour in snow then
        # matches the lumps' (lit and white on top, green beneath).
        p.bend_up = -0.33
        ring = _card_ring(6, rx * (1.16 if age else 0.98), cz - rz * 0.05, turn, wobble=0.07)
        top, bottom = (0.0, 0.0, H), (0.0, 0.0, cz - rz * 0.85)
        for k in range(6):
            p.tri(ring[k], ring[(k + 1) % 6], top, "leaf2", [0.95, 0.82, 0.9, 0.74, 0.88, 0.8][k])
            p.tri(ring[(k + 1) % 6], ring[k], bottom, "leaf", 0.4)
        p.tube((0, 0, 0), bottom, trunk_r * 1.4, 0.0, 3, "bark", 0.45, cap=False)
        return
    # Trunk and limbs.
    seg = 5 if lod == 0 else (4 if age else 3)
    trunk_shade = lambda co: 0.32 + 0.3 * _clamp01(co.z / fork_z)
    fork = Vector((0, 0, fork_z))
    p.tube((0, 0, -0.4), fork, trunk_r, trunk_r * 0.78, seg, "bark", trunk_shade, cap=False)
    limbs = []
    for j in range(n_limbs):
        a = turn + j / n_limbs * math.tau + rng.uniform(-0.3, 0.3)
        end = Vector((math.cos(a) * rx * 0.42, math.sin(a) * rx * 0.42, cz - rz * 0.2 + rng.uniform(0, 0.6)))
        limbs.append((a, end))
        if lod == 0 or age > 0:
            p.tube(fork - Vector((0, 0, 0.3)), end, trunk_r * 0.62, trunk_r * 0.32, 4 if lod == 0 else 3, "bark", 0.45, cap=False)
        if lod == 0 and age > 0:
            for s in (-1, 1):
                b = a + s * 0.55
                tip = Vector((math.cos(b) * rx * 0.62, math.sin(b) * rx * 0.62, cz + rz * rng.uniform(-0.05, 0.35)))
                p.tube(end, tip, trunk_r * 0.3, trunk_r * 0.12, 4, "bark", 0.5, cap=False)
    if lod == 0:
        # Spread the foliage around the forked limbs, with gaps over the crotches.
        n = [9, 30, 38][age]
        lumps = []
        for i in range(n):
            k = (i + 0.5) / n
            z = 1.0 - 1.55 * k          # 1 (top) down to -0.55 (the crown's flatter underside)
            rr = math.sqrt(max(0.0, 1.0 - z * z))
            a = turn + i * 2.39996 + rng.uniform(-0.2, 0.2)
            spread = rr * rx * (0.78 + 0.15 * math.cos(n_limbs * (a - turn)))
            c = Vector((math.cos(a) * spread, math.sin(a) * spread, cz + (z * 0.74 + rng.uniform(-0.21, 0.17)) * rz))
            lumps.append((c, rx * rng.uniform(0.22, 0.36), "leaf2" if z + rng.uniform(-0.35, 0.35) > 0.05 else "leaf"))
        for j in range(3 if age else 1):
            a = turn + j * 2.1
            c = Vector((math.cos(a) * rx * 0.25, math.sin(a) * rx * 0.25, cz - rz * 0.05))
            lumps.append((c, rx * 0.55, "leaf"))
    else:
        if age == 0:
            lumps = [(Vector((math.cos(turn + s * math.pi) * rx * 0.3, math.sin(turn + s * math.pi) * rx * 0.3, cz + 0.1 * s)), rx * 0.78,
                      "leaf2" if s else "leaf") for s in (0, 1)]
        else:
            lumps = [(Vector((0, 0, cz + rz * 0.34)), rx * 0.68, "leaf2")]
            m = [0, 4, 6][age]
            for j in range(m):
                a = turn + (j + 0.5) / m * math.tau
                lumps.append((Vector((math.cos(a) * rx * 0.56, math.sin(a) * rx * 0.56, cz - rz * 0.12)), rx * 0.6,
                              "leaf" if j % 2 else "leaf2"))
    squash = 0.70
    sway = lambda co: 0.25 + 0.5 * _clamp01((co.z - cz + rz) / (2 * rz))
    for c, rad, slot in lumps:
        shade = _crown_shade(cz, rz, c, rad, squash)
        p.blob(c, rad, 1, slot, squash=squash, rough=0.32, shade=shade, sway=sway)
        # Break the outline of each large branch with overlapping leaf clusters.
        for j in range(2 if lod else 8):
            a = rng.random() * math.tau
            tip = c + Vector((math.cos(a), math.sin(a), rng.uniform(-0.44, 0.63))) * (rad * 0.84)
            p.blob(tip, rad * rng.uniform(0.27, 0.52), 1, slot, squash=0.71, rough=0.38,
                   shade=shade, sway=sway)
    if not lod:
        _leaf_sprays(p, lumps, squash, 7, 0.62, sway)
    if age == 2 and lod == 0:
        # Exposed roots.
        for k in range(4):
            a = turn + k / 4 * math.tau
            p.tube((0, 0, 0.7), (math.cos(a) * 1.9, math.sin(a) * 1.9, -0.25), 0.3, 0.06, 4, "bark", 0.4, cap=False)


# Palms: crown height, lean, frond length.
PALM = {0: (1.0, 0.0, 2.3), 1: (9.5, 1.6, 5.0), 2: (15.0, 2.6, 4.6)}


def _palm_spine(top, a, e, L, t):
    # A frond's midrib at t in [0, 1]: out along azimuth a at elevation e, arching down.
    h = Vector((math.cos(a), math.sin(a), 0.0))
    return top + h * (math.cos(e) * L * t * (1.0 - 0.12 * t)) + Vector((0, 0, math.sin(e) * L * t - 0.5 * L * t * t))


def palm(p, lod, age):
    # A ringed, leaning trunk and a crown of arching fronds, each a midrib of
    # sawtooth leaflets folded down from it; the old palm keeps a skirt of dead fronds.
    H, lean, L = PALM[age]
    rng = p.plan(age)
    turn = rng.uniform(0, math.tau)
    top = Vector((lean, 0.0, H))
    if lod == 2:
        # A three-sided trunk and five fronds, each two folded faces: 13 faces.
        p.tube((0, 0, 0), top, 0.4 if age else 0.25, 0.0, 3, "bark", 0.55, cap=False)
        for k in range(5):
            a = turn + k / 5 * math.tau
            e = math.radians((35 if age else 60) - 12 * (k % 3))
            tip = _palm_spine(top, a, e, L, 1.0)
            mid = _palm_spine(top, a, e, L, 0.5)
            side = Vector((-math.sin(a), math.cos(a), 0.0)) * L * (0.26 if age else 0.2)
            fold = Vector((0, 0, -L * 0.1))
            up = Vector((0, 0, 1))
            _tri_up(p, top, tip, mid + side + fold, up, "leaf2", 0.92)
            _tri_up(p, top, tip, mid - side + fold, up, "leaf", 0.7)
        return
    # Trunk: ringed segments, each wider at its foot.
    segs = [2, 7, 9][age] if lod == 0 else [1, 3, 4][age]
    r0 = [0.2, 0.3, 0.32][age]
    pts = [Vector((lean * (i / segs) ** 2, 0.0, H * i / segs)) for i in range(segs + 1)]
    for i in range(segs):
        rr = r0 * (1.0 - 0.25 * i / segs)
        u = (i + 0.5) / segs
        p.tube(pts[i] - Vector((0, 0, 0.3 if i == 0 else 0.0)), pts[i + 1], rr * 1.18, rr * 0.9, 6 if lod == 0 else 4, "bark",
               0.42 + 0.4 * u - 0.15 * _clamp01((u - 0.8) / 0.2), cap=False)
    n = [8, 10, 9][age] if lod == 0 else [5, 7, 7][age]
    S = 7 if lod == 0 else 3
    up = Vector((0, 0, 1))
    for k in range(n):
        a = turn + k * 2.39996
        q = (k * 0.618034) % 1.0
        e = math.radians(48 - 72 * q) if age else math.radians(70 - 45 * q)
        upper = q < 0.45
        slot = "leaf2" if upper else "leaf"
        lit = 1.0 if upper else 0.78
        prev = _palm_spine(top, a, e, L, 0.0)
        for s in range(S):
            t1 = (s + 1) / S
            nxt = _palm_spine(top, a, e, L, t1)
            fwd = (nxt - prev).normalized()
            side = fwd.cross(up)
            if side.length < 1e-4:
                side = Vector((-math.sin(a), math.cos(a), 0.0))
            side.normalize()
            nrm = side.cross(fwd)
            w = L * (0.21 if lod == 0 else 0.25) * math.sin(math.pi * (0.1 + 0.85 * (s + 0.5) / S)) ** 0.7
            seglen = (nxt - prev).length
            for sg in (-1, 1):
                tip = nxt + fwd * seglen * 0.45 + side * (w * sg) - nrm * (w * 0.45)
                _tri_up(p, prev, nxt, tip, nrm, slot, lit * (0.6 + 0.4 * t1), 0.2 + 0.8 * t1)
            prev = nxt
    if age == 2:
        # Dead fronds hanging against the trunk.
        for k in range(5 if lod == 0 else 3):
            a = turn + 0.4 + k / (5 if lod == 0 else 3) * math.tau
            h = Vector((math.cos(a), math.sin(a), 0.0))
            side = Vector((-math.sin(a), math.cos(a), 0.0)) * 0.45
            base_ = top + h * 0.3 - Vector((0, 0, 0.2))
            end = top + h * 0.95 - Vector((0, 0, 2.6))
            p.quad(base_ - side * 0.3, base_ + side * 0.3, end + side, end - side, "thatch", 0.55, 0.2)
    if lod == 0 and age >= 1:
        for k in range(3):
            a = turn + k * 2.1
            p.blob(top + Vector((math.cos(a) * 0.34, math.sin(a) * 0.34, -0.42)), 0.24, 1, "timber", rough=0.1,
                   shade=0.55, sway=0.0)


def _bush(p, lod, rng, rx, rz, n0, n1, z0=0.0):
    # A rounded bush of lumps on the ground (rx across, rz high).
    cz = z0 + rz * 0.5
    turn = rng.uniform(0, math.tau)
    lumps = []
    if lod == 0:
        for i in range(n0):
            k = (i + 0.5) / n0
            z = 1.0 - 1.3 * k
            rr = math.sqrt(max(0.0, 1.0 - z * z))
            a = turn + i * 2.39996 + rng.uniform(-0.25, 0.25)
            c = Vector((math.cos(a) * rr * rx * 0.62, math.sin(a) * rr * rx * 0.62, cz + z * rz * 0.38))
            lumps.append((c, rx * rng.uniform(0.34, 0.44), "leaf2" if z > rng.uniform(-0.2, 0.4) else "leaf"))
    else:
        lumps.append((Vector((0, 0, cz + rz * 0.12)), rx * 0.67, "leaf2"))
        for j in range(n1 - 1):
            a = turn + j / (n1 - 1) * math.tau
            lumps.append((Vector((math.cos(a) * rx * 0.5, math.sin(a) * rx * 0.5, cz - rz * 0.08)), rx * 0.6,
                          "leaf" if j % 2 else "leaf2"))
    sq = rz / rx * 0.95
    if not lod:
        _leaf_sprays(p, lumps, sq, 4, 0.39, 0.45)
    for c, rad, slot in lumps:
        p.blob(c, rad, 1, slot, squash=sq, rough=0.22, sway=lambda co: 0.15 + 0.45 * _clamp01((co.z - z0) / rz),
               shade=lambda co, c=c, rad=rad, sq=sq: (0.55 + 0.45 * _clamp01((co.z - c.z + rad * sq) / (2 * rad * sq)))
               * (0.55 + 0.45 * _clamp01((co.z - z0) / rz)))
    return turn


def scrub(p, lod, age):
    # Young and mature: lumpy bushes, the mature one with dead twigs poking
    # out. Old: the savanna's flat-topped thorn tree.
    rng = p.plan(age)
    if age < 2:
        rx, rz = (1.25, 1.2) if age == 0 else (2.2, 2.2)
        if lod == 2:
            ring = _card_ring(5, rx * (1.04 if age == 0 else 1.12), rz * 0.42, rng.uniform(0, math.tau), wobble=0.08)
            for k in range(5):
                p.tri(ring[k], ring[(k + 1) % 5], (0.0, 0.0, rz * 1.02), "leaf2", [0.95, 0.8, 0.9, 0.72, 0.86][k])
                p.tri(ring[(k + 1) % 5], ring[k], (0.0, 0.0, 0.02), "leaf", 0.45)
            return
        turn = _bush(p, lod, rng, rx, rz, [9, 15][age], [3, 5][age])
        if age == 1 and lod == 0:
            for j in range(4):
                a = turn + j * 1.7
                p.tube((math.cos(a) * 0.4, math.sin(a) * 0.4, 0.4), (math.cos(a) * rx * 0.95, math.sin(a) * rx * 0.95, rz * 1.15),
                       0.06, 0.0, 3, "bark", 0.7, cap=False)
        return
    # The thorn tree.
    turn = rng.uniform(0, math.tau)
    crown_z, crown_r = 4.4, 4.0
    if lod == 2:
        ring = _card_ring(6, crown_r, crown_z, turn, wobble=0.08)
        for k in range(6):
            p.tri(ring[k], ring[(k + 1) % 6], (0.0, 0.0, crown_z + 0.8), "leaf2", [0.95, 0.82, 0.9, 0.74, 0.88, 0.8][k])
            p.tri(ring[(k + 1) % 6], ring[k], (0.0, 0.0, crown_z - 0.5), "leaf", 0.4)
        p.tube((0, 0, 0), (0.2, 0, crown_z - 0.4), 0.32, 0.0, 3, "bark", 0.5, cap=False)
        return
    fork = Vector((0.2, 0.0, 2.2))
    p.tube((0, 0, -0.3), fork, 0.27, 0.19, 5 if lod == 0 else 3, "bark", lambda co: 0.38 + 0.3 * _clamp01(co.z / 2.2), cap=False)
    for j in range(3 if lod == 0 else 2):
        a = turn + j / 3 * math.tau + rng.uniform(-0.25, 0.25)
        end = Vector((math.cos(a) * 2.1, math.sin(a) * 2.1, crown_z - 0.35))
        p.tube(fork, end, 0.16, 0.07, 5 if lod == 0 else 3, "bark", 0.5, cap=False)
        if lod == 0:
            twig = Vector((math.cos(a + 0.6) * 3.2, math.sin(a + 0.6) * 3.2, crown_z - 0.1))
            p.tube(end * 0.6 + fork * 0.4, twig, 0.08, 0.02, 4, "bark", 0.55, cap=False)
    # A flat canopy in layers: a broad lower layer, a smaller one on top.
    if lod == 0:
        layer = [(Vector((0, 0, crown_z)), 1.7, "leaf")]
        for j in range(7):
            a = turn + j / 7 * math.tau + rng.uniform(-0.15, 0.15)
            layer.append((Vector((math.cos(a) * 2.6, math.sin(a) * 2.6, crown_z + rng.uniform(-0.12, 0.12))), rng.uniform(1.3, 1.6),
                          "leaf" if j % 3 == 0 else "leaf2"))
        for j in range(3):
            a = turn + 0.5 + j / 3 * math.tau
            layer.append((Vector((math.cos(a) * 1.1, math.sin(a) * 1.1, crown_z + 0.45)), 1.35, "leaf2"))
    else:
        layer = [(Vector((math.cos(turn + j / 3 * math.tau) * 1.8, math.sin(turn + j / 3 * math.tau) * 1.8, crown_z + 0.1)), 2.75,
                  "leaf2" if j else "leaf") for j in range(3)]
    if not lod:
        _leaf_sprays(p, layer, 0.24, 9, 0.51, 0.5)
    for c, rad, slot in layer:
        p.blob(c, rad, 1, slot, squash=0.24, rough=0.2, sway=0.5,
               shade=lambda co, c=c, rad=rad: 0.4 + 0.6 * _clamp01((co.z - c.z + rad * 0.24) / (rad * 0.48)) ** 0.8)


# --- Fields, pens -----------------------------------------------------------------------------

def crop_field(p, lod, state):
    # 20 x 12 m: ripe (standing rows with heads), harvested (stubble and
    # stooks), fallow (ploughed furrows, weeds).
    W, D = 20.0, 12.0
    rows = 8 if lod == 0 else 4
    p.quad((-W / 2, -D / 2, 0.0), (W / 2, -D / 2, 0.0), (W / 2, D / 2, 0.0), (-W / 2, D / 2, 0.0), "soil", 0.8)
    rng = p.rng
    for r in range(rows):
        y = -D / 2 + (r + 0.5) * D / rows
        w = D / rows * 0.42
        if state == 0:  # ripe
            h = 1.1
            a, b = (-W / 2 + 0.3, y - w, 0.0), (W / 2 - 0.3, y - w, 0.0)
            c, d = (W / 2 - 0.3, y, h), (-W / 2 + 0.3, y, h)
            p.quad(a, b, c, d, "crop", lambda co: 0.6 + 0.4 * co.z / 1.1, sway=lambda co: co.z / 1.1)
            a2, b2 = (W / 2 - 0.3, y + w, 0.0), (-W / 2 + 0.3, y + w, 0.0)
            p.quad(a2, b2, d, c, "crop", lambda co: 0.6 + 0.4 * co.z / 1.1, sway=lambda co: co.z / 1.1)
            # Heads: a pale band along each ridge.
            p.quad((-W / 2 + 0.3, y - w * 0.3, h * 0.86), (W / 2 - 0.3, y - w * 0.3, h * 0.86), (W / 2 - 0.3, y, h + 0.12),
                   (-W / 2 + 0.3, y, h + 0.12), "grain", 1.0, sway=1.0)
            p.quad((W / 2 - 0.3, y + w * 0.3, h * 0.86), (-W / 2 + 0.3, y + w * 0.3, h * 0.86), (-W / 2 + 0.3, y, h + 0.12),
                   (W / 2 - 0.3, y, h + 0.12), "grain", 1.0, sway=1.0)
        elif state == 1:  # harvested: short stubble ridges
            h = 0.18
            p.quad((-W / 2 + 0.3, y - w, 0.01), (W / 2 - 0.3, y - w, 0.01), (W / 2 - 0.3, y, h), (-W / 2 + 0.3, y, h), "grain", 0.75)
            p.quad((W / 2 - 0.3, y + w, 0.01), (-W / 2 + 0.3, y + w, 0.01), (-W / 2 + 0.3, y, h), (W / 2 - 0.3, y, h), "grain", 0.75)
        else:  # fallow: furrows of turned soil
            h = 0.28
            p.quad((-W / 2 + 0.3, y - w, 0.0), (W / 2 - 0.3, y - w, 0.0), (W / 2 - 0.3, y, h), (-W / 2 + 0.3, y, h), "soil", 0.62)
            p.quad((W / 2 - 0.3, y + w, 0.0), (-W / 2 + 0.3, y + w, 0.0), (-W / 2 + 0.3, y, h), (W / 2 - 0.3, y, h), "soil", 1.0)
    if state == 1:
        # Stooks: sheaves stood together to dry.
        for k in range(9 if lod == 0 else 4):
            x = -W / 2 + 2.0 + (k % 5) * 4.0 + rng.uniform(-0.5, 0.5)
            y = -D / 4 + (k // 5) * D / 2 + rng.uniform(-0.6, 0.6)
            p.tube((x, y, 0.0), (x, y, 1.5), 0.55, 0.08, 6 if lod == 0 else 4, "grain", ground_ao(1.5, 0.6))
    if state == 2 and lod == 0:
        for k in range(10):
            x, y = rng.uniform(-W / 2 + 1, W / 2 - 1), rng.uniform(-D / 2 + 1, D / 2 - 1)
            p.blob((x, y, 0.25), 0.4, 1, "leaf2", squash=0.6, rough=0.3, sway=0.6)


def fence_ring(p, lod, radius, n_posts, gaps=(), lean=0.0, rails=2, slot="timber"):
    rng = p.rng
    pts = []
    for k in range(n_posts):
        a = k / n_posts * math.tau
        pts.append(Vector((math.cos(a) * radius, math.sin(a) * radius, 0)))
    for k, pt in enumerate(pts):
        if k in gaps:
            continue
        tl = Vector((rng.uniform(-lean, lean), rng.uniform(-lean, lean), 1.3))
        p.tube(pt + Vector((0, 0, -0.3)), pt + tl, 0.09, 0.07, 4 if lod == 0 else 3, slot, 0.7, cap=lod == 0)
    if lod == 1:
        rails = 1
    for k in range(n_posts):
        if k in gaps or (k + 1) % n_posts in gaps:
            continue
        a, b = pts[k], pts[(k + 1) % n_posts]
        for r in range(rails):
            z = 0.45 + r * 0.55
            p.tube(a + Vector((0, 0, z)), b + Vector((0, 0, z - (0.25 if lean > 0.3 and k % 3 == 0 else 0))), 0.05, 0.05, 3, slot, 0.8, cap=False)


def pen(p, lod, state):
    # A livestock pen: settled (whole fence, a shelter, a trough), worn
    # (gaps, sagging), abandoned (a few leaning posts, grown over).
    if state == 0:
        fence_ring(p, lod, 6.0, 14 if lod == 0 else 8)
        p.box((3.0, 3.6, 1.14), (3.95, 2.56, 0.21), "thatch", tilt=(-0.25, 'X'))
        if not lod:
            for x in (1.4, 2.2, 3.0, 3.8, 4.6):
                p.box((x, 3.6, 1.0), (0.12, 2.68, 0.13), "timber", 0.69, tilt=(-0.25, 'X'))
            for z in (0.23, 0.5, 0.77):
                p.box((3.0, 4.6, z), (3.34, 0.08, 0.23), "timber", 0.73)
        for dx in (-1.6, 1.6):
            p.tube((3.0 + dx, 2.6, 0), (3.0 + dx, 2.6, 1.3), 0.08, 0.08, 4, "timber", 0.7)
            p.tube((3.0 + dx, 4.6, 0), (3.0 + dx, 4.6, 0.8), 0.08, 0.08, 4, "timber", 0.7)
        p.box((-2.0, -1.5, 0.2), (1.8, 0.5, 0.4), "timber", 0.68)
        if not lod:
            for y in (-1.73, -1.27):
                p.box((-2, y, 0.51), (1.88, 0.08, 0.28), "timber")
            for x in (-2.86, -1.14):
                p.box((x, -1.5, 0.52), (0.09, 0.44, 0.24), "timber")
            for x in (-2.52, -2.0, -1.48):
                p.blob((x, -1.5, 0.54), 0.25, 1, "thatch", squash=0.8, stretch=(1.6, 0.85))
        p.quad((-2.0, 0, 0.02), (2.0, 0, 0.02), (2.0, 4.0, 0.02), (-2.0, 4.0, 0.02), "soil", 0.75)
    elif state == 1:
        fence_ring(p, lod, 6.0, 14 if lod == 0 else 8, gaps=(3, 9), lean=0.25)
        p.box((3.0, 3.6, 0.9), (3.6, 2.2, 0.1), "thatch", 0.7, tilt=(0.45, 'X'))
        p.tube((1.4, 2.6, 0), (1.4, 2.6, 1.2), 0.08, 0.08, 4, "timber", 0.6)
    else:
        fence_ring(p, lod, 6.0, 14 if lod == 0 else 8, gaps=(1, 2, 4, 5, 7, 8, 10, 12), lean=0.6, rails=1, slot="timber")
        if lod == 0:
            for k in range(6):
                a = k * 1.1
                p.blob((math.cos(a) * 4.0, math.sin(a) * 4.0, 0.2), 0.7, 1, "moss", squash=0.5, rough=0.3, sway=0.4)


# --- Buildings ----------------------------------------------------------------------------------

def walls_box(p, cx, cy, w, d, h, slot, rot=0.0, gaps=None, broken=0.0):
    # Four walls (no floor or ceiling); `broken` lowers the far wall's top unevenly.
    R = Matrix.Rotation(rot, 3, 'Z')
    def P(x, y, z):
        v = R @ Vector((x, y, z))
        return (cx + v.x, cy + v.y, v.z)
    hw, hd = w / 2, d / 2
    corners = [(-hw, -hd), (hw, -hd), (hw, hd), (-hw, hd)]
    faces = []
    rng = p.rng
    for i in range(4):
        (x0, y0), (x1, y1) = corners[i], corners[(i + 1) % 4]
        t0 = h * (1.0 - broken * rng.uniform(0.3, 0.9)) if broken and i >= 2 else h
        t1 = h * (1.0 - broken * rng.uniform(0.3, 0.9)) if broken and i >= 1 else h
        faces += p.quad(P(x0, y0, -0.3), P(x1, y1, -0.3), P(x1, y1, t1), P(x0, y0, t0), slot,
                        lambda co, h=h: 0.55 + 0.45 * max(0.0, min(1.0, co.z / h)))
        faces += p.quad(P(x1, y1, -0.3), P(x0, y0, -0.3), P(x0, y0, t0), P(x1, y1, t1), slot, 0.4)  # inside
    return faces


def door(p, cx, cy, rot, w, h, depth_off, slot="char"):
    R = Matrix.Rotation(rot, 3, 'Z')
    def P(x, y, z):
        v = R @ Vector((x, y, z))
        return (cx + v.x, cy + v.y, v.z)
    p.quad(P(-w / 2, depth_off, 0.0), P(w / 2, depth_off, 0.0), P(w / 2, depth_off, h), P(-w / 2, depth_off, h), slot, 0.5)


def hut(p, lod, state):
    # A farmstead hut: 5 x 4 m, daub walls, a steep thatched gable.
    w, d, h = 5.0, 4.0, 2.2
    if state < 2:
        walls_box(p, 0, 0, w, d, h, "daub")
        # Gable ends.
        for sgn in (-1, 1):
            x = sgn * w / 2
            p.tri((x, -d / 2, h), (x, d / 2, h), (x, 0, h + 2.6), "daub", 0.8, both=True)
        p.gable_roof(0, 0, w, d, h - 0.3, h + 2.7, "thatch", over=0.55, rot=0.0) if False else None
        # Roof ridge along x.
        hw, hd, over = w / 2 + 0.6, d / 2 + 0.6, 0.6
        e0, e1, e2, e3 = (-hw, -hd, h - 0.35), (hw, -hd, h - 0.35), (hw, hd, h - 0.35), (-hw, hd, h - 0.35)
        r0, r1 = (-hw, 0, h + 2.75), (hw, 0, h + 2.75)
        if state == 0:
            p.quad(e0, e1, r1, r0, "thatch", 1.0)
            p.quad(e2, e3, r0, r1, "thatch", 0.92)
        else:
            # Worn: a sagging, patched roof with a hole showing rafters.
            mid0, mid1 = (0.6, -hd * 0.45, h + 1.55), (-1.2, -hd * 0.5, h + 1.4)
            p.quad(e0, (0.4, -hd, h - 0.45), (0.4, 0, h + 2.55), r0, "thatch", 0.85)
            p.quad((1.6, -hd, h - 0.35), e1, r1, (1.6, 0, h + 2.65), "thatch", 0.8)
            p.quad(e2, e3, r0, r1, "thatch", 0.78)
            for x in (0.6, 1.0, 1.4):
                p.tube((x, -hd + 0.2, h - 0.3), (x, -0.1, h + 2.6), 0.07, 0.07, 3, "timber", 0.5)
            p.quad((-0.6, -hd * 0.8, h + 0.4), (0.4, -hd * 0.8, h + 0.4), (0.4, -hd * 0.3, h + 1.7), (-0.6, -hd * 0.3, h + 1.7), "moss", 0.8)
        p.quad(r1, r0, e0, e1, "thatch", 0.35)
        p.quad(r0, r1, e2, e3, "thatch", 0.35)
        door(p, 0.0, -d / 2 - 0.02, 0.0, 1.0, 1.7, 0.0)
        if lod == 0:
            # Smoke-hole cap, a woodpile and a bench of turned soil by the door.
            p.box((-1.6, 0, h + 2.6), (0.6, 0.6, 0.5), "daub", 0.7)
            for k in range(4):
                p.tube((w / 2 + 0.5, -1.2 + k * 0.32, 0.2 + (k % 2) * 0.28), (w / 2 + 0.5, -1.2 + k * 0.32 + 0.02, 0.2 + (k % 2) * 0.28),
                       0.16, 0.16, 5, "timber", 0.7) if False else p.box((w / 2 + 0.6, -1.0 + k * 0.38, 0.25 + (k % 2) * 0.3), (0.9, 0.34, 0.3), "timber", 0.75)
            if state == 1:
                p.box((-w / 2 - 0.4, 1.0, 0.6), (0.3, 1.6, 1.2), "timber", 0.6, tilt=(0.35, 'Y'))  # a prop against the wall
    else:
        # Abandoned: roofless, a wall fallen in, the ridge beam on the ground.
        walls_box(p, 0, 0, w, d, h, "daub", broken=0.75)
        p.tube((-2.6, -0.4, 0.2), (2.2, 1.0, 1.6), 0.13, 0.13, 4, "timber", 0.6)
        for x in (-1.5, 0.0, 1.5):
            p.tube((x, -d / 2, h * 0.9), (x + 0.2, 0.2, 0.3), 0.07, 0.07, 3, "timber", 0.45)
        if lod == 0:
            for k in range(5):
                a = k * 1.3
                p.blob((math.cos(a) * 2.6, math.sin(a) * 2.2, 0.3), 0.6, 1, "moss" if k % 2 else "rock", squash=0.5, rough=0.35, sway=0.3)


def hall(p, lod, state):
    # A long hall: 14 x 7 m, timber posts, a high hipped roof, a porch.
    w, d, h = 14.0, 7.0, 3.0
    broken = 0.7 if state == 2 else 0.0
    walls_box(p, 0, 0, w, d, h, "timber" if state < 2 else "timber", broken=broken)
    if lod == 0:
        for k in range(7):
            x = -w / 2 + k * w / 6
            for y in (-d / 2 - 0.15, d / 2 + 0.15):
                p.box((x, y, h / 2 - 0.15), (0.35, 0.3, h + 0.3), "bark", ground_ao(h, 0.5))
    if state < 2:
        hw, hd = w / 2 + 0.8, d / 2 + 0.8
        z0, z1 = h - 0.2, h + 4.2
        e0, e1, e2, e3 = (-hw, -hd, z0), (hw, -hd, z0), (hw, hd, z0), (-hw, hd, z0)
        r0, r1 = (-hw + 2.8, 0, z1), (hw - 2.8, 0, z1)
        sl = "thatch"
        if state == 0:
            p.quad(e0, e1, r1, r0, sl, 1.0)
        else:
            p.quad(e0, (2.0, -hd, z0 - 0.2), (1.5, 0, z1 - 0.3), r0, sl, 0.82)
            p.quad((4.0, -hd, z0), e1, r1, (4.0, 0, z1 - 0.1), sl, 0.78)
            for x in (2.4, 3.0, 3.6):
                p.tube((x, -hd + 0.3, z0), (x, 0, z1 - 0.2), 0.09, 0.09, 3, "timber", 0.5)
        p.quad(e2, e3, r0, r1, sl, 0.92)
        p.tri(e1, e2, r1, sl, 0.96)
        p.tri(e3, e0, r0, sl, 0.88)
        p.quad(r1, r0, e0, e1, sl, 0.3)
        p.quad(r0, r1, e2, e3, sl, 0.3)
        # Crossed gable finials, carved and painted.
        for sx in (-1, 1):
            x = sx * (hw - 2.8)
            p.tube((x, 0, z1 - 0.2), (x + sx * 0.6, -0.5, z1 + 1.0), 0.09, 0.05, 4, "paint", 0.9)
            p.tube((x, 0, z1 - 0.2), (x + sx * 0.6, 0.5, z1 + 1.0), 0.09, 0.05, 4, "paint", 0.9)
        door(p, 0.0, -d / 2 - 0.03, 0.0, 2.0, 2.4, 0.0, "char")
        if lod == 0:
            # Porch over the door.
            p.box((0, -d / 2 - 1.2, 2.6), (3.4, 2.2, 0.12), "thatch", 0.8, tilt=(-0.25, 'X'))
            for x in (-1.5, 1.5):
                p.tube((x, -d / 2 - 2.1, 0), (x, -d / 2 - 2.1, 2.6), 0.12, 0.12, 4, "timber", 0.7)
            # Hearth smoke-louvre on the ridge.
            p.box((0, 0, z1 + 0.25), (1.4, 1.0, 0.6), "timber", 0.6)
    else:
        for k in range(3):
            p.tube((-4.0 + k * 4.0, -2.0, 0.3), (-2.0 + k * 4.0, 2.5, 1.8 - k * 0.4), 0.18, 0.18, 4, "timber", 0.6)
        if lod == 0:
            for k in range(8):
                p.blob((-6 + k * 1.7, -3.2 + (k % 3) * 2.8, 0.25), 0.7, 1, "moss" if k % 3 else "rock", squash=0.45, rough=0.35, sway=0.3)


def granary(p, lod, state):
    # A round granary raised on staddle stones, with a conical thatch.
    r, h = 2.2, 2.4
    seg = 12 if lod == 0 else 7
    for k in range(6):
        a = k / 6 * math.tau
        x, y = math.cos(a) * r * 0.75, math.sin(a) * r * 0.75
        p.tube((x, y, -0.2), (x, y, 0.9), 0.18, 0.14, 5 if lod == 0 else 4, "stone", 0.7)
        if lod == 0:
            p.tube((x, y, 0.85), (x, y, 1.0), 0.42, 0.42, 6, "stone", 0.85)  # the cap that keeps rats out
    if state == 2:
        p.tube((0, 0, 1.0), (0, 0, 1.15), r, r, seg, "timber", 0.6)
        p.tube((0, 0, 1.15), (0.3, 0, 2.0), r * 0.98, r * 0.94, seg, "daub", 0.55, cap=False)
        for k in range(4):
            a = k * 1.6
            p.tube((math.cos(a) * r, math.sin(a) * r, 1.6), (math.cos(a) * r * 0.2, math.sin(a) * r * 0.2, 3.0), 0.08, 0.08, 3, "timber", 0.5)
        if lod == 0:
            p.blob((0.4, 0.3, 0.3), 1.0, 1, "moss", squash=0.4, rough=0.3)
        return
    p.tube((0, 0, 1.0), (0, 0, 1.0 + h), r, r * 1.05, seg, "daub", lambda co: 0.6 + 0.4 * (co.z - 1.0) / h, cap=False)
    p.tube((0, 0, 1.0), (0, 0, 1.12), r + 0.1, r + 0.1, seg, "timber", 0.6)
    roof_top = 1.0 + h + 2.6 - (0.5 if state == 1 else 0.0)
    p.tube((0, 0, 1.0 + h - 0.35), ((0.25 if state == 1 else 0.0), 0, roof_top), r * 1.38, 0.12, seg, "thatch", ground_ao(roof_top, 0.7))
    if lod == 0:
        for k in range(1, 6):
            t = k / 6
            z = 1 + h - 0.35 + t * (roof_top - 1 - h + 0.35)
            radius = r * 1.38 * (1 - t) + 0.12 * t
            x = 0.25 * t if state == 1 else 0.0
            p.tube((x, 0, z - 0.07), (x, 0, z + 0.17), radius + 0.18, radius - 0.18,
                   seg, "thatch", 0.76 + 0.04 * k, cap=False)
        for k in range(1, 7):
            p.box((0, -r - 1.4 + k * 1.2 / 7, k * 1.9 / 7), (0.62, 0.09, 0.08), "timber")
        p.box((0, -r - 0.07, 1.9), (0.8, 0.09, 1.0), "timber", 0.45)  # hatch
        p.tube((-0.25, -r - 1.4, 0.0), (-0.25, -r - 0.2, 1.9), 0.06, 0.06, 3, "timber", 0.7)  # ladder rails
        p.tube((0.25, -r - 1.4, 0.0), (0.25, -r - 0.2, 1.9), 0.06, 0.06, 3, "timber", 0.7)
        if state == 1:
            p.quad((0.6, -0.5, 4.0), (1.6, -0.2, 3.5), (1.6, 0.6, 3.5), (0.6, 0.3, 4.0), "moss", 0.8)


def warehouse(p, lod, state):
    # A port warehouse: 12 x 6 m on a stone plinth, plank walls, shingle roof, wide doors.
    w, d, h = 12.0, 6.0, 3.4
    p.prism([(-w / 2 - 0.3, -d / 2 - 0.3), (w / 2 + 0.3, -d / 2 - 0.3), (w / 2 + 0.3, d / 2 + 0.3), (-w / 2 - 0.3, d / 2 + 0.3)], -0.3, 0.6, "stone",
            ground_ao(0.6, 0.6))
    walls = walls_box(p, 0, 0, w, d, h + 0.6, "timber" if state < 2 else "timber", broken=0.65 if state == 2 else 0.0)
    if state < 2:
        z0, z1 = h + 0.4, h + 3.0
        hw, hd = w / 2 + 0.5, d / 2 + 0.5
        e0, e1, e2, e3 = (-hw, -hd, z0), (hw, -hd, z0), (hw, hd, z0), (-hw, hd, z0)
        r0, r1 = (-hw, 0, z1), (hw, 0, z1)
        p.quad(e0, e1, r1, r0, "rock", 0.95)
        if state == 0:
            p.quad(e2, e3, r0, r1, "rock", 0.88)
        else:
            p.quad(e2, (1.0, hd, z0), (1.0, 0, z1), r0, "rock", 0.8)
            p.quad((3.0, hd, z0 - 0.3), e3 if False else (hw, hd, z0), r1, (3.0, 0, z1 - 0.2), "rock", 0.75)
            p.quad((1.2, hd * 0.8, z0 + 0.4), (2.8, hd * 0.8, z0 + 0.3), (2.8, hd * 0.2, z1 - 0.5), (1.2, hd * 0.2, z1 - 0.4), "moss", 0.8)
        p.quad(r1, r0, e0, e1, "rock", 0.3)
        p.quad(r0, r1, e2, e3, "rock", 0.3)
        for sx in (-1, 1):
            x = sx * w / 2
            p.tri((x, -d / 2, h + 0.6), (x, d / 2, h + 0.6), (x, 0, z1 - 0.1), "timber", 0.8, both=True)
        door(p, 0.0, -d / 2 - 0.03, 0.0, 3.2, 2.8, 0.0, "char")
        if lod == 0:
            # A hoist beam over the door with a rope.
            p.box((0, -d / 2 - 0.9, h + 0.9), (0.3, 2.0, 0.3), "timber", 0.7)
            p.tube((0, -d / 2 - 1.8, h + 0.8), (0, -d / 2 - 1.8, 1.4), 0.04, 0.04, 3, "rope", 0.9, sway=0.3)
            # Plank lines.
            for k in range(5):
                z = 1.2 + k * 0.6
                p.box((0, -d / 2 - 0.02, z), (w, 0.04, 0.06), "bark", 0.6)
    else:
        for k in range(3):
            p.tube((-4.0 + k * 3.5, -2.0, 0.8), (-3.0 + k * 3.5, 2.0, 2.4), 0.16, 0.16, 4, "timber", 0.6)


# --- Boats --------------------------------------------------------------------------------------

def hull(p, L, B, D, seg, slot="timber", shade=1.0, rise=0.5):
    # A double-ended plank hull along y (bow +y): stations across its length.
    rings = []
    n = seg
    for i in range(n + 1):
        t = i / n
        y = (t - 0.5) * L
        half = math.sin(t * math.pi) ** 0.7
        bw = B * 0.5 * half
        sheer = D + rise * (2 * abs(t - 0.5)) ** 2.2
        keel = -D * 0.15 * half
        ring = [
            (-bw, y, sheer), (-bw * 0.85, y, D * 0.35), (-bw * 0.45, y, keel * 0.3 + 0.02), (0.0, y, keel),
            (bw * 0.45, y, keel * 0.3 + 0.02), (bw * 0.85, y, D * 0.35), (bw, y, sheer),
        ]
        rings.append([p.bm.verts.new(v) for v in ring])
    faces = []
    for i in range(n):
        a, b = rings[i], rings[i + 1]
        for k in range(len(a) - 1):
            faces.append(p.bm.faces.new((a[k], b[k], b[k + 1], a[k + 1])))
    p.paint(faces, slot, lambda co: 0.5 + 0.5 * max(0.0, min(1.0, co.z / (D + rise))))
    # Inside, darker (seen from above).
    inner = []
    for i in range(n):
        a, b = rings[i], rings[i + 1]
        for k in range(len(a) - 1):
            va = [p.bm.verts.new(a[k + 1].co), p.bm.verts.new(b[k + 1].co), p.bm.verts.new(b[k].co), p.bm.verts.new(a[k].co)]
            inner.append(p.bm.faces.new(va))
    p.paint(inner, "bark", 0.55)
    # A painted strake along the sheer.
    return faces


def boat(p, lod, kind):
    seg = 10 if lod == 0 else 5
    if kind == 0:
        # A rowing boat, 6 m: thwarts and oars shipped.
        hull(p, 6.0, 1.6, 0.7, seg, rise=0.35)
        if lod == 0:
            for y in (-1.2, 0.2, 1.4):
                p.box((0, y, 0.48), (1.3, 0.25, 0.06), "timber", 0.85)
            for sx in (-1, 1):
                p.tube((sx * 0.5, -1.8, 0.6), (sx * 0.3, 2.4, 0.62), 0.04, 0.04, 3, "timber", 0.9)
                p.box((sx * 0.35, 2.5, 0.62), (0.16, 0.6, 0.03), "timber", 0.9)
            p.box((0, 0.0, 0.72), (0.08, 5.0, 0.06), "paint", 0.9)
    elif kind == 1:
        # A sailing hull, 14 m: a deck, a mast, a square sail set and a steering oar.
        hull(p, 14.0, 3.6, 1.4, seg, rise=1.0)
        p.box((0, 0, 1.25), (2.4, 9.0, 0.08), "timber", 0.8)
        p.tube((0, 0.6, 1.2), (0, 0.6, 10.5), 0.16, 0.1, 6 if lod == 0 else 4, "bark", 0.8)
        p.tube((-3.4, 0.5, 9.4), (3.4, 0.5, 9.4), 0.09, 0.09, 4, "bark", 0.8)
        # The sail, bellied forward: a curved sheet.
        cols = 4 if lod == 0 else 2
        rows = 3 if lod == 0 else 1
        grid = []
        for r_ in range(rows + 1):
            row = []
            for c_ in range(cols + 1):
                u, v = c_ / cols, r_ / rows
                x = (u - 0.5) * 6.6
                z = 9.3 - v * 6.4
                y = 0.65 + 0.9 * math.sin(u * math.pi) * math.sin((0.15 + 0.85 * v) * math.pi * 0.5)
                row.append(p.bm.verts.new((x, y, z)))
            grid.append(row)
        sail = []
        for r_ in range(rows):
            for c_ in range(cols):
                sail.append(p.bm.faces.new((grid[r_][c_], grid[r_][c_ + 1], grid[r_ + 1][c_ + 1], grid[r_ + 1][c_])))
                sail.append(p.bm.faces.new([p.bm.verts.new(v.co) for v in (grid[r_ + 1][c_], grid[r_ + 1][c_ + 1], grid[r_][c_ + 1], grid[r_][c_])]))
        p.paint(sail, "cloth", lambda co: 0.75 + 0.25 * (co.z - 2.9) / 6.4, sway=0.0)
        if lod == 0:
            # A painted stripe on the sail and the steering oar aft.
            p.box((0, 1.45, 6.2), (6.4, 0.05, 0.9), "paint", 0.85)
            p.tube((1.5, -6.0, 2.2), (1.9, -7.6, -0.3), 0.08, 0.08, 4, "timber", 0.8)
            p.box((1.9, -7.7, -0.1), (0.1, 0.6, 1.2), "timber", 0.8)
            # Cargo: bales lashed amidships.
            for k in range(4):
                p.box((-0.6 + (k % 2) * 1.2, -2.6 - (k // 2) * 1.1, 1.65), (1.0, 0.9, 0.75), "rope" if k % 3 else "grain", 0.8)
    else:
        # A moored boat, 9 m: mast up, sail furled to the yard, low in the water, a mooring line ashore.
        hull(p, 9.0, 2.4, 0.95, seg, rise=0.6)
        p.tube((0, 0.4, 0.8), (0, 0.4, 7.0), 0.12, 0.08, 5 if lod == 0 else 4, "bark", 0.8)
        p.tube((-2.2, 0.4, 6.4), (2.2, 0.4, 6.4), 0.07, 0.07, 4, "bark", 0.8)
        p.tube((-2.0, 0.42, 6.15), (2.0, 0.42, 6.15), 0.22, 0.22, 6 if lod == 0 else 4, "cloth", 0.8)  # the furled sail
        if lod == 0:
            p.tube((0, 4.6, 0.9), (0.6, 9.0, 0.2), 0.04, 0.04, 3, "rope", 0.85, sway=0.0)  # bow line
            p.tube((0, -4.6, 0.9), (-0.4, -8.0, 0.2), 0.04, 0.04, 3, "rope", 0.85, sway=0.0)
            p.box((0.0, -1.0, 0.82), (1.6, 0.3, 0.06), "timber", 0.8)
            p.box((0.0, 1.8, 0.82), (1.6, 0.3, 0.06), "timber", 0.8)
            for k in range(2):
                p.blob((0.3 - k * 0.6, -2.5, 0.95), 0.35, 1, "rope", squash=0.6, rough=0.15, smooth=False)


# --- Props ---------------------------------------------------------------------------------------

def rope_coil(p, lod):
    turns = 4 if lod == 0 else 2
    seg = 14 if lod == 0 else 8
    side = 6 if lod == 0 else 3
    pts = []
    for i in range(turns * seg + 1):
        t = i / seg
        a = t * math.tau
        r = 0.32 + 0.05 * (t % 1.0 > 0.5) - 0.012 * t
        pts.append(Vector((math.cos(a) * r, math.sin(a) * r, 0.05 + 0.065 * t)))
    for i in range(len(pts) - 1):
        p.tube(pts[i], pts[i + 1], 0.045, 0.045, side, "rope", lambda co: 0.6 + 0.4 * co.z / 0.35, cap=False)
    # The loose end.
    p.tube(pts[-1], pts[-1] + Vector((0.4, 0.2, -0.3)), 0.045, 0.045, side, "rope", 0.8, sway=0.6)


def basket(p, lod):
    seg = 14 if lod == 0 else 6
    p.tube((0, 0, 0.0), (0, 0, 0.55), 0.3, 0.38, seg, "rope", lambda co: 0.55 + 0.45 * co.z / 0.55, cap=False)
    p.tube((0, 0, 0.55), (0, 0, 0.0), 0.37, 0.29, seg, "bark", 0.45, cap=False)  # inside
    p.tube((0, 0, 0.0), (0, 0, 0.02), 0.3, 0.3, seg, "rope", 0.5)
    if lod == 0:
        p.tube((0, 0, 0.53), (0, 0, 0.6), 0.4, 0.4, seg, "timber", 0.85, cap=False)  # rim
        # Fish or grain heaped inside.
        p.blob((0, 0, 0.5), 0.28, 1, "grain", squash=0.35, rough=0.25)


def dock_post(p, lod):
    seg = 8 if lod == 0 else 4
    p.tube((0, 0, -0.8), (0, 0, 1.4), 0.2, 0.17, seg, "timber", ground_ao(1.4, 0.35))
    p.tube((0, 0, 1.4), (0, 0, 1.5), 0.17, 0.08, seg, "bark", 0.8)
    if lod == 0:
        for k in range(3):
            z = 0.8 + k * 0.08
            p.tube((0, 0, z), (0, 0, z + 0.07), 0.23, 0.23, seg, "rope", 0.85, cap=False)
        p.tube((0.2, 0, 0.9), (0.9, 0.3, 0.1), 0.035, 0.035, 3, "rope", 0.85)
        p.blob((0.0, 0.0, -0.3), 0.35, 1, "moss", squash=0.5, rough=0.2)


def river_skiff(p, lod):
    # Flat, wide floor for a heavy load and a short draft. A stern sweep
    # reads as a working boat even when the finer lashings drop out at LOD1.
    hull(p, 8.0, 2.4, 0.72, 8 if lod == 0 else 5, rise=0.45)
    p.box((0, 0.1, 0.53), (1.55, 4.5, 0.10), "timber", 0.72)
    p.box((0, 0.3, 0.96), (1.40, 2.9, 0.76), "cloth", 0.88)
    for y in (-0.57, 1.02):
        p.box((0, y, 1.36), (1.45, 0.13, 0.07), "rope", 0.85)
    p.tube((0.14, -2.1, 1.14), (1.16, -4.05, 0.29), 0.055, 0.055, 4, "timber", 0.83)
    p.box((1.20, -4.16, 0.29), (0.37, 0.69, 0.09), "timber", 0.94, rot_z=0.45)
    if lod == 0:
        for x in (-0.91, 0.91):
            p.box((x, 1.7, 0.83), (0.12, 1.8, 0.12), "paint", 0.82)
        p.box((0, 2.62, 0.64), (1.14, 0.31, 0.12), "timber", 0.9)


def river_landing(p, lod):
    # The low front faces the channel, along +Y. Steps rise toward dry land.
    for i in range(6 if lod == 0 else 3):
        n = 6 if lod == 0 else 3
        p.box((0.07 * (i % 2), 2.5 - (i + 0.5) * 5 / n, 0.22 + i * 0.52 / n),
              (2.65, 4.92 / n, 0.24), "timber", 0.93 - 0.06 * (i % 3))
    for x in (-1.06, 1.06):
        p.tube((x, 1.92, -0.58), (x, 1.92, 1.08), 0.19, 0.15, 5 if lod == 0 else 4, "bark", 0.92)
        if lod == 0:
            p.tube((x, 1.92, 0.65), (x, 1.92, 0.81), 0.22, 0.20, 5, "rope", 0.92)
    p.box((0, -2.30, 0.15), (2.9, 0.5, 0.4), "stone", 0.80)


def river_transfer(p, lod):
    # Bundles and broad baskets staged on a sledge at the landward end.
    p.box((0, 0, 0.18), (2.2, 2.5, 0.30), "timber", 0.82)
    for x in (-0.76, 0.76):
        p.box((x, 0, 0.08), (0.22, 2.9, 0.18), "bark", 0.82)
    for x, y, colour in [(-0.50, 0.56, "grain"), (0.52, 0.55, "rope"), (0.0, -0.56, "cloth")]:
        p.tube((x, y, 0.32), (x, y, 0.99), 0.37, 0.46, 7 if lod == 0 else 4, colour, 0.9)
        if lod == 0:
            p.box((x, y, 1.01), (0.12, 0.76, 0.09), "rope", 0.93)


# --- Ways ----------------------------------------------------------------------------------------

def track(p, lod):
    # 10 m of track: two wheel ruts and a grass strip between, laid along y.
    L, W = 10.0, 3.0
    p.quad((-W / 2, -L / 2, 0.0), (W / 2, -L / 2, 0.0), (W / 2, L / 2, 0.0), (-W / 2, L / 2, 0.0), "soil", 0.9)
    if lod == 0:
        for x in (-0.7, 0.7):
            p.quad((x - 0.22, -L / 2, 0.01), (x + 0.22, -L / 2, 0.01), (x + 0.22, L / 2, 0.01), (x - 0.22, L / 2, 0.01), "soil", 0.6)
        p.quad((-0.3, -L / 2, 0.03), (0.3, -L / 2, 0.03), (0.3, L / 2, 0.03), (-0.3, L / 2, 0.03), "crop", 0.85)
        for k in range(3):
            y = -L / 2 + 1.5 + k * 3.4
            p.blob((W / 2 + 0.2, y, 0.1), 0.35, 1, "leaf2", squash=0.5, rough=0.3, sway=0.5)


def paved(p, lod):
    # 10 m of paved road, 4 m wide: setts in courses, kerbs.
    L, W = 10.0, 4.0
    p.quad((-W / 2, -L / 2, 0.0), (W / 2, -L / 2, 0.0), (W / 2, L / 2, 0.0), (-W / 2, L / 2, 0.0), "rock", 0.75)
    for sx in (-1, 1):
        p.box((sx * (W / 2 + 0.15), 0, 0.08), (0.3, L, 0.26), "stone", 0.85)
    if lod == 0:
        rows, cols = 10, 4
        for r in range(rows):
            for c in range(cols):
                off = 0.5 * (r % 2)
                x0 = -W / 2 + (c + off) * W / cols
                x1 = min(x0 + W / cols - 0.08, W / 2)
                if x0 >= W / 2 - 0.1:
                    continue
                y0 = -L / 2 + r * L / rows + 0.04
                y1 = y0 + L / rows - 0.08
                p.quad((x0 + 0.04, y0, 0.05), (x1, y0, 0.05), (x1, y1, 0.05), (x0 + 0.04, y1, 0.05), "stone",
                       0.8 + 0.2 * p.rng.random())


def arcade(p, lod):
    # A repeating 14 m bay. The deck and coping meet flush at each joint.
    n = 6 if lod else 16
    p.box((0, 0, 0.87), (4.28, 14, 0.26), "stone")
    for side in (-1, 1):
        x = side * 1.95
        p.box((x, 0, 1.11), (0.29, 14, 0.23), "stone", 0.78)
        p.box((x, 0, 1.77), (0.13, 14, 0.14), "timber", 0.74)
        for j in range(4):
            p.box((x, -5.25 + j * 3.5, 1.48), (0.22, 0.22, 0.7), "stone")
    for i in range(n):
        a, b = i * math.pi / n, (i + 1) * math.pi / n
        y0, y1 = -7 * math.cos(a), -7 * math.cos(b)
        z0, z1 = -2.85 + 3.04 * math.sin(a), -2.85 + 3.04 * math.sin(b)
        p.quad((-2, y0, z0), (-2, y1, z1), (2, y1, z1), (2, y0, z0), "stone", 0.47)
        for x in (-2, 2):
            points = [(x, y0, z0), (x, y1, z1), (x, y1, 0.75), (x, y0, 0.75)]
            if x < 0:
                points.reverse()
            p.quad(*points, "stone", 0.73)
            if not lod:
                # Individual facing stones follow the curve of the soffit.
                xx = x * 1.024
                face = [(xx, y0, z0), (xx, y1, z1), (xx, y1, z1 + 0.49), (xx, y0, z0 + 0.49)]
                if x < 0:
                    face.reverse()
                p.quad(*face, "stone", 0.89 + 0.05 * (i % 3))


def bridge(p, lod):
    # A stone arch bridge, 14 m span along y, 4 m wide.
    L, W = 14.0, 4.0
    seg = 8 if lod == 0 else 4
    top = []
    under = []
    for i in range(seg + 1):
        t = i / seg
        y = (t - 0.5) * L
        z_top = 1.2 + 1.3 * math.sin(t * math.pi)
        z_arch = -0.4 + 2.0 * max(0.0, math.sin(min(max((t - 0.12) / 0.76, 0.0), 1.0) * math.pi))
        top.append((y, z_top))
        under.append((y, z_arch))
    for sx in (-1, 1):
        x = sx * W / 2
        for i in range(seg):
            (y0, t0), (y1, t1) = top[i], top[i + 1]
            (_, u0), (_, u1) = under[i], under[i + 1]
            a, b, c, d = (x, y0, u0), (x, y1, u1), (x, y1, t1), (x, y0, t0)
            if sx < 0:
                p.quad(b, a, d, c, "stone", lambda co: 0.6 + 0.4 * max(0, co.z) / 2.5)
            else:
                p.quad(a, b, c, d, "stone", lambda co: 0.6 + 0.4 * max(0, co.z) / 2.5)
            # Parapet.
            p.quad((x, y0, t0), (x, y1, t1), (x, y1, t1 + 0.8), (x, y0, t0 + 0.8), "stone", 0.9, both=True)
            p.quad((x - sx * 0.3, y0, t0 + 0.8), (x - sx * 0.3, y1, t1 + 0.8), (x, y1, t1 + 0.8), (x, y0, t0 + 0.8), "stone", 1.0, both=True)
    for i in range(seg):
        (y0, t0), (y1, t1) = top[i], top[i + 1]
        (_, u0), (_, u1) = under[i], under[i + 1]
        p.quad((-W / 2, y0, t0), (W / 2, y0, t0), (W / 2, y1, t1), (-W / 2, y1, t1), "rock", 0.85)
        p.quad((W / 2, y0, u0), (-W / 2, y0, u0), (-W / 2, y1, u1), (W / 2, y1, u1), "rock", 0.35)


# --- Walls ---------------------------------------------------------------------------------------

def stone_wall(p, lod, kind):
    # 10 m of drystone wall along y; kind 0 a field wall, 1 a terrace step, 2 a wall with a gate.
    L = 10.0
    rng = p.rng
    n = 10 if lod == 0 else 3
    if kind == 1:
        # A terrace step: a battered retaining wall with soil on top.
        H = 1.6
        prof = []
        for i in range(n + 1):
            y = (i / n - 0.5) * L
            prof.append((y, H + (rng.uniform(-0.08, 0.08) if lod == 0 else 0)))
        for i in range(n):
            (y0, h0), (y1, h1) = prof[i], prof[i + 1]
            p.quad((0.0, y0, -0.3), (0.0, y1, -0.3), (-0.45, y1, h1), (-0.45, y0, h0), "stone",
                   lambda co: 0.55 + 0.45 * max(0, co.z) / H)
            p.quad((-0.45, y0, h0), (-0.45, y1, h1), (-3.0, y1, h1 + 0.05), (-3.0, y0, h0 + 0.05), "soil", 0.95)
        if lod == 0:
            for k in range(4):
                p.blob((-1.6, -3.6 + k * 2.4, h0 + 0.3), 0.5, 1, "crop", squash=0.7, rough=0.3, sway=0.6)
        return
    H = 1.2
    gate = kind == 2
    for i in range(n):
        y0 = (i / n - 0.5) * L
        y1 = ((i + 1) / n - 0.5) * L
        if gate and lod == 0 and 4 <= i <= 5:
            continue
        h0 = H + (rng.uniform(-0.12, 0.12) if lod == 0 else 0)
        h1 = H + (rng.uniform(-0.12, 0.12) if lod == 0 else 0)
        w0, w1 = 0.35, 0.22
        shade = lambda co: 0.55 + 0.45 * max(0.0, co.z) / H
        p.quad((w0, y0, -0.2), (w0, y1, -0.2), (w1, y1, h1), (w1, y0, h0), "stone", shade)
        p.quad((-w0, y1, -0.2), (-w0, y0, -0.2), (-w1, y0, h0), (-w1, y1, h1), "stone", shade)
        p.quad((-w1, y0, h0), (w1, y0, h0), (w1, y1, h1), (-w1, y1, h1), "rock", 0.95)  # cope stones
    if gate and lod == 0:
        y0, y1 = (4 / n - 0.5) * L, (6 / n - 0.5) * L
        for y in (y0, y1):
            p.box((0, y, 0.75), (0.5, 0.4, 1.5), "stone", 0.85)
        for z in (0.4, 0.8, 1.2):
            p.box((0, (y0 + y1) / 2, z), (0.08, (y1 - y0) - 0.4, 0.1), "timber", 0.85)
        p.box((0, (y0 + y1) / 2, 0.8), (0.08, 0.1, 1.0), "timber", 0.8, tilt=(0.6, 'X'))
    if lod == 0:
        p.blob((0.5, -L / 2 + 1.0, 0.15), 0.35, 1, "moss", squash=0.5, rough=0.3, sway=0.3)


# --- Rocks ---------------------------------------------------------------------------------------
#
# Rocks are convex hulls of points spread over ellipsoids (Part.stone):
# faceted low-poly stone, like game/assets/inspiration/natural-stones.png.
# Each rock function takes lod 0, 1 or 2 (2 = the CARD: at most 12 faces over
# the variant's outline). Tops are kept flat enough for the game's snow to
# cap them, and every stone darkens toward its foot (the crevices between
# stones and the ground), since scenery gets little other occlusion.
# Slots: "rock" (grey granite, red-brown in hot deserts), "stone" (paler:
# limestone, sandstone), "char" (basalt's darkest), "moss" (grown-over tops).


def _rk(p, i):
    # A stone's own random stream, the same in every LOD.
    return random.Random(p.seed * 31 + i)


def _rock_set(p, lod, stones, card):
    # stones: (centre, radii, points at LOD0, at LOD1 (0: left out), slot, stone() options).
    # card: (centre, radii, slot, options): one hull of 8 points.
    if lod == 2:
        c, r, slot, kw = card
        p.stone(c, r, 8, slot, rng=_rk(p, 999), jitter=0.05, **kw)
        return
    for i, (c, r, n0, n1, slot, kw) in enumerate(stones):
        n = n0 if lod == 0 else n1
        if n:
            p.stone(c, r, n, slot, rng=_rk(p, i), **kw)


def _cobble(p, c, rad, squash, slot, stretch=(1.0, 1.0)):
    # A water-rounded stone, smooth-shaded, sunk a little into the ground.
    top = c[2] + rad * squash
    return p.blob(c, rad, 1, slot, squash=squash, rough=0.1, smooth=True, stretch=stretch,
                  shade=lambda co: 0.4 + 0.6 * _clamp01(co.z / max(top, 1e-3)) ** 0.7)


def _scatter(rng, groups, L, W):
    # Stones in a band L long (x) and about W wide (y), biggest first, not piled
    # into each other. groups: (count, smallest radius, largest radius).
    out = []
    for n, rmin, rmax in groups:
        placed = 0
        for _ in range(600):
            if placed >= n:
                break
            r = rng.uniform(rmin, rmax)
            x = rng.uniform(-L / 2 + r, L / 2 - r)
            y = max(-W / 2 + r * 0.5, min(W / 2 - r * 0.5, rng.gauss(0.0, W / 4)))
            if all((x - ox) ** 2 + (y - oy) ** 2 > (r + orr) ** 2 * 0.62 for ox, oy, orr in out):
                out.append((x, y, r))
                placed += 1
    return out


def bank_stones(p, lod, kind):
    # Rounded stones that line a river bank, in a band along x (the bank):
    # kind 0 pebbles, 1 cobbles, 2 boulders among cobbles.
    rng = p.plan(kind)
    L, W, H = [(5.0, 2.0, 0.4), (6.5, 2.6, 0.7), (8.0, 3.2, 1.5)][kind]
    groups = [[(14, 0.28, 0.55)], [(8, 0.5, 0.9), (5, 0.25, 0.42)], [(3, 1.05, 1.5), (5, 0.4, 0.75)]][kind]
    stones = _scatter(rng, groups, L, W)
    if lod == 2:
        p.stone((0, 0, 0), (L * 0.5, W * 0.45, H), 8, "rock", rng=_rk(p, 999), jitter=0.05, flat_top=0.35)
        return
    keep = [9, 8, 6][kind] if lod == 1 else len(stones)
    for i, (x, y, r) in enumerate(stones[:keep]):
        srng = _rk(p, i)
        slot = "stone" if srng.random() < 0.35 else "rock"
        sq = srng.uniform(0.5, 0.7)
        rot = srng.uniform(0, math.pi)
        if lod == 0 and r < 1.0:
            _cobble(p, (x, y, r * sq * 0.55), r, sq, slot, stretch=(srng.uniform(1.0, 1.3), 1.0))
        else:
            n = (22 if lod == 0 else 10) if r >= 1.0 else 6
            p.stone((x, y, r * sq * 0.35), (r * 1.15, r, r * sq), n, slot, rng=srng, rot=rot, flat_top=0.15)


def boulder(p, lod, kind):
    # kind 0 a rounded granite boulder with chips at its foot, 1 a slab tor
    # (two flat-topped slabs), 2 a split boulder with moss on top.
    if kind == 0:
        _rock_set(p, lod, [
            ((0, 0, 0.85), (1.75, 1.5, 1.3), 40, 14, "rock", {"flat_top": 0.15}),
            ((1.75, -0.95, 0.2), (0.6, 0.5, 0.45), 14, 6, "rock", {}),
            ((-1.6, 0.95, 0.15), (0.45, 0.4, 0.35), 12, 0, "stone", {}),
        ], ((0.1, 0, 0.45), (2.2, 1.85, 1.75), "rock", {"flat_top": 0.2}))
    elif kind == 1:
        _rock_set(p, lod, [
            ((0, 0, 0.5), (2.3, 1.5, 0.75), 30, 12, "stone", {"flat_top": 0.45, "tilt": (0.1, 'Y')}),
            ((0.5, 0.25, 1.45), (1.5, 1.1, 0.55), 24, 10, "stone", {"flat_top": 0.5, "rot": 0.5, "floor": 1.0}),
            ((-2.0, 0.7, 0.15), (0.5, 0.4, 0.3), 10, 0, "rock", {}),
        ], ((0.2, 0.1, 0.5), (2.45, 1.65, 1.7), "stone", {"flat_top": 0.4}))
    else:
        stones = [((s * 0.64, 0, 0.9), (0.62, 1.35, 1.25), 30, 12, "rock", {"rot": s * 0.08, "flat_top": 0.2}) for s in (-1, 1)]
        if lod == 0:
            stones.append(((-0.5, 0.2, 1.95), (0.55, 0.85, 0.18), 12, 0, "moss", {"floor": 1.85}))
        _rock_set(p, lod, stones, ((0, 0, 0.55), (1.6, 1.5, 1.75), "rock", {"flat_top": 0.25}))


def _grounded(stones, sink):
    # Roots each stone in the ground: one that stands on it (no floor of its
    # own) runs `sink` below z = 0; one stacked on others drops its lower half
    # to there as well, so nothing hangs over a gap however the slope falls.
    out = []
    for c, r, n0, n1, slot, kw in stones:
        kw = dict(kw)
        if "floor" in kw:
            kw.pop("floor")
            kw["base"] = -sink
        else:
            kw["sink"] = sink
        out.append((c, r, n0, n1, slot, kw))
    return out


def outcrop(p, lod, kind):
    # Granite on forest rises: kind 0 a tor (stacked rounded blocks), 1 a
    # ledge (stepped flat slabs), 2 a crag (jagged spires). Each runs about
    # 15% of its height into the ground.
    if kind == 0:
        _rock_set(p, lod, _grounded([
            ((0, 0, 0.9), (3.0, 2.4, 1.3), 26, 9, "rock", {"flat_top": 0.35}),
            ((-2.7, 0.9, 0.7), (1.7, 1.5, 1.1), 20, 8, "rock", {"flat_top": 0.3, "rot": 0.7}),
            ((2.5, -0.6, 0.6), (1.5, 1.3, 0.9), 18, 7, "rock", {"flat_top": 0.3, "rot": 1.9}),
            ((0.3, 0.2, 2.55), (2.1, 1.8, 0.85), 22, 8, "rock", {"flat_top": 0.4, "rot": 0.5, "floor": 1.85}),
            ((0.0, 0.45, 3.7), (1.4, 1.2, 0.65), 18, 7, "rock", {"flat_top": 0.4, "rot": 1.1, "floor": 3.2}),
            ((3.6, 1.6, 0.25), (0.6, 0.5, 0.4), 12, 0, "rock", {}),
            ((-1.2, -2.6, 0.2), (0.5, 0.45, 0.35), 10, 0, "stone", {}),
        ], 0.65), ((0, 0.1, 0.2), (4.3, 3.0, 4.3), "rock", {"flat_top": 0.2, "sink": 0.65}))
    elif kind == 1:
        _rock_set(p, lod, _grounded([
            ((0, 0, 0.35), (4.5, 2.8, 0.65), 24, 9, "rock", {"flat_top": 0.6}),
            ((0.9, 0.3, 1.0), (3.4, 2.2, 0.5), 22, 8, "rock", {"flat_top": 0.6, "rot": 0.15, "floor": 0.6}),
            ((1.6, 0.5, 1.55), (2.2, 1.6, 0.45), 18, 7, "rock", {"flat_top": 0.6, "rot": -0.2, "floor": 1.15}),
            ((-1.8, -0.6, 1.05), (0.8, 0.7, 0.5), 12, 5, "stone", {"floor": 0.8}),
            ((-4.3, 1.4, 0.2), (0.6, 0.5, 0.4), 10, 0, "rock", {}),
        ], 0.4), ((0.4, 0.2, 0.4), (4.7, 3.0, 1.7), "rock", {"flat_top": 0.45, "sink": 0.4}))
    else:
        _rock_set(p, lod, _grounded([
            ((0, 0, 0), (1.5, 1.3, 4.4), 22, 8, "rock", {"jitter": 0.25}),
            ((1.8, 0.8, 0), (1.1, 1.0, 3.1), 18, 7, "rock", {"jitter": 0.25, "rot": 0.9}),
            ((-1.5, 0.9, 0), (1.0, 0.9, 2.5), 16, 6, "rock", {"jitter": 0.25, "rot": 2.1}),
            ((0.6, -1.5, 0), (0.9, 0.8, 1.7), 14, 5, "stone", {"jitter": 0.25}),
            ((-2.3, -1.1, 0.15), (0.6, 0.5, 0.4), 10, 0, "rock", {}),
        ], 0.65), ((0.1, 0.05, 0), (2.7, 2.2, 4.5), "rock", {"sink": 0.65}))


def scree(p, lod, kind):
    # Broken rock: kind 0 talus (a fan of angular stones), 1 gravel (a low
    # spread), 2 an erratic (a big stranger of a boulder on chock stones).
    rng = p.plan(kind)
    if kind == 2:
        _rock_set(p, lod, [
            ((0, 0, 1.35), (2.2, 1.8, 1.6), 40, 14, "stone", {"flat_top": 0.2, "floor": 0.25, "tilt": (0.12, 'X')}),
            ((-1.0, 0.4, 0.15), (0.55, 0.5, 0.45), 10, 5, "rock", {}),
            ((1.1, -0.3, 0.15), (0.5, 0.45, 0.4), 10, 5, "rock", {}),
            ((0.2, 1.3, 0.1), (0.4, 0.4, 0.35), 8, 0, "rock", {}),
        ], ((0, 0, 0.5), (2.4, 2.0, 2.6), "stone", {"flat_top": 0.2}))
        return
    L, W, H = [(6.0, 4.5, 0.9), (5.0, 4.0, 0.4)][kind]
    groups = [[(3, 0.7, 0.95), (16, 0.3, 0.6)], [(24, 0.15, 0.4)]][kind]
    stones = _scatter(rng, groups, L, W)
    if lod == 2:
        p.stone((0, 0, 0), (L * 0.5, W * 0.42, H), 8, "rock", rng=_rk(p, 999), jitter=0.05, flat_top=0.3)
        return
    keep = [10, 10][kind] if lod == 1 else len(stones)
    for i, (x, y, r) in enumerate(stones[:keep]):
        srng = _rk(p, i)
        n = (14 if r > 0.65 else (8 if kind == 0 else 6)) if lod == 0 else (6 if r > 0.65 else 5)
        p.stone((x, y, r * 0.2), (r * 1.2, r, r * srng.uniform(0.5, 0.8)), n, "stone" if srng.random() < 0.3 else "rock",
                rng=srng, rot=srng.uniform(0, math.pi), jitter=0.3, flat_top=0.2)


def basalt(p, lod, kind):
    # Volcanic rock, dark: kind 0 columns (hexagonal prisms), 1 a small
    # cinder cone with its crater, 2 a lava flow (low ropy lobes).
    rng = p.plan(kind)
    if kind == 0:
        if lod == 2:
            p.stone((0, 0, 0), (2.2, 2.0, 3.6), 8, "rock", rng=_rk(p, 999), jitter=0.05, flat_top=0.35)
            return
        cells = [(0, 0), (1, 0), (0, 1), (-1, 1), (-1, 0), (0, -1), (1, -1), (2, -1), (2, 0), (1, 1), (-2, 1), (-1, 2)]
        rc = 0.55 if lod == 0 else 1.05
        if lod == 1:
            cells = [(0, 0), (1, 0), (-1, 1), (0, -1)]
        for i, (q, r_) in enumerate(cells):
            x = rc * 1.73 * (q + r_ / 2.0)
            y = rc * 1.5 * r_
            d = math.hypot(x, y)
            h = max(0.6, 3.4 - 1.0 * d + _rk(p, i).uniform(-0.5, 0.4))
            if lod == 1:
                h = max(0.8, 3.2 - 0.6 * d)
            pts = [(x + math.cos(k * math.pi / 3 + math.pi / 6) * rc * 0.98, y + math.sin(k * math.pi / 3 + math.pi / 6) * rc * 0.98) for k in range(6)]
            p.prism(pts, -0.3, h, "rock", shade=lambda co, h=h: 0.36 + 0.5 * _clamp01(co.z / h) ** 0.8)
        return
    if kind == 1:
        if lod == 2:
            p.stone((0, 0, 0), (4.6, 4.4, 2.5), 8, "rock", rng=_rk(p, 999), jitter=0.05, flat_top=0.4)
            return
        n = 10 if lod == 0 else 6
        base, rim, floor_ = [], [], []
        for k in range(n):
            a = k / n * math.tau
            j = rng.uniform(0.9, 1.1)
            base.append(p.bm.verts.new((math.cos(a) * 4.6 * j, math.sin(a) * 4.4 * j, -0.2)))
            rim.append(p.bm.verts.new((math.cos(a) * 1.8, math.sin(a) * 1.7, 2.4 + rng.uniform(-0.25, 0.2))))
            floor_.append(p.bm.verts.new((math.cos(a) * 0.9, math.sin(a) * 0.85, 1.6)))
        outer = [p.bm.faces.new((base[k], base[(k + 1) % n], rim[(k + 1) % n], rim[k])) for k in range(n)]
        p.paint(outer, "rock", lambda co: 0.4 + 0.5 * _clamp01(co.z / 2.4))
        inner = [p.bm.faces.new((rim[k], rim[(k + 1) % n], floor_[(k + 1) % n], floor_[k])) for k in range(n)]
        p.paint(inner, "char", 0.5)
        _ring_fan(p, floor_, (0, 0, 1.45), "char", 0.35)
        if lod == 0:
            for i in range(4):
                a = i * 1.7 + 0.3
                p.stone((math.cos(a) * 5.4, math.sin(a) * 5.0, 0.1), (0.5, 0.45, 0.4), 8, "rock", rng=_rk(p, i), jitter=0.3)
        return
    # A flow: low lobes, their tops nearly flat.
    lobes = [((0, 0, 0.1), (4.2, 1.8, 0.55)), ((-2.6, 1.6, 0.05), (2.4, 1.3, 0.45)), ((2.8, 1.3, 0.05), (2.0, 1.2, 0.5)),
             ((1.0, -1.9, 0.0), (2.6, 1.1, 0.4)), ((-2.2, -1.4, 0.0), (1.6, 1.0, 0.35))]
    _rock_set(p, lod, [(c, r, 18, 7, "rock", {"flat_top": 0.5, "rot": 0.3 * i, "jitter": 0.22, "lo": 0.3, "hi": 0.72})
                       for i, (c, r) in enumerate(lobes)], ((0, 0, 0), (4.6, 3.0, 0.65), "rock", {"flat_top": 0.4}))


def _strata(p, rng, layers, n, wobble=0.2, centre=(0.0, 0.0), lean=(0.0, 0.0), zt=None):
    # A flat-topped rock in layers (z0, z1, rx, ry, slot), each an uneven
    # n-gon prism a little smaller than the one below and shifted by `lean`
    # per layer, so each step shows a ledge and the outline stays ragged,
    # not a stacked cake. A first layer may start below z = 0 (it is rooted).
    turn = rng.uniform(0, math.tau)
    jit = [rng.uniform(1.0 - wobble, 1.0 + wobble) for _ in range(n)]
    zt = zt or layers[-1][1]
    for i, (z0, z1, rx, ry, slot) in enumerate(layers):
        ox = centre[0] + lean[0] * i + rng.uniform(-0.06, 0.06) * rx
        oy = centre[1] + lean[1] * i + rng.uniform(-0.06, 0.06) * ry
        pts = [(ox + math.cos(turn + (k + rng.uniform(-0.25, 0.25)) / n * math.tau) * rx * jit[k] * rng.uniform(0.86, 1.1),
                oy + math.sin(turn + (k + rng.uniform(-0.25, 0.25)) / n * math.tau) * ry * jit[k] * rng.uniform(0.86, 1.1)) for k in range(n)]
        p.prism(pts, z0, z1, slot, shade=lambda co, zt=zt: 0.42 + 0.58 * _clamp01(co.z / zt) ** 0.6)


def _apron(p, lod, i, centre, radii, sink, n0, n1, scree=()):
    # The rough talus a desert rock stands in: a low, wide, dark hull that
    # runs `sink` into the ground, with a few fallen blocks at its edge.
    n = n0 if lod == 0 else n1
    if n:
        p.stone((centre[0], centre[1], 0.0), radii, n, "rock", rng=_rk(p, 100 + i), sink=sink, jitter=0.28, lo=0.3, hi=0.78)
    if lod == 0:
        for j, (x, y, r) in enumerate(scree):
            srng = _rk(p, 120 + 10 * i + j)
            p.stone((x, y, 0.0), (r * 1.2, r, r * 0.8), 8, "soil" if j % 2 else "rock", rng=srng, sink=0.25, jitter=0.3,
                    rot=srng.uniform(0, math.pi), lo=0.35, hi=0.85)


def arid_rock(p, lod, kind):
    # Desert rock: a dark talus apron rooted below z = 0, a plain lower body,
    # and pale strata bands ("stone") only on the upper body. Kind 0 a mesa
    # (wide, flat-topped), 1 a butte (tall, leaning, an overhanging cap), 2
    # an arch, 3 a hoodoo (an eroded, pinched spire under a cap rock, and a
    # small one beside it), 4 stepped terraces climbing to one side.
    rng = p.plan(kind)
    if kind == 0:
        if lod == 2:
            p.stone((0, 0, 0), (5.8, 5.0, 8.8), 8, "rock", rng=_rk(p, 999), jitter=0.04, flat_top=0.55, sink=0.7)
            return
        _apron(p, lod, 0, (0, 0), (6.3, 5.5, 1.2), 0.7, 18, 8, ((6.0, 1.5, 0.7), (-5.2, -2.4, 0.6), (1.0, -5.6, 0.55), (-2.8, 4.6, 0.5)))
        if lod == 0:
            _strata(p, rng, [(-0.7, 1.7, 5.0, 4.3, "rock"), (1.7, 2.4, 4.8, 4.1, "stone"), (2.4, 3.5, 4.6, 3.9, "rock"),
                             (3.5, 3.85, 4.45, 3.75, "stone"), (3.85, 4.4, 4.25, 3.55, "rock")], 10)
        else:
            _strata(p, rng, [(-0.7, 2.4, 4.95, 4.25, "rock"), (2.4, 4.4, 4.5, 3.8, "rock")], 7)
        return
    if kind == 1:
        if lod == 2:
            p.stone((0.3, 0, 0), (3.1, 2.9, 12.7), 8, "rock", rng=_rk(p, 999), jitter=0.04, flat_top=0.5, sink=1.05)
            return
        _apron(p, lod, 0, (0, 0), (3.9, 3.6, 1.7), 1.05, 16, 7, ((3.6, -1.6, 0.6), (-3.0, 2.2, 0.55), (0.4, 3.8, 0.45)))
        if lod == 0:
            _strata(p, rng, [(-1.05, 2.6, 2.5, 2.3, "rock"), (2.6, 3.2, 2.4, 2.2, "stone"), (3.2, 4.6, 2.3, 2.1, "rock"),
                             (4.6, 5.0, 2.2, 2.0, "stone"), (5.0, 6.3, 2.05, 1.9, "rock"), (6.3, 7.0, 2.4, 2.2, "rock")], 8,
                    lean=(0.12, 0.04))
        else:
            _strata(p, rng, [(-1.05, 4.0, 2.45, 2.25, "rock"), (4.0, 7.0, 2.2, 2.05, "rock")], 6, lean=(0.35, 0.1))
        return
    if kind == 2:
        # The arch: two legs of stacked blocks, each in its own apron, and a span.
        if lod == 2:
            for i, s in enumerate((-1, 1)):
                p.stone((s * 2.9, 0, 0), (1.4, 1.2, 5.9), 4, "rock", rng=_rk(p, 990 + i), jitter=0.04, sink=0.7)
            p.quad((-3.2, -0.8, 4.3), (3.2, -0.8, 4.3), (3.2, 0.8, 4.4), (-3.2, 0.8, 4.4), "rock", 0.9)
            return
        for i, s in enumerate((-1, 1)):
            _apron(p, lod, i, (s * 3.0, 0), (2.0, 1.8, 0.9), 0.7, 10, 6)
        blocks = []
        for s in (-1, 1):
            for j, (z, r) in enumerate(((0.65, 1.2), (1.8, 1.0), (2.9, 0.95))):
                blocks.append(((s * 3.0 + rng.uniform(-0.15, 0.15), rng.uniform(-0.1, 0.1), z), (r, r * 0.85, 0.65), max(0.0, z - 0.6), j))
        for j in range(4):
            t = (j + 0.5) / 4
            x = (t - 0.5) * 6.4
            z = 3.75 + 0.55 * math.sin(t * math.pi)
            blocks.append(((x, 0, z), (1.05, 0.85, 0.55), z - 0.45, 3))
        if lod == 0:
            for i, (c, r, fl, j) in enumerate(blocks):
                kw = {"base": -0.7} if j == 0 else {"floor": fl}
                p.stone(c, r, 12, "stone" if j == 2 else "rock", rng=_rk(p, i), flat_top=0.3, jitter=0.2, **kw)
        else:
            for s in (-1, 1):
                p.stone((s * 3.0, 0, 0), (1.2, 1.0, 4.8), 8, "rock", rng=_rk(p, 60 + s), sink=0.7, flat_top=0.3)
            for s in (-1, 1):
                p.stone((s * 1.6, 0, 4.0), (2.0, 0.85, 0.6), 8, "rock", rng=_rk(p, 70 + s), base=3.3, flat_top=0.3)
        return
    if kind == 3:
        # A hoodoo: blocks stacked and leaning, pinched where it erodes, under a wide cap.
        if lod == 2:
            p.stone((0.3, 0.1, 0), (2.0, 1.8, 7.2), 8, "rock", rng=_rk(p, 999), jitter=0.04, flat_top=0.3, sink=1.0)
            return
        _apron(p, lod, 0, (0.2, 0), (2.7, 2.4, 1.1), 1.0, 14, 6, ((2.4, 1.6, 0.45), (-2.2, -1.2, 0.4)))
        if lod == 0:
            column = [((0.0, 0.0, 1.0), (1.25, 1.1, 1.1), "rock", {"base": -1.0}),
                      ((0.2, 0.05, 2.3), (0.85, 0.75, 0.8), "rock", {"floor": 1.6}),
                      ((0.42, 0.1, 3.4), (1.0, 0.9, 0.75), "stone", {"floor": 2.8}),
                      ((0.6, 0.15, 4.4), (0.72, 0.66, 0.6), "rock", {"floor": 3.9}),
                      ((0.75, 0.2, 5.05), (1.5, 1.25, 0.38), "rock", {"floor": 4.85, "flat_top": 0.5}),
                      ((2.7, -1.3, 0.9), (0.8, 0.7, 0.9), "rock", {"base": -0.6}),
                      ((2.8, -1.25, 1.9), (0.55, 0.5, 0.6), "stone", {"floor": 1.45}),
                      ((2.85, -1.2, 2.6), (1.0, 0.85, 0.26), "rock", {"floor": 2.45, "flat_top": 0.5})]
            for i, (c, r, slot, kw) in enumerate(column):
                p.stone(c, r, 12, slot, rng=_rk(p, i), jitter=0.18, **kw)
        else:
            p.stone((0.3, 0.05, 0), (1.15, 1.0, 6.6), 8, "rock", rng=_rk(p, 0), sink=1.0, flat_top=0.3)
            p.stone((0.75, 0.2, 5.05), (1.5, 1.25, 0.38), 6, "rock", rng=_rk(p, 4), base=4.4, flat_top=0.5)
            p.stone((2.75, -1.25, 0), (0.8, 0.7, 2.7), 6, "rock", rng=_rk(p, 5), sink=0.6)
        return
    # Stepped terraces, each a block with a pale band at its lip, climbing toward +x.
    if lod == 2:
        p.stone((1.0, 0.2, 0), (6.2, 4.3, 6.1), 8, "rock", rng=_rk(p, 999), jitter=0.04, flat_top=0.3, sink=0.7)
        return
    _apron(p, lod, 0, (0.5, 0), (6.9, 4.7, 1.2), 0.7, 18, 8, ((-6.0, 1.8, 0.6), (5.8, -2.6, 0.55), (-1.5, -4.4, 0.5)))
    terraces = [((0.0, 0.0), -0.7, 1.5, 5.8, 3.9), ((1.6, 0.3), 1.4, 3.0, 3.9, 2.9), ((3.0, 0.55), 2.9, 4.3, 2.4, 1.9)]
    for i, (c, z0, z1, rx, ry) in enumerate(terraces):
        trng = random.Random(p.seed * 7 + i)
        if lod == 0:
            _strata(p, trng, [(z0, z1 - 0.3, rx, ry, "rock"), (z1 - 0.3, z1, rx * 1.02, ry * 1.02, "stone"),
                              (z1, z1 + 0.32, rx * 0.95, ry * 0.95, "rock")], 8,
                    centre=c, zt=4.6)
        else:
            _strata(p, trng, [(z0, z1 + 0.32, rx, ry, "rock")], 6, centre=c, zt=4.6)


def coast_rock(p, lod, kind):
    # Rock at the shore, rooted below z = 0: kind 0 a sea stack, 1 a skerry
    # (low rounded rocks awash), 2 a shelf (a wave-cut platform of slabs,
    # each rising from the ground, stepping up inland).
    if kind == 0:
        stones = _grounded([
            ((0, 0, 1.2), (1.9, 1.7, 1.6), 20, 8, "rock", {"flat_top": 0.2}),
            ((0.15, 0.1, 2.9), (1.6, 1.45, 1.4), 18, 7, "rock", {"flat_top": 0.3, "rot": 0.6, "floor": 2.2}),
            ((0.05, 0.2, 4.6), (1.4, 1.25, 0.9), 16, 6, "rock", {"flat_top": 0.5, "rot": 1.3, "floor": 3.9}),
            ((2.2, -0.9, 0.1), (0.7, 0.6, 0.5), 10, 0, "rock", {}),
            ((-2.0, 0.8, 0.1), (0.6, 0.5, 0.45), 10, 0, "rock", {}),
        ], 0.8)
        if lod == 0:
            stones.append(((0.05, 0.2, 5.15), (1.1, 1.0, 0.2), 10, 0, "moss", {"floor": 5.05}))
        _rock_set(p, lod, stones, ((0, 0, 0), (2.2, 2.0, 5.5), "rock", {"flat_top": 0.4, "sink": 0.8}))
    elif kind == 1:
        _rock_set(p, lod, _grounded([
            ((0, 0, 0.1), (1.7, 1.2, 0.65), 18, 7, "rock", {"lo": 0.3}),
            ((1.9, 0.8, 0.05), (1.1, 0.9, 0.5), 14, 6, "rock", {"lo": 0.3, "rot": 0.8}),
            ((-1.8, 0.5, 0.0), (1.2, 0.8, 0.45), 14, 6, "rock", {"lo": 0.3, "rot": 2.0}),
            ((0.6, -1.4, 0.0), (0.8, 0.6, 0.35), 10, 5, "rock", {"lo": 0.3}),
            ((-0.6, 1.5, 0.0), (0.5, 0.45, 0.3), 8, 0, "rock", {"lo": 0.3}),
        ], 0.3), ((0, 0, 0), (3.2, 2.2, 0.85), "rock", {"flat_top": 0.3, "sink": 0.3}))
    else:
        _rock_set(p, lod, _grounded([
            ((0, 0, 0), (4.5, 2.6, 1.0), 18, 7, "rock", {"flat_top": 0.6, "tilt": (0.1, 'Y')}),
            ((1.2, 1.4, 0), (3.2, 1.8, 1.6), 16, 6, "rock", {"flat_top": 0.6, "tilt": (0.1, 'Y'), "rot": 0.2}),
            ((2.0, 2.4, 0), (2.0, 1.3, 2.2), 14, 5, "rock", {"flat_top": 0.6, "tilt": (0.1, 'Y'), "rot": -0.15}),
            ((-3.6, -1.6, 0.05), (0.6, 0.5, 0.3), 8, 0, "rock", {}),
        ], 0.3), ((0.6, 0.6, 0), (4.8, 3.2, 1.2), "rock", {"flat_top": 0.6, "sink": 0.3}))


# --- Ground cover ----------------------------------------------------------------------------
#
# The small things between trees, LOD0 and LOD1 only (the terrain's ground
# texture is their far form): blades and twigs are single faces seen from both
# sides (the game draws without back-face culling). Sizes are stylised, a
# tuft about a metre high, so the game scales them with the trees. Sway (B)
# is 1 at blade tips and 0 at the root. Slots: blades "moss" (follows the
# ground's own green) and "leaf2"; dry grass "grain"/"thatch"; flower petals
# "paint" (red: poppies, lupin spikes, heather bloom), "cloth" (white) and
# "grain" (yellow); twigs "timber"; cattail heads "bark".


def _blade(p, root, a, lean, h, w, slot, segs=2, lo=0.42, sway=1.0):
    # A blade from root, rising h and bending out along azimuth a (lean 0
    # upright .. 1 nearly flat), w wide at its foot, narrowing to a point.
    out = Vector((math.cos(a), math.sin(a), 0.0))
    side = Vector((-math.sin(a), math.cos(a), 0.0))
    root = Vector(root)
    P = lambda t: root + out * (h * lean * t ** 1.6) + Vector((0.0, 0.0, h * t * (1.0 - 0.45 * lean * t ** 1.2)))
    zt = max(P(1.0).z, 0.05)
    shade = lambda co: lo + (1.0 - lo) * _clamp01(co.z / zt)
    sw = lambda co: sway * _clamp01(co.z / zt) ** 1.3
    if segs == 1:
        # Wound so the face toward the sky faces it (snow and light read right).
        return p.tri(P(0) + side * (w / 2), P(0) - side * (w / 2), P(1.0), slot, shade, sw)
    m = P(0.55)
    f = p.quad(P(0) + side * (w / 2), P(0) - side * (w / 2), m - side * (w * 0.32), m + side * (w * 0.32), slot, shade, sw)
    f += p.tri(m + side * (w * 0.32), m - side * (w * 0.32), P(1.0), slot, shade, sw)
    return f


def _blades(rng, n, spread, hmin, hmax, lmin, lmax, centre=(0.0, 0.0)):
    # A tuft's plan: (root, azimuth, lean, height) per blade.
    out = []
    for i in range(n):
        a = i * 2.39996 + rng.uniform(-0.35, 0.35)
        d = spread * math.sqrt(rng.random())
        out.append(((centre[0] + math.cos(a) * d, centre[1] + math.sin(a) * d, -0.05), a, rng.uniform(lmin, lmax), rng.uniform(hmin, hmax)))
    return out


def _head(p, c, r, slot, tilt_a=0.0, n=3, shade=1.0):
    # A flower head: a small cup of n faces opening to the sky.
    c = Vector(c)
    rim = [p.bm.verts.new(c + Vector((math.cos(tilt_a + k / n * math.tau) * r, math.sin(tilt_a + k / n * math.tau) * r, r * 0.45)))
           for k in range(n)]
    return _ring_fan(p, rim, c, slot, shade, 0.8)


def grass(p, lod, kind):
    # kind 0 a tuft, 1 meadow grass (low tufts with seed heads), 2 dry grass (straw, bent over).
    rng = p.plan(kind)
    if kind == 0:
        blades = _blades(rng, 12, 0.18, 0.8, 1.25, 0.2, 0.7)
        for i, (r, a, l, h) in enumerate(blades if lod == 0 else blades[:8]):
            _blade(p, r, a, l, h, 0.17 if lod == 0 else 0.24, "leaf2" if i % 3 == 0 else "moss", 2 if lod == 0 else 1)
        return
    if kind == 1:
        blades = []
        for c in ((0.0, 0.0), (0.75, 0.35), (-0.45, 0.7)):
            blades += _blades(rng, 7, 0.15, 0.45, 0.75, 0.3, 0.75, c)
        heads = [(blades[i][0], blades[i][1], 0.1, 0.95) for i in (0, 7, 14, 3, 10)]
        if lod == 0:
            for i, (r, a, l, h) in enumerate(blades):
                _blade(p, r, a, l, h, 0.15, "leaf2" if i % 4 == 0 else "moss")
            for r, a, l, h in heads:
                _blade(p, r, a, l, h, 0.05, "grain", 1, lo=0.6)
                top = Vector(r) + Vector((0, 0, h * 0.96))
                p.tri(top + Vector((0.05, 0, -0.18)), top + Vector((-0.05, 0, -0.18)), top + Vector((0, 0, 0.06)), "grain", 1.0, 1.0)
        else:
            for i, (r, a, l, h) in enumerate(blades[::3] + blades[1::3][:7]):
                _blade(p, r, a, l, h, 0.22, "leaf2" if i % 4 == 0 else "moss", 1)
            for r, a, l, h in heads[:3]:
                _blade(p, r, a, l, h, 0.12, "grain", 1, lo=0.6)
        return
    blades = _blades(rng, 14, 0.22, 0.7, 1.1, 0.5, 0.95)
    for i, (r, a, l, h) in enumerate(blades if lod == 0 else blades[:10]):
        _blade(p, r, a, l, h, 0.16 if lod == 0 else 0.22, "grain" if i % 3 else "thatch", 2 if lod == 0 else 1, lo=0.5)
    if lod == 0:
        for r, a, l, h in blades[:4]:
            top = Vector(r) + Vector((math.cos(a) * h * 0.2, math.sin(a) * h * 0.2, h * 1.0))
            p.quad(top + Vector((0.06, 0, -0.25)), top + Vector((-0.06, 0, -0.25)), top + Vector((-0.04, 0, 0.08)),
                   top + Vector((0.04, 0, 0.08)), "grain", 1.0, 1.0)


def osier(p, lod):
    # Low willow scrub on the upper bank. Keep the same rooted base at both distances.
    sway = tip_sway(0, 2.5)
    # At the second distance retain the forked outline within 20 triangles.
    if not lod:
        p.blob((0, 0, 0.81), 1.07, 1, "leaf", squash=0.79, rough=0.29, shade=ground_ao(2, 0.32), sway=sway)
    rng = p.plan(19)
    for i in range(12):
        a = i * 2.39996
        h = rng.uniform(1.6, 2.6)
        lean = rng.uniform(0.24, 0.84)
        root = (0.33 * math.cos(a), 0.33 * math.sin(a), -0.09)
        if lod:
            _blade(p, root, a, lean, h, 1.57, "leaf2" if i % 3 else "leaf", 2 if i < 4 else 1)
            continue
        _blade(p, root, a, lean, h, 0.75, "leaf", 2, lo=0.24)
        for side in (-1, 1):
            _blade(p, root, a + 0.26 * side, lean, h * rng.uniform(0.86, 1.17), 0.43, "leaf2", 1)


def reeds(p, lod, kind):
    # Waterside growth: kind 0 reeds (tall blades and feathery plumes), 1 rushes (stiff dark spikes), 2 cattails.
    rng = p.plan(kind)
    if kind == 0:
        blades = _blades(rng, 14, 0.3, 1.8, 2.4, 0.1, 0.35)
        for i, (r, a, l, h) in enumerate(blades if lod == 0 else blades[:10]):
            _blade(p, r, a, l, h, 0.14 if lod == 0 else 0.2, "leaf2" if i % 3 else "moss", 2 if lod == 0 else 1)
        for j, (r, a, l, h) in enumerate(blades[:5] if lod == 0 else blades[:3]):
            top = Vector(r) + Vector((math.cos(a) * 0.15, math.sin(a) * 0.15, h + 0.35))
            if lod == 0:
                _blade(p, r, a, 0.05, h + 0.1, 0.05, "thatch", 1, lo=0.6)
            p.quad(top + Vector((0.06, 0, -0.6)), top + Vector((-0.06, 0, -0.6)), top + Vector((-0.02, 0, 0.12)),
                   top + Vector((0.02, 0, 0.12)), "thatch", 1.0, 1.0)
        return
    if kind == 1:
        blades = _blades(rng, 26, 0.25, 1.2, 1.7, 0.0, 0.2)
        for i, (r, a, l, h) in enumerate(blades if lod == 0 else blades[:14]):
            _blade(p, r, a, l, h, 0.07 if lod == 0 else 0.11, "leaf" if i % 4 else "leaf2", 1, lo=0.38)
        for r, a, l, h in (blades[:6] if lod == 0 else blades[:2]):
            top = Vector(r) + Vector((0, 0, h * 0.8))
            p.tri(top + Vector((0.07, 0, 0)), top + Vector((-0.07, 0, 0)), top + Vector((0, 0, 0.2)), "bark", 0.8, 0.8)
        return
    blades = _blades(rng, 10, 0.3, 1.4, 1.9, 0.15, 0.45)
    for i, (r, a, l, h) in enumerate(blades if lod == 0 else blades[:6]):
        _blade(p, r, a, l, h, 0.14 if lod == 0 else 0.2, "leaf2" if i % 2 else "moss", 2 if lod == 0 else 1)
    for j in range(5 if lod == 0 else 2):
        a = j * 1.9 + 0.3
        base_ = Vector((math.cos(a) * 0.18, math.sin(a) * 0.18, 0.0))
        h = 1.9 + 0.25 * (j % 3)
        top = base_ + Vector((0.04, 0.0, h))
        if lod == 0:
            _blade(p, base_, a, 0.02, h - 0.4, 0.05, "leaf2", 1, lo=0.5, sway=0.6)
        p.tube(top - Vector((0, 0, 0.6)), top, 0.08, 0.07, 4 if lod == 0 else 3, "bark", 0.85, sway=0.6, cap=False)


def shrub(p, lod, kind):
    # kind 0 heather (a low mound in bloom), 1 a bare, twiggy shrub (winter,
    # poking through snow), 2 a flowering bush.
    rng = p.plan(kind)
    if kind == 1:
        stems = []
        for i in range(5):
            a = i / 5 * math.tau + rng.uniform(-0.3, 0.3)
            tip = Vector((math.cos(a) * 0.55, math.sin(a) * 0.55, rng.uniform(1.1, 1.6)))
            stems.append((Vector((0, 0, -0.1)), tip, a))
        for base_, tip, a in stems:
            p.tube(base_, tip, 0.07 if lod == 0 else 0.09, 0.0, 3, "timber", lambda co: 0.5 + 0.5 * _clamp01(co.z / 1.4),
                   sway=lambda co: 0.4 * _clamp01(co.z / 1.6), cap=False)
            if lod == 0:
                for s in (-1, 1):
                    m = base_.lerp(tip, rng.uniform(0.35, 0.6))
                    b = a + s * rng.uniform(0.4, 0.8)
                    end = m + Vector((math.cos(b) * 0.55, math.sin(b) * 0.55, rng.uniform(0.35, 0.6)))
                    p.tube(m, end, 0.04, 0.0, 3, "timber", 0.85, sway=0.5, cap=False)
                    tw = end.lerp(m, 0.4)
                    p.tube(tw, tw + Vector((math.cos(b + s * 0.6) * 0.25, math.sin(b + s * 0.6) * 0.25, 0.3)), 0.025, 0.0, 3,
                           "timber", 0.9, sway=0.6, cap=False)
        if lod == 1:
            p.tube(Vector((0, 0, 0.4)), Vector((0.3, -0.5, 1.2)), 0.05, 0.0, 3, "timber", 0.85, sway=0.5, cap=False)
        return
    rx, rz = (1.15, 0.55) if kind == 0 else (1.0, 1.3)
    if lod == 0:
        turn = rng.uniform(0, math.tau)
        lumps = [(Vector((math.cos(turn + j * 2.1) * rx * 0.4, math.sin(turn + j * 2.1) * rx * 0.4, rz * 0.4)), rx * 0.62)
                 for j in range(3)]
        for j, (c, rad) in enumerate(lumps):
            sq = rz / rx * 0.75
            p.blob(c, rad, 1, "leaf" if (kind == 0 or j == 0) else "leaf2", squash=sq, rough=0.22,
                   sway=lambda co: 0.35 * _clamp01(co.z / rz),
                   shade=lambda co, c=c, rad=rad, sq=sq: (0.5 + 0.5 * _clamp01((co.z - c.z + rad * sq) / (2 * rad * sq))) * (0.6 + 0.4 * _clamp01(co.z / rz)))
        n_bloom = 6
    else:
        p.stone((0, 0, 0), (rx * 1.05, rx * 0.95, rz * 1.05), 8, "leaf" if kind == 0 else "leaf2", rng=_rk(p, 1), jitter=0.1, lo=0.5)
        n_bloom = 4
    for k in range(n_bloom):
        a = k * 2.39996 + rng.uniform(-0.2, 0.2)
        d = rx * 0.75 * math.sqrt((k + 0.5) / n_bloom)
        z = rz * (0.98 - 0.35 * (d / rx) ** 2) + 0.06
        slot = "paint" if kind == 0 else ("cloth" if k % 2 else "paint")
        _head(p, (math.cos(a) * d, math.sin(a) * d, z), 0.17 if kind == 0 else 0.2, slot, a, 3 if lod == 0 else 3)
        if lod == 1 and k >= 2:
            break


def flowers(p, lod, kind):
    # kind 0 lupins (spikes of bloom over palmate leaves), 1 meadow flowers
    # (white and yellow heads among grass), 2 red poppies.
    rng = p.plan(kind)
    if kind == 0:
        spikes = []
        for i in range(6):
            a = i * 2.39996 + rng.uniform(-0.3, 0.3)
            d = 0.35 * math.sqrt((i + 0.5) / 6)
            spikes.append((Vector((math.cos(a) * d, math.sin(a) * d, 0.0)), rng.uniform(1.1, 1.5), a))
        for i, (b, h, a) in enumerate(spikes if lod == 0 else spikes[:4]):
            if lod == 0:
                _blade(p, b, a, 0.05, h * 0.5, 0.06, "leaf2", 1, lo=0.5, sway=0.5)
            p.tube(b + Vector((0, 0, h * 0.45)), b + Vector((0.03, 0, h)), 0.12, 0.0, 4 if lod == 0 else 3, "paint",
                   lambda co: 0.6 + 0.4 * _clamp01(co.z / 1.4), sway=0.8, cap=False)
        for k in range(6 if lod == 0 else 4):
            a = k / 6 * math.tau + 0.3
            _blade(p, (math.cos(a) * 0.1, math.sin(a) * 0.1, 0.0), a, 0.85, 0.55, 0.28, "leaf2", 1, lo=0.5, sway=0.4)
            if lod == 0:
                _blade(p, (math.cos(a) * 0.1, math.sin(a) * 0.1, 0.0), a + 0.35, 0.8, 0.45, 0.2, "leaf", 1, lo=0.5, sway=0.4)
        return
    if kind == 1:
        blades = _blades(rng, 12, 0.5, 0.45, 0.75, 0.3, 0.7)
        for i, (r, a, l, h) in enumerate(blades if lod == 0 else blades[:6]):
            _blade(p, r, a, l, h, 0.14 if lod == 0 else 0.2, "moss", 1)
        for k in range(9 if lod == 0 else 6):
            a = k * 2.39996 + 0.5
            d = 0.6 * math.sqrt((k + 0.5) / 9)
            b = Vector((math.cos(a) * d, math.sin(a) * d, 0.0))
            h = rng.uniform(0.7, 1.0)
            slot = "cloth" if k % 3 else "grain"
            if lod == 0:
                _blade(p, b, a, 0.05, h, 0.05, "leaf2", 1, lo=0.5, sway=0.6)
                c = b + Vector((0, 0, h))
                p.quad(c + Vector((0.16, 0, 0)), c + Vector((0, 0.16, 0.02)), c + Vector((-0.16, 0, 0)), c + Vector((0, -0.16, -0.02)),
                       slot, 1.0, 0.8)
            else:
                c = b + Vector((0, 0, h))
                p.tri(c + Vector((0.2, 0, 0)), c + Vector((-0.1, 0.17, 0)), c + Vector((-0.1, -0.17, 0)), slot, 1.0, 0.8)
        return
    for k in range(9 if lod == 0 else 6):
        a = k * 2.39996 + 0.2
        d = 0.55 * math.sqrt((k + 0.5) / 9)
        b = Vector((math.cos(a) * d, math.sin(a) * d, 0.0))
        h = rng.uniform(0.6, 0.95)
        _blade(p, b, a, 0.12, h, 0.05 if lod == 0 else 0.07, "leaf2", 1, lo=0.5, sway=0.6)
        c = b + Vector((math.cos(a) * h * 0.1, math.sin(a) * h * 0.1, h))
        if lod == 0:
            _head(p, c, 0.19, "paint", a)
        else:
            p.tri(c + Vector((0.22, 0, 0)), c + Vector((-0.11, 0.19, 0)), c + Vector((-0.11, -0.19, 0)), "paint", 1.0, 0.8)
    for k in range(6 if lod == 0 else 4):
        a = k / 6 * math.tau
        _blade(p, (0, 0, 0), a, 0.8, 0.45, 0.16, "leaf2" if k % 2 else "moss", 2 if lod == 0 else 1, lo=0.5, sway=0.4)


def cactus(p, lod, kind):
    # kind 0 a column cactus with two arms, 1 a prickly pear (a clump of pads), 2 a ribbed barrel.
    rng = p.plan(kind)
    sh = lambda co: 0.5 + 0.5 * _clamp01(co.z / 3.0)
    if kind == 0:
        seg = 6 if lod == 0 else 4
        p.tube((0, 0, -0.2), (0, 0, 3.4), 0.32, 0.29, seg, "leaf", sh, cap=False)
        p.tube((0, 0, 3.4), (0, 0, 3.65), 0.29, 0.0 if lod else 0.12, seg, "leaf", 0.95, cap=False)
        if lod == 0:
            p.tube((0, 0, 3.65), (0, 0, 3.7), 0.12, 0.0, seg, "paint", 1.0, cap=False)
        for s, h0, h1 in ((1, 1.3, 2.5), (-1, 1.9, 2.9)):
            if lod == 1 and s < 0:
                continue
            a = 0.4 + (0 if s > 0 else math.pi)
            out = Vector((math.cos(a), math.sin(a), 0.0))
            elbow = out * 0.75 + Vector((0, 0, h0 + 0.1))
            if lod == 0:
                p.tube(Vector((0, 0, h0)), elbow, 0.2, 0.19, 5, "leaf", 0.75, cap=False)
                p.tube(elbow, elbow + Vector((0, 0, h1 - h0)), 0.19, 0.17, 5, "leaf", sh, cap=False)
                p.tube(elbow + Vector((0, 0, h1 - h0)), elbow + Vector((0, 0, h1 - h0 + 0.2)), 0.17, 0.0, 5, "leaf", 0.95, cap=False)
            else:
                p.tube(Vector((0, 0, h0)), elbow + Vector((0, 0, h1 - h0)), 0.22, 0.12, 3, "leaf", sh, cap=False)
        return
    if kind == 1:
        pads = [((0, 0, 0.45), 0.5, 0.0, 0.1), ((0.45, 0.1, 0.95), 0.4, 0.5, -0.3), ((-0.4, -0.05, 1.0), 0.42, -0.4, 0.4),
                ((0.1, -0.35, 1.45), 0.34, 0.2, 0.2), ((0.75, 0.35, 0.4), 0.36, 0.9, -0.1), ((-0.7, 0.4, 0.35), 0.38, -0.9, 0.2)]
        for i, (c, r, rot, tilt) in enumerate(pads if lod == 0 else pads[:3]):
            p.stone(c, (r, r * 0.22, r * 1.2), 7 if lod == 0 else 5, "leaf", rng=_rk(p, i), floor=None, rot=rot, tilt=(tilt, 'Y'),
                    jitter=0.05, lo=0.5)
            if lod == 0 and i in (1, 2, 3):
                top = Vector(c) + Vector((0, 0, r * 1.15))
                _head(p, top, 0.1, "paint", rot)
        return
    seg = 12 if lod == 0 else 6
    rings = [(0.0, 0.55), (0.45, 0.68), (0.9, 0.6)] if lod == 0 else [(0.0, 0.6), (0.9, 0.58)]
    vs = []
    for z, r in rings:
        ring = []
        for k in range(seg):
            a = k / seg * math.tau
            rr = r * (1.0 if k % 2 == 0 or lod else 0.86)
            ring.append(p.bm.verts.new((math.cos(a) * rr, math.sin(a) * rr, z - 0.1)))
        vs.append(ring)
    faces = []
    for i in range(len(vs) - 1):
        a_, b_ = vs[i], vs[i + 1]
        faces += [p.bm.faces.new((a_[k], a_[(k + 1) % seg], b_[(k + 1) % seg], b_[k])) for k in range(seg)]
    p.paint(faces, "leaf", lambda co: 0.5 + 0.5 * _clamp01(co.z / 0.9))
    _ring_fan(p, vs[-1], (0, 0, 1.0), "leaf", 0.95)
    if lod == 0:
        for k in range(3):
            a = k * 2.1
            _head(p, (math.cos(a) * 0.18, math.sin(a) * 0.18, 0.98), 0.1, "paint" if k else "grain", a)


def deadwood(p, lod, kind):
    # kind 0 a fallen trunk with its root plate, 1 bleached driftwood, 2 a stump.
    rng = p.plan(kind)
    if kind == 0:
        seg = 6 if lod == 0 else 4
        a, b = Vector((-3.0, 0.0, 0.32)), Vector((3.0, 0.3, 0.26))
        p.tube(a, b, 0.4, 0.3, seg, "bark", lambda co: 0.42 + 0.5 * _clamp01(co.z / 0.7), cap=False)
        _ring_fan(p, [p.bm.verts.new(b + Vector((0, math.cos(k / seg * math.tau) * 0.3, math.sin(k / seg * math.tau) * 0.3)))
                      for k in range(seg)], b + Vector((0.02, 0, 0)), "timber", 0.9)
        p.stone(a + Vector((-0.2, 0, -0.32)), (0.35, 1.2, 1.15), 10 if lod == 0 else 5, "soil", rng=_rk(p, 0), jitter=0.25, lo=0.4)
        if lod == 0:
            for t, s in ((0.3, 1), (0.6, -1)):
                m = a.lerp(b, t)
                p.tube(m, m + Vector((0.4, s * 0.9, 0.6)), 0.12, 0.0, 4, "bark", 0.7, cap=False)
            p.blob(a.lerp(b, 0.5) + Vector((0, 0, 0.35)), 0.45, 1, "moss", squash=0.35, rough=0.25, shade=0.85)
        return
    if kind == 1:
        pts = [Vector((-2.4, 0.2, 0.15)), Vector((-0.6, -0.2, 0.3)), Vector((1.0, 0.25, 0.22)), Vector((2.5, -0.15, 0.12))]
        rr = [0.3, 0.26, 0.2, 0.12]
        steps = 3 if lod == 0 else 2
        idx = [0, 1, 2, 3] if lod == 0 else [0, 2, 3]
        for i in range(len(idx) - 1):
            p.tube(pts[idx[i]], pts[idx[i + 1]], rr[idx[i]], rr[idx[i + 1]], 5 if lod == 0 else 4, "daub",
                   lambda co: 0.5 + 0.5 * _clamp01(co.z / 0.5), cap=False)
        if lod == 0:
            for c, d in ((pts[1], Vector((0.5, 0.9, 0.35))), (pts[2], Vector((0.6, -0.8, 0.2))), (pts[0], Vector((-0.6, -0.5, 0.4)))):
                p.tube(c, c + d, 0.1, 0.0, 4, "daub", 0.8, cap=False)
        return
    seg = 6 if lod == 0 else 4
    p.tube((0, 0, -0.2), (0, 0, 0.75), 0.5, 0.45, seg, "bark", lambda co: 0.4 + 0.45 * _clamp01(co.z / 0.75), cap=False)
    top = [p.bm.verts.new((math.cos(k / seg * math.tau) * 0.45, math.sin(k / seg * math.tau) * 0.45, 0.75 + (0.08 if k % 2 else 0.0)))
           for k in range(seg)]
    _ring_fan(p, top, (0.05, 0, 0.77), "timber", 0.95)
    for k in range(4 if lod == 0 else 2):
        a = k / 4 * math.tau + 0.4
        p.tube((math.cos(a) * 0.3, math.sin(a) * 0.3, 0.35), (math.cos(a) * 1.0, math.sin(a) * 1.0, -0.1), 0.18, 0.0, 3, "bark", 0.55,
               cap=False)
    if lod == 0:
        p.blob((0.35, -0.3, 0.1), 0.35, 1, "moss", squash=0.5, rough=0.25, shade=0.75)


# --- Ruins ---------------------------------------------------------------------------------------

def ruin(p, lod, kind):
    rng = p.rng
    if kind == 0:
        # A collapsed wall: a broken run of stone with a stepped top and rubble.
        n = 8 if lod == 0 else 3
        L = 8.0
        for i in range(n):
            y0, y1 = (i / n - 0.5) * L, ((i + 1) / n - 0.5) * L
            h = 2.6 * (1.0 - abs(i / (n - 1) - 0.3)) * rng.uniform(0.5, 1.0) if lod == 0 else 1.4
            p.box((0, (y0 + y1) / 2, h / 2 - 0.2), (0.6, (y1 - y0) * 0.98, h), "stone", ground_ao(h, 0.5))
        if lod == 0:
            for k in range(6):
                p.blob((rng.uniform(0.6, 2.0), rng.uniform(-3.5, 3.5), 0.15), rng.uniform(0.25, 0.5), 1, "stone",
                       squash=0.6, rough=0.3, smooth=False)
            p.blob((0.4, 1.0, 0.25), 1.0, 1, "moss", squash=0.35, rough=0.35)
    elif kind == 1:
        # An overgrown foundation: the footing of a house, low, with grass in it.
        w, d = 6.0, 4.5
        corners = [(-w / 2, -d / 2), (w / 2, -d / 2), (w / 2, d / 2), (-w / 2, d / 2)]
        for i in range(4):
            (x0, y0), (x1, y1) = corners[i], corners[(i + 1) % 4]
            cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
            ln = math.hypot(x1 - x0, y1 - y0)
            ang = math.atan2(y1 - y0, x1 - x0)
            h = 0.5 if i != 2 else 0.25
            if i == 3 and lod == 0:
                p.box((cx, cy + 1.0, h / 2), (0.5, ln * 0.4, h), "stone", 0.75, rot_z=ang)
                continue
            p.box((cx, cy, h / 2 - 0.1), (ln + 0.5, 0.5, h), "stone", 0.78, rot_z=ang)
        p.quad((-w / 2, -d / 2, 0.02), (w / 2, -d / 2, 0.02), (w / 2, d / 2, 0.02), (-w / 2, d / 2, 0.02), "moss", 0.8)
        if lod == 0:
            for k in range(7):
                p.blob((rng.uniform(-2.5, 2.5), rng.uniform(-1.8, 1.8), 0.2), rng.uniform(0.3, 0.6), 1,
                       "leaf2" if k % 2 else "moss", squash=0.7, rough=0.35, sway=0.5)
    else:
        # A fallen hearth: a chimney stub of stone, scattered stones, a charred beam.
        p.tube((0, 0, -0.2), (0, 0, 2.4), 0.8, 0.6, 6 if lod == 0 else 4, "stone", ground_ao(2.4, 0.5))
        p.tube((0, 0, 2.3), (0, 0, 2.45), 0.45, 0.45, 6 if lod == 0 else 4, "char", 0.4)
        p.tube((-2.5, -1.0, 0.15), (1.5, 1.8, 0.4), 0.15, 0.15, 4, "char", 0.6)
        if lod == 0:
            for k in range(8):
                a = k * 0.8
                p.blob((math.cos(a) * 1.8, math.sin(a) * 1.6, 0.12), rng.uniform(0.2, 0.4), 1, "stone", squash=0.6, rough=0.3, smooth=False)
            p.blob((0.9, -0.8, 0.2), 0.8, 1, "moss", squash=0.35, rough=0.35)


# --- Ruins That Remain: what a house leaves, by material and stage; what a cause leaves; works that outlast houses ---
#
# House ruins (ruin_house) are one footprint, 5.6 x 4.4 m with a doorway in the -y wall, drawn at three stages:
# fresh (roofless, walls standing, the roof timbers fallen in), weathered (walls down to half or less, rubble),
# overgrown (stubs among shrubs, grass and young trees). Each material keeps its own shape as well as its colour:
# timber posts and plank, daub thin plaster over wattle stakes, mudbrick thick rounded melted walls, stone squared
# courses. Layout (heights, rubble, growth) is drawn from p.plan() first, so LOD0 and LOD1 share one silhouette.

_HW, _HD = 2.8, 2.2
_STAGE_H = {  # (low, high) wall height by material, stage
    "timber": ((1.7, 2.1), (0.2, 0.95), (0.1, 0.45)),
    "daub": ((1.2, 2.0), (0.3, 0.75), (0.15, 0.4)),
    "mudbrick": ((1.7, 2.2), (0.4, 0.95), (0.2, 0.5)),
    "stone": ((1.9, 2.5), (0.3, 1.1), (0.15, 0.55)),
}


def _runs(gap=0.55):
    return [((-_HW, -_HD), (-gap, -_HD)), ((gap, -_HD), (_HW, -_HD)), ((_HW, -_HD), (_HW, _HD)),
            ((_HW, _HD), (-_HW, _HD)), ((-_HW, _HD), (-_HW, -_HD))]


def _poly(p, pts, slot, shade=1.0, flip=False):
    vs = [p.bm.verts.new(q) for q in (reversed(pts) if flip else pts)]
    return p.paint([p.bm.faces.new(vs)], slot, shade)


def _loft(p, path, prof, slots, scales=None, shade=None, caps=True):
    # Sweeps a cross-section prof ((side, z) from left to right, left of travel is -side) along path ((x, y) points):
    # a bank, a melted wall, a ditch. scales: per station (side scale, height scale).
    n = len(path)
    rows = []
    for i, (x, y) in enumerate(path):
        a, b = path[max(i - 1, 0)], path[min(i + 1, n - 1)]
        tx, ty = b[0] - a[0], b[1] - a[1]
        ln = math.hypot(tx, ty) or 1.0
        nx, ny = ty / ln, -tx / ln
        ks, kz = scales[i] if scales else (1.0, 1.0)
        rows.append([p.bm.verts.new((x + nx * s * ks, y + ny * s * ks, z * kz)) for s, z in prof])
    hmax = max(z for _, z in prof) * max((s[1] for s in scales), default=1.0) if scales else max(z for _, z in prof)
    sh = shade if shade is not None else (lambda co: 0.6 + 0.4 * max(0.0, min(1.0, co.z / max(hmax, 1e-3))))
    for i in range(n - 1):
        for j in range(len(prof) - 1):
            f = p.bm.faces.new((rows[i][j], rows[i][j + 1], rows[i + 1][j + 1], rows[i + 1][j]))
            p.paint([f], slots[j] if isinstance(slots, (list, tuple)) else slots, sh)
    if caps:
        for i, sgn in ((0, -1), (n - 1, 1)):
            a, b = path[max(i - 1, 0)], path[min(i + 1, n - 1)]
            f = p.bm.faces.new(rows[i] if sgn > 0 else list(reversed(rows[i])))
            f.normal_update()
            if f.normal.dot(Vector((b[0] - a[0], b[1] - a[1], 0.0))) * sgn < 0:
                f.normal_flip()
            p.paint([f], slots[0] if isinstance(slots, (list, tuple)) else slots, 0.6)


def _tufts(p, lod, pts, h=0.45, slot="crop"):
    if lod:
        return  # too small to see at LOD1
    for (x, y) in pts:
        for k in range(3):
            a = k * 2.1 + x * 3.0
            ox, oy = math.cos(a) * 0.05, math.sin(a) * 0.05
            tip = (x + math.cos(a) * 0.12, y + math.sin(a) * 0.12, h * (0.7 + 0.15 * k))
            p.tri((x - oy, y + ox, 0.0), (x + oy, y - ox, 0.0), tip, slot, lambda co, h=h: 0.55 + 0.45 * co.z / h,
                  sway=lambda co, h=h: co.z / h, both=True)


def _shrub_at(p, x, y, r, slot, lod):
    if lod:
        p.stone((x, y, r * 0.3), (r, r, r * 0.6), 6, slot, p.plan(int(x * 31 + y * 17) & 255), floor=0.0)
    else:
        p.blob((x, y, r * 0.3), r, 1, slot, squash=0.7, rough=0.3, sway=0.3, smooth=False)


def _young_tree(p, x, y, h, lod):
    p.tube((x, y, -0.1), (x, y, h), 0.07, 0.04, 4 if lod == 0 else 3, "bark", ground_ao(h, 0.5), cap=False)
    if lod:
        p.stone((x, y, h), (0.75, 0.75, 0.6), 6, "leaf2", p.plan(3), floor=None)
    else:
        p.blob((x, y, h), 0.75, 1, "leaf2", squash=0.8, rough=0.3, sway=0.5, smooth=False)


def _fallen_roof(p, lod, plan, n, slot="bark"):
    for k in range(n if lod == 0 else max(2, n // 2)):
        x0 = plan.uniform(-2.3, 2.3)
        y0 = plan.uniform(-1.6, 1.6)
        a = plan.uniform(0, math.pi)
        L = plan.uniform(2.2, 3.4)
        z1 = plan.choice((0.15, 0.2, 0.9, 1.3))
        p.tube((x0 - math.cos(a) * L / 2, y0 - math.sin(a) * L / 2, 0.14), (x0 + math.cos(a) * L / 2, y0 + math.sin(a) * L / 2, z1),
               0.09 if lod == 0 else 0.12, 0.08 if lod == 0 else 0.1, 4 if lod == 0 else 3, slot, 0.55, cap=False)


def _rubble_ring(p, lod, plan, n, slot, rmax, sink=0.05):
    for k in range(n):
        x, y = plan.uniform(-3.4, 3.4), plan.uniform(-2.8, 2.8)
        r = plan.uniform(0.2, rmax)
        if k < (n if lod == 0 else n // 3):
            p.stone((x, y, r * 0.4), (r, r * plan.uniform(0.7, 1.0), r * 0.55), 7 if lod == 0 else 6,
                    slot if k % 3 else "rock", p.plan(k + 40), floor=0.0, sink=sink, rot=plan.uniform(0, 3))


def ruin_house(p, lod, mat, stage):
    plan = p.plan(13)
    lo, hi = _STAGE_H[mat][stage]
    runs = _runs()
    layout = []
    for ri, (a, b) in enumerate(runs):
        ln = math.hypot(b[0] - a[0], b[1] - a[1])
        unit = {"timber": 1.0, "daub": 1.2, "mudbrick": 1.4, "stone": 1.4}[mat]
        n = max(1, round(ln / unit))
        k = 0.6 if (stage == 0 and ri == 3) else 1.0  # a fresh ruin still has one wall sagging
        layout.append([plan.uniform(lo, hi) * k for _ in range(n + 1)])
    _poly(p, [(-_HW, -_HD, 0.02), (_HW, -_HD, 0.02), (_HW, _HD, 0.02), (-_HW, _HD, 0.02)],
          "moss" if stage == 2 else "soil", 0.75 if stage < 2 else 0.8, flip=False)
    for ri, (a, b) in enumerate(runs):
        hs = layout[ri]
        n = len(hs) - 1
        ln = math.hypot(b[0] - a[0], b[1] - a[1])
        ang = math.atan2(b[1] - a[1], b[0] - a[0])
        pts = [(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n) for i in range(n + 1)]
        if lod == 1 and n > 1 and mat != "timber":  # coarser: one span per wall
            keep = [0, n]
            if keep[-1] != n:
                keep.append(n)
            pts, hs = [pts[i] for i in keep], [hs[i] for i in keep]
            n = len(hs) - 1
        if mat == "stone":
            for i in range(n):
                h = (hs[i] + hs[i + 1]) / 2
                cx, cy = (pts[i][0] + pts[i + 1][0]) / 2, (pts[i][1] + pts[i + 1][1]) / 2
                sl = math.hypot(pts[i + 1][0] - pts[i][0], pts[i + 1][1] - pts[i][1])
                if lod == 0 and h > 0.55:
                    p.box((cx, cy, (h - 0.3) / 2 - 0.1), (sl * 0.99, 0.6, h - 0.3 + 0.2), "stone", ground_ao(h, 0.5), rot_z=ang)
                    p.box((cx + math.cos(ang) * 0.1, cy + math.sin(ang) * 0.1, h - 0.15), (sl * 0.82, 0.52, 0.3),
                          "moss" if stage == 2 else "rock", 0.9, rot_z=ang)
                else:
                    p.box((cx, cy, h / 2 - 0.1), (sl * 0.99, 0.6, h + 0.2), "moss" if (stage == 2 and lod == 0 and h < 0.4) else "stone",
                          ground_ao(h, 0.5), rot_z=ang)
        elif mat == "mudbrick":
            if stage == 0:
                prof = [(-0.5, -0.1), (-0.42, 0.85), (-0.3, 1.0), (0.3, 1.0), (0.42, 0.85), (0.5, -0.1)]
                slots = ["soil", "thatch", "thatch", "thatch", "soil"]
            else:
                prof = [(-0.95, -0.05), (-0.55, 0.4), (-0.3, 0.85), (0.0, 1.0), (0.3, 0.85), (0.55, 0.4), (0.95, -0.05)]
                slots = ["soil", "thatch", "thatch", "thatch", "thatch", "soil"] if stage == 1 else ["soil", "thatch", "moss", "moss", "thatch", "soil"]
            _loft(p, pts, prof, slots, [(1.0, h) for h in hs], caps=True)
        elif mat == "daub":
            if stage == 0:
                for i in range(n):
                    h = (hs[i] + hs[i + 1]) / 2
                    cx, cy = (pts[i][0] + pts[i + 1][0]) / 2, (pts[i][1] + pts[i + 1][1]) / 2
                    sl = math.hypot(pts[i + 1][0] - pts[i][0], pts[i + 1][1] - pts[i][1])
                    p.box((cx, cy, h / 2 - 0.1), (sl * 0.99, 0.28, h + 0.2), "daub", ground_ao(h, 0.55), rot_z=ang)
            else:
                prof = [(-0.75, -0.05), (-0.35, 0.5), (0.0, 1.0), (0.35, 0.5), (0.75, -0.05)]
                slots = ["soil", "daub", "daub", "soil"] if stage == 1 else ["soil", "daub", "moss", "soil"]
                _loft(p, pts, prof, slots, [(1.0, h) for h in hs], caps=True)
            # the wattle stakes the plaster hung on
            for i in range(n + 1):
                if lod == 1 and i % 2:
                    continue
                h = hs[i]
                x, y = pts[i]
                over = (0.5 if stage == 0 else 0.35) + 0.15 * ((i * 7) % 3)
                p.tube((x, y, -0.1), (x + 0.04, y + 0.04, h + over), 0.045 if lod == 0 else 0.07, 0.03 if lod == 0 else 0.05,
                       3, "timber", 0.65, cap=False)
        else:  # timber
            nrun = len(layout[ri]) - 1
            for i, h in enumerate(layout[ri]):
                if lod == 1 and i % 3:
                    continue
                x = runs[ri][0][0] + (runs[ri][1][0] - runs[ri][0][0]) * i / nrun
                y = runs[ri][0][1] + (runs[ri][1][1] - runs[ri][0][1]) * i / nrun
                lean = plan.uniform(-0.06, 0.06) * (1 + 2 * stage)
                top = (x + lean, y + lean * 0.7, h)
                slot = "timber" if stage == 0 else "bark"
                r = 0.11 if lod == 0 else 0.15
                p.tube((x, y, -0.2), top, r, r * 0.9, 4, slot, ground_ao(h, 0.5), cap=lod == 0)
                if stage == 1 and lod == 0 and i % 2:  # burnt or rotted tops
                    p.tube((top[0], top[1], h - 0.14), (top[0], top[1], h + 0.01), r * 0.92, r * 0.8, 4, "char", 0.5)
            if stage == 0:
                hh = min(layout[ri]) * 0.85
                p.box(((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, hh / 2), (ln * 0.98, 0.12, hh) if abs(b[1] - a[1]) < 1e-3 else (0.12, ln * 0.98, hh),
                      "timber", 0.62)
            elif stage == 1 and lod == 0 and ri in (1, 3):
                p.tube((a[0], a[1], 0.12), (b[0], b[1], 0.12), 0.12, 0.12, 4, "char", 0.5, cap=False)  # a rotted sill
    if stage == 0:
        _fallen_roof(p, lod, plan, 5, "bark")
        if lod:
            p.stone((0.0, 0.0, 0.2), (1.1, 0.9, 0.3), 6, "thatch", p.plan(9), floor=0.0)
        else:
            p.blob((plan.uniform(-0.8, 0.8), plan.uniform(-0.6, 0.6), 0.2), 1.1, 1, "thatch", squash=0.3, rough=0.3, smooth=False)
        if lod == 0 and mat == "mudbrick":
            for k in range(5):
                p.box((plan.uniform(-2.2, 2.2), plan.uniform(-1.6, 1.6), 0.12), (0.4, 0.25, 0.22), "thatch", 0.7, rot_z=plan.uniform(0, 3))
        if mat == "stone":
            p.box((0.0, -_HD, 1.95), (1.7, 0.55, 0.26), "rock", 0.9)  # the doorway's lintel, still up
    elif stage == 1:
        _fallen_roof(p, lod, plan, 2, "char" if mat == "timber" else "bark")
        if mat in ("stone", "daub"):
            _rubble_ring(p, lod, plan, 11 if mat == "stone" else 5, "stone" if mat == "stone" else "soil", 0.5)
        elif mat == "mudbrick" and lod == 0:
            for k in range(5):
                p.box((plan.uniform(-3, 3), plan.uniform(-2.6, 2.6), 0.1), (0.4, 0.25, 0.2), "thatch", 0.7, rot_z=plan.uniform(0, 3))
        _tufts(p, lod, [(plan.uniform(-3, 3), plan.uniform(-2.4, 2.4)) for _ in range(5 if lod == 0 else 2)], 0.4, "crop")
        for k in range(2 if lod == 0 else 1):
            _shrub_at(p, plan.uniform(-1.8, 1.8), plan.uniform(-1.4, 1.4), 0.45, "leaf2", lod)
    else:
        if mat == "stone":
            _rubble_ring(p, lod, plan, 5, "moss", 0.4)
        for k in range(7 if lod == 0 else 3):
            _shrub_at(p, plan.uniform(-3, 3), plan.uniform(-2.4, 2.4), plan.uniform(0.35, 0.7), "leaf2" if k % 2 else "moss", lod)
        for (x, y, h) in ((-1.2, 0.8, 2.2), (1.9, 0.2, 1.7)) if lod == 0 else ((-1.2, 0.8, 2.2),):
            _young_tree(p, x, y, h, lod)
        _tufts(p, lod, [(plan.uniform(-3.2, 3.2), plan.uniform(-2.6, 2.6)) for _ in range(14 if lod == 0 else 4)], 0.55, "leaf2")


def ruin_mound(p, lod):
    # What is left when the walls have fully melted: a low grassed hump with a hint of footing.
    plan = p.plan(5)
    p.blob((0, 0, -0.05), 1.0, 2 if lod == 0 else 1, "moss", squash=0.38, rough=0.12, stretch=(3.4, 2.7), smooth=False)
    p.blob((0.3, 0.2, 0.1), 1.0, 1, "leaf2", squash=0.3, rough=0.2, stretch=(2.0, 1.5), smooth=False)
    for i, (a, b) in enumerate(_runs(0.0)[1:4]):  # three faint footing lines through the grass
        a, b = (a[0] * 0.85, a[1] * 0.85), (b[0] * 0.85, b[1] * 0.85)
        if lod == 1 and i == 1:
            continue
        _loft(p, [a, b], [(-0.3, 0.0), (-0.12, 0.2), (0.12, 0.2), (0.3, 0.0)], ["moss", "rock", "moss"],
              [(1.0, 1.0), (1.0, 1.0)], caps=False)
    for k in range(4 if lod == 0 else 2):
        r = plan.uniform(0.2, 0.35)
        p.stone((plan.uniform(-2.6, 2.6), plan.uniform(-1.9, 1.9), r * 0.2), (r, r * 0.8, r * 0.5), 6, "stone", p.plan(k + 70),
                floor=0.0, sink=0.1)
    _tufts(p, lod, [(plan.uniform(-2.5, 2.5), plan.uniform(-1.8, 1.8)) for _ in range(8 if lod == 0 else 2)], 0.5, "crop")


# Causes: what the event that emptied a house leaves beside it. Each stands on its own, about 6 m across.

def ruin_scorch(p, lod):
    plan = p.plan(21)
    pts = [(math.cos(a / 9 * math.tau) * (3.1 + plan.uniform(-0.5, 0.4)), math.sin(a / 9 * math.tau) * (2.5 + plan.uniform(-0.4, 0.4)), 0.02)
           for a in range(9)]
    _poly(p, pts, "char", 0.55)
    _poly(p, [(x * 0.5, y * 0.5, 0.03) for x, y, _ in pts], "char", 0.4)
    # a breached wall: two sections of blackened daub with the gap burnt through
    for x0, x1, h in ((-2.6, -0.5, 1.5), (0.9, 2.6, 0.7)):
        p.box(((x0 + x1) / 2, 1.2, h / 2 - 0.1), (x1 - x0, 0.3, h + 0.2), "daub", lambda co: 0.28 + 0.2 * co.z, rot_z=0.0)
        p.box(((x0 + x1) / 2, 1.2, h + 0.02), (x1 - x0 - 0.2, 0.32, 0.18), "char", 0.35)
    _fallen_roof(p, lod, plan, 6, "char")
    for k in range(3 if lod == 0 else 1):  # burnt posts still upright
        x, y = plan.uniform(-2, 2), plan.uniform(-1.5, 0.5)
        h = plan.uniform(0.7, 1.7)
        p.tube((x, y, -0.2), (x + 0.05, y, h), 0.13, 0.08, 4, "char", 0.4, cap=False)
    if lod == 0:
        for k in range(5):
            r = plan.uniform(0.15, 0.3)
            p.stone((plan.uniform(-2.6, 2.6), plan.uniform(-2, 2), r * 0.3), (r, r, r * 0.5), 6, "char", p.plan(k + 90), floor=0.0)


def ruin_silt_fan(p, lod):
    plan = p.plan(22)
    # pale silt spread out from the wall, in layered lobes, with a darker line where the water stood
    for (r, z, slot, sh) in ((3.2, 0.03, "daub", 0.85), (2.1, 0.07, "daub", 1.0)):
        n = 10 if lod == 0 else 7
        pts = [(math.cos(k / n * math.tau) * r * plan.uniform(0.8, 1.15) * 1.25, math.sin(k / n * math.tau) * r * plan.uniform(0.8, 1.1) - 0.3, z)
               for k in range(n)]
        _poly(p, pts, slot, sh)
    p.box((0.0, 1.5, 0.35), (3.4, 0.5, 0.9), "daub", 0.7)  # silt-caked foot of the wall stub
    p.box((0.0, 1.5, 0.9), (3.4, 0.5, 0.5), "stone", 0.95)
    p.box((0.0, 1.5, 0.67), (3.46, 0.54, 0.08), "soil", 0.5)  # the watermark
    p.box((-1.9, 1.5, 0.3), (0.5, 0.5, 0.6), "stone", 0.8)
    if lod == 0:
        p.tube((-2.0, -0.8, 0.15), (1.4, -1.6, 0.2), 0.12, 0.09, 4, "bark", 0.6)  # drift timber
        for k in range(3):
            r = plan.uniform(0.15, 0.3)
            p.stone((plan.uniform(-2, 2), plan.uniform(-1.2, 0.8), r * 0.3), (r, r, r * 0.5), 6, "stone", p.plan(k + 95), floor=0.0)
        for k in range(4):  # ripple lines in the silt
            y = -1.6 + k * 0.5
            p.box((0.0, y, 0.09), (2.4 - k * 0.3, 0.05, 0.03), "soil", 0.8)


def ruin_granary_empty(p, lod):
    plan = p.plan(23)
    r, z0 = 2.0, 0.9
    seg = 12 if lod == 0 else 6
    for k in range(6):
        a = k / 6 * math.tau
        x, y = math.cos(a) * r * 0.7, math.sin(a) * r * 0.7
        if k == 4:  # a staddle stone toppled
            p.tube((x, y, 0.15), (x + 0.5, y + 0.1, 0.15), 0.18, 0.14, 5, "stone", 0.7)
            continue
        p.tube((x, y, -0.2), (x, y, z0), 0.17, 0.14, 5 if lod == 0 else 4, "stone", 0.7)
    p.tube((0.0, 0.0, z0), (0.0, 0.0, z0 + 0.12), r, r, seg, "timber", 0.55)
    # the drum: a ring of daub walls, open at the front where the door was, down at one side
    n = seg
    for k in range(n):
        a0, a1 = k / n * math.tau + math.pi * 1.5 + 0.28, (k + 1) / n * math.tau + math.pi * 1.5 + 0.28
        if k >= n - 1:
            continue  # the doorway
        h = (1.9, 1.7, 1.2, 0.6, 0.45, 0.5, 0.8, 1.3, 1.9, 2.0, 1.9, 1.4)[k % 12] if lod == 0 else (1.7, 1.0, 0.5, 1.1, 1.9, 1.8, 1.5, 1.2)[k % 8]
        P = lambda a, zz, rr: (math.cos(a) * rr, math.sin(a) * rr, zz)
        p.quad(P(a0, z0, r), P(a1, z0, r), P(a1, z0 + h, r), P(a0, z0 + h, r), "daub", lambda co: 0.5 + 0.3 * (co.z - z0), both=False)
        p.quad(P(a1, z0, r - 0.2), P(a0, z0, r - 0.2), P(a0, z0 + h, r - 0.2), P(a1, z0 + h, r - 0.2), "daub", 0.4)
        p.quad(P(a0, z0 + h, r), P(a1, z0 + h, r), P(a1, z0 + h, r - 0.2), P(a0, z0 + h, r - 0.2), "daub", 0.8)
    # roof: a few thatch panels left on the far side, rafters bare, the rest fallen inside
    tipz = z0 + 3.4
    for k in range(4 if lod == 0 else 3):
        a = 0.2 + k * 0.5
        p.tube((math.cos(a) * r * 1.05, math.sin(a) * r * 1.05, z0 + 1.7), (math.cos(a + 0.2) * 0.2, math.sin(a + 0.2) * 0.2, tipz - k * 0.35),
               0.07, 0.06, 3, "timber", 0.55, cap=False)
    for k in range(3):
        a = 0.3 + k * 0.55
        p.quad((math.cos(a) * r * 1.2, math.sin(a) * r * 1.2, z0 + 1.6), (math.cos(a + 0.45) * r * 1.2, math.sin(a + 0.45) * r * 1.2, z0 + 1.6),
               (math.cos(a + 0.45) * 0.3, math.sin(a + 0.45) * 0.3, tipz - 0.5 - k * 0.2), (math.cos(a) * 0.3, math.sin(a) * 0.3, tipz - 0.4 - k * 0.2),
               "thatch", 0.8, both=True)
    p.blob((0.0, -r * 1.3, 0.2), 0.9, 1, "thatch", squash=0.35, rough=0.3, smooth=False)  # the roof fallen in front
    if lod == 0:
        p.box((-0.2, -r - 0.9, 0.12), (0.12, 0.9, 0.12), "timber", 0.6, rot_z=0.4)  # a broken door board
        _tufts(p, lod, [(plan.uniform(-2.5, 2.5), plan.uniform(-2.5, 2.5)) for _ in range(6)], 0.4, "crop")


def ruin_dry_landing(p, lod):
    plan = p.plan(24)
    # cracked, dry bank
    _poly(p, [(-3.4, -3.0, 0.02), (3.4, -3.0, 0.02), (3.4, 3.0, 0.02), (-3.4, 3.0, 0.02)], "daub", 0.7)
    _poly(p, [(-3.4, -3.0, 0.03), (-1.0, -3.0, 0.03), (-1.4, 3.0, 0.03), (-3.4, 3.0, 0.03)], "soil", 0.6)  # the old waterline mud
    if lod == 0:
        zig = [(-0.8, -2.8), (0.2, -1.6), (-0.5, -0.4), (0.6, 0.8), (-0.2, 2.0), (0.4, 2.9)]
        for (a, b) in zip(zig, zig[1:]):
            p.quad((a[0] - 0.03, a[1], 0.045), (a[0] + 0.03, a[1], 0.045), (b[0] + 0.03, b[1], 0.045), (b[0] - 0.03, b[1], 0.045), "soil", 0.35)
        for k in range(6):
            x, y = plan.uniform(0.8, 3.0), plan.uniform(-2.6, 2.6)
            p.quad((x, y, 0.045), (x + plan.uniform(0.5, 1.1), y + plan.uniform(-0.3, 0.3), 0.045),
                   (x + 0.9, y + 0.07, 0.045), (x, y + 0.06, 0.045), "soil", 0.35)
    # a boardwalk on two rows of posts, one end down
    for k, x in enumerate((-2.2, -0.6, 1.0, 2.6)):
        for sy in (-0.55, 0.55):
            if k == 3 and sy > 0:
                p.tube((x, sy, 0.1), (x + 0.9, sy + 0.2, 0.25), 0.1, 0.09, 4, "bark", 0.5)  # a post fallen
                continue
            h = 0.9 - 0.15 * k
            p.tube((x, sy, -0.2), (x, sy, h), 0.1, 0.09, 4 if lod == 0 else 3, "bark", ground_ao(h, 0.5), cap=lod == 0)
    for k in range(6):
        if k == 4:
            continue
        x = -2.4 + k * 0.62
        z = 0.95 - 0.15 * (k * 0.62 / 1.6) - 0.1 * (k == 5) * 0
        z = max(0.35, 0.95 - 0.16 * k * 0.9)
        p.box((x, 0.0, z), (0.5, 1.5, 0.08), "timber", 0.75, rot_z=0.0, tilt=((0.0 if k < 5 else 0.35), 'Y'))
    for k in range(3 if lod == 0 else 1):  # landing posts, bare, on the old shore
        x, y = -3.0 + plan.uniform(-0.2, 0.2), -2.2 + k * 1.1
        h = plan.uniform(1.3, 2.0)
        p.tube((x, y, -0.3), (x + plan.uniform(-0.1, 0.1), y, h), 0.17, 0.14, 5 if lod == 0 else 4, "timber", ground_ao(h, 0.5), cap=lod == 0)


# Works that outlast houses.

def ruin_road_bed(p, lod):
    # 10 m of hollow way along y: a worn bed between grassed lips.
    plan = p.plan(31)
    n = 6 if lod == 0 else 3
    path = [(0.0, (i / n - 0.5) * 10.0) for i in range(n + 1)]
    prof = [(-2.3, 0.0), (-1.6, 0.3), (-1.1, 0.32), (-0.85, 0.04), (0.85, 0.04), (1.1, 0.32), (1.6, 0.3), (2.3, 0.0)]
    slots = ["moss", "leaf2", "soil", "soil", "soil", "leaf2", "moss"]
    scales = [(plan.uniform(0.9, 1.15), plan.uniform(0.8, 1.2)) for _ in range(n + 1)]
    _loft(p, path, prof, slots, scales, caps=False)
    if lod == 0:
        for x in (-0.45, 0.45):  # ruts
            _loft(p, [(x, -5.0), (x, 5.0)], [(-0.1, 0.05), (0.0, 0.0), (0.1, 0.05)], "soil", [(1, 1)] * 2, shade=0.45, caps=False)
        _tufts(p, lod, [(plan.uniform(-0.2, 0.2), plan.uniform(-4.5, 4.5)) for _ in range(7)], 0.35, "crop")
        for k in range(4):
            r = plan.uniform(0.12, 0.25)
            p.stone((plan.uniform(-0.7, 0.7), plan.uniform(-4.5, 4.5), r * 0.2), (r, r, r * 0.5), 6, "stone", p.plan(k + 80), floor=0.0)


def ruin_field_bank(p, lod):
    # 10 m of low field bank along y: earth and stone, grassed, a few stones left on top.
    plan = p.plan(32)
    n = 6 if lod == 0 else 3
    path = [(0.0, (i / n - 0.5) * 10.0) for i in range(n + 1)]
    prof = [(-1.1, -0.05), (-0.6, 0.28), (-0.15, 0.4), (0.15, 0.4), (0.6, 0.28), (1.1, -0.05)]
    scales = [(plan.uniform(0.85, 1.15), plan.uniform(0.7, 1.2)) for _ in range(n + 1)]
    _loft(p, path, prof, ["soil", "moss", "leaf2", "leaf2", "moss"], scales)
    for k in range(7 if lod == 0 else 3):
        r = plan.uniform(0.2, 0.36)
        y = -4.5 + k * 1.45
        p.stone((plan.uniform(-0.2, 0.2), y, 0.3), (r * 1.2, r, r * 0.6), 7 if lod == 0 else 6, "stone" if k % 2 else "rock", p.plan(k + 60),
                floor=0.0, sink=0.1, rot=plan.uniform(0, 3))
    _tufts(p, lod, [(plan.uniform(-0.5, 0.5), plan.uniform(-4.6, 4.6)) for _ in range(8 if lod == 0 else 2)], 0.4, "crop")


def ruin_terrace_bank(p, lod):
    # A stepped retaining edge along y; the high side lies toward -x (as terrace_step). Two risers of tumbled stone.
    plan = p.plan(33)
    n = 5 if lod == 0 else 3
    path = [(0.0, (i / n - 0.5) * 10.0) for i in range(n + 1)]
    prof = [(-2.6, 1.1), (-1.0, 1.1), (-0.8, 0.58), (0.0, 0.58), (0.2, 0.0), (2.6, 0.0)]
    slots = ["leaf2", "stone", "moss", "stone", "leaf2"]
    scales = [(1.0, plan.uniform(0.75, 1.1)) for _ in range(n + 1)]
    scales[2] = (1.0, 0.45)  # a stretch where the retaining wall has slumped
    _loft(p, path, prof, slots, scales)
    for k in range(9 if lod == 0 else 4):
        r = plan.uniform(0.18, 0.4)
        p.stone((plan.uniform(0.7, 1.4), -4.6 + k * 1.15, r * 0.3), (r, r * 0.9, r * 0.55), 7 if lod == 0 else 6, "stone" if k % 3 else "rock",
                p.plan(k + 50), floor=0.0, sink=0.08, rot=plan.uniform(0, 3))
    _tufts(p, lod, [(plan.uniform(-2.4, 0.2), plan.uniform(-4.6, 4.6)) for _ in range(7 if lod == 0 else 2)], 0.4, "crop")


def ruin_canal_bed(p, lod):
    # 10 m of dry canal along x: a grassed bed between low banks, a ruined sluice.
    plan = p.plan(34)
    n = 5 if lod == 0 else 3
    path = [((i / n - 0.5) * 10.0, 0.0) for i in range(n + 1)]
    prof = [(-2.3, 0.0), (-1.6, 0.42), (-1.15, 0.45), (-0.75, -0.18), (0.75, -0.18), (1.15, 0.45), (1.6, 0.42), (2.3, 0.0)]
    slots = ["moss", "soil", "soil", "crop", "soil", "soil", "moss"]
    scales = [(plan.uniform(0.9, 1.1), plan.uniform(0.85, 1.1)) for _ in range(n + 1)]
    _loft(p, path, prof, slots, scales, caps=False)
    for sy in (-0.85, 0.85):  # sluice posts, broken
        h = 0.5 if sy < 0 else 1.1
        p.tube((1.5, sy, -0.3), (1.5 + 0.05, sy, h), 0.1, 0.07, 4 if lod == 0 else 3, "bark", ground_ao(h, 0.5), cap=lod == 0)
    if lod == 0:
        p.box((1.0, 0.1, -0.1), (0.9, 0.2, 0.08), "timber", 0.6, rot_z=0.5)  # the fallen board
        _tufts(p, lod, [(plan.uniform(-4.5, 4.5), plan.uniform(-0.6, 0.6)) for _ in range(8)], 0.5, "leaf2")
        for k in range(3):
            p.stone((plan.uniform(-4, 4), plan.uniform(-0.5, 0.5), -0.1), (0.2, 0.18, 0.1), 6, "stone", p.plan(k + 85), floor=-0.18)


def ruin_landing_posts(p, lod):
    # A few stumps of landing posts at a shoreline, with a ribbon of shingle.
    plan = p.plan(35)
    _poly(p, [(-3.2, -1.1, 0.02), (3.2, -1.3, 0.02), (3.0, 0.4, 0.02), (-3.4, 0.5, 0.02)], "stone", 0.8)
    for k, x in enumerate((-2.2, -0.9, 0.3, 1.5, 2.6)):
        h = (0.9, 0.5, 1.2, 0.3, 0.7)[k]
        y = plan.uniform(-0.3, 0.3)
        lean = plan.uniform(-0.12, 0.12)
        p.tube((x, y, -0.3), (x + lean, y, h), 0.17, 0.12, 5 if lod == 0 else 4, "bark", ground_ao(h, 0.5), cap=lod == 0)
        if lod == 0:
            p.tube((x + lean, y, h - 0.1), (x + lean, y, h + 0.01), 0.12, 0.1, 5, "char", 0.5)
    if lod == 0:
        p.tube((-1.5, 0.9, 0.12), (1.2, 1.2, 0.12), 0.1, 0.09, 4, "bark", 0.55)  # a rotted cross-beam
        for k in range(8):
            r = plan.uniform(0.08, 0.2)
            p.stone((plan.uniform(-3, 3), plan.uniform(-1, 0.3), r * 0.3), (r, r, r * 0.5), 6, "stone" if k % 2 else "rock", p.plan(k + 55), floor=0.0)


# --- Knowledge travels: what a people knows, believes and how it decides ----------------------------
#
# Every model below stands for state the culture model carries (sim/culture.h):
# a practice a village uses, a belief its people hold, a chief's seat or a
# council. The game draws them only where that state is true.

def stake(p, x, y, h, r, lod, slot="timber", lean=(0.0, 0.0)):
    # A sharpened stake: a shaft and a cone point.
    seg = 5 if lod == 0 else 3
    top = Vector((x + lean[0], y + lean[1], h))
    p.tube((x, y, -0.3), top, r, r * 0.9, seg, slot, ground_ao(h, 0.55), cap=False)
    tip = top + Vector((lean[0] * 0.2, lean[1] * 0.2, r * 3.2))
    p.tube(top, tip, r * 0.9, 0.01, seg, "timber" if slot != "timber" else "rope", 0.95, cap=False)


def palisade(p, lod):
    # A run of the village palisade, 8 m along x: stakes of uneven height,
    # sharpened, bound by two rails behind; a walkway step at LOD0.
    rng = p.rng
    n = 18 if lod == 0 else 9
    for k in range(n):
        x = -4.0 + (k + 0.5) * 8.0 / n
        h = 2.6 + rng.uniform(-0.35, 0.35)
        stake(p, x, 0.0, h, 0.2 if lod == 0 else 0.36, lod, lean=(rng.uniform(-0.05, 0.05), rng.uniform(-0.08, 0.04)))
    for z in ((0.7, 1.9) if lod == 0 else (1.3,)):
        p.tube((-4.0, 0.3, z), (4.0, 0.3, z), 0.1, 0.1, 4 if lod == 0 else 3, "timber", 0.6, cap=False)
    if lod == 0:
        for x in (-3.0, 0.0, 3.0):  # braces
            p.tube((x, 0.3, 1.9), (x, 1.6, -0.1), 0.09, 0.09, 3, "timber", 0.55, cap=False)
        p.quad((-4.0, 0.2, 0.02), (4.0, 0.2, 0.02), (4.0, -0.6, 0.02), (-4.0, -0.6, 0.02), "soil", 0.7)  # the trodden ditch line


def palisade_gate(p, lod):
    # The gate: two tall posts with a lintel and a platform, the doors ajar.
    for x in (-1.8, 1.8):
        p.tube((x, 0, -0.3), (x, 0, 4.2), 0.32, 0.28, 6 if lod == 0 else 4, "bark", ground_ao(4.2, 0.5))
        stake(p, x, 0, 4.2, 0.28, lod, "bark")
    p.box((0, 0, 3.6), (4.4, 0.5, 0.35), "timber", 0.7)
    if lod == 0:
        p.box((0, 0.4, 3.95), (4.0, 1.2, 0.12), "timber", 0.75)  # the lookout's planks
        for x in (-1.75, 1.75):
            p.box((x, 0.4, 4.4), (0.12, 1.1, 0.8), "timber", 0.7)
    # Doors: two leaves of planks, swung in.
    for sx in (-1, 1):
        cx = sx * 1.6
        p.box((cx - sx * 0.55 * math.cos(0.6), 0.55 * math.sin(0.6) + 0.1, 1.4), (1.1, 0.12, 2.8), "timber", 0.65, rot_z=sx * 0.6)
    # Short stub runs either side, so the gate reads as part of the wall.
    for sx in (-1, 1):
        for k in range(3 if lod == 0 else 2):
            stake(p, sx * (2.4 + k * 0.5), 0.0, 2.7, 0.2 if lod == 0 else 0.3, lod)


def stone_wall_ring(p, lod):
    # A run of a drystone village wall, 8 m along x, 1.7 m high: where timber
    # is short, the palisade's stakes are stones (an adaptation, not a new idea).
    rng = p.rng
    courses = 4 if lod == 0 else 2
    for c in range(courses):
        z = c * 1.7 / courses
        x = -4.0 + (0.3 if c % 2 else 0.0)
        while x < 4.0:
            w = rng.uniform(0.7, 1.2) if lod == 0 else 2.0
            w = min(w, 4.0 - x)
            p.box((x + w / 2, rng.uniform(-0.05, 0.05), z + 1.7 / courses / 2), (w - 0.06, 0.9 - c * 0.08, 1.7 / courses - 0.04), "stone",
                  lambda co: 0.6 + 0.4 * co.z / 1.8, rot_z=rng.uniform(-0.04, 0.04))
            x += w
    p.box((0, 0, 1.78), (8.0, 0.7, 0.16), "rock", 0.85)  # coping
    if lod == 0:
        for k in range(3):
            p.blob((rng.uniform(-3.5, 3.5), 0.7, 0.12), 0.35, 1, "moss", squash=0.4, rough=0.3)


def canal(p, lod):
    # A canal run, 10 m along x: water between raised banks of dug earth, a
    # board sluice at LOD0. Drawn through fields beside a river.
    p.prism([(-5.0, -0.7), (5.0, -0.7), (5.0, 0.7), (-5.0, 0.7)], -0.25, -0.05, "rock", 0.62)  # the water, dark and wet
    for sy in (-1, 1):
        y0, y1 = sy * 0.7, sy * 1.7
        top = 0.45
        p.quad((-5.0, y0, -0.05), (5.0, y0, -0.05), (5.0, sy * 1.05, top), (-5.0, sy * 1.05, top), "soil", 0.6, both=False) if sy < 0 else \
            p.quad((5.0, y0, -0.05), (-5.0, y0, -0.05), (-5.0, sy * 1.05, top), (5.0, sy * 1.05, top), "soil", 0.6)
        if sy < 0:
            p.quad((-5.0, sy * 1.05, top), (5.0, sy * 1.05, top), (5.0, y1, 0.0), (-5.0, y1, 0.0), "moss", 0.9)
        else:
            p.quad((5.0, sy * 1.05, top), (-5.0, sy * 1.05, top), (-5.0, y1, 0.0), (5.0, y1, 0.0), "moss", 0.9)
    if lod == 0:
        # The sluice: two posts and a board.
        for sy in (-1, 1):
            p.tube((1.5, sy * 0.85, -0.3), (1.5, sy * 0.85, 1.1), 0.1, 0.1, 4, "timber", 0.7)
        p.box((1.5, 0, 0.35), (0.12, 1.5, 0.55), "timber", 0.6)
        p.box((1.5, 0, 1.1), (0.2, 2.0, 0.14), "timber", 0.75)


def ox(p, cx, cy, lod, rot=0.0):
    R = Matrix.Rotation(rot, 3, 'Z')
    def P(x, y, z):
        v = R @ Vector((x, y, z))
        return (cx + v.x, cy + v.y, v.z)
    p.box(P(0, 0, 1.05), (0.75, 1.9, 0.75), "soil", 0.8, rot_z=rot)            # body
    p.box(P(0, 1.15, 1.2), (0.45, 0.6, 0.45), "soil", 0.75, rot_z=rot)          # head
    if lod == 0:
        for sx in (-1, 1):
            p.tube(P(sx * 0.18, 1.3, 1.45), P(sx * 0.45, 1.35, 1.7), 0.05, 0.02, 3, "cloth", 0.9)  # horns
        for dx, dy in ((-0.25, -0.7), (0.25, -0.7), (-0.25, 0.7), (0.25, 0.7)):
            p.tube(P(dx, dy, 0.0), P(dx, dy, 0.72), 0.1, 0.09, 4, "soil", 0.6)
    else:
        p.box(P(0, 0, 0.35), (0.6, 1.6, 0.7), "soil", 0.6, rot_z=rot)


def plough_team(p, lod):
    # Two oxen under a yoke, the plough behind them and the ploughman, with
    # furrows turned behind: the plough at work in a field.
    ox(p, -0.55, 1.6, lod)
    ox(p, 0.55, 1.6, lod)
    p.tube((-1.1, 2.4, 1.55), (1.1, 2.4, 1.55), 0.07, 0.07, 4, "timber", 0.8)      # yoke
    p.tube((0, 2.4, 1.5), (0, -0.6, 0.6), 0.07, 0.07, 4, "timber", 0.75)          # beam
    p.tube((0, -0.6, 0.6), (0, -0.9, -0.05), 0.1, 0.06, 4, "rock", 0.7)          # share
    p.tube((0, -0.8, 0.4), (0.25, -1.8, 1.1), 0.05, 0.05, 3, "timber", 0.7)       # handle
    # The ploughman.
    p.tube((0.35, -2.1, 0.0), (0.35, -2.1, 1.1), 0.18, 0.16, 5 if lod == 0 else 3, "cloth", 0.75)
    p.blob((0.35, -2.1, 1.35), 0.17, 1, "daub", rough=0.05, smooth=True)
    # Furrows behind, dark turned earth.
    n = 5 if lod == 0 else 2
    for k in range(n):
        y = -2.6 - k * 0.0
        x = -1.6 + k * 3.2 / max(n - 1, 1)
        p.quad((x - 0.16, -5.0, 0.04), (x + 0.16, -5.0, 0.04), (x + 0.18, -0.6, 0.04), (x - 0.18, -0.6, 0.04), "soil", 0.5)


def drying_rack(p, lod):
    # A fish-drying rack: A-frames with poles, fish hung in rows, a smoky fire beneath.
    for x in (-2.0, 2.0):
        p.tube((x, -0.8, 0), (x, 0, 2.0), 0.07, 0.06, 4 if lod == 0 else 3, "timber", 0.7)
        p.tube((x, 0.8, 0), (x, 0, 2.0), 0.07, 0.06, 4 if lod == 0 else 3, "timber", 0.7)
    for z, y in ((1.95, 0.0), (1.3, -0.35), (1.3, 0.35)) if lod == 0 else ((1.95, 0.0),):
        p.tube((-2.3, y, z), (2.3, y, z), 0.045, 0.045, 3, "timber", 0.8, cap=False)
        n = 9 if lod == 0 else 5
        for k in range(n):
            x = -1.8 + k * 3.6 / (n - 1)
            # A fish: a long diamond hanging from the pole.
            p.tri((x - 0.12, y, z - 0.05), (x + 0.12, y, z - 0.05), (x, y, z - 0.75), "grain", 0.85, sway=0.5, both=True)
            if lod == 0:
                p.tri((x - 0.14, y, z - 0.75), (x + 0.14, y, z - 0.75), (x, y, z - 0.6), "rope", 0.7, sway=0.6, both=True)
    if lod == 0:
        for k in range(5):
            a = k * 1.25
            p.blob((math.cos(a) * 0.4, math.sin(a) * 0.4 - 1.6, 0.1), 0.18, 1, "stone", squash=0.6, rough=0.2, smooth=False)
        p.blob((0, -1.6, 0.1), 0.22, 1, "char", squash=0.4)


def river_posts(p, lod):
    # "The river gives and takes": carved posts at the water's edge, ochre
    # bands and cloth streamers, offerings on a flat stone.
    rng = p.rng
    for k, (x, y, h) in enumerate(((-1.4, 0.0, 3.4), (0.0, 0.5, 4.2), (1.4, 0.0, 3.0))):
        p.tube((x, y, -0.3), (x, y, h), 0.2, 0.17, 6 if lod == 0 else 4, "timber", ground_ao(h, 0.5))
        for b in range(2 if lod == 0 else 1):
            z = h - 0.6 - b * 1.1
            p.tube((x, y, z), (x, y, z + 0.35), 0.22, 0.22, 6 if lod == 0 else 4, "paint", 0.9, cap=False)
        if lod == 0:
            p.quad((x, y + 0.2, h - 0.2), (x + 0.1, y + 0.25, h - 0.25), (x + 0.5, y + 1.0, h - 1.6), (x + 0.4, y + 0.95, h - 1.6), "cloth", 0.9,
                   sway=1.0, both=True)
    p.prism([(-0.9, -1.4), (0.9, -1.4), (1.0, -0.6), (-1.0, -0.6)], -0.1, 0.25, "stone", 0.8)
    if lod == 0:
        for k in range(3):
            p.blob((-0.5 + k * 0.5, -1.0, 0.35), 0.13, 1, "grain", rough=0.1)


def ancestor_stones(p, lod):
    # "The lean years are remembered": standing stones in a short row by the
    # stores, a cairn of fieldstones, a pot of seed set before the tallest.
    rng = p.rng
    for k, h in enumerate((2.6, 3.4, 2.2, 2.9)):
        x = -2.1 + k * 1.4
        r = bmesh.ops.create_cube(p.bm, size=1.0, matrix=Matrix.Translation((x, 0, h / 2 - 0.2)) @ Matrix.Rotation(rng.uniform(-0.15, 0.15), 4, 'Z')
                                  @ Matrix.Rotation(rng.uniform(-0.06, 0.06), 4, 'Y') @ Matrix.Diagonal((0.7, 0.45, h, 1.0)))
        p.paint(p.faces_of(r["verts"]), "rock", lambda co: 0.55 + 0.45 * min(1.0, co.z / 3.0))
    if lod == 0:
        for k in range(7):
            a = k * 0.9
            p.blob((2.4 + math.cos(a) * 0.5, 1.2 + math.sin(a) * 0.5, 0.25 + (k % 3) * 0.25), 0.35, 1, "stone", squash=0.7, rough=0.25, smooth=False)
        p.tube((-0.7, -0.6, 0.0), (-0.7, -0.6, 0.45), 0.25, 0.3, 6, "daub", 0.8)
        p.blob((-0.7, -0.6, 0.48), 0.2, 1, "grain", squash=0.5, rough=0.1)


def feast_ground(p, lod):
    # "The guest is fed": a long table of split logs with benches, a big
    # cooking fire with a spit, a post hung with gifts for strangers.
    p.box((0, 0, 0.8), (6.0, 1.0, 0.16), "timber", 0.85)
    for x in (-2.6, 0.0, 2.6):
        p.box((x, 0, 0.4), (0.25, 0.8, 0.8), "timber", 0.6)
    for sy in (-1, 1):
        p.box((0, sy * 1.0, 0.45), (6.0, 0.35, 0.12), "timber", 0.8)
        if lod == 0:
            for x in (-2.6, 0.0, 2.6):
                p.box((x, sy * 1.0, 0.2), (0.2, 0.3, 0.4), "timber", 0.55)
    if lod == 0:
        for k in range(6):
            p.blob((-2.4 + k * 0.95, 0.0, 0.95), 0.16, 1, "grain" if k % 2 else "crop", squash=0.6, rough=0.1)
    # The fire and spit.
    for k in range(6 if lod == 0 else 4):
        a = k / (6 if lod == 0 else 4) * math.tau
        p.blob((4.6 + math.cos(a) * 0.7, math.sin(a) * 0.7, 0.12), 0.2, 1, "stone", squash=0.6, rough=0.2, smooth=False)
    p.blob((4.6, 0, 0.15), 0.4, 1, "char", squash=0.4)
    for sy in (-1, 1):
        p.tube((4.6, sy * 0.9, 0), (4.6, sy * 0.9, 1.3), 0.06, 0.06, 3, "timber", 0.7)
    p.tube((4.6, -1.0, 1.25), (4.6, 1.0, 1.25), 0.05, 0.05, 3, "timber", 0.7)
    # The gift post.
    p.tube((-4.4, 0, -0.2), (-4.4, 0, 3.2), 0.16, 0.13, 5 if lod == 0 else 3, "bark", ground_ao(3.2, 0.5))
    p.tube((-4.4, -0.8, 2.8), (-4.4, 0.8, 2.8), 0.06, 0.06, 3, "timber", 0.8)
    if lod == 0:
        for k, y in enumerate((-0.6, -0.2, 0.2, 0.6)):
            p.quad((-4.4, y - 0.12, 2.75), (-4.4, y + 0.12, 2.75), (-4.4, y + 0.12, 2.2 - (k % 2) * 0.2), (-4.4, y - 0.12, 2.2 - (k % 2) * 0.2),
                   "cloth" if k % 2 else "paint", 0.9, sway=0.9, both=True)


def war_poles(p, lod):
    # "The dead of the war are owed": tall poles painted red, hung with
    # shields of the fallen, a mound of the dead before them.
    for k, (x, h) in enumerate(((-1.6, 5.0), (0.0, 6.0), (1.6, 5.2))):
        p.tube((x, 0, -0.3), (x, 0, h), 0.15, 0.12, 6 if lod == 0 else 4, "paint", ground_ao(h, 0.6))
        p.tube((x, 0, h), (x, 0, h + 0.7), 0.12, 0.01, 4, "timber", 0.9)
        for b in range(2 if lod == 0 else 1):
            z = h - 1.2 - b * 1.4
            p.tube((x, -0.05, z), (x, -0.2, z), 0.45, 0.45, 8 if lod == 0 else 5, "timber" if b else "soil", 0.8)
    # The mound.
    p.blob((0, -2.6, 0.0), 1.8, 2 if lod == 0 else 1, "moss", squash=0.35, rough=0.12)
    if lod == 0:
        for k in range(5):
            a = k * 1.25
            p.blob((math.cos(a) * 1.9, -2.6 + math.sin(a) * 1.9, 0.2), 0.3, 1, "stone", squash=0.6, rough=0.25, smooth=False)


def chief_hall(p, lod):
    # The chief's great hall: the village hall's footprint (13 x 8 m, so it
    # stands wherever a hall can) but twice its height under a steep roof, the
    # ridge and crossed gable finials painted, banner poles at the door. Only
    # the seat of a chief has one.
    w, d, h = 13.0, 8.0, 3.8
    walls_box(p, 0, 0, w, d, h, "timber")
    if lod == 0:
        for k in range(7):
            x = -w / 2 + k * w / 6
            for y in (-d / 2 - 0.2, d / 2 + 0.2):
                p.box((x, y, h / 2), (0.45, 0.35, h + 0.4), "bark", ground_ao(h, 0.5))
    hw, hd = w / 2 + 0.9, d / 2 + 0.9
    z0, z1 = h - 0.2, h + 6.4
    e0, e1, e2, e3 = (-hw, -hd, z0), (hw, -hd, z0), (hw, hd, z0), (-hw, hd, z0)
    r0, r1 = (-hw + 1.6, 0, z1), (hw - 1.6, 0, z1)
    p.quad(e0, e1, r1, r0, "thatch", 1.0)
    p.quad(e2, e3, r0, r1, "thatch", 0.92)
    p.tri(e1, e2, r1, "thatch", 0.96)
    p.tri(e3, e0, r0, "thatch", 0.88)
    p.quad(r1, r0, e0, e1, "thatch", 0.3)
    p.quad(r0, r1, e2, e3, "thatch", 0.3)
    p.tube((r0[0], 0, z1 + 0.1), (r1[0], 0, z1 + 0.1), 0.22, 0.22, 5 if lod == 0 else 3, "paint", 0.85)
    for sx in (-1, 1):
        x = sx * (hw - 1.6)
        p.tube((x, 0, z1 - 0.3), (x + sx * 0.7, -0.9, z1 + 2.2), 0.15, 0.07, 4, "paint", 0.9)
        p.tube((x, 0, z1 - 0.3), (x + sx * 0.7, 0.9, z1 + 2.2), 0.15, 0.07, 4, "paint", 0.9)
    door(p, 0.0, -d / 2 - 0.03, 0.0, 2.6, 3.0, 0.0, "char")
    # Banner poles either side of the door.
    for x in (-3.2, 3.2):
        y = -d / 2 - 2.2
        p.tube((x, y, -0.2), (x, y, 8.5), 0.15, 0.12, 5 if lod == 0 else 3, "bark", ground_ao(8.5, 0.5))
        p.quad((x, y, 8.3), (x + 0.05, y - 2.0, 7.9), (x + 0.05, y - 1.8, 6.2), (x, y, 6.5), "paint", 0.95, sway=1.0, both=True)
    if lod == 0:
        p.box((0, -d / 2 - 1.2, 3.3), (4.4, 2.2, 0.14), "thatch", 0.85, tilt=(-0.22, 'X'))
        for x in (-1.9, 1.9):
            p.tube((x, -d / 2 - 2.1, 0), (x, -d / 2 - 2.1, 3.2), 0.16, 0.16, 5, "timber", 0.7)


def council_ring(p, lod):
    # Where the elders meet: log benches in a ring about a fire, an old
    # post (the council's own) in the middle, the ground trodden bare.
    rng = p.rng
    n = 8 if lod == 0 else 5
    p.prism([(math.cos(k / 12 * math.tau) * 5.5, math.sin(k / 12 * math.tau) * 5.5) for k in range(12)], 0.0, 0.03, "soil", 0.8)
    for k in range(n):
        a = k / n * math.tau
        c, s_ = math.cos(a), math.sin(a)
        t = Vector((-s_, c, 0)) * 1.1
        base = Vector((c * 4.0, s_ * 4.0, 0.35))
        p.tube(base - t, base + t, 0.28, 0.28, 6 if lod == 0 else 4, "bark", 0.75)
    p.tube((0, 0, -0.2), (0, 0, 3.6), 0.3, 0.22, 6 if lod == 0 else 4, "timber", ground_ao(3.6, 0.5))
    p.tube((0, 0, 3.0), (0, 0, 3.3), 0.32, 0.32, 6 if lod == 0 else 4, "paint", 0.9, cap=False)
    if lod == 0:
        for k in range(6):
            a = k / 6 * math.tau
            p.blob((1.6 + math.cos(a) * 0.5, math.sin(a) * 0.5, 0.1), 0.15, 1, "stone", squash=0.6, rough=0.2, smooth=False)
        p.blob((1.6, 0, 0.1), 0.25, 1, "char", squash=0.4)


def raised_store(p, lod):
    # Raised granaries: a plank storehouse on four tall posts with rat-guard
    # discs and a ladder; grain kept dry, off the ground.
    w, d, h0, h = 3.6, 3.0, 1.8, 2.2
    for x in (-w / 2 + 0.2, w / 2 - 0.2):
        for y in (-d / 2 + 0.2, d / 2 - 0.2):
            p.tube((x, y, -0.2), (x, y, h0), 0.14, 0.12, 5 if lod == 0 else 3, "timber", ground_ao(h0, 0.6))
            if lod == 0:
                p.tube((x, y, h0 - 0.4), (x, y, h0 - 0.32), 0.38, 0.38, 6, "stone", 0.85)
    p.box((0, 0, h0 + 0.08), (w + 0.2, d + 0.2, 0.16), "timber", 0.7)
    walls_box(p, 0, 0, w, d, h, "timber") if False else p.prism([(-w / 2, -d / 2), (w / 2, -d / 2), (w / 2, d / 2), (-w / 2, d / 2)],
                                                                  h0 + 0.16, h0 + h, "timber", lambda co: 0.65 + 0.35 * (co.z - h0) / h, top=False)
    hw, hd, z0, z1 = w / 2 + 0.45, d / 2 + 0.45, h0 + h - 0.1, h0 + h + 1.6
    e0, e1, e2, e3 = (-hw, -hd, z0), (hw, -hd, z0), (hw, hd, z0), (-hw, hd, z0)
    r0, r1 = (-hw, 0, z1), (hw, 0, z1)
    p.quad(e0, e1, r1, r0, "thatch", 1.0)
    p.quad(e2, e3, r0, r1, "thatch", 0.9)
    p.tri((-w / 2, -d / 2, z0), (-w / 2, d / 2, z0), (-w / 2, 0, z1 - 0.05), "timber", 0.7, both=True)
    p.tri((w / 2, d / 2, z0), (w / 2, -d / 2, z0), (w / 2, 0, z1 - 0.05), "timber", 0.7, both=True)
    p.quad(r1, r0, e0, e1, "thatch", 0.35)
    p.quad(r0, r1, e2, e3, "thatch", 0.35)
    if lod == 0:
        p.box((0, -d / 2 - 0.02, h0 + 1.1), (0.9, 0.05, 1.0), "char", 0.5)
        for x in (-0.25, 0.25):
            p.tube((x, -d / 2 - 1.5, 0.0), (x, -d / 2 - 0.1, h0 + 0.6), 0.05, 0.05, 3, "timber", 0.7)


def clay_store(p, lod):
    # Raised granaries where timber is short: beehive stores of clay on a
    # stone platform, sealed with a capstone, three together.
    for k, (x, y, r) in enumerate(((-1.6, 0.0, 1.3), (1.2, 0.9, 1.1), (1.0, -1.3, 1.0))):
        p.prism([(x + math.cos(a / 8 * math.tau) * (r + 0.35), y + math.sin(a / 8 * math.tau) * (r + 0.35)) for a in range(8)],
                -0.1, 0.45, "stone", 0.75)
        p.blob((x, y, 0.45), r, 2 if lod == 0 else 1, "daub", squash=1.45, rough=0.04,
               shade=lambda co, z=0.45, rr=r: 0.6 + 0.4 * max(0.0, min(1.0, (co.z - z) / (rr * 2.6))))
        p.tube((x, y, 0.45 + r * 1.35), (x, y, 0.45 + r * 1.55), 0.35, 0.3, 6 if lod == 0 else 4, "stone", 0.85)
        if lod == 0:
            p.box((x, y - r * 0.95, 0.9), (0.5, 0.1, 0.5), "char", 0.5, rot_z=0.0)


# --- Town Kit (Sprint: A Living Town) -------------------------------------------------------------

def _wheel(p, cx, cy, cz, radius, width, seg=8, slot="bark"):
    # A crisp faceted wheel whose axle runs along X.
    n = seg
    pts_l = []
    pts_r = []
    for i in range(n):
        a = i / n * math.tau
        pts_l.append(p.bm.verts.new((cx - width * 0.5, cy + math.cos(a) * radius, cz + math.sin(a) * radius)))
        pts_r.append(p.bm.verts.new((cx + width * 0.5, cy + math.cos(a) * radius, cz + math.sin(a) * radius)))
    faces = []
    for i in range(n):
        j = (i + 1) % n
        faces.append(p.bm.faces.new((pts_l[i], pts_l[j], pts_r[j], pts_r[i])))
    faces.append(p.bm.faces.new(list(reversed(pts_l))))
    faces.append(p.bm.faces.new(pts_r))
    p.paint(faces, slot, 0.72)


def dock(p, lod, kind):
    if kind == 0:
        # Timber pier/jetty deck (4.2 x 10.0 m along Y) on deep pilings reaching down into water.
        L, W, Z = 10.0, 4.2, 0.75
        ys = [-3.8, -1.3, 1.3, 3.8] if lod == 0 else [-3.5, 3.5]
        for y in ys:
            for sx in (-1, 1):
                x = sx * (W * 0.5 - 0.32)
                p.tube((x, y, -2.4), (x, y, Z + 0.55), 0.22, 0.18, 6 if lod == 0 else 4, "bark", ground_ao(Z + 0.55, 0.45))
                if lod == 0:
                    p.tube((x, y, 0.65), (x, y, 0.92), 0.24, 0.24, 6, "rope", 0.85, cap=False)
            p.box((0, y, Z - 0.22), (W - 0.2, 0.26, 0.26), "timber", 0.65)
        for sx in (-1, 1):
            p.box((sx * (W * 0.5 - 0.25), 0, Z - 0.05), (0.24, L, 0.24), "timber", 0.78)
        if lod == 0:
            n_planks = 14
            pw = L / n_planks
            for i in range(n_planks):
                y = -L * 0.5 + (i + 0.5) * pw
                shade = 0.84 + 0.14 * ((i * 7) % 3) * 0.5
                p.box((0, y, Z + 0.06), (W, pw * 0.88, 0.12), "timber", shade)
        else:
            p.box((0, 0, Z + 0.06), (W, L, 0.14), "timber", 0.86)
    elif kind == 1:
        # Timber wharf jib crane with hanging red-banded cargo sling (clear active-unloading silhouette).
        p.prism([(-1.7, -1.7), (1.7, -1.7), (1.7, 1.7), (-1.7, 1.7)], -0.6, 0.55, "stone", ground_ao(0.55, 0.6))
        p.tube((0, -0.3, 0.5), (0, -0.3, 6.4), 0.26, 0.2, 6 if lod == 0 else 4, "bark", 0.75)
        p.tube((0, -0.3, 5.2), (0, 3.8, 6.6), 0.18, 0.14, 6 if lod == 0 else 4, "timber", 0.88)
        p.tube((0, -0.3, 2.2), (0, 2.4, 5.9), 0.14, 0.12, 4, "timber", 0.72)
        if lod == 0:
            for sx in (-1.1, 1.1):
                p.tube((sx, -1.1, 0.5), (0, -0.3, 2.8), 0.12, 0.1, 4, "bark", 0.65)
            p.box((-0.1, -1.0, 1.1), (1.2, 1.0, 1.0), "stone", 0.8)  # counterweight
        p.tube((0, 3.6, 6.5), (0, 3.6, 2.9), 0.06, 0.06, 4, "rope", 0.9, sway=0.2)
        p.box((0, 3.6, 2.35), (1.05, 1.05, 0.95), "rope", 0.85, sway=0.15)
        p.box((0, 3.6, 2.35), (1.12, 0.28, 1.0), "paint", 0.92, sway=0.15)
    elif kind == 2:
        # Waterfront boathouse (6.5 x 8.0 m), dark slipway portal facing +Y water.
        w, d, h = 6.5, 8.0, 2.8
        p.prism([(-w * 0.5 - 0.3, -d * 0.5), (w * 0.5 + 0.3, -d * 0.5), (w * 0.5 + 0.3, d * 0.5), (-w * 0.5 - 0.3, d * 0.5)],
                -1.4, 0.35, "stone", 0.7)
        for sx in (-1, 1):
            p.box((sx * (w * 0.5 - 0.25), 0, 0.35 + h * 0.5), (0.5, d, h), "timber", 0.82)
        p.box((0, -d * 0.5 + 0.25, 0.35 + h * 0.5), (w, 0.5, h), "timber", 0.75)
        # Slipway dark interior + timber lintel at +Y front.
        p.quad((-w * 0.38, -d * 0.5 + 0.55, 0.36), (w * 0.38, -d * 0.5 + 0.55, 0.36),
               (w * 0.38, d * 0.45, 0.36), (-w * 0.38, d * 0.45, 0.36), "char", 0.4)
        p.box((0, d * 0.5 - 0.25, 0.35 + h - 0.35), (w, 0.5, 0.7), "bark", 0.65)
        for sx in (-1, 1):
            p.box((sx * (w * 0.42), d * 0.5 - 0.25, 0.35 + h * 0.5), (1.0, 0.55, h), "bark", 0.7)
        p.gable_roof(0, 0, w, d, h + 0.25, h + 2.85, "rock", over=0.55, rot=math.pi * 0.5, shade=0.92)
        for sy in (-1, 1):
            y = sy * d * 0.5
            p.tri((-w * 0.5, y, h + 0.35), (w * 0.5, y, h + 0.35), (0, y, h + 2.8), "timber", 0.82, both=True)
        if lod == 0:
            p.box((w * 0.5 + 0.55, -0.4, 0.7), (1.1, 3.6, 0.9), "timber", 0.78)
    else:
        # Stone quay apron (10 x 6 m), battered seawall on +Y seaward edge with timber bumper.
        w, d, h = 10.0, 6.0, 0.65
        p.prism([(-w * 0.5, -d * 0.5), (w * 0.5, -d * 0.5), (w * 0.5, d * 0.5), (-w * 0.5, d * 0.5)],
                -1.8, h, "stone", ground_ao(h, 0.6))
        p.box((0, 0, h - 0.04), (w - 0.4, d - 0.4, 0.1), "rock", 0.85)
        p.box((0, d * 0.5 + 0.14, h * 0.55), (w + 0.2, 0.28, 0.34), "bark", 0.65)
        if lod == 0:
            for k in range(3):
                p.box((w * 0.5 - 1.0, d * 0.5 - 0.5 - k * 0.8, 0.45 - k * 0.22), (1.4, 0.75, 0.26), "stone", 0.82)
            for sx in (-3.6, 0.0, 3.2):
                p.tube((sx, d * 0.5 - 0.45, h), (sx, d * 0.5 - 0.45, h + 0.7), 0.22, 0.2, 6, "bark", 0.75)


def cargo(p, lod, kind):
    # Readable stockpiles (3.4 x 2.8 m): imported trade goods (0..2: bold paint/cloth accents),
    # local goods (3..5: golden grain baskets, raw bark logs, drying fish), or empty skids (6).
    if kind in (0, 1, 2):
        # Timber trade pallet under imported cargo.
        p.box((0, 0, 0.08), (3.4, 2.6, 0.16), "timber", 0.7)
        if kind == 0:
            # salt_import: banded salt casks + vivid red-ochre merchant banner & pale salt crust caps.
            pts = [(-0.9, -0.5, 0.16), (0.0, -0.5, 0.16), (0.9, -0.5, 0.16),
                   (-0.45, 0.45, 0.16), (0.45, 0.45, 0.16), (0.0, -0.05, 1.3)]
            for i, (x, y, z) in enumerate(pts):
                if lod == 1 and i >= 4:
                    continue
                p.tube((x, y, z), (x, y, z + 1.15), 0.42, 0.46, 8 if lod == 0 else 5, "timber", 0.85)
                p.tube((x, y, z + 0.48), (x, y, z + 0.68), 0.48, 0.48, 8 if lod == 0 else 5, "paint", 0.95, cap=False)
                p.tube((x, y, z + 1.13), (x, y, z + 1.24), 0.39, 0.32, 6 if lod == 0 else 4, "cloth", 0.95)
            p.tube((1.4, 1.0, 0.16), (1.4, 1.0, 2.4), 0.08, 0.06, 4, "bark", 0.7)
            p.box((1.0, 1.0, 2.05), (0.75, 0.08, 0.55), "paint", 0.95, sway=0.2)
        elif kind == 1:
            # fiber_import: lashed pale cloth & rope bales with bold paint bands.
            bales = [(-0.75, -0.3, 0.65, 1.3, 1.2, 0.95, 0.1),
                     (0.65, -0.2, 0.65, 1.3, 1.2, 0.95, -0.15),
                     (-0.05, 0.45, 0.65, 1.4, 1.0, 0.95, 0.2),
                     (0.0, 0.05, 1.55, 1.35, 1.1, 0.9, 0.05)]
            for i, (x, y, z, sx, sy, sz, rz) in enumerate(bales):
                if lod == 1 and i == 2:
                    continue
                p.box((x, y, z), (sx, sy, sz), "cloth" if i % 2 == 0 else "rope", 0.9, rot_z=rz)
                p.box((x, y, z), (sx + 0.06, 0.24, sz + 0.06), "paint", 0.95, rot_z=rz)
                if lod == 0:
                    p.box((x, y, z), (0.22, sy + 0.06, sz + 0.06), "paint", 0.95, rot_z=rz)
        else:
            # timber_import: neatly milled plank & squared-beam stack with bright merchant strapping.
            for tier in range(4 if lod == 0 else 2):
                z = 0.35 + tier * 0.42
                p.box((0, -0.45, z), (3.1, 1.1, 0.36), "timber", 0.8 + 0.05 * tier)
                p.box((0, 0.55, z), (3.1, 0.9, 0.36), "timber", 0.76 + 0.05 * tier)
            for sx in (-1.05, 1.05):
                p.box((sx, 0.05, 0.95 if lod == 0 else 0.55), (0.2, 2.25, 1.6 if lod == 0 else 0.9), "paint", 0.94)
    elif kind == 3:
        # grain_local: woven mat, full burlap sacks, overflowing golden grain baskets & sheaves (no red paint).
        p.quad((-1.6, -1.2, 0.03), (1.6, -1.2, 0.03), (1.6, 1.2, 0.03), (-1.6, 1.2, 0.03), "thatch", 0.78)
        for i, (x, y, s) in enumerate([(-0.85, -0.35, 1.0), (-0.75, 0.55, 0.92), (0.05, 0.45, 1.05)]):
            p.blob((x, y, 0.48 * s), 0.52 * s, 1, "rope", squash=1.15, rough=0.12, smooth=False)
            p.tube((x, y, 0.85 * s), (x, y, 1.05 * s), 0.22 * s, 0.1 * s, 5, "rope", 0.85)
        for i, (x, y) in enumerate([(0.8, -0.4), (0.0, -0.45)]):
            if lod == 1 and i > 0:
                continue
            p.tube((x, y, 0.04), (x, y, 0.68), 0.4, 0.52, 8 if lod == 0 else 5, "rope", 0.8)
            p.blob((x, y, 0.68), 0.46, 1, "grain", squash=0.55, rough=0.18, smooth=False)
        if lod == 0:
            p.tube((1.05, 0.55, 0.04), (1.05, 0.55, 1.35), 0.42, 0.1, 6, "grain", 0.95)
    elif kind == 4:
        # timber_local: stacked round bark logs with bright freshly sawn timber ends.
        rows = [(0.0, 0.34, 4), (0.0, 0.86, 3), (0.0, 1.38, 2)] if lod == 0 else [(0.0, 0.45, 2), (0.0, 1.05, 1)]
        for _, z, count in rows:
            for k in range(count):
                y = (k - (count - 1) * 0.5) * 0.58
                p.tube((-1.45, y, z), (1.45, y, z), 0.26, 0.25, 6 if lod == 0 else 4, "bark", 0.72, cap=False)
                for sx in (-1.45, 1.45):
                    p.tube((sx, y, z), (sx + (0.04 if sx > 0 else -0.04), y, z), 0.25, 0.24, 6 if lod == 0 else 4, "timber", 0.95)
        if lod == 0:
            p.box((0.2, 1.25, 0.42), (0.9, 0.7, 0.75), "timber", 0.82, rot_z=0.3)
    elif kind == 5:
        # fish_local: A-frame wooden drying rack with pale hanging dried fish + catch baskets.
        for sx in (-1.35, 1.35):
            p.tube((sx, -0.7, -0.1), (sx, 0.0, 2.35), 0.1, 0.08, 4, "timber", 0.72)
            p.tube((sx, 0.7, -0.1), (sx, 0.0, 2.35), 0.1, 0.08, 4, "timber", 0.72)
        p.tube((-1.5, 0.0, 2.3), (1.5, 0.0, 2.3), 0.08, 0.08, 4, "bark", 0.8)
        n_fish = 5 if lod == 0 else 3
        for k in range(n_fish):
            x = -1.0 + k * (2.0 / max(1, n_fish - 1))
            p.box((x, 0.0, 1.55), (0.16, 0.34, 0.75), "cloth", 0.92, sway=0.35)
        p.tube((0.0, -0.85, 0.0), (0.0, -0.85, 0.65), 0.35, 0.45, 6 if lod == 0 else 4, "rope", 0.8)
    else:
        # empty_skids: depleted/drawn-down bay (bare skids, one tipped hollow cask shell, upturned empty basket).
        p.box((0, -0.55, 0.08), (2.8, 0.45, 0.16), "timber", 0.62)
        p.box((0, 0.55, 0.08), (2.8, 0.45, 0.16), "timber", 0.62)
        for sx in (-1.0, 0.0, 1.0):
            p.box((sx, 0.0, 0.18), (0.32, 1.9, 0.08), "timber", 0.56)
        p.tube((-0.7, 0.15, 0.46), (-0.1, -0.35, 0.46), 0.32, 0.32, 6 if lod == 0 else 4, "timber", 0.55, cap=False)
        if lod == 0:
            p.tube((0.8, 0.35, 0.04), (0.8, 0.35, 0.48), 0.36, 0.25, 6, "rope", 0.55)


def workshop(p, lod, kind):
    # Active workshops (8.0 x 5.5 m): 0 timber sawyard, 1 fiber loom, 2 salt boiling house, 3 market stall.
    if kind == 0:
        # Timber carpenter/sawyard shed.
        w, d, h = 8.2, 5.4, 2.8
        p.prism([(-w * 0.5, -d * 0.5), (w * 0.5, -d * 0.5), (w * 0.5, d * 0.5), (-w * 0.5, d * 0.5)], -0.5, 0.25, "stone", 0.72)
        for sx in (-3.6, 0.0, 3.6):
            for sy in (-2.2, 2.2):
                p.tube((sx, sy, 0.2), (sx, sy, h), 0.18, 0.16, 4, "bark", 0.68)
        p.box((0, d * 0.5 - 0.15, 0.25 + h * 0.5), (w - 0.4, 0.3, h), "timber", 0.78)
        p.gable_roof(0, 0, w, d, h - 0.1, h + 2.1, "rock", over=0.5, shade=0.92)
        p.box((2.4, -0.5, 0.75), (2.4, 1.1, 0.85), "timber", 0.85)  # beam worktable
        p.tube((-2.2, 0.0, 0.9), (0.4, 0.0, 0.9), 0.24, 0.22, 6 if lod == 0 else 4, "bark", 0.75)
        if lod == 0:
            p.box((-2.2, 1.7, 1.25), (1.1, 0.7, 1.9), "stone", 0.78)
            p.box((-2.2, 1.32, 0.8), (0.65, 0.08, 0.8), "char", 0.5)
    elif kind == 1:
        # Fiber weaver & dyeworker shed: closed half-timber back bay + front upright loom with hanging cloth.
        w, d, h = 8.0, 5.5, 2.7
        p.prism([(-w * 0.5, -d * 0.5), (w * 0.5, -d * 0.5), (w * 0.5, d * 0.5), (-w * 0.5, d * 0.5)], -0.5, 0.25, "stone", 0.7)
        walls_box(p, 0, 0.9, w - 0.6, 3.0, h + 0.2, "daub")
        door(p, -1.6, -0.62, 0.0, 1.1, 2.0, 0.0, "char")
        p.gable_roof(0, 0.2, w, d, h - 0.1, h + 2.2, "thatch", over=0.5, shade=0.95)
        for sx in (-3.2, 3.2):
            p.tube((sx, -2.1, 0.2), (sx, -2.1, h), 0.15, 0.14, 4, "bark", 0.72)
        # Loom frame with cloth sheet facing front yard.
        p.tube((1.0, -1.8, 0.25), (1.0, -1.8, 2.45), 0.1, 0.1, 4, "timber", 0.8)
        p.tube((2.8, -1.8, 0.25), (2.8, -1.8, 2.45), 0.1, 0.1, 4, "timber", 0.8)
        p.tube((0.9, -1.8, 2.35), (2.9, -1.8, 2.35), 0.09, 0.09, 4, "bark", 0.8)
        p.quad((1.15, -1.8, 0.55), (2.65, -1.8, 0.55), (2.65, -1.8, 2.3), (1.15, -1.8, 2.3), "cloth", 0.95, sway=0.3, both=True)
        if lod == 0:
            p.quad((1.4, -1.76, 1.1), (2.4, -1.76, 1.1), (2.4, -1.76, 1.65), (1.4, -1.76, 1.65), "paint", 0.92, sway=0.3, both=True)
    elif kind == 2:
        # Salt boiling / curing house: stone hearth furnace, tall chimney, pale brine pan trays.
        w, d, h = 8.0, 5.8, 2.6
        p.prism([(-w * 0.5, -d * 0.5), (w * 0.5, -d * 0.5), (w * 0.5, d * 0.5), (-w * 0.5, d * 0.5)], -0.5, 0.55, "stone", ground_ao(0.55, 0.6))
        walls_box(p, -0.8, 0.2, 5.4, 4.4, h + 0.5, "timber")
        p.gable_roof(-0.8, 0.2, 5.4, 4.4, h + 0.3, h + 2.5, "rock", over=0.5, shade=0.9)
        p.box((-2.2, 0.2, 2.8), (1.5, 1.5, 5.4), "stone", 0.84)  # kiln chimney
        p.box((-2.2, -2.02, 1.3), (1.2, 0.15, 1.1), "char", 0.65)
        # Evaporating salt trays out side by side (+X yard).
        for y in (-1.1, 1.0):
            p.box((2.7, y, 0.72), (2.0, 1.6, 0.24), "timber", 0.75)
            p.box((2.7, y, 0.85), (1.75, 1.35, 0.1), "cloth", 0.96)
    else:
        # Town market stall / weigh-house.
        w, d, h = 7.4, 4.8, 2.6
        p.prism([(-w * 0.5, -d * 0.5), (w * 0.5, -d * 0.5), (w * 0.5, d * 0.5), (-w * 0.5, d * 0.5)], -0.4, 0.3, "stone", 0.75)
        for sx in (-3.2, 0.0, 3.2):
            for sy in (-1.9, 1.9):
                p.tube((sx, sy, 0.3), (sx, sy, h), 0.14, 0.12, 4, "bark", 0.72)
        # Sloped striped cloth + red paint canopy.
        for s in range(5):
            x0 = -w * 0.5 + s * (w / 5.0)
            x1 = x0 + (w / 5.0)
            p.quad((x0, -d * 0.55, h - 0.1), (x1, -d * 0.55, h - 0.1), (x1, d * 0.55, h + 1.15), (x0, d * 0.55, h + 1.15),
                   "paint" if s % 2 == 0 else "cloth", 0.95, both=True)
        p.box((0, -1.0, 0.85), (w - 1.2, 1.0, 0.95), "timber", 0.82)
        if lod == 0:
            for k in range(3):
                x = -2.0 + k * 2.0
                p.blob((x, -1.0, 1.45), 0.42, 1, "grain" if k == 0 else "rope", squash=0.65, rough=0.18, smooth=False)


def kiln(p, lod):
    # Capabilities You Can See: a potter's yard (6 x 5 m). A domed updraft kiln of clay
    # over a stoke-hole that glows at night (char), a smoke vent on top, and the
    # wares set out to dry on a plank, with a heap of firewood.
    p.prism([(-3.0, -2.5), (3.0, -2.5), (3.0, 2.5), (-3.0, 2.5)], -0.4, 0.12, "soil", 0.62)
    p.blob((-0.8, 0.4, 0.2), 1.55, 2 if lod == 0 else 1, "daub", squash=0.95, rough=0.06, smooth=True)
    p.tube((-0.8, 0.4, 1.4), (-0.8, 0.4, 2.15), 0.42, 0.3, 6 if lod == 0 else 4, "daub", 0.78)
    p.tube((-0.8, 0.4, 2.1), (-0.8, 0.4, 2.2), 0.28, 0.28, 6 if lod == 0 else 4, "char", 0.5)
    p.box((-0.8, -1.1, 0.45), (0.8, 0.35, 0.7), "char", 0.6)  # the stoke-hole's fire
    # Firewood stacked by the kiln.
    for k in range(3 if lod == 0 else 1):
        p.tube((-2.6, -1.5 + 0.28 * k, 0.2), (-1.6, -1.5 + 0.28 * k, 0.2), 0.13, 0.13, 4, "bark", 0.7)
    # Pots drying on a plank.
    p.box((1.7, 0.3, 0.45), (2.2, 0.7, 0.12), "timber", 0.75)
    for k in range(4 if lod == 0 else 2):
        x = 0.9 + k * (1.6 / 3.0 if lod == 0 else 1.6)
        p.blob((x, 0.3, 0.78), 0.26, 1, "paint" if k % 2 == 0 else "daub", squash=1.2, rough=0.04, smooth=True)


def forge(p, lod, kind):
    # Capabilities You Can See: where metal is worked (6.5 x 5 m). 0: a smithy (copper and
    # bronze): an open-sided shed over a clay hearth that glows, bellows and an
    # anvil stone. 1: an iron bloomery: two tall clay shaft furnaces with
    # glowing tap-holes, a heap of charcoal and a slag heap.
    p.prism([(-3.25, -2.5), (3.25, -2.5), (3.25, 2.5), (-3.25, 2.5)], -0.4, 0.12, "soil", 0.58)
    if kind == 0:
        for sx in (-2.8, 2.8):
            for sy in (-2.0, 2.0):
                p.tube((sx, sy, 0.1), (sx, sy, 2.4), 0.14, 0.12, 4, "bark", 0.7)
        p.gable_roof(0, 0, 6.0, 4.6, 2.3, 3.7, "thatch", over=0.4, shade=0.9)
        p.box((-1.0, 0.5, 0.5), (1.4, 1.2, 0.8), "stone", 0.75)       # the hearth
        p.box((-1.0, 0.5, 0.92), (0.8, 0.6, 0.06), "char", 0.6)        # its coals
        p.tube((-1.0, 1.0, 0.9), (-1.0, 1.1, 3.9), 0.32, 0.24, 4, "daub", 0.8)  # flue through the roof
        p.blob((0.4, 1.2, 0.55), 0.45, 1, "rope", squash=0.6, rough=0.1)  # skin bellows
        p.box((1.2, -0.7, 0.35), (0.6, 0.45, 0.6), "rock", 0.7)      # anvil stone
        if lod == 0:
            p.box((1.2, -0.7, 0.7), (0.5, 0.2, 0.1), "paint", 0.9)    # a bar of copper on it
    else:
        for x in (-1.3, 1.1):
            p.tube((x, 0.4, 0.0), (x, 0.4, 2.6), 0.75, 0.45, 6 if lod == 0 else 4, "daub", 0.78)
            p.tube((x, 0.4, 2.55), (x, 0.4, 2.65), 0.4, 0.4, 6 if lod == 0 else 4, "char", 0.5)
            p.box((x, -0.36, 0.35), (0.45, 0.2, 0.45), "char", 0.6)   # tap-hole
        p.blob((2.3, -1.4, 0.0), 0.9, 1, "char", squash=0.45, rough=0.25, smooth=False)    # charcoal
        p.blob((-2.4, -1.5, 0.0), 0.8, 1, "rock", squash=0.4, rough=0.35, smooth=False)    # slag
        if lod == 0:
            p.blob((-0.1, 1.5, 0.45), 0.4, 1, "rope", squash=0.6, rough=0.1)    # bellows between the shafts


def warp_loom(p, lod):
    # Capabilities You Can See: weaving. A warp-weighted loom leaning on a post frame under
    # a lean-to (5 x 3.5 m), cloth half-woven on it, a dyed hank drying on a pole.
    p.prism([(-2.5, -1.75), (2.5, -1.75), (2.5, 1.75), (-2.5, 1.75)], -0.4, 0.08, "soil", 0.6)
    for sx in (-2.2, 2.2):
        p.tube((sx, 1.4, 0.0), (sx, 1.4, 2.6), 0.12, 0.11, 4, "bark", 0.7)
        p.tube((sx, -1.2, 0.0), (sx, -1.2, 1.8), 0.12, 0.11, 4, "bark", 0.7)
    p.quad((-2.5, -1.5, 1.75), (2.5, -1.5, 1.75), (2.5, 1.6, 2.6), (-2.5, 1.6, 2.6), "thatch", 0.85, both=True)
    # The loom: two uprights leaning back, a beam across, the cloth and its weights.
    for x in (-1.1, 1.1):
        p.tube((x, 0.1, 0.0), (x, 0.7, 2.2), 0.07, 0.07, 4, "timber", 0.8)
    p.tube((-1.25, 0.66, 2.1), (1.25, 0.66, 2.1), 0.08, 0.08, 4, "timber", 0.8)
    p.quad((-0.95, 0.3, 0.75), (0.95, 0.3, 0.75), (0.95, 0.64, 2.05), (-0.95, 0.64, 2.05), "cloth", 0.95, sway=0.2, both=True)
    if lod == 0:
        p.quad((-0.95, 0.3, 0.75), (0.95, 0.3, 0.75), (0.95, 0.38, 1.05), (-0.95, 0.38, 1.05), "paint", 0.9, both=True)
        for k in range(6):
            p.blob((-0.85 + k * 0.34, 0.24, 0.45), 0.09, 0, "stone", squash=1.0, rough=0.1, smooth=False)
        p.tube((-2.2, -0.6, 1.5), (-0.6, -1.2, 1.5), 0.04, 0.04, 3, "timber", 0.8)
        p.quad((-1.8, -0.75, 1.5), (-1.2, -0.97, 1.5), (-1.2, -0.97, 0.9), (-1.8, -0.75, 0.9), "paint", 0.85, sway=0.5, both=True)


def town_house(p, lod, kind):
    if kind == 0:
        # Half-timbered town house (6.6 x 5.2 m), slate gable, chimney, stone plinth.
        w, d, h = 6.6, 5.2, 3.2
        p.prism([(-w * 0.5 - 0.25, -d * 0.5 - 0.25), (w * 0.5 + 0.25, -d * 0.5 - 0.25),
                 (w * 0.5 + 0.25, d * 0.5 + 0.25), (-w * 0.5 - 0.25, d * 0.5 + 0.25)], -0.6, 0.5, "stone", 0.74)
        walls_box(p, 0, 0, w, d, h + 0.5, "daub")
        for sx in (-1, 1):
            x = sx * w * 0.5
            p.tri((x, -d * 0.5, h + 0.5), (x, d * 0.5, h + 0.5), (x, 0, h + 3.2), "daub", 0.82, both=True)
        hw, hd = w * 0.5 + 0.55, d * 0.5 + 0.55
        z0, z1 = h + 0.25, h + 3.3
        e0, e1, e2, e3 = (-hw, -hd, z0), (hw, -hd, z0), (hw, hd, z0), (-hw, hd, z0)
        r0, r1 = (-hw, 0, z1), (hw, 0, z1)
        p.quad(e0, e1, r1, r0, "rock", 0.96)
        p.quad(e2, e3, r0, r1, "rock", 0.9)
        p.quad(r1, r0, e0, e1, "rock", 0.35)
        p.quad(r0, r1, e2, e3, "rock", 0.35)
        door(p, -1.0, -d * 0.5 - 0.03, 0.0, 1.15, 2.35, 0.0, "char")
        # Upper warm window + side hearth chimney.
        p.box((1.3, -d * 0.5 - 0.04, 2.55), (0.9, 0.06, 0.9), "char", 0.8)
        p.box((w * 0.5 - 0.7, 0.8, 4.4), (1.05, 1.05, 2.7), "stone", 0.8)
        if lod == 0:
            for sx in (-w * 0.5, 0.0, w * 0.5):
                for sy in (-d * 0.5, d * 0.5):
                    p.box((sx, sy, h * 0.5 + 0.3), (0.28, 0.28, h + 0.4), "bark", 0.65)
            for sy in (-d * 0.5 - 0.04, d * 0.5 + 0.04):
                p.box((0, sy, 1.95), (w + 0.1, 0.1, 0.22), "bark", 0.68)
                p.box((0, sy, h + 0.45), (w + 0.1, 0.1, 0.24), "bark", 0.68)
    elif kind == 1:
        # Timber & thatch town cottage (5.8 x 4.6 m) with porch hood.
        w, d, h = 5.8, 4.6, 2.5
        p.prism([(-w * 0.5 - 0.2, -d * 0.5 - 0.2), (w * 0.5 + 0.2, -d * 0.5 - 0.2),
                 (w * 0.5 + 0.2, d * 0.5 + 0.2), (-w * 0.5 - 0.2, d * 0.5 + 0.2)], -0.5, 0.35, "stone", 0.74)
        walls_box(p, 0, 0, w, d, h + 0.35, "timber")
        for sx in (-1, 1):
            x = sx * w * 0.5
            p.tri((x, -d * 0.5, h + 0.35), (x, d * 0.5, h + 0.35), (x, 0, h + 2.75), "daub", 0.82, both=True)
        p.gable_roof(0, 0, w, d, h + 0.1, h + 2.85, "thatch", over=0.5, shade=0.96)
        door(p, 0.0, -d * 0.5 - 0.03, 0.0, 1.05, 2.0, 0.0, "char")
        p.box((1.5, -d * 0.5 - 0.03, 1.6), (0.7, 0.05, 0.7), "char", 0.75)
        if lod == 0:
            p.box((0, -d * 0.5 - 0.85, 2.15), (2.2, 1.4, 0.14), "thatch", 0.82, tilt=(-0.22, 'X'))
            p.box((-w * 0.5 - 0.45, 0.5, 0.55), (0.65, 1.6, 0.85), "timber", 0.75)
    else:
        # Central town storehouse (11.5 x 6.8 m): half-timbered upper, stone plinth, double wide doors.
        w, d, h = 11.5, 6.8, 3.6
        p.prism([(-w * 0.5 - 0.35, -d * 0.5 - 0.35), (w * 0.5 + 0.35, -d * 0.5 - 0.35),
                 (w * 0.5 + 0.35, d * 0.5 + 0.35), (-w * 0.5 - 0.35, d * 0.5 + 0.35)], -0.7, 0.65, "stone", 0.72)
        walls_box(p, 0, 0, w, d, h + 0.65, "daub")
        for sx in (-1, 1):
            x = sx * w * 0.5
            p.tri((x, -d * 0.5, h + 0.65), (x, d * 0.5, h + 0.65), (x, 0, h + 3.9), "daub", 0.82, both=True)
        p.gable_roof(0, 0, w, d, h + 0.4, h + 4.0, "thatch", over=0.65, shade=0.95)
        door(p, 0.0, -d * 0.5 - 0.03, 0.0, 3.1, 2.8, 0.0, "char")
        if lod == 0:
            for k in range(5):
                x = -w * 0.5 + k * w / 4
                for sy in (-d * 0.5, d * 0.5):
                    p.box((x, sy, h * 0.5 + 0.6), (0.34, 0.34, h + 0.4), "bark", 0.68)
            p.box((0, -d * 0.5 - 1.1, 2.85), (4.4, 2.0, 0.18), "thatch", 0.85, tilt=(-0.2, 'X'))
            for sx in (-1.9, 1.9):
                p.tube((sx, -d * 0.5 - 1.9, 0.0), (sx, -d * 0.5 - 1.9, 2.7), 0.15, 0.13, 4, "timber", 0.72)


def vehicle(p, lod, kind):
    # Oriented facing +Y in Blender (-Z in Godot).
    if kind == 0:
        # handcart: empty two-wheel cart (2.4 m).
        p.box((0, -0.1, 0.68), (1.2, 1.5, 0.38), "timber", 0.8)
        p.box((0, -0.1, 0.76), (1.02, 1.32, 0.25), "bark", 0.5)
        for sx in (-0.7, 0.7):
            _wheel(p, sx, -0.1, 0.55, 0.55, 0.14, 8 if lod == 0 else 5)
            p.tube((sx * 0.55, 0.6, 0.65), (sx * 0.65, 1.5, 0.5), 0.05, 0.04, 4, "timber", 0.75)
    elif kind in (1, 2):
        # Loaded carts (3.2 m): 1 = cart_import (bold paint + cloth crates), 2 = cart_local (golden grain + logs).
        p.box((0, -0.15, 0.78), (1.45, 2.0, 0.42), "timber", 0.82)
        for sx in (-0.84, 0.84):
            _wheel(p, sx, -0.15, 0.65, 0.65, 0.16, 8 if lod == 0 else 5)
            p.tube((sx * 0.55, 0.8, 0.75), (sx * 0.62, 1.85, 0.55), 0.06, 0.05, 4, "timber", 0.76)
        if kind == 1:
            p.box((0.0, -0.15, 1.38), (1.28, 1.65, 0.85), "cloth", 0.94)
            p.box((0.0, -0.15, 1.42), (1.34, 0.42, 0.92), "paint", 0.96)
            if lod == 0:
                p.box((-0.25, -0.55, 2.05), (0.7, 0.75, 0.55), "paint", 0.92)
        else:
            p.blob((-0.2, -0.3, 1.25), 0.58, 1, "grain", squash=0.72, rough=0.14, smooth=False)
            p.blob((0.25, 0.25, 1.2), 0.52, 1, "grain", squash=0.7, rough=0.16, smooth=False)
            p.tube((0.0, -0.8, 1.62), (0.0, 0.65, 1.62), 0.24, 0.22, 5, "bark", 0.78)
    else:
        # Four-wheel covered trade wagon (4.8 m) for open land routes.
        p.box((0, 0.0, 0.92), (1.75, 3.6, 0.48), "timber", 0.82)
        for sx in (-0.98, 0.98):
            _wheel(p, sx, 1.2, 0.68, 0.68, 0.18, 8 if lod == 0 else 5)
            _wheel(p, sx, -1.2, 0.82, 0.82, 0.18, 8 if lod == 0 else 5)
            p.tube((sx * 0.45, 1.75, 0.82), (sx * 0.55, 2.8, 0.55), 0.06, 0.05, 4, "timber", 0.75)
        # Faceted covered tilt roof.
        for s_y in range(3 if lod == 0 else 2):
            y0, y1 = -1.6 + s_y * (3.2 / (3 if lod == 0 else 2)), -1.6 + (s_y + 1) * (3.2 / (3 if lod == 0 else 2))
            pts = [(-0.88, 1.15), (-0.7, 2.15), (0.0, 2.48), (0.7, 2.15), (0.88, 1.15)]
            for k in range(len(pts) - 1):
                a, b = pts[k], pts[k + 1]
                p.quad((a[0], y0, a[1]), (b[0], y0, b[1]), (b[0], y1, b[1]), (a[0], y1, a[1]), "cloth", 0.95, both=True)
        p.quad((-0.7, 1.62, 1.25), (0.7, 1.62, 1.25), (0.55, 1.62, 2.25), (-0.55, 1.62, 2.25), "paint", 0.95, both=True)


def person(p, lod, kind):
    # Faceted low-poly human figure (~2.4 m diorama scale), facing +Y.
    leg_col = "bark"
    tunic = ["timber", "timber", "cloth", "daub"][kind]
    head_col = "daub"
    stride = 0.25 if kind in (0, 1, 3) else 0.05
    p.box((-0.18, -stride, 0.48), (0.24, 0.28, 0.96), leg_col, 0.68)
    p.box((0.18, stride, 0.48), (0.24, 0.28, 0.96), leg_col, 0.72)
    p.box((0, 0, 1.34), (0.64, 0.42, 0.88), tunic, 0.86)
    p.box((0, 0.04, 2.04), (0.42, 0.42, 0.46), head_col, 0.95)
    if kind == 0:
        # porter_import: bright paint-banded trade crate carried in front + merchant cap.
        p.box((0, 0.48, 1.38), (0.78, 0.65, 0.68), "cloth", 0.95)
        p.box((0, 0.48, 1.38), (0.84, 0.26, 0.74), "paint", 0.98)
        p.box((0, 0.04, 2.34), (0.52, 0.52, 0.16), "paint", 0.92)
    elif kind == 1:
        # porter_local: overflowing golden grain basket / sack over shoulder.
        p.box((0.28, -0.1, 1.85), (0.58, 0.68, 0.72), "rope", 0.88)
        p.blob((0.28, -0.1, 2.24), 0.34, 1, "grain", squash=0.65, rough=0.15, smooth=False)
    elif kind == 2:
        # worker: dock / workshop craftsperson holding timber tool/beam.
        p.box((-0.42, 0.16, 1.35), (0.2, 0.5, 0.22), head_col, 0.85)
        p.box((0.42, 0.16, 1.35), (0.2, 0.5, 0.22), head_col, 0.85)
        p.tube((0.46, -0.25, 0.75), (0.46, 0.75, 1.95), 0.07, 0.06, 4, "timber", 0.9)
    else:
        # villager: cloak accent + small woven hip basket.
        p.box((0, -0.05, 1.48), (0.68, 0.44, 0.45), "paint" if lod == 0 else "cloth", 0.82)
        p.box((-0.42, 0.08, 1.05), (0.28, 0.36, 0.36), "rope", 0.85)


def town_prop(p, lod, kind):
    if kind == 0:
        # well: circular stone well curb with dark water shaft, A-frame thatch roof & bucket.
        p.tube((0, 0, -0.35), (0, 0, 0.88), 1.05, 0.98, 8 if lod == 0 else 6, "stone", 0.82, cap=False)
        p.tube((0, 0, 0.84), (0, 0, 0.92), 1.06, 1.06, 8 if lod == 0 else 6, "stone", 0.92)
        p.tube((0, 0, 0.78), (0, 0, 0.86), 0.65, 0.65, 6, "char", 0.4)
        for sx in (-0.9, 0.9):
            p.tube((sx, 0, 0.8), (sx, 0, 2.2), 0.11, 0.1, 4, "timber", 0.75)
        p.gable_roof(0, 0, 2.2, 1.8, 2.0, 3.15, "thatch", over=0.25, shade=0.95)
        if lod == 0:
            p.tube((-0.9, 0, 1.75), (0.9, 0, 1.75), 0.08, 0.08, 4, "bark", 0.7)
            p.tube((0.0, 0, 1.75), (0.0, 0, 1.15), 0.03, 0.03, 3, "rope", 0.85)
    elif kind == 1:
        # lantern post: stone foot, timber post & bracket, warm glowing hanging lantern (slot 13 char, LANTERN flag).
        p.tube((0, 0, -0.4), (0, 0, 0.4), 0.28, 0.22, 6 if lod == 0 else 4, "stone", 0.78)
        p.tube((0, 0, 0.35), (0, 0, 3.65), 0.12, 0.09, 5 if lod == 0 else 4, "bark", 0.72)
        p.tube((0, 0, 3.35), (0, 0.72, 3.55), 0.08, 0.07, 4, "bark", 0.75)
        p.box((0, 0.72, 2.95), (0.42, 0.42, 0.56), "char", 0.98, sway=0.25)
        p.tube((0, 0.72, 3.22), (0, 0.72, 3.48), 0.34, 0.06, 4, "rock", 0.82, sway=0.25)
    elif kind == 2:
        # drying_net: coastal net drying frame (4.6 m), ambient gently swaying rope mesh + floats.
        for sx in (-2.0, 2.0):
            p.tube((sx, -0.45, -0.35), (sx, 0, 2.35), 0.11, 0.08, 4, "bark", 0.7)
            p.tube((sx, 0.45, -0.35), (sx, 0, 2.35), 0.11, 0.08, 4, "bark", 0.7)
        p.tube((-2.3, 0, 2.3), (2.3, 0, 2.3), 0.09, 0.09, 4, "timber", 0.8)
        p.quad((-1.9, 0.0, 0.45), (1.9, 0.0, 0.45), (1.9, 0.0, 2.28), (-1.9, 0.0, 2.28),
               "rope", 0.85, sway=lambda co: max(0.0, 1.0 - co.z / 2.3) * 0.9, both=True)
        if lod == 0:
            for sx in (-1.1, 0.0, 1.1):
                p.blob((sx, 0.0, 2.28), 0.16, 1, "paint", squash=0.7, rough=0.1, smooth=False)
    elif kind == 3:
        # boardwalk / cobbled town street (8.0 x 3.2 m), thick skirt z=-0.25..0.14 so edges hug uneven ground.
        L, W = 8.0, 3.2
        p.prism([(-W * 0.5, -L * 0.5), (W * 0.5, -L * 0.5), (W * 0.5, L * 0.5), (-W * 0.5, L * 0.5)],
                -0.25, 0.12, "stone", 0.84)
        for sx in (-1, 1):
            p.box((sx * (W * 0.5 - 0.16), 0, 0.11), (0.32, L, 0.2), "timber", 0.74)
        if lod == 0:
            for k in range(8):
                y = -L * 0.5 + (k + 0.5) * (L / 8.0)
                p.box((0, y, 0.14), (W - 0.7, L / 8.0 * 0.82, 0.06), "rock" if k % 2 else "stone", 0.88)
    elif kind == 4:
        # compound wooden fence (6.0 m along Y), deep posts.
        L = 6.0
        for y in (-2.8, -0.95, 0.95, 2.8) if lod == 0 else (-2.6, 2.6):
            p.tube((0, y, -0.4), (0, y, 1.15), 0.1, 0.08, 4, "bark", 0.7)
        for z in (0.45, 0.95):
            p.box((0, 0, z), (0.09, L, 0.12), "timber", 0.82)
    else:
        banner(p, lod)


# --- Peoples You Can Tell Apart: roof forms, plough strips, earth walls, banners ------------------------
#
# The gable buildings above are the look's `kGable` form. These variants keep
# each base model's footprint, door side (-Y), origin and slot use (walls on
# the wall slot, roofs on `thatch`, trim and finials on `paint`) and change the
# silhouette, which has to read at the middle zoom (a building is 20-40 px):
#   steep: a much higher gable (snow country), a ridge board, shingle courses;
#   flat:  a flat earth roof with a low parapet, a roof ladder, a water spout;
#   round: round walls under a cone (the round-house).

def _rect(w, d, e=0.0):
    return [(-w / 2 - e, -d / 2 - e), (w / 2 + e, -d / 2 - e), (w / 2 + e, d / 2 + e), (-w / 2 - e, d / 2 + e)]


def _ring(r, n):
    # n points round a circle, wound counter-clockwise, with a flat face centred on -Y (the door side).
    return [(math.cos(-math.pi / 2 + (k - 0.5) * math.tau / n) * r, math.sin(-math.pi / 2 + (k - 0.5) * math.tau / n) * r) for k in range(n)]


def _wall_shade(h):
    return lambda co: 0.55 + 0.45 * max(0.0, min(1.0, co.z / h))


def _walls(p, lod, w, d, h, slot):
    if lod == 0:
        walls_box(p, 0, 0, w, d, h, slot)
    else:
        p.prism(_rect(w, d), -0.3, h, slot, _wall_shade(h), top=False)


def _stack(p, x, y, z0, z1, lod, slot="stone"):
    p.box((x, y, (z0 + z1) / 2), (1.0, 1.0, z1 - z0), slot, 0.8)


def _pitched(p, lod, w, d, h, rise, over, wall, inset=0.0):
    # A steep roof: a gable (ridge the whole length; the ends filled with wall) or, with `inset`, a hip.
    hw, hd = w / 2 + over, d / 2 + over
    z0, z1 = h - 0.3, h + rise
    e0, e1, e2, e3 = (-hw, -hd, z0), (hw, -hd, z0), (hw, hd, z0), (-hw, hd, z0)
    r0, r1 = (-hw + inset, 0, z1), (hw - inset, 0, z1)
    p.quad(e0, e1, r1, r0, "thatch", 1.0)
    p.quad(e2, e3, r0, r1, "thatch", 0.92)
    if inset:
        p.tri(e1, e2, r1, "thatch", 0.96)
        p.tri(e3, e0, r0, "thatch", 0.88)
    else:
        for sgn in (-1, 1):
            x = sgn * w / 2
            p.tri((x, -d / 2, h), (x, d / 2, h), (x, 0, z1 - 0.1), wall, 0.8, both=True)
    p.quad(r1, r0, e0, e1, "thatch", 0.35)
    p.quad(r0, r1, e2, e3, "thatch", 0.35)
    # Finials: crossed, carved and painted, at each end of the ridge.
    for sgn in (-1, 1):
        x = sgn * (hw - inset - 0.1)
        for sy in ((-1, 1) if lod == 0 else (1,)):
            p.tube((x, 0, z1 - 0.2), (x + sgn * 0.5, sy * 0.45, z1 + 1.0), 0.09, 0.04, 4 if lod == 0 else 3, "paint", 0.9, cap=lod == 0)
    if lod == 0:
        p.tube((-hw + inset + 0.2, 0, z1 + 0.04), (hw - inset - 0.2, 0, z1 + 0.04), 0.1, 0.1, 4, "paint", 0.85, cap=False)
        ang = math.atan2(z1 - z0, hd)
        for f in (0.28, 0.55, 0.8):  # shingle courses: ledges across the slope
            y, z = hd * (f - 1.0), z0 + (z1 - z0) * f
            n = (math.sin(ang), math.cos(ang))
            length = 2 * (hw - inset) * (0.98 if inset == 0 else 0.7)
            p.box((0, y - 0.07 * n[0], z + 0.07 * n[1]), (length, 0.2, 0.09), "thatch", 0.72, tilt=(ang, 'X'))
            p.box((0, -y + 0.07 * n[0], z + 0.07 * n[1]), (length, 0.2, 0.09), "thatch", 0.66, tilt=(-ang, 'X'))
    return z1


def _flat(p, lod, w, d, h, over, wall, ladder_x=None):
    # A flat earth roof on a slab with a low parapet, a roof ladder up one end and a water spout.
    top = h + 0.25
    p.box((0, 0, h + 0.1), (w + 2 * over, d + 2 * over, 0.3), "thatch", 0.95)
    ox, oy = w / 2 + over - 0.12, d / 2 + over - 0.12
    if lod == 0:
        for sy in (-1, 1):
            p.box((0, sy * oy, top + 0.22), (2 * ox + 0.25, 0.25, 0.45), wall, 0.85)
        for sx in (-1, 1):
            p.box((sx * ox, 0, top + 0.22), (0.25, 2 * oy - 0.25, 0.45), wall, 0.8)
        for sx in (-1, 1):
            for sy in (-1, 1):
                p.box((sx * ox, sy * oy, top + 0.55), (0.34, 0.34, 0.32), "paint", 0.92)
    else:
        pts = [(-ox, -oy), (ox, -oy), (ox, oy), (-ox, oy)]
        p.prism(pts, top, top + 0.45, wall, 0.85, top=False)
        p.prism(pts[::-1], top, top + 0.45, wall, 0.5, top=False)
    lx = ladder_x if ladder_x is not None else w / 2 + over + 0.15
    for sy in (-0.4, 0.4):
        p.tube((lx, sy, -0.1), (lx - 0.2, sy, top + 0.7), 0.06, 0.06, 4 if lod == 0 else 3, "timber", 0.72, cap=False)
    if lod == 0:
        for k in range(1, 7):
            z = k * (top + 0.5) / 7
            p.box((lx - 0.2 * z / (top + 0.7), 0, z), (0.07, 0.8, 0.07), "timber", 0.8)
    p.tube((-w * 0.25, -d / 2 - over + 0.1, top + 0.05), (-w * 0.25, -d / 2 - over - 0.85, top - 0.45), 0.1, 0.1, 4 if lod == 0 else 3, "timber", 0.7, cap=False)
    return top


def _round(p, lod, w, d, h, rise, over, wall):
    # Round walls under a cone; returns the radius and the door's offset from the origin.
    r = min(math.sqrt(w * d / math.pi), d * 0.5 + 0.8)
    n = 14 if lod == 0 else 10
    pts = _ring(r, n)
    p.prism(pts, -0.3, h, wall, _wall_shade(h), top=False)
    if lod == 0:
        p.prism(pts[::-1], -0.3, h, wall, 0.4, top=False)
    R, z0, z1 = r + over, h - 0.25, h + rise
    eave = _ring(R, n)
    for k in range(n):
        a, b = eave[k], eave[(k + 1) % n]
        p.tri((0, 0, z1), (a[0], a[1], z0), (b[0], b[1], z0), "thatch", 1.0 if k % 2 == 0 else 0.93)
        p.tri((b[0], b[1], z0), (a[0], a[1], z0), (0, 0, z1), "thatch", 0.35)
    p.tube((0, 0, z1 - 0.15), (0, 0, z1 + 1.0), 0.15, 0.03, 4 if lod == 0 else 3, "paint", 0.92, cap=lod == 0)
    if lod == 0:
        p.prism(_ring(r + 0.05, n), h - 0.55, h - 0.3, "paint", 0.85, top=False)  # a painted band under the eave
    return r, r * math.cos(math.pi / n) + 0.03


def _door_facet(p, lod, r, door_y, wd, hd):
    facet = 2 * r * math.sin(math.pi / (14 if lod == 0 else 10))
    door(p, 0.0, -door_y, 0.0, min(wd, facet * 0.8), hd, 0.0)


def hut_styled(p, lod, form):
    # The farmstead hut's footprint (5 x 4 m) under a steep, flat or round roof.
    w, d, h = 5.0, 4.0, 2.0
    if form == "steep":
        _walls(p, lod, w, d, h, "daub")
        _pitched(p, lod, w, d, h, 5.2, 0.5, "daub")
        door(p, 0.0, -d / 2 - 0.02, 0.0, 1.0, 1.7, 0.0)
    elif form == "flat":
        _walls(p, lod, w, d, h + 0.4, "daub")
        _flat(p, lod, w, d, h + 0.4, 0.3, "daub")
        door(p, 0.0, -d / 2 - 0.02, 0.0, 1.0, 1.7, 0.0)
    else:
        r, dy = _round(p, lod, w, d, h, 3.4, 0.55, "daub")
        _door_facet(p, lod, r, dy, 1.0, 1.7)
    if lod == 0:
        for k in range(4):  # the woodpile by the door, as the gable hut has
            p.box((w / 2 + 0.6, -1.0 + k * 0.38, 0.25 + (k % 2) * 0.3), (0.9, 0.34, 0.3), "timber", 0.75)


def hall_styled(p, lod, form):
    # The long hall's footprint (14 x 7 m): a hipped steep roof, a flat roof with a raised lantern block, or a great round-house.
    w, d, h = 14.0, 7.0, 3.0
    if form == "steep":
        walls_box(p, 0, 0, w, d, h, "timber") if lod == 0 else p.prism(_rect(w, d), -0.3, h, "timber", _wall_shade(h), top=False)
        _pitched(p, lod, w, d, h, 7.0, 0.8, "timber", inset=2.6)
        door(p, 0.0, -d / 2 - 0.03, 0.0, 2.0, 2.4, 0.0, "char")
    elif form == "flat":
        _walls(p, lod, w, d, h, "timber")
        top = _flat(p, lod, w, d, h, 0.5, "timber")
        p.box((0, 0, top + 0.6), (4.6, 2.6, 1.2), "timber", 0.8)  # the raised lantern block that lights the hall
        p.box((0, 0, top + 1.3), (5.0, 3.0, 0.22), "thatch", 0.95)
        door(p, 0.0, -d / 2 - 0.03, 0.0, 2.0, 2.4, 0.0, "char")
    else:
        r, dy = _round(p, lod, w, d, h, 6.2, 0.9, "timber")
        _door_facet(p, lod, r, dy, 2.0, 2.4)
    if lod == 0:
        for k in range(7):
            x = -w / 2 + k * w / 6
            if form != "round":
                for y in (-d / 2 - 0.15, d / 2 + 0.15):
                    p.box((x, y, h / 2 - 0.15), (0.35, 0.3, h + 0.3), "bark", ground_ao(h, 0.5))
        if form == "round":
            for k in range(12):
                a = k / 12 * math.tau
                p.box((math.cos(a) * 4.3, math.sin(a) * 4.3, h / 2 - 0.15), (0.3, 0.3, h + 0.3), "bark", ground_ao(h, 0.5))


def house_styled(p, lod, kind, form):
    # The town houses' footprints: kind 0 timber (6.6 x 5.2), 1 cottage (5.8 x 4.6), 2 storehouse (11.5 x 6.8).
    w, d, h, plinth, wall, rise, dw, dh = ((6.6, 5.2, 3.2 + 0.5, 0.25, "daub", 6.0, 1.15, 2.35) if kind == 0 else
                                           (5.8, 4.6, 2.5 + 0.35, 0.2, "timber", 5.4, 1.05, 2.0) if kind == 1 else
                                           (11.5, 6.8, 3.6 + 0.65, 0.35, "daub", 7.2, 3.1, 2.8))
    z_top = {0: 0.5, 1: 0.35, 2: 0.65}[kind]
    p.prism(_rect(w, d, plinth) if form != "round" else _ring(min(math.sqrt(w * d / math.pi), d * 0.5 + 0.8) + plinth, 14 if lod == 0 else 10),
            -0.6, z_top, "stone", 0.74)
    dx = -1.0 if kind == 0 else 0.0
    if form == "steep":
        _walls(p, lod, w, d, h, wall)
        z1 = _pitched(p, lod, w, d, h, rise, 0.55, "daub")
        if kind == 0:
            _stack(p, w / 2 - 0.9, 0.0, h, z1 + 0.6, lod)
        door(p, dx, -d * 0.5 - 0.03, 0.0, dw, dh, 0.0, "char")
    elif form == "flat":
        _walls(p, lod, w, d, h, wall)
        top = _flat(p, lod, w, d, h, 0.3, "daub" if kind != 1 else "timber")
        if kind == 0:
            _stack(p, w / 2 - 0.9, 0.8, top, top + 1.8, lod)
        door(p, dx, -d * 0.5 - 0.03, 0.0, dw, dh, 0.0, "char")
    else:
        r, dy = _round(p, lod, w, d, h, rise * 0.62, 0.6, wall)
        _door_facet(p, lod, r, dy, dw, dh)
    if lod == 0 and form != "round":
        if kind == 1:
            p.box((0, -d * 0.5 - 0.85, 2.15), (2.2, 1.4, 0.14), "thatch", 0.82, tilt=(-0.22, 'X'))
            p.box((-w * 0.5 - 0.45, 0.5, 0.55), (0.65, 1.6, 0.85), "timber", 0.75)
        elif kind == 2:
            for k in range(5):
                x = -w * 0.5 + k * w / 4
                for sy in (-d * 0.5, d * 0.5):
                    p.box((x, sy, h * 0.5 + 0.6 - 0.4), (0.34, 0.34, h - 0.2), "bark", 0.68)
        else:
            for sx in (-w * 0.5, 0.0, w * 0.5):
                for sy in (-d * 0.5, d * 0.5):
                    p.box((sx, sy, h * 0.5 + 0.3), (0.28, 0.28, h + 0.4), "bark", 0.65)


def crop_strip(p, lod, state):
    # A plough strip, 32 x 7.5 m (the field's 240 m2, long and narrow): ripe, harvested, fallow. Same slots as
    # crop_field so the shader's crop logic reads it; a baulk of grass along each long edge and a headland at each end.
    W, D = 32.0, 7.5
    rows = 5 if lod == 0 else 3
    p.quad((-W / 2, -D / 2, 0.0), (W / 2, -D / 2, 0.0), (W / 2, D / 2, 0.0), (-W / 2, D / 2, 0.0), "soil", 0.8)
    rng = p.rng
    inner = D - 1.2
    for sy in (-1, 1):  # the baulks
        p.quad((-W / 2, sy * (D / 2 - 0.3), 0.04), (W / 2, sy * (D / 2 - 0.3), 0.04), (W / 2, sy * D / 2, 0.04), (-W / 2, sy * D / 2, 0.04), "leaf2", 0.85)
    x0 = W / 2 - 1.4
    for r in range(rows):
        y = -inner / 2 + (r + 0.5) * inner / rows
        w = inner / rows * 0.42
        if state == 0:
            h = 1.1
            p.quad((-x0, y - w, 0.0), (x0, y - w, 0.0), (x0, y, h), (-x0, y, h), "crop", lambda co: 0.6 + 0.4 * co.z / 1.1, sway=lambda co: co.z / 1.1)
            p.quad((x0, y + w, 0.0), (-x0, y + w, 0.0), (-x0, y, h), (x0, y, h), "crop", lambda co: 0.6 + 0.4 * co.z / 1.1, sway=lambda co: co.z / 1.1)
            p.quad((-x0, y - w * 0.3, h * 0.86), (x0, y - w * 0.3, h * 0.86), (x0, y, h + 0.12), (-x0, y, h + 0.12), "grain", 1.0, sway=1.0)
            p.quad((x0, y + w * 0.3, h * 0.86), (-x0, y + w * 0.3, h * 0.86), (-x0, y, h + 0.12), (x0, y, h + 0.12), "grain", 1.0, sway=1.0)
        elif state == 1:
            p.quad((-x0, y - w, 0.01), (x0, y - w, 0.01), (x0, y, 0.18), (-x0, y, 0.18), "grain", 0.75)
            p.quad((x0, y + w, 0.01), (-x0, y + w, 0.01), (-x0, y, 0.18), (x0, y, 0.18), "grain", 0.75)
        else:
            p.quad((-x0, y - w, 0.0), (x0, y - w, 0.0), (x0, y, 0.28), (-x0, y, 0.28), "soil", 0.62)
            p.quad((x0, y + w, 0.0), (-x0, y + w, 0.0), (-x0, y, 0.28), (x0, y, 0.28), "soil", 1.0)
    if state == 1:
        for k in range(14 if lod == 0 else 7):  # stooks stand in two lines down the strip
            x = -W / 2 + 2.0 + k * (W - 4.0) / (13 if lod == 0 else 6) + rng.uniform(-0.3, 0.3)
            y = (-1.3 if k % 2 else 1.3) + rng.uniform(-0.3, 0.3)
            p.tube((x, y, 0.0), (x, y, 1.5), 0.5, 0.08, 6 if lod == 0 else 4, "grain", ground_ao(1.5, 0.6))
    if state == 2 and lod == 0:
        for k in range(10):
            p.blob((rng.uniform(-W / 2 + 1, W / 2 - 1), rng.uniform(-D / 2 + 1, D / 2 - 1), 0.25), 0.4, 1, "leaf2", squash=0.6, rough=0.3, sway=0.6)


def earth_wall(p, lod):
    # A run of rammed-earth bank and ditch, 8 m along x (as the palisade): a ditch on the outside (-Y; drawn at ground
    # level so the terrain doesn't hide it), a tapered bank of earth lifts with a turf crest, a few stakes along the top.
    rng = p.rng
    prof = [(-3.2, 0.0, "soil", 0.85), (-2.8, 0.25, "soil", 0.8), (-2.3, 0.02, "soil", 0.5), (-1.4, 0.02, "soil", 0.45),
            (-1.15, 0.6, "daub", 0.7), (-0.85, 1.3, "daub", 0.82), (-0.55, 2.0, "daub", 0.95),
            (0.55, 2.0, "daub", 1.0), (0.85, 1.3, "daub", 0.88), (1.15, 0.6, "daub", 0.72), (1.5, 0.0, "soil", 0.8), (2.3, 0.0, "soil", 0.8)]
    if lod == 1:
        prof = [prof[i] for i in (0, 1, 3, 6, 7, 9, 11)]
    secs = 4 if lod == 0 else 2
    hs = [1.0 + (rng.uniform(-0.1, 0.1) if 0 < i < secs else 0.0) for i in range(secs + 1)]
    for s in range(secs):
        xa, xb = -4.0 + 8.0 * s / secs, -4.0 + 8.0 * (s + 1) / secs
        for i in range(len(prof) - 1):
            ya, za, slot, sh = prof[i]
            yb, zb, slot2, sh2 = prof[i + 1]
            if slot == "daub" and slot2 == "daub":
                s_ = "daub"
            else:
                s_ = "soil"
            ka, kb = (hs[s] if za > 0.1 else 1.0), (hs[s + 1] if zb > 0.1 else 1.0)
            p.quad((xa, ya, za * ka), (xb, ya, za * kb), (xb, yb, zb * kb), (xa, yb, zb * ka), s_, lambda co: 0.55 + 0.45 * max(0.0, min(1.0, co.z / 2.0)) if co.z > 0.1 else (0.5 if -2.4 < co.y < -1.3 else 0.8))
    for xe, sg in ((-4.0, -1), (4.0, 1)):  # end caps, so a run never shows its hollow
        cap = [p.bm.verts.new((xe, y, z)) for (y, z, _, _) in (prof if sg > 0 else prof[::-1])]
        p.paint([p.bm.faces.new(cap)], "daub", 0.6)
    if lod == 0:
        for k in range(5):  # a thorn hedge of stakes along the crest
            p.tube((-3.2 + k * 1.6, 0.0, 1.9), (-3.2 + k * 1.6 + rng.uniform(-0.1, 0.1), 0.0, 2.9 + rng.uniform(-0.2, 0.2)), 0.09, 0.05, 4, "timber", 0.7, cap=False)
        for k in range(4):
            p.blob((-3.0 + k * 2.0 + rng.uniform(-0.3, 0.3), 0.0, 2.1), 0.45, 1, "moss", squash=0.45, rough=0.3, sway=0.3)


def banner(p, lod):
    # A banner on a pole (a little over the lantern post's height): the pole on timber, the cloth hanging from a crossbar
    # on paint with a border of cloth, a swallow-tail foot and a streamer at the top.
    p.tube((0, 0, -0.4), (0, 0, 0.35), 0.3, 0.22, 6 if lod == 0 else 4, "stone", 0.78)
    p.tube((0, 0, 0.3), (0, 0, 4.7), 0.12, 0.08, 5 if lod == 0 else 4, "timber", 0.72)
    p.tube((-0.05, 0, 4.15), (1.55, 0, 4.15), 0.07, 0.07, 4 if lod == 0 else 3, "timber", 0.8, cap=False)
    zt, zb, x0, x1 = 4.1, 2.0, 0.12, 1.45
    sw = lambda co: max(0.0, min(1.0, (zt - co.z) / (zt - zb))) * 0.8
    xm, zn = (x0 + x1) / 2, zb + 0.5
    p.quad((x0, 0, zn), (x1, 0, zn), (x1, 0, zt), (x0, 0, zt), "paint", 0.95, sway=sw, both=True)
    p.tri((x0, 0, zn), (x0, 0, zb), (xm, 0, zn), "paint", 0.95, sway=sw, both=True)
    p.tri((xm, 0, zn), (x1, 0, zb), (x1, 0, zn), "paint", 0.95, sway=sw, both=True)
    y = -0.01
    p.quad((x0, y, zn), (x0 + 0.16, y, zn), (x0 + 0.16, y, zt), (x0, y, zt), "cloth", 0.95, sway=sw, both=True)
    p.quad((x1 - 0.16, y, zn), (x1, y, zn), (x1, y, zt), (x1 - 0.16, y, zt), "cloth", 0.95, sway=sw, both=True)
    p.quad((x0, y, zt - 0.16), (x1, y, zt - 0.16), (x1, y, zt), (x0, y, zt), "cloth", 0.95, sway=sw, both=True)
    if lod == 0:
        zc = (zt + zn) / 2
        p.quad((xm, y, zc - 0.4), (xm + 0.3, y, zc), (xm, y, zc + 0.4), (xm - 0.3, y, zc), "cloth", 0.95, sway=sw, both=True)
        p.tri((0, 0, 4.7), (0.9, 0, 4.55), (0, 0, 4.35), "paint", 0.95, sway=lambda co: co.x, both=True)
        p.blob((0, 0, 4.78), 0.14, 1, "paint", squash=1.0, rough=0.05, smooth=False)


# --- Families -------------------------------------------------------------------------------------

# name: (folder, [(variant, builder(p, lod)), ...], card builder or None)
def early_shelter(p, lod, banked):
    # Hide draped over poles, with a dark opening and an ochre seam.
    # The insulated form has an earth and stone skirt below a lower roof.
    width = 2.05 if banked else 1.75
    length = 1.55
    heights = [0.52, 2.0, 0.52] if banked else [0.08, 2.55, 0.08]
    front = [(-width, -length, heights[0]), (0.13, -length - 0.22, heights[1]), (width, -length, heights[2])]
    back = [(-width * 0.87, length, heights[0]), (-0.16, length, heights[1] * 0.88),
            (width * 0.88, length, heights[2])]
    for i, slot in enumerate(("daub", "rope")):
        p.quad(front[i], back[i], back[i + 1], front[i + 1], slot, 0.93 - i * 0.13, sway=0.45)
    p.tri(*back, "thatch", 0.79)
    peak = front[1]
    left_door = (-0.49, -length - 0.09, 0.02)
    right_door = (0.53, -length - 0.09, 0.02)
    p.tri(front[0], left_door, peak, "paint", 0.78)
    p.tri(right_door, front[2], peak, "thatch", 0.93)
    p.tri(left_door, right_door, (0.12, -length - 0.16, heights[1] * 0.79), "char")
    if banked:
        p.prism([(-2.35, -1.45), (-2.37, 1.24), (-1.62, 1.55), (-1.47, -1.28)], -0.12, 0.64, "soil")
        p.prism([(1.47, -1.28), (1.62, 1.55), (2.37, 1.24), (2.35, -1.45)], -0.12, 0.64, "soil")
    if lod == 0:
        for x in (-1.0, 1.0):
            p.tube((x * width, -length - 0.05, 0.0), (0.15 + x * -0.17, -length - 0.19, heights[1] + 0.4),
                   0.065, 0.043, 4, "timber", 0.75)
            p.tube((x * width, length * 0.8, heights[0] + 0.03), (x * (width + 0.43), length, 0.02),
                   0.028, 0.028, 3, "rope", cap=False)


def early_hearth(p, lod):
    # Fire colours and the moving tips use the scenery shader's hearth flag.
    for i in range(8 if lod == 0 else 5):
        a = i * math.tau / (8 if lod == 0 else 5)
        p.blob((math.cos(a) * 0.77, math.sin(a) * 0.69, 0.12), 0.29, 1, "rock",
               squash=0.57, smooth=False)
    p.tube((-0.5, 0.2, 0.10), (0.52, -0.18, 0.13), 0.11, 0.09, 4, "char")
    if lod == 0:
        p.tube((0.19, 0.50, 0.10), (-0.18, -0.51, 0.14), 0.12, 0.09, 4, "timber")
    p.tube((0, 0, 0.17), (0.12, 0.02, 1.31), 0.47, 0.006, 5, "paint", sway=tip_sway(0.36, 1.3))
    p.tube((-0.1, 0.06, 0.16), (-0.23, 0.09, 0.83), 0.27, 0.008, 4, "grain", sway=tip_sway(0.34, 0.85))
    if lod == 0:
        p.blob((0.16, 0.02, 1.63), 0.18, 1, "cloth", squash=0.7, smooth=False, sway=0.9)
        p.blob((0.28, 0.08, 2.01), 0.23, 1, "cloth", squash=0.67, shade=0.65, smooth=False, sway=1)


def early_cache(p, lod, stocked):
    for x in (-0.91, 0.91):
        for y in (-0.58, 0.58):
            p.tube((x, y, -0.10), (x * 0.94, y, 1.15), 0.12, 0.08, 4, "timber",
                   cap=lod == 0)
    p.box((0, 0, 0.58), (2.05, 1.39, 0.14), "bark")
    p.gable_roof(0, 0, 2.0, 1.36, 1.19, 1.73, "thatch", over=0.19)
    if stocked:
        for x in (-0.60, 0.10, 0.65) if lod == 0 else (-0.40, 0.46):
            p.tube((x, -0.16, 0.65), (x, -0.16, 1.05), 0.24, 0.29, 5, "rope")
            p.tube((x, -0.16, 1.04), (x, -0.16, 1.10), 0.27, 0.19, 5, "grain")


def early_worker(p, lod, load):
    # Small, broad shapes carry the pose at diorama scale. The thing they
    # carry distinguishes the shore's catch from wild food and dried supplies.
    if lod == 0:
        for x in (-0.15, 0.15):
            p.tube((x * 1.2, -x, 0.04), (x, 0, 0.79), 0.086, 0.128, 4, "bark")
    else:
        p.box((0, 0, 0.38), (0.38, 0.25, 0.76), "bark")
    p.tube((0, 0, 0.58), (0, 0, 1.31), 0.29, 0.22, 5, "cloth" if load == "fish" else "paint")
    if lod == 0:
        p.blob((0, -0.024, 1.54), 0.20, 1, "daub", squash=1.24, smooth=False)
        for x in (-0.24, 0.24):
            p.tube((x, 0, 1.16), (x * 0.82, -0.37, 0.92), 0.083, 0.055, 4, "daub")
    else:
        p.box((0, -0.024, 1.54), (0.34, 0.33, 0.38), "daub")
    if load == "fish":
        p.blob((0, -0.37, 0.89), 0.44, 1, "cloth", squash=0.33, stretch=(1.0, 0.42), smooth=False)
        p.tri((0.34, -0.38, 0.91), (0.61, -0.39, 1.09), (0.63, -0.39, 0.73), "rock")
    elif load == "herd":
        p.tube((0.35, -0.31, 0.0), (0.34, -0.42, 1.44), 0.052, 0.049, 4, "timber")
        p.blob((-0.82, 0.19, 0.54), 0.53, 1, "cloth", squash=0.68, stretch=(0.60, 1.1), smooth=False)
        p.blob((-0.82, -0.24, 0.69), 0.21, 1, "bark", squash=1.15, smooth=False)
        for sign in (-1, 1):
            p.tube((-0.82 + sign * 0.13, 0.02, 0), (-0.82 + sign * 0.13, 0.15, 0.45), 0.062, 0.071, 4, "bark")
    else:
        p.tube((0, -0.41, 0.72), (0, -0.41, 1.03), 0.30, 0.36, 6, "rope")
        p.blob((0, -0.41, 1.04), 0.30, 1, "crop" if load == "gather" else "grain",
               squash=0.4, smooth=False)


def spruce_stand(p, lod):
    # One old spruce shelters two uneven saplings. Each tier has a broken skirt,
    # a steep core and flatter tips to catch patches of light and snow.
    rng = p.plan(71)
    for x, y, height, width in ((0, 0, 19, 3.8), (-3, -1.3, 10, 2.3), (2.4, 2.0, 7, 1.8)):
        if lod < 2:
            p.tube((x, y, -1), (x, y, height * 0.85), width * 0.1, 0.09, 5, "bark", 0.65, cap=False)
        n = (7, 5, 3)[lod] if height > 12 else (4, 3, 2)[lod]
        for j in range(n):
            t = j / n
            z = height * (0.08 + 0.84 * t)
            r = width * (1.0 - 0.83 * t)
            tip = (x, y, min(height, z + 1.68 * height / n))
            sides = (14, 8, 4)[lod] if height > 12 else (8, 6, 3)[lod]
            ring = []
            for k in range(sides):
                a = math.tau * k / sides + j * 1.77
                reach = r * (0.65 if lod < 2 and k % 2 else 1.0) * rng.uniform(0.91, 1.12)
                ring.append((x + reach * math.cos(a), y + reach * math.sin(a), z + 0.52 * (r - reach)))
            for k, a in enumerate(ring):
                b = ring[(k + 1) % sides]
                slot = "leaf2" if (j + k) % 5 else "leaf"
                shade = (0.64 + 0.34 * t) * rng.uniform(0.82, 1.0)
                if lod == 0:
                    m = ((a[0] + b[0] + x) / 3, (a[1] + b[1] + y) / 3, z + r * 0.31)
                    p.tri(a, b, m, slot, shade)
                    p.tri(a, m, tip, slot, shade * 0.85)
                    p.tri(m, b, tip, slot, shade * 0.8)
                    # Fingered ends on the lower boughs of each spruce.
                    for q in range(3):
                        edge = Vector(a).lerp(Vector(b), 0.12 + 0.29 * q)
                        drape = edge - Vector((x, y, edge.z + r * (0.78 + 0.28 * q)))
                        p.tri(edge.lerp(Vector(m), 0.52), edge + drape * 0.28,
                              edge.lerp(Vector(b), 0.31), slot, shade, 0.32)
                else:
                    p.tri(a, b, tip, slot, shade)


def commons_garden(p, lod):
    # Wattle fence, berry bushes and a fruit tree beside the kitchen plots.
    p.tube((-0.6, 0, -0.32), (-0.32, 0, 2.7), 0.24, 0.13, 6, "bark")
    for i in range(5):
        a = i * math.tau / 5
        x, y, z = math.cos(a) - 0.4, math.sin(a), 2.6 + i * 0.24
        p.tube((-0.4, 0, 1.6), (x, y, z), 0.14, 0.07, 4, "bark")
        p.blob((x, y, z), 1.16, 1, "leaf" if i % 2 else "leaf2", squash=0.86)
        if not lod:
            for da in (-0.42, 0.14, 0.56):
                p.blob((x + math.cos(a + da), y + math.sin(a + da), z + 0.34), 0.18, 1, "paint")
    for i in range(5):
        x = i * 1.1 - 2.2
        p.box((x, 1.85, 0.4), (0.16, 0.16, 1.32), "bark")
        p.blob((x, 1.28, 0.47), 0.63, 1, "leaf2", squash=0.88)
        if not lod:
            p.blob((x + 0.18, 1.31, 0.95), 0.22, 1, "grain")
    for z in (0.35, 0.82):
        p.box((0, 1.9, z), (4.8, 0.14, 0.16), "timber")


def commons_market(p, lod):
    # A canvas awning with a sagging ridge, alternating dyed and unbleached panels.
    for x in (-1.8, 1.8):
        for y in (-1.15, 1.15):
            p.box((x, y, 1.2), (0.18, 0.18, 2.9), "bark")
    p.box((0, -0.8, 0.52), (3.6, 0.95, 1.1), "timber", 0.7)
    for i in range(7):
        a = -2.24 + i * 0.64
        b = a + 0.64
        slot = "paint" if i % 2 == 0 else "cloth"
        for sign in (-1, 1):
            y = 1.55 * sign
            p.quad((a, 0, 3.52), (b, 0, 3.52), (b, y, 2.6), (a, y, 2.6), slot, both=True)
            if not lod:
                p.tri((a, y, 2.6), (b, y, 2.6), (a + 0.32, y, 2.22), slot, 0.8, both=True)
    if not lod:
        for i, slot in enumerate(("grain", "leaf2", "paint", "grain")):
            x = (i - 1.5) * 0.82
            p.box((x, -0.83, 1.12), (0.76, 0.72, 0.26), "rope")
            p.blob((x, -0.86, 1.25), 0.35, 1, slot, squash=0.74)
        for x in (-1.42, 1.42):
            p.tube((x, 0.53, -0.1), (x, 0.53, 1.32), 0.36, 0.5, 8, "rope")


def commons_house(p, lod, hall):
    # Exposed rafters and overlapping courses break up large roof planes from above.
    w, d, eave, rise = (11.0, 6.5, 4.3, 3.7) if hall else (5.6, 4.3, 2.8, 2.5)
    roof = "thatch" if hall else "rock"
    p.box((0, 0, 0.08), (w + 0.34, d + 0.34, 1.0), "stone", 0.74)
    p.box((0, 0, (eave + 0.5) / 2), (w, d, eave - 0.5), "daub", 0.78)
    for side in (-1, 1):
        x = side * w / 2
        p.tri((x, -d / 2, eave), (x, d / 2, eave), (x, 0, eave + rise), "timber", 0.8, both=True)
        for j in (-1, 1):
            p.box((x, j * d / 2, eave / 2), (0.26, 0.26, eave), "bark")
        p.box((0, side * d / 2, eave - 0.16), (w + 0.3, 0.22, 0.36), "bark")
    span = d / 2 + 0.56
    length = math.hypot(rise, span)
    count = 2 if lod else 7
    for side in (-1, 1):
        for j in range(count):
            t = (j + 0.5) / count
            pitch = -side * math.atan2(rise, span)
            shade = (0.75 + 0.2 * t) if hall else (0.6 + 0.17 * (j % 2))
            p.box((0, side * span * (1 - t), eave + t * rise),
                  (w + 1.1, length / count + 0.16, 0.23), roof, shade, tilt=(pitch, 'X'))
            if not lod:
                p.box((0, side * span * (1 - j / count), eave + rise * j / count),
                      (w + 1.13, 0.12, 0.2), "bark", 0.65)
        if not lod:
            for x in (-w / 2 - 0.45, w / 2 + 0.45):
                p.tube((x, 0, eave + rise + 0.08), (x, side * span, eave + 0.08), 0.15, 0.15, 6, "bark")
    p.box((0, 0, eave + rise + 0.1), (w + 1.42, 0.42, 0.34), "timber", 0.76)
    p.box((0, -d / 2, 1.32), (1.26, 0.22, 2.55), "bark", 0.45)
    p.box((0, -d / 2 - 0.55, 0.2), (1.92, 1.1, 0.56), "timber")
    if not hall:
        p.box((1.65, 0.62, eave + rise - 0.25), (0.78, 0.76, 2.55), "stone")
        p.box((1.65, 0.62, eave + rise + 1.02), (0.95, 0.95, 0.24), "rock")
    for x in (-w * 0.31, w * 0.31):
        for side in (-1, 1):
            y = side * d / 2
            p.box((x, y, 1.74), (1.16, 0.25, 1.25), "bark")
            p.box((x, y + side * 0.14, 1.74), (0.88, 0.08, 0.95), "char")
            if not lod:
                p.box((x, y + side * 0.2, 1.74), (0.09, 0.08, 1.0), "timber")
                p.box((x, y + side * 0.2, 1.74), (1.0, 0.08, 0.1), "timber")
                p.box((x * 0.6, y, eave / 2), (0.19, 0.24, eave), "bark")
    if hall:
        for x in (-1.5, 1.5):
            p.box((x, -d / 2 - 0.25, 2.75), (0.84, 0.1, 2.36), "paint")
            p.box((x, -d / 2 - 0.32, 2.7), (0.4, 0.1, 0.4), "cloth", rot_z=0, tilt=(math.pi / 4, 'Y'))


def quarter(p, lod, plan, roof):
    # Shared plots face the street at -Y. Step the upper floors to let daylight
    # into the lane. Keep the same roofline and doorways at both distances.
    def wing(x, y, w, d, floors, i):
        h = floors * 2.38 + 0.38
        front = y - d / 2
        shade = (0.94, 0.72, 0.84)[i]
        p.box((x, y, -0.04), (w, d, 0.92), "stone", 0.65)
        p.box((x, y, (h + 0.36) / 2), (w, d, h - 0.36), "daub", shade)
        p.box((x, front - 0.04, 1.06), (0.84, 0.14, 1.99), "bark", 0.43)
        for floor in range(1, floors):
            z = 2.38 * floor
            p.box((x, y, z), (w + 0.09, d + 0.22, 0.21), "timber", 0.62)
            for side in (-1, 1):
                p.box((x, y + side * (d / 2 + 0.04), z + 1.15),
                      (w * 0.61, 0.13, 0.92), "char", 0.95)
                if not lod:
                    for dx in (-0.31, 0, 0.31):
                        p.box((x + dx * w, y + side * (d / 2 + 0.13), z + 1.15),
                              (0.13, 0.14, 1.15), "bark")
                    p.box((x, y + side * (d / 2 + 0.14), z + 0.61), (w * 0.8, 0.28, 0.15), "timber")
        if not lod:
            for dx in (-1, 1):
                p.box((x + dx * (w / 2 - 0.12), front, h / 2), (0.18, 0.23, h), "bark")
                p.box((x + dx * 0.48, front - 0.11, 1.16), (0.13, 0.18, 1.86), "timber")
                p.tube((x + dx * 0.48, front - 0.15, 1.69),
                       (x + dx * 0.48, front - 0.81, 2.08), 0.06, 0.05, 4, "timber")
            p.box((x, front - 0.18, 0.15), (1.28, 0.52, 0.36), "stone")
            p.box((x, front - 0.12, 2.08), (1.32, 0.23, 0.19), "timber", 0.69)
            p.box((x, front - 0.53, 2.2), (1.63, 1.15, 0.14), "thatch", shade, tilt=(0.21, 'X'))
        if roof == "flat":
            p.box((x, y, h), (w + 0.21, d + 0.28, 0.22), "thatch", 0.68)
            for side in (-1, 1):
                p.box((x, y + side * d / 2, h + 0.23), (w, 0.21, 0.52), "daub")
                p.box((x + side * (w / 2 - 0.1), y, h + 0.23), (0.2, d, 0.52), "daub")
            p.box((x - 0.53, y + 0.48, h + 0.52), (1.32, 1.38, 1.05), "daub", shade)
            p.box((x - 0.53, y + 0.48, h + 1.1), (1.51, 1.57, 0.16), "timber")
        elif roof == "round":
            p.box((x, y, h), (w + 0.18, d + 0.2, 0.22), "timber")
            radius = w * 0.69
            for j in range(2):
                p.tube((x, y, h + j * 0.91), (x, y, h + (j + 1) * 0.98),
                       radius * (1 - j * 0.41), radius * (0.5 - j * 0.47), 8 if lod else 12, "thatch", shade + j * 0.05)
            p.tube((x, y, h + 1.88), (x, y, h + 2.36), 0.16, 0.07, 6, "paint")
        else:
            rise = w * (0.84 if roof == "steep" else 0.49)
            material = "rock" if i == 1 else "thatch"
            p.gable_roof(x, y, d + 0.42, w, h, h + rise, material, over=0.08, rot=math.pi / 2, shade=shade)
            for side in (-1, 1):
                sy = y + side * d / 2
                p.tri((x - w / 2, sy, h), (x + w / 2, sy, h), (x, sy, h + rise), "timber", 0.7, both=True)
                if not lod:
                    for dx in (-1, 1):
                        p.tube((x + dx * (w / 2 + 0.1), sy + side * 0.29, h),
                               (x, sy + side * 0.29, h + rise), 0.1, 0.1, 4, "bark")
            p.box((x, y, h + rise), (0.21, d + 0.7, 0.2), "timber", 0.67)
            if i != 1:
                p.box((x + 0.71, y + 0.63, h + rise - 0.22), (0.53, 0.55, 2.14), "stone")
                p.box((x + 0.71, y + 0.63, h + rise + 0.88), (0.69, 0.71, 0.2), "rock")

    if plan == "court":
        wing(0, 2.14, 3.16, 3.24, 2, 1)
        for i in (-1, 1):
            wing(i * 3.18, 0.76, 3.2, 5.9, 2 if i == 1 else 1, i + 1)
        p.box((0, -0.93, 0.03), (3.18, 2.9, 0.18), "stone")
        p.tube((0, -1, 0.08), (0, -1, 0.78), 0.68, 0.74, 8, "stone", 0.8)
        p.tube((0, -1, 0.78), (0, -1, 0.81), 0.53, 0.53, 8, "bark", 0.3)
        return

    arcade = plan == "arcade"
    for i in range(3):
        wing((i - 1) * 3.34, (0.38, 0, 0.61)[i], 3.34, 4.35,
             (2, 3, 2)[i] if arcade else (1, 2, 2)[i], i)
    if arcade:
        p.box((0, -2.97, 0.02), (10.2, 1.86, 0.34), "stone")
        for i in range(7):
            p.box(((i - 3) * 1.62, -3.68, 1.28), (0.21, 0.22, 2.58), "bark")
        p.box((0, -3.69, 2.45), (10.22, 0.23, 0.29), "timber")
        for i in range(12):
            x = (i - 5.5) * 0.86
            slot = "cloth" if i % 2 else "paint"
            p.box((x, -2.68, 2.9), (0.86, 2.72, 0.11), slot, tilt=(0.31, 'X'))
            if not lod:
                p.tri((x - 0.43, -3.98, 2.5), (x + 0.43, -3.98, 2.5), (x, -3.98, 2.1), slot, both=True)
    elif not lod:
        for x in (0, 3.34):
            p.box((x, -2.19, 2.42), (2.84, 1.48, 0.16), "timber")
            p.box((x, -2.87, 2.97), (2.86, 0.13, 0.16), "bark")
            for i in range(5):
                p.box((x + (i - 2) * 0.68, -2.87, 2.71), (0.11, 0.12, 0.61), "bark")
            p.box((x, -2.96, 2.58), (0.94, 0.08, 0.94), "paint")


# --- A Wider World: more trees, homes and craft ------------------------------------------------
#
# Variants the game swaps in for models it already places (scenery_view.gd's
# tree mix, places_view.gd's homes, granaries and harbours), so the world
# shows more kinds of things without more things in it. Built through the
# Blender MCP in the owner's running Blender (build_family(name, root,
# export=False), then the same glTF export inside a temp_override); build.py
# writes the same files in a background Blender. The trees keep the
# tree conventions above (three ages, LOD0, LOD1, a CARD of at most 16 faces
# from the same plan); the homes take the people's wall (daub), roofing
# (thatch), trim (paint) and accent (cloth) like the other buildings; dressed
# stone ("stone") is never recoloured, so it reads as a people's skill.


def _draw_lumps(p, lumps, cz, rz, squash=0.86, rough=0.2):
    for c, rad, slot in lumps:
        p.blob(c, rad, 1, slot, squash=squash, rough=rough, shade=_crown_shade(cz, rz, c, rad, squash),
               sway=lambda co: 0.25 + 0.5 * _clamp01((co.z - cz + rz) / (2 * rz)))


def _shell_lumps(rng, n, cz, rx, rz, rmin, rmax, turn, zlo=-0.55):
    # n lumps spread over an ellipsoid shell (Fibonacci spiral), top lumps lit, low ones shaded.
    lumps = []
    for i in range(n):
        k = (i + 0.5) / n
        z = 1.0 - (1.0 - zlo) * k
        rr = math.sqrt(max(0.0, 1.0 - z * z))
        a = turn + i * 2.39996 + rng.uniform(-0.2, 0.2)
        c = Vector((math.cos(a) * rr * rx * 0.74, math.sin(a) * rr * rx * 0.74, cz + z * rz * 0.72))
        lumps.append((c, rx * rng.uniform(rmin, rmax), "leaf2" if z + rng.uniform(-0.35, 0.35) > 0.05 else "leaf"))
    return lumps


def _card_crown(p, n, r, z_ring, top_z, bottom_z, turn, wobble=0.07, under=0.4):
    # A far crown: an n-sided double cone (2n faces).
    ring = _card_ring(n, r, z_ring, turn, wobble)
    shades = [0.95, 0.82, 0.9, 0.74, 0.88, 0.8, 0.92, 0.78]
    for k in range(n):
        p.tri(ring[k], ring[(k + 1) % n], (0.0, 0.0, top_z), "leaf2", shades[k % 8])
        p.tri(ring[(k + 1) % n], ring[k], (0.0, 0.0, bottom_z), "leaf", under)


# Birches: height, crown radius across, crown half-height, trunk radius.
BIRCH = {0: (6.0, 1.3, 2.0, 0.11), 1: (13.0, 2.4, 4.3, 0.22), 2: (16.0, 3.0, 5.0, 0.28)}


def birch(p, lod, age):
    # A slender white trunk ringed with black, and a light, airy oval crown of
    # small lumps; the old birch is a clump of two stems leaning apart.
    H, rx, rz, tr = BIRCH[age]
    rng = p.plan(age)
    turn = rng.uniform(0, math.tau)
    cz = H - rz
    if lod == 2:
        # A five-sided double cone over a three-sided white trunk: 13 faces.
        p.bend_up = -0.3
        _card_crown(p, 5, rx * 1.1, cz - rz * 0.1, H, cz - rz * 0.9, turn)
        p.tube((0, 0, 0), (0, 0, cz - rz * 0.9), tr * 1.6, 0.0, 3, "cloth", 0.7, cap=False)
        return
    stems = [(0.0, 0.0)] if age < 2 else [(-0.45, -0.05), (0.55, 0.25)]
    for sx, sy in stems:
        lean = sx * 0.12
        top = Vector((sx + lean * H, sy, cz + rz * 0.35))
        p.tube((sx, sy, -0.4), top, tr, tr * 0.35, 5 if lod == 0 else 3, "cloth",
               lambda co: 0.55 + 0.35 * _clamp01(co.z / H), cap=False)
        if lod == 0:
            for j in range(3 + age):
                z = 0.7 + j * (cz * 0.85) / (3 + age)
                t = z / top.z
                x = sx + (top.x - sx) * t
                r = tr * (1.0 - 0.65 * t) * 1.08 + 0.015
                p.tube((x, sy, z), (x + lean * 0.18, sy, z + 0.16 + 0.05 * age), r, r, 5, "char", 0.6, cap=False)
    if lod == 0:
        lumps = _shell_lumps(rng, [9, 22, 26][age], cz, rx, rz, 0.3, 0.4, turn, zlo=-0.7)
        for j in range(2 if age else 1):
            lumps.append((Vector((0.0, 0.0, cz - rz * 0.1 + j * rz * 0.4)), rx * 0.5, "leaf"))
    else:
        lumps = [(Vector((0, 0, cz + rz * 0.3)), rx * 0.72, "leaf2"), (Vector((0, 0, cz - rz * 0.3)), rx * 0.74, "leaf")]
        if age:
            lumps.append((Vector((math.cos(turn) * rx * 0.4, math.sin(turn) * rx * 0.4, cz)), rx * 0.6, "leaf2"))
    _draw_lumps(p, lumps, cz, rz, squash=1.25, rough=0.24)
    if not lod:
        _leaf_sprays(p, lumps, 1.25, 9, 0.48, 0.52)


# Willows: height, crown radius, crown half-height, trunk radius, fork height.
WILLOW = {0: (4.5, 2.0, 1.4, 0.16, 1.6), 1: (9.0, 4.8, 2.6, 0.5, 2.6), 2: (10.5, 6.0, 3.0, 0.75, 2.3)}


def willow(p, lod, age):
    # A weeping willow by the water: a short, thick trunk, a low dome, and a
    # curtain of hanging fronds that sways almost to the ground.
    H, R, rz, tr, fz = WILLOW[age]
    rng = p.plan(age)
    turn = rng.uniform(0, math.tau)
    cz = H - rz
    hang = 0.8 + 0.3 * age
    if lod == 2:
        # A six-sided dome on a six-sided skirt: 12 faces.
        p.bend_up = -0.2
        top = _card_ring(6, R * 0.85, cz + rz * 0.15, turn, 0.06)
        low = _card_ring(6, R * 1.02, hang, turn + 0.25, 0.06)
        for k in range(6):
            j = (k + 1) % 6
            p.tri(top[k], top[j], (0.0, 0.0, H), "leaf2", [0.95, 0.82, 0.9, 0.74, 0.88, 0.8][k])
            p.quad(low[k], low[j], top[j], top[k], "leaf", 0.66, sway=0.6)
        return
    fork = Vector((0, 0, fz))
    p.tube((0, 0, -0.4), fork, tr, tr * 0.8, 6 if lod == 0 else 4, "bark", lambda co: 0.3 + 0.3 * _clamp01(co.z / fz), cap=False)
    for j in range(4 if lod == 0 else 2):
        a = turn + j / 4 * math.tau + rng.uniform(-0.3, 0.3)
        end = Vector((math.cos(a) * R * 0.45, math.sin(a) * R * 0.45, cz + rz * 0.2))
        p.tube(fork - Vector((0, 0, 0.2)), end, tr * 0.55, tr * 0.25, 4 if lod == 0 else 3, "bark", 0.45, cap=False)
    if lod == 0:
        lumps = _shell_lumps(rng, [6, 14, 18][age], cz, R, rz, 0.26, 0.34, turn, zlo=0.0)
        _draw_lumps(p, lumps, cz, rz, squash=0.62)
        _leaf_sprays(p, lumps, 0.62, 9, 0.54, 0.49)
        # The curtain: tapered ribbons hanging from the dome's rim, bowing out and in.
        n = [12, 24, 28][age]
        for s in range(n):
            a = turn + s / n * math.tau + rng.uniform(-0.1, 0.1)
            r0 = R * rng.uniform(0.74, 0.92)
            z0 = cz + rz * rng.uniform(-0.05, 0.35)
            z1 = hang + rng.uniform(0.0, 0.9)
            out = Vector((math.cos(a), math.sin(a), 0.0))
            tan = Vector((-math.sin(a), math.cos(a), 0.0))
            w = rng.uniform(0.5, 0.75) * (0.6 if age == 0 else 1.0)
            pts = []
            for t in (0.0, 0.45, 1.0):
                c = out * (r0 + R * 0.16 * math.sin(t * math.pi * 0.8)) + Vector((0, 0, z0 + (z1 - z0) * t))
                ww = w * (1.0 - 0.6 * t)
                pts.append((c - tan * ww, c + tan * ww))
            slot = "leaf2" if s % 3 else "leaf"
            for i in range(2):
                (a0, b0), (a1, b1) = pts[i], pts[i + 1]
                p.quad(b0, a0, a1, b1, slot, lambda co, z0=z0, z1=z1: 0.92 - 0.3 * _clamp01((z0 - co.z) / max(z0 - z1, 1e-3)),
                       sway=lambda co, z0=z0, z1=z1: 0.3 + 0.7 * _clamp01((z0 - co.z) / max(z0 - z1, 1e-3)))
    else:
        _draw_lumps(p, [(Vector((0, 0, cz + rz * 0.1)), R * 0.78, "leaf2")], cz, rz, squash=0.6)
        n = 8
        top = _card_ring(n, R * 0.86, cz, turn, 0.05)
        low = _card_ring(n, R * 1.0, hang + 0.4, turn + 0.2, 0.08)
        for k in range(n):
            j = (k + 1) % n
            p.quad(low[k], low[j], top[j], top[k], "leaf" if k % 2 else "leaf2", lambda co: 0.6 + 0.3 * _clamp01((co.z - hang) / (cz - hang)),
                   sway=lambda co: 0.3 + 0.6 * _clamp01((cz - co.z) / (cz - hang)))


# Cypresses: height, widest radius, trunk radius.
CYPRESS = {0: (4.5, 0.7, 0.1), 1: (12.0, 1.35, 0.25), 2: (15.0, 1.6, 0.34)}


def _cypress_profile(t):
    # Radius (0..1) at height t (0 foot, 1 tip): a flame, widest low down.
    return (t / 0.28) ** 0.5 if t < 0.28 else ((1.0 - t) / 0.72) ** 0.8


def cypress(p, lod, age):
    # The dark, narrow flame of the warm dry lands: a column of stacked
    # lumps tight around the trunk, ending in a point.
    H, R, tr = CYPRESS[age]
    rng = p.plan(age)
    turn = rng.uniform(0, math.tau)
    base = 0.6 if age else 0.25
    if lod == 2:
        # A five-sided spindle over a three-sided trunk: 13 faces.
        widest = base + (H - base) * 0.28
        _card_crown(p, 5, R * 1.02, widest, H, base, turn, wobble=0.05, under=0.5)
        p.tube((0, 0, 0), (0, 0, base + 0.4), tr * 1.5, 0.0, 3, "bark", 0.4, cap=False)
        return
    p.tube((0, 0, -0.4), (0, 0, H * 0.85), tr, tr * 0.3, 4 if lod == 0 else 3, "bark", 0.4, cap=False)
    n = [5, 9, 10][age] if lod == 0 else [2, 3, 3][age]
    step = (H - base) / n
    for i in range(n):
        t = (i + 0.5) / n
        r = R * max(0.22, _cypress_profile(t))
        z = base + (H - base) * t
        j = 0.0 if lod else R * 0.08
        c = Vector((rng.uniform(-j, j), rng.uniform(-j, j), z))
        squash = min(2.4, step * (0.85 if lod == 0 else 1.1) / max(r, 1e-3))
        slot = "leaf2" if (t > 0.5 and rng.random() < 0.7) or rng.random() < 0.3 else "leaf"
        p.blob(c, r * (1.06 if lod else 1.0), 1, slot, squash=squash, rough=0.16,
               shade=lambda co, c=c: (0.55 + 0.45 * _clamp01((co.z - base) / (H - base))) * (0.75 + 0.25 * _clamp01(math.hypot(co.x, co.y) / R)),
               sway=lambda co: 0.15 + 0.45 * _clamp01(co.z / H))
    p.tube((0, 0, H - step * 0.6), (0, 0, H + 0.3), R * 0.22, 0.0, 5 if lod == 0 else 3, "leaf2", 0.9, sway=0.6, cap=False)


# Baobabs: height, trunk radius at its widest, crown spread.
BAOBAB = {0: (5.0, 0.45, 2.4), 1: (12.0, 1.7, 5.2), 2: (14.0, 2.4, 6.2)}


def baobab(p, lod, age):
    # The savanna's bottle tree: a vast, smooth grey trunk swelling from the
    # ground, stubby branches spread like roots, small tufts of leaves.
    H, TR, S = BAOBAB[age]
    rng = p.plan(age)
    turn = rng.uniform(0, math.tau)
    top_z = H * 0.66
    bark = lambda co: 0.5 + 0.35 * _clamp01(co.z / top_z)
    if lod == 2:
        # A four-sided trunk and a six-sided crown lit from above: 16 faces.
        p.tube((0, 0, 0), (0, 0, top_z), TR * 1.05, TR * 0.6, 4, "rock", 0.65, cap=False)
        _card_crown(p, 6, S * 0.92, H * 0.86, H, top_z, turn, wobble=0.12, under=0.45)
        return
    prof = [(0.0, 1.0), (0.3, 1.08), (0.62, 0.9), (0.85, 0.62), (1.0, 0.45)] if age else [(0.0, 1.0), (0.5, 0.95), (1.0, 0.6)]
    seg = 8 if lod == 0 else 5
    for i in range(len(prof) - 1):
        (t0, r0), (t1, r1) = prof[i], prof[i + 1]
        p.tube((0, 0, t0 * top_z - (0.4 if i == 0 else 0.0)), (0, 0, t1 * top_z), TR * r0, TR * r1, seg, "rock", bark, cap=False)
    nb = [3, 7, 8][age] if lod == 0 else [2, 5, 5][age]
    tips = []
    for j in range(nb):
        a = turn + j / nb * math.tau + rng.uniform(-0.25, 0.25)
        start = Vector((math.cos(a) * TR * 0.25, math.sin(a) * TR * 0.25, top_z - 0.2))
        end = Vector((math.cos(a) * S * rng.uniform(0.5, 0.62), math.sin(a) * S * rng.uniform(0.5, 0.62), H * rng.uniform(0.82, 0.94)))
        p.tube(start, end, TR * 0.28, TR * 0.09, 4 if lod == 0 else 3, "rock", 0.6, cap=False)
        tips.append((a, end))
        if lod == 0 and age:
            for s in (-1, 1):
                b = a + s * 0.5
                twig = end + Vector((math.cos(b) * S * 0.22, math.sin(b) * S * 0.22, rng.uniform(0.2, 0.8)))
                p.tube(end, twig, TR * 0.07, 0.02, 3, "rock", 0.6, cap=False)
    if lod == 0:
        for a, end in tips:
            p.blob(end + Vector((0, 0, 0.35)), S * 0.26, 1, "leaf2", squash=0.45, rough=0.25, shade=0.82, sway=0.5)
            if age:
                p.blob(end + Vector((math.cos(a + 0.6) * S * 0.18, math.sin(a + 0.6) * S * 0.18, 0.1)), S * 0.2, 1, "leaf",
                       squash=0.45, rough=0.25, shade=0.62, sway=0.5)
    else:
        for a, end in tips[:3]:
            p.blob(end + Vector((0, 0, 0.3)), S * 0.34, 1, "leaf2", squash=0.42, rough=0.2, shade=0.78, sway=0.5)


# Kapoks: height, trunk radius, crown radius, crown thickness.
KAPOK = {0: (8.0, 0.18, 2.4, 1.3), 1: (22.0, 0.55, 7.0, 2.8), 2: (27.0, 0.75, 8.5, 3.2)}


def kapok(p, lod, age):
    # A rainforest giant standing above the canopy: buttress roots fanning
    # from a straight pale trunk, a few great limbs, a broad flat crown.
    H, tr, CR, CT = KAPOK[age]
    rng = p.plan(age)
    turn = rng.uniform(0, math.tau)
    cz = H - CT * 0.6
    if lod == 2:
        # A six-sided flat double cone over a three-sided trunk: 15 faces.
        _card_crown(p, 6, CR, cz, H, cz - CT * 0.55, turn, wobble=0.1)
        p.tube((0, 0, 0), (0, 0, cz - CT * 0.55), tr * 1.6, tr * 0.8, 3, "bark", 0.5, cap=False)
        return
    fork = cz - CT * 0.45
    p.tube((0, 0, -0.4), (0, 0, fork), tr, tr * 0.72, 6 if lod == 0 else 4, "bark", lambda co: 0.4 + 0.4 * _clamp01(co.z / fork), cap=False)
    if age:
        # Buttresses: thin fins from the trunk out over the ground.
        nbut = 5 if lod == 0 else 3
        for j in range(nbut):
            a = turn + j / nbut * math.tau + rng.uniform(-0.2, 0.2)
            ca, sa = math.cos(a), math.sin(a)
            top_z = H * rng.uniform(0.12, 0.17)
            out = tr * rng.uniform(4.5, 6.0)
            p.tri((ca * tr * 0.6, sa * tr * 0.6, top_z), (ca * tr * 0.6, sa * tr * 0.6, -0.3), (ca * out, sa * out, -0.3), "bark",
                  lambda co: 0.35 + 0.3 * _clamp01(co.z / top_z), both=True)
    nl = [3, 5, 6][age] if lod == 0 else [2, 3, 4][age]
    for j in range(nl):
        a = turn + j / nl * math.tau + rng.uniform(-0.2, 0.2)
        end = Vector((math.cos(a) * CR * 0.6, math.sin(a) * CR * 0.6, cz - CT * 0.1))
        p.tube((0, 0, fork - 0.5), end, tr * 0.5, tr * 0.2, 4 if lod == 0 else 3, "bark", 0.5, cap=False)
    if lod == 0:
        lumps = [(Vector((0, 0, cz)), CR * 0.42, "leaf")]
        n = [5, 12, 14][age]
        for j in range(n):
            a = turn + j * 2.39996
            rr = CR * (0.35 + 0.45 * ((j * 0.618) % 1.0))
            lumps.append((Vector((math.cos(a) * rr, math.sin(a) * rr, cz + rng.uniform(-0.25, 0.2) * CT)), CR * rng.uniform(0.26, 0.33),
                          "leaf" if j % 4 == 0 else "leaf2"))
        for j in range(4 if age else 2):
            a = turn + 0.6 + j / 4 * math.tau
            lumps.append((Vector((math.cos(a) * CR * 0.25, math.sin(a) * CR * 0.25, cz + CT * 0.35)), CR * 0.26, "leaf2"))
        sq = 0.4
    else:
        lumps = [(Vector((math.cos(turn + j / 3 * math.tau) * CR * 0.42, math.sin(turn + j / 3 * math.tau) * CR * 0.42, cz)), CR * 0.6,
                  "leaf2" if j else "leaf") for j in range(3)]
        sq = 0.36
    _draw_lumps(p, lumps, cz, CT, squash=sq)
    if not lod:
        _leaf_sprays(p, lumps, sq, 16, 0.91, 0.32)
    # Break the broad roof into uneven clusters overhanging the buttresses.
    for c, rad, slot in lumps:
        for k in range(2 if lod else 6):
            angle = turn + k * 2.4 + rng.uniform(-0.28, 0.28)
            tuft = c + Vector((math.cos(angle), math.sin(angle), rng.uniform(-0.42, 0.44))) * rad * 0.86
            p.blob(tuft, rad * rng.uniform(0.35, 0.7), 1, slot, squash=0.69, rough=0.36,
                   shade=_crown_shade(cz, CT, c, rad, sq), sway=0.32)


# Homes.

def _door_at(p, x, y, z, w, h, slot="char"):
    # A door on a -Y wall at height z (a raised floor), facing -Y.
    p.quad((x - w / 2, y, z), (x + w / 2, y, z), (x + w / 2, y, z + h), (x - w / 2, y, z + h), slot, 0.5)


def hut_pit(p, lod):
    # A pit house: a round home half sunk in the ground under a low cone of
    # the people's roofing, the earth from the pit banked round it, entered
    # down a short covered passage. The cold lands' first homes.
    r, n = 3.0, (12 if lod == 0 else 8)
    p.prism(_ring(r + 0.45, n), -0.3, 0.45, "soil", lambda co: 0.5 + 0.4 * _clamp01(co.z / 0.45), top=False)
    eave = _ring(r + 0.65, n)
    z0, z1 = 0.35, 3.0
    for k in range(n):
        a, b = eave[k], eave[(k + 1) % n]
        p.tri((a[0], a[1], z0), (b[0], b[1], z0), (0, 0, z1), "thatch", 1.0 if k % 2 == 0 else 0.92)
    p.tube((0, 0, z1 - 0.35), (0, 0, z1 + 0.3), 0.36, 0.24, 5 if lod == 0 else 4, "char", 0.45)  # the smoke hole's collar
    y0 = -(r + 0.3)
    for sx in (-1, 1):
        p.box((sx * 0.75, y0 - 0.9, 0.35), (0.16, 1.9, 0.9), "timber", 0.7)
    p.gable_roof(0, y0 - 0.9, 2.0, 1.6, 0.6, 1.55, "thatch", over=0.2, rot=math.pi / 2, shade=0.9)
    _door_at(p, 0.0, y0 - 1.86, 0.0, 0.9, 1.1)
    if lod == 0:
        for k in range(9):
            a = k / 9 * math.tau + 0.3
            p.box((math.cos(a) * (r + 0.8), math.sin(a) * (r + 0.8), 0.12), (0.55, 0.45, 0.35), "stone", 0.7, rot_z=a)
        # A hide on a drying frame (the people's accent colour) and a woodpile.
        for sx in (-1, 1):
            p.tube((3.2 + sx * 0.8, -1.6, -0.2), (3.2 + sx * 0.8, -1.6, 1.7), 0.06, 0.06, 4, "timber", 0.7)
        p.tube((2.3, -1.6, 1.65), (4.1, -1.6, 1.65), 0.05, 0.05, 4, "timber", 0.7)
        p.quad((2.55, -1.62, 0.5), (3.85, -1.62, 0.5), (3.85, -1.62, 1.6), (2.55, -1.62, 1.6), "cloth", 0.85, both=True)
        for k in range(3):
            p.box((-3.6, -1.0 + k * 0.4, 0.2 + (k % 2) * 0.25), (0.9, 0.32, 0.28), "timber", 0.72)


def hut_stilt(p, lod):
    # A house on stilts over wet ground: 4.6 x 3.6 m, its floor 1.7 m up on
    # posts, a deck at the door, a ladder down and a steep thatched gable.
    w, d, fz, h = 4.6, 3.6, 1.7, 2.0
    posts = [(x, y) for x in (-w / 2, 0.0, w / 2) for y in (-d / 2 - 1.1, -d / 2, d / 2)] if lod == 0 else \
            [(x, y) for x in (-w / 2, w / 2) for y in (-d / 2 - 1.1, d / 2)]
    for x, y in posts:
        p.tube((x, y, -0.5), (x, y, fz), 0.12, 0.11, 4 if lod == 0 else 3, "timber", lambda co: 0.45 + 0.3 * _clamp01(co.z / fz), cap=False)
    p.box((0, -0.55, fz), (w + 0.5, d + 1.6, 0.2), "timber", 0.8)
    p.prism(_rect(w, d), fz, fz + h, "daub", lambda co: 0.55 + 0.45 * _clamp01((co.z - fz) / h), top=False)
    for sx in (-1, 1):
        x = sx * w / 2
        p.tri((x, -d / 2, fz + h), (x, d / 2, fz + h), (x, 0, fz + h + 2.5), "daub", 0.8, both=True)
    p.gable_roof(0, 0, w, d, fz + h - 0.25, fz + h + 2.6, "thatch", over=0.55)
    _door_at(p, -0.6, -d / 2 - 0.02, fz + 0.1, 0.9, 1.6)
    for sx in (-0.35, 0.35):
        p.tube((1.2 + sx, -d / 2 - 2.6, -0.1), (1.2 + sx, -d / 2 - 1.25, fz + 0.1), 0.05, 0.05, 3, "timber", 0.72, cap=False)
    if lod == 0:
        for k in range(1, 5):
            t = k / 5
            p.box((1.2, -d / 2 - 2.6 + 1.35 * t, -0.1 + (fz + 0.2) * t), (0.75, 0.07, 0.07), "timber", 0.8)
        p.box((0, -d / 2 - 1.3, fz + 0.55), (w + 0.5, 0.08, 0.08), "timber", 0.75)  # the deck's rail
        for x in (-w / 2 - 0.2, -0.8):
            p.box((x, -d / 2 - 1.3, fz + 0.3), (0.08, 0.08, 0.55), "timber", 0.75)
        # Fish drying on a line under the eave (rope) and a painted lintel.
        p.box((-0.6, -d / 2 - 0.05, fz + 1.8), (1.2, 0.06, 0.16), "paint", 0.9)
        for k in range(4):
            p.box((-2.0 + k * 0.32, -d / 2 - 0.85, fz + 1.35), (0.1, 0.04, 0.5), "rope", 0.8)


def house_two_storey(p, lod, form):
    # A two-storey town house, 6.4 x 5 m: a ground floor of dressed stone, a
    # jettied upper floor in the people's wall, its roof in the people's form
    # (round: a stone tower house under a cone). A sign of a people that
    # cuts stone and builds high.
    w, d, h1, h2, jet = 6.4, 5.0, 2.8, 2.5, 0.35
    H = h1 + h2
    upper = lambda co: 0.6 + 0.4 * _clamp01((co.z - h1) / h2)
    if form == "round":
        r, n = 3.2, (14 if lod == 0 else 10)
        p.prism(_ring(r + 0.15, n), -0.6, 0.3, "stone", 0.72)
        p.prism(_ring(r, n), -0.3, h1, "stone", _wall_shade(h1), top=False)
        p.prism(_ring(r + jet, n), h1 - 0.22, h1, "timber", 0.6, top=False, bottom=True)
        p.prism(_ring(r + jet, n), h1, H, "daub", upper, top=False)
        eave = _ring(r + jet + 0.5, n)
        z0, z1 = H - 0.2, H + 3.6
        for k in range(n):
            a, b = eave[k], eave[(k + 1) % n]
            p.tri((a[0], a[1], z0), (b[0], b[1], z0), (0, 0, z1), "thatch", 1.0 if k % 2 == 0 else 0.93)
            if lod == 0:
                p.tri((b[0], b[1], z0), (a[0], a[1], z0), (0, 0, z1), "thatch", 0.35)
        p.tube((0, 0, z1 - 0.15), (0, 0, z1 + 1.1), 0.15, 0.03, 4 if lod == 0 else 3, "paint", 0.92, cap=lod == 0)
        _door_facet(p, lod, r, r * math.cos(math.pi / n) + 0.03, 1.1, 2.1)
        if lod == 0:
            for k in (2, 5, 9, 12):
                a = -math.pi / 2 + k * math.tau / n
                rr = (r + jet) * math.cos(math.pi / n) + 0.03
                p.box((math.cos(a) * rr, math.sin(a) * rr, h1 + 1.3), (0.6, 0.08, 0.75), "char", 0.75, rot_z=a + math.pi / 2)
        return
    W, D = w + 2 * jet, d + 2 * jet
    p.prism(_rect(w, d, 0.15), -0.6, 0.3, "stone", 0.72)
    p.prism(_rect(w, d), -0.3, h1, "stone", _wall_shade(h1), top=False)
    p.prism(_rect(W, D), h1 - 0.22, h1, "timber", 0.6, top=False, bottom=True)
    p.prism(_rect(W, D), h1, H, "daub", upper, top=False)
    if form == "gable":
        for sx in (-1, 1):
            x = sx * W / 2
            p.tri((x, -D / 2, H), (x, D / 2, H), (x, 0, H + 2.7), "daub", 0.82, both=True)
        p.gable_roof(0, 0, W, D, H - 0.25, H + 2.8, "thatch", over=0.45)
        _stack(p, W / 2 - 1.0, 0.7, H, H + 3.3, lod)
    elif form == "steep":
        z1 = _pitched(p, lod, W, D, H, 5.0, 0.45, "daub")
        _stack(p, W / 2 - 1.0, 0.7, H, z1 - 0.6, lod)
    else:
        top = _flat(p, lod, W, D, H, 0.25, "daub")
        if lod == 0:
            # A roof terrace under an awning in the people's accent colour.
            p.box((-0.8, 0.4, top + 2.0), (2.8, 2.2, 0.1), "cloth", 0.9)
            for sx in (-1, 1):
                for sy in (-1, 1):
                    p.tube((-0.8 + sx * 1.25, 0.4 + sy * 0.95, top), (-0.8 + sx * 1.25, 0.4 + sy * 0.95, top + 2.0), 0.05, 0.05, 3,
                           "timber", 0.75, cap=False)
    door(p, -1.3, -d / 2 - 0.03, 0.0, 1.1, 2.2, 0.0, "char")
    p.box((1.4, -d / 2 - 0.04, 1.5), (0.7, 0.06, 0.6), "char", 0.75)
    for x in ((-1.8, 0.0, 1.8) if lod == 0 else (0.0,)):
        p.box((x, -D / 2 - 0.04, h1 + 1.25), (0.62, 0.06, 0.75), "char", 0.75)
    if lod == 0:
        for sx in (-1, 1):
            for sy in (-1, 1):
                p.box((sx * (W / 2 + 0.02), sy * (D / 2 + 0.02), h1 + h2 / 2), (0.24, 0.24, h2), "bark", 0.62)
        p.box((0, -D / 2 - 0.05, h1 + 0.35), (W, 0.08, 0.16), "paint", 0.85)


def _stadium(L, R, n_end):
    # A long ring: two half circles of radius R, centres at x = -L/2 and +L/2, counter-clockwise.
    # Returns [(x, y, ridge x)]: each point and the end of the ridge its roof face runs to.
    pts = []
    for i in range(n_end + 1):
        a = -math.pi / 2 + i * math.pi / n_end
        pts.append((L / 2 + math.cos(a) * R, math.sin(a) * R, L / 2))
    for i in range(n_end + 1):
        a = math.pi / 2 + i * math.pi / n_end
        pts.append((-L / 2 + math.cos(a) * R, math.sin(a) * R, -L / 2))
    return pts


def longhouse(p, lod, form):
    # A longhouse, 12 x 5.2 m: family and byre under one long low roof, the
    # wide byre door at one end, a hay rick beside it. In a flat-roofed
    # people's form it is a row of three homes; in a round people's form its
    # ends are rounded (apsidal).
    w, d, h = 12.0, 5.2, 2.1
    if form == "round":
        n_end = 5 if lod == 0 else 3
        L = w - d
        walls = _stadium(L, d / 2, n_end)
        p.prism([(x, y) for x, y, _ in walls], -0.3, h, "timber", _wall_shade(h), top=False)
        eave = _stadium(L, d / 2 + 0.6, n_end)
        z0, z1 = h - 0.3, h + 3.3
        m = len(eave)
        for i in range(m):
            (xa, ya, ra), (xb, yb, rb) = eave[i], eave[(i + 1) % m]
            if ra == rb:
                p.tri((xa, ya, z0), (xb, yb, z0), (ra, 0.0, z1), "thatch", 1.0 if i % 2 else 0.93)
            else:
                p.quad((xa, ya, z0), (xb, yb, z0), (rb, 0.0, z1), (ra, 0.0, z1), "thatch", 0.96)
        if lod == 0:
            p.tube((-L / 2, 0, z1 + 0.05), (L / 2, 0, z1 + 0.05), 0.12, 0.12, 4, "paint", 0.85, cap=False)
    else:
        _walls(p, lod, w, d, h + (0.3 if form == "flat" else 0.0), "timber")
        if form == "gable":
            for sx in (-1, 1):
                x = sx * w / 2
                p.tri((x, -d / 2, h), (x, d / 2, h), (x, 0, h + 3.1), "daub", 0.8, both=True)
            p.gable_roof(0, 0, w, d, h - 0.25, h + 3.2, "thatch", over=0.55)
            if lod == 0:
                for x in (-3.0, 2.5):
                    p.box((x, 0, h + 3.3), (0.8, 0.7, 0.5), "thatch", 0.7)  # smoke louvres on the ridge
        elif form == "steep":
            _pitched(p, lod, w, d, h, 4.6, 0.55, "timber", inset=1.8)
        else:
            _flat(p, lod, w, d, h + 0.3, 0.3, "daub")
            for x in (-w / 6, w / 6):
                p.box((x, -d / 2 - 0.12, (h + 0.3) / 2), (0.3, 0.3, h + 0.3), "daub", 0.7)  # the party walls between the homes
    if form == "flat":
        for x in (-4.0, 0.0, 4.0):
            door(p, x - 0.6, -d / 2 - 0.03, 0.0, 0.95, 1.8, 0.0)
            if lod == 0:
                p.box((x + 0.8, -d / 2 - 0.04, 1.45), (0.55, 0.06, 0.5), "char", 0.75)
    else:
        door(p, -2.4, -d / 2 - 0.03, 0.0, 1.0, 1.8, 0.0)
        door(p, 3.4, -d / 2 - 0.03, 0.0, 1.7, 1.9, 0.0)
        if lod == 0:
            p.blob((w / 2 + 1.5, 1.4, 1.0), 1.15, 1, "grain", squash=1.0, rough=0.12, smooth=False)  # the hay rick by the byre
            for k in range(4):
                p.box((-w / 2 + 1.0 + k * 1.1, d / 2 + 0.55, 0.3 + (k % 2) * 0.2), (0.95, 0.4, 0.55), "timber", 0.72)


def granary_staddle(p, lod):
    # A granary on staddle stones: a timber store raised 0.95 m on
    # mushroom-shaped stones that no rat can climb, steps stopping short of
    # its door. A people that dresses stone keeps its grain so.
    w, d, fz, h = 4.4, 3.4, 0.95, 2.2
    legs = [(x, y) for x in (-w / 2 + 0.3, 0.0, w / 2 - 0.3) for y in (-d / 2 + 0.3, d / 2 - 0.3)]
    if lod:
        legs = [l for l in legs if l[0] != 0.0]
    for x, y in legs:
        p.tube((x, y, -0.3), (x, y, fz - 0.25), 0.17, 0.11, 5 if lod == 0 else 4, "stone", 0.68, cap=False)
        p.tube((x, y, fz - 0.27), (x, y, fz - 0.1), 0.36, 0.33, 6 if lod == 0 else 4, "stone", 0.82)
    p.box((0, 0, fz), (w + 0.2, d + 0.2, 0.2), "timber", 0.75)
    p.prism(_rect(w, d), fz, fz + h, "timber", lambda co: 0.55 + 0.45 * _clamp01((co.z - fz) / h), top=False)
    for sx in (-1, 1):
        x = sx * w / 2
        p.tri((x, -d / 2, fz + h), (x, d / 2, fz + h), (x, 0, fz + h + 2.5), "daub", 0.82, both=True)
    p.gable_roof(0, 0, w, d, fz + h - 0.2, fz + h + 2.6, "thatch", over=0.45)
    _door_at(p, 0.0, -d / 2 - 0.02, fz + 0.2, 0.85, 1.5)
    if lod == 0:
        p.box((0, -d / 2 - 1.15, 0.2), (1.0, 0.7, 0.6), "stone", 0.75)
        p.box((0, -d / 2 - 0.75, 0.45), (1.0, 0.5, 0.5), "stone", 0.8)
        for sy in (-d / 2 - 0.03, d / 2 + 0.03):
            p.box((0, sy, fz + h * 0.5), (w, 0.06, 0.14), "bark", 0.6)


# Craft: boats and carts.

def boat_dugout(p, lod):
    # A dugout canoe, 7 m, hollowed from one log: a paddle laid across it and a line ashore.
    hull(p, 7.0, 0.95, 0.5, 8 if lod == 0 else 4, slot="bark", rise=0.12)
    if lod == 0:
        p.tube((-0.7, 0.4, 0.52), (0.7, 1.1, 0.55), 0.035, 0.035, 3, "timber", 0.85)
        p.box((0.85, 1.18, 0.55), (0.18, 0.5, 0.03), "timber", 0.85, rot_z=0.46)
        p.tube((0, 3.4, 0.45), (0.5, 6.8, 0.1), 0.035, 0.035, 3, "rope", 0.85)
        p.box((0, -1.3, 0.3), (0.5, 0.7, 0.25), "rope", 0.75)  # a basket of the catch


def boat_reed(p, lod):
    # A reed boat, 8 m: three lashed bundles of reeds, their ends drawn up high.
    seg = 10 if lod == 0 else 5
    L = 8.0
    def at(t, x, lift):
        u = 2.0 * abs(t - 0.5)
        return Vector((x * (1.0 - 0.55 * u ** 2), (t - 0.5) * L, 0.42 + lift * u ** 3))
    for x, R, lift in ((0.0, 0.55, 1.9), (-0.6, 0.42, 1.25), (0.6, 0.42, 1.25)):
        for i in range(seg):
            t0, t1 = i / seg, (i + 1) / seg
            r0 = R * (0.3 + 0.7 * math.sin(math.pi * t0) ** 0.5)
            r1 = R * (0.3 + 0.7 * math.sin(math.pi * t1) ** 0.5)
            p.tube(at(t0, x, lift), at(t1, x, lift), r0, r1, 6 if lod == 0 else 4, "thatch",
                   lambda co: 0.6 + 0.4 * _clamp01(co.z / 1.0), cap=False)
    if lod == 0:
        for t in (0.14, 0.3, 0.5, 0.7, 0.86):
            c = at(t, 0.0, 1.9)
            r = 0.55 * (0.3 + 0.7 * math.sin(math.pi * t) ** 0.5) + 0.05
            p.tube(c - Vector((0, 0.07, 0)), c + Vector((0, 0.07, 0)), r, r, 6, "rope", 0.8, cap=False)
        p.tube((0.0, -1.0, 0.9), (0.4, 2.5, 1.0), 0.035, 0.035, 3, "timber", 0.85)  # a punting pole


def boat_outrigger(p, lod):
    # An outrigger canoe, 8 m: a slim hull, two booms out to a float, a mast with its crab-claw sail furled.
    seg = 10 if lod == 0 else 5
    hull(p, 8.0, 0.9, 0.6, seg, rise=0.45)
    p.tube((2.3, -2.7, 0.15), (2.3, 2.7, 0.15), 0.17, 0.17, 6 if lod == 0 else 4, "bark", 0.7)
    for y in (-1.4, 1.3):
        p.tube((-0.2, y, 0.62), (2.35, y, 0.42), 0.06, 0.06, 4 if lod == 0 else 3, "timber", 0.8, cap=False)
        if lod == 0:
            p.tube((2.3, y, 0.15), (2.3, y, 0.45), 0.04, 0.04, 3, "timber", 0.75, cap=False)
    p.tube((0, 0.6, 0.4), (0, 0.6, 5.0), 0.08, 0.05, 4 if lod == 0 else 3, "bark", 0.8)
    p.tube((0.05, 1.5, 0.75), (0.1, -1.2, 5.4), 0.17, 0.12, 5 if lod == 0 else 4, "cloth", 0.82)  # the furled sail on its spars
    if lod == 0:
        p.box((0.0, 0.6, 5.0), (0.22, 0.22, 0.22), "paint", 0.9)
        p.tube((0, 3.9, 0.7), (0.4, 7.0, 0.1), 0.035, 0.035, 3, "rope", 0.85)


def boat_cog(p, lod):
    # A cog, 16 m: a deep, high-sided hull with a castle aft, one tall mast,
    # its sail furled on the yard: the ship of a people that trades far.
    seg = 12 if lod == 0 else 6
    hull(p, 16.0, 5.0, 2.2, seg, rise=0.7)
    p.box((0, 0, 2.0), (3.6, 11.0, 0.1), "timber", 0.8)
    p.box((0, -5.5, 2.9), (3.8, 3.2, 1.8), "timber", 0.82)
    for sx in (-1, 1):  # the castle's painted rail
        p.box((sx * 1.95, -5.5, 3.95), (0.14, 3.3, 0.36), "paint", 0.88)
        p.box((0, -5.5 + sx * 1.6, 3.95), (3.9, 0.14, 0.36), "paint", 0.88)
    p.tube((0, 0.8, 1.9), (0, 0.8, 14.5), 0.24, 0.14, 6 if lod == 0 else 4, "bark", 0.8)
    p.tube((-4.2, 0.8, 13.0), (4.2, 0.8, 13.0), 0.12, 0.12, 4, "bark", 0.8)
    p.tube((-3.9, 0.85, 12.7), (3.9, 0.85, 12.7), 0.38, 0.38, 6 if lod == 0 else 4, "cloth", 0.82)
    p.box((0, -8.1, 1.2), (0.16, 0.9, 2.6), "timber", 0.7)  # the stern rudder
    if lod == 0:
        p.box((0, 5.9, 2.75), (2.6, 2.0, 1.3), "timber", 0.8)
        p.tube((0, 6.8, 2.8), (0, 10.0, 4.3), 0.11, 0.07, 4, "bark", 0.8)
        for sx in (-1, 1):
            for y in (-0.6, 2.0):
                p.tube((sx * 2.2, y, 2.3), (0, 0.8, 14.0), 0.03, 0.03, 3, "rope", 0.85, cap=False)
        p.tube((0, 8.0, 2.4), (0.8, 13.0, 0.2), 0.05, 0.05, 3, "rope", 0.85)
        for k in range(3):
            p.box((-0.8 + k * 0.8, 1.9, 2.45), (0.7, 0.9, 0.8), "rope" if k % 2 else "grain", 0.8)


def vehicle_travois(p, lod):
    # A travois (3.6 m): two poles crossed above a pack frame and dragged on the ground, a bundle of hides lashed on.
    for sx in (-1, 1):
        p.tube((sx * -0.12, 1.9, 1.38), (sx * 0.75, -1.9, 0.0), 0.05, 0.045, 4 if lod == 0 else 3, "timber", 0.75, cap=False)
    p.tube((-0.42, -0.3, 0.6), (0.42, -0.3, 0.6), 0.04, 0.04, 3, "timber", 0.7, cap=False)
    p.tube((-0.62, -1.3, 0.25), (0.62, -1.3, 0.25), 0.04, 0.04, 3, "timber", 0.7, cap=False)
    p.box((0, -0.8, 0.62), (0.9, 1.4, 0.42), "cloth", 0.85, tilt=(0.343, 'X'))
    if lod == 0:
        p.box((0, -0.25, 0.95), (0.55, 0.6, 0.35), "rope", 0.8, tilt=(0.343, 'X'))
        for y in (-1.1, -0.45):
            p.box((0, y, 0.68 + (y + 0.8) * 0.36), (0.95, 0.08, 0.48), "rope", 0.7, tilt=(0.343, 'X'))


def vehicle_sledge(p, lod):
    # A sledge (3.4 m) on two runners curled up at the front, loaded with hides and firewood.
    for sx in (-0.55, 0.55):
        p.box((sx, -0.2, 0.08), (0.1, 2.8, 0.16), "timber", 0.7)
        p.tube((sx, 1.15, 0.1), (sx, 1.6, 0.62), 0.06, 0.05, 4 if lod == 0 else 3, "timber", 0.72, cap=False)
        if lod == 0:
            for y in (-1.2, 0.0, 0.9):
                p.box((sx, y, 0.28), (0.07, 0.07, 0.3), "timber", 0.65)
    p.box((0, -0.2, 0.45), (1.3, 2.6, 0.1), "timber", 0.8)
    p.blob((0, -0.6, 0.85), 0.6, 1, "cloth", squash=0.6, rough=0.18, smooth=False, shade=0.85)
    for k in range(3 if lod == 0 else 1):
        p.tube((-0.4 + k * 0.4, 0.2, 0.62), (-0.4 + k * 0.4, 1.1, 0.62), 0.12, 0.12, 5 if lod == 0 else 4, "bark", 0.75)
    if lod == 0:
        p.tube((0, 1.6, 0.6), (0.2, 3.0, 0.9), 0.03, 0.03, 3, "rope", 0.85)


def vehicle_ox_cart(p, lod):
    # An ox cart (5.4 m): a two-wheeled cart on high wheels with a load of sacks, drawn by an ox under a yoke.
    p.box((0, -1.1, 1.05), (1.6, 2.2, 0.5), "timber", 0.82)
    for sx in (-0.95, 0.95):
        _wheel(p, sx, -1.1, 0.8, 0.8, 0.16, 10 if lod == 0 else 6)
    for sx in (-1, 1):
        p.tube((sx * 0.5, 0.0, 1.0), (sx * 0.38, 1.7, 1.2), 0.05, 0.05, 4 if lod == 0 else 3, "timber", 0.75, cap=False)
    ox(p, 0.0, 2.4, lod)
    p.blob((-0.3, -1.35, 1.55), 0.5, 1, "grain", squash=0.75, rough=0.14, smooth=False)
    p.blob((0.32, -0.8, 1.5), 0.46, 1, "rope", squash=0.75, rough=0.14, smooth=False)
    if lod == 0:
        p.tube((-0.55, 3.05, 1.55), (0.55, 3.05, 1.55), 0.06, 0.06, 4, "timber", 0.8)
        p.blob((0.1, -1.6, 1.95), 0.36, 1, "grain", squash=0.7, rough=0.14, smooth=False)


# --- Built From the Land: homes, stores and boats in many peoples' ways of building ------
#
# Each is drawn from a building tradition somewhere on Earth, chosen for the material its land
# gives: earth where trees are few and the rain is short, stone where timber is short, timber
# and bark in the wet forests, palm and grass thatch in the tropics, felt and hide where people
# follow their herds or the hunt. The game picks them by the village's land and people
# (places_view.gd local_home, local_granary and harbour_boat); none copies a single building.
# The people's colours still apply: daub takes their wall colour, thatch their roofing, paint
# their trim and cloth their accent.

def _lathe(p, prof, n, slot, shade=None, cx=0.0, cy=0.0, turn=None):
    # A solid of revolution: prof [(radius, z), ...] from the foot up; a radius of 0 closes to a
    # point. `turn` None puts a flat face centred on -Y (the door side), as _ring does.
    if turn is None:
        turn = -math.pi / 2 - math.pi / n
    top = max(z for _, z in prof)
    rings = []
    for r, z in prof:
        if r <= 1e-6:
            rings.append([p.bm.verts.new((cx, cy, z))])
        else:
            rings.append([p.bm.verts.new((cx + math.cos(turn + k * math.tau / n) * r, cy + math.sin(turn + k * math.tau / n) * r, z))
                          for k in range(n)])
    faces = []
    for a, b in zip(rings, rings[1:]):
        for k in range(n):
            k1 = (k + 1) % n
            if len(b) == 1:
                faces.append(p.bm.faces.new((a[k], a[k1], b[0])))
            elif len(a) == 1:
                faces.append(p.bm.faces.new((a[0], b[k1], b[k])))
            else:
                faces.append(p.bm.faces.new((a[k], a[k1], b[k1], b[k])))
    if shade is None:
        shade = lambda co: 0.55 + 0.45 * _clamp01(co.z / max(top, 1e-3))
    return p.paint(faces, slot, shade)


def _cone(p, R, z0, z1, n, slot="thatch", cx=0.0, cy=0.0, under=True):
    # A cone roof over a ring of n eave points (flat face on -Y), its underside dark.
    eave = _ring(R, n)
    for k in range(n):
        a, b = eave[k], eave[(k + 1) % n]
        p.tri((cx + a[0], cy + a[1], z0), (cx + b[0], cy + b[1], z0), (cx, cy, z1), slot, 1.0 if k % 2 == 0 else 0.93)
        if under:
            p.tri((cx + b[0], cy + b[1], z0), (cx + a[0], cy + a[1], z0), (cx, cy, z1), slot, 0.35)


def _battered(p, w, d, h, inset, slot, cx=0.0, cy=0.0, z0=-0.3, shade=None, top=False):
    # Four walls leaning in by `inset` at the top, as earth and drystone walls do (thick at the
    # foot); a negative inset flares them out.
    b, t = _rect(w, d), _rect(w - 2 * inset, d - 2 * inset)
    shade = shade or (lambda co: 0.55 + 0.45 * _clamp01((co.z - z0) / max(h - z0, 1e-3)))
    for i in range(4):
        j = (i + 1) % 4
        p.quad((cx + b[i][0], cy + b[i][1], z0), (cx + b[j][0], cy + b[j][1], z0), (cx + t[j][0], cy + t[j][1], h),
               (cx + t[i][0], cy + t[i][1], h), slot, shade)
    if top:
        p.quad(*[(cx + x, cy + y, h) for x, y in t], slot, 0.9)


def _at(pts, cx, cy):
    return [(x + cx, y + cy) for x, y in pts]


def _saddle(p, lod, X, Y, ze, zr, ce, cr, slot="thatch"):
    # A saddle roof along x: the ridge (z zr at the middle) and the eaves (ze, at y = +-Y) both
    # rise toward the ends, by cr and ce at x = +-X, so the gables jut up and out like a boat's prow.
    n = 8 if lod == 0 else 4
    xs = [-X + 2 * X * i / n for i in range(n + 1)]
    E = lambda x, s: (x, s * Y, ze + ce * (x / X) ** 2)
    Rg = lambda x: (x, 0.0, zr + cr * (x / X) ** 2)
    for x0, x1 in zip(xs, xs[1:]):
        p.quad(E(x0, -1), E(x1, -1), Rg(x1), Rg(x0), slot, 0.96)
        p.quad(E(x1, 1), E(x0, 1), Rg(x0), Rg(x1), slot, 0.88)
        p.quad(Rg(x0), Rg(x1), E(x1, -1), E(x0, -1), slot, 0.35)
        p.quad(Rg(x1), Rg(x0), E(x0, 1), E(x1, 1), slot, 0.35)
    return lambda x: zr + cr * (x / X) ** 2


def hut_earth_dome(p, lod):
    # An earth shell house, after the Musgum of the Logone floodplain (Cameroon and Chad) and the
    # beehive mud houses of northern Syria: a tall dome of coiled earth with no timber in it at
    # all, ribbed outside so its builders can climb it to replaster, a keyhole door.
    n = 12 if lod == 0 else 8
    H = 5.6
    prof = [(2.7, -0.3), (2.7, 0.0), (2.6, 1.3), (2.3, 2.6), (1.75, 3.8), (1.05, 4.8), (0.42, H)]
    _lathe(p, prof, n, "daub")
    p.tube((0, 0, H - 0.05), (0, 0, H + 0.25), 0.46, 0.36, 6 if lod == 0 else 4, "daub", 0.82)
    c = math.cos(math.pi / n)
    y0, y1 = -(2.7 * c + 0.03), -(2.6 * c + 0.03)
    p.quad((-0.32, y0, 0.0), (0.32, y0, 0.0), (0.32, y1, 1.25), (-0.32, y1, 1.25), "char", 0.5)
    p.quad((-0.5, y1, 1.25), (0.5, y1, 1.25), (0.3, y1 + 0.12, 1.95), (-0.3, y1 + 0.12, 1.95), "char", 0.5)
    if lod == 0:
        # The ribs: rows of raised earth running up the shell, off the door's face.
        rib = [(2.66, 0.3), (2.6, 1.3), (2.3, 2.6), (1.75, 3.8), (1.05, 4.8)]
        for k in range(1, n, 2):
            a = -math.pi / 2 + k * math.tau / n
            pts = [(math.cos(a) * (r + 0.05), math.sin(a) * (r + 0.05), z) for r, z in rib]
            for q0, q1 in zip(pts, pts[1:]):
                p.tube(q0, q1, 0.12, 0.1, 3, "daub", lambda co: 0.6 + 0.35 * _clamp01(co.z / H), cap=False)
        p.box((1.3, -2.7, 0.2), (1.6, 0.5, 0.45), "daub", 0.72, rot_z=-0.5)  # a bench of earth by the door
        p.blob((-1.5, -2.6, 0.35), 0.38, 1, "soil", squash=1.1, rough=0.08, smooth=False)  # a water jar


def hut_rondavel(p, lod):
    # A round house of the African savanna and highlands (the rondavel of the south, the tukul of
    # the Horn, the grass-roofed homes of the Great Lakes): a daub drum on a stone footing, a steep
    # cone of grass thatch with a woven top knot, a band painted round its foot.
    r, h = 2.6, 2.2
    n = 14 if lod == 0 else 10
    p.prism(_ring(r + 0.12, n), -0.4, 0.3, "stone", 0.7)
    p.prism(_ring(r, n), -0.3, h, "daub", _wall_shade(h), top=False)
    _cone(p, r + 0.7, h - 0.25, h + 3.4, n, under=lod == 0)
    p.tube((0, 0, h + 3.2), (0, 0, h + 3.95), 0.24, 0.05, 4 if lod == 0 else 3, "thatch", 0.7)
    _door_facet(p, lod, r, r * math.cos(math.pi / n) + 0.04, 0.95, 1.75)
    if lod == 0:
        p.prism(_ring(r, n)[::-1], -0.3, h, "daub", 0.4, top=False)
        ring = _ring(r + 0.03, n)
        ring2 = _ring(r + 0.05, n)
        for k in range(1, n):  # the painted band, with dark triangles on it (not across the door)
            a, b = ring[k], ring[(k + 1) % n]
            p.quad((a[0], a[1], 0.3), (b[0], b[1], 0.3), (b[0], b[1], 0.9), (a[0], a[1], 0.9), "paint", 0.9)
            a2, b2 = ring2[k], ring2[(k + 1) % n]
            p.tri((a2[0], a2[1], 0.36), (b2[0], b2[1], 0.36), ((a2[0] + b2[0]) / 2, (a2[1] + b2[1]) / 2, 0.84), "char", 0.7)
        for k in range(3):  # three hearth stones and a pot
            a = 2.4 + k * 0.5
            p.box((math.cos(a) * 3.6, math.sin(a) * 3.6, 0.12), (0.35, 0.3, 0.3), "stone", 0.7, rot_z=a)
        p.blob((math.cos(2.9) * 3.6, math.sin(2.9) * 3.6, 0.45), 0.36, 1, "soil", squash=1.0, rough=0.06, smooth=False)


def hut_yurt(p, lod):
    # A felt tent of the steppe herders (the ger of Mongolia, the yurt of the Kazakhs and Kyrgyz):
    # a lattice wall wrapped in felt, a low roof of radiating poles under felt rising to a crown
    # ring left open for the smoke, bound round with bands of rope, a painted wooden door.
    r, h = 3.0, 1.65
    n = 16 if lod == 0 else 10
    _lathe(p, [(r, -0.2), (r, h)], n, "daub", _wall_shade(h))
    _lathe(p, [(r + 0.14, h - 0.08), (r * 0.62, h + 0.78), (0.66, h + 1.24)], n, "daub",
           lambda co: 0.72 + 0.28 * _clamp01((co.z - h) / 1.3))
    p.tube((0, 0, h + 1.18), (0, 0, h + 1.42), 0.68, 0.6, 8 if lod == 0 else 6, "timber", 0.8, cap=False)
    p.prism(_ring(0.62, 8 if lod == 0 else 6), h + 1.0, h + 1.2, "char", 0.3)
    p.prism(_ring(r + 0.04, n), h - 0.34, h - 0.06, "cloth", 0.9, top=False)  # the patterned band under the eave
    door_y = r * math.cos(math.pi / n) + 0.05
    p.box((0, -door_y, 0.78), (1.0, 0.14, 1.56), "timber", 0.7)
    p.box((0, -door_y - 0.06, 0.74), (0.78, 0.06, 1.36), "paint", 0.92)
    if lod == 0:
        for z in (0.45, 1.12):
            p.prism(_ring(r + 0.03, n), z, z + 0.08, "rope", 0.85, top=False)
        p.tube((0.3, 0.3, h + 0.9), (0.3, 0.3, h + 2.1), 0.1, 0.1, 4, "char", 0.5, cap=False)  # the stove's pipe
        # The felt flap that closes the crown, rolled back, and its rope to a stake.
        p.quad((-0.7, 0.55, h + 1.42), (0.7, 0.55, h + 1.42), (0.75, 1.25, h + 1.1), (-0.75, 1.25, h + 1.1), "daub", 0.8, both=True)
        p.tube((0, 1.2, h + 1.12), (0.4, r + 1.4, 0.0), 0.03, 0.03, 3, "rope", 0.85, cap=False)


def hut_hide_tent(p, lod):
    # A conical tent of hides or bark over crossed poles, of the hunters of the north and of the
    # plains (the lavvu of the Sami, the chum of the Nenets and Evenks, the tipi of the Plains
    # peoples): the poles standing out above the smoke hole, a door flap, a painted band.
    R, H = 2.5, 4.6
    n = 10 if lod == 0 else 7
    zt = H * 0.86
    rt = R * 0.14
    _lathe(p, [(R, -0.1), (rt, zt)], n, "rope", lambda co: 0.6 + 0.4 * _clamp01(co.z / zt))
    apex = Vector((0, 0, H * 0.88))
    m = 8 if lod == 0 else 5
    for k in range(m):
        a = 0.2 + k * math.tau / m
        foot = Vector((math.cos(a) * R * 0.97, math.sin(a) * R * 0.97, -0.1))
        top = apex + (apex - foot).normalized() * 1.2
        p.tube(foot, top, 0.055, 0.04, 3, "timber", 0.75, cap=False)
    c = math.cos(math.pi / n)
    lean = R * c / zt  # how far the door's face leans in per metre up
    yd = lambda z: -(R * c - lean * z * (1 - 0.14)) - 0.03
    p.tri((-0.55, yd(0.0), 0.0), (0.55, yd(0.0), 0.0), (0.0, yd(1.6), 1.6), "char", 0.5)
    if lod == 0:
        band = lambda z: R - (R - rt) * z / zt + 0.025
        _lathe(p, [(band(0.5), 0.5), (band(0.95), 0.95)], n, "paint", 0.9)
        for sx in (-1, 1):  # the smoke flaps, set against the wind on their own poles
            p.quad((sx * 0.1, -rt, zt - 0.1), (sx * 0.65, -rt - 0.25, zt - 0.9), (sx * 0.75, -rt - 0.15, zt + 0.25),
                   (sx * 0.15, -rt + 0.05, zt + 0.45), "rope", 0.75, both=True)
        for k in range(4):  # firewood stacked by the door
            p.box((1.5, -2.2 + k * 0.05, 0.12 + k * 0.17), (0.9, 0.16, 0.16), "timber", 0.7, rot_z=0.4 * (k % 2))


def hut_beehive(p, lod):
    # A corbelled drystone hut where timber is short: courses of flat stones, each laid a little
    # in from the one below until they close (the clochan of western Ireland, the trulli of
    # Apulia, the corbelled houses of the Sotho highlands), a lintel stone over the door.
    n = 10 if lod == 0 else 8
    courses = 7 if lod == 0 else 4
    R, H = 2.5, 3.5
    radius = lambda t: R * (1.0 - t ** 2.2) ** 0.62 if t < 1.0 else 0.0
    for i in range(courses):
        t0, t1 = i / courses, (i + 1) / courses
        r0, r1 = radius(t0) + 0.07, max(radius(min(t1, 0.97)), 0.25)
        _lathe(p, [(r0, -0.3 if i == 0 else t0 * H), (r1, t1 * H)], n, "stone", 0.62 + 0.22 * ((i * 7) % 3) / 2)
    p.tube((0, 0, H - 0.1), (0, 0, H + 0.35), 0.52, 0.34, 5 if lod == 0 else 4, "stone", 0.85)  # the capstone
    c = math.cos(math.pi / n)
    yd = -(R + 0.07) * c - 0.03
    p.quad((-0.45, yd, 0.0), (0.45, yd, 0.0), (0.42, yd + 0.22, 1.45), (-0.42, yd + 0.22, 1.45), "char", 0.5)
    p.box((0, yd + 0.2, 1.55), (1.4, 0.5, 0.22), "stone", 0.88)  # the lintel
    if lod == 0:
        for k in range(7):
            a = 0.6 + k * 0.8
            p.stone((math.cos(a) * (R + 0.55), math.sin(a) * (R + 0.55), 0.1), (0.35, 0.28, 0.2), 8, "rock", rot=a, sink=0.1)


def house_adobe(p, lod):
    # A terraced earth house of the dry lands (the pueblos of the American Southwest, the mud-brick
    # villages of Iran, Yemen and the Atlas): sun-dried brick walls thick at the foot under flat
    # roofs of poles and earth, the poles' ends (vigas) standing out of the wall, an upper storey
    # set back with a ladder up to it, a domed bread oven by the door.
    w, d, h = 6.8, 5.4, 2.6
    _battered(p, w, d, h, 0.12, "daub")
    p.box((0, 0, h + 0.05), (w - 0.1, d - 0.1, 0.2), "thatch", 0.95)
    w2, d2, cx, cy = 3.8, 3.0, -0.9, 0.95
    _battered(p, w2, d2, h + 2.3, 0.08, "daub", cx, cy, z0=h - 0.1)
    p.box((cx, cy, h + 2.35), (w2 - 0.06, d2 - 0.06, 0.18), "thatch", 0.95)
    for sx, sy, L, W in ((0, -1, w - 0.24, 0.22), (1, 0, 0.22, d - 0.24)):  # the parapet round the lower roof's open part
        p.box((sx * (w / 2 - 0.23), sy * (d / 2 - 0.23), h + 0.32), (L, W, 0.38), "daub", 0.82)
    p.box((cx, cy, h + 2.62), (w2 - 0.1, d2 - 0.1, 0.36), "daub", 0.84)
    door(p, 1.2, -d / 2 - 0.02, 0.0, 1.0, 1.9, 0.0)
    p.box((1.2, -d / 2 - 0.05, 1.98), (1.3, 0.16, 0.14), "timber", 0.72)
    p.box((-1.6, -d / 2 - 0.02, 1.4), (0.6, 0.06, 0.45), "char", 0.7)
    p.box((cx, cy - d2 / 2 + 0.04, h + 1.25), (0.9, 0.06, 0.55), "char", 0.7)
    lx = w / 2 - 0.7
    for sx in (-0.32, 0.32):
        p.tube((lx + sx, -d / 2 - 0.9, -0.1), (lx + sx, -d / 2 + 0.05, h + 0.9), 0.05, 0.05, 3, "timber", 0.72, cap=False)
    if lod == 0:
        for x in (-2.8, -1.7, -0.6, 0.5, 1.6, 2.7):  # vigas
            p.tube((x, -d / 2 + 0.3, h - 0.18), (x, -d / 2 - 0.4, h - 0.2), 0.09, 0.09, 4, "timber", 0.72)
        for x in (-2.3, -1.4, -0.5, 0.4):
            p.tube((x, cy - d2 / 2 + 0.3, h + 2.12), (x, cy - d2 / 2 - 0.4, h + 2.1), 0.08, 0.08, 4, "timber", 0.72)
        for k in range(1, 6):
            t = k / 6
            p.box((lx, -d / 2 - 0.9 + 0.95 * t, -0.1 + (h + 1.0) * t), (0.72, 0.06, 0.06), "timber", 0.78)
        _lathe(p, [(0.78, -0.1), (0.75, 0.45), (0.52, 0.85), (0.0, 1.05)], 8, "daub", cx=-w / 2 - 1.0, cy=-1.2)  # the oven
        p.quad((-w / 2 - 1.0 - 0.22, -1.2 - 0.76, 0.0), (-w / 2 - 1.0 + 0.22, -1.2 - 0.76, 0.0),
               (-w / 2 - 1.0 + 0.16, -1.2 - 0.7, 0.4), (-w / 2 - 1.0 - 0.16, -1.2 - 0.7, 0.4), "char", 0.4)
        for x in (-2.0, 2.4):  # the roof's water spouts
            p.tube((x, -d / 2 + 0.3, h + 0.25), (x, -d / 2 - 0.55, h + 0.15), 0.07, 0.07, 3, "timber", 0.7)


def house_sahel(p, lod):
    # A town house in the Sudano-Sahelian way (the earth-built towns of the Niger bend and the
    # Hausa cities): thick earth walls whose front rises above the roof in a parapet of
    # buttresses ending in cone-topped pinnacles, palm-wood sticks (toron) left standing out of
    # the wall for each year's replastering, a door painted in the people's colours.
    w, d, h = 6.6, 5.2, 3.4
    _battered(p, w, d, h, 0.15, "daub")
    p.box((0, 0, h - 0.05), (w - 0.25, d - 0.25, 0.2), "thatch", 0.95)
    yf = -d / 2 + 0.2
    p.box((0, yf, h + 0.6), (w - 0.3, 0.36, 1.3), "daub", 0.88)  # the raised front
    for sx, sy, L, W in ((0, 1, w - 0.3, 0.26), (-1, 0, 0.26, d - 0.3), (1, 0, 0.26, d - 0.3)):
        p.box((sx * (w / 2 - 0.28), sy * (d / 2 - 0.28), h + 0.25), (L, W, 0.5), "daub", 0.8)
    xs = (-w / 2 + 0.2, -1.3, 1.3, w / 2 - 0.2)
    seg = 6 if lod == 0 else 4
    for x in xs:
        p.tube((x, -d / 2 - 0.12, -0.3), (x, yf - 0.1, h + 1.9), 0.42, 0.22, seg, "daub", _wall_shade(h + 2.0))
        p.tube((x, yf - 0.1, h + 1.85), (x, yf - 0.1, h + 2.55), 0.22, 0.03, seg, "daub", 0.95)
    for x in (-w / 2 + 0.3, w / 2 - 0.3):  # pinnacles at the back corners too
        p.tube((x, d / 2 - 0.3, h + 0.3), (x, d / 2 - 0.3, h + 1.15), 0.2, 0.03, seg, "daub", 0.9)
    door(p, 0.0, -d / 2 - 0.02, 0.0, 1.1, 2.1, 0.0)
    p.box((0, -d / 2 + 0.06, 1.12), (1.4, 0.3, 2.35), "paint", 0.88)
    p.box((0, -d / 2 - 0.1, 1.05), (0.95, 0.06, 2.0), "timber", 0.62)
    if lod == 0:
        for x in (-2.3, 2.3):
            p.box((x, -d / 2 + 0.06, 2.5), (0.5, 0.06, 0.6), "char", 0.7)
        for z in (1.6, 2.8, h + 0.75):  # toron
            for x in (-2.75, -1.9, -0.95, 0.95, 1.9, 2.75):
                y = -d / 2 + 0.15 * _clamp01((z + 0.3) / (h + 0.3)) + (0.2 if z > h else 0.0)
                p.tube((x, y + 0.1, z), (x, y - 0.5, z - 0.03), 0.04, 0.04, 3, "timber", 0.75, cap=False)
        for x in (-2.0, 2.0):
            p.tube((x, d / 2 - 0.3, h + 0.3), (x, d / 2 + 0.6, h + 0.2), 0.08, 0.08, 3, "soil", 0.7)


def house_windcatcher(p, lod):
    # A town house of the hot deserts in the Persian and Gulf way (Yazd and Kashan, the old
    # quarters of Dubai and Bahrain): plastered brick under a flat roof, a tall wind tower
    # (badgir) that catches the breeze above the roofs and sends it down into the rooms, and a
    # low dome over the cool room.
    w, d, h = 6.6, 5.8, 3.2
    p.prism(_rect(w, d), -0.3, h, "daub", _wall_shade(h), top=False)
    p.box((0, 0, h + 0.05), (w + 0.1, d + 0.1, 0.2), "thatch", 0.95)
    if lod == 0:
        for sx, sy, L, W in ((0, -1, w, 0.2), (0, 1, w, 0.2), (-1, 0, 0.2, d), (1, 0, 0.2, d)):
            p.box((sx * (w / 2 - 0.05), sy * (d / 2 - 0.05), h + 0.4), (L, W, 0.5), "daub", 0.84)
    else:
        p.prism(_rect(w - 0.1, d - 0.1), h, h + 0.65, "daub", 0.84, top=False)
    tx, ty, s, th = w / 2 - 1.05, d / 2 - 1.05, 1.5, h + 4.4
    p.box((tx, ty, (h + th) / 2), (s, s, th - h), "daub", lambda co: 0.6 + 0.4 * _clamp01((co.z - h) / (th - h)))
    p.box((tx, ty, th + 0.12), (s + 0.3, s + 0.3, 0.24), "daub", 0.95)
    slots = (-0.42, 0.0, 0.42) if lod == 0 else (0.0,)
    for k, (nx, ny) in enumerate(((0, -1), (1, 0), (0, 1), (-1, 0))):
        for o in slots:
            cx, cy = tx + nx * (s / 2 + 0.02) + ny * o, ty + ny * (s / 2 + 0.02) - nx * o
            p.box((cx, cy, th - 0.75), (0.24 if nx == 0 else 0.04, 0.04 if nx == 0 else 0.24, 1.1), "char", 0.5)
    _lathe(p, [(1.5, h + 0.15), (1.45, h + 0.6), (1.12, h + 1.3), (0.58, h + 1.75), (0.0, h + 1.9)], 10 if lod == 0 else 7,
           "daub", lambda co: 0.7 + 0.3 * _clamp01((co.z - h) / 1.9), cx=-1.3, cy=0.3)
    y = -d / 2 - 0.045
    p.quad((-0.55, y, 0.0), (0.55, y, 0.0), (0.55, y, 1.8), (-0.55, y, 1.8), "char", 0.5)
    p.tri((-0.55, y, 1.8), (0.55, y, 1.8), (0.0, y, 2.4), "char", 0.5)  # a pointed arch
    p.box((0, -d / 2 - 0.005, 1.25), (1.5, 0.04, 2.6), "paint", 0.86)
    if lod == 0:
        for x in (-2.2, 2.2):  # a screened window either side (mashrabiya)
            p.box((x, y - 0.05, 2.1), (0.9, 0.12, 1.0), "timber", 0.7)
            for k in range(3):
                p.box((x, y - 0.13, 1.75 + k * 0.33), (0.9, 0.04, 0.05), "char", 0.55)


def house_plank(p, lod):
    # A cedar plank house of the rainforest coast (the Haida, Tlingit, Kwakwaka'wakw and Coast
    # Salish of the Pacific Northwest): a wide, low gable of split planks on a post-and-beam
    # frame, its front facing the water and painted, a carved pole by the door telling the
    # family's descent.
    w, d, h = 8.4, 7.0, 2.4
    _walls(p, lod, w, d, h, "timber")
    z1 = h + 1.9
    for sy in (-1, 1):  # gable ends front and back
        y = sy * d / 2
        p.tri((-w / 2, y, h), (w / 2, y, h), (0, y, z1), "timber", 0.8, both=True)
    p.gable_roof(0, 0, d, w, h - 0.2, z1 + 0.05, "thatch", over=0.5, rot=math.pi / 2)
    y = -d / 2 - 0.03
    p.quad((-3.3, y, 0.3), (3.3, y, 0.3), (3.3, y, h - 0.1), (-3.3, y, h - 0.1), "paint", 0.9)
    p.tri((-3.0, y, h + 0.05), (3.0, y, h + 0.05), (0.0, y, z1 - 0.3), "paint", 0.9)
    p.quad((-0.5, y - 0.01, 0.0), (0.5, y - 0.01, 0.0), (0.5, y - 0.01, 1.7), (-0.5, y - 0.01, 1.7), "char", 0.5)
    px, py = -2.0, -d / 2 - 0.7
    p.tube((px, py, -0.3), (px, py, 8.2), 0.38, 0.3, 6 if lod == 0 else 4, "timber", 0.75)
    if lod == 0:
        # The painted front: dark formline bands framing two rounded eyes in the accent colour.
        for x in (-2.3, 2.3):
            p.box((x, y - 0.02, 1.4), (1.3, 0.04, 0.8), "char", 0.6)
            p.box((x, y - 0.04, 1.4), (0.8, 0.04, 0.45), "cloth", 0.9)
        p.box((0, y - 0.02, 2.05), (5.6, 0.04, 0.16), "char", 0.6)
        for x in (-2.5, 2.5):
            p.box((x, y - 0.02, h + 0.5), (0.9, 0.04, 0.3), "char", 0.6)
        # The pole's figures, one above another, and the wings at its top.
        for k, (z, r, slot) in enumerate(((1.6, 0.48, "paint"), (3.2, 0.44, "char"), (4.7, 0.46, "cloth"), (6.2, 0.4, "paint"))):
            p.tube((px, py, z - 0.55), (px, py, z + 0.55), r, r * 0.9, 6, "timber", 0.8)
            p.box((px, py - r + 0.02, z + 0.15), (r * 1.2, 0.1, 0.22), slot, 0.85)
            p.box((px, py - r + 0.04, z - 0.25), (r * 0.9, 0.1, 0.14), "char", 0.6)
        p.box((px, py, 7.9), (1.9, 0.18, 0.4), "paint", 0.88)
        for z in (0.7, 1.4):  # plank seams along the sides
            for sx in (-1, 1):
                p.box((sx * (w / 2 + 0.02), 0, z), (0.04, d, 0.06), "bark", 0.55)
        p.box((0, 0.5, z1 + 0.15), (1.4, 1.0, 0.3), "timber", 0.6)  # the smoke hole's cover


def _swept_roof(p, lod, hw, hd, z0, z1, lift, ridge_in, slot="thatch"):
    # A hipped roof whose corners sweep up by `lift` over eaves that sag to the middle of each
    # side, as East Asian roofs do; the ridge runs along x, `ridge_in` short of the ends.
    rx = hw - ridge_in
    C = lambda sx, sy: (sx * hw, sy * hd, z0 + lift)
    M = lambda sx, sy: (sx * hw * (1 if sy == 0 else 0), sy * hd, z0)
    R0, R1 = (-rx, 0, z1), (rx, 0, z1)
    tris = [
        (C(-1, -1), M(0, -1), R0), (M(0, -1), C(1, -1), R1), (M(0, -1), R1, R0),
        (C(1, 1), M(0, 1), R1), (M(0, 1), C(-1, 1), R0), (M(0, 1), R0, R1),
        (C(1, -1), M(1, 0), R1), (M(1, 0), C(1, 1), R1),
        (C(-1, 1), M(-1, 0), R0), (M(-1, 0), C(-1, -1), R0),
    ]
    for i, (a, b, c) in enumerate(tris):
        p.tri(a, b, c, slot, (1.0, 0.95, 0.97, 0.86, 0.82, 0.84, 0.92, 0.9, 0.9, 0.92)[i])
        p.tri(c, b, a, slot, 0.35)
    p.tube((-rx - 0.2, 0, z1 + 0.06), (rx + 0.2, 0, z1 + 0.06), 0.16, 0.16, 4 if lod == 0 else 3, "char", 0.7, cap=False)
    for sx in (-1, 1):
        p.tube((sx * (rx + 0.1), 0, z1), (sx * (rx + 0.55), 0, z1 + 0.6), 0.14, 0.06, 4 if lod == 0 else 3, "char", 0.75)
    return z1


def house_upswept(p, lod):
    # A timber house in the East Asian way (the hanok of Korea, the minka of Japan, the halls of
    # Chinese villages): a frame of posts and beams on a raised stone plinth, plastered walls
    # between, deep eaves on a roof whose corners sweep up, a veranda along the front.
    w, d, h, base = 7.0, 5.0, 2.6, 0.6
    p.prism(_rect(w + 1.4, d + 1.4), -0.4, base, "stone", 0.74)
    p.prism(_rect(w, d), base - 0.1, base + h, "daub", lambda co: 0.6 + 0.4 * _clamp01((co.z - base) / h), top=False)
    p.box((0, -d / 2 - 0.65, base + 0.12), (w, 1.3, 0.18), "timber", 0.82)  # the veranda's boards
    zt = base + h
    posts = [(x, -d / 2 - 1.2) for x in (-w / 2, -w / 6, w / 6, w / 2)]
    if lod == 0:
        posts += [(sx * w / 2, sy * d / 2) for sx in (-1, 1) for sy in (-1, 1)] + [(x, -d / 2) for x in (-w / 6, w / 6)]
    for x, y in posts:
        p.box((x, y, (base + zt) / 2), (0.24, 0.24, zt - base + 0.1), "timber", 0.62)
    p.box((0, -d / 2 - 1.2, zt - 0.1), (w + 0.2, 0.22, 0.26), "timber", 0.6)
    _swept_roof(p, lod, w / 2 + 1.2, d / 2 + 1.5, zt - 0.05, zt + 2.6, 0.6, 2.2)
    _door_at(p, 0.0, -d / 2 - 0.05, base, 1.5, 1.9)
    p.box((0, -d / 2 - 1.55, 0.2), (1.6, 0.6, 0.4), "stone", 0.8)  # the step up
    if lod == 0:
        p.box((0, -d / 2 - 0.005, base + 1.0), (1.8, 0.04, 2.1), "paint", 0.85)
        for x in (-2.4, 2.4):
            p.box((x, -d / 2 - 0.02, base + 1.4), (1.3, 0.05, 1.0), "cloth", 0.88)  # paper screens in the windows
            for k in range(3):
                p.box((x - 0.4 + k * 0.4, -d / 2 - 0.05, base + 1.4), (0.05, 0.04, 1.0), "timber", 0.6)
        p.blob((w / 2 + 1.4, 1.2, 0.5), 0.55, 1, "soil", squash=1.1, rough=0.06, smooth=False)  # a storage jar
        p.blob((w / 2 + 1.5, 0.1, 0.42), 0.45, 1, "soil", squash=1.1, rough=0.06, smooth=False)


def house_saddle(p, lod):
    # A house of the island forests under a saddle roof (the tongkonan of the Toraja, the rumah
    # gadang of the Minangkabau, the Batak houses of Sumatra): raised on posts, its walls carved
    # and painted, the roof sweeping up at both ends into high gables that jut out and up.
    w, d, fz, h = 6.0, 3.8, 1.9, 1.9
    posts = [(x, y) for x in (-w / 2 + 0.2, 0.0, w / 2 - 0.2) for y in (-d / 2 + 0.2, d / 2 - 0.2)]
    if lod:
        posts = [q for q in posts if q[0] != 0.0]
    for x, y in posts:
        p.tube((x, y, -0.4), (x, y, fz), 0.16, 0.14, 4 if lod == 0 else 3, "timber", lambda co: 0.45 + 0.35 * _clamp01(co.z / fz),
               cap=False)
    p.box((0, 0, fz), (w + 0.4, d + 0.4, 0.24), "timber", 0.78)
    p.prism(_rect(w, d), fz, fz + h, "timber", lambda co: 0.55 + 0.45 * _clamp01((co.z - fz) / h), top=False)
    X, Y = 4.8, d / 2 + 0.9
    ze, zr = fz + h - 0.15, fz + h + 2.2
    ridge = _saddle(p, lod, X, Y, ze, zr, 1.4, 2.4)
    for sx in (-1, 1):
        x = sx * w / 2
        p.tri((x, -d / 2, fz + h), (x, d / 2, fz + h), (x, 0, ridge(x) - 0.1), "paint", 0.85, both=True)
        xe = sx * (X - 0.7)
        p.tube((xe, 0, -0.4), (xe, 0, ridge(xe) - 0.05), 0.15, 0.13, 4 if lod == 0 else 3, "timber", 0.7, cap=False)
    yf = -d / 2 - 0.03
    _door_at(p, 0.0, yf, fz + 0.15, 0.9, 1.4)
    for sx in (-0.3, 0.3):
        p.tube((sx, -d / 2 - 1.9, -0.1), (sx, -d / 2 - 0.25, fz + 0.1), 0.05, 0.05, 3, "timber", 0.72, cap=False)
    if lod == 0:
        # The carved and painted front: panels in the people's colours, dark roundels between.
        for x in (-2.2, -1.1, 1.1, 2.2):
            p.box((x, yf - 0.01, fz + h * 0.55), (0.9, 0.05, h * 0.7), "paint", 0.88)
            p.box((x, yf - 0.03, fz + h * 0.55), (0.4, 0.05, 0.4), "char", 0.6)
            p.box((x, yf - 0.03, fz + h * 0.55), (0.18, 0.06, 0.18), "cloth", 0.9)
        p.box((0, yf - 0.02, fz + 0.12), (w, 0.06, 0.2), "char", 0.6)
        for k in range(1, 5):
            t = k / 5
            p.box((0, -d / 2 - 1.9 + 1.65 * t, -0.1 + (fz + 0.2) * t), (0.65, 0.07, 0.07), "timber", 0.8)


def house_maloca(p, lod):
    # A great communal house of the Amazon forest (the maloca of the Tukano, Witoto and their
    # neighbours): one roof of palm thatch sweeping almost to the ground over a long plan, rounded
    # at the back, a low wall of staves under it, the gable front painted, the door in it.
    hx, y0, y1 = 4.0, -6.0, 2.0   # half width; the straight run from the front (y0) to the apse's centre (y1)
    z0, z1 = 0.9, 7.0
    n_apse = 7 if lod == 0 else 4
    wall = [(-hx + 0.4, y0 + 0.3), (hx - 0.4, y0 + 0.3)] + \
           [(math.cos(i * math.pi / n_apse) * (hx - 0.4), y1 + math.sin(i * math.pi / n_apse) * (hx - 0.4)) for i in range(n_apse + 1)]
    p.prism(wall, -0.3, z0 + 0.1, "timber", 0.55, top=False)
    E = hx + 0.35
    yf = y0 - 0.6
    p.quad((-E, y1, z0), (-E, yf, z0), (0, yf, z1), (0, y1, z1), "thatch", 0.92)
    p.quad((E, yf, z0), (E, y1, z0), (0, y1, z1), (0, yf, z1), "thatch", 1.0)
    p.quad((0, yf, z1), (-E, yf, z0), (-E, y1, z0), (0, y1, z1), "thatch", 0.35)
    p.quad((0, y1, z1), (E, y1, z0), (E, yf, z0), (0, yf, z1), "thatch", 0.35)
    for i in range(n_apse):
        a0, a1 = i * math.pi / n_apse, (i + 1) * math.pi / n_apse
        A = (math.cos(a0) * E, y1 + math.sin(a0) * E, z0)
        B = (math.cos(a1) * E, y1 + math.sin(a1) * E, z0)
        p.tri(A, B, (0, y1, z1), "thatch", 0.97 if i % 2 else 0.9)
        p.tri(B, A, (0, y1, z1), "thatch", 0.35)
    # The front: a gable wall a little inside the roof's edge, painted, the door in it.
    yg = y0 + 0.25
    zg = lambda x: z0 + (z1 - z0) * (1 - abs(x) / E) - 0.25
    _poly(p, [(-hx + 0.4, yg, -0.3), (hx - 0.4, yg, -0.3), (hx - 0.4, yg, zg(hx - 0.4)), (0, yg, zg(0)), (-hx + 0.4, yg, zg(-hx + 0.4))],
          "paint", 0.86)
    p.quad((-0.6, yg - 0.03, 0.0), (0.6, yg - 0.03, 0.0), (0.6, yg - 0.03, 1.9), (-0.6, yg - 0.03, 1.9), "char", 0.45)
    if lod == 0:
        # Its painting: dark bands and diamonds in the accent colour climbing the gable.
        for k, z in enumerate((2.4, 3.5, 4.6)):
            half = 2.6 - k * 0.75
            p.box((0, yg - 0.03, z), (2 * half, 0.04, 0.16), "char", 0.6)
            for x in ((-half * 0.5, half * 0.5) if k < 2 else (0.0,)):
                p.box((x, yg - 0.05, z + 0.42), (0.42, 0.04, 0.42), "cloth", 0.9, tilt=(math.pi / 4, 'Y'))
        for sx in (-1.3, 1.3):
            p.box((sx, yg - 0.03, 0.95), (0.22, 0.04, 1.9), "char", 0.6)
        p.box((0, (yf + y1) / 2, z1 + 0.1), (0.7, y1 - yf, 0.3), "thatch", 0.7)  # the ridge cap


def house_fieldstone(p, lod):
    # A fieldstone house of the high, treeless valleys (the Andean highlands of the Quechua and
    # Aymara; the stone villages of Ladakh and the Pamirs share its sense): drystone walls
    # leaning in, stone gable ends with pegs to tie the thatch to, a steep roof of bunch grass,
    # a door and niches narrower at the top than the foot, a walled yard for the herd.
    w, d, h, ins = 6.0, 4.4, 2.3, 0.18
    _battered(p, w, d, h, ins, "stone")
    zr = h + 2.6
    for sx in (-1, 1):
        x = sx * (w / 2 - ins)
        p.tri((x, -(d / 2 - ins), h), (x, d / 2 - ins, h), (x, 0, zr), "stone", 0.78, both=True)
    hx, hd = w / 2 - ins - 0.05, d / 2 + 0.5
    p.quad((-hx, -hd, h - 0.25), (hx, -hd, h - 0.25), (hx, 0, zr + 0.1), (-hx, 0, zr + 0.1), "thatch", 1.0)
    p.quad((hx, hd, h - 0.25), (-hx, hd, h - 0.25), (-hx, 0, zr + 0.1), (hx, 0, zr + 0.1), "thatch", 0.9)
    p.quad((-hx, 0, zr + 0.1), (hx, 0, zr + 0.1), (hx, -hd, h - 0.25), (-hx, -hd, h - 0.25), "thatch", 0.35)
    p.quad((hx, 0, zr + 0.1), (-hx, 0, zr + 0.1), (-hx, hd, h - 0.25), (hx, hd, h - 0.25), "thatch", 0.35)
    yw = lambda z: -(d / 2) + ins * _clamp01((z + 0.3) / (h + 0.3)) - 0.03
    p.quad((-0.55, yw(0.0), 0.0), (0.55, yw(0.0), 0.0), (0.4, yw(1.75), 1.75), (-0.4, yw(1.75), 1.75), "char", 0.5)
    p.box((0, yw(1.85) + 0.05, 1.86), (1.3, 0.4, 0.22), "stone", 0.88)  # the lintel
    if lod == 0:
        for x in (-1.9, 1.9):  # niches
            p.quad((x - 0.3, yw(0.9), 0.9), (x + 0.3, yw(0.9), 0.9), (x + 0.2, yw(1.6), 1.6), (x - 0.2, yw(1.6), 1.6), "char", 0.55)
        for sx in (-1, 1):  # pegs on the gables, and the thatch's rope ties
            x = sx * (w / 2 - ins + 0.15)
            for y, z in ((-0.9, h + 0.9), (0.9, h + 0.9), (0.0, h + 1.8)):
                p.box((x, y, z), (0.4, 0.14, 0.14), "stone", 0.8)
        p.tube((-hx, 0, zr + 0.18), (hx, 0, zr + 0.18), 0.2, 0.2, 5, "thatch", 0.75)
        # The yard: a drystone wall round a pen beside the house.
        for cx, cy, L, W in ((w / 2 + 2.4, -1.2, 0.4, 4.6), (w / 2 + 1.3, -3.4, 2.6, 0.4), (w / 2 + 1.3, 1.0, 2.6, 0.4)):
            p.box((cx, cy, 0.35), (L, W, 1.0), "stone", 0.7)


def granary_mud_hat(p, lod):
    # Earth granaries under hats of thatch, as the Dogon, Mossi and many savanna peoples keep
    # their millet: a tall square bin and a round one on footings of flat stone, each capped by a
    # cone of thatch that lifts off, a hatch high up reached by a notched log.
    n = 10 if lod == 0 else 7
    for cx, cy, r, H, square in ((-0.95, 0.3, 1.15, 3.0, True), (1.65, -0.55, 0.95, 2.4, False)):
        p.prism(_at(_ring(r + 0.25, 8 if lod == 0 else 6), cx, cy), -0.3, 0.45, "stone", 0.72)
        if square:
            _battered(p, 2 * r, 2 * r, H, 0.15, "daub", cx, cy, z0=0.45)
        else:
            _lathe(p, [(r, 0.45), (r * 1.1, 0.45 + (H - 0.45) * 0.5), (r * 0.88, H)], n, "daub", cx=cx, cy=cy)
        _cone(p, r * 1.5, H - 0.25, H + 1.7, n, cx=cx, cy=cy, under=lod == 0)
        p.tube((cx, cy, H + 1.55), (cx, cy, H + 2.05), 0.13, 0.03, 3, "thatch", 0.7)
        yd = cy - r + 0.08 if square else cy - r * 1.05 - 0.02
        p.quad((cx - 0.3, yd, H - 1.0), (cx + 0.3, yd, H - 1.0), (cx + 0.3, yd, H - 0.45), (cx - 0.3, yd, H - 0.45), "char", 0.5)
    p.tube((-0.95, -1.8, -0.1), (-0.95, -0.9, 2.2), 0.13, 0.11, 4 if lod == 0 else 3, "timber", 0.72)  # the notched log
    if lod == 0:
        for k in range(4):
            t = (k + 0.5) / 4
            p.box((-0.95, -1.8 + 0.9 * t - 0.12, -0.1 + 2.3 * t), (0.3, 0.12, 0.08), "timber", 0.85)


def granary_rice_barn(p, lod):
    # A raised rice barn of the island and mainland forests of Southeast Asia (the lumbung of
    # Indonesia, the alang of the Toraja): a small store high on posts above the damp, each post
    # under a wooden disc no rat can pass, its walls flaring out under a deep curved roof.
    w, d, fz, h = 2.6, 2.0, 1.9, 1.5
    legs = [(sx * (w / 2 - 0.1), sy * (d / 2 - 0.1)) for sx in (-1, 1) for sy in (-1, 1)]
    for x, y in legs:
        p.tube((x, y, -0.4), (x, y, fz), 0.13, 0.12, 4 if lod == 0 else 3, "timber", lambda co: 0.45 + 0.35 * _clamp01(co.z / fz),
               cap=False)
        p.tube((x, y, 1.35), (x, y, 1.45), 0.42, 0.42, 6 if lod == 0 else 4, "timber", 0.8)
    p.box((0, 0, fz), (w + 0.3, d + 0.3, 0.18), "timber", 0.78)
    _battered(p, w, d, fz + h, -0.38, "timber", z0=fz)
    _saddle(p, lod, 2.6, d / 2 + 0.9, fz + h - 0.1, fz + h + 1.9, 0.6, 1.0)
    for sx in (-1, 1):
        x = sx * (w / 2 + 0.38)
        p.tri((x, -(d / 2 + 0.38), fz + h), (x, d / 2 + 0.38, fz + h), (x, 0, fz + h + 1.7), "paint", 0.85, both=True)
    yw = lambda z: -(d / 2 + 0.38 * (z - fz) / h) - 0.03
    p.quad((-0.35, yw(fz + 0.4), fz + 0.4), (0.35, yw(fz + 0.4), fz + 0.4), (0.35, yw(fz + 1.2), fz + 1.2),
           (-0.35, yw(fz + 1.2), fz + 1.2), "char", 0.5)
    if lod == 0:
        for sx in (-0.25, 0.25):
            p.tube((sx, -d / 2 - 1.5, -0.1), (sx, -d / 2 - 0.2, fz + 0.1), 0.04, 0.04, 3, "timber", 0.72, cap=False)
        for k in range(1, 4):
            t = k / 4
            p.box((0, -d / 2 - 1.5 + 1.3 * t, -0.1 + (fz + 0.2) * t), (0.55, 0.06, 0.06), "timber", 0.8)
        p.box((-1.4, -2.2, 0.35), (1.1, 0.8, 0.7), "grain", 0.85, rot_z=0.3)  # sheaves waiting to go up


def boat_dhow(p, lod):
    # A dhow, 12 m (the plank ships of the Indian Ocean, from the Gulf and Oman to the Swahili
    # coast and Gujarat): a long raked stem, a raised stern deck with its rudder, a mast raked
    # forward and a long lateen yard, the sail furled along it.
    seg = 12 if lod == 0 else 6
    hull(p, 12.0, 3.4, 1.4, seg, rise=0.9)
    p.box((0, 0.3, 1.25), (2.0, 8.0, 0.1), "timber", 0.8)
    p.box((0, -4.0, 1.85), (1.8, 2.6, 1.0), "timber", 0.82)
    p.box((0, -4.0, 2.48), (1.9, 2.7, 0.26), "paint", 0.86)
    p.tube((0, 5.6, 1.4), (0, 7.4, 2.8), 0.14, 0.09, 4 if lod == 0 else 3, "timber", 0.8)  # the stem
    p.tube((0, 1.4, 1.2), (0, 2.5, 9.6), 0.18, 0.11, 6 if lod == 0 else 4, "bark", 0.8)  # the mast
    p.tube((0.2, 7.0, 3.0), (0.2, -5.0, 11.4), 0.1, 0.07, 4 if lod == 0 else 3, "bark", 0.8)  # the yard
    p.tube((0.35, 5.6, 4.0), (0.35, -3.6, 10.4), 0.3, 0.2, 6 if lod == 0 else 4, "cloth", 0.84)  # the furled sail
    p.box((0, -6.05, 0.9), (0.16, 0.9, 2.2), "timber", 0.7)  # the rudder
    if lod == 0:
        for k in range(3):
            p.box((-0.7 + k * 0.7, 1.8 + (k % 2) * 0.9, 1.6), (0.6, 0.8, 0.7), "rope" if k % 2 else "grain", 0.8)
        for sx in (-1, 1):
            p.tube((sx * 1.6, -1.0, 1.4), (0, 2.4, 9.2), 0.03, 0.03, 3, "rope", 0.85, cap=False)
        p.tube((0, 7.3, 2.6), (0.6, 11.5, 0.1), 0.05, 0.05, 3, "rope", 0.85)


def boat_junk(p, lod):
    # A junk, 13 m (the seagoing ships of the China seas and their kin in Vietnam): a flat-floored
    # hull with a high square stern, a deckhouse aft, a mast with its battened sail half lowered,
    # and an eye painted at the bow to see the way.
    seg = 12 if lod == 0 else 6
    hull(p, 13.0, 4.0, 1.5, seg, rise=1.0)
    p.box((0, 0.5, 1.35), (2.6, 7.0, 0.1), "timber", 0.8)
    p.box((0, -5.6, 2.2), (1.8, 0.4, 2.2), "timber", 0.74)  # the transom
    p.box((0, -4.0, 2.15), (2.4, 3.0, 1.6), "timber", 0.82)  # the deckhouse
    p.gable_roof(0, -4.0, 3.0, 2.4, 2.9, 3.7, "thatch", over=0.25, rot=math.pi / 2)
    p.tube((0, 1.6, 1.3), (0, 1.6, 11.0), 0.2, 0.12, 6 if lod == 0 else 4, "bark", 0.8)
    sail = [(0.22, -1.6, 4.0), (0.22, 4.3, 4.0), (0.22, 4.0, 8.4), (0.22, -0.8, 9.0)]
    p.quad(*sail, "cloth", 0.88, both=True)
    p.box((0, 1.4, 3.6), (0.5, 6.0, 0.7), "cloth", 0.75)  # the lowered folds on the boom
    p.box((0, -6.1, 1.4), (0.2, 1.1, 2.6), "timber", 0.7)  # the rudder
    if lod == 0:
        for k in range(5):  # battens across the sail
            t = (k + 0.5) / 5
            z = 4.0 + t * 4.8
            p.box((0.26, 1.35 + 0.1 * t, z), (0.06, 5.9 - 1.0 * t, 0.08), "bark", 0.6)
        for sx in (-1, 1):  # the eyes
            x = sx * 0.98
            p.box((x, 5.0, 1.55), (0.1, 0.7, 0.42), "paint", 0.92)
            p.box((x + sx * 0.04, 5.05, 1.55), (0.1, 0.26, 0.26), "char", 0.5)
        p.box((0, -5.6, 3.45), (1.8, 0.42, 0.3), "paint", 0.86)
        p.tube((0, 6.6, 1.9), (0.5, 10.5, 0.1), 0.05, 0.05, 3, "rope", 0.85)


def boat_kayak(p, lod):
    # A skin kayak, 5.6 m (the qajaq of the Inuit, Aleut and Yupik): a light frame sewn into hide
    # and decked over, one round cockpit, a double paddle and a harpoon laid on the deck.
    seg = 10 if lod == 0 else 5
    L = 5.6
    rings = []
    for i in range(1, seg):
        t = i / seg
        y = (t - 0.5) * L
        s = math.sin(math.pi * t) ** 0.6
        bw, top, mid = 0.32 * s, 0.28 + 0.12 * s + 0.12 * abs(2 * t - 1) ** 3, 0.18
        sec = [(-bw, mid), (-bw * 0.5, 0.02), (bw * 0.5, 0.02), (bw, mid), (bw * 0.6, top), (-bw * 0.6, top)]
        rings.append([p.bm.verts.new((x, y, z)) for x, z in sec])
    stern = p.bm.verts.new((0, -L / 2, 0.42))
    bow = p.bm.verts.new((0, L / 2, 0.48))
    faces = []
    m = 6
    for k in range(m):
        faces.append(p.bm.faces.new((stern, rings[0][k], rings[0][(k + 1) % m])))
        faces.append(p.bm.faces.new((rings[-1][k], bow, rings[-1][(k + 1) % m])))
    for a, b in zip(rings, rings[1:]):
        for k in range(m):
            faces.append(p.bm.faces.new((a[k], b[k], b[(k + 1) % m], a[(k + 1) % m])))
    p.paint(faces, "rope", lambda co: 0.55 + 0.45 * _clamp01(co.z / 0.4))
    p.tube((0, -0.4, 0.36), (0, -0.4, 0.46), 0.3, 0.3, 8 if lod == 0 else 5, "timber", 0.8, cap=False)
    p.prism(_at(_ring(0.27, 8 if lod == 0 else 5), 0, -0.4), 0.3, 0.42, "char", 0.3)
    if lod == 0:
        p.tube((-1.1, 0.4, 0.46), (1.1, 0.5, 0.46), 0.025, 0.025, 3, "timber", 0.85)  # the paddle
        for sx in (-1, 1):
            p.box((sx * 1.2, 0.45 + sx * 0.05, 0.46), (0.5, 0.12, 0.02), "timber", 0.85)
        p.tube((0.12, 0.9, 0.42), (0.1, 2.5, 0.5), 0.02, 0.02, 3, "bark", 0.8)  # the harpoon on the foredeck
        p.box((0, 1.6, 0.44), (0.4, 0.04, 0.03), "rope", 0.7)
        p.box((0, -1.4, 0.4), (0.4, 0.04, 0.03), "rope", 0.7)


# --- Otherworlds: growths, stones and buildings for planets unlike Earth ------------------
#
# Planets with other gravity, air or warmth, or a sun that never moves, grow and build
# otherwise; game/scripts/otherworld.gd picks these by the planet's traits. They keep the
# game's materials and palette slots, so they belong to the same world, but take shapes no
# Earth forest, stone or people would: needle trees and stones balanced on their points on
# light worlds, cushions and sunken homes on heavy ones, caps and spheres in thick air, crystal
# and pipes where the air is thin, shells and vent mounds in the heat, ribs and spirals in the
# cold, hoops and wedges turned to a sun that stands still.

AGE_K = (0.45, 1.0, 1.25)   # young, mature, old: the share of a grown tree's size


def _octa(p, c, rx, rz, slot, top=0.9, bottom=0.5, turn=0.0, n=4):
    # A far lump: a double n-sided pyramid (2n faces).
    c = Vector(c)
    ring = [c + Vector((math.cos(turn + k * math.tau / n) * rx, math.sin(turn + k * math.tau / n) * rx, 0)) for k in range(n)]
    for k in range(n):
        a, b = ring[k], ring[(k + 1) % n]
        p.tri(a, b, c + Vector((0, 0, rz)), slot, top)
        p.tri(b, a, c - Vector((0, 0, rz)), slot, bottom)


def _disc_card(p, c, r, n, slot, shade=0.9, turn=0.0):
    # A flat up-facing polygon (a far plate of leaf).
    _poly(p, [(c[0] + math.cos(turn + k * math.tau / n) * r, c[1] + math.sin(turn + k * math.tau / n) * r, c[2]) for k in range(n)],
          slot, shade)


def _bezier(p0, p1, p2, t):
    p0, p1, p2 = Vector(p0), Vector(p1), Vector(p2)
    return p0 * (1 - t) ** 2 + p1 * 2 * t * (1 - t) + p2 * t * t


def _path_tube(p, pts, r0, r1, seg, slot, shade=1.0, sway=0.0):
    # Tubes along a polyline, tapering from r0 to r1.
    n = len(pts) - 1
    for i in range(n):
        p.tube(pts[i], pts[i + 1], r0 + (r1 - r0) * i / n, r0 + (r1 - r0) * (i + 1) / n, seg, slot, shade, sway, cap=False)


def spire(p, lod, age):
    # A needle tree for light gravity: a trunk far too thin to stand on Earth, rising to plates of
    # leaf stacked up it, each smaller than the one below.
    k = AGE_K[age]
    rng = p.plan(age)
    H, TR = 26.0 * k, 0.32 * k
    n = (2, 4, 5)[age]
    top = Vector((rng.uniform(-0.6, 0.6) * k, rng.uniform(-0.6, 0.6) * k, H))
    plates = []
    for i in range(n):
        f = i / max(n - 1, 1)
        plates.append((top * (0.42 + 0.56 * f), 4.6 * k * (1.0 - 0.6 * f) * rng.uniform(0.85, 1.1), "leaf2" if i % 2 else "leaf"))
    if lod == 2:
        p.tube((0, 0, 0), top, TR, TR * 0.4, 3, "bark", 0.6, cap=False)
        for c, r, slot in (plates[0], plates[-1]):
            _disc_card(p, c + Vector((0, 0, 0.12 * k)), r, 6, slot, 0.9)
        return
    p.tube((0, 0, -0.3), top, TR, TR * 0.35, 6 if lod == 0 else 4, "bark", lambda co: 0.5 + 0.4 * _clamp01(co.z / H), cap=False)
    seg = 10 if lod == 0 else 6
    for c, r, slot in plates:
        z = c.z
        p.tube(c - Vector((0, 0, 0.13 * k)), c + Vector((0, 0, 0.13 * k)), r * 0.94, r, seg, slot,
               lambda co, z=z: 0.95 if co.z > z else 0.5, sway=0.3)


def bladder(p, lod, age):
    # Bladders of gas held up on thin, wavering stalks: a growth that floats its leaves in thick air
    # or light gravity instead of holding them out on branches.
    k = AGE_K[age]
    rng = p.plan(age)
    n = (2, 4, 5)[age]
    heads = []
    for i in range(n):
        a = rng.uniform(0, math.tau)
        a = i * math.tau / n + rng.uniform(-0.4, 0.4)
        d = rng.uniform(1.6, 3.2) * k
        h = rng.uniform(6.0, 11.0) * k
        R = rng.uniform(1.3, 2.3) * k
        foot = Vector((math.cos(a) * d * 0.25, math.sin(a) * d * 0.25, -0.2))
        tip = Vector((math.cos(a) * d, math.sin(a) * d, h))
        mid = (foot + tip) * 0.5 + Vector((-math.sin(a), math.cos(a), 0)) * rng.uniform(-0.8, 0.8) * k
        heads.append((foot, mid, tip, R, "cloth" if i % 2 == 0 else "grain"))
    heads.sort(key=lambda e: -e[3])
    if lod == 2:
        foot, mid, tip, R, slot = heads[0]
        p.tube(foot, tip, 0.2 * k, 0.1 * k, 3, "moss", 0.65, cap=False)
        _octa(p, tip + Vector((0, 0, R * 0.9)), R * 1.15, R * 1.2, slot, 0.92, 0.55)
        return
    if lod == 1:
        heads = heads[:3]
    for foot, mid, tip, R, slot in heads:
        seg = 4 if lod == 0 else 3
        p.tube(foot, mid, 0.15 * k, 0.11 * k, seg, "moss", 0.6, cap=False)
        p.tube(mid, tip, 0.11 * k, 0.08 * k, seg, "moss", 0.7, sway=0.3, cap=False)
        c = tip + Vector((0, 0, R * 0.9))
        p.blob(c, R, 1, slot, squash=1.2, rough=0.08, shade=lambda co, c=c, R=R: 0.6 + 0.4 * _clamp01((co.z - c.z + R) / (2 * R)),
               sway=0.4)
        if lod == 0:
            p.tube(tip - Vector((0, 0, 0.1)), tip + Vector((0, 0, 0.45 * k)), 0.12 * k, R * 0.45, 6, "leaf2", 0.75, sway=0.3)


def cushion(p, lod, age):
    # A heavy-world tree: a short bole as wide as it is tall on splayed roots, its crown pressed flat
    # into a broad cushion close to the ground.
    k = AGE_K[age]
    rng = p.plan(age)
    turn = rng.uniform(0, math.tau)
    H, R, rz, TR = 2.6 * k + 0.4, 5.5 * k, 1.4 * k, 0.9 * k
    if lod == 2:
        p.tube((0, 0, 0), (0, 0, H), TR, TR * 0.8, 3, "bark", 0.55, cap=False)
        _card_crown(p, 5, R, H + rz * 0.35, H + rz * 1.3, H - rz * 0.2, turn, wobble=0.08, under=0.4)
        return
    p.tube((0, 0, -0.3), (0, 0, H + 0.2), TR, TR * 0.8, 7 if lod == 0 else 5, "bark", lambda co: 0.45 + 0.35 * _clamp01(co.z / H), cap=False)
    if lod == 0:
        for j in range(5):
            a = turn + j * math.tau / 5
            p.tube((math.cos(a) * TR * 0.4, math.sin(a) * TR * 0.4, H * 0.45), (math.cos(a) * TR * 2.8, math.sin(a) * TR * 2.8, -0.25),
                   TR * 0.38, TR * 0.12, 4, "bark", 0.5, cap=False)
    cz = H + rz * 0.55
    p.blob((0, 0, cz), R, 2 if lod == 0 else 1, "leaf", squash=rz / R, rough=0.14, shade=_crown_shade(cz, rz, Vector((0, 0, cz)), R, rz / R),
           sway=0.2)
    if lod == 0:
        for j in range(3):
            a = turn + 1.0 + j * 2.1
            c = Vector((math.cos(a) * R * 0.45, math.sin(a) * R * 0.45, cz + rz * 0.6))
            p.blob(c, R * 0.36, 1, "leaf2", squash=0.45, rough=0.2, shade=0.9, sway=0.25)


def creeper(p, lod, age):
    # A tree that never rises: on a heavy world its limbs crawl out over the ground from a low hump,
    # arching up and down again, each tip lifting a mat of leaf.
    k = AGE_K[age]
    rng = p.plan(age)
    turn = rng.uniform(0, math.tau)
    n = (4, 6, 7)[age]
    R = 6.5 * k
    if lod == 2:
        _card_crown(p, 6, R * 0.85, 0.9 * k + 0.2, 2.0 * k + 0.4, 0.0, turn, wobble=0.2, under=0.4)
        return
    p.blob((0, 0, 0.2), 1.3 * k + 0.3, 1, "bark", squash=0.6, rough=0.2, shade=0.55)
    steps = 3 if lod == 0 else 2
    for j in range(n if lod == 0 else min(n, 4)):
        a = turn + j * math.tau / n + rng.uniform(-0.2, 0.2)
        reach = R * rng.uniform(0.75, 1.05)
        p0 = (math.cos(a) * 0.5 * k, math.sin(a) * 0.5 * k, 0.6 * k)
        p1 = (math.cos(a) * reach * 0.5, math.sin(a) * reach * 0.5, 2.2 * k)
        p2 = (math.cos(a) * reach, math.sin(a) * reach, 0.1)
        pts = [_bezier(p0, p1, p2, t / steps) for t in range(steps + 1)]
        _path_tube(p, pts, 0.32 * k + 0.05, 0.12 * k + 0.03, 4 if lod == 0 else 3, "bark", 0.55)
        p.blob(pts[-1] + Vector((0, 0, 0.45 * k)), 1.25 * k + 0.2, 1, "leaf2" if j % 2 else "leaf", squash=0.42, rough=0.25, shade=0.82,
               sway=0.35)
        if lod == 0:
            p.blob(pts[1] + Vector((0, 0, 0.3 * k)), 0.8 * k + 0.1, 1, "leaf", squash=0.5, rough=0.25, shade=0.7, sway=0.3)


def parasol(p, lod, age):
    # A cap as wide as a house on a pale stem: in thick, still air a growth can hold up a broad cap
    # instead of a crown of leaves, a frill hanging from its stem.
    k = AGE_K[age]
    H, R, r = 12.0 * k, 5.2 * k, 0.7 * k
    if lod == 2:
        p.tube((0, 0, 0), (0, 0, H * 0.84), r, r * 0.75, 3, "cloth", 0.7, cap=False)
        ring = [(math.cos(i * math.tau / 5) * R, math.sin(i * math.tau / 5) * R, H * 0.82) for i in range(5)]
        for i in range(5):
            a, b = ring[i], ring[(i + 1) % 5]
            p.tri(a, b, (0, 0, H * 1.07), "paint", 0.92)
            p.tri(b, a, (0, 0, H * 0.88), "grain", 0.45)
        return
    n = 12 if lod == 0 else 8
    _lathe(p, [(r * 1.4, -0.3), (r, H * 0.15), (r * 0.8, H * 0.5), (r * 0.72, H * 0.86)], 8 if lod == 0 else 5, "cloth",
           lambda co: 0.55 + 0.35 * _clamp01(co.z / H))
    _lathe(p, [(R, H * 0.82), (R * 0.92, H * 0.93), (R * 0.62, H * 1.02), (0.0, H * 1.07)], n, "paint",
           lambda co: 0.7 + 0.3 * _clamp01((co.z - H * 0.82) / (H * 0.25)))
    _lathe(p, [(r * 0.7, H * 0.87), (R, H * 0.82)], n, "grain", 0.45)   # the gills, seen from below
    if lod == 0:
        _lathe(p, [(r * 1.9, H * 0.56), (r * 0.78, H * 0.64)], 8, "cloth", 0.75)   # the frill (its top)
        _lathe(p, [(r * 0.78, H * 0.63), (r * 1.9, H * 0.555)], 8, "cloth", 0.5)
        rng = p.plan(age)
        for j in range(7):
            a = j * 2.39996 + rng.uniform(-0.2, 0.2)
            d = R * rng.uniform(0.25, 0.75)
            z = H * 1.07 - (H * 0.25) * (d / R) ** 1.8
            p.blob((math.cos(a) * d, math.sin(a) * d, z), 0.4 * k, 1, "cloth", squash=0.35, rough=0.1, shade=0.95)


def puffball(p, lod, age):
    # Spheres risen straight out of the ground and swelling year on year, buoyed by the dense air:
    # pale and smooth, an old one split open and dark inside.
    k = AGE_K[age]
    rng = p.plan(age)
    n = (3, 4, 5)[age]
    balls = []
    for i in range(n):
        a = rng.uniform(0, math.tau)
        R = (2.3 if i == 0 else rng.uniform(0.7, 1.6)) * k + 0.2
        d = 0.0 if i == 0 else rng.uniform(1.6, 2.8) * k
        balls.append((Vector((math.cos(a) * d, math.sin(a) * d, R * 0.88)), R))
    if lod == 2:
        for c, R in balls[:2]:
            _octa(p, c, R, R, "cloth", 0.92, 0.5)
        return
    for i, (c, R) in enumerate(balls if lod == 0 else balls[:3]):
        p.blob(c, R, 2 if (lod == 0 and i == 0) else 1, "cloth", squash=0.95, rough=0.05,
               shade=lambda co, c=c, R=R: 0.55 + 0.45 * _clamp01((co.z - c.z + R) / (2 * R)))
        if lod == 0:
            p.tube((c.x, c.y, -0.2), (c.x, c.y, c.z - R * 0.8), R * 0.45, R * 0.3, 5, "moss", 0.5, cap=False)
    if lod == 0 and age == 2:
        c, R = balls[0]
        p.blob(c + Vector((0, 0, R * 0.92)), R * 0.42, 1, "char", squash=0.3, rough=0.2, shade=0.4)  # split open


def lantern(p, lod, age):
    # Stalks that arch over like shepherd's crooks, each hanging a coloured pod on a cord: a growth
    # whose dense air carries seeds far, so it hangs them out in the wind.
    k = AGE_K[age]
    rng = p.plan(age)
    n = (2, 4, 5)[age]
    crooks = []
    for i in range(n):
        a = rng.uniform(0, math.tau)
        h = rng.uniform(7.0, 10.0) * k
        d = rng.uniform(1.8, 2.8) * k
        foot = Vector((math.cos(a) * 0.3 * k, math.sin(a) * 0.3 * k, -0.2))
        top = Vector((math.cos(a) * d * 0.35, math.sin(a) * d * 0.35, h))
        tip = Vector((math.cos(a) * d, math.sin(a) * d, h * 0.86))
        crooks.append((foot, top, tip, "paint" if i % 2 == 0 else "grain"))
    if lod == 2:
        foot, top, tip, slot = crooks[0]
        p.tube(foot, top, 0.2 * k, 0.1 * k, 3, "moss", 0.65, cap=False)
        _octa(p, tip - Vector((0, 0, 1.5 * k)), 0.7 * k, 0.9 * k, slot, 0.9, 0.55)
        return
    for foot, top, tip, slot in (crooks if lod == 0 else crooks[:3]):
        knee = Vector((top.x * 0.4, top.y * 0.4, top.z * 0.6))
        seg = 4 if lod == 0 else 3
        _path_tube(p, [foot, knee, top, tip], 0.2 * k, 0.07 * k, seg, "moss", lambda co: 0.5 + 0.4 * _clamp01(co.z / (top.z + 0.1)))
        p.tube(tip, tip - Vector((0, 0, 1.0 * k)), 0.03 * k + 0.01, 0.03 * k + 0.01, 3, "rope", 0.7, sway=0.7, cap=False)
        pod = tip - Vector((0, 0, 1.6 * k))
        p.blob(pod, 0.62 * k + 0.05, 1, slot, squash=1.5, rough=0.06, shade=0.9, sway=0.8)
    if lod == 0:
        for j in range(5):  # a rosette of blades at the foot
            a = j * math.tau / 5
            p.tri((math.cos(a - 0.3) * 0.3, math.sin(a - 0.3) * 0.3, 0.05), (math.cos(a + 0.3) * 0.3, math.sin(a + 0.3) * 0.3, 0.05),
                  (math.cos(a) * 2.0 * k, math.sin(a) * 2.0 * k, 0.9 * k), "leaf", 0.75, sway=0.4, both=True)


def _shard(p, base, tip, r, seg, slot, shade=0.9, tip_slot=None):
    # A crystal: a prism of `seg` sides from base three-quarters of the way to tip, then a point.
    base, tip = Vector(base), Vector(tip)
    neck = base + (tip - base) * 0.74
    p.tube(base, neck, r, r * 0.92, seg, slot, shade, cap=False)
    p.tube(neck, tip, r * 0.92, 0.0, seg, tip_slot or slot, shade * 1.05, cap=False)


def crystal(p, lod, age):
    # A tree of crystal: six-sided shafts grown out from a central one, each ending in a point, as
    # minerals grow in cold or airless places where nothing soft can.
    k = AGE_K[age]
    rng = p.plan(age)
    H = 11.0 * k
    m = (2, 5, 6)[age]
    branches = []
    for i in range(m):
        a = rng.uniform(0, math.tau)
        t = rng.uniform(0.15, 0.55)
        L = rng.uniform(0.35, 0.6) * H
        base = Vector((0, 0, t * H))
        tip = base + Vector((math.cos(a) * L * 0.6, math.sin(a) * L * 0.6, L * 0.8))
        branches.append((base, tip, rng.uniform(0.3, 0.45) * k + 0.05))
    if lod == 2:
        p.tube((0, 0, 0), (0, 0, H * 0.74), 0.7 * k, 0.6 * k, 3, "stone", 0.8, cap=False)
        p.tube((0, 0, H * 0.74), (0, 0, H), 0.6 * k, 0.0, 3, "cloth", 0.95, cap=False)
        for base, tip, r in branches[:2]:
            p.tube(base, tip, r * 1.3, 0.0, 3, "stone", 0.9, cap=False)
        return
    seg = 6 if lod == 0 else 4
    _shard(p, (0, 0, -0.4), (0, 0, H), 0.7 * k + 0.05, seg, "stone", 0.82, "cloth")
    for i, (base, tip, r) in enumerate(branches if lod == 0 else branches[:3]):
        _shard(p, base, tip, r, seg, "cloth" if i % 2 else "stone", 0.88)
    if lod == 0:
        for j in range(4):  # small points at the foot
            a = rng.uniform(0, math.tau)
            b = Vector((math.cos(a) * 1.1 * k, math.sin(a) * 1.1 * k, -0.2))
            _shard(p, b, b + Vector((math.cos(a) * 0.6 * k, math.sin(a) * 0.6 * k, 1.6 * k)), 0.2 * k + 0.03, 4, "stone", 0.85)


def pipes(p, lod, age):
    # A clump of hollow tubes like organ pipes, each with a flared, frilled lip: a growth that
    # breathes through its pipes in hot or thin air.
    k = AGE_K[age]
    rng = p.plan(age)
    m = (4, 8, 11)[age]
    tubes = []
    for i in range(m):
        a = i * 2.39996
        d = math.sqrt(i / m) * 1.9 * k
        tubes.append((math.cos(a) * d, math.sin(a) * d, rng.uniform(0.35, 1.0) * 9.0 * k + 0.6, rng.uniform(0.3, 0.55) * k + 0.08))
    tubes.sort(key=lambda e: -e[2])
    if lod == 2:
        for x, y, h, r in tubes[:2]:
            p.tube((x, y, 0), (x, y, h), r * 1.2, r * 1.2, 3, "paint", 0.75, cap=False)
        return
    seg = 6 if lod == 0 else 4
    for i, (x, y, h, r) in enumerate(tubes if lod == 0 else tubes[:6]):
        slot = "paint" if i % 3 == 0 else ("thatch" if i % 3 == 1 else "leaf2")
        p.tube((x, y, -0.3), (x, y, h), r * 1.08, r * 0.9, seg, slot, lambda co, h=h: 0.5 + 0.45 * _clamp01(co.z / h), cap=lod == 1)
        if lod == 0:
            p.tube((x, y, h - 0.05), (x, y, h + 0.3 * k), r * 0.9, r * 1.45, seg, "leaf2", 0.9, sway=0.2, cap=False)
            p.prism(_at(_ring(r * 0.82, seg), x, y), h - 0.4, h - 0.2, "char", 0.3)


def corkscrew(p, lod, age):
    # Two trunks twined round each other in an open helix about an empty core, tufts strung along
    # their turns and a crown where they meet: under a sun that never moves, a growth can coil
    # up toward light that never shifts.
    k = AGE_K[age]
    rng = p.plan(age)
    turn = rng.uniform(0, math.tau)
    H, Rh, turns = 13.0 * k, 1.5 * k + 0.2, 1.75
    S = 14 if lod == 0 else 7
    strands = []
    for o in (0.0, math.pi):
        pts = []
        for i in range(S + 1):
            t = i / S
            th = turn + o + turns * math.tau * t
            rr = Rh * (1.0 - 0.6 * t * t)
            pts.append(Vector((math.cos(th) * rr, math.sin(th) * rr, -0.3 + (H + 0.3) * t)))
        strands.append(pts)
    top = Vector((0, 0, H + 0.4 * k))
    if lod == 2:
        for pts in strands:
            p.tube(pts[0], top, 0.45 * k, 0.2 * k, 3, "bark", 0.6, cap=False)
        _octa(p, top + Vector((0, 0, 0.5 * k)), 1.9 * k, 1.1 * k, "leaf2", 0.9, 0.5, turn)
        return
    p.blob((0, 0, 0.1), Rh + 0.35 * k, 1, "bark", squash=0.45, rough=0.2, shade=0.5)
    for si, pts in enumerate(strands):
        _path_tube(p, pts, (0.4 if si == 0 else 0.3) * k + 0.05, 0.12 * k + 0.03, 5 if lod == 0 else 3, "bark",
                   lambda co: 0.45 + 0.4 * _clamp01(co.z / H))
        for i in range(2 + si, S, 3 if lod == 0 else 4):
            c = pts[i]
            out = Vector((c.x, c.y, 0)).normalized() if c.xy.length > 1e-3 else Vector((1, 0, 0))
            p.blob(c + out * 0.65 * k, 0.75 * k + 0.1, 1, "leaf2" if (i + si) % 2 else "leaf", squash=0.6, rough=0.22, shade=0.82,
                   sway=0.4)
    p.blob(top + Vector((0, 0, 0.4 * k)), 1.7 * k + 0.1, 1, "leaf2", squash=0.55, rough=0.25, shade=0.9, sway=0.35)


def fan(p, lod, age):
    # One great fan of leaf held up edge-on, ribbed like a hand: a growth that turns its broad face
    # to a sun standing still, or its edge to a burning one.
    k = AGE_K[age]
    H0, R = 3.0 * k + 0.4, 6.2 * k
    n = 8 if lod == 0 else 5
    if lod == 2:
        n = 4
    centre = Vector((0, 0, H0))
    rim = [centre + Vector((math.cos(math.pi * i / n) * R, -0.35 * k * math.sin(math.pi * i / n), math.sin(math.pi * i / n) * R * 0.95))
           for i in range(n + 1)]
    p.tube((0, 0, -0.3 if lod < 2 else 0.0), centre, 0.4 * k + 0.05, 0.3 * k + 0.04, 5 if lod == 0 else 3, "bark", 0.55, cap=False)
    for i in range(n):
        p.tri(centre, rim[i + 1], rim[i], "leaf2" if i % 2 else "leaf", 0.9, sway=lambda co: 0.4 * _clamp01((co - centre).length / R))
        p.tri(centre, rim[i], rim[i + 1], "leaf", 0.6, sway=lambda co: 0.4 * _clamp01((co - centre).length / R))
    if lod == 0:
        for q in rim:
            p.tube(centre, centre + (q - centre) * 0.97, 0.09 * k + 0.02, 0.03, 3, "bark", 0.65, cap=False)
        for i in range(n):  # a frill of small leaves along the rim
            m = (rim[i] + rim[i + 1]) * 0.5
            p.blob(m, 0.5 * k + 0.05, 1, "leaf2", squash=0.6, rough=0.2, shade=0.85, sway=0.5)


def hoop(p, lod, age):
    # A trunk that rises into a ring of living wood held level above it on three limbs, tufts of
    # leaf all round the ring and the sky through its middle.
    k = AGE_K[age]
    rng = p.plan(age)
    turn = rng.uniform(0, math.tau)
    H, Rr = 7.5 * k + 0.5, 3.4 * k
    zr = H + 1.6 * k
    m = (10, 6, 5)[lod]
    ring = [Vector((math.cos(turn + i * math.tau / m) * Rr, math.sin(turn + i * math.tau / m) * Rr, zr)) for i in range(m)]
    if lod == 2:
        p.tube((0, 0, 0), (0, 0, H), 0.4 * k, 0.3 * k, 3, "bark", 0.6, cap=False)
        inner = [Vector((q.x * 0.7, q.y * 0.7, q.z)) for q in ring]
        for i in range(m):
            j = (i + 1) % m
            p.quad(inner[i], ring[i], ring[j], inner[j], "leaf2", 0.9)
        return
    p.tube((0, 0, -0.3), (0, 0, H), 0.45 * k + 0.05, 0.32 * k + 0.04, 6 if lod == 0 else 4, "bark", lambda co: 0.45 + 0.4 * _clamp01(co.z / H),
           cap=False)
    for j in range(3):
        q = ring[j * m // 3]
        p.tube((0, 0, H - 0.2), q, 0.28 * k + 0.03, 0.2 * k + 0.03, 4 if lod == 0 else 3, "bark", 0.6, cap=False)
    for i in range(m):
        p.tube(ring[i], ring[(i + 1) % m], 0.24 * k + 0.03, 0.24 * k + 0.03, 4 if lod == 0 else 3, "bark", 0.65, cap=False)
        if i % (1 if lod == 0 else 2) == 0:
            p.blob(ring[i] + Vector((0, 0, 0.45 * k)), 0.85 * k + 0.1, 1, "leaf2" if i % 2 else "leaf", squash=0.7, rough=0.22, shade=0.85,
                   sway=0.4)


# Odd stones (one family, "oddrock"; LOD0, LOD1 and a CARD of at most 12 faces).

def odd_pillar(p, lod):
    # A needle of stone many times taller than it is wide, as light gravity lets rock stand:
    # blocks stacked and narrowing up to a capstone wider than the column under it.
    rng = p.plan(1)
    if lod == 2:
        p.tube((0, 0, 0), (0, 0, 11.5), 1.3, 0.6, 3, "rock", 0.7, cap=False)
        p.tube((0, 0, 11.5), (0, 0, 13.0), 1.3, 1.1, 3, "rock", 0.9, cap=False)
        return
    blocks = [(1.6, 1.5, 0.9, 0.7), (1.15, 1.1, 1.4, 2.6), (0.85, 0.8, 1.6, 5.4), (0.62, 0.6, 1.4, 8.0), (0.55, 0.5, 0.9, 10.1), (1.4, 1.2, 0.75, 11.6)]
    p.tube((0, 0, 0.5), (0, 0, 11.4), 0.55, 0.32, 5 if lod == 0 else 4, "rock", 0.5, cap=False)   # the core the blocks are threaded on
    for i, (rx, ry, rz, z) in enumerate(blocks):
        p.stone((rng.uniform(-0.15, 0.15), rng.uniform(-0.15, 0.15), z), (rx, ry, rz * 1.4), 12 if lod == 0 else 7, "rock",
                floor=0.0 if i == 0 else None, sink=0.2, rot=rng.uniform(0, math.tau), flat_top=0.3, lo=0.5 + 0.03 * i)


def odd_cairn(p, lod):
    # A great stone balanced on a narrow neck above a low base: on a light world the heavier stone
    # can end up on top and stay there.
    if lod == 2:
        p.tube((0, 0, 0), (0, 0, 3.0), 0.8, 0.6, 3, "rock", 0.6, cap=False)
        _octa(p, (0.3, -0.1, 4.4), 2.6, 1.7, "rock", 0.85, 0.5, 0.7, n=3)
        return
    n = 14 if lod == 0 else 9
    p.stone((0, 0, 0.45), (2.2, 2.0, 0.85), n, "rock", floor=0.0, sink=0.2, flat_top=0.4)
    p.stone((0.1, 0, 2.2), (0.7, 0.65, 1.35), 10 if lod == 0 else 8, "rock", floor=None, lo=0.55)
    p.stone((0.3, -0.1, 4.4), (2.7, 2.3, 1.7), n + 2, "rock", floor=None, lo=0.62, rot=0.7)
    if lod == 0:
        p.stone((-0.3, 0.2, 5.55), (0.9, 0.8, 0.6), 8, "rock", floor=None, lo=0.7)


def odd_pancake(p, lod):
    # Stone in flat plates stacked like loaves pressed thin, as heavy gravity settles each layer:
    # wide, thin and overhanging one another.
    rng = p.plan(2)
    if lod == 2:
        p.prism(_rect(6.2, 5.2), -0.2, 1.9, "rock", lambda co: 0.5 + 0.4 * _clamp01(co.z / 1.9))
        return
    plates = 5 if lod == 0 else 3
    z = 0.25
    for i in range(plates):
        rx = 3.3 - i * 0.45 + rng.uniform(-0.2, 0.2)
        h = rng.uniform(0.28, 0.4)
        off = (rng.uniform(-0.5, 0.5), rng.uniform(-0.5, 0.5))
        p.stone((off[0], off[1], z), (rx, rx * rng.uniform(0.75, 0.95), h), 14 if lod == 0 else 9, "rock", floor=0.0 if i == 0 else None,
                sink=0.2, flat_top=0.7, rot=rng.uniform(0, math.tau), lo=0.45 + 0.08 * i)
        z += h * 1.7


def odd_honeycomb(p, lod):
    # A boulder eaten into pits all over, as thick air laden with grit bores the stone: many of its
    # faces are sunk into hollows with dark floors.
    c = Vector((0, 0, 1.6))
    radii = (3.0, 2.6, 2.1)
    if lod == 2:
        _octa(p, c, 2.9, 2.1, "rock", 0.85, 0.5)
        p.quad((-0.8, -2.0, 1.1), (0.8, -2.0, 1.1), (0.8, -1.9, 2.3), (-0.8, -1.9, 2.3), "char", 0.4)
        return
    faces = p.stone(c, radii, 26 if lod == 0 else 12, "rock", floor=0.0, sink=0.25, lo=0.5)
    rng = p.plan(3)
    for fc in faces:
        fc.normal_update()
    pick = [fc for fc in faces if fc.normal.z > -0.35 and fc.calc_area() > 0.3 and rng.random() < (0.75 if lod == 0 else 0.6)]
    res = bmesh.ops.inset_individual(p.bm, faces=pick, thickness=0.28, depth=-0.45, use_even_offset=True)
    p.paint(res["faces"], "rock", lambda co: 0.3 + 0.25 * _clamp01((co.z - 0.2) / 3.2))   # the pits' walls
    p.paint(pick, "char", 0.18)                                                                   # their floors


def odd_geode(p, lod):
    # A rock split open, its hollow crowded with crystal points standing up out of it.
    rng = p.plan(4)
    if lod == 2:
        p.prism(_ring(2.4, 3), -0.2, 0.9, "rock", 0.65, top=False)
        for a in (0.3, 3.4):
            p.tube((math.cos(a) * 0.5, math.sin(a) * 0.5, 0.5), (math.cos(a) * 1.5, math.sin(a) * 1.5, 3.6), 0.7, 0.0, 3, "cloth", 0.92, cap=False)
        return
    n = 10 if lod == 0 else 7
    for j in range(5 if lod == 0 else 3):
        a = j * math.tau / (5 if lod == 0 else 3) + rng.uniform(-0.2, 0.2)
        p.stone((math.cos(a) * 1.9, math.sin(a) * 1.9, 0.6), (1.3, 0.8, 1.0), n, "rock", floor=0.0, sink=0.2, rot=a, lo=0.5)
    for j in range(7 if lod == 0 else 4):
        a = rng.uniform(0, math.tau)
        lean = rng.uniform(0.15, 0.5)
        base = Vector((math.cos(a) * 0.5, math.sin(a) * 0.5, 0.2))
        L = rng.uniform(2.0, 3.8)
        tip = base + Vector((math.cos(a) * lean * L, math.sin(a) * lean * L, L))
        _shard(p, base, tip, rng.uniform(0.3, 0.5), 6 if lod == 0 else 4, "cloth" if j % 2 else "stone", 0.9)


def odd_shards(p, lod):
    # Blades of black glass standing out of the ground at angles, as rock melted under a hot sky and
    # froze in sheets.
    rng = p.plan(5)
    blades = []
    for j in range(6):
        a = rng.uniform(0, math.tau)
        d = rng.uniform(0.0, 2.2)
        blades.append(((math.cos(a) * d, math.sin(a) * d), rng.uniform(0, math.pi), rng.uniform(3.0, 7.0), rng.uniform(1.4, 2.6),
                       rng.uniform(-0.35, 0.35)))
    if lod == 2:
        for (x, y), rot, h, w, tilt in blades[:3]:
            dx, dy = math.cos(rot) * w / 2, math.sin(rot) * w / 2
            p.quad((x - dx, y - dy, 0), (x + dx, y + dy, 0), (x + dx * 0.3 + tilt, y + dy * 0.3, h), (x - dx * 0.3 + tilt, y - dy * 0.3, h),
                   "char", 0.7, both=True)
        return
    for (x, y), rot, h, w, tilt in (blades if lod == 0 else blades[:4]):
        R = Matrix.Rotation(rot, 3, 'Z')
        P = lambda u, v, z: tuple(Vector((x, y, 0)) + R @ Vector((u, v, z)))
        t = 0.14
        b0, b1, b2, b3 = P(-w / 2, -t, -0.3), P(w / 2, -t, -0.3), P(w / 2, t, -0.3), P(-w / 2, t, -0.3)
        t0, t1 = P(-w * 0.1 + tilt * h * 0.3, 0, h), P(w * 0.3 + tilt * h * 0.3, 0, h * 0.72)
        sh = lambda co, h=h: 0.4 + 0.55 * _clamp01(co.z / h)
        p.quad(b0, b1, t1, t0, "char", sh)
        p.quad(b2, b3, t0, t1, "char", sh)
        p.tri(b1, b2, t1, "char", sh)
        p.tri(b3, b0, t0, "char", sh)
    if lod == 0:
        p.stone((0, 0, 0.2), (2.4, 2.0, 0.5), 10, "rock", floor=0.0, sink=0.2, lo=0.4)


def odd_ice_spire(p, lod):
    # A ribbed spike of ice or frozen gas taller than a house, grown in pulses, each a little
    # narrower and turned from the last.
    rng = p.plan(6)
    if lod == 2:
        p.tube((0, 0, 0), (0, 0, 4.0), 1.8, 1.2, 4, "stone", 0.75, cap=False)
        p.tube((0, 0, 4.0), (0.6, 0, 13.0), 1.2, 0.0, 4, "cloth", 0.92, cap=False)
        return
    pulses = 6 if lod == 0 else 3
    z = 0.4
    for i in range(pulses):
        f = i / pulses
        r = 2.7 * (1.0 - 0.75 * f)
        h = 1.0 + 0.6 * f
        p.stone((0.1 * i, 0, z), (r, r * 0.85, h), 9 if lod == 0 else 7, "cloth" if i % 2 else "stone", floor=0.0 if i == 0 else None,
                sink=0.2, rot=i * 0.7, lo=0.6, hi=1.0)
        z += h * 1.35
    _shard(p, (0.1 * pulses, 0, z - 0.6), (0.5, 0, z + 3.5), 0.55, 5 if lod == 0 else 4, "cloth", 0.95)


def odd_ring_arch(p, lod):
    # A hoop of stone standing on its edge, worn through a fin of rock: under a fixed sun, a wind
    # that never changes bores the same hole for ever.
    R, zc = 4.0, 4.6
    m = (14, 8, 6)[lod]
    pts = [Vector((math.cos(-math.pi / 2 + i * math.tau / m) * R, 0, zc + math.sin(-math.pi / 2 + i * math.tau / m) * R)) for i in range(m)]
    if lod == 2:
        # The hoop's face, both sides (12 faces): from afar a ring of stone with the sky through it.
        for i in range(m):
            a, b = pts[i], pts[(i + 1) % m]
            ai = Vector((a.x * 0.6, 0, zc + (a.z - zc) * 0.6))
            bi = Vector((b.x * 0.6, 0, zc + (b.z - zc) * 0.6))
            p.quad(ai, bi, b, a, "rock", 0.5 + 0.4 * _clamp01((a.z + b.z) / (4 * zc)), both=True)
        return
    for i in range(m):
        p.tube(pts[i], pts[(i + 1) % m], 0.95, 0.95, 6 if lod == 0 else 4, "rock", lambda co: 0.5 + 0.4 * _clamp01(co.z / (2 * zc)), cap=False)
        if lod == 0 and i % 2 == 0:
            p.stone(pts[i], (1.0, 0.9, 0.9), 7, "rock", floor=None, rot=i * 0.9, lo=0.55)
    p.stone((0, 0, 0.3), (2.6, 1.6, 0.9), 12 if lod == 0 else 8, "rock", floor=0.0, sink=0.2, lo=0.45)


# Otherworld homes, stores and boats.

def hut_stilt_pod(p, lod):
    # A home for light gravity: a pod of daub on three legs far too long and thin to bear it on
    # Earth, splayed wide, a landing at its door and a rope ladder hanging down.
    fz = 8.0
    n = 12 if lod == 0 else 8
    _lathe(p, [(0.0, fz - 1.1), (1.6, fz - 0.6), (2.5, fz + 0.5), (2.4, fz + 1.6), (1.6, fz + 2.4), (0.0, fz + 2.8)], n, "daub",
           lambda co: 0.55 + 0.45 * _clamp01((co.z - fz + 1.1) / 3.9))
    _lathe(p, [(1.9, fz + 2.15), (1.2, fz + 2.85), (0.0, fz + 3.2)], n, "thatch", 0.95)
    _lathe(p, [(2.53, fz + 0.15), (2.53, fz + 0.55)], n, "paint", 0.9)
    for j in range(3):
        a = math.pi / 2 + j * math.tau / 3
        p.tube((math.cos(a) * 1.0, math.sin(a) * 1.0, fz - 0.7), (math.cos(a) * 5.2, math.sin(a) * 5.2, -0.3), 0.14, 0.1, 5 if lod == 0 else 3,
               "timber", 0.7, cap=False)
        if lod == 0:
            p.tube((math.cos(a) * 5.2, math.sin(a) * 5.2, -0.3), (math.cos(a) * 5.2, math.sin(a) * 5.2, 0.15), 0.45, 0.3, 6, "stone", 0.7)
    yd = -(2.5 * math.cos(math.pi / n) + 0.03)
    p.quad((-0.45, yd, fz - 0.05), (0.45, yd, fz - 0.05), (0.4, yd + 0.08, fz + 1.5), (-0.4, yd + 0.08, fz + 1.5), "char", 0.5)
    p.box((0, yd - 0.55, fz - 0.15), (1.4, 1.2, 0.16), "timber", 0.8)
    for sx in (-0.25, 0.25):
        p.tube((sx, yd - 1.1, fz - 0.15), (sx, yd - 1.6, -0.1), 0.03, 0.03, 3, "rope", 0.8, sway=0.4, cap=False)
    if lod == 0:
        for k in range(1, 9):
            t = k / 9
            p.box((0, yd - 1.1 - 0.5 * t, fz - 0.15 - (fz - 0.05) * t), (0.55, 0.05, 0.05), "timber", 0.8)
        for a in (0.3, 2.6):
            p.tube((math.cos(a) * 2.35, math.sin(a) * 2.35, fz + 0.9), (math.cos(a) * 2.6, math.sin(a) * 2.6, fz + 0.9), 0.3, 0.3, 6, "char", 0.4)


def hut_sunken(p, lod):
    # A home for heavy gravity: dug into the ground, so that only a ring of banked earth and a low
    # lens of roof show, entered through a hooded porch; nothing stands up to be pulled down.
    R = 3.4
    n = 14 if lod == 0 else 9
    _lathe(p, [(R + 1.5, -0.2), (R + 0.6, 0.55), (R, 0.68)], n, "soil", lambda co: 0.5 + 0.4 * _clamp01(co.z / 0.7))
    _lathe(p, [(R + 0.12, 0.6), (R * 0.7, 0.95), (R * 0.3, 1.13), (0.0, 1.18)], n, "thatch", 0.95)
    p.tube((0, 0, 1.05), (0, 0, 1.45), 0.55, 0.38, 6 if lod == 0 else 4, "paint", 0.9)
    y0 = -(R + 0.6)
    for sx in (-1, 1):
        p.box((sx * 0.8, y0 - 0.6, 0.35), (0.25, 1.5, 0.9), "timber", 0.7)
    p.gable_roof(0, y0 - 0.6, 1.9, 1.5, 0.72, 1.35, "thatch", over=0.2, rot=math.pi / 2, shade=0.9)
    p.quad((-0.6, y0 - 1.36, -0.05), (0.6, y0 - 1.36, -0.05), (0.6, y0 - 1.36, 0.8), (-0.6, y0 - 1.36, 0.8), "char", 0.45)
    if lod == 0:
        for k in range(12):
            a = k / 12 * math.tau + 0.2
            p.box((math.cos(a) * (R + 0.35), math.sin(a) * (R + 0.35), 0.66), (0.5, 0.35, 0.22), "stone", 0.75, rot_z=a)
        for a in (0.6, 2.2, 3.9):  # light wells
            p.tube((math.cos(a) * R * 0.55, math.sin(a) * R * 0.55, 0.9), (math.cos(a) * R * 0.55, math.sin(a) * R * 0.55, 1.2), 0.3, 0.3, 6,
                   "char", 0.4)


def hut_orb(p, lod):
    # A home for thick air: a sphere of daub on one short, flared stem, round windows set about it
    # and a ring walk at its waist, a ramp up to the door.
    R = 2.8
    cz = 1.9 + R
    n = 14 if lod == 0 else 10
    _lathe(p, [(1.5, -0.3), (0.75, 0.6), (0.65, 1.5), (1.3, 2.3)], 8 if lod == 0 else 6, "stone", 0.7)
    rings = 7 if lod == 0 else 5
    _lathe(p, [(R * math.sin(math.pi * i / rings), cz - R * math.cos(math.pi * i / rings)) for i in range(rings + 1)], n, "daub",
           lambda co: 0.55 + 0.45 * _clamp01((co.z - cz + R) / (2 * R)))
    p.prism(_ring(R + 0.65, n), cz - 0.3, cz - 0.08, "timber", 0.75)
    if lod == 0:
        p.prism(_ring(R + 0.65, n), cz - 0.08, cz + 0.45, "paint", 0.88, top=False)
    c = math.cos(math.pi / n)
    yb, yt = -(R * c + 0.03), -(math.sqrt(R * R - 1.6 ** 2) * c + 0.03)
    p.quad((-0.45, yb, cz - 0.08), (0.45, yb, cz - 0.08), (0.4, yt, cz + 1.6), (-0.4, yt, cz + 1.6), "char", 0.5)
    for k, (a, e) in enumerate(((0.4, 0.5), (1.6, 0.3), (2.7, 0.55), (3.9, 0.35), (5.0, 0.6))):
        if lod and k % 2:
            continue
        d = Vector((math.cos(a) * math.cos(e), math.sin(a) * math.cos(e), math.sin(e)))
        q = Vector((0, 0, cz)) + d * (R - 0.05)
        p.tube(q, q + d * 0.14, 0.38, 0.38, 6 if lod == 0 else 4, "char", 0.4)
    y0, y1 = -(R + 0.65), -(R + 5.2)
    p.quad((-0.55, y1, 0.0), (0.55, y1, 0.0), (0.55, y0, cz - 0.1), (-0.55, y0, cz - 0.1), "timber", 0.8)
    p.quad((0.55, y1, -0.15), (-0.55, y1, -0.15), (-0.55, y0, cz - 0.25), (0.55, y0, cz - 0.25), "timber", 0.4)
    if lod == 0:
        for sx in (-0.6, 0.6):
            p.tube((sx, y1, 0.9), (sx, y0, cz + 0.8), 0.04, 0.04, 3, "timber", 0.7, cap=False)


def hut_shell(p, lod):
    # A home coiled like a shell: one chamber winding up and in on itself, its mouth the door and
    # its ridges each year's growth, as builders in a hot land might copy the shells that stay cool.
    S = 18 if lod == 0 else 9
    m = 10 if lod == 0 else 6
    b = 0.2
    th1 = 1.5 * math.pi
    th0 = th1 - 1.55 * math.tau
    r_end = 2.3
    a = r_end / math.exp(b * th1)
    rho = lambda r: 0.78 * r
    z0 = r_end + rho(r_end) - 0.35
    rings = []
    for i in range(S + 1):
        th = th0 + (th1 - th0) * i / S
        r = a * math.exp(b * th)
        centre = Vector((0.0, -r * math.cos(th), z0 + r * math.sin(th)))
        radial = Vector((0.0, -math.cos(th), math.sin(th)))
        ro = rho(r)
        rings.append([p.bm.verts.new(centre + radial * math.cos(phi) * ro + Vector((1, 0, 0)) * math.sin(phi) * ro * 1.05)
                      for phi in (j * math.tau / m for j in range(m))])
    faces = []
    for i in range(S):
        for j in range(m):
            j1 = (j + 1) % m
            f = p.bm.faces.new((rings[i][j], rings[i][j1], rings[i + 1][j1], rings[i + 1][j]))
            faces.append((f, i))
    bmesh.ops.recalc_face_normals(p.bm, faces=[f for f, _ in faces])
    for f, i in faces:
        p.paint([f], "paint" if (lod == 0 and i % 3 == 2) else "daub", lambda co: 0.55 + 0.45 * _clamp01(co.z / (2 * z0)))
    mouth = p.bm.faces.new(rings[-1])
    th = th1
    tangent = Vector((0.0, -(b * math.cos(th) - math.sin(th)), b * math.sin(th) + math.cos(th)))
    mouth.normal_update()
    if mouth.normal.dot(tangent) < 0:
        mouth.normal_flip()
    p.paint([mouth], "daub", 0.62)
    # The door, set in the mouth (its plane: y = -0.2 (z - zc), facing -Y and a little down).
    zc = z0 - r_end
    dy = lambda z: -0.2 * (z - zc) - 0.04
    p.quad((-0.5, dy(-0.05), -0.05), (0.5, dy(-0.05), -0.05), (0.5, dy(1.85), 1.85), (-0.5, dy(1.85), 1.85), "char", 0.45)
    p.blob((0, 0.6, -0.4), 3.0, 1, "soil", squash=0.2, rough=0.2, shade=0.55)
    if lod == 0:
        for k in range(3):
            p.box((-1.4 + k * 1.4, -r_end - 2.0 - 0.6 * (k % 2), 0.12), (0.5, 0.4, 0.25), "stone", 0.7, rot_z=k)


def hut_ribcage(p, lod):
    # A home under crossed ribs: pairs of tall curved ribs that cross over the roof and run on past
    # each other into spikes, hide stretched between them below; snow slides from it in the cold.
    prof = [(-2.4, -0.3), (-2.3, 1.6), (-1.6, 3.0), (0.0, 4.1), (1.6, 3.0), (2.3, 1.6), (2.4, -0.3)]
    y0, y1 = -2.8, 2.8
    for i in range(len(prof) - 1):
        (xa, za), (xb, zb) = prof[i], prof[i + 1]
        p.quad((xa, y0, za), (xb, y0, zb), (xb, y1, zb), (xa, y1, za), "daub", 0.6 + 0.4 * _clamp01((za + zb) / 8.2))
        if lod == 0:
            p.quad((xa, y1, za), (xb, y1, zb), (xb, y0, zb), (xa, y0, za), "daub", 0.35)
    _poly(p, [(x, y0, z) for x, z in prof], "daub", 0.78, flip=True)
    _poly(p, [(x, y1, z) for x, z in prof], "daub", 0.7)
    p.quad((-0.55, y0 - 0.02, 0.0), (0.55, y0 - 0.02, 0.0), (0.55, y0 - 0.02, 1.9), (-0.55, y0 - 0.02, 1.9), "char", 0.45)
    rib = [(-2.65, -0.3), (-2.55, 1.6), (-1.85, 3.15), (-0.6, 4.3), (0.5, 4.85), (1.3, 5.7), (1.75, 6.6)]
    if lod:
        rib = [rib[0], rib[2], rib[3], rib[5], rib[6]]
    for y in ((-2.6, -0.9, 0.9, 2.6) if lod == 0 else (-2.6, 0.0, 2.6)):
        for s in (-1, 1):
            pts = [Vector((s * x, y + s * 0.12, z)) for x, z in rib]
            _path_tube(p, pts, 0.24, 0.06, 5 if lod == 0 else 3, "stone", lambda co: 0.6 + 0.35 * _clamp01(co.z / 6.6))
        if lod == 0:
            p.box((0, y, 4.55), (0.6, 0.5, 0.25), "rope", 0.8)
    if lod == 0:
        p.tube((1.0, 1.4, 3.3), (1.0, 1.4, 4.6), 0.18, 0.15, 5, "char", 0.5)  # the smoke pipe


def hut_ring(p, lod):
    # A home bent into a ring around its own open court, the hearth in the middle under the sky:
    # under a sun that never moves, each room round the ring keeps its own fixed light.
    R, r = 3.6, 1.35
    zc = r - 0.25
    n = 16 if lod == 0 else 10
    m = 10 if lod == 0 else 6
    def arc(f0, f1, k):
        return [(R + r * math.cos(f0 + (f1 - f0) * i / k), zc + r * math.sin(f0 + (f1 - f0) * i / k)) for i in range(k + 1)]
    q = max(2, m // 4)
    _lathe(p, arc(-math.pi / 2, 0.3, q), n, "daub", 0.75)
    _lathe(p, arc(0.3, math.pi - 0.3, m // 2), n, "thatch", lambda co: 0.75 + 0.25 * _clamp01((co.z - zc) / r))
    _lathe(p, arc(math.pi - 0.3, 1.5 * math.pi, q), n, "daub", 0.6)
    c = math.cos(math.pi / n)
    yd = -((R + r * math.cos(0.15)) * c + 0.05)
    p.quad((-0.5, yd, 0.0), (0.5, yd, 0.0), (0.5, yd, 1.55), (-0.5, yd, 1.55), "char", 0.45)
    p.box((0, yd - 0.1, 1.75), (1.4, 0.4, 0.2), "paint", 0.88)
    if lod == 0:
        p.prism(_ring(0.8, 8), -0.2, 0.25, "stone", 0.7)
        p.prism(_ring(0.55, 8), 0.2, 0.3, "char", 0.35)
        p.tube((1.4, 0.6, -0.2), (1.4, 0.6, 4.6), 0.07, 0.06, 4, "timber", 0.7)
        p.tube((1.4, 0.5, 4.3), (1.4, 0.7, 4.3), 0.6, 0.6, 8, "paint", 0.9)   # a disc set to the fixed sun
        for a in (0.5, 1.4, 2.4, 3.3, 5.6):
            rr = R + r * 0.92
            p.box((math.cos(a) * rr, math.sin(a) * rr, zc + 0.15), (0.4, 0.4, 0.35), "char", 0.5, rot_z=a)


def house_disc_stack(p, lod):
    # A house for light gravity: round storeys stacked on one central mast, each wider than the one
    # below it, the widest under a shallow roof at the top: it stands on its point.
    n = 14 if lod == 0 else 9
    p.tube((0, 0, -0.4), (0, 0, 14.0), 0.55, 0.45, 8 if lod == 0 else 5, "timber", 0.65)
    floors = [(1.8, 1.9, 2.0), (4.4, 2.7, 2.0), (7.0, 3.4, 2.0), (9.6, 4.1, 2.1)]
    for i, (z, R, h) in enumerate(floors):
        p.tube((0, 0, z), (0, 0, z + 0.25), R + 0.2, R + 0.2, n, "timber", 0.7)
        _lathe(p, [(R, z + 0.2), (R, z + h)], n, "daub", lambda co, z=z, h=h: 0.6 + 0.4 * _clamp01((co.z - z) / h))
        if lod == 0:
            for a in (-math.pi / 2 + 0.7, -math.pi / 2 - 0.7, math.pi / 2 + i):
                q = Vector((math.cos(a) * (R * math.cos(math.pi / n) + 0.04), math.sin(a) * (R * math.cos(math.pi / n) + 0.04), z + 1.1))
                p.box(q, (0.55, 0.08, 0.7), "char", 0.5, rot_z=a + math.pi / 2)
            p.tube((0, 0, z - 1.2), (math.cos(i) * R * 0.9, math.sin(i) * R * 0.9, z), 0.12, 0.12, 4, "timber", 0.6, cap=False)
            p.tube((0, 0, z - 1.2), (math.cos(i + math.pi) * R * 0.9, math.sin(i + math.pi) * R * 0.9, z), 0.12, 0.12, 4, "timber", 0.6, cap=False)
    zt, Rt = floors[-1][0] + floors[-1][2], floors[-1][1]
    _cone(p, Rt + 0.7, zt - 0.1, zt + 1.6, n, under=lod == 0)
    c = math.cos(math.pi / n)
    yd = -(1.9 * c + 0.03)
    p.quad((-0.4, yd, 2.05), (0.4, yd, 2.05), (0.4, yd, 3.6), (-0.4, yd, 3.6), "char", 0.5)
    for sx in (-0.28, 0.28):
        p.tube((sx, yd - 1.4, -0.1), (sx, yd - 0.1, 2.1), 0.05, 0.05, 3, "timber", 0.72, cap=False)
    if lod == 0:
        for k in range(1, 6):
            t = k / 6
            p.box((0, yd - 1.4 + 1.3 * t, -0.1 + 2.2 * t), (0.6, 0.06, 0.06), "timber", 0.8)


def house_buttress_dome(p, lod):
    # A house for heavy gravity: a low, thick dome, almost flat, its weight carried down to the
    # ground by heavy buttress arches standing all round it, an eye of light at its crown.
    R = 4.2
    n = 14 if lod == 0 else 9
    _lathe(p, [(R, -0.3), (R, 1.0), (R * 0.86, 2.0), (R * 0.55, 2.8), (1.05, 3.15)], n, "daub",
           lambda co: 0.55 + 0.45 * _clamp01(co.z / 3.2))
    p.tube((0, 0, 3.0), (0, 0, 3.4), 1.2, 1.0, 8 if lod == 0 else 6, "paint", 0.88, cap=False)
    p.prism(_ring(1.0, 8 if lod == 0 else 6), 2.9, 3.15, "char", 0.3)
    for k in range(6):
        a = -math.pi / 2 + math.pi / 6 + k * math.pi / 3
        top = (math.cos(a) * R * 0.78, math.sin(a) * R * 0.78, 2.3)
        mid = (math.cos(a) * (R + 1.3), math.sin(a) * (R + 1.3), 1.5)
        foot = (math.cos(a) * (R + 2.4), math.sin(a) * (R + 2.4), -0.3)
        _path_tube(p, [Vector(top), Vector(mid), Vector(foot)], 0.6, 0.8, 4 if lod == 0 else 3, "stone", 0.7)
        p.box((foot[0], foot[1], 0.2), (1.6, 1.6, 1.0), "stone", 0.75, rot_z=a)
    yd = -(R * math.cos(math.pi / n) + 0.04)
    p.quad((-0.65, yd, 0.0), (0.65, yd, 0.0), (0.65, yd, 1.9), (-0.65, yd, 1.9), "char", 0.45)
    p.box((0, yd - 0.1, 2.1), (2.0, 0.55, 0.45), "stone", 0.85)
    if lod == 0:
        for a in (-0.9, -2.25, 0.2, 2.95):
            q = Vector((math.cos(a) * (R * math.cos(math.pi / n) + 0.04), math.sin(a) * (R * math.cos(math.pi / n) + 0.04), 1.1))
            p.box(q, (0.18, 0.08, 0.7), "char", 0.5, rot_z=a + math.pi / 2)


def _bilinear(p, c00, c10, c11, c01, k, slot, shade, under):
    # A saddle of k x k quads between four corners (a hyperbolic paraboloid when they don't lie flat).
    P = lambda u, v: Vector(c00) * (1 - u) * (1 - v) + Vector(c10) * u * (1 - v) + Vector(c11) * u * v + Vector(c01) * (1 - u) * v
    for i in range(k):
        for j in range(k):
            a, b, c, d = P(i / k, j / k), P((i + 1) / k, j / k), P((i + 1) / k, (j + 1) / k), P(i / k, (j + 1) / k)
            p.quad(a, b, c, d, slot, shade)
            p.quad(d, c, b, a, slot, under)


def house_membrane(p, lod):
    # A house of stretched sails for thick, buoyant air: a tall mast at the middle and four round
    # it, saddle-curved membranes (pulled high at two corners, low at the others) roofing a low
    # ring wall.
    n = 14 if lod == 0 else 9
    Rw = 4.0
    p.prism(_ring(Rw, n), -0.3, 2.0, "daub", _wall_shade(2.0), top=False)
    if lod == 0:
        p.prism(_ring(Rw, n)[::-1], -0.3, 2.0, "daub", 0.4, top=False)
    centre = (0.0, 0.0, 7.6)
    p.tube((0, 0, -0.3), centre, 0.22, 0.16, 6 if lod == 0 else 4, "timber", 0.7)
    masts = []
    for k in range(4):
        a = math.pi / 4 + k * math.pi / 2
        top = (math.cos(a) * 5.4, math.sin(a) * 5.4, 4.8)
        masts.append(top)
        p.tube((top[0], top[1], -0.3), top, 0.16, 0.12, 5 if lod == 0 else 3, "timber", 0.7)
    for k in range(4):
        a = k * math.pi / 2
        low = (math.cos(a) * (Rw + 0.1), math.sin(a) * (Rw + 0.1), 2.3)
        # Each sail spans the middle mast, two outer masts and the low point between them.
        A, B = masts[(k - 1) % 4], masts[k]
        _bilinear(p, centre, B, low, A, 3 if lod == 0 else 1, "cloth", 0.92, 0.45)
        if lod == 0:
            for q in (A, B):
                p.tube(q, (q[0] * 1.35, q[1] * 1.35, -0.2), 0.03, 0.03, 3, "rope", 0.8, cap=False)
    yd = -(Rw * math.cos(math.pi / n) + 0.04)
    p.quad((-0.55, yd, 0.0), (0.55, yd, 0.0), (0.55, yd, 1.8), (-0.55, yd, 1.8), "char", 0.45)


def house_chimney_mound(p, lod):
    # A house raised like a termite mound for a hot world: a tall, lumpy earth mound whose many
    # chimneys of different heights draw the heat up and out, rooms low inside, doors round its foot.
    n = 12 if lod == 0 else 8
    _lathe(p, [(4.0, -0.3), (3.8, 1.2), (3.0, 3.0), (2.0, 4.8), (1.1, 6.2), (0.6, 7.0)], n, "daub",
           lambda co: 0.5 + 0.45 * _clamp01(co.z / 7.0))
    rng = p.plan(7)
    stacks = [(0.0, 0.0, 6.8, 10.8, 0.5)]
    for k in range(5):
        a = 0.4 + k * 1.25
        d = rng.uniform(1.6, 2.6)
        zb = 7.0 * (1 - (d / 4.0) ** 1.2) - 0.6
        stacks.append((math.cos(a) * d, math.sin(a) * d, zb, zb + rng.uniform(1.8, 3.8), rng.uniform(0.32, 0.45)))
    for i, (x, y, z0, z1, r) in enumerate(stacks if lod == 0 else stacks[:3]):
        p.tube((x, y, z0), (x * 1.08, y * 1.08, z1), r * 1.4, r, 6 if lod == 0 else 4, "daub", lambda co, z1=z1: 0.6 + 0.4 * _clamp01(co.z / z1),
               cap=False)
        p.prism(_at(_ring(r * 0.85, 6 if lod == 0 else 4), x * 1.08, y * 1.08), z1 - 0.3, z1 - 0.15, "char", 0.3)
    if lod == 0:
        for k in range(7):
            a = rng.uniform(0, math.tau)
            zz = rng.uniform(0.5, 4.5)
            rr = 4.0 - 0.55 * zz
            p.blob((math.cos(a) * rr, math.sin(a) * rr, zz), rng.uniform(0.6, 1.0), 1, "daub", squash=0.8, rough=0.25, shade=0.75)
    c = math.cos(math.pi / n)
    for a in (-math.pi / 2, math.pi / 6):
        y = 4.0 * c - 0.05 + 0.07
        R = Matrix.Rotation(a + math.pi / 2, 3, 'Z')
        pts = [R @ Vector((x, -y, z)) for x, z in ((-0.5, 0.0), (0.5, 0.0), (0.5, 1.5), (0.0, 2.0), (-0.5, 1.5))]
        _poly(p, [tuple(v) for v in pts], "char", 0.45)


def house_cellular(p, lod):
    # A house of six-sided cells packed together like a comb, each its own room under a low dome:
    # thin air holds little warmth, so the rooms huddle and share their walls.
    s = 1.9
    rng = p.plan(8)
    cells = [(0, 0), (1, 0), (0, 1), (-1, 1), (-1, 0), (0, -1), (1, -1)]
    for q, r in cells:
        cx, cy = s * 1.5 * q, s * math.sqrt(3) * (r + q / 2)
        h = 5.0 if (q, r) == (0, 0) else rng.uniform(2.4, 4.0)
        hexa = [(cx + math.cos(k * math.pi / 3) * s * 0.99, cy + math.sin(k * math.pi / 3) * s * 0.99) for k in range(6)]
        p.prism(hexa, -0.3, h, "daub", lambda co, h=h: 0.55 + 0.45 * _clamp01(co.z / h), top=False)
        if lod == 0:
            _lathe(p, [(s * 0.99, h - 0.02), (s * 0.62, h + 0.5), (s * 0.25, h + 0.72), (0.0, h + 0.75)], 6, "thatch", 0.92, cx=cx, cy=cy, turn=0.0)
            p.tube((cx, cy, h + 0.7), (cx, cy, h + 1.0), 0.22, 0.18, 5, "paint", 0.9)
        else:
            _lathe(p, [(s * 0.99, h - 0.02), (0.0, h + 0.7)], 6, "thatch", 0.92, cx=cx, cy=cy, turn=0.0)
    cy0 = s * math.sqrt(3) * -1 - s * math.sqrt(3) / 2 * 0.99 - 0.03
    p.quad((-0.5, cy0, 0.0), (0.5, cy0, 0.0), (0.5, cy0, 1.8), (-0.5, cy0, 1.8), "char", 0.45)
    if lod == 0:
        for q, r in ((1, 0), (-1, 0), (1, -1), (-1, 1)):
            cx, cy = s * 1.5 * q, s * math.sqrt(3) * (r + q / 2)
            a = math.atan2(cy, cx)
            d = s * 0.99 * math.cos(math.pi / 6) + 0.04
            p.tube((cx + math.cos(a) * (d - 0.1), cy + math.sin(a) * (d - 0.1), 1.6), (cx + math.cos(a) * (d + 0.04), cy + math.sin(a) * (d + 0.04), 1.6),
                   0.35, 0.35, 6, "char", 0.4)


def house_sun_catcher(p, lod):
    # A house built as one great wedge under a sun that never moves: its whole roof a single slope
    # turned to the fixed sun and ribbed with fins, rising to a tall back wall; a disc on a mast
    # marks where the sun stands.
    w, d = 7.0, 7.0
    zf, zb = 2.4, 8.6
    y0, y1 = -d / 2, d / 2
    p.quad((-w / 2, y0, -0.3), (w / 2, y0, -0.3), (w / 2, y0, zf), (-w / 2, y0, zf), "daub", 0.85)
    p.quad((w / 2, y1, -0.3), (-w / 2, y1, -0.3), (-w / 2, y1, zb), (w / 2, y1, zb), "daub", 0.75)
    _poly(p, [(w / 2, y0, -0.3), (w / 2, y1, -0.3), (w / 2, y1, zb), (w / 2, y0, zf)], "daub", 0.8)
    _poly(p, [(-w / 2, y1, -0.3), (-w / 2, y0, -0.3), (-w / 2, y0, zf), (-w / 2, y1, zb)], "daub", 0.7)
    o = 0.5
    s = (zb - zf) / d
    R0, R1 = (-w / 2 - o, y0 - o, zf - s * o), (w / 2 + o, y0 - o, zf - s * o)
    R2, R3 = (w / 2 + o, y1 + 0.2, zb + s * 0.2), (-w / 2 - o, y1 + 0.2, zb + s * 0.2)
    p.quad(R0, R1, R2, R3, "thatch", 1.0)
    p.quad(R3, R2, R1, R0, "thatch", 0.35)
    for x in ((-2.6, -1.3, 0.0, 1.3, 2.6) if lod == 0 else (-2.0, 2.0)):
        L = math.hypot(d + o + 0.2, zb - zf + s * (o + 0.2))
        ang = math.atan2(zb - zf, d)
        p.box((x, 0.0 - (o - 0.2) / 2, (zf + zb) / 2 + 0.3), (0.12, L, 0.5), "paint", 0.9, tilt=(ang, 'X'))
    p.quad((-0.55, y0 - 0.02, 0.0), (0.55, y0 - 0.02, 0.0), (0.55, y0 - 0.02, 1.9), (-0.55, y0 - 0.02, 1.9), "char", 0.45)
    mx = w / 2 + 1.4
    p.tube((mx, 1.5, -0.3), (mx, 1.5, 11.5), 0.12, 0.09, 5 if lod == 0 else 3, "timber", 0.7)
    p.tube((mx, 1.38, 10.4), (mx, 1.62, 10.4), 1.5, 1.5, 12 if lod == 0 else 8, "paint", 0.92)
    if lod == 0:
        for x in (-2.2, 2.2):
            p.box((x, y0 - 0.03, 1.4), (0.8, 0.06, 0.6), "char", 0.5)
        p.box((0, y1 + 0.03, 6.0), (2.4, 0.06, 0.6), "char", 0.5)


def _helix_ramp(p, lod, r_in, r_out, z0, z1, turns, start, slot, posts=False):
    # A ramp winding up round a tower: its top, underside and outer edge.
    S = int((24 if lod == 0 else 12) * turns / 2.2) + 2
    pts = []
    for i in range(S + 1):
        th = start + turns * math.tau * i / S
        z = z0 + (z1 - z0) * i / S
        c, s_ = math.cos(th), math.sin(th)
        pts.append(((c * r_in, s_ * r_in, z), (c * r_out, s_ * r_out, z)))
    for i in range(S):
        (a_in, a_out), (b_in, b_out) = pts[i], pts[i + 1]
        p.quad(a_in, a_out, b_out, b_in, slot, 0.9)
        dn = lambda v: (v[0], v[1], v[2] - 0.28)
        p.quad(dn(b_in), dn(b_out), dn(a_out), dn(a_in), slot, 0.35)
        p.quad(dn(a_out), dn(b_out), b_out, a_out, slot, 0.7)
        if posts and lod == 0 and i % 3 == 0:
            p.tube(a_out, (a_out[0], a_out[1], a_out[2] + 0.95), 0.05, 0.05, 3, "timber", 0.7, cap=False)


def house_helix(p, lod):
    # A tower house wound round by its own ramp: one turning way climbs the outside to rooms stacked
    # inside, under a steep cone; a people with no Earth's habits builds its stair outside.
    n = 12 if lod == 0 else 8
    R = 2.4
    _lathe(p, [(R, -0.3), (R, 9.0)], n, "daub", lambda co: 0.6 + 0.4 * _clamp01(co.z / 9.0))
    _cone(p, R + 0.9, 8.8, 12.4, n, under=lod == 0)
    p.tube((0, 0, 12.2), (0, 0, 13.2), 0.14, 0.03, 4, "paint", 0.9)
    _helix_ramp(p, lod, R + 0.02, R + 1.25, 0.2, 8.6, 2.2, -math.pi / 2 + 0.55, "timber", posts=True)
    yd = -(R * math.cos(math.pi / n) + 0.04)
    p.quad((-0.45, yd, 0.0), (0.45, yd, 0.0), (0.45, yd, 1.8), (-0.45, yd, 1.8), "char", 0.45)
    if lod == 0:
        for k in range(6):
            th = -math.pi / 2 + 0.55 + 2.2 * math.tau * (k + 0.5) / 6
            z = 0.2 + 8.4 * (k + 0.5) / 6 + 0.9
            q = Vector((math.cos(th) * (R + 0.03), math.sin(th) * (R + 0.03), z))
            p.box(q, (0.5, 0.06, 0.9), "char", 0.5, rot_z=th + math.pi / 2)


def granary_pod_mast(p, lod):
    # A granary for light gravity: a tall mast with yards across it and the grain kept in teardrop
    # pods hung from the yards' ends, out of reach of anything that climbs.
    p.tube((0, 0, -0.4), (0, 0, 10.0), 0.3, 0.2, 6 if lod == 0 else 4, "timber", 0.7)
    n = 8 if lod == 0 else 6
    for z, along in ((8.6, 0), (7.0, 1)):
        a = (3.2, 0, z) if along == 0 else (0, 3.2, z)
        b = (-3.2, 0, z) if along == 0 else (0, -3.2, z)
        p.tube(a, b, 0.12, 0.12, 4 if lod == 0 else 3, "timber", 0.7)
        for end in (a, b):
            zt = z - 0.9
            p.tube(end, (end[0], end[1], zt), 0.03, 0.03, 3, "rope", 0.8, cap=False)
            _lathe(p, [(0.0, zt - 3.0), (0.7, zt - 2.6), (1.0, zt - 1.6), (0.7, zt - 0.6), (0.0, zt)], n, "daub",
                   lambda co, zt=zt: 0.6 + 0.4 * _clamp01((co.z - zt + 3.0) / 3.0), cx=end[0], cy=end[1])
            if lod == 0:
                _lathe(p, [(1.03, zt - 1.75), (1.03, zt - 1.45)], n, "rope", 0.8, cx=end[0], cy=end[1])
    if lod == 0:
        for k in range(3):
            a = k * math.tau / 3 + 0.4
            p.tube((0, 0, 9.6), (math.cos(a) * 5.0, math.sin(a) * 5.0, -0.2), 0.03, 0.03, 3, "rope", 0.8, cap=False)


def granary_bunker(p, lod):
    # A granary pressed into the ground: a long, low vault of earth over stone, its ends faced in
    # stone and a sloping hatch for its door, for a world where anything raised is a burden.
    L, R, zc = 6.0, 2.0, -0.5
    k = 7 if lod == 0 else 4
    prof = [(math.cos(math.pi - math.pi * i / k) * R, zc + math.sin(math.pi - math.pi * i / k) * R) for i in range(k + 1)]
    x0, x1 = -L / 2, L / 2
    for i in range(k):
        (ya, za), (yb, zb) = prof[i], prof[i + 1]
        p.quad((x1, ya, za), (x1, yb, zb), (x0, yb, zb), (x0, ya, za), "soil", 0.55 + 0.4 * _clamp01((za + zb) / 3.0))
    _poly(p, [(x0, y, z) for y, z in prof], "stone", 0.75, flip=True)
    _poly(p, [(x1, y, z) for y, z in prof], "stone", 0.7)
    ys = -R * 0.72
    p.quad((-0.7, ys - 1.0, 0.0), (0.7, ys - 1.0, 0.0), (0.7, ys, 0.95), (-0.7, ys, 0.95), "timber", 0.8)
    for sx in (-1, 1):
        p.box((sx * 0.85, ys - 0.5, 0.35), (0.3, 1.2, 0.8), "stone", 0.75)
    if lod == 0:
        for x in (-1.8, 1.8):
            p.tube((x, 0, zc + R - 0.1), (x, 0, zc + R + 0.55), 0.22, 0.18, 5, "stone", 0.8)


def granary_helix_silo(p, lod):
    # A tall bottle silo wound round with a spiral ledge, its neck closed by a cap: grain is carried
    # up the spiral, poured in at the top and drawn out at the foot.
    n = 12 if lod == 0 else 8
    _lathe(p, [(1.7, -0.3), (1.95, 1.5), (1.95, 4.6), (1.4, 6.0), (0.7, 6.8), (0.7, 7.6)], n, "daub",
           lambda co: 0.55 + 0.45 * _clamp01(co.z / 7.6))
    _cone(p, 1.05, 7.5, 8.5, n, under=lod == 0)
    _helix_ramp(p, lod, 1.95, 2.5, 0.4, 4.5, 1.5, -math.pi / 2 + 0.6, "paint")
    yd = -(1.7 * math.cos(math.pi / n) + 0.06)
    p.quad((-0.4, yd, 0.0), (0.4, yd, 0.0), (0.4, yd - 0.05, 1.1), (-0.4, yd - 0.05, 1.1), "char", 0.45)


def boat_disc_raft(p, lod):
    # A round raft under a round sail: in thick air a broad disc of sail drives a boat with no bow
    # at all, turned by the paddles round its rim.
    n = 12 if lod == 0 else 8
    p.tube((0, 0, 0.0), (0, 0, 0.5), 3.2, 3.2, n, "timber", 0.75)
    p.prism(_ring(3.25, n), 0.45, 0.75, "bark", 0.6, top=False)
    p.tube((0, 0, 0.4), (0, 0, 8.0), 0.15, 0.1, 5 if lod == 0 else 3, "bark", 0.8)
    cz, Rs = 4.9, 2.7
    m = 10 if lod == 0 else 6
    rim = [Vector((math.cos(i * math.tau / m) * Rs, 0.25, cz + math.sin(i * math.tau / m) * Rs)) for i in range(m)]
    c = Vector((0, 0.25, cz))
    for i in range(m):
        p.tri(c, rim[i], rim[(i + 1) % m], "cloth", 0.88 if i % 2 else 0.8, both=True)
    if lod == 0:
        for q in rim:
            p.tube(c, q, 0.04, 0.03, 3, "bark", 0.65, cap=False)
        for a in (0.3, 1.9, 3.5, 5.1):
            p.box((math.cos(a) * 3.5, math.sin(a) * 3.5, 0.55), (0.2, 1.4, 0.05), "timber", 0.8, rot_z=a, tilt=(0.4, 'X'))
        for k in range(3):
            p.box((-1.2 + k * 1.2, -1.6 + (k % 2) * 0.5, 0.85), (0.8, 0.7, 0.7), "rope" if k % 2 else "grain", 0.8)


def boat_wing_sail(p, lod):
    # A twin-hulled boat with a rigid wing for a sail: two slim hulls joined by a deck and the wing
    # standing tall and stiff as a blade, for winds that never turn or air that barely pushes.
    seg = 6 if lod == 0 else 4
    for sx in (-1.8, 1.8):
        p.tube((sx, -5.0, 0.35), (sx, -1.0, 0.3), 0.15, 0.5, seg, "timber", 0.75)
        p.tube((sx, -1.0, 0.3), (sx, 2.5, 0.35), 0.5, 0.42, seg, "timber", 0.8, cap=False)
        p.tube((sx, 2.5, 0.35), (sx, 5.2, 0.7), 0.42, 0.06, seg, "timber", 0.85)
    p.box((0, -0.3, 0.85), (4.0, 3.6, 0.16), "timber", 0.82)
    foil = [(0.0, 1.3), (-0.28, 0.6), (-0.22, -0.6), (0.0, -1.5), (0.22, -0.6), (0.28, 0.6)]
    p.prism(_at(foil, 0, -0.2), 0.9, 10.5, "cloth", lambda co: 0.7 + 0.3 * _clamp01(co.z / 10.5))
    p.prism(_at([(0.0, -0.1), (-0.12, -0.5), (0.0, -1.1), (0.12, -0.5)], 0, -1.75), 1.2, 9.5, "paint", 0.85)
    if lod == 0:
        for z in (3.5, 6.5, 9.5):
            p.box((0, -0.2, z), (0.62, 2.9, 0.06), "paint", 0.9)
        for sx in (-1.8, 1.8):
            p.tube((sx, 0.0, 0.9), (0, -0.2, 9.0), 0.02, 0.02, 3, "rope", 0.85, cap=False)


# --- Livestock: the herds peoples keep, in the pens their villages already have -------------
#
# Each pen variant is an enclosure built the way the people who keep that animal build one, with
# a small herd standing in it; game/scripts/places_view.gd picks the pen by the village's land
# (and, on a planet unlike Earth, by its traits) in place of the plain pen, so herds show with no
# model added to the land. Thirteen are Earth's animals; six are beasts only another world would
# breed. An animal is drawn in its own frame (x across, y forward along the spine, z up, metres
# of life) and set in the pen at the figures' diorama scale, BEAST_SCALE times life. Everything a
# herd's layout or an animal's pose draws comes from the plan, before any LOD branch, so LOD0 and
# LOD1 stand the same herd in the same places.

BEAST_SCALE = 1.3


def _frame(cx, cy, rot, s=BEAST_SCALE, lift=0.0):
    R = Matrix.Rotation(rot, 3, 'Z')
    def F(x, y, z):
        v = R @ Vector((x * s, y * s, z * s))
        return Vector((cx + v.x, cy + v.y, v.z + lift))
    F.s = s
    return F


def _ell(p, F, c, radii, slot, lod, pitch=0.0, seg=None, rough=0.0, lo=0.62, hi=1.0, sway=0.0):
    # An ellipsoid in the animal's frame, pitched about x (nose up > 0), shaded belly to back.
    from mathutils import noise
    u, v = seg if seg else ((8, 5) if lod == 0 else (5, 3))
    r = bmesh.ops.create_uvsphere(p.bm, u_segments=u, v_segments=v, radius=1.0)
    Rx = Matrix.Rotation(pitch, 3, 'X')
    c = Vector(c)
    for vt in r["verts"]:
        d = vt.co.copy()
        k = 1.0 + (rough * noise.noise(d * 2.7 + c * 3.1) if rough else 0.0)
        vt.co = F(*(Rx @ Vector((d.x * radii[0] * k, d.y * radii[1] * k, d.z * radii[2] * k)) + c))
    zs = [vt.co.z for vt in r["verts"]]
    z0, z1 = min(zs), max(zs)
    return p.paint(p.faces_of(r["verts"]), slot, lambda co: lo + (hi - lo) * _clamp01((co.z - z0) / max(z1 - z0, 1e-3)),
                   sway, True)


def _head_seg(lod):
    return (6, 4) if lod == 0 else (4, 3)


def _limb(p, F, pts, r0, r1, lod, slot, shade=0.6, sway=0.0):
    # A tapered limb (leg, neck, horn, tail) along points in the animal's frame.
    s = F.s
    _path_tube(p, [F(*q) for q in pts], r0 * s, r1 * s, 4 if lod == 0 else 3, slot, shade, sway)


def _legs(p, F, lod, x, yf, yb, top, r, slot, shade=0.55, splay=0.0):
    for y in (yf, yb):
        for sx in (-1, 1):
            _limb(p, F, [(sx * x, y, top), (sx * (x + splay), y, 0.0)], r, r * 0.7, lod, slot, shade)


def _pair(p, F, lod, pts, r0, r1, slot, shade=0.85):
    # A pair of horns, ears or antler beams: pts on the right side, mirrored to the left.
    for sx in (-1, 1):
        _limb(p, F, [(sx * q[0], q[1], q[2]) for q in pts], r0, r1, lod, slot, shade)


def _herd(p, lod, beast, n, rng, coats, R=4.4, gap=2.6, keep=(), face=None, spread=0.9, scale=BEAST_SCALE, **kw):
    # n animals at places in the pen at least `gap` apart, clear of `keep` circles (x, y, r), facing
    # about one way (± spread), each with a coat from `coats`.
    face = rng.uniform(0.0, math.tau) if face is None else face
    placed = []
    for _ in range(600):
        if len(placed) == n:
            break
        a, d = rng.uniform(0.0, math.tau), R * math.sqrt(rng.random())
        x, y = math.cos(a) * d, math.sin(a) * d
        if any((x - q[0]) ** 2 + (y - q[1]) ** 2 < gap * gap for q in placed):
            continue
        if any((x - k[0]) ** 2 + (y - k[1]) ** 2 < k[2] ** 2 for k in keep):
            continue
        placed.append((x, y))
    for x, y in placed:
        rot = face + rng.uniform(-spread, spread)
        coat = coats[rng.randrange(len(coats))]
        beast(p, _frame(x, y, rot, scale), lod, coat, rng, **kw)
    return placed


def _graze(rng, share=0.4):
    return rng.random() < share


# The animals. `coat` is (main slot, second slot or None): a patch, a face, a mane.

def cattle(p, F, lod, coat, rng, zebu=False):
    # Cattle: a deep body on straight legs, short horns; the zebu of the hot lands with the hump on
    # its shoulders, a dewlap under its throat, drooping ears and horns that sweep up.
    main, patch = coat
    graze = _graze(rng)
    _ell(p, F, (0, 0, 1.0), (0.34 if zebu else 0.36, 0.92, 0.4), main, lod)
    if patch:
        _ell(p, F, (0, -0.35, 1.04), (0.38, 0.36, 0.37), patch, lod, seg=(8, 4) if lod == 0 else (5, 3))
    if zebu:
        _ell(p, F, (0, 0.52, 1.44), (0.17, 0.26, 0.27), main, lod, seg=_head_seg(lod))
    _legs(p, F, lod, 0.2, 0.6, -0.62, 0.95, 0.085, main)
    if graze:
        _limb(p, F, [(0, 0.72, 1.08), (0, 1.0, 0.62)], 0.24, 0.17, lod, main, 0.7)
        hc, pitch = (0, 1.08, 0.38), -1.25
        hb = (0, 1.0, 0.6)
    else:
        _limb(p, F, [(0, 0.72, 1.1), (0, 1.02, 1.1)], 0.24, 0.18, lod, main, 0.75)
        hc, pitch = (0, 1.24, 1.0), -0.5
        hb = (0, 1.08, 1.17)
    _ell(p, F, hc, (0.15, 0.3, 0.16), main, lod, pitch=pitch, seg=_head_seg(lod))
    bx, by, bz = hb
    if zebu:
        _pair(p, F, lod, [(0.1, by, bz), (0.2, by + 0.02, bz + 0.15), (0.24, by - 0.04, bz + 0.38)], 0.045, 0.015, "cloth")
        if lod == 0:
            _pair(p, F, lod, [(0.12, by + 0.04, bz - 0.06), (0.26, by + 0.08, bz - 0.24)], 0.045, 0.03, main, 0.65)
            p.tri(F(0, 0.8, 0.95), F(0, 1.06 if not graze else 0.98, 1.0 if not graze else 0.55), F(0, 0.88, 0.58), main, 0.6, both=True)
    else:
        _pair(p, F, lod, [(0.1, by, bz), (0.26, by + 0.04, bz + 0.04), (0.33, by + 0.1, bz + 0.16)], 0.045, 0.015, "cloth")
    _limb(p, F, [(0, -0.88, 1.2), (0, -0.98, 0.45)], 0.03, 0.02, lod, main, 0.6)
    if lod == 0:
        _ell(p, F, (0, -0.98, 0.42), (0.05, 0.05, 0.1), "char", lod, seg=(4, 3))


def buffalo(p, F, lod, coat, rng, wallow=False):
    # Water buffalo: broad, low and dark, its horns great crescents swept back along its neck.
    main, patch = coat
    graze = _graze(rng, 0.3)
    z = -0.55 if wallow else 0.0      # lying in the wallow, half sunk
    _ell(p, F, (0, 0, 0.92 + z), (0.42, 0.95, 0.42), main, lod)
    if not wallow:
        _legs(p, F, lod, 0.23, 0.58, -0.6, 0.85, 0.1, main, 0.5)
    hy, hz = (1.15, 0.45) if graze and not wallow else (1.2, 0.86 + z)
    _limb(p, F, [(0, 0.72, 1.0 + z), (0, 1.02, hz + 0.05)], 0.26, 0.2, lod, main, 0.65)
    _ell(p, F, (0, hy, hz), (0.17, 0.3, 0.17), main, lod, pitch=-0.25 if not graze else -1.0, seg=_head_seg(lod))
    by, bz = hy - 0.1, hz + 0.16
    _pair(p, F, lod, [(0.1, by, bz), (0.42, by - 0.02, bz - 0.02), (0.62, by - 0.22, bz + 0.1), (0.5, by - 0.4, bz + 0.26)],
          0.075, 0.02, "rock", 0.8)
    if patch and lod == 0:
        _ell(p, F, (0, 0.85, 0.78 + z), (0.2, 0.18, 0.12), patch, lod, seg=(4, 3))   # the pale chevron at the throat
    if not wallow:
        _limb(p, F, [(0, -0.9, 1.1), (0, -1.0, 0.4)], 0.03, 0.02, lod, main, 0.55)


def yak(p, F, lod, coat, rng):
    # Yak: a hump of shoulder, a skirt of long hair hanging nearly to the ground, a bushy tail.
    main, patch = coat
    graze = _graze(rng, 0.5)
    _ell(p, F, (0, 0, 1.0), (0.38, 0.85, 0.42), main, lod)
    _ell(p, F, (0, 0.45, 1.28), (0.3, 0.38, 0.28), main, lod, seg=_head_seg(lod))
    _ell(p, F, (0, -0.02, 0.66), (0.43, 0.9, 0.38), patch or main, lod, rough=0.14, lo=0.42, hi=0.75)
    _legs(p, F, lod, 0.22, 0.52, -0.55, 0.5, 0.09, "char", 0.45)
    hc = (0, 1.02, 0.42) if graze else (0, 1.04, 0.8)
    _limb(p, F, [(0, 0.72, 1.0), (0, hc[1] - 0.1, hc[2] + 0.08)], 0.26, 0.2, lod, main, 0.6)
    _ell(p, F, hc, (0.16, 0.26, 0.17), main, lod, pitch=-1.0 if graze else -0.55, seg=_head_seg(lod))
    by, bz = hc[1] - 0.08, hc[2] + 0.16
    _pair(p, F, lod, [(0.1, by, bz), (0.3, by + 0.02, bz + 0.05), (0.36, by + 0.06, bz + 0.3)], 0.05, 0.015, "cloth")
    _ell(p, F, (0, -0.92, 0.82), (0.09, 0.09, 0.32), patch or main, lod, seg=(4, 3), rough=0.1)


def sheep(p, F, lod, coat, rng):
    # Sheep: a fleece on thin legs, the head small and dark or pale at its front.
    wool, face = coat
    graze = _graze(rng, 0.55)
    _ell(p, F, (0, 0, 0.68), (0.3, 0.48, 0.3), wool, lod, rough=0.18, lo=0.7)
    _legs(p, F, lod, 0.13, 0.28, -0.28, 0.46, 0.04, face, 0.5)
    hc, pitch = ((0, 0.58, 0.3), -1.2) if graze else ((0, 0.56, 0.74), -0.5)
    _ell(p, F, hc, (0.09, 0.17, 0.1), face, lod, pitch=pitch, seg=_head_seg(lod))
    if lod == 0:
        _pair(p, F, lod, [(0.06, hc[1] - 0.08, hc[2] + 0.06), (0.17, hc[1] - 0.1, hc[2] + 0.04)], 0.03, 0.02, face, 0.6)


def goat(p, F, lod, coat, rng):
    # Goat: lean and sure-footed, the tail cocked up, horns swept back, a beard.
    main, patch = coat
    graze = _graze(rng, 0.45)
    _ell(p, F, (0, 0, 0.72), (0.2, 0.46, 0.24), main, lod)
    if patch:
        _ell(p, F, (0, 0.25, 0.74), (0.22, 0.24, 0.23), patch, lod, seg=_head_seg(lod))
    _legs(p, F, lod, 0.11, 0.3, -0.3, 0.62, 0.04, main, 0.5)
    if graze:
        _limb(p, F, [(0, 0.36, 0.8), (0, 0.55, 0.42)], 0.1, 0.07, lod, main, 0.7)
        hc, pitch = (0, 0.62, 0.28), -1.2
    else:
        _limb(p, F, [(0, 0.36, 0.82), (0, 0.52, 1.0)], 0.1, 0.07, lod, main, 0.75)
        hc, pitch = (0, 0.62, 1.0), -0.5
    _ell(p, F, hc, (0.08, 0.18, 0.09), main, lod, pitch=pitch, seg=_head_seg(lod))
    by, bz = hc[1] - 0.08, hc[2] + 0.08
    _pair(p, F, lod, [(0.04, by, bz), (0.07, by - 0.08, bz + 0.18), (0.1, by - 0.22, bz + 0.16)], 0.03, 0.01, "rock", 0.7)
    _limb(p, F, [(0, -0.44, 0.85), (0, -0.52, 0.98)], 0.035, 0.02, lod, main, 0.8)
    if lod == 0 and not graze:
        _limb(p, F, [(0, hc[1] + 0.06, hc[2] - 0.1), (0, hc[1] + 0.06, hc[2] - 0.24)], 0.03, 0.01, "char", 0.5)


def horse(p, F, lod, coat, rng):
    # Horse: long legs, an arched neck with its mane, a flowing tail.
    main, mane = coat
    graze = _graze(rng, 0.4)
    _ell(p, F, (0, 0, 1.25), (0.3, 0.78, 0.35), main, lod)
    _legs(p, F, lod, 0.15, 0.52, -0.55, 1.15, 0.07, main, 0.5)
    if graze:
        neck = [(0, 0.6, 1.32), (0, 0.95, 0.8)]
        hc, pitch = (0, 1.1, 0.4), -1.35
        crest = [(0, 0.5, 1.5), (0, 0.92, 0.95)]
    else:
        neck = [(0, 0.6, 1.35), (0, 0.9, 1.85)]
        hc, pitch = (0, 1.08, 1.78), -1.0
        crest = [(0, 0.5, 1.52), (0, 0.84, 2.02)]
    _limb(p, F, neck, 0.19, 0.12, lod, main, 0.75)
    _ell(p, F, hc, (0.1, 0.3, 0.12), main, lod, pitch=pitch, seg=_head_seg(lod))
    _limb(p, F, crest, 0.06, 0.04, lod, mane, 0.6)
    _limb(p, F, [(0, -0.74, 1.45), (0, -0.86, 1.1), (0, -0.88, 0.62)], 0.08, 0.035, lod, mane, 0.6)
    if lod == 0:
        _pair(p, F, lod, [(0.05, crest[1][1] + 0.02, crest[1][2] - 0.02), (0.07, crest[1][1] + 0.06, crest[1][2] + 0.12)],
              0.025, 0.01, main, 0.7)


def camel(p, F, lod, coat, rng, humps=1, couched=False):
    # Camel: the dromedary of the hot deserts with one hump, the shaggy bactrian of the cold
    # deserts with two; standing, or couched with its legs folded under.
    main, shag = coat
    graze = False if couched else _graze(rng, 0.25)
    z = 0.42 if couched else 1.65
    _ell(p, F, (0, 0, z), (0.32, 0.72, 0.34), main, lod)
    if humps == 1:
        _ell(p, F, (0, -0.02, z + 0.3), (0.24, 0.38, 0.32), main, lod, seg=_head_seg(lod))
    else:
        for hy in (0.28, -0.32):
            _ell(p, F, (0, hy, z + 0.28), (0.2, 0.22, 0.3), shag or main, lod, seg=_head_seg(lod), rough=0.1)
    if couched:
        for sx in (-1, 1):
            _ell(p, F, (sx * 0.22, 0.1, 0.14), (0.14, 0.55, 0.14), main, lod, seg=(4, 3), lo=0.5, hi=0.8)
        neck = [(0, 0.58, 0.52), (0, 0.9, 0.75), (0, 1.0, 1.3)]
        hc = (0, 1.12, 1.35)
    else:
        _legs(p, F, lod, 0.17, 0.52, -0.55, 1.5, 0.065, main, 0.55)
        if graze:
            neck = [(0, 0.58, 1.6), (0, 1.05, 1.2), (0, 1.25, 0.6)]
            hc = (0, 1.35, 0.42)
        else:
            neck = [(0, 0.58, 1.6), (0, 1.0, 1.3), (0, 1.22, 1.55), (0, 1.3, 1.95)]
            hc = (0, 1.4, 2.0)
    _limb(p, F, neck, 0.13, 0.08, lod, main, 0.75)
    _ell(p, F, hc, (0.09, 0.24, 0.1), main, lod, pitch=-1.1 if graze else 0.05, seg=_head_seg(lod))
    if humps == 2 and lod == 0:
        _ell(p, F, (0, 0.72, z + 0.02 if couched else z - 0.1), (0.16, 0.2, 0.22), shag or main, lod, seg=(4, 3), rough=0.15)


def llama(p, F, lod, coat, rng):
    # Llama: woolly, a long upright neck, ears like bananas, coloured tassels in its ears.
    main, patch = coat
    tassel = rng.random() < 0.6
    _ell(p, F, (0, 0, 1.0), (0.22, 0.5, 0.27), main, lod, rough=0.14)
    if patch:
        _ell(p, F, (0, -0.2, 1.04), (0.24, 0.26, 0.25), patch, lod, seg=_head_seg(lod))
    _legs(p, F, lod, 0.12, 0.32, -0.32, 0.82, 0.05, main, 0.55)
    _limb(p, F, [(0, 0.4, 1.06), (0, 0.5, 1.64)], 0.12, 0.09, lod, main, 0.8)
    _ell(p, F, (0, 0.62, 1.68), (0.07, 0.17, 0.08), main, lod, pitch=-0.15, seg=_head_seg(lod))
    _pair(p, F, lod, [(0.04, 0.53, 1.74), (0.07, 0.5, 1.9)], 0.025, 0.02, main, 0.8)
    if lod == 0:
        if tassel:
            for sx in (-1, 1):
                _ell(p, F, (sx * 0.08, 0.5, 1.92), (0.035, 0.035, 0.04), "paint", lod, seg=(4, 3))
        _ell(p, F, (0, -0.5, 1.1), (0.05, 0.06, 0.08), main, lod, seg=(4, 3))


def reindeer(p, F, lod, coat, rng):
    # Reindeer: grey-brown with a pale ruff at the throat, antlers swept back and up.
    main, ruff = coat
    graze = _graze(rng, 0.5)
    big = rng.random() < 0.6
    _ell(p, F, (0, 0, 1.02), (0.24, 0.62, 0.3), main, lod)
    _legs(p, F, lod, 0.13, 0.42, -0.42, 0.9, 0.05, main, 0.5)
    if graze:
        _limb(p, F, [(0, 0.48, 1.1), (0, 0.72, 0.55)], 0.16, 0.1, lod, main, 0.7)
        hc, pitch = (0, 0.82, 0.35), -1.2
    else:
        _limb(p, F, [(0, 0.48, 1.12), (0, 0.72, 1.38)], 0.16, 0.1, lod, main, 0.75)
        hc, pitch = (0, 0.86, 1.35), -0.55
    _ell(p, F, (0, 0.58, 1.0 if not graze else 0.85), (0.15, 0.2, 0.2), ruff, lod, seg=_head_seg(lod), rough=0.1)
    _ell(p, F, hc, (0.08, 0.22, 0.1), main, lod, pitch=pitch, seg=_head_seg(lod))
    k = 1.0 if big else 0.6
    bx, by, bz = 0.05, hc[1] - 0.1, hc[2] + 0.08
    beam = [(bx, by, bz), (0.22 * k + bx, by - 0.08 * k, bz + 0.3 * k), (0.3 * k + bx, by - 0.3 * k, bz + 0.6 * k),
            (0.2 * k + bx, by - 0.42 * k, bz + 0.88 * k)]
    _pair(p, F, lod, beam if lod == 0 else [beam[0], beam[2], beam[3]], 0.035, 0.015, "bark", 0.7)
    if lod == 0:
        for t, (q, d) in enumerate(((beam[1], (0.02, 0.22, 0.12)), (beam[2], (0.06, 0.18, 0.16)))):
            _pair(p, F, lod, [q, (q[0] + d[0] * k, q[1] + d[1] * k, q[2] + d[2] * k)], 0.02, 0.01, "bark", 0.7)
    _ell(p, F, (0, -0.62, 1.1), (0.05, 0.05, 0.07), ruff, lod, seg=(4, 3))


def pig(p, F, lod, coat, rng):
    # Pig: round, low, a snout to the ground, ears flopped forward.
    main, band = coat
    graze = _graze(rng, 0.6)
    _ell(p, F, (0, 0, 0.5), (0.27, 0.5, 0.27), main, lod)
    if band:
        _ell(p, F, (0, 0.18, 0.52), (0.29, 0.14, 0.28), band, lod, seg=_head_seg(lod))
    _legs(p, F, lod, 0.14, 0.3, -0.3, 0.32, 0.06, main, 0.5)
    hc, pitch = ((0, 0.56, 0.32), -0.6) if graze else ((0, 0.56, 0.46), -0.2)
    _ell(p, F, hc, (0.16, 0.2, 0.16), main, lod, pitch=pitch, seg=_head_seg(lod))
    sy, sz = hc[1] + 0.16, hc[2] - (0.12 if graze else 0.05)
    _limb(p, F, [(0, sy, sz), (0, sy + 0.1, sz - (0.08 if graze else 0.02))], 0.07, 0.065, lod, "daub", 0.75)
    if lod == 0:
        for sx in (-1, 1):
            p.tri(F(sx * 0.05, hc[1] - 0.04, hc[2] + 0.13), F(sx * 0.17, hc[1] - 0.06, hc[2] + 0.1),
                  F(sx * 0.13, hc[1] + 0.1, hc[2] + 0.02), main, 0.75, both=True)
        _limb(p, F, [(0, -0.5, 0.55), (0, -0.56, 0.62)], 0.02, 0.015, lod, main, 0.7)


def goose(p, F, lod, coat, rng):
    # A goose: a body, a long neck, an orange bill.
    main, _ = coat
    peck = _graze(rng, 0.4)
    _ell(p, F, (0, 0, 0.28), (0.12, 0.22, 0.12), main, lod, seg=(6, 4) if lod == 0 else (4, 3))
    top = (0, 0.24, 0.3) if peck else (0, 0.2, 0.56)
    _limb(p, F, [(0, 0.14, 0.32), top], 0.04, 0.03, lod, main, 0.85)
    _ell(p, F, top, (0.04, 0.07, 0.04), main, lod, seg=(4, 3))
    if lod == 0:
        _limb(p, F, [(0, top[1] + 0.05, top[2]), (0, top[1] + 0.12, top[2] - 0.02)], 0.02, 0.01, "paint", 0.9)


# Beasts of other worlds. Each is a herd animal still (legs, a head that grazes, a coat that can be
# shorn or milked) but built to a planet Earth's animals never had to live on.

def stiltback(p, F, lod, coat, rng):
    # Light gravity: a small barrel of a body held high on four legs bent like a harvestman's,
    # its neck hanging all the way down to graze; fan ears for shedding heat.
    main, band = coat
    graze = _graze(rng, 0.6)
    _ell(p, F, (0, 0, 2.6), (0.3, 0.5, 0.28), main, lod)
    if lod == 0:
        for y in (0.2, -0.15):
            _ell(p, F, (0, y, 2.6), (0.31, 0.08, 0.29), band, lod, seg=(8, 4))
    for sy in (-1, 1):
        for sx in (-1, 1):
            _limb(p, F, [(sx * 0.18, sy * 0.3, 2.5), (sx * 0.75, sy * 0.75, 3.0), (sx * 0.98, sy * 1.0, 0.0)], 0.045, 0.025, lod, band, 0.6)
    if graze:
        neck = [(0, 0.45, 2.65), (0, 1.05, 2.85), (0, 1.45, 2.2), (0, 1.55, 1.0), (0, 1.5, 0.35)]
        hc, pitch = (0, 1.5, 0.2), -1.3
    else:
        neck = [(0, 0.45, 2.7), (0, 0.8, 3.25), (0, 0.95, 3.6)]
        hc, pitch = (0, 1.08, 3.62), -0.2
    _limb(p, F, neck if lod == 0 else [neck[0], neck[len(neck) // 2], neck[-1]], 0.08, 0.045, lod, main, 0.8)
    _ell(p, F, hc, (0.08, 0.16, 0.08), main, lod, pitch=pitch, seg=_head_seg(lod))
    if lod == 0:
        for sx in (-1, 1):
            a, b = F(sx * 0.05, hc[1] - 0.06, hc[2] + 0.04), F(sx * 0.3, hc[1] - 0.18, hc[2] + 0.2)
            p.tri(a, b, F(sx * 0.26, hc[1] + 0.06, hc[2] + 0.1), "cloth", 0.85, both=True)


def driftbag(p, F, lod, coat, rng):
    # Thick air: a grazer that floats, a bag of gas the size of a cart with fins along its sides,
    # browsing with the tendrils it trails; kept on a tether from a stake, like a kite.
    main, vein = coat
    h = 2.9 + 1.1 * rng.random()
    lean = rng.uniform(-0.25, 0.25)
    _ell(p, F, (0, 0, h), (0.65, 0.85, 0.55), main, lod, pitch=lean, lo=0.55, sway=0.25)
    if lod == 0:
        for y in (0.3, -0.2):
            _ell(p, F, (0, y, h), (0.67, 0.1, 0.57), vein, lod, seg=(8, 4), pitch=lean, sway=0.25)
    _ell(p, F, (0, 0.55, h - 0.42), (0.16, 0.18, 0.16), "daub", lod, seg=_head_seg(lod), sway=0.3)
    for sx in (-1, 1):
        p.tri(F(sx * 0.6, 0.4, h), F(sx * 1.15, -0.1, h + 0.05), F(sx * 0.62, -0.45, h), vein, 0.85, sway=0.5, both=True)
    for k in range(5 if lod == 0 else 3):
        a = k * math.tau / (5 if lod == 0 else 3)
        x0, y0 = math.cos(a) * 0.2, 0.45 + math.sin(a) * 0.15
        _limb(p, F, [(x0, y0, h - 0.5), (x0 * 1.4, y0 + 0.1, h - 1.2), (x0 * 1.6, y0 + 0.05, h - 1.9)], 0.035, 0.015, lod,
              "daub", 0.7, sway=1.0)
    p.tube(F(0.9, -0.7, -0.3), F(0.9, -0.7, 1.0), 0.07 * F.s, 0.05 * F.s, 4 if lod == 0 else 3, "timber", 0.7)
    p.tube(F(0.9, -0.7, 0.95), F(0, -0.1, h - 0.52), 0.015 * F.s, 0.015 * F.s, 3, "rope", 0.8, cap=False)


def shellback(p, F, lod, coat, rng):
    # Heavy gravity: a low dome of shell on six stubby legs, its weight carried close to the
    # ground; the head flat and wide, the eyes on stalks to see over the herd.
    shell, skin = coat
    _ell(p, F, (0, 0, 0.42), (0.85, 1.05, 0.5), shell, lod, lo=0.5)
    _ell(p, F, (0, 0, 0.2), (0.92, 1.12, 0.17), skin, lod, lo=0.4, hi=0.7)
    if lod == 0:
        for k, y in enumerate((0.55, 0.15, -0.25, -0.62)):
            _ell(p, F, (0, y, 0.86 - 0.04 * abs(k - 1.5)), (0.2, 0.17, 0.1), "rock", lod, seg=(5, 3))
    for y in (0.6, 0.0, -0.6):
        for sx in (-1, 1):
            _limb(p, F, [(sx * 0.72, y, 0.25), (sx * 0.98, y + 0.05, 0.0)], 0.13, 0.11, lod, skin, 0.5)
    _ell(p, F, (0, 1.05, 0.24), (0.32, 0.22, 0.12), skin, lod, seg=_head_seg(lod))
    if lod == 0:
        for sx in (-1, 1):
            _limb(p, F, [(sx * 0.15, 1.05, 0.32), (sx * 0.24, 1.15, 0.78)], 0.03, 0.022, lod, skin, 0.7)
            _ell(p, F, (sx * 0.24, 1.15, 0.8), (0.06, 0.06, 0.06), "char", lod, seg=(4, 3))


def crawler(p, F, lod, coat, rng):
    # Cold: a woolly crawler as long as a cart, its back in shaggy rolls of fleece, a pair of short
    # legs under each roll, feelers at its blunt head. Shorn like a sheep.
    wool, skin = coat
    phase = rng.uniform(0.0, math.tau)
    segs = [(0.22 * math.sin(i * 0.9 + phase), 1.0 - i * 0.4) for i in range(6)]
    for i, (x, y) in enumerate(segs):
        r = 0.38 - 0.03 * abs(i - 2)
        _ell(p, F, (x, y, r + 0.05), (r, 0.27, r), wool, lod, rough=0.22, lo=0.55, seg=(7, 4) if lod == 0 else (4, 3))
        if lod == 0 and i > 0:
            for sx in (-1, 1):
                _limb(p, F, [(x + sx * 0.25, y, 0.2), (x + sx * 0.38, y + 0.05, 0.0)], 0.05, 0.04, lod, skin, 0.45)
    hx, hy = segs[0][0], 1.35
    _ell(p, F, (hx, hy, 0.32), (0.22, 0.18, 0.2), skin, lod, seg=_head_seg(lod))
    if lod == 0:
        _pair(p, F, lod, [(0.08, hy + 0.1, 0.42), (0.22, hy + 0.4, 0.7), (0.3, hy + 0.55, 0.62)], 0.025, 0.01, "paint", 0.8)


def sailback(p, F, lod, coat, rng):
    # Heat: a two-legged grazer that walks with its long tail for balance and wears a tall sail of
    # skin on its back, held up on spines, to shed the heat of its body.
    main, sail = coat
    graze = _graze(rng, 0.35)
    _ell(p, F, (0, 0, 1.45), (0.3, 0.55, 0.34), main, lod, pitch=0.1)
    _limb(p, F, [(0, -0.45, 1.45), (0, -1.1, 1.2), (0, -1.75, 0.75)], 0.17, 0.04, lod, main, 0.65)
    for sx in (-1, 1):
        _limb(p, F, [(sx * 0.2, 0.0, 1.3), (sx * 0.25, 0.28, 0.75), (sx * 0.22, -0.12, 0.3), (sx * 0.22, 0.06, 0.0)],
              0.11, 0.05, lod, main, 0.55)
    if graze:
        _limb(p, F, [(0, 0.45, 1.55), (0, 0.8, 0.9)], 0.14, 0.1, lod, main, 0.7)
        hc, pitch = (0, 0.92, 0.6), -1.2
    else:
        _limb(p, F, [(0, 0.45, 1.55), (0, 0.7, 1.85)], 0.14, 0.1, lod, main, 0.75)
        hc, pitch = (0, 0.86, 1.9), -0.2
    _ell(p, F, hc, (0.1, 0.24, 0.12), main, lod, pitch=pitch, seg=_head_seg(lod))
    ys = (0.42, 0.21, 0.0, -0.21, -0.42)
    hs = (0.7, 1.1, 1.3, 1.1, 0.7)
    base = [F(0, y, 1.72 - 0.04 * abs(y) * 2) for y in ys]
    tips = [F(0, y + 0.06, 1.72 + h) for y, h in zip(ys, hs)]
    for k in range(4):
        p.quad(base[k], base[k + 1], tips[k + 1], tips[k], sail, 0.85, both=True)
    if lod == 0:
        for b, t in zip(base, tips):
            p.tube(b, t, 0.03 * F.s, 0.012 * F.s, 3, "bark", 0.7, cap=False)


def bellows(p, F, lod, coat, rng):
    # Thin air: a beast all chest, a barrel of lung on thick forelegs with small hindquarters,
    # two flared trumpets of nostril to draw the thin air, and frilled fans at its throat.
    main, frill = coat
    _ell(p, F, (0, 0.1, 1.3), (0.55, 0.6, 0.6), main, lod)
    _ell(p, F, (0, -0.6, 1.1), (0.3, 0.4, 0.32), main, lod, seg=_head_seg(lod))
    for sx in (-1, 1):
        _limb(p, F, [(sx * 0.3, 0.35, 1.0), (sx * 0.36, 0.42, 0.0)], 0.14, 0.11, lod, main, 0.55)
        _limb(p, F, [(sx * 0.2, -0.65, 0.95), (sx * 0.22, -0.72, 0.0)], 0.09, 0.07, lod, main, 0.55)
    _ell(p, F, (0, 0.72, 1.55), (0.18, 0.25, 0.18), main, lod, seg=_head_seg(lod))
    for sx in (-1, 1):
        p.tube(F(sx * 0.1, 0.85, 1.6), F(sx * 0.2, 1.25, 1.76), 0.06 * F.s, 0.16 * F.s, 6 if lod == 0 else 4, "cloth", 0.8, cap=False)
        n = 4 if lod == 0 else 2
        root = F(sx * 0.5, 0.35, 1.45)
        for k in range(n):
            a0 = 0.2 + 1.3 * k / n
            a1 = 0.2 + 1.3 * (k + 1) / n
            tip = lambda a: F(sx * (0.55 + 0.45 * math.cos(a)), 0.4, 1.45 + 0.45 * math.sin(a))
            p.tri(root, tip(a0), tip(a1), frill, 0.85 - 0.1 * (k % 2), both=True)


# The enclosures.

def _thorn_ring(p, lod, R=5.8, gate=0.0):
    # A kraal: cut thorn branches piled in a ring, a gap for the gate.
    n = 18 if lod == 0 else 10
    for k in range(n):
        a = gate + (k + 0.5) / n * (math.tau - 0.7) + 0.35
        c, t = Vector((math.cos(a) * R, math.sin(a) * R, 0.0)), Vector((-math.sin(a), math.cos(a), 0.0))
        o = Vector((math.cos(a), math.sin(a), 0.0))
        p.blob(c + Vector((0, 0, 0.15)), 0.75, 0, "bark", squash=0.45, rough=0.55, smooth=False, shade=0.5)
        for j, side in enumerate((-1, 1) if lod == 0 else (1,)):
            lean = o * (0.35 * side)
            p.tube(c - t * 0.9 * side + Vector((0, 0, 0.1)), c + t * 0.7 * side + lean + Vector((0, 0, 1.05 - 0.2 * j)), 0.06, 0.015,
                   3, "bark", 0.6, cap=False)


def _fold(p, lod, R=5.8, gate=0.0, h=0.42, slot="stone"):
    # A dry-stone fold: a ring of stones, a gap for the gate.
    n = 22 if lod == 0 else 12
    for k in range(n):
        a = gate + (k + 0.5) / n * (math.tau - 0.6) + 0.3
        p.stone((math.cos(a) * R, math.sin(a) * R, h * 0.8), (0.55 * 22 / n, 0.42, h), 8 if lod == 0 else 6, slot,
                rot=a + math.pi / 2, sink=0.1)


def _wattle(p, lod, R=5.6, h=0.85, gate=0.0, slot="thatch"):
    # A woven wattle fence on stakes.
    n = 16 if lod == 0 else 10
    span = math.tau - 0.5
    pts = [(math.cos(gate + 0.25 + span * k / n) * R, math.sin(gate + 0.25 + span * k / n) * R) for k in range(n + 1)]
    for k in range(n):
        (x0, y0), (x1, y1) = pts[k], pts[k + 1]
        p.quad((x0, y0, 0.05), (x1, y1, 0.05), (x1, y1, h), (x0, y0, h), slot, 0.75, both=lod == 0)
    if lod == 0:
        for x, y in pts:
            p.tube((x, y, -0.2), (x, y, h + 0.2), 0.06, 0.05, 4, "timber", 0.65)


def _tether_line(p, lod, a, b):
    # Two stakes and the rope between them that a herd is tied along.
    for q in (a, b):
        p.tube((q[0], q[1], -0.2), (q[0], q[1], 1.0), 0.08, 0.06, 4 if lod == 0 else 3, "timber", 0.7)
    p.tube((a[0], a[1], 0.85), (b[0], b[1], 0.85), 0.025, 0.025, 3, "rope", 0.8, cap=False)


def _mud(p, cx, cy, rx, ry, n=9, shade=0.4):
    _poly(p, [(cx + math.cos(k * math.tau / n) * rx * (0.85 + 0.15 * math.sin(k * 2.1)),
               cy + math.sin(k * math.tau / n) * ry * (0.85 + 0.15 * math.cos(k * 1.7)), 0.03) for k in range(n)], "soil", shade)


def _hay(p, lod, x, y, r=0.8):
    p.blob((x, y, 0.3), r, 1 if lod == 0 else 0, "grain", squash=0.55, rough=0.2, smooth=False)


def herd_pen(p, lod, kind):
    rng = p.plan(7)
    if kind == "cattle":
        # A railed pen with its shelter and trough (the plain pen's), four cattle of mixed coats.
        pen(p, lod, 0)
        _herd(p, lod, cattle, 4, rng, [("bark", None), ("char", None), ("char", "cloth"), ("cloth", "bark"), ("timber", None)],
              keep=[(3.0, 3.6, 3.2), (-2.0, -1.5, 1.8)])
    elif kind == "zebu":
        # A thorn kraal as the herders of the savanna build them, a calf pen of stakes inside.
        _thorn_ring(p, lod)
        for k in range(8 if lod == 0 else 5):
            a = k / (8 if lod == 0 else 5) * math.tau
            p.tube((2.6 + math.cos(a) * 1.0, -2.4 + math.sin(a) * 1.0, -0.2), (2.6 + math.cos(a) * 1.0, -2.4 + math.sin(a) * 1.0, 0.9),
                   0.05, 0.04, 3, "bark", 0.6)
        _herd(p, lod, cattle, 5, rng, [("cloth", None), ("stone", None), ("grain", None), ("cloth", "char"), ("timber", None)],
              keep=[(2.6, -2.4, 1.6)], zebu=True)
    elif kind == "buffalo":
        # Low rails round a mud wallow, one beast lying in it.
        fence_ring(p, lod, 6.0, 12 if lod == 0 else 8, gaps=(0,), rails=1)
        _mud(p, -1.2, 0.8, 2.4, 1.8)
        buffalo(p, _frame(-1.3, 0.7, rng.uniform(0, math.tau)), lod, ("char", None), rng, wallow=True)
        _herd(p, lod, buffalo, 3, rng, [("char", None), ("rock", None), ("char", "stone")], keep=[(-1.2, 0.8, 2.6)], gap=3.0)
    elif kind == "yak":
        # Herders of the high cold: no fence, a line of tethered yaks and a low wall of dung cakes.
        _tether_line(p, lod, (-4.0, -1.0), (4.0, -1.0))
        _fold(p, lod, R=5.6, gate=math.pi * 0.25, h=0.35, slot="soil")
        for k, x in enumerate((-2.7, 0.0, 2.7)):
            yak(p, _frame(x, -2.0, math.pi + rng.uniform(-0.25, 0.25)), lod, [("char", None), ("char", "cloth"), ("bark", None)][k], rng)
        yak(p, _frame(1.2, 2.4, rng.uniform(0, math.tau)), lod, ("cloth", None), rng)
    elif kind == "sheep":
        # A dry-stone fold and a flock.
        _fold(p, lod)
        _herd(p, lod, sheep, 7, rng, [("cloth", "char"), ("cloth", "cloth"), ("cloth", "daub"), ("cloth", "char"), ("char", "char"),
                                       ("grain", "bark")], gap=1.6)
    elif kind == "goats":
        # A smaller fold with a heap of rock inside for the goats to climb.
        _fold(p, lod, R=5.0, h=0.5, slot="rock")
        for k, (x, y, r) in enumerate(((1.6, 1.2, 0.9), (2.3, 0.6, 0.6), (1.0, 1.9, 0.55))):
            p.stone((x, y, r * 0.4), (r, r * 0.85, r * 0.75), 9 if lod == 0 else 6, "rock", rot=k, sink=0.1)
        _herd(p, lod, goat, 5, rng, [("bark", None), ("char", None), ("cloth", None), ("grain", None), ("cloth", "bark"),
                                     ("char", "cloth")], R=3.8, gap=1.6, keep=[(1.7, 1.2, 1.6)])
        goat(p, _frame(1.6, 1.2, rng.uniform(0, math.tau), lift=0.62), lod, ("cloth", "char"), rng)  # on top of the heap
    elif kind == "horses":
        # A corral of three rails, a heap of hay, horses and a foal.
        fence_ring(p, lod, 6.0, 16 if lod == 0 else 9, gaps=(0,), rails=3)
        _hay(p, lod, -2.4, 2.6)
        placed = _herd(p, lod, horse, 3, rng, [("bark", "char"), ("grain", "cloth"), ("char", "char"), ("stone", "char"),
                                               ("timber", "char")], keep=[(-2.4, 2.6, 1.8)], gap=3.0)
        fx, fy = placed[0][0] + 1.4, placed[0][1] - 1.2
        horse(p, _frame(fx, fy, rng.uniform(0, math.tau), BEAST_SCALE * 0.62), lod, ("timber", "char"), rng)
    elif kind in ("camels", "bactrians"):
        # A camp's tether line, saddles stacked by it, camels standing and couched.
        humps = 1 if kind == "camels" else 2
        coats = [("grain", None), ("daub", None), ("timber", None)] if humps == 1 else [("timber", "bark"), ("grain", "bark"), ("bark", "char")]
        _tether_line(p, lod, (-4.0, 1.4), (4.0, 1.4))
        for x, z in ((4.3, 0.15), (4.3, 0.45)):
            p.box((x, -1.6, z), (0.9, 0.7, 0.3), "paint" if z > 0.3 else "rope", 0.8)
        for k, x in enumerate((-2.7, 0.0, 2.7)):
            camel(p, _frame(x, -0.6, rng.uniform(-0.2, 0.2)), lod, coats[k % len(coats)], rng, humps=humps)
        for k, (x, y) in enumerate(((-2.3, -3.9), (1.2, -3.6))):
            camel(p, _frame(x, y, math.pi * 0.5 * (1 - 2 * k) + rng.uniform(-0.4, 0.4)), lod, coats[(k + 1) % len(coats)], rng,
                  humps=humps, couched=True)
    elif kind == "llamas":
        # An Andean stone corral and a herd of llamas, tassels in their ears.
        _fold(p, lod, R=5.4, h=0.6)
        _herd(p, lod, llama, 5, rng, [("cloth", None), ("grain", None), ("bark", None), ("char", None), ("cloth", "bark"),
                                      ("timber", "cloth")], R=4.0, gap=1.8)
    elif kind == "reindeer":
        # A ring of leaning poles as the reindeer herders of the north set them up.
        fence_ring(p, lod, 6.0, 18 if lod == 0 else 10, gaps=(0,), lean=0.2, rails=2, slot="bark")
        _herd(p, lod, reindeer, 5, rng, [("bark", "cloth"), ("stone", "cloth"), ("cloth", "cloth"), ("timber", "cloth"),
                                         ("rock", "stone")], gap=2.2)
    elif kind == "pigs":
        # A wattle fence round a wallow and a little sty, pigs and a few geese.
        _wattle(p, lod)
        p.box((-3.0, 2.8, 0.45), (2.0, 1.4, 0.9), "daub", 0.7)
        p.box((-3.0, 2.8, 1.0), (2.4, 1.8, 0.12), "thatch", 0.95, tilt=(0.2, 'X'))
        p.box((-3.0, 2.08, 0.35), (0.6, 0.06, 0.6), "char", 0.5)
        _mud(p, 1.0, -0.4, 2.2, 1.6, shade=0.45)
        _herd(p, lod, pig, 3, rng, [("char", None), ("bark", None), ("daub", None), ("daub", "char")], R=3.6, gap=1.8,
              keep=[(-3.0, 2.8, 1.8)])
        _herd(p, lod, goose, 3, rng, [("cloth", None), ("cloth", None), ("stone", None)], R=4.4, gap=1.2, scale=BEAST_SCALE * 1.5,
              keep=[(-3.0, 2.8, 1.8), (1.0, -0.4, 1.8)])
    elif kind == "geese":
        # A farmyard's fowl: a wattle run, a coop on legs with its ramp, a pond, a flock of geese.
        _wattle(p, lod, R=5.0, h=0.7, slot="rope")
        for dx, dy in ((-0.7, -0.5), (0.7, -0.5), (-0.7, 0.5), (0.7, 0.5)):
            p.tube((2.4 + dx, 2.4 + dy, 0), (2.4 + dx, 2.4 + dy, 0.8), 0.06, 0.06, 4 if lod == 0 else 3, "timber", 0.65)
        p.box((2.4, 2.4, 1.15), (1.7, 1.3, 0.7), "timber", 0.8)
        p.box((2.4, 2.4, 1.6), (2.0, 1.6, 0.1), "thatch", 1.0, tilt=(0.25, 'X'))
        p.quad((1.9, 1.75, 0.8), (2.4, 1.75, 0.8), (2.4, 0.6, 0.02), (1.9, 0.6, 0.02), "timber", 0.7, both=True)
        _poly(p, [(-1.5 + math.cos(k * math.tau / 9) * 1.6, -1.2 + math.sin(k * math.tau / 9) * 1.1, 0.03) for k in range(9)],
              "rock", 0.55)
        _herd(p, lod, goose, 9, rng, [("cloth", None), ("cloth", None), ("stone", None), ("grain", None)],
              R=3.8, gap=1.2, keep=[(2.4, 2.4, 1.5)], scale=BEAST_SCALE * 1.5)
    elif kind == "stiltbacks":
        # Light gravity: tall, thin posts carry a single high rail at the stiltbacks' bellies.
        n = 12 if lod == 0 else 8
        for k in range(n):
            a = k / n * math.tau
            p.tube((math.cos(a) * 6.0, math.sin(a) * 6.0, -0.3), (math.cos(a) * 6.0, math.sin(a) * 6.0, 3.2), 0.05, 0.035,
                   4 if lod == 0 else 3, "timber", 0.7)
            b = (k + 1) / n * math.tau
            if k:
                p.tube((math.cos(a) * 6.0, math.sin(a) * 6.0, 3.0), (math.cos(b) * 6.0, math.sin(b) * 6.0, 3.0), 0.03, 0.03, 3,
                       "rope", 0.8, cap=False)
        _herd(p, lod, stiltback, 3, rng, [("grain", "paint"), ("cloth", "bark"), ("daub", "char")], R=3.0, gap=3.2)
    elif kind == "driftbags":
        # Thick air: floating grazers on tethers over a cropped meadow, like a field of kites.
        _herd(p, lod, driftbag, 4, rng, [("cloth", "paint"), ("daub", "moss"), ("cloth", "rock"), ("grain", "paint")], R=4.0, gap=3.0)
    elif kind == "shellbacks":
        # Heavy gravity: a kerb of flat slabs, too low for anything else to keep in, and shellbacks.
        n = 14 if lod == 0 else 8
        for k in range(n):
            a = (k + 0.5) / n * math.tau
            p.stone((math.cos(a) * 6.0, math.sin(a) * 6.0, 0.12), (1.2 * 14 / n, 0.5, 0.18), 8 if lod == 0 else 6, "stone",
                    rot=a + math.pi / 2, sink=0.1, flat_top=0.6)
        _herd(p, lod, shellback, 3, rng, [("moss", "daub"), ("timber", "daub"), ("grain", "soil")], R=3.4, gap=3.0)
    elif kind == "crawlers":
        # Cold: a ring bank of packed snow and turf, burrow mounds the crawlers sleep in.
        n = 14 if lod == 0 else 8
        for k in range(n):
            a = (k + 0.5) / n * (math.tau - 0.6) + 0.3
            p.blob((math.cos(a) * 6.0, math.sin(a) * 6.0, 0.0), 1.05 * 14 / n, 0, "soil", squash=0.28, rough=0.25, smooth=False,
                   stretch=(1.0, 1.0))
        for x, y in ((-3.0, 2.6), (3.2, 2.2)):
            p.blob((x, y, 0.0), 1.2, 1 if lod == 0 else 0, "soil", squash=0.6, rough=0.2, smooth=False)
            p.box((x, y - 1.0, 0.35), (0.7, 0.2, 0.5), "char", 0.4)
        _herd(p, lod, crawler, 3, rng, [("cloth", "char"), ("stone", "char"), ("grain", "bark")], R=3.6, gap=3.2,
              keep=[(-3.0, 2.6, 1.6), (3.2, 2.2, 1.6)])
    elif kind == "sailbacks":
        # Heat: shade cloths on poles, and sailbacks turned side-on to the sun.
        for x, y in ((-3.2, 3.0), (3.4, -2.6)):
            for dx, dy in ((-1.2, -0.9), (1.2, -0.9), (-1.2, 0.9), (1.2, 0.9)):
                p.tube((x + dx, y + dy, -0.2), (x + dx, y + dy, 2.4 + 0.2 * dy), 0.05, 0.04, 4 if lod == 0 else 3, "timber", 0.7)
            p.quad((x - 1.3, y - 1.0, 2.2), (x + 1.3, y - 1.0, 2.2), (x + 1.3, y + 1.0, 2.6), (x - 1.3, y + 1.0, 2.6), "cloth", 0.85,
                   both=True)
        _herd(p, lod, sailback, 3, rng, [("daub", "paint"), ("soil", "paint"), ("daub", "grain")], R=3.4, gap=3.2,
              keep=[(-3.2, 3.0, 1.6), (3.4, -2.6, 1.6)], face=0.0, spread=0.3)
    elif kind == "bellows":
        # Thin air: a fence of rails and windbreaks of hide where the bellows shelter.
        fence_ring(p, lod, 6.0, 14 if lod == 0 else 8, gaps=(0,), rails=2)
        for a in (1.2, 2.6, 4.4):
            x, y = math.cos(a) * 5.2, math.sin(a) * 5.2
            t = Vector((-math.sin(a), math.cos(a), 0)) * 1.3
            p.quad((x - t.x, y - t.y, 0.0), (x + t.x, y + t.y, 0.0), (x + t.x, y + t.y, 1.8), (x - t.x, y - t.y, 1.8), "rope", 0.75, both=True)
        _herd(p, lod, bellows, 3, rng, [("stone", "paint"), ("rock", "cloth"), ("timber", "paint")], R=3.4, gap=3.2)


# The herds the pens hold: Earth's animals, then the beasts of other worlds.
HERD_PENS = ("cattle", "zebu", "buffalo", "yak", "sheep", "goats", "horses", "camels", "bactrians", "llamas", "reindeer", "pigs",
             "geese", "stiltbacks", "driftbags", "shellbacks", "crawlers", "sailbacks", "bellows")


def _families():
    import civic_works
    import manufacture
    import settlement_kit
    import structures
    T = lambda f, a: (lambda p, lod: f(p, lod, a))
    fams = {
        "quarters": ("buildings", [
            (plan + ("" if roof == "gable" else "_" + roof),
             lambda p, lod, plan=plan, roof=roof: quarter(p, lod, plan, roof))
            for plan in ("row", "court", "arcade") for roof in ("gable", "steep", "flat", "round")], None),
        "commons": ("buildings", [("garden", commons_garden), ("market", commons_market), ("lodge", T(commons_house, False)),
                                   ("hall", T(commons_house, True))], None),
        "civicworks": ("culture", [(fn.__name__, fn) for fn in civic_works.VARIANTS], None),
        "manufacture": ("culture", [(fn.__name__, fn) for fn in manufacture.VARIANTS], None),
        "tree_copse": ("trees", [("spruce", spruce_stand)], "lod2"),
        "tree_conifer": ("trees", [("young", T(conifer, 0)), ("mature", T(conifer, 1)), ("old", T(conifer, 2))], "lod2"),
        "tree_broadleaf": ("trees", [("young", T(broadleaf, 0)), ("mature", T(broadleaf, 1)), ("old", T(broadleaf, 2))], "lod2"),
        "tree_palm": ("trees", [("young", T(palm, 0)), ("mature", T(palm, 1)), ("old", T(palm, 2))], "lod2"),
        "tree_scrub": ("trees", [("young", T(scrub, 0)), ("mature", T(scrub, 1)), ("old", T(scrub, 2))], "lod2"),
        # A Wider World: more species for the biomes' tree mixes.
        "tree_birch": ("trees", [("young", T(birch, 0)), ("mature", T(birch, 1)), ("old", T(birch, 2))], "lod2"),
        "tree_willow": ("trees", [("young", T(willow, 0)), ("mature", T(willow, 1)), ("old", T(willow, 2))], "lod2"),
        "tree_cypress": ("trees", [("young", T(cypress, 0)), ("mature", T(cypress, 1)), ("old", T(cypress, 2))], "lod2"),
        "tree_baobab": ("trees", [("young", T(baobab, 0)), ("mature", T(baobab, 1)), ("old", T(baobab, 2))], "lod2"),
        "tree_kapok": ("trees", [("young", T(kapok, 0)), ("mature", T(kapok, 1)), ("old", T(kapok, 2))], "lod2"),
        # Otherworlds: growths for planets unlike Earth (otherworld.gd picks them by the planet's traits).
        **{"tree_" + fn.__name__: ("trees", [("young", T(fn, 0)), ("mature", T(fn, 1)), ("old", T(fn, 2))], "lod2")
           for fn in (spire, bladder, cushion, creeper, parasol, puffball, lantern, crystal, pipes, corkscrew, fan, hoop)},
        "oddrock": ("rocks", [("pillar", odd_pillar), ("cairn", odd_cairn), ("pancake", odd_pancake), ("honeycomb", odd_honeycomb),
                              ("geode", odd_geode), ("shards", odd_shards), ("ice_spire", odd_ice_spire), ("ring_arch", odd_ring_arch)],
                    "lod2"),
        "crop_field": ("farm", [("ripe", T(crop_field, 0)), ("harvested", T(crop_field, 1)), ("fallow", T(crop_field, 2)),
                       ("strip_ripe", T(crop_strip, 0)), ("strip_harvested", T(crop_strip, 1)), ("strip_fallow", T(crop_strip, 2))], None),
        "livestock_pen": ("farm", [("settled", T(pen, 0)), ("worn", T(pen, 1)), ("abandoned", T(pen, 2))]
                          + [(k, T(herd_pen, k)) for k in HERD_PENS], None),
        "hut": ("buildings", [("settled", T(hut, 0)), ("worn", T(hut, 1)), ("abandoned", T(hut, 2)),
                              ("settled_steep", T(hut_styled, "steep")), ("settled_flat", T(hut_styled, "flat")),
                              ("settled_round", T(hut_styled, "round")),
                              ("pit", hut_pit), ("stilt", hut_stilt),
                              # Built From the Land.
                              ("earth_dome", hut_earth_dome), ("rondavel", hut_rondavel), ("yurt", hut_yurt),
                              ("hide_tent", hut_hide_tent), ("beehive", hut_beehive),
                              # Otherworlds.
                              ("stilt_pod", hut_stilt_pod), ("sunken", hut_sunken), ("orb", hut_orb), ("shell", hut_shell),
                              ("ribcage", hut_ribcage), ("ring", hut_ring)], None),
        "hall": ("buildings", [("settled", T(hall, 0)), ("worn", T(hall, 1)), ("abandoned", T(hall, 2)),
                              ("settled_steep", T(hall_styled, "steep")), ("settled_flat", T(hall_styled, "flat")),
                              ("settled_round", T(hall_styled, "round"))], None),
        "granary": ("buildings", [("settled", T(granary, 0)), ("worn", T(granary, 1)), ("abandoned", T(granary, 2)),
                                  ("staddle", granary_staddle), ("mud_hat", granary_mud_hat), ("rice_barn", granary_rice_barn),
                                  ("pod_mast", granary_pod_mast), ("bunker", granary_bunker), ("helix_silo", granary_helix_silo)], None),
        "warehouse": ("buildings", [("settled", T(warehouse, 0)), ("worn", T(warehouse, 1)), ("abandoned", T(warehouse, 2))], None),
        "boats": ("boats", [("rowing", T(boat, 0)), ("sailing", T(boat, 1)), ("moored", T(boat, 2)),
                            ("dugout", boat_dugout), ("reed", boat_reed), ("outrigger", boat_outrigger), ("cog", boat_cog),
                            ("dhow", boat_dhow), ("junk", boat_junk), ("kayak", boat_kayak),
                            ("disc_raft", boat_disc_raft), ("wing_sail", boat_wing_sail)], None),
        "river_craft": ("rivers", [("skiff", river_skiff), ("landing", river_landing), ("transfer", river_transfer)], None),
        "harbour_props": ("props", [("rope_coil", lambda p, lod: rope_coil(p, lod)), ("basket", lambda p, lod: basket(p, lod)),
                                    ("dock_post", lambda p, lod: dock_post(p, lod))], None),
        "ways": ("ways", [("track", lambda p, lod: track(p, lod)), ("paved", lambda p, lod: paved(p, lod)),
                          ("bridge", lambda p, lod: bridge(p, lod)), ("arcade", arcade)], None),
        "walls": ("walls", [("field_wall", T(stone_wall, 0)), ("terrace_step", T(stone_wall, 1)), ("gate_wall", T(stone_wall, 2))], None),
        "boulders": ("rocks", [("rounded", T(boulder, 0)), ("slab", T(boulder, 1)), ("split", T(boulder, 2))], "lod2"),
        # A Richer Landscape: rocks (LOD0, LOD1, CARD) and ground cover (LOD0, LOD1; the terrain is its far form).
        "bank_stones": ("rocks", [("pebbles", T(bank_stones, 0)), ("cobbles", T(bank_stones, 1)), ("boulders", T(bank_stones, 2))], "lod2"),
        "outcrop": ("rocks", [("tor", T(outcrop, 0)), ("ledge", T(outcrop, 1)), ("crag", T(outcrop, 2))], "lod2"),
        "scree": ("rocks", [("talus", T(scree, 0)), ("gravel", T(scree, 1)), ("erratic", T(scree, 2))], "lod2"),
        "basalt": ("rocks", [("columns", T(basalt, 0)), ("cone", T(basalt, 1)), ("flow", T(basalt, 2))], "lod2"),
        "arid_rock": ("rocks", [("mesa", T(arid_rock, 0)), ("butte", T(arid_rock, 1)), ("arch", T(arid_rock, 2)),
                                  ("hoodoo", T(arid_rock, 3)), ("stepped", T(arid_rock, 4))], "lod2"),
        "coast_rock": ("rocks", [("stack", T(coast_rock, 0)), ("skerry", T(coast_rock, 1)), ("shelf", T(coast_rock, 2))], "lod2"),
        "grass": ("ground", [("tuft", T(grass, 0)), ("meadow", T(grass, 1)), ("dry", T(grass, 2))], None),
        "shrub": ("ground", [("heather", T(shrub, 0)), ("bare", T(shrub, 1)), ("flowering", T(shrub, 2))], None),
        "flowers": ("ground", [("lupin", T(flowers, 0)), ("meadow", T(flowers, 1)), ("red", T(flowers, 2))], None),
        "reeds": ("ground", [("reeds", T(reeds, 0)), ("rushes", T(reeds, 1)), ("cattail", T(reeds, 2)), ("osier", osier)], None),
        "cactus": ("ground", [("column", T(cactus, 0)), ("prickly", T(cactus, 1)), ("barrel", T(cactus, 2))], None),
        "deadwood": ("ground", [("trunk", T(deadwood, 0)), ("driftwood", T(deadwood, 1)), ("stump", T(deadwood, 2))], None),
        "ruins": ("ruins", [("collapsed_wall", T(ruin, 0)), ("overgrown_foundation", T(ruin, 1)), ("fallen_hearth", T(ruin, 2))]
                  + [("%s_%s" % (m, s), (lambda p, lod, m=m, i=i: ruin_house(p, lod, m, i)))
                     for m in ("timber", "daub", "mudbrick", "stone") for i, s in enumerate(("fresh", "weathered", "overgrown"))]
                  + [("mound", ruin_mound), ("scorch", ruin_scorch), ("silt_fan", ruin_silt_fan), ("granary_empty", ruin_granary_empty),
                     ("dry_landing", ruin_dry_landing), ("road_bed", ruin_road_bed), ("field_bank", ruin_field_bank),
                     ("terrace_bank", ruin_terrace_bank), ("canal_bed", ruin_canal_bed), ("landing_posts", ruin_landing_posts)], None),
        "early": ("early", [
            ("hide", T(early_shelter, False)), ("banked", T(early_shelter, True)),
            ("hearth", early_hearth), ("cache", T(early_cache, True)), ("cache_empty", T(early_cache, False)),
            ("gather", T(early_worker, "gather")), ("fish", T(early_worker, "fish")),
            ("carry", T(early_worker, "carry")), ("herd", T(early_worker, "herd")),
        ], None),
        "dock": ("harbour", [("pier", T(dock, 0)), ("crane", T(dock, 1)), ("boathouse", T(dock, 2)), ("quay", T(dock, 3))], None),
        "cargo": ("props", [("salt_import", T(cargo, 0)), ("fiber_import", T(cargo, 1)), ("timber_import", T(cargo, 2)),
                            ("grain_local", T(cargo, 3)), ("timber_local", T(cargo, 4)), ("fish_local", T(cargo, 5)),
                            ("empty_skids", T(cargo, 6))], None),
        "workshop": ("buildings", [("timber", T(workshop, 0)), ("fiber", T(workshop, 1)), ("salt", T(workshop, 2)),
                                   ("market", T(workshop, 3)), ("kiln", kiln), ("smithy", T(forge, 0)),
                                   ("bloomery", T(forge, 1)), ("loom", warp_loom)], None),
        "town_house": ("buildings", [("timber", T(town_house, 0)), ("cottage", T(town_house, 1)), ("storehouse", T(town_house, 2))]
                       + [("%s_%s" % (nm, form), (lambda p, lod, k=k, form=form: house_styled(p, lod, k, form)))
                          for k, nm in ((1, "cottage"), (0, "timber"), (2, "storehouse")) for form in ("steep", "flat", "round")]
                       + [(nm + ("" if form == "gable" else "_" + form), (lambda p, lod, fn=fn, form=form: fn(p, lod, form)))
                          for nm, fn in (("two_storey", house_two_storey), ("longhouse", longhouse))
                          for form in ("gable", "steep", "flat", "round")]
                       + [("adobe", house_adobe), ("sahel", house_sahel), ("windcatcher", house_windcatcher),
                          ("plank", house_plank), ("upswept", house_upswept), ("saddle", house_saddle),
                          ("maloca", house_maloca), ("fieldstone", house_fieldstone),
                          # Otherworlds.
                          ("disc_stack", house_disc_stack), ("buttress_dome", house_buttress_dome), ("membrane", house_membrane),
                          ("chimney_mound", house_chimney_mound), ("cellular", house_cellular), ("sun_catcher", house_sun_catcher),
                          ("helix", house_helix)], None),
        "vehicles": ("vehicles", [("handcart", T(vehicle, 0)), ("cart_import", T(vehicle, 1)), ("cart_local", T(vehicle, 2)),
                                  ("wagon", T(vehicle, 3)), ("travois", vehicle_travois), ("sledge", vehicle_sledge),
                                  ("ox_cart", vehicle_ox_cart)], None),
        "people": ("people", [("porter_import", T(person, 0)), ("porter_local", T(person, 1)), ("worker", T(person, 2)),
                              ("villager", T(person, 3))], None),
        "town_props": ("props", [("well", T(town_prop, 0)), ("lantern", T(town_prop, 1)), ("drying_net", T(town_prop, 2)),
                                 ("boardwalk", T(town_prop, 3)), ("fence", T(town_prop, 4)),
                                 ("banner", T(town_prop, 5))], None),
        # Knowledge travels.
        "defences": ("culture", [("palisade", palisade), ("palisade_gate", palisade_gate), ("stone_wall", stone_wall_ring), ("earth_wall", earth_wall)], None),
        "works": ("culture", [("canal", canal), ("plough_team", plough_team), ("drying_rack", drying_rack)], None),
        "shrines": ("culture", [("river_posts", river_posts), ("ancestor_stones", ancestor_stones), ("feast_ground", feast_ground),
                                ("war_poles", war_poles)], None),
        "seats": ("culture", [("chief_hall", chief_hall), ("council_ring", council_ring), ("raised_store", raised_store),
                              ("clay_store", clay_store)], None),
    }
    # Built From Every Age: structures across the ages (structures.py), and the settlement kit
    # (settlement_kit.py), under names of their own.
    for more in (structures.families(), settlement_kit.families()):
        clash = sorted(set(fams) & set(more))
        if clash:
            raise ValueError("families reuse existing names: " + ", ".join(clash))
        fams.update(more)
    import building_states
    fams.update(building_states.families(fams))   # the same buildings, storm-torn and mended
    return fams


FAMILIES = list(_families().keys())


def _preview_material():
    mat = bpy.data.materials.get("SocietasPalettePreview")
    if mat:
        return mat
    mat = bpy.data.materials.new("SocietasPalettePreview")
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = nt.nodes.get("Principled BSDF")
    attr = nt.nodes.new("ShaderNodeAttribute")
    attr.attribute_name = "Col"
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    ramp = nt.nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.interpolation = 'CONSTANT'
    els = ramp.color_ramp.elements
    while len(els) > 1:
        els.remove(els[-1])
    els[0].position = 0.0
    els[0].color = (*PREVIEW[0], 1.0)
    for i in range(1, 16):
        e = els.new((i - 0.5) / 15.0)
        e.color = (*PREVIEW[i], 1.0)
    mul = nt.nodes.new("ShaderNodeMixRGB")
    mul.blend_type = 'MULTIPLY'
    mul.inputs[0].default_value = 1.0
    nt.links.new(attr.outputs["Color"], sep.inputs[0])
    nt.links.new(sep.outputs[0], ramp.inputs[0])
    # A fixed material (alpha below 1): its own colour in place of the slot's.
    index = nt.nodes.new("ShaderNodeMath")
    index.operation = 'MULTIPLY_ADD'
    index.inputs[1].default_value = -32.0 / 31.0
    index.inputs[2].default_value = 32.0 / 31.0
    mramp = nt.nodes.new("ShaderNodeValToRGB")
    mramp.color_ramp.interpolation = 'CONSTANT'
    mels = mramp.color_ramp.elements
    while len(mels) > 1:
        mels.remove(mels[-1])
    mels[0].position = 0.0
    for i, rgb in sorted(MATERIALS.values()):
        e = mels.new((i - 0.5) / 31.0)
        e.color = (*(c ** 2.2 for c in rgb), 1.0)
    is_mat = nt.nodes.new("ShaderNodeMath")
    is_mat.operation = 'LESS_THAN'
    is_mat.inputs[1].default_value = 0.99
    pick = nt.nodes.new("ShaderNodeMixRGB")
    nt.links.new(attr.outputs["Alpha"], index.inputs[0])
    nt.links.new(index.outputs[0], mramp.inputs[0])
    nt.links.new(attr.outputs["Alpha"], is_mat.inputs[0])
    nt.links.new(is_mat.outputs[0], pick.inputs[0])
    nt.links.new(ramp.outputs[0], pick.inputs[1])
    nt.links.new(mramp.outputs[0], pick.inputs[2])
    nt.links.new(pick.outputs[0], mul.inputs[1])
    nt.links.new(sep.outputs[1], mul.inputs[2])
    nt.links.new(mul.outputs[0], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.85
    return mat


def _reset():
    bpy.ops.wm.read_homefile(use_empty=True)


# Per family and variant, what the last build measured: LOD0's size (x, y, z metres), the fixed
# materials it is made of and the triangles of LOD0 and LOD1 (for the structures' catalogue).
MEASURED = {}


def _materials_of(mesh):
    # The MATERIALS a mesh's faces carry (decoded from the "Col" alpha as the shader does), by name.
    attr = mesh.color_attributes["Col"]
    vals = [0.0] * (len(attr.data) * 4)
    attr.data.foreach_get("color", vals)
    found = {int(round((1.0 - a) * 32.0)) for a in vals[3::4]}
    return [m for m, (i, _) in sorted(MATERIALS.items(), key=lambda kv: kv[1][0]) if i in found]


def build_family(name, root, export=True):
    """Builds one family's variants (LOD0, LOD1, and CARD for trees), saves
    <root>/<folder>/<name>.blend and exports <name>.glb. Returns triangle counts."""
    import os
    folder, variants, card = _families()[name]
    _reset()
    scene = bpy.context.scene
    coll = bpy.data.collections.new(name)
    scene.collection.children.link(coll)
    mat = _preview_material()
    counts = {}
    x = 0.0
    for vi, (vname, fn) in enumerate(variants):
        # A seed from the names (str hash() changes with every Python run), so a rebuild is the same mesh.
        seed = zlib.crc32(("%s/%s" % (name, vname)).encode()) & 0xFFFF
        # `card` set: the variant's own function draws its CARD at lod 2.
        for lod in ((0, 1, 2) if card else (0, 1)):
            p = Part(seed=seed)
            if fn(p, lod) is False:   # a state this variant cannot be in
                p.bm.free()
                continue
            tag = "CARD" if lod == 2 else "LOD%d" % lod
            ob = p.finish("%s_%s_%s" % (name, vname, tag), coll)
            counts["%s_%s" % (vname, tag)] = sum(len(f.vertices) - 2 for f in ob.data.polygons)
            ob.data.materials.append(mat)
            ob.location = (x, lod * 30.0, 0.0)
            if lod == 0:
                MEASURED.setdefault(name, {})[vname] = {"size": [round(d, 2) for d in ob.dimensions], "materials": _materials_of(ob.data)}
        MEASURED.get(name, {}).get(vname, {})["tris"] = [counts.get("%s_LOD%d" % (vname, k), 0) for k in (0, 1)]
        x += 30.0
    import structures
    structures.check_budget(name, counts)
    out_dir = os.path.join(root, folder)
    os.makedirs(out_dir, exist_ok=True)
    blend = os.path.join(out_dir, name + ".blend")
    glb = os.path.join(out_dir, name + ".glb")
    # Every object exports at the origin; the row is only for looking at the .blend.
    if export:
        saved = {ob.name: ob.location.copy() for ob in coll.objects}
        for ob in coll.objects:
            ob.location = (0.0, 0.0, 0.0)
        bpy.ops.object.select_all(action='DESELECT')
        bpy.ops.export_scene.gltf(filepath=glb, export_format='GLB', export_yup=True, export_apply=True,
                                  export_materials='NONE', export_vertex_color='NAME', export_vertex_color_name="Col",
                                  export_all_vertex_colors=False, export_normals=True, export_texcoords=False,
                                  export_animations=False, export_extras=False)
        for ob in coll.objects:
            ob.location = saved[ob.name]
    bpy.ops.wm.save_as_mainfile(filepath=blend, compress=True)
    return counts


def build_all(root, names=None):
    out = {}
    for n in (names or FAMILIES):
        out[n] = build_family(n, root)
    return out
