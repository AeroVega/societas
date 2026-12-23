# Builds the rocks of the opening (the title's asteroid field and the formation film):
#
#   blender --background --factory-startup --python game/assets/art/src/asteroids.py
#
# Writes game/assets/art/opening/asteroids.blend and .glb: seven shapes as LOD1 (mid distance) and
# LOD2 (specks), the first three also as LOD0 (the great rocks beside the camera). Every level
# samples one height function, so a shape keeps its silhouette from level to level. "Col" holds the
# baked light a rock gets: red the open sky (rays against the shape itself), green how far the
# point stands out of its surroundings (edges catch the star, hollows hold dust), blue the height
# from the centre. Also writes game/assets/textures/asteroid_detail.png, the tiling fine relief
# (normal in red and green, height in blue) that the rock and lava shaders lay over the shapes,
# and cosmic_noise.png, the tiling noise of the sky, the disc, the dust and the lava. Add
# "-- textures" or "-- rocks" to build only those.
import os
import sys

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "opening"))
TEXTURES = os.path.normpath(os.path.join(HERE, "..", "..", "textures"))
LEVELS = {0: 6, 1: 4, 2: 2}  # icosphere subdivisions, counted from the bare icosahedron

# Name, seed, stretch, planes that cut it, craters, how rough the broken faces are.
SHAPES = [
    ("Slab", 11, (1.22, 0.86, 0.88), 40, 12, 1.2),
    ("Crag", 23, (1.12, 0.92, 0.84), 30, 9, 1.35),
    ("Anvil", 37, (1.16, 0.84, 1.0), 38, 14, 1.2),
    ("Lump", 41, (1.0, 0.92, 0.88), 40, 14, 0.8),
    ("Shard", 59, (1.45, 0.70, 0.62), 14, 4, 0.9),
    ("Twin", 67, (1.35, 0.80, 0.78), 30, 8, 1.0),
    ("Chip", 83, (1.1, 0.62, 0.85), 12, 3, 0.8),
]


def hash3(ix, iy, iz, seed):
    h = (ix * 374761393 + iy * 668265263 + iz * 2147483647 + seed * 1274126177) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    h = ((h ^ (h >> 16)) * 2246822519) & 0xFFFFFFFF
    return h ^ (h >> 13)


def noise(p, seed):
    """Gradient noise, about -1 to 1."""
    i = np.floor(p).astype(np.int64)
    f = p - i
    w = f * f * f * (f * (f * 6 - 15) + 10)
    out = np.zeros(len(p))
    for c in range(8):
        o = np.array([c & 1, (c >> 1) & 1, (c >> 2) & 1])
        h = hash3(i[:, 0] + o[0], i[:, 1] + o[1], i[:, 2] + o[2], seed)
        a = (h & 0xFFFF) / 65536.0 * 2 * np.pi
        z = ((h >> 16) & 0xFFFF) / 65536.0 * 2 - 1
        s = np.sqrt(np.maximum(0, 1 - z * z))
        d = f - o
        g = np.cos(a) * s * d[:, 0] + np.sin(a) * s * d[:, 1] + z * d[:, 2]
        out += g * np.prod(np.where(o == 1, w, 1 - w), axis=1)
    return out * 1.5


def fbm(p, seed, octaves, gain=0.5):
    out, amp = np.zeros(len(p)), 1.0
    for k in range(octaves):
        out += amp * noise(p * 2.0 ** k + 17.3 * k, seed + k)
        amp *= gain
    return out


def ridged(p, seed, octaves):
    out, amp = np.zeros(len(p)), 1.0
    for k in range(octaves):
        out += amp * (1 - 2 * np.abs(noise(p * 2.1 ** k + 9.1 * k, seed + k)))
        amp *= 0.5
    return out


def unit(rng, n):
    v = rng.normal(size=(n, 3))
    return v / np.linalg.norm(v, axis=1, keepdims=True)


def shape(d, spec):
    """The surface point in each direction d."""
    name, seed, stretch, n_planes, n_craters, rough = spec
    rng = np.random.default_rng(seed)
    warp = np.stack([fbm(d * 1.4 + k * 5.0, seed + 50 + k, 3) for k in range(3)], axis=1)
    r = 1.0 + 0.36 * fbm(d * 1.2, seed, 3)
    if name == "Twin":  # two bodies resting against each other
        r *= 0.80 + 0.34 * np.abs(d[:, 0] + 0.12) ** 1.4
    # Broken faces: planes that cut the lump, their meeting edges only slightly worn.
    normals = unit(rng, n_planes)
    offsets = rng.uniform(0.74, 1.04, n_planes)
    k = 24.0
    lim = np.exp(-k * r)
    for n, o in zip(normals, offsets):
        dot = (d + 0.10 * warp) @ n
        lim += np.exp(-k * np.where(dot > 0.12, o / np.maximum(dot, 0.12), 9.0))
    r = -np.log(lim) / k
    # Old impacts: a bowl, a raised rim.
    for c, a in zip(unit(rng, n_craters), rng.uniform(0.10, 0.42, n_craters) ** 1.2):
        x = np.arccos(np.clip((d + 0.05 * warp) @ c / np.linalg.norm(d + 0.05 * warp, axis=1), -1, 1)) / a
        r -= a * 0.30 * np.where(x < 1, (1 - x * x) ** 1.0, 0) - a * 0.07 * np.exp(-((x - 1.05) / 0.22) ** 2)
    q = d + 0.18 * warp
    r += rough * (0.050 * ridged(q * 2.6, seed + 7, 3) + 0.030 * fbm(q * 6.0, seed + 9, 4, 0.55))
    r += rough * 0.011 * ridged(q * 13.0, seed + 13, 3)
    p = d * r[:, None] * np.array(stretch)
    return p


