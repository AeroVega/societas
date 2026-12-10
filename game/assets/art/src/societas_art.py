# Societas scenery assets (sprint 13): every mesh the scenery draws, made in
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
#   trees also have a CARD: a crown of 4 to 8 faces for the far band.
# - The .blend holds a preview material (a constant colour ramp over the slots,
#   the temperate palette) so the file reads in Blender; it is not exported.

import bpy
import bmesh
import math
import random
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


# --- A mesh under construction ---------------------------------------------------------

class Part:
    def __init__(self, seed=1):
        self.bm = bmesh.new()
        self.col = self.bm.loops.layers.float_color.new("Col")
        self.rng = random.Random(seed)
        self.smooth = set()

    def paint(self, faces, slot, shade=1.0, sway=0.0, smooth=False):
        s = SLOTS[slot] / 15.0 if isinstance(slot, str) else slot / 15.0
        for f in faces:
            f.smooth = smooth
            for l in f.loops:
                sh = shade(l.vert.co) if callable(shade) else shade
                sw = sway(l.vert.co) if callable(sway) else sway
                l[self.col] = (s, max(0.0, min(1.0, sh)), max(0.0, min(1.0, sw)), 1.0)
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
        ob = bpy.data.objects.new(name, me)
        collection.objects.link(ob)
        return ob


# Shade helpers.
def ground_ao(z_full, lo=0.55):
    return lambda co: lo + (1.0 - lo) * max(0.0, min(1.0, co.z / z_full))


def tip_sway(z0, z1):
    return lambda co: max(0.0, min(1.0, (co.z - z0) / max(z1 - z0, 1e-3)))


# --- Trees ----------------------------------------------------------------------------------

def conifer(p, lod, age):
    # age 0 young, 1 mature, 2 old
    H = [5.5, 15.0, 22.0][age]
    tiers = [[3, 2], [6, 3], [5, 3]][age][lod]
    seg = [[10, 6], [12, 6], [12, 6]][age][lod]
    trunk_r = [0.16, 0.38, 0.62][age]
    rng = p.rng
    p.tube((0, 0, -0.4), (0, 0, H * 0.92), trunk_r, trunk_r * 0.25, 6 if lod == 0 else 4, "bark", ground_ao(H * 0.3, 0.4))
    base = [0.9, 2.2, 6.0][age]
    for i in range(tiers):
        t = i / max(tiers - 1, 1)
        z0 = base + (H - base) * (t ** 0.95) * 0.86
        r = (1.0 - t * 0.78) * [1.5, 3.6, 3.4][age]
        if age == 2 and 0 < i < tiers - 1 and i % 2 == 1:
            r *= 0.62  # old: thinned, gappy tiers
        h = (H - base) / tiers * 1.9
        # A cone with a ragged, drooping skirt.
        rings = 2 if lod == 0 else 1
        verts_ring = []
        for k in range(rings + 1):
            f = k / rings
            ring = []
            for s in range(seg):
                a = (s + 0.5 * (k % 2)) / seg * math.tau
                jag = 1.0 + (0.22 * (rng.random() - 0.4) if k == 0 else 0.08 * rng.random())
                rr = r * (1.0 - f * 0.62) * jag
                zz = z0 - (0.35 * r if k == 0 else 0.0) + f * h * 0.55 + (0.25 * rng.random() if k == 0 else 0)
                ring.append(p.bm.verts.new((math.cos(a) * rr, math.sin(a) * rr, zz)))
            verts_ring.append(ring)
        apex = p.bm.verts.new((rng.uniform(-0.1, 0.1), rng.uniform(-0.1, 0.1), z0 + h))
        faces = []
        for k in range(rings):
            a_, b_ = verts_ring[k], verts_ring[k + 1]
            for s in range(seg):
                faces.append(p.bm.faces.new((a_[s], a_[(s + 1) % seg], b_[(s + 1) % seg], b_[s])))
        top = verts_ring[-1]
        for s in range(seg):
            faces.append(p.bm.faces.new((top[s], top[(s + 1) % seg], apex)))
        under = p.bm.faces.new(list(reversed(verts_ring[0])))
        p.paint([under], "leaf", 0.35)
        slot = "leaf" if (i + age) % 3 else "leaf2"
        p.paint(faces, slot, lambda co, z0=z0, h=h: 0.55 + 0.45 * max(0.0, min(1.0, (co.z - z0 + 0.4) / h)),
                tip_sway(base, H), smooth=False)
    if age == 2 and lod == 0:
        # A dead snag at the top and a bare branch.
        p.tube((0, 0, H * 0.9), (0.3, 0.1, H * 1.06), 0.14, 0.03, 4, "bark", 0.8)
        p.tube((0, 0, H * 0.45), (2.4, 0.6, H * 0.52), 0.12, 0.03, 4, "bark", 0.8)


