# The beast of the cold ages (life_scenes/life_ice.gd), built by early_life.py:
#
#   blender --background --factory-startup --python game/assets/art/src/early_life.py -- shaggy
#
# Low, deep and slow, under a coat that hangs to its knees, its head carried under the hump of its
# shoulders. It stands on the bones of the grazers (early_animals.py), set for another body, so the same
# hand walks it (scripts/life/life_grazer.gd). Metres, Z up, facing +Y; the hump is 1.15 m high as built, and
# the scenes stand it up larger.
import math

import bpy
import numpy as np
from mathutils import Vector

import early_animals as ea
import early_life as el

st = el.step

JOINTS = {
    "withers": (0, 0.250, 1.060), "chest": (0, 0.300, 0.800), "mid": (0, -0.020, 0.880), "loin": (0, -0.250, 0.880),
    "pelvis": (0, -0.390, 0.840), "tail": (0, -0.565, 0.830), "tail2": (0, -0.600, 0.740), "tail3": (0, -0.600, 0.650),
    "neck1": (0, 0.400, 0.840), "neck2": (0, 0.490, 0.850), "neck3": (0, 0.570, 0.850), "poll": (0, 0.640, 0.845),
    "nose": (0, 0.840, 0.540), "jaw": (0, 0.660, 0.740), "chin": (0, 0.790, 0.520),
    "ear": (0.100, 0.620, 0.820), "ear_tip": (0.200, 0.585, 0.770),
    "scapula": (0.090, 0.270, 0.860), "shoulder": (0.125, 0.410, 0.660), "elbow": (0.120, 0.290, 0.550), "carpus": (0.110, 0.315, 0.300),
    "fore_fetlock": (0.105, 0.310, 0.105), "fore_hoof": (0.105, 0.345, 0.040), "fore_toe": (0.105, 0.390, 0.0),
    "hip": (0.100, -0.390, 0.740), "stifle": (0.135, -0.240, 0.530), "hock": (0.115, -0.470, 0.340),
    "hind_fetlock": (0.105, -0.440, 0.105), "hind_hoof": (0.105, -0.405, 0.040), "hind_toe": (0.105, -0.360, 0.0),
}
UMBER, RUST, STRAW, DARK = (0.085, 0.047, 0.026), (0.190, 0.098, 0.045), (0.420, 0.300, 0.170), (0.030, 0.020, 0.016)


def foot(s, y0, x0):
    s.tube([(x0, y0, 0.150, 0.036, 0.036, 0.040), (x0, y0 + 0.006, 0.105, 0.040, 0.040, 0.044), (x0, y0 + 0.024, 0.062, 0.040, 0.040, 0.042)], 0.02, 12)
    for side in (-1, 1):
        x = x0 + side * 0.022
        s.tube([(x, y0 + 0.020, 0.058, 0.022, 0.040, 0.036), (x, y0 + 0.034, 0.024, 0.024, 0.050, 0.044), (x, y0 + 0.040, -0.004, 0.026, 0.058, 0.050)], 0.006, 10)