def icosphere(sub):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub + 1, radius=1.0)
    ob = bpy.context.object
    n = len(ob.data.vertices)
    co = np.empty(n * 3)
    ob.data.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    return ob, co / np.linalg.norm(co, axis=1, keepdims=True)


def open_sky(tree, p, n, rays=44):
    """The share of the hemisphere over each point that sees out, weighted by the cosine."""
    rng = np.random.default_rng(5)
    dirs = unit(rng, rays)
    out = np.empty(len(p))
    vd = [Vector(x) for x in dirs]
    dots = n @ dirs.T
    for i in range(len(p)):
        o = Vector(p[i] + n[i] * 0.012)
        hit = total = 0.0
        for j in range(rays):
            w = dots[i, j]
            if w <= 0.02:
                continue
            total += w
            if tree.ray_cast(o, vd[j], 0.9)[0] is None:
                hit += w
        out[i] = hit / max(total, 1e-6)
    return out


def build():
    bpy.ops.wm.read_homefile(use_empty=True)
    os.makedirs(OUT, exist_ok=True)
    coll = bpy.data.collections.new("asteroids")
    bpy.context.scene.collection.children.link(coll)
    counts = {}
    for si, spec in enumerate(SHAPES):
        for lod, sub in LEVELS.items():
            if lod == 0 and si > 2:
                continue
            ob, d = icosphere(sub)
            p = shape(d, spec)
            p -= p.mean(axis=0)
            p /= np.linalg.norm(p, axis=1).max()  # every rock fits the unit sphere
            me = ob.data
            me.vertices.foreach_set("co", p.ravel())
            me.update()
            for poly in me.polygons:
                poly.use_smooth = True
            n = np.empty(len(p) * 3)
            me.vertex_normals.foreach_get("vector", n)
            n = n.reshape(-1, 3)
            tree = BVHTree.FromPolygons([tuple(v) for v in p], [tuple(f.vertices) for f in me.polygons])
            sky = open_sky(tree, p, n)
            e = np.empty(len(me.edges) * 2, dtype=np.int64)
            me.edges.foreach_get("vertices", e)
            e = e.reshape(-1, 2)
            mean = p.copy()
            for _ in range({0: 14, 1: 3, 2: 1}[lod]):
                acc, cnt = np.zeros_like(p), np.zeros(len(p))
                np.add.at(acc, e[:, 0], mean[e[:, 1]]), np.add.at(acc, e[:, 1], mean[e[:, 0]])
                np.add.at(cnt, e[:, 0], 1), np.add.at(cnt, e[:, 1], 1)
                mean = acc / cnt[:, None]
            proud = np.einsum("ij,ij->i", p - mean, n)
            proud = np.clip(0.5 + proud * {0: 22.0, 1: 14.0, 2: 3.0}[lod], 0, 1)
            col = me.color_attributes.new("Col", 'BYTE_COLOR', 'POINT')
            rgba = np.stack([sky, proud, np.linalg.norm(p, axis=1), np.ones(len(p))], axis=1)
            col.data.foreach_set("color", rgba.astype(np.float32).ravel())
            ob.name = me.name = "%s_LOD%d" % (spec[0], lod)
            for c in list(ob.users_collection):
                c.objects.unlink(ob)
            coll.objects.link(ob)
            counts[ob.name] = len(me.polygons)
            ob.location = (si * 2.6, lod * 2.6, 0.0)
    where = {ob.name: ob.location.copy() for ob in coll.objects}
    for ob in coll.objects:
        ob.location = (0, 0, 0)
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, "asteroids.glb"), export_format='GLB', export_yup=True,
                              export_materials='NONE', export_vertex_color='NAME', export_vertex_color_name="Col",
                              export_all_vertex_colors=False, export_normals=True, export_texcoords=False,
                              export_animations=False, export_extras=False)
    for ob in coll.objects:
        ob.location = where[ob.name]
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "asteroids.blend"), compress=True)
    return counts