def broadleaf(p, lod, age):
    H = [5.0, 12.0, 15.0][age]
    rng = p.rng
    trunk_r = [0.14, 0.45, 0.85][age]
    crown_z = [3.2, 7.6, 9.0][age]
    p.tube((0, 0, -0.4), (0, 0, crown_z), trunk_r, trunk_r * 0.6, 7 if lod == 0 else 4, "bark", ground_ao(crown_z, 0.35))
    sub = 2 if lod == 0 else 1
    if age == 0:
        p.blob((0, 0, 3.6), 1.4, sub, "leaf2", squash=1.15, rough=0.25, sway=0.8)
        return
    # Limbs to a few crown masses.
    masses = [(0, 0, crown_z + 1.6, 3.4)] if age == 1 else [(0, 0, crown_z + 2.2, 3.6)]
    n_side = [0, 4, 5][age] if lod == 0 else [0, 2, 3][age]
    for k in range(n_side):
        a = k / max(n_side, 1) * math.tau + rng.uniform(-0.3, 0.3)
        d = [0, 2.8, 4.2][age]
        z = crown_z + rng.uniform(-0.4, 1.4)
        masses.append((math.cos(a) * d, math.sin(a) * d, z, [0, 2.4, 2.7][age] * rng.uniform(0.85, 1.15)))
    for i, (x, y, z, r) in enumerate(masses):
        if i > 0:
            p.tube((0, 0, crown_z - 1.0), (x * 0.8, y * 0.8, z - 0.6), trunk_r * 0.5, trunk_r * 0.22, 5 if lod == 0 else 3, "bark", 0.7)
        if age == 2 and i == len(masses) - 1 and lod == 0:
            # Old: one limb dead and bare.
            p.tube((x * 0.8, y * 0.8, z - 0.6), (x * 1.5, y * 1.5, z + 1.8), trunk_r * 0.2, 0.04, 4, "bark", 0.9)
            continue
        slot = "leaf" if i % 2 == 0 else "leaf2"
        p.blob((x, y, z), r, sub, slot, squash=0.82, rough=0.28, sway=lambda co, z=z, r=r: 0.3 + 0.7 * max(0, (co.z - z + r) / (2 * r)))
    if age == 2 and lod == 0:
        # Exposed roots.
        for k in range(5):
            a = k / 5 * math.tau
            p.tube((0, 0, 0.6), (math.cos(a) * 1.9, math.sin(a) * 1.9, -0.25), 0.32, 0.08, 4, "bark", 0.55)