def body():
    s = ea.Solid((0, -0.70, -0.012), (0.34, 0.98, 1.26), 0.0052)
    s.tube([(0, 0.470, 0.760, 0.110, 0.130, 0.150), (0, 0.360, 0.780, 0.170, 0.220, 0.250), (0, 0.220, 0.780, 0.200, 0.255, 0.290), (0, 0.060, 0.780, 0.212, 0.220, 0.280), (0, -0.120, 0.780, 0.205, 0.185, 0.255),
            (0, -0.300, 0.780, 0.188, 0.165, 0.215), (0, -0.430, 0.770, 0.160, 0.145, 0.180), (0, -0.540, 0.750, 0.105, 0.105, 0.130)][::-1], 0.03, 40)
    s.tube([(0, -0.40, 0.905, 0.070, 0.040, 0.05), (0, -0.15, 0.945, 0.070, 0.040, 0.05), (0, 0.10, 1.030, 0.075, 0.060, 0.07), (0, 0.24, 1.075, 0.080, 0.070, 0.08), (0, 0.36, 1.020, 0.080, 0.060, 0.08), (0, 0.48, 0.920, 0.070, 0.045, 0.06)], 0.10, 26)
    # Neck and head, hung low.
    s.tube([(0, 0.380, 0.830, 0.140, 0.170, 0.190), (0, 0.500, 0.840, 0.120, 0.130, 0.170), (0, 0.610, 0.835, 0.100, 0.092, 0.120)], 0.06, 14)
    s.tube([(0, 0.620, 0.845, 0.100, 0.080, 0.090), (0, 0.690, 0.775, 0.096, 0.076, 0.090), (0, 0.750, 0.685, 0.076, 0.062, 0.076), (0, 0.805, 0.600, 0.066, 0.056, 0.062), (0, 0.835, 0.548, 0.062, 0.046, 0.050)], 0.03, 28)
    s.ball((0.080, 0.708, 0.760), (0.026, 0.030, 0.026), 0.02)
    s.ball((0.097, 0.716, 0.758), (0.018, 0.018, 0.014), 0.004, cut=True)
    s.ball((0.032, 0.876, 0.560), (0.014, 0.016, 0.010), 0.004, cut=True)
    s.tube([(0.066, 0.775, 0.545, 0.012, 0.003, 0.003), (0.052, 0.830, 0.525, 0.014, 0.003, 0.003), (0.0, 0.862, 0.516, 0.016, 0.003, 0.003)], 0.004, 12, cut=True)
    # Quarters and legs, thick to the ground.
    s.ball((0.110, 0.330, 0.760), (0.085, 0.130, 0.210), 0.12, (14, 0, 0))
    s.ball((0.105, -0.390, 0.700), (0.082, 0.150, 0.190), 0.12, (16, 0, 0))
    s.tube([(0.120, 0.330, 0.650, 0.070, 0.100, 0.100), (0.120, 0.295, 0.550, 0.058, 0.078, 0.070), (0.114, 0.310, 0.420, 0.044, 0.050, 0.046), (0.110, 0.318, 0.300, 0.042, 0.044, 0.042), (0.106, 0.312, 0.200, 0.034, 0.036, 0.038), (0.105, 0.310, 0.140, 0.036, 0.037, 0.040)][::-1], 0.05, 26)
    foot(s, 0.310, 0.105)
    s.tube([(0.128, -0.290, 0.590, 0.066, 0.110, 0.100), (0.126, -0.340, 0.500, 0.054, 0.082, 0.070), (0.118, -0.430, 0.400, 0.040, 0.052, 0.044), (0.115, -0.470, 0.340, 0.038, 0.044, 0.042), (0.108, -0.455, 0.220, 0.031, 0.034, 0.036), (0.105, -0.440, 0.140, 0.034, 0.036, 0.039)][::-1], 0.05, 26)
    foot(s, -0.440, 0.105)
    return s.floor(0.0)


def coat(p, n):
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    wild = 0.05 * el.fbm(p * 7.0, 14, 3)
    rgb = el.mix(UMBER, RUST, st(0.62, 0.98, z + wild))
    saddle = np.exp(-(((y + 0.12) / 0.20) ** 2)) * st(0.84, 0.94, z + wild)
    rgb = el.mix(rgb, STRAW, 0.80 * saddle)
    rgb = el.mix(rgb, DARK, 0.75 * st(0.60, 0.70, y) * (z < 0.95))
    muzzle = st(0.640, 0.560, z) * st(0.70, 0.76, y)
    rgb = el.mix(rgb, (0.46, 0.38, 0.29), 0.75 * muzzle)
    leg = st(0.42, 0.30, z) * (y < 0.60)
    rgb = el.mix(rgb, (0.36, 0.27, 0.18), 0.65 * leg)
    hoof = st(0.055, 0.045, z)
    rgb = el.mix(rgb, DARK, hoof)
    nose = st(0.850, 0.870, y) * st(0.60, 0.585, z)
    rgb = el.mix(rgb, DARK, nose)
    kind = np.where((hoof > 0.5) | (nose > 0.6), 1.0, 0.5)
    long = np.where(kind > 0.75, 0.0, 0.9 - 0.6 * leg - 0.6 * st(0.62, 0.70, y))
    return rgb * (0.88 + 0.16 * el.fbm(p * np.array([22.0, 10.0, 18.0]), 12, 3))[:, None], kind, long


