# Renders a contact sheet of built families (LOD0 by default) for review:
#
#   blender --background --factory-startup --python game/assets/art/src/preview.py -- <out.png> [--lod=1|CARD] [--root=<dir>] [--variants=ell,yurt] [family ...]
import math
import os
import sys

import bpy

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import societas_art  # noqa: E402

args = sys.argv[sys.argv.index("--") + 1:]
out = args.pop(0)
lod = "LOD0"
root = os.path.normpath(os.path.join(HERE, ".."))
names = []
only = []   # the variants to show, all of them when empty
for a in args:
    if a.startswith("--lod="):
        v = a[len("--lod="):]
        lod = "CARD" if v == "CARD" else "LOD" + v
    elif a.startswith("--root="):
        root = a[len("--root="):]
    elif a.startswith("--variants="):
        only = a[len("--variants="):].split(",")
    else:
        names.append(a)
names = names or societas_art.FAMILIES

bpy.ops.wm.read_homefile(use_empty=True)
scene = bpy.context.scene
fam = societas_art._families()
row = 0
size = {"trees": 22.0, "outcrop": 12.0, "basalt": 12.0, "arid_rock": 14.0, "coast_rock": 10.0, "scree": 9.0, "bank_stones": 10.0,
        "deadwood": 7.0, "farm": 26.0, "buildings": 22.0, "damage": 22.0, "structures": 22.0, "harbour": 14.0, "boats": 18.0, "vehicles": 6.0, "people": 3.5, "props": 5.0, "ways": 16.0, "walls": 12.0, "rocks": 6.0, "ground": 3.0, "ruins": 10.0,
        "defences": 12.0, "works": 14.0, "shrines": 12.0, "seats": 26.0}
y = 0.0
max_x = 0.0
for n in names:
    folder = fam[n][0]
    path = os.path.join(root, folder, n + ".blend")
    with bpy.data.libraries.load(path) as (src, dst):
        dst.objects = [o for o in src.objects if o.endswith(lod) and (not only or o[len(n) + 1:-len(lod) - 1] in only)]
    step = size.get(n, size.get(folder, 12.0))
    scale = 14.0 / step
    for i, ob in enumerate(dst.objects):
        if ob is None:
            continue
        scene.collection.objects.link(ob)
        ob.location = (i * 16.0, y, 0.0)
        ob.scale = (scale, scale, scale)
        max_x = max(max_x, i * 16.0)
    y -= 16.0

# Ground, sun, sky.
bpy.ops.mesh.primitive_plane_add(size=1.0, location=(max_x / 2, y / 2 + 8, -0.05))
g = bpy.context.active_object
g.scale = (max_x + 60, -y + 60, 1)
gm = bpy.data.materials.new("ground")
gm.use_nodes = True
gm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.20, 0.22, 0.14, 1)
g.data.materials.append(gm)
sun = bpy.data.lights.new("sun", 'SUN')
sun.energy = 4.0
sun.angle = math.radians(8)
so = bpy.data.objects.new("sun", sun)
so.rotation_euler = (math.radians(50), math.radians(10), math.radians(-35))
scene.collection.objects.link(so)
world = bpy.data.worlds.new("w")
world.use_nodes = True
world.node_tree.nodes["Background"].inputs[0].default_value = (0.55, 0.65, 0.8, 1)
world.node_tree.nodes["Background"].inputs[1].default_value = 0.9
scene.world = world
cam = bpy.data.cameras.new("cam")
cam.type = 'ORTHO'
cam.ortho_scale = max(max_x + 20, (-y + 6) * 1.25)
co = bpy.data.objects.new("cam", cam)
cx, cy = max_x / 2, y / 2 + 8
co.location = (cx, cy - 60, 55)
co.rotation_euler = (math.radians(48), 0, 0)
scene.collection.objects.link(co)
scene.camera = co
scene.render.engine = 'BLENDER_EEVEE' if 'BLENDER_EEVEE' in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items] else 'BLENDER_EEVEE_NEXT'
scene.render.resolution_x = 1800
scene.render.resolution_y = int(1800 * min(1.6, (-y + 8) * 0.86 / (max_x + 20)))
scene.render.filepath = out
scene.view_settings.view_transform = 'Standard'
bpy.ops.render.render(write_still=True)
print("PREVIEW", out)