def palm(p, lod, age):
    H = [2.2, 9.5, 15.0][age]
    rng = p.rng
    lean = [0.0, 1.6, 2.6][age]
    segs = [2, 6, 8][age] if lod == 0 else [1, 3, 4][age]
    pts = []
    for i in range(segs + 1):
        t = i / segs
        pts.append(Vector((lean * t * t, 0.0, H * t)))
    r0 = [0.25, 0.32, 0.34][age]
    for i in range(segs):
        rr0 = r0 * (1.0 - 0.3 * i / segs) * (1.12 if i % 2 == 0 else 1.0)
        p.tube(pts[i], pts[i + 1], rr0, rr0 * 0.9, 6 if lod == 0 else 4, "bark", 0.55 + 0.4 * i / segs, cap=False)
    top = pts[-1]
    n_fronds = [6, 9, 8][age] if lod == 0 else [4, 6, 5][age]
    flen = [2.2, 4.4, 4.0][age]
    for k in range(n_fronds):
        a = k / n_fronds * math.tau + rng.uniform(-0.2, 0.2)
        droop = rng.uniform(0.25, 0.6) + (0.5 if age == 2 and k % 3 == 0 else 0.0)
        dirv = Vector((math.cos(a), math.sin(a), 0))
        side = Vector((-math.sin(a), math.cos(a), 0)) * flen * 0.16
        n_s = 3 if lod == 0 else 2
        prev = [top, top]
        for s in range(1, n_s + 1):
            t = s / n_s
            c = top + dirv * flen * t + Vector((0, 0, flen * (0.35 * t - droop * t * t)))
            w = math.sin(t * math.pi) * (1.0 if s < n_s else 0.25)
            l_, r_ = c - side * w, c + side * w
            slot = "leaf2" if (age == 2 and k % 3 == 0) else "leaf"
            if age == 2 and k % 3 == 0:
                slot = "thatch"  # old: dead, hanging fronds
            p.quad(prev[0], prev[1], r_, l_, slot, 0.6 + 0.4 * (1 - t), sway=0.3 + 0.7 * t, both=True)
            prev = [l_, r_]
    if lod == 0 and age >= 1:
        for k in range(4):
            a = k * 1.6
            p.blob(top + Vector((math.cos(a) * 0.35, math.sin(a) * 0.35, -0.45)), 0.22, 1, "paint", rough=0.1, sway=0.0)


def scrub(p, lod, age):
    rng = p.rng
    sub = 2 if lod == 0 else 1
    if age == 0:
        # A low bush: a few clumps.
        for k in range(3 if lod == 0 else 2):
            a = k * 2.1
            p.blob((math.cos(a) * 0.5, math.sin(a) * 0.5, 0.45), 0.7, sub - (1 if lod else 0) if sub > 1 else 1, "leaf2", squash=0.7, rough=0.3, sway=0.5)
        return
    if age == 1:
        p.tube((0, 0, -0.2), (0.1, 0, 1.0), 0.12, 0.08, 5, "bark", 0.5)
        for k in range(5 if lod == 0 else 3):
            a = k / 5 * math.tau + rng.random()
            d = rng.uniform(0.6, 1.1)
            p.blob((math.cos(a) * d, math.sin(a) * d, 1.1 + rng.uniform(-0.2, 0.4)), rng.uniform(0.8, 1.1), 1 if lod else 2,
                   "leaf" if k % 2 else "leaf2", squash=0.65, rough=0.3, sway=0.5)
        return
    # Old: a flat-topped thorn tree (savanna's silhouette).
    p.tube((0, 0, -0.3), (0.3, 0, 3.0), 0.28, 0.18, 6 if lod == 0 else 4, "bark", ground_ao(3.0, 0.4))
    for k in range(4 if lod == 0 else 2):
        a = k / 4 * math.tau + 0.4
        tip = Vector((0.3 + math.cos(a) * 2.2, math.sin(a) * 2.2, 4.2))
        p.tube((0.3, 0, 2.8), tip, 0.14, 0.06, 4, "bark", 0.7)
    p.blob((0.3, 0, 4.6), 3.6, sub, "leaf", squash=0.22, rough=0.22, sway=0.6, stretch=(1.0, 0.85))