def skirts(ob):
    """The long hair: from the flanks, the throat and the hump, hanging as it grows."""
    rng = np.random.default_rng(11)
    p, n = el.points(ob)
    x, y, z = np.abs(p[:, 0]), p[:, 1], p[:, 2]
    side = np.abs(n[:, 0])
    want = np.where((z > 0.46) & (z < 0.98) & (y > -0.60) & (y < 0.60) & (side > 0.25), 1.0, 0.0)
    want += np.where((z > 0.50) & (z < 0.80) & (y > 0.36) & (y < 0.66) & (n[:, 2] < 0.2), 1.6, 0.0)
    want += np.where((z > 0.86) & (y > 0.05), 0.5, 0.0)
    want *= np.where((y > 0.62), 0.0, 1.0)
    pick = rng.choice(len(p), 3400, p=want / want.sum(), replace=False)
    L = el.Leaves()
    for i in pick:
        q, m = Vector(p[i]), Vector(n[i])
        low = st(0.86, 0.56, np.array([q.z]))[0]
        long = (0.10 + 0.20 * low) * rng.uniform(0.7, 1.25)
        # As far down as the knee and no further.
        long = min(long, max(q.z - 0.30, 0.05))
        out = (m * 0.55 + Vector((0, -0.22, 0))).normalized()
        c = Vector(el.mix(el.mix(UMBER, RUST, np.array([rng.uniform(0.1, 0.8)])), STRAW, np.array([0.35 * max(rng.random() - 0.55, 0) * 2]))[0])
        if abs(q.y + 0.12) < 0.20 and q.z > 0.84:
            c = c.lerp(Vector(STRAW), 0.7)
        wide = rng.uniform(0.0045, 0.0085)
        L.blade(q - m * 0.006, out, (m * 0.20 + Vector((0, -0.10, -1.0))).normalized(), long, wide, rng.uniform(-0.12, 0.10),
                lambda u, s, c=c: c * (0.50 + 0.70 * u), lambda u: 0.5, 4, 0.3)
    return L.make("Skirts", 0.05)


def horn(sign):
    """From a boss across the brow, down by the cheeks, and up and out to a point."""
    path = [Vector((sign * x, y, z)) for x, y, z, *_ in ea.spline([(0.004, 0.655, 0.925), (0.070, 0.660, 0.915), (0.150, 0.650, 0.840), (0.205, 0.670, 0.735), (0.255, 0.735, 0.690), (0.300, 0.810, 0.735), (0.315, 0.850, 0.815)], 46)]
    n, sides = len(path) - 1, 14
    verts, faces, shade = [], [], []
    for i, p in enumerate(path):
        t = i / n
        d = (path[min(i + 1, n)] - path[max(i - 1, 0)]).normalized()
        a = d.cross(Vector((0, 1, 0.2))).normalized()
        b = d.cross(a)
        r = (0.052 * (1 - t) ** 0.75 + 0.003) * (1 + 0.05 * math.sin(t * 70) * (1 - t))
        for k in range(sides):
            c = k / sides * math.tau
            verts.append(p + (a * math.cos(c) * (0.62 + 0.38 * min(t * 3, 1)) + b * math.sin(c)) * r)
            shade.append(0.55 + 0.9 * t + 0.10 * math.sin(t * 70))
    for i in range(n):
        for k in range(sides):
            j = (k + 1) % sides
            faces.append((i * sides + k, i * sides + j, (i + 1) * sides + j, (i + 1) * sides + k))
    faces.append(tuple(range(n * sides, (n + 1) * sides)))
    faces.append(tuple(range(sides))[::-1])
    return [tuple(v) for v in verts], faces, shade