def detail(size=512):
    """Fine broken relief that tiles, made in the frequency domain and sharpened into chips."""
    rng = np.random.default_rng(77)
    fy, fx = np.meshgrid(np.fft.fftfreq(size) * size, np.fft.fftfreq(size) * size, indexing="ij")
    f = np.hypot(fx, fy)

    def field(lo, hi, slope):
        amp = np.where((f >= lo) & (f <= hi), np.maximum(f, 1) ** slope, 0)
        x = np.real(np.fft.ifft2(np.fft.fft2(rng.normal(size=(size, size))) * amp))
        return x / x.std()

    # Chips: a tiling Voronoi of tilted faces, warped so the cells are not round.
    gy, gx = np.meshgrid(np.arange(size) / size, np.arange(size) / size, indexing="ij")
    wx, wy = gx + 0.018 * field(2, 12, -1.0), gy + 0.018 * field(2, 12, -1.0)
    chips = np.zeros((size, size))
    for count, weight in ((70, 1.0), (420, 0.45)):
        pts, tilt, base = rng.random((count, 2)), rng.normal(size=(count, 2)), rng.normal(size=count)
        best, val = np.full((size, size), 9.0), np.zeros((size, size))
        for (px, py), (tx, ty), b in zip(pts, tilt, base):
            dx, dy = (wx - px + 0.5) % 1 - 0.5, (wy - py + 0.5) % 1 - 0.5
            dist = dx * dx + dy * dy
            near = dist < best
            best[near] = dist[near]
            val[near] = (b * 0.35 + (dx * tx + dy * ty) * np.sqrt(count) * 0.8)[near]
        chips += weight * val
    blur = np.exp(-(f / 95.0) ** 2)
    h = 0.55 * np.real(np.fft.ifft2(np.fft.fft2(chips) * blur)) + 0.40 * field(3, 40, -1.5) + 0.07 * field(12, 160, -1.4)
    h = (h - h.mean()) / h.std()
    k = 9.0
    nx = -(np.roll(h, -1, 1) - np.roll(h, 1, 1)) * k * 0.25
    ny = -(np.roll(h, -1, 0) - np.roll(h, 1, 0)) * k * 0.25
    nz = 1.0 / np.sqrt(nx * nx + ny * ny + 1)
    rgba = np.stack([nx * nz * 0.5 + 0.5, ny * nz * 0.5 + 0.5, np.clip(0.5 + h * 0.17, 0, 1), np.ones_like(h)], axis=2)
    img = bpy.data.images.new("asteroid_detail", size, size, alpha=False)
    img.colorspace_settings.name = 'Non-Color'
    img.pixels.foreach_set(rgba[::-1].astype(np.float32).ravel())
    img.filepath_raw = os.path.join(TEXTURES, "asteroid_detail.png")
    img.file_format = 'PNG'
    img.save()


def cosmic(size=1024):
    """The tiling noise the sky, disc, dust and lava share: red billows, green filaments, blue grain."""
    rng = np.random.default_rng(303)
    fy, fx = np.meshgrid(np.fft.fftfreq(size) * size, np.fft.fftfreq(size) * size, indexing="ij")
    f = np.hypot(fx, fy)

    def field(lo, hi, slope):
        amp = np.where((f >= lo) & (f <= hi), np.maximum(f, 1) ** slope, 0)
        x = np.real(np.fft.ifft2(np.fft.fft2(rng.normal(size=(size, size))) * amp))
        return x / x.std()

    def level(x):  # equalised to an even spread, so a threshold means the same share everywhere
        order = np.argsort(np.argsort(x.ravel()))
        return (order / (x.size - 1)).reshape(x.shape)

    gy, gx = np.meshgrid(np.arange(size), np.arange(size), indexing="ij")

    def warp(x, amount):
        dx, dy = field(2, 14, -1.5) * amount, field(2, 14, -1.5) * amount
        xi, yi = (gx + dx), (gy + dy)
        x0, y0 = np.floor(xi).astype(int), np.floor(yi).astype(int)
        u, v = xi - x0, yi - y0
        a, b = x[y0 % size, x0 % size], x[y0 % size, (x0 + 1) % size]
        c, d = x[(y0 + 1) % size, x0 % size], x[(y0 + 1) % size, (x0 + 1) % size]
        return (a * (1 - u) + b * u) * (1 - v) + (c * (1 - u) + d * u) * v

    billow = warp(field(2, 180, -1.65), 26.0)
    ridge = sum(w * (1 - np.abs(warp(field(lo, hi, -1.2), 20.0)))
                for lo, hi, w in ((4, 16, 1.0), (12, 48, 0.5), (36, 160, 0.25)))
    grain = field(24, 400, -0.8)
    rgba = np.stack([level(billow), level(ridge), level(grain), np.ones((size, size))], axis=2)
    img = bpy.data.images.new("cosmic_noise", size, size, alpha=False)
    img.colorspace_settings.name = 'Non-Color'
    img.pixels.foreach_set(rgba.astype(np.float32).ravel())
    img.filepath_raw = os.path.join(TEXTURES, "cosmic_noise.png")
    img.file_format = 'PNG'
    img.save()


what = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else ["textures", "rocks"]
if "textures" in what:
    detail()
    cosmic()
if "rocks" in what:
    print("TRIANGLES", build())