def tree_card(p, kind, age):
    # The far band's tree: its height and crown radius by kind and age.
    if kind == "conifer":
        H = [5.5, 15.0, 22.0][age]
        R = [1.5, 3.6, 3.0][age]
    elif kind == "broadleaf":
        H = [5.0, 12.0, 15.0][age]
        R = [1.4, 5.4, 7.0][age]
    elif kind == "palm":
        H = [2.4, 10.5, 16.0][age]
        R = [2.0, 4.0, 3.6][age]
    else:
        H = [1.2, 2.2, 5.2][age]
        R = [1.2, 1.8, 3.8][age]
    # A crown of a few faces (the far band draws trees a few pixels tall, where
    # every triangle costs and a trunk would be under a pixel): a pyramid for
    # the conifer, a double pyramid for the others, its widest ring where the
    # silhouette above is widest.
    widest = {"conifer": 0.12, "broadleaf": 0.62, "palm": 0.86}.get(kind, 0.6)
    eq = H * widest
    turn = 0.4 * age
    ring = [(math.cos(turn + k * math.tau / 4) * R, math.sin(turn + k * math.tau / 4) * R, eq) for k in range(4)]
    top = (0.0, 0.0, H)
    for k in range(4):
        a, b = ring[k], ring[(k + 1) % 4]
        p.tri(a, b, top, "leaf", [0.95, 0.8, 0.9, 0.72][k])
    if kind != "conifer":
        bottom = (0.0, 0.0, max(H * 0.18, eq - R * 0.9))
        for k in range(4):
            a, b = ring[k], ring[(k + 1) % 4]
            p.tri(b, a, bottom, "leaf2" if kind != "palm" else "leaf", 0.62)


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
        p.box((3.0, 3.6, 1.0), (3.6, 2.2, 0.1), "timber", 0.7)  # shelter roof
        p.box((3.0, 3.6, 1.0), (3.6, 2.2, 0.1), "thatch", 1.0, tilt=(0.25, 'X'))
        for dx in (-1.6, 1.6):
            p.tube((3.0 + dx, 2.6, 0), (3.0 + dx, 2.6, 1.3), 0.08, 0.08, 4, "timber", 0.7)
            p.tube((3.0 + dx, 4.6, 0), (3.0 + dx, 4.6, 0.8), 0.08, 0.08, 4, "timber", 0.7)
        p.box((-2.0, -1.5, 0.25), (1.8, 0.5, 0.5), "timber", 0.8)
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
        p.box((0, -r - 0.02, 1.9), (0.8, 0.05, 1.0), "timber", 0.45)  # hatch
        p.tube((0.0, -r - 1.4, 0.0), (0.0, -r - 0.2, 1.9), 0.06, 0.06, 3, "timber", 0.7)  # ladder rails
        p.tube((0.5, -r - 1.4, 0.0), (0.5, -r - 0.2, 1.9), 0.06, 0.06, 3, "timber", 0.7)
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

def boulder(p, lod, kind):
    sub = 2 if lod == 0 else 1
    if kind == 0:
        # A rounded granite boulder.
        p.blob((0, 0, 0.9), 1.6, sub, "rock", squash=0.7, rough=0.22, smooth=False,
               shade=lambda co: 0.5 + 0.5 * max(0.0, min(1.0, co.z / 2.0)))
    elif kind == 1:
        # An angular slab tor: two stacked blocks, tilted.
        p.blob((0, 0, 0.7), 1.8, sub, "stone", squash=0.45, rough=0.32, smooth=False, stretch=(1.2, 0.8),
               shade=lambda co: 0.5 + 0.5 * max(0.0, min(1.0, co.z / 2.5)))
        p.blob((0.4, 0.2, 1.9), 1.1, sub, "stone", squash=0.5, rough=0.35, smooth=False, stretch=(1.1, 0.8),
               shade=lambda co: 0.6 + 0.4 * max(0.0, min(1.0, co.z / 2.5)))
    else:
        # A split boulder grown over with moss on its north side.
        for sx in (-1, 1):
            p.blob((sx * 0.75, 0, 0.8), 1.25, sub, "rock", squash=0.75, rough=0.25, smooth=False, stretch=(0.6, 1.0),
                   shade=lambda co: 0.5 + 0.5 * max(0.0, min(1.0, co.z / 1.8)))
        if lod == 0:
            p.blob((0.0, 0.9, 1.3), 0.9, 1, "moss", squash=0.45, rough=0.3)