def shaggy():
    kept = ea.JOINTS, ea.forward
    ea.JOINTS, ea.forward = JOINTS, lambda p: np.array(p, float)
    rig = ea.skeleton("Shaggy")
    ob = body().mesh("Hide")
    el.apply(ob, 26000)
    p, n = el.points(ob)
    rgb, kind, long = coat(p, n)
    ea.dress(ob, rgb, kind, long, 0.30 + 0.70 * el.open_sky(ob, 0.5, 36))
    ea.bind(ob, rig)
    hair = skirts(ob)
    q, _ = el.points(hair)
    c = np.empty(len(q) * 4, np.float32)
    hair.data.color_attributes["Col"].data.foreach_get("color", c)
    ea.dress(hair, c.reshape(-1, 4)[:, :3] ** 2, 0.5, 0.0)
    # It hangs from the ribs: shared between the bones of the trunk by where it grows.
    chest, hips, neck = st(0.0, 0.22, q[:, 1]), st(-0.14, -0.34, q[:, 1]), st(0.40, 0.52, q[:, 1])
    for bone, w in (("Neck1", neck), ("Chest", chest * (1 - neck)), ("Hips", hips), ("Trunk", 1 - np.maximum(chest, hips))):
        g = hair.vertex_groups.new(name=bone)
        for i in np.nonzero(w > 0.001)[0]:
            g.add([int(i)], float(w[i]), 'REPLACE')
    m = hair.modifiers.new("Armature", 'ARMATURE')
    m.object = rig
    hair.parent = rig
    for sign, tag in ((-1, "L"), (1, "R")):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=18, ring_count=12, radius=0.0165, location=(sign * 0.0945, 0.716, 0.758))
        ball = bpy.context.object
        ball.name = ball.data.name = "Eye" + tag
        el.only(ball)
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        el.smooth(ball)
        ea.dress(ball, (0.018, 0.010, 0.006), 1.0, 0.0)
        ea.bind(ball, rig, "Head")
        s = el.Sculpt().limb([(sign * 0.095, 0.625, 0.822, 0.020), (sign * 0.150, 0.605, 0.796, 0.027), (sign * 0.200, 0.588, 0.768, 0.010)])
        e = s.skin("Ear" + tag, 0.007, 3, 700)
        ea.dress(e, np.array(UMBER) * 1.3, 0.5, 0.5)
        ea.bind(e, rig, "Ear_" + tag)
        verts, faces, shade = horn(sign)
        h = ea.loose("Horn" + tag, verts, faces)
        ea.dress(h, np.array((0.200, 0.160, 0.115)) * np.array(shade)[:, None], 1.0, 0.0)
        ea.bind(h, rig, "Head")
    s = el.Sculpt().limb([(0, -0.555, 0.835, 0.034), (0, -0.595, 0.745, 0.040), (0, -0.602, 0.640, 0.020)])
    t = s.skin("Tail", 0.012, 3, 600)
    ea.dress(t, np.array(UMBER), 0.5, 0.8)
    q, _ = el.points(t)
    ea.bind(t, rig, ["Tail1", "Tail2"], st(0.80, 0.68, q[:, 2]))
    el.join([o for o in bpy.context.scene.collection.all_objects if o.type == 'MESH' and not o.name.startswith("Horn")], "Hide")
    el.join([bpy.data.objects["HornL"], bpy.data.objects["HornR"]], "Horns")
    ea.JOINTS, ea.forward = kept