def boulder_card(p, kind):
    # Far-band rock outcrops (4-8 tris): broad grounded footprints (z = -0.25)
    # matching each variant's LOD1 height, width, and stone/rock palette slot.
    shades = [0.95, 0.76, 0.86, 0.64, 0.90, 0.72]
    if kind == 0:
        # Rounded granite outcrop: 4-sided asymmetric pyramid.
        ring = [(math.cos(0.35 + k * math.tau / 4) * 1.65,
                 math.sin(0.35 + k * math.tau / 4) * 1.55, -0.25) for k in range(4)]
        top = (0.10, -0.06, 1.95)
        for k in range(4):
            p.tri(ring[k], ring[(k + 1) % 4], top, "rock", shades[k])
    elif kind == 1:
        # Slab tor: wide directional block rising toward an offset crest.
        ring = [(math.cos(0.2 + k * math.tau / 5) * 2.15,
                 math.sin(0.2 + k * math.tau / 5) * 1.45, -0.25) for k in range(5)]
        top = (0.35, 0.16, 2.40)
        for k in range(5):
            p.tri(ring[k], ring[(k + 1) % 5], top, "stone", shades[k])
    else:
        # Split boulder: twin cleft crags sharing a wide skirt (8 tris).
        for si, sx in enumerate((-0.72, 0.72)):
            turn = 0.25 + si * 0.45
            ring = [(sx + math.cos(turn + k * math.tau / 4) * 1.05,
                     math.sin(turn + k * math.tau / 4) * 1.25, -0.25) for k in range(4)]
            top = (sx * 1.08, 0.05 * (1 - 2 * si), 1.85 - si * 0.10)
            for k in range(4):
                p.tri(ring[k], ring[(k + 1) % 4], top, "rock", shades[(k + si) % 4])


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
    else:
        # compound wooden fence (6.0 m along Y), deep posts.
        L = 6.0
        for y in (-2.8, -0.95, 0.95, 2.8) if lod == 0 else (-2.6, 2.6):
            p.tube((0, y, -0.4), (0, y, 1.15), 0.1, 0.08, 4, "bark", 0.7)
        for z in (0.45, 0.95):
            p.box((0, 0, z), (0.09, L, 0.12), "timber", 0.82)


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


def _families():
    T = lambda f, a: (lambda p, lod: f(p, lod, a))
    return {
        "tree_conifer": ("trees", [("young", T(conifer, 0)), ("mature", T(conifer, 1)), ("old", T(conifer, 2))], "conifer"),
        "tree_broadleaf": ("trees", [("young", T(broadleaf, 0)), ("mature", T(broadleaf, 1)), ("old", T(broadleaf, 2))], "broadleaf"),
        "tree_palm": ("trees", [("young", T(palm, 0)), ("mature", T(palm, 1)), ("old", T(palm, 2))], "palm"),
        "tree_scrub": ("trees", [("young", T(scrub, 0)), ("mature", T(scrub, 1)), ("old", T(scrub, 2))], "scrub"),
        "crop_field": ("farm", [("ripe", T(crop_field, 0)), ("harvested", T(crop_field, 1)), ("fallow", T(crop_field, 2))], None),
        "livestock_pen": ("farm", [("settled", T(pen, 0)), ("worn", T(pen, 1)), ("abandoned", T(pen, 2))], None),
        "hut": ("buildings", [("settled", T(hut, 0)), ("worn", T(hut, 1)), ("abandoned", T(hut, 2))], None),
        "hall": ("buildings", [("settled", T(hall, 0)), ("worn", T(hall, 1)), ("abandoned", T(hall, 2))], None),
        "granary": ("buildings", [("settled", T(granary, 0)), ("worn", T(granary, 1)), ("abandoned", T(granary, 2))], None),
        "warehouse": ("buildings", [("settled", T(warehouse, 0)), ("worn", T(warehouse, 1)), ("abandoned", T(warehouse, 2))], None),
        "boats": ("boats", [("rowing", T(boat, 0)), ("sailing", T(boat, 1)), ("moored", T(boat, 2))], None),
        "river_craft": ("rivers", [("skiff", river_skiff), ("landing", river_landing), ("transfer", river_transfer)], None),
        "harbour_props": ("props", [("rope_coil", lambda p, lod: rope_coil(p, lod)), ("basket", lambda p, lod: basket(p, lod)),
                                    ("dock_post", lambda p, lod: dock_post(p, lod))], None),
        "ways": ("ways", [("track", lambda p, lod: track(p, lod)), ("paved", lambda p, lod: paved(p, lod)),
                          ("bridge", lambda p, lod: bridge(p, lod))], None),
        "walls": ("walls", [("field_wall", T(stone_wall, 0)), ("terrace_step", T(stone_wall, 1)), ("gate_wall", T(stone_wall, 2))], None),
        "boulders": ("rocks", [("rounded", T(boulder, 0)), ("slab", T(boulder, 1)), ("split", T(boulder, 2))], "boulder"),
        "ruins": ("ruins", [("collapsed_wall", T(ruin, 0)), ("overgrown_foundation", T(ruin, 1)), ("fallen_hearth", T(ruin, 2))], None),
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
                                   ("market", T(workshop, 3))], None),
        "town_house": ("buildings", [("timber", T(town_house, 0)), ("cottage", T(town_house, 1)), ("storehouse", T(town_house, 2))], None),
        "vehicles": ("vehicles", [("handcart", T(vehicle, 0)), ("cart_import", T(vehicle, 1)), ("cart_local", T(vehicle, 2)),
                                  ("wagon", T(vehicle, 3))], None),
        "people": ("people", [("porter_import", T(person, 0)), ("porter_local", T(person, 1)), ("worker", T(person, 2)),
                              ("villager", T(person, 3))], None),
        "town_props": ("props", [("well", T(town_prop, 0)), ("lantern", T(town_prop, 1)), ("drying_net", T(town_prop, 2)),
                                 ("boardwalk", T(town_prop, 3)), ("fence", T(town_prop, 4))], None),
        # Knowledge travels.
        "defences": ("culture", [("palisade", palisade), ("palisade_gate", palisade_gate), ("stone_wall", stone_wall_ring)], None),
        "works": ("culture", [("canal", canal), ("plough_team", plough_team), ("drying_rack", drying_rack)], None),
        "shrines": ("culture", [("river_posts", river_posts), ("ancestor_stones", ancestor_stones), ("feast_ground", feast_ground),
                                ("war_poles", war_poles)], None),
        "seats": ("culture", [("chief_hall", chief_hall), ("council_ring", council_ring), ("raised_store", raised_store),
                              ("clay_store", clay_store)], None),
    }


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
    nt.links.new(ramp.outputs[0], mul.inputs[1])
    nt.links.new(sep.outputs[1], mul.inputs[2])
    nt.links.new(mul.outputs[0], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.85
    return mat


def _reset():
    bpy.ops.wm.read_homefile(use_empty=True)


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
        for lod in (0, 1):
            p = Part(seed=hash((name, vname)) & 0xFFFF)
            fn(p, lod)
            counts["%s_LOD%d" % (vname, lod)] = p.tri_count()
            ob = p.finish("%s_%s_LOD%d" % (name, vname, lod), coll)
            ob.data.materials.append(mat)
            ob.location = (x, lod * 30.0, 0.0)
        if card:
            p = Part(seed=vi)
            if card == "boulder":
                boulder_card(p, vi)
            else:
                tree_card(p, card, vi)
            counts["%s_CARD" % vname] = p.tri_count()
            ob = p.finish("%s_%s_CARD" % (name, vname), coll)
            ob.data.materials.append(mat)
            ob.location = (x, 60.0, 0.0)
        x += 30.0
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
