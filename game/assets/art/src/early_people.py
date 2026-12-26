# The first people of the age of life (scripts/life/life_people.gd), built by early_life.py:
#
#   blender --background --factory-startup --python game/assets/art/src/early_life.py -- maker learner watcher
#
# Three of them: the maker, who sits on a stone and strikes an edge; the learner, who watches the
# hands; and the watcher, who stands with a staff and looks out over the land. The bodies start from
# Blender Studio's Human Base Meshes by Dan Ulrich (CC0; people_base.blend holds the two used, one
# subdivision up, turned to face +Y). Both have the same points in the same order, so what is marked
# on one (the hairline, the lips) is known on the other, and on anyone shaped between them.
#
# Each is shaped, given bones, posed, dressed (the hides are cloth, let fall on the posed body),
# haired and painted. The pose is then made the rest of its skeleton: the stage moves it from there.
#
# What the shader (life_skin.gdshader) reads: Col as in early_life.py (0 skin, 0.5 hair and hide,
# 1 stone, wood and eyes), UV and UV2.x where a point stood on the body at rest, UV2.y 0 skin and
# eyes, 0.5 hair, 1 hide, stone and wood.
import math
import os

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector
from mathutils.bvhtree import BVHTree
from mathutils.geometry import convex_hull_2d

import early_animals as ea
import early_life as el

UP, FORE, RIGHT = Vector((0, 0, 1)), Vector((0, 1, 0)), Vector((1, 0, 0))

# The man's joints; those with a side stand on his right (+x). (y forward)
MIDDLE = {"pelvis": (0, -0.020, 0.930), "waist": (0, -0.012, 1.040), "ribs": (0, -0.015, 1.160), "breast": (0, -0.022, 1.280), "neck": (0, -0.012, 1.425),
          "head": (0, 0.012, 1.515), "crown": (0, 0.030, 1.680)}
SIDE = {"clavicle": (0.020, 0.012, 1.392), "shoulder": (0.172, -0.004, 1.366), "elbow": (0.296, -0.016, 1.112), "wrist": (0.368, 0.066, 0.882), "palm": (0.413, 0.105, 0.805),
        "hip": (0.092, 0.0, 0.875), "knee": (0.129, 0.002, 0.475), "ankle": (0.165, -0.048, 0.085), "ball": (0.205, 0.058, 0.024), "toe": (0.238, 0.118, 0.014),
        "thumb1": (0.367, 0.108, 0.853), "thumb2": (0.367, 0.137, 0.841), "thumb3": (0.367, 0.156, 0.824), "thumb4": (0.368, 0.177, 0.811),
        "index1": (0.405, 0.121, 0.812), "index2": (0.417, 0.142, 0.785), "index3": (0.420, 0.155, 0.765), "index4": (0.418, 0.167, 0.744),
        "middle1": (0.413, 0.105, 0.805), "middle2": (0.427, 0.121, 0.774), "middle3": (0.431, 0.132, 0.749), "middle4": (0.430, 0.142, 0.721),
        "ring1": (0.415, 0.086, 0.802), "ring2": (0.427, 0.097, 0.767), "ring3": (0.430, 0.105, 0.742), "ring4": (0.427, 0.112, 0.716),
        "little1": (0.412, 0.066, 0.802), "little2": (0.417, 0.063, 0.770), "little3": (0.417, 0.063, 0.747), "little4": (0.414, 0.063, 0.724)}
FINGERS = ("thumb", "index", "middle", "ring", "little")
DIGITS = [f"{f}{k}" for f in FINGERS for k in (1, 2, 3)]
BONES = [("Hips", "pelvis", "waist", None), ("Waist", "waist", "ribs", "Hips"), ("Ribs", "ribs", "breast", "Waist"), ("Chest", "breast", "neck", "Ribs"),
         ("Neck", "neck", "head", "Chest"), ("Head", "head", "crown", "Neck")]
LIMBS = [("Collar", "clavicle", "shoulder", "Chest"), ("Arm", "shoulder", "elbow", "Collar"), ("Fore", "elbow", "wrist", "Arm"), ("Hand", "wrist", "palm", "Fore"),
         ("Thigh", "hip", "knee", "Hips"), ("Shin", "knee", "ankle", "Thigh"), ("Foot", "ankle", "ball", "Shin"), ("Toes", "ball", "toe", "Foot")]
LIMBS += [(f"{f}{k}", f"{f}{k}", f"{f}{k + 1}", "Hand" if k == 1 else f"{f}{k - 1}") for f in FINGERS for k in (1, 2, 3)]
CENTRAL = ("Hips", "Waist", "Ribs", "Chest", "Neck", "Head")


# --- A body --------------------------------------------------------------------------------------------

def base():
    """The two bodies' points, and the eyes', and the faces they share."""
    names = [w + e for w in ("Man", "Woman") for e in ("", "_EyeL", "_EyeR")]
    with bpy.data.libraries.load(os.path.join(el.HERE, "people_base.blend")) as (_, dst):
        dst.meshes = list(names)
    return {n: m for n, m in zip(names, dst.meshes)}


def co_of(me):
    p = np.empty(len(me.vertices) * 3)
    me.vertices.foreach_get("co", p)
    return p.reshape(-1, 3)


def new(name, me, p):
    me = me.copy()
    me.name = name
    me.vertices.foreach_set("co", p.astype(np.float32).ravel())
    me.update()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    el.smooth(ob)
    return ob


def eased(me, p, share, rounds):
    """Points drawn toward the middle of their neighbours, as much as `share` says."""
    e = np.empty(len(me.edges) * 2, np.int64)
    me.edges.foreach_get("vertices", e)
    a, b = e[::2], e[1::2]
    n = np.bincount(np.concatenate([a, b]), minlength=len(p))[:, None]
    for _ in range(rounds):
        q = np.stack([np.bincount(a, p[b, k], len(p)) + np.bincount(b, p[a, k], len(p)) for k in range(3)], axis=1) / n
        p = p + (q - p) * share[:, None]
    return p


def joints_for(man, body):
    """The man's joints carried to another body by the flesh round them."""
    out = {}
    for name, j in list(MIDDLE.items()) + [(s + n, (j[0] * k, j[1], j[2])) for n, j in SIDE.items() for s, k in (("R_", 1), ("L_", -1))]:
        near = 0.010 if name[2:-1] in FINGERS else 0.035
        w = np.exp(-((man - np.array(j)) ** 2).sum(1) / (2 * near ** 2))
        out[name] = np.array(j) + ((body - man) * w[:, None]).sum(0) / max(w.sum(), 1e-9)
    return out


class Figure:
    """Someone: the shaped body, its bones, and a pose laid down bone by bone."""

    def __init__(self, name, me, man, body, eyes, joints):
        self.name, self.man, self.rest = name, man, body
        self.at = {k: Vector(v) for k, v in joints.items()}
        self.ob = new(name + "Skin", me, body)
        self.eyes = eyes
        arm = bpy.data.armatures.new(name)
        self.rig = bpy.data.objects.new(name, arm)
        bpy.context.scene.collection.objects.link(self.rig)
        el.only(self.rig)
        bpy.ops.object.mode_set(mode='EDIT')
        self.bones = [(n, a, b, up) for n, a, b, up in BONES]
        for s in ("R_", "L_"):
            self.bones += [(s + n, s + a, s + b, up if up in CENTRAL else s + up) for n, a, b, up in LIMBS]
        for n, a, b, up in self.bones:
            e = arm.edit_bones.new(n)
            e.head, e.tail = self.at[a], self.at[b]
            if up:
                e.parent = arm.edit_bones[up]
        bpy.ops.object.mode_set(mode='OBJECT')
        self.up = {n: up for n, _, _, up in self.bones}
        self.ends = {n: (self.at[a], self.at[b]) for n, a, b, _ in self.bones}
        self.turned = {}         # bone -> how it is turned from rest, in the figure's axes
        self.root = Vector((0, 0, 0))
        self.hinges = {}         # side -> what its fingers and thumb close about, and where the palm looks

    # The pose, from the hips outward. A bone not spoken of goes with the one it hangs on.
    def turn_of(self, bone):
        return self.turned[bone] if bone in self.turned else (self.turn_of(self.up[bone]) if self.up[bone] else Quaternion())

    def spot(self, bone, end=0):
        """Where a bone's head (or tail) has come to."""
        a, b = self.ends[bone]
        if self.up[bone] is None:
            here = a + self.root
        else:
            up = self.up[bone]
            here = self.spot(up) + self.turn_of(up) @ (a - self.ends[up][0])
        return here + self.turn_of(bone) @ (b - a) if end else here

    def nod(self, bone, x=0.0, y=0.0, z=0.0):
        """Turned (degrees) about the figure's own axes on from what it hangs on: x back, y to the right, z to the left."""
        up = self.turn_of(self.up[bone]) if self.up[bone] else Quaternion()
        q = Quaternion(UP, math.radians(z)) @ Quaternion(FORE, math.radians(y)) @ Quaternion(RIGHT, math.radians(x))
        self.turned[bone] = up @ q

    @staticmethod
    def frame(along, side):
        along = along.normalized()
        side = (side - along * side.dot(along)).normalized()
        return Matrix((along, side, along.cross(side))).transposed()

    def lay(self, bone, along, side, side_rest):
        a, b = self.ends[bone]
        self.turned[bone] = (self.frame(along, side) @ self.frame(b - a, side_rest).transposed()).to_quaternion()

    def limb(self, upper, lower, target, pole, bends):
        """Two bones laid to reach a point, the joint between them toward `pole`. `bends`: which way the
        lower one folds at rest."""
        a = self.spot(upper)
        target, pole = Vector(target), Vector(pole)
        l1 = (self.ends[upper][1] - self.ends[upper][0]).length
        l2 = (self.ends[lower][1] - self.ends[lower][0]).length
        to = target - a
        d = min(max(to.length, abs(l1 - l2) + 0.01), l1 + l2 - 0.002)
        aim = to.normalized()
        out = (pole - aim * pole.dot(aim)).normalized()
        c = (l1 * l1 + d * d - l2 * l2) / (2 * l1 * d)
        mid = a + aim * l1 * c + out * l1 * math.sqrt(max(1 - c * c, 0))
        end = a + aim * d
        hinge = (mid - a).cross(end - mid)
        for bone, way in ((upper, mid - a), (lower, end - mid)):
            r = self.ends[bone][1] - self.ends[bone][0]
            self.lay(bone, way, hinge, r.cross(bends))

    def hand(self, side, fingers, palm, curl=(10, 15, 10), thumb=(10, 10, 10), gather=0.0, twist=0.5):
        """The way the fingers point and the palm looks, and how far each finger is closed."""
        b, f = side + "Hand", side + "Fore"
        k0, k1 = self.at[side + "index1"], self.at[side + "little1"]
        along = self.ends[b][1] - self.ends[b][0]
        s = 1 if side == "R_" else -1
        looks = along.cross(k0 - k1) * -s      # out of the palm at rest
        if looks.dot(Vector((-s, 0, 0))) < 0:
            looks.negate()
        before = self.turn_of(f)
        self.lay(b, Vector(fingers), Vector(palm), looks)
        # The forearm shares the wrist's turn: its two bones roll over each other.
        fore = (self.ends[f][1] - self.ends[f][0]).normalized()
        axis = before @ fore
        d = (self.turned[b] @ before.inverted())
        roll = 2 * math.atan2(Vector((d.x, d.y, d.z)).dot(axis), d.w)
        roll = (roll + math.pi) % math.tau - math.pi
        self.turned[f] = Quaternion(axis, roll * twist) @ before
        hinge = along.normalized().cross(looks.normalized()).normalized()
        across = 1 if hinge.dot(k0 - k1) > 0 else -1
        self.hinges[side] = (hinge, (hinge * 0.35 - along.normalized() * 0.9 * across).normalized(), looks.normalized())
        for n in FINGERS:
            extra = {"thumb": 0, "index": -4, "middle": 0, "ring": 4, "little": 8}[n]
            self.close(side, n, [d + extra for d in (thumb if n == "thumb" else curl)], gather)

    def close(self, side, n, degs, gather=0.0):
        """One finger closed by so much at each of its joints, and drawn in to the others by `gather`."""
        hinge, over, looks = self.hinges[side]
        total = Quaternion(looks, math.radians(gather * (1 if side == "R_" else -1) * {"thumb": 0, "index": 1.5, "middle": 0.5, "ring": -0.5, "little": -1.5}[n]))
        for k in (1, 2, 3):
            total = total @ Quaternion(over if n == "thumb" else hinge, math.radians(degs[k - 1]))
            self.turned[f"{side}{n}{k}"] = self.turned[side + "Hand"] @ total

    def hold(self, side, ob, on=0.0):
        """A thing laid in the palm (`on`: so far toward the fingers), and each finger closed on it from
        the knuckle out, every joint stopping as the flesh beyond it touches."""
        own = self.weight.argmax(1)

        def flesh_of(bone):
            at = [Vector(q) - self.ends[side + bone][0] for q in self.rest[own == self.names.index(side + bone)]]
            return lambda: [self.spot(side + bone) + self.turn_of(side + bone) @ q for q in at]

        def clear(pts):
            for q in pts:
                hit = tree.find_nearest(q)
                if (q - hit[0]).dot(hit[1]) < 0.0006:
                    return False
            return True

        up = self.palm[side]
        p, _ = el.points(ob)
        p = p + np.array((self.spot(side + "Hand", 1) - self.spot(side + "Hand")).normalized() * on)
        mid = Vector(p.mean(axis=0))
        under = [q for q in flesh_of("Hand")() if (q - mid - up * (q - mid).dot(up)).length < 0.026]
        faces = [tuple(f.vertices) for f in ob.data.polygons]
        while True:
            tree = BVHTree.FromPolygons([tuple(v) for v in p], faces)
            if clear(under):
                break
            p = p + np.array(up) * 0.001
        el.put(ob, p)
        hinge, _, looks = self.hinges[side]

        def shut(n):
            parts = [flesh_of(f"{n}{k}") for k in (1, 2, 3)]
            eased = [20, 8, 8] if n == "thumb" else [35, 26, 18]
            degs = [-50 if n == "thumb" else -30] + eased[1:]
            for k, most in enumerate((50, 50, 45) if n == "thumb" else (75, 85, 60)):
                while True:
                    degs[k] += 1
                    self.close(side, n, degs, 5)
                    if not all(clear(q()) for q in parts[k:]):
                        degs[k] -= 1
                        break
                    if degs[k] >= most:        # it would meet nothing
                        degs[k] = eased[k]
                        break
            self.close(side, n, degs, 5)
            return tree.find_nearest(self.spot(f"{side}{n}3", 1))[3]

        for n in FINGERS[1:]:
            shut(n)
        # The thumb comes over toward it, by the way that brings its tip nearest.
        a, b = self.ends[side + "thumb1"][0], self.ends[side + "thumb3"][1]
        to = self.turned[side + "Hand"].inverted() @ (Vector(p.mean(axis=0)) - self.spot(side + "thumb1"))
        ways = [Quaternion((b - a).normalized(), math.radians(d)) @ (b - a).cross(to).normalized() for d in range(-90, 91, 15)]
        far = []
        for over in ways:
            self.hinges[side] = (hinge, over, looks)
            far.append(shut("thumb"))
        self.hinges[side] = (hinge, ways[int(np.argmin(far))], looks)
        shut("thumb")

    def grip(self, side):
        """The hollow of the hand."""
        w = self.ends[side + "Hand"][0]
        return self.spot(side + "Hand") + self.turn_of(side + "Hand") @ ((self.at[side + "middle1"] - w) * 0.95) + self.palm[side] * 0.030 * self.big

    def reach(self, side, point, pole, fingers, palm, **closed):
        """The hollow of the hand brought to a point."""
        self.palm = getattr(self, "palm", {})
        self.palm[side] = Vector(palm).normalized()
        self.big = (self.at["head"].z - self.at["pelvis"].z) / 0.585
        wrist = Vector(point)
        for _ in range(4):
            self.limb(side + "Arm", side + "Fore", wrist, pole, FORE)
            self.hand(side, fingers, palm, **closed)
            wrist = wrist + (Vector(point) - self.grip(side))

    def stand(self, side, at, out):
        """A foot set flat at a point, turned out by `out` (sideways to one forward)."""
        k = 1 if side == "R_" else -1
        self.limb(side + "Thigh", side + "Shin", (*at, self.at[side + "ankle"].z), self.knee[side], Vector((0, -1, 0)))
        a, b = self.ends[side + "Foot"]
        flat = math.hypot(b.x - a.x, b.y - a.y)
        lay = Vector((k * out, 1, 0)).normalized() * flat + Vector((0, 0, b.z - a.z))
        self.lay(side + "Foot", lay, Vector((1, -k * out, 0)), Vector((1, -(b.x - a.x) / (b.y - a.y), 0)))

    # --- on to Blender's bones ---

    def key(self, frame, share):
        """The pose as Blender's pose bones have it, at a frame of the way into it."""
        for pb in self.rig.pose.bones:
            n = pb.name
            up = self.turn_of(self.up[n]) if self.up[n] else Quaternion()
            q = Quaternion().slerp(up.inverted() @ self.turn_of(n), share)
            g = pb.bone.matrix_local.to_quaternion()
            pb.rotation_mode = 'QUATERNION'
            pb.rotation_quaternion = g.inverted() @ q @ g
            pb.keyframe_insert("rotation_quaternion", frame=frame)
            if self.up[n] is None:
                pb.location = g.inverted() @ (self.root * share)
                pb.keyframe_insert("location", frame=frame)

    def bind(self, bases):
        """To the bones as the man is bound to his: every body has his points."""
        self.names, self.weight = flesh(bases)
        self.ob.vertex_groups.clear()
        give(self, self.ob, self.weight)
        m = self.ob.modifiers.new("Armature", 'ARMATURE')
        m.object = self.rig
        c = self.ob.modifiers.new("Flesh", 'CORRECTIVE_SMOOTH')
        c.rest_source, c.factor, c.iterations, c.smooth_type = 'ORCO', 0.6, 14, 'LENGTH_WEIGHTED'

    def share_of(self, *bones):
        """How much of each point goes with any of these bones (named without their side)."""
        pick = [i for i, n in enumerate(self.names) if n in bones or n[2:] in bones]
        return self.weight[:, pick].sum(1)


_flesh = []


def flesh(bases):
    """How the man's points go with his bones, by Blender's own heat."""
    if not _flesh:
        man = co_of(bases["Man"])
        fig = Figure("Bound", bases["Man"], man, man, None, joints_for(man, man))
        el.only(fig.ob, fig.rig)
        bpy.ops.object.parent_set(type='ARMATURE_AUTO')
        el.only(fig.ob)
        bpy.ops.object.vertex_group_limit_total(group_select_mode='ALL', limit=4)
        bpy.ops.object.vertex_group_normalize_all(group_select_mode='ALL', lock_active=False)
        names = [g.name for g in fig.ob.vertex_groups]
        w = np.zeros((len(man), len(names)), np.float32)
        for v in fig.ob.data.vertices:
            for g in v.groups:
                w[v.index, g.group] = g.weight
        if w.sum(1).min() < 0.5:
            raise RuntimeError("the man could not be bound to his bones")
        # The skull and the jaw are of one piece; heat has them stretch after the neck.
        jaw = np.interp(man[:, 1], (-0.08, 0.0, 0.11), (1.525, 1.500, 1.445))
        skull = el.step(jaw - 0.035, jaw, man[:, 2])[:, None]
        w = w * (1 - skull)
        w[:, names.index("Head")] += skull[:, 0]
        bpy.data.objects.remove(fig.ob)
        bpy.data.objects.remove(fig.rig)
        _flesh.append((names, w))
    return _flesh[0]


# --- The hides ----------------------------------------------------------------------------------------------

def shell_round(pts, y0, n):
    """How far the convex outline of points (x, y) lies from (0, y0) at n angles."""
    hull = [Vector(pts[i]) for i in convex_hull_2d([tuple(p) for p in pts])]
    out = np.zeros(n)
    for k in range(n):
        a = k / n * math.tau
        d = Vector((math.cos(a), math.sin(a)))
        for i in range(len(hull)):
            p, q = hull[i] - Vector((0, y0)), hull[(i + 1) % len(hull)] - Vector((0, y0))
            e = q - p
            den = d.x * e.y - d.y * e.x
            if abs(den) < 1e-9:
                continue
            t = (p.x * e.y - p.y * e.x) / den
            u = (p.x * d.y - p.y * d.x) / den
            if t > 0 and -1e-6 <= u <= 1 + 1e-6:
                out[k] = max(out[k], t)
    return out


def hide(fig, top, hem, belt, flare, straps=(), n=88, gap=0.012, ragged=0.03, seed=3, ends=60, stiff=2.2, ease=0, behind=0.0, props=()):
    """A hide wrapped round the body from `top` down to `hem`, tied at `belt`, over the shoulders named
    in `straps` ("R_", "L_"), and shorter by `behind` at the back. It is cut round the body at rest, carried into the pose, and let fall."""
    p = fig.rest
    arms = fig.share_of("Arm", "Fore", "Hand", *DIGITS) + fig.share_of("Head", "Neck")
    trunk = p[(arms < 0.35)]
    rows = max(8, int((top - hem) / 0.0165))
    zs = np.linspace(top, hem, rows + 1)
    rad, mid = [], []
    for z in zs:
        band = trunk[np.abs(trunk[:, 2] - z) < 0.014]
        y0 = -0.005
        mid.append(y0)
        rad.append(shell_round(band[:, :2], y0, n) + gap)
    rad = np.array(rad)
    for i in range(1, rows + 1):       # below the belt it hangs from the widest there is above
        if zs[i] < belt:
            rad[i] = np.maximum(rad[i], rad[i - 1] * (1.0 + 0.02 * flare))
    for _ in range(2):
        rad[1:-1] = (rad[:-2] + 2 * rad[1:-1] + rad[2:]) / 4
    ang = np.arange(n) / n * math.tau
    verts, faces = [], []
    ring = np.stack([np.cos(ang), np.sin(ang)], 1)
    edge = ragged * (el.fbm(np.stack([ring[:, 0] * 2.1, ring[:, 1] * 2.1, np.full(n, seed * 1.7)], 1), seed, 3))
    for i in range(rows + 1):
        t = max(0.0, (belt - zs[i]) / max(belt - hem, 1e-6))
        for k in range(n):
            verts.append((ring[k, 0] * rad[i, k], mid[i] + ring[k, 1] * rad[i, k], zs[i] + edge[k] * t ** 2 + behind * el.step(0.35, -0.75, ring[k, 1]) * t))
    for i in range(rows):
        for k in range(n):
            j = (k + 1) % n
            faces.append((i * n + k, (i + 1) * n + k, (i + 1) * n + j, i * n + j))
    pins = {}
    b = int(np.argmin(np.abs(zs - belt)))
    for i in (b, b + 1):
        for k in range(n):
            pins[i * n + k] = 1.0
    for strap in straps:
        # From the breast over the shoulder to the back, a width of columns facing each other.
        s = 1 if strap == "R_" else -1
        tree = BVHTree.FromPolygons([tuple(v) for v in p], [tuple(f.vertices) for f in fig.ob.data.polygons])
        sh = fig.at[strap + "shoulder"]
        over = Vector((sh.x * 0.60, sh.y - 0.005, sh.z + 0.045))
        w, aside = (12, 0) if len(straps) == 1 else (9, 3)
        front = [(n // 4 - s * (c + aside)) % n for c in range(w)]
        back = [(3 * n // 4 + s * (c + aside)) % n for c in range(w)]
        steps = 26
        grid = []
        for c in range(w):
            a, z = Vector(verts[front[c]]), Vector(verts[back[c]])
            o = over + Vector((s * (c / (w - 1) - 0.5) * 0.085, 0, -0.012 * abs(c / (w - 1) - 0.5)))
            col = []
            for i in range(steps + 1):
                t = i / steps
                q = a * (1 - t) ** 2 + o * 2 * t * (1 - t) + z * t * t
                q = q + (o - (a * 0.25 + o * 0.5 + z * 0.25)) * (4 * t * (1 - t)) ** 1.2
                hit = tree.find_nearest(q)
                if hit[0] is not None and 0 < i < steps:
                    side = q - hit[0]
                    if side.dot(hit[1]) < gap:
                        q = hit[0] + hit[1] * gap
                col.append(q)
            grid.append(col)
        idx = [[front[c]] + [0] * (steps - 1) + [back[c]] for c in range(w)]
        for c in range(w):
            for i in range(1, steps):
                idx[c][i] = len(verts)
                verts.append(tuple(grid[c][i]))
                if abs(i - steps / 2) <= 1.5:
                    pins[idx[c][i]] = 1.0
        for c in range(w - 1):
            for i in range(steps):
                faces.append((idx[c][i], idx[c + 1][i], idx[c + 1][i + 1], idx[c][i + 1])[::-s])
    me = bpy.data.meshes.new(fig.name + "Hide")
    me.from_pydata([tuple(v) for v in verts], [], faces)
    me.validate()
    me.update()
    ob = bpy.data.objects.new(me.name, me)
    bpy.context.scene.collection.objects.link(ob)
    at_rest = co_of(me).copy()
    lend(fig, ob, at_rest, fig.rest, arms)
    g = ob.vertex_groups.new(name="Pin")
    for i, w in pins.items():
        g.add([i], w, 'REPLACE')
    # The body it falls on: a plainer one, moved by the same bones.
    low = new(fig.name + "Low", fig.ob.data, fig.rest)
    bm = bmesh.new()           # (nor the arms, which would hold it up)
    bm.from_mesh(low.data)
    bm.verts.ensure_lookup_table()
    limbs = fig.share_of("Fore", "Hand", *DIGITS)
    bmesh.ops.delete(bm, geom=[bm.verts[i] for i in np.nonzero(limbs > 0.5)[0]], context='VERTS')
    bm.to_mesh(low.data)
    bm.free()
    for m in list(low.modifiers):
        low.modifiers.remove(m)
    d = low.modifiers.new("Fewer", 'DECIMATE')
    d.ratio = 0.16
    el.apply(low)
    lend(fig, low, co_of(low.data), fig.rest, None)
    solids = [low]
    for s in props:
        solids.append(s.copy())
        solids[-1].data = s.data.copy()
        bpy.context.scene.collection.objects.link(solids[-1])
    for s in solids:
        m = s.modifiers.new("Hard", 'COLLISION')
        s.collision.thickness_outer = 0.006
        s.collision.cloth_friction = 12
        s.collision.damping = 0.6
    m = ob.modifiers.new("Cloth", 'CLOTH')
    c = m.settings
    c.quality = 7
    c.mass = 0.55
    c.tension_stiffness = c.compression_stiffness = 22
    c.shear_stiffness = 12
    c.bending_stiffness = stiff
    c.tension_damping = c.compression_damping = c.shear_damping = 12
    c.bending_damping = 0.8
    c.air_damping = 2.5
    c.vertex_group_mass = "Pin"
    m.collision_settings.collision_quality = 3
    m.collision_settings.distance_min = 0.005
    m.collision_settings.use_self_collision = True
    m.collision_settings.self_distance_min = 0.004
    m.point_cache.frame_start, m.point_cache.frame_end = 1, ends
    sc = bpy.context.scene
    sc.frame_start, sc.frame_end = 1, ends
    for f in range(1, ends + 1):
        sc.frame_set(f)
    dg = bpy.context.evaluated_depsgraph_get()
    fallen = co_of(bpy.data.meshes.new_from_object(ob.evaluated_get(dg)))
    ob.modifiers.clear()
    ob.vertex_groups.clear()
    ob.parent = None
    ob.matrix_world = Matrix()
    if ease:            # the small crumples out of what lies below the belt
        fallen = eased(me, fallen, el.step(belt - 0.01, belt - 0.05, at_rest[:, 2]), ease)
    el.put(ob, fallen)
    for s in solids:
        bpy.data.objects.remove(s)
    ob["rest"] = at_rest.ravel().tolist()
    ob["belt"] = [b * n + k for k in range(n)]
    return ob


def lend(fig, ob, at, body, shun):
    """Weights for a thing worn, from the nearest of the body."""
    from mathutils.kdtree import KDTree
    pick = np.arange(len(body)) if shun is None else np.nonzero(shun < 0.35)[0]
    kd = KDTree(len(pick))
    for i in pick:
        kd.insert(body[i], int(i))
    kd.balance()
    w = np.zeros((len(at), len(fig.names)), np.float32)
    for i, q in enumerate(at):
        got = kd.find_n(q, 4)
        for _, j, d in got:
            w[i] += fig.weight[j] / (d + 0.004)
    w /= np.maximum(w.sum(1, keepdims=True), 1e-9)
    give(fig, ob, w)
    m = ob.modifiers.new("Armature", 'ARMATURE')
    m.object = fig.rig


def give(fig, ob, w):
    """At most four bones a point, fingers going with their hand."""
    for i, n in enumerate(fig.names):
        g = ob.vertex_groups.new(name=n)
        for lvl in np.unique(np.round(w[:, i], 3)):
            if lvl > 0.002:
                g.add(np.nonzero(np.round(w[:, i], 3) == lvl)[0].tolist(), float(lvl), 'REPLACE')


# --- Hair -----------------------------------------------------------------------------------------------------

def ear_of(m):
    return (np.abs(m[:, 0]) > 0.066) & (((m[:, 1] - 0.032) / 0.024) ** 2 + ((m[:, 2] - 1.558) / 0.041) ** 2 < 1)


def scalp(m):
    """Where hair grows on the head, by the man's own points."""
    x, y, z = np.abs(m[:, 0]), m[:, 1], m[:, 2]
    line = np.interp(y, [-0.09, -0.055, -0.02, 0.005, 0.030, 0.050, 0.066, 0.085, 0.105, 0.130], [1.500, 1.500, 1.508, 1.535, 1.562, 1.580, 1.606, 1.624, 1.631, 1.634])
    wob = 0.004 * el.noise(m * 60.0, 5) + 0.004 * el.noise(m * 190.0, 6)
    return el.step(-0.004, 0.012, z - line + wob) * ~ear_of(m)


def beard(m):
    x, y, z = np.abs(m[:, 0]), m[:, 1], m[:, 2]
    jaw = np.interp(y, [-0.005, 0.020, 0.050, 0.080, 0.110, 0.150], [1.545, 1.530, 1.503, 1.493, 1.492, 1.492])
    chin = el.step(0.004, -0.004, z - jaw) * el.step(-0.004, 0.006, z - np.interp(y, [0.0, 0.03, 0.06, 0.09], [1.512, 1.486, 1.464, 1.450])) * (y > 0.004)
    lip = el.step(1.507, 1.511, z) * el.step(1.527, 1.521, z) * (y > 0.095) * el.step(0.037, 0.028, x)
    side = el.step(0.026, 0.034, x) * (z < 1.522) * (z > 1.480) * (y > 0.075) * el.step(0.052, 0.040, x)
    return np.clip(np.maximum(np.maximum(chin, lip), side), 0, 1) * ~ear_of(m) * (z > 1.44)


def coils(name, p, n, where, count, size, lift, seed, rgb):
    """Tight curls standing on the skin: small knots of hair, each a crumpled ball."""
    rng = np.random.default_rng(seed)
    pick = rng.choice(len(p), count, p=where / where.sum())
    ball = np.array([(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)], float) * 1.2
    tri = [(0, 2, 4), (2, 1, 4), (1, 3, 4), (3, 0, 4), (2, 0, 5), (1, 2, 5), (3, 1, 5), (0, 3, 5)]
    verts, faces, col = [], [], []
    for i in pick:
        r = size * rng.uniform(0.65, 1.3) * (0.55 + 0.45 * where[i])      # finer where it thins out
        e = p[i] + n[i] * (lift * rng.uniform(0.3, 1.15)) + rng.normal(size=3) * size * 0.25
        q = Quaternion(Vector(rng.normal(size=3)).normalized(), rng.uniform(0, 6.28)).to_matrix()
        b = ball * r * rng.uniform(0.72, 1.28, (len(ball), 1))
        b = b @ np.array(q)
        k = len(verts)
        verts += (b + e).tolist()
        faces += [[k + j for j in f] for f in tri]
        shade = rng.uniform(0.75, 1.3) * (0.50 + 0.75 * np.clip((b @ n[i]) / r * 0.5 + 0.5, 0, 1))
        col += (np.array(rgb)[None] * shade[:, None]).tolist()
    ob = ea.loose(name, verts, faces)
    # Lit as one head of hair, not ball by ball: each mostly faces the way the skin under it does.
    _, own = el.points(ob)
    lit = own * 0.35 + n[pick].repeat(len(ball), axis=0)
    ob.data.normals_split_custom_set_from_vertices((lit / np.linalg.norm(lit, axis=1, keepdims=True)).tolist())
    return ob, np.array(col), pick.repeat(len(ball))


def locs(name, p, n, where, tree, count, long, seed, rgb, tie):
    """Long twisted locks, drawn back over the head to where they are tied, and let fall from there."""
    rng = np.random.default_rng(seed)
    idx = np.nonzero(where > 0.9)[0]
    # Spread evenly: each next root is the farthest of a few tries.
    roots = [int(rng.choice(idx))]
    while len(roots) < count:
        tries = rng.choice(idx, 14)
        d = np.min(((p[tries][:, None] - p[roots][None]) ** 2).sum(2), axis=1)
        roots.append(int(tries[np.argmax(d)]))
    L = el.Leaves()
    owner = []

    def clear(q, by):
        for _ in range(2):
            hit = tree.find_nearest(q)
            if hit[0] is not None:
                off = q - hit[0]
                if off.dot(hit[1]) < by and off.length < 0.06:
                    q = hit[0] + hit[1] * by
        return q
    for r in roots:
        at = Vector(p[r])
        lift = 0.0050 + 0.0090 * rng.random()
        a = rng.uniform(0, math.tau)
        spread = 0.021 * math.sqrt(rng.random())
        side = Vector((1, 0, 0))
        knot = tie + side * math.cos(a) * spread + Vector((0, 0, 1)) * math.sin(a) * spread * 0.8
        path = [at - Vector(n[r]) * 0.004, at + Vector(n[r]) * lift * 0.7]
        for i in range(60):
            to = knot - path[-1]
            if to.length < 0.012:
                break
            path.append(clear(path[-1] + to.normalized() * 0.010, lift))
        path.append(knot)
        d = Vector((math.cos(a) * 0.35, -0.75, 0.1))
        ln = long * rng.uniform(0.72, 1.08)
        for i in range(20):
            d = (d * 0.72 + Vector((0, 0, -1)) * 0.36 + Vector((math.cos(a) * 0.045, 0, 0)) + Vector(rng.normal(size=3)) * 0.035).normalized()
            path.append(clear(path[-1] + d * ln / 20, 0.008 + 0.022 * rng.random() ** 2))
        fine = ea.spline([(*q, 0.0) for q in path[::2] + [path[-1]]], 34)
        c = Vector(rgb) * rng.uniform(0.7, 1.35)
        pale = Vector((0.105, 0.052, 0.022)) * rng.uniform(0.3, 1.1)
        w = 0.0046 * rng.uniform(0.8, 1.2)
        ph = rng.uniform(0, 6)
        before = len(L.v)
        L.stalk([Vector(q[:3]) for q in fine], [w * (1 + 0.16 * math.sin(k * 2.1 + ph)) * (1 - 0.35 * (k / 33) ** 3) for k in range(34)],
                lambda t, c=c, pale=pale: (c.lerp(pale, max(0, t - 0.6) * 1.4)) * (0.75 + 0.35 * math.sin(t * 80 + ph)), lambda t: 0.5, 5)
        owner += [r] * (len(L.v) - before)
    # The cord round them.
    before = len(L.v)
    for k in range(3):
        c = tie + Vector((0, -0.010 - 0.006 * k, -0.004 * k))
        ring = [c + Vector((math.cos(u) * 0.027, 0.004 * math.sin(u), math.sin(u) * 0.023)) for u in np.linspace(0, math.tau, 19)]
        L.stalk(ring, [0.0034] * 19, lambda t: (0.235, 0.060, 0.028), lambda t: 0.5, 5)
    owner += [roots[0]] * (len(L.v) - before)
    ob = L.make(name, 0.0)
    return ob, np.array(L.c), np.array(owner)


# --- Colour ------------------------------------------------------------------------------------------------------

HAIR = (0.016, 0.011, 0.009)


def skin(fig, tone, dust=0.6, lips=(0.17, 0.062, 0.050), bearded=False):
    """Painted by the place on the man's body each point answers to (fig.man)."""
    m = fig.man
    st = el.step
    x, y, z = np.abs(m[:, 0]), m[:, 1], m[:, 2]
    tone = np.array(tone)
    rgb = el.mix(tone * 0.86, tone * 1.16, 0.5 + 0.5 * el.fbm(m * 6.0, 3, 4))
    warm, deep = tone * np.array([1.22, 0.96, 0.86]), tone * np.array([0.62, 0.55, 0.55])
    hands = fig.share_of("Hand", *DIGITS)
    # Elbows, knees, knuckles darker; the sun has been on the shoulders; the belly paler.
    for j, r in (("elbow", 0.040), ("knee", 0.050)):
        for s in (1, -1):
            c = np.array(SIDE[j]) * np.array([s, 1, 1]) + np.array([0, -0.035 if j == "elbow" else 0.05, 0])
            rgb = el.mix(rgb, deep, 0.50 * np.exp(-((m - c) ** 2).sum(1) / (2 * r * r)))
    head = st(1.44, 1.47, z)
    for c, r, k in (((0.045, 0.105, 1.540), 0.022, 0.55), ((0.0, 0.150, 1.540), 0.014, 0.5), ((0.085, -0.005, 1.565), 0.022, 0.5), ((0.0, 0.10, 1.635), 0.035, 0.25)):
        d = ((np.stack([x, y, z], 1) - np.array(c)) ** 2).sum(1)
        rgb = el.mix(rgb, warm, k * np.exp(-d / (2 * r * r)) * head)
    # Round the eyes, the crease of the lids, the brows, the lips.
    eye = np.sqrt(((x - 0.033) / 0.021) ** 2 + ((z - 1.572) / 0.0125) ** 2) + 9.0 * np.maximum(0.095 - y, 0) * 10
    rgb = el.mix(rgb, deep, 0.55 * st(1.5, 0.75, eye) * head)
    lid = np.sqrt(((x - 0.033) / 0.0165) ** 2 + ((z - 1.5725) / 0.0062) ** 2) + 9.0 * np.maximum(0.095 - y, 0) * 10
    rgb = el.mix(rgb, (0.020, 0.012, 0.010), 0.85 * np.exp(-((lid - 1.0) / 0.22) ** 2) * head * (z > 1.5700))
    arch = 1.5895 + 0.0045 * st(0.012, 0.036, x) - 0.0065 * st(0.040, 0.056, x)
    brow = np.exp(-((z - arch) / 0.0032) ** 2) * st(0.010, 0.016, x) * st(0.058, 0.050, x) * (y > 0.08) * head
    rgb = el.mix(rgb, HAIR, 0.88 * np.clip(brow * (0.8 + 0.5 * el.noise(m * np.array([240.0, 60.0, 500.0]), 4)), 0, 1))
    mouth = np.sqrt((x / 0.0275) ** 2 + ((z - 1.5015) / (0.0085 * (1 - 0.45 * np.clip(x / 0.0275, 0, 1) ** 2))) ** 2)
    rgb = el.mix(rgb, lips, 0.80 * st(1.12, 0.80, mouth) * (y > 0.10))
    rgb = el.mix(rgb, np.array(lips) * 0.25, 0.8 * np.exp(-((z - 1.5030) / 0.0012) ** 2) * st(0.031, 0.026, x) * (y > 0.10))
    # Palms and soles.
    side = np.sign(m[:, 0])
    rest_n = fig.rest_normal
    palm = hands * st(0.1, 0.6, -rest_n[:, 0] * side)
    rgb = el.mix(rgb, tone * np.array([2.0, 1.95, 1.95]) + 0.02, 0.55 * palm)
    sole = (z < 0.03) * st(-0.2, -0.6, rest_n[:, 2])
    rgb = el.mix(rgb, tone * 1.9, 0.5 * sole)
    nails = np.zeros(len(m))
    for f in FINGERS:
        for s in (1, -1):
            a, b = np.array(SIDE[f + "3"]) * np.array([s, 1, 1]), np.array(SIDE[f + "4"]) * np.array([s, 1, 1])
            c = a * 0.18 + b * 0.82
            d = np.linalg.norm(m - c, axis=1)
            nails = np.maximum(nails, st(0.0095, 0.0070, d) * st(0.15, 0.45, rest_n[:, 0] * s if f != "thumb" else rest_n[:, 1] * 0.3 + rest_n[:, 2] * 0.9))
    rgb = el.mix(rgb, tone * 1.5 + np.array([0.05, 0.035, 0.03]), 0.6 * nails)
    # The dust of the place, up from the feet and on the hands.
    grit = np.clip(0.5 + 0.8 * el.fbm(m * 11.0, 21, 4), 0, 1)
    rgb = el.mix(rgb, (0.235, 0.150, 0.092), dust * grit * np.maximum(st(0.42, 0.02, z) * (x < 0.30), 0.35 * hands))
    under = scalp(m)
    rgb = el.mix(rgb, HAIR, 0.94 * under)
    if bearded:
        rgb = el.mix(rgb, np.array(HAIR) * 1.3, 0.80 * beard(m))
    return rgb


def eyes(fig):
    """The whites, the dark iris and its light, set in the turned head."""
    out = []
    for me, p, look in fig.eyes:
        ob = new(fig.name + "Eye", me, p)
        c = p.mean(0)
        d = p - c
        r = np.linalg.norm(d, axis=1).max()
        look = np.array(Vector(look).normalized())
        a = np.degrees(np.arccos(np.clip((d / np.linalg.norm(d, axis=1, keepdims=True)) @ look, -1, 1)))
        rgb = el.mix((0.30, 0.245, 0.21), (0.022, 0.0105, 0.0060), el.step(31, 27, a))
        rgb = el.mix(rgb, (0.004, 0.003, 0.003), np.maximum(el.step(13, 10, a), 0.8 * np.exp(-((a - 28.5) / 2.2) ** 2)))
        out.append((ob, rgb, p, r))
    return out


# --- Bringing one together ----------------------------------------------------------------------------------------

def shape(bases, woman, tweak=None):
    """Someone between the two (0 the man, 1 the woman), then `tweak`ed; eyes and joints along with them."""
    m, w = co_of(bases["Man"]), co_of(bases["Woman"])
    p = m + (w - m) * woman
    e = [co_of(bases["Man_Eye" + s]) * (1 - woman) + co_of(bases["Woman_Eye" + s]) * woman for s in "LR"]
    j = joints_for(m, p)
    if tweak:
        p, e, j = tweak(p, e, j)
    return m, p, e, j


def dressed(fig, bases, pose, frames=26):
    """Bones bound and the pose keyed: it is reached at `frames`."""
    fig.bind(bases)
    pose(fig)
    fig.key(1, 0.0)
    fig.key(frames, 1.0)


def finish(fig, garment, worn, hairs, tone, extra=(), puff=0.0, seated=True, **paint):
    """The posed body as it stands, painted, with all it wears and holds, on bones that rest in the pose."""
    sc = bpy.context.scene
    sc.frame_set(sc.frame_end)
    dg = bpy.context.evaluated_depsgraph_get()
    _, fig.rest_normal = el.points(new("Tmp", fig.ob.data, fig.rest))
    bpy.data.objects.remove(bpy.data.objects["Tmp"])
    posed = co_of(bpy.data.meshes.new_from_object(fig.ob.evaluated_get(dg)))
    faces = [tuple(f.vertices) for f in fig.ob.data.polygons]
    fig.ob.modifiers.clear()
    fig.ob.vertex_groups.clear()
    fig.ob.parent = None
    # Flesh gives way to what it holds.
    for ob, _, bone in extra:
        q, _ = el.points(ob)
        thing = BVHTree.FromPolygons([tuple(v) for v in q], [tuple(f.vertices) for f in ob.data.polygons])
        for i in np.nonzero(np.linalg.norm(posed - np.array(fig.spot(bone)), axis=1) < 0.25)[0]:
            hit = thing.find_nearest(Vector(posed[i]), 0.03)
            if hit[0] is not None and (Vector(posed[i]) - hit[0]).dot(hit[1]) < 0.0006:
                posed[i] = hit[0] + hit[1] * 0.0006
    el.put(fig.ob, posed)
    p, n = el.points(fig.ob)
    tree = BVHTree.FromPolygons([tuple(v) for v in p], faces)
    parts = []       # (object, colour, kind, place at rest, what it is, weights)
    pull = fig.weight
    head = np.zeros(len(fig.names), np.float32)
    head[fig.names.index("Head")] = 1
    # What is worn: kept off the skin, given a thickness and a frayed edge.
    cover = None
    if garment is not None:
        rest = np.array(garment["rest"]).reshape(-1, 3)
        g, _ = el.points(garment)
        for i in range(len(g)):
            hit = tree.find_nearest(Vector(g[i]))
            off = Vector(g[i]) - hit[0]
            if off.dot(hit[1]) < 0.0045 and off.length < 0.05:
                g[i] = np.array(hit[0] + hit[1] * 0.0045)
        el.put(garment, g)
        belt = [Vector(g[i]) for i in garment["belt"]]
        # Weights by where it lies now, on the posed body.
        cover = BVHTree.FromPolygons([tuple(v) for v in g], [tuple(f.vertices) for f in garment.data.polygons])
        t = garment.data.attributes.new("restco", 'FLOAT_VECTOR', 'POINT')
        t.data.foreach_set("vector", rest.astype(np.float32).ravel())
        s = garment.modifiers.new("Finer", 'SUBSURF')
        s.levels = s.render_levels = 1
        el.apply(garment, 10000)         # before it has two sides, which would cross
        k = garment.modifiers.new("Thick", 'SOLIDIFY')
        k.thickness, k.offset = 0.0042, 1.0
        el.apply(garment)
        rest = np.empty(len(garment.data.vertices) * 3)
        garment.data.attributes["restco"].data.foreach_get("vector", rest)
        rest = rest.reshape(-1, 3)
        q, qn = el.points(garment)
        q = q + qn * (0.0016 * el.fbm(rest * 38.0, 7, 3) + 0.0022 * np.minimum(el.fbm(rest * 9.0, 11, 3), 0.4))[:, None]
        el.put(garment, q)
        sky = 0.30 + 0.70 * el.open_sky(garment, 0.25, 28)
        parts.append((garment, worn(rest, qn) * sky[:, None], 0.5, rest, 1.0, "near"))
        # The thong it is tied with, twice round and knotted.
        L = el.Leaves()
        loop = ea.spline([(*v, 0.0) for v in belt + [belt[0]]], 150)[:, :3]
        mid = loop.mean(0)
        for lift, r in ((0.006, 0.0042), (-0.004, 0.0040)):
            out = loop - mid
            out[:, 2] = 0
            out /= np.linalg.norm(out, axis=1, keepdims=True)
            line = loop + out * 0.0065 + np.array([0, 0, 1]) * (lift + 0.0022 * np.sin(np.arange(150) * 0.9))[:, None]
            L.stalk([Vector(v) for v in line], [r * (1 + 0.12 * math.sin(i * 2.4)) for i in range(150)], lambda t: Vector((0.115, 0.066, 0.034)) * (0.8 + 0.3 * math.sin(t * 700)), lambda t: 0.5, 6)
        front = max(range(150), key=lambda i: loop[i][1] - 0.35 * abs(loop[i][0] - 0.05))
        knot = Vector(loop[front]) + Vector((0, 0.010, 0))
        L.bead(knot, 0.0095, (0.10, 0.058, 0.030), 0.5, 0.9, (1, 0.3, 0.2), 2)
        for dx, ln in () if seated else ((-0.012, 0.085), (0.010, 0.110)):       # (its ends lie out of sight in a lap)
            L.stalk([knot, knot + Vector((dx, 0.007, -ln * 0.4)), knot + Vector((dx * 1.6, 0.006, -ln))], [0.0036, 0.0032, 0.0026], lambda t: (0.105, 0.060, 0.031), lambda t: 0.5, 5)
        thong = L.make(fig.name + "Thong", 0.0)
        parts.append((thong, np.array(L.c), 0.5, el.points(thong)[0], 1.0, "near"))
    # The skin; what the hide covers well is left out.
    rgb = skin(fig, tone, **paint)
    sky = 0.28 + 0.72 * el.open_sky(fig.ob, 0.35, 28)
    if cover is not None:
        shade = np.ones(len(p))
        gone = np.zeros(len(p), bool)
        for i in range(len(p)):
            o = Vector(p[i]) + Vector(n[i]) * 0.001
            hit = cover.ray_cast(o, Vector(n[i]), 0.12)
            if hit[0] is not None:
                shade[i] = 0.45 if hit[3] < 0.05 else 1.0
                near = cover.find_nearest(o, 0.05)
                gone[i] = hit[3] < 0.05 and near[0] is not None
        # Only well inside: a few rings in from the edge of what is covered.
        e = np.empty(len(fig.ob.data.edges) * 2, np.int64)
        fig.ob.data.edges.foreach_get("vertices", e)
        a, b = e[::2], e[1::2]
        for _ in range(7):
            bare = ~gone
            gone[a[bare[b]]] = False
            gone[b[bare[a]]] = False
        for _ in range(6):         # the shade under its edge, without one of its own
            each = np.bincount(a, shade[b], len(p)) + np.bincount(b, shade[a], len(p))
            shade = 0.5 * shade + 0.5 * each / np.maximum(np.bincount(a, minlength=len(p)) + np.bincount(b, minlength=len(p)), 1)
        rgb = rgb * shade[:, None]
    else:
        gone = np.zeros(len(p), bool)
    under = scalp(fig.man)
    if puff:
        full = p + n * (el.step(0.5, 1.0, under) * puff * (0.75 + 0.5 * np.abs(el.noise(fig.man * 120.0, 5))))[:, None]
        full = np.where(under[:, None] > 0.1, full, p)
        el.put(fig.ob, full)
    parts.append((fig.ob, rgb * sky[:, None], np.where(under > 0.5, 0.5, 0.0), fig.man, np.where(under > 0.5, 0.5, 0.0), pull))
    for ob, col, owner in hairs(fig, p, n, tree):
        q, _ = el.points(ob)
        parts.append((ob, col, 0.5, q, 0.5, pull[owner]))
    turn, here, was = fig.turn_of("Head"), fig.spot("Head"), fig.ends["Head"][0]
    for ob, col, q, r in eyes(fig):
        el.put(ob, np.array([here + turn @ (Vector(v) - was) for v in q]))
        parts.append((ob, col, 1.0, q, 0.0, np.repeat(head[None], len(q), 0)))
    for ob, col, bone in extra:
        q, _ = el.points(ob)
        w = np.zeros((len(q), len(fig.names)), np.float32)
        w[:, fig.names.index(bone)] = 1
        parts.append((ob, col, 1.0, q, 1.0, w))
    # The bones, now resting as they are posed.
    for pb in fig.rig.pose.bones:
        pb.matrix_basis = pb.matrix_basis
    el.only(fig.rig)
    bpy.ops.object.mode_set(mode='POSE')
    fig.rig.animation_data_clear()
    fig.key(1, 1.0)
    fig.rig.animation_data_clear()
    bpy.ops.pose.armature_apply(selected=False)
    bpy.ops.object.mode_set(mode='OBJECT')
    for ob, col, kind, rest, what, w in parts:
        if isinstance(w, str):
            q, _ = el.points(ob)
            kd = ea_tree(p, fig.share_of("Arm", "Fore", "Hand", *DIGITS) < 0.5)
            w = np.array([sum(pull[j] for _, j, _ in kd.find_n(v, 6)) / 6 for v in q])
        four(fig, ob, w)
        me = ob.data
        for u in list(me.uv_layers):
            me.uv_layers.remove(u)
        el.paint(ob, col, kind)
        li = np.empty(len(me.loops), np.int64)
        me.loops.foreach_get("vertex_index", li)
        what = np.broadcast_to(np.asarray(what, float), (len(rest),))
        for name, a, b in (("At", rest[:, 1], rest[:, 2]), ("More", rest[:, 0], what)):
            uv = me.uv_layers.new(name=name)
            uv.data.foreach_set("uv", np.stack([a, 1.0 - b], 1)[li].astype(np.float32).ravel())
        if ob is fig.ob and gone.any():
            bm = bmesh.new()
            bm.from_mesh(me)
            bm.verts.ensure_lookup_table()
            bmesh.ops.delete(bm, geom=[bm.verts[i] for i in np.nonzero(gone)[0]], context='VERTS')
            bm.to_mesh(me)
            bm.free()
    lighter(fig, 54000)
    el.only(fig.ob)
    whole = el.join([q[0] for q in parts], fig.name + "Body")
    m = whole.modifiers.new("Armature", 'ARMATURE')
    m.object = fig.rig
    whole.parent = fig.rig
    return whole


def lighter(fig, tris):
    """The skin with fewer triangles, spared on the face, the hands and the feet."""
    ob = fig.ob
    me = ob.data
    n = len(me.vertices)
    fine = np.zeros(n)
    head, hands = ob.vertex_groups["Head"].index, [ob.vertex_groups[s + "Hand"].index for s in ("R_", "L_")] + [ob.vertex_groups[s + "Toes"].index for s in ("R_", "L_")]
    for v in me.vertices:
        for g in v.groups:
            if g.group == head:
                fine[v.index] = max(fine[v.index], g.weight)
            elif g.group in hands:
                fine[v.index] = max(fine[v.index], 0.8 * g.weight)
    g = ob.vertex_groups.new(name="Spare")
    for k in range(9):
        i = np.nonzero(np.round((1 - 0.72 * fine) * 8) == k)[0]
        if len(i):
            g.add(i.tolist(), k / 8, 'REPLACE')
    now = sum(len(f.vertices) - 2 for f in me.polygons)
    if now > tris:
        d = ob.modifiers.new("Fewer", 'DECIMATE')
        d.ratio, d.vertex_group, d.vertex_group_factor = tris / now, "Spare", 1.0
        el.apply(ob)
    ob.vertex_groups.remove(ob.vertex_groups["Spare"])


def ea_tree(p, pick):
    from mathutils.kdtree import KDTree
    idx = np.nonzero(pick)[0]
    kd = KDTree(len(idx))
    for i in idx:
        kd.insert(p[i], int(i))
    kd.balance()
    return kd


def four(fig, ob, w):
    """The fingers' share to the hand (they are not moved again), and the four strongest of the rest."""
    w = np.array(w, np.float32)
    for s in ("R_", "L_"):
        h = fig.names.index(s + "Hand")
        for f in FINGERS:
            for k in (1, 2, 3):
                i = fig.names.index(f"{s}{f}{k}")
                w[:, h] += w[:, i]
                w[:, i] = 0
    low = np.sort(w, axis=1)[:, -4][:, None]
    w = np.where(w >= low, w, 0)
    w /= np.maximum(w.sum(1, keepdims=True), 1e-9)
    ob.vertex_groups.clear()
    give(fig, ob, w)


FLINT = ((0.066, 0.056, 0.045), (0.225, 0.198, 0.160))


def stone(name, size, at, turn, rgb=FLINT):
    ob = el.rock(name, size, 1100)
    p, _ = el.points(ob)
    p = (p - p.mean(axis=0)) @ np.array(Matrix.Rotation(turn, 3, 'Z') @ Matrix.Rotation(turn * 0.7, 3, 'X')).T
    el.put(ob, p + np.array(at))
    p, _ = el.points(ob)
    return ob, el.mix(rgb[0], rgb[1], el.step(-0.3, 0.5, el.fbm(p * 60.0, 5, 3)))


def seat(name, wide, deep, high, back):
    """The stone sat on, worn flat on top."""
    ob = el.rock(name, (wide / 2, deep / 2, high * 0.75), 2600)
    p, _ = el.points(ob)
    p[:, 2] += high - np.percentile(p[:, 2], 82)
    over = p[:, 2] > high
    p[over, 2] = high + (p[over, 2] - high) * 0.12
    p[:, 1] -= back
    p[:, 2] = np.maximum(p[:, 2], -0.06)
    el.put(ob, p)
    p, _ = el.points(ob)
    el.paint(ob, el.mix((0.120, 0.104, 0.088), (0.285, 0.255, 0.215), el.step(-0.5, 0.6, el.fbm(p * 14.0, 5, 4))) * (0.35 + 0.65 * el.step(0.0, 0.12, p[:, 2]))[:, None], 0.1)
    return ob


def suede(base, seed, light=1.0):
    """A scraped hide: blotched, darker with handling at the edges, a row of stitches down one side."""
    def paint(rest, n):
        blot = 0.5 + 0.5 * el.fbm(rest * 5.0, seed, 4)
        fine = el.fbm(rest * np.array([40.0, 40.0, 14.0]), seed + 3, 3)
        rgb = el.mix(np.array(base) * 0.62, np.array(base) * 1.30, np.clip(blot, 0, 1)) * (1 + 0.16 * fine)[:, None] * light
        stain = el.step(0.25, 0.75, el.fbm(rest * 2.7, seed + 8, 3))
        rgb = el.mix(rgb, np.array(base) * np.array([0.42, 0.36, 0.32]), 0.55 * stain)
        ang = np.arctan2(rest[:, 1], rest[:, 0])
        seam = np.abs(((ang - 0.9 - 0.05 * np.sin(rest[:, 2] * 9)) + math.pi) % math.tau - math.pi) * 0.16
        rgb = el.mix(rgb, np.array(base) * 0.35, 0.7 * el.step(0.0045, 0.0015, seam))
        stitch = el.step(0.0115, 0.0080, seam) * (np.sin(rest[:, 2] * 420) > 0.25)
        return el.mix(rgb, (0.055, 0.032, 0.018), 0.65 * stitch)
    return paint


# --- The three ------------------------------------------------------------------------------------------------------

def broader(p, e, j, man, nose=1.0, lips=1.0, brow=1.0):
    """The face of the first people: a broad low nose, full lips, a heavier brow."""
    x, y, z = man[:, 0], man[:, 1], man[:, 2]
    st = el.step
    p = p.copy()
    tip = np.exp(-((x / 0.022) ** 2 + ((z - 1.540) / 0.014) ** 2)) * st(0.115, 0.135, y)
    p[:, 0] += x * 0.38 * nose * np.exp(-((z - 1.537) / 0.012) ** 2) * st(0.028, 0.018, np.abs(x)) * st(0.112, 0.125, y)
    p[:, 1] -= 0.0055 * nose * tip
    bridge = np.exp(-((x / 0.012) ** 2 + ((z - 1.566) / 0.014) ** 2)) * st(0.11, 0.125, y)
    p[:, 1] -= 0.0030 * nose * bridge
    for c, h in ((1.5085, 0.0060), (1.4960, 0.0066)):
        full = np.exp(-(((z - c) / h) ** 2 + (x / 0.023) ** 2)) * st(0.105, 0.120, y)
        p[:, 1] += 0.0052 * lips * full
        p[:, 2] += (0.0016 if c > 1.503 else -0.0018) * lips * full
    ridge = np.exp(-(((z - 1.592) / 0.0085) ** 2 + ((np.abs(x) - 0.026) / 0.026) ** 2)) * st(0.09, 0.11, y)
    p[:, 1] += 0.0040 * brow * ridge
    return p, e, j


def lowered(p, eyes, by, wide=0.0):
    """The upper lids drawn down over the eyes (radians), as they are when someone looks at their hands."""
    p = p.copy()
    for e in eyes:
        c = (e.min(0) + e.max(0)) / 2
        d = p - c
        far = np.hypot(d[:, 1], d[:, 2])
        high = np.arctan2(d[:, 2], d[:, 1])
        w = el.step(0.95, 0.50, high) * el.step(-0.12, 0.08, high) * el.step(0.026, 0.017, np.linalg.norm(d, axis=1)) * (d[:, 1] > 0) * el.step(0.0165 + wide, 0.009 + wide, np.abs(d[:, 0]))
        high = high - by * w
        p[:, 1] = np.where(w > 0, c[1] + far * np.cos(high), p[:, 1])
        p[:, 2] = np.where(w > 0, c[2] + far * np.sin(high), p[:, 2])
    return p


def maker(bases):
    man = co_of(bases["Man"])
    def tweak(p, e, j):
        lean = p.copy()        # wiry, not heavy
        c = el.step(1.42, 1.36, man[:, 2]) * el.step(0.26, 0.20, np.abs(man[:, 0]))
        lean[:, 0] *= 1 - 0.06 * c
        lean[:, 1] = lean[:, 1] * (1 - 0.05 * c)
        lean, e, j = broader(lean, e, j, man)
        return lowered(lean, e, 0.52, 0.004), e, j
    m, p, e, j = shape(bases, 0.12, tweak)
    fig = Figure("Maker", bases["Man"], m, p, None, j)
    high = 0.335
    held = []

    def pose(f):
        f.root = Vector((0, -0.02, high + 0.095)) - f.ends["Hips"][0] + Vector((0, 0, 0.055))
        f.nod("Hips", x=-2)
        f.nod("Waist", x=-10)
        f.nod("Ribs", x=-10, z=-3)
        f.nod("Chest", x=-6, z=-4)
        f.nod("Neck", x=-5, z=4)
        f.nod("Head", x=-15, z=4, y=2)
        f.knee = {"R_": (0.45, 1.0, 0.55), "L_": (-0.45, 1.0, 0.55)}
        f.stand("R_", (0.200, 0.355), 0.42)
        f.stand("L_", (-0.175, 0.270), 0.40)
        f.nod("L_Collar", z=-10)
        f.nod("R_Collar", z=10, y=-4)
        f.reach("L_", (-0.050, 0.365, 0.600), (-1.0, -0.35, -0.35), (0.86, 0.50, -0.05), (0.10, 0.05, 1.0), curl=(26, 34, 24), thumb=(14, 14, 12))
        f.reach("R_", (0.050, 0.370, 0.7015), (1.0, -0.45, -0.25), (-0.80, 0.55, -0.22), (-0.30, 0.02, -0.95), curl=(30, 40, 28), thumb=(16, 16, 12))
        held.append((*stone("Core", (0.060, 0.048, 0.034), f.grip("L_"), 0.5), "L_Hand"))
        held.append((*stone("Hammer", (0.056, 0.046, 0.052), f.grip("R_"), 1.7, ((0.090, 0.074, 0.056), (0.200, 0.165, 0.120))), "R_Hand"))
        f.hold("L_", held[0][0], on=0.034)
        f.hold("R_", held[1][0])
    dressed(fig, bases, pose)
    fig.eyes = [(bases["Man_Eye" + s], q, (0.02, 1.0, -0.30)) for s, q in zip("LR", e)]
    rest = seat("MakerSeat", 0.50, 0.40, high, 0.06)
    skirt = hide(fig, 1.018, 0.450, 1.000, 1.7, seed=40, ragged=0.045, ease=6, behind=0.14, props=(rest,))

    def hairs(f, p, n, tree):
        a = scalp(f.man)
        a = np.where(a > 0.2, a, 0)
        yield coils("Curls", p, n, a, 7600, 0.0030, 0.0125, 5, HAIR)
        b = beard(f.man)
        yield coils("Beard", p, n, np.where(b > 0.4, b, 0), 2200, 0.0026, 0.0062, 7, np.array(HAIR) * 1.25)
    return finish(fig, skirt, suede((0.235, 0.128, 0.062), 5), hairs, (0.140, 0.066, 0.036), held, puff=0.0085, bearded=True)


def learner(bases):
    man = co_of(bases["Man"])
    big, small = 1.27, 0.715

    def grown(q):
        q = np.array(q, float)
        # Shorter fingers, from the knuckles on.
        q[..., 2] = np.where((np.abs(q[..., 0]) > 0.34) & (q[..., 2] < 0.805), 0.805 + (q[..., 2] - 0.805) * 0.78, q[..., 2])
        t = el.step(1.41, 1.485, q[..., 2])[..., None]
        c = np.array([0, 0.0, 1.440])
        q = q + (q - c) * (big - 1) * t
        thin = el.step(1.40, 1.33, q[..., 2]) * el.step(0.9, 1.0, q[..., 2])
        q[..., 0] = q[..., 0] * (1 - 0.10 * thin)
        return q * small

    def tweak(p, e, j):
        soft = 0.75 * el.step(1.44, 1.38, man[:, 2]) * el.step(0.95, 0.99, man[:, 2] + (np.abs(man[:, 0]) < 0.30)) * el.step(0.10, 0.16, man[:, 2])
        p = eased(bases["Man"], p, soft, 40)
        # A child's face: less jaw and nose, rounder cheeks, a high clear brow.
        x, y, z = man[:, 0], man[:, 1], man[:, 2]
        face = el.step(0.02, 0.07, y) * el.step(1.44, 1.46, z)
        p = eased(bases["Man"], p, 0.5 * face * el.step(1.612, 1.590, z) * (1 - np.exp(-(((np.abs(x) - 0.033) / 0.020) ** 2 + ((z - 1.572) / 0.012) ** 2)) * 0.98) * (1 - 0.8 * np.exp(-(((z - 1.502) / 0.010) ** 2 + (x / 0.030) ** 2))), 5)
        low = el.step(1.560, 1.460, z) * el.step(1.43, 1.46, z)
        p[:, 2] += 0.014 * low * face
        p[:, 1] -= 0.006 * el.step(1.50, 1.46, z) * face
        cheek = np.exp(-(((np.abs(x) - 0.045) / 0.020) ** 2 + ((z - 1.522) / 0.018) ** 2)) * el.step(0.05, 0.08, y)
        p[:, 1] += 0.0045 * cheek
        p[:, 0] += np.sign(x) * 0.0035 * cheek
        p, e, j = broader(p, e, j, man, 0.55, 0.7, 0.0)
        p = lowered(p, e, 0.34)
        return grown(p), [grown(q) for q in e], {k: grown(v) for k, v in j.items()}
    m, p, e, j = shape(bases, 0.55, tweak)
    fig = Figure("Learner", bases["Man"], m, p, None, j)
    high = 0.215

    def pose(f):
        f.root = Vector((0, -0.02, high + 0.086)) - f.ends["Hips"][0]
        f.nod("Hips", x=-4)
        f.nod("Waist", x=-12)
        f.nod("Ribs", x=-12)
        f.nod("Chest", x=-8)
        f.nod("Neck", x=4, z=-4)
        f.nod("Head", x=2, z=-8, y=-6)
        f.knee = {"R_": (0.02, 1.0, 0.75), "L_": (-0.02, 1.0, 0.75)}
        f.stand("R_", (0.062, 0.235), 0.12)
        f.stand("L_", (-0.060, 0.285), 0.14)
        f.nod("L_Collar", z=-8)
        f.nod("R_Collar", z=8)
        # Its hands on its knees.
        for s, k in (("R_", 1), ("L_", -1)):
            knee = f.spot(s + "Shin")
            f.reach(s, knee + Vector((-0.004 * k, -0.022 - 0.010 * k, 0.050)), (0.45 * k, -0.8, -0.5), (-0.16 * k, 0.94, -0.28), (0.05 * k, -0.27, -0.96), curl=(9, 10, 7), thumb=(6, 8, 8), gather=6)
    dressed(fig, bases, pose)
    fig.eyes = [(bases["Man_Eye" + s], q, (0.10, 1.0, -0.22)) for s, q in zip("LR", e)]
    z = small
    rest = seat("LearnerSeat", 0.44, 0.36, high, 0.0)
    tunic = hide(fig, 1.300 * z, 0.240 * z, 1.030 * z, 1.5, ("L_", "R_"), n=76, gap=0.010, seed=9, ragged=0.030, stiff=25, ease=8, props=(rest,))

    def hairs(f, p, n, tree):
        a = scalp(f.man)
        yield coils("Curls", p, n, np.where(a > 0.2, a, 0), 7600, 0.0032, 0.0155, 15, np.array(HAIR) * 1.1)
    return finish(fig, tunic, suede((0.330, 0.205, 0.110), 12), hairs, (0.165, 0.080, 0.045), puff=0.0110, lips=(0.20, 0.080, 0.064))


def watcher(bases):
    man = co_of(bases["Man"])
    m, p, e, j = shape(bases, 1.0, lambda p, e, j: broader(p, e, j, man, 0.75, 0.9, 0.15))
    fig = Figure("Watcher", bases["Man"], m, p, None, j)

    def pose(f):
        # Her weight on the right leg, the left knee let go; the staff in her right hand.
        f.root = Vector((0.030, 0.0, -0.014))
        f.nod("Hips", y=3.5, z=6)
        f.nod("Waist", y=-3, x=3)
        f.nod("Ribs", y=-2.5, x=2, z=-3)
        f.nod("Chest", y=-1.5, x=-1, z=-2)
        f.nod("Neck", x=-4, z=5)
        f.nod("Head", x=2, z=10)
        f.knee = {"R_": (0.10, 1.0, 0), "L_": (-0.25, 1.0, 0)}
        f.stand("R_", (0.105, -0.045), 0.22)
        f.stand("L_", (-0.130, 0.075), 0.42)
        f.nod("R_Collar", y=-3)
        f.nod("L_Collar", y=-2)
        f.reach("R_", (0.235, 0.315, 1.170), (0.75, -0.75, -0.75), (-0.25, 0.70, 0.55), (-0.88, -0.10, -0.25), curl=(48, 62, 40), thumb=(20, 20, 16))
        f.limb("L_Arm", "L_Fore", (-0.300, 0.060, 0.880), (-0.6, -1.0, 0), FORE)
        f.hand("L_", (0.05, 0.20, -1.0), (1.0, 0.15, 0.1), curl=(9, 13, 9), thumb=(4, 6, 6), gather=5)
    dressed(fig, bases, pose)
    fig.eyes = [(bases["Woman_Eye" + s], q, (-0.03, 1.0, -0.02)) for s, q in zip("LR", e)]
    dress = hide(fig, 1.215, 0.520, 1.010, 1.0, ("R_",), seed=21, ragged=0.055, props=())

    def hairs(f, p, n, tree):
        a = scalp(f.man)
        a = np.where(a > 0.6, a, 0)
        q, was, here = f.turn_of("Head"), f.ends["Head"][0], f.spot("Head")
        tie = here + q @ (Vector((0, -0.118, 1.560)) * 0.975 - was)
        yield locs("Locs", p, n, a, tree, 175, 0.30, 26, HAIR, tie)
    L = el.Leaves()
    h = fig.grip("R_") - fig.palm["R_"] * 0.006
    foot, top = Vector((h.x + 0.03, h.y + 0.10, 0.0)), Vector((h.x - 0.015, h.y - 0.05, 1.86))
    line = [foot.lerp(top, t) + Vector((0.008 * math.sin(t * 7), 0.007 * math.sin(t * 5 + 1), 0)) for t in np.linspace(0, 1, 24)]
    off = h - min(line, key=lambda v: abs(v.z - h.z))
    line = [v + Vector((off.x, off.y, 0)) for v in line]
    L.stalk(line, [0.0125 * (1.05 - 0.25 * i / 23) * (1 + 0.10 * math.sin(i * 1.9)) for i in range(24)], lambda t: Vector((0.205, 0.128, 0.068)) * (0.75 + 0.35 * abs(math.sin(t * 31))), lambda t: 1.0, 9)
    staff = L.make("Staff", 0.0)
    return finish(fig, dress, suede((0.270, 0.158, 0.082), 31), hairs, (0.150, 0.071, 0.039), [(staff, np.array(L.c), "R_Hand")], seated=False, lips=(0.185, 0.066, 0.056))


def pole(fig, side, foot, top, thick, tint, seed=0):
    """A stick through the hollow of a hand, from its foot to its top."""
    L = el.Leaves()
    h = fig.grip(side) - fig.palm[side] * 0.006
    foot, top = Vector(foot), Vector(top)
    line = [foot.lerp(top, t) + Vector((0.008 * math.sin(t * 7 + seed), 0.007 * math.sin(t * 5 + 1 + seed), 0)) for t in np.linspace(0, 1, 24)]
    near = min(line, key=lambda v: (v - h).length)
    line = [v + (h - near) for v in line]
    L.stalk(line, [thick * (0.62 + 0.38 * min(1, i / 5)) * (1.05 - 0.25 * i / 23) * (1 + 0.10 * math.sin(i * 1.9)) for i in range(24)],
            lambda t: Vector(tint) * (0.35 + 0.65 * min(1, t * 7)) * (0.75 + 0.35 * abs(math.sin(t * 31))), lambda t: 1.0, 9)
    return L.make(fig.name + "Stick", 0.0), np.array(L.c)


def gatherer(bases):
    """She sits on a low stone, bent over what lies before her, with a stick to turn it."""
    man = co_of(bases["Man"])
    def tweak(p, e, j):
        p, e, j = broader(p, e, j, man, 0.85, 1.0, 0.25)
        return lowered(p, e, 0.44, 0.003), e, j
    m, p, e, j = shape(bases, 0.9, tweak)
    fig = Figure("Gatherer", bases["Man"], m, p, None, j)
    high = 0.255

    def pose(f):
        f.root = Vector((0, -0.02, high + 0.095)) - f.ends["Hips"][0] + Vector((0, 0, 0.040))
        f.nod("Hips", x=-6, z=-4)
        f.nod("Waist", x=-13, z=-3)
        f.nod("Ribs", x=-12, z=-3)
        f.nod("Chest", x=-7, z=-2)
        f.nod("Neck", x=2, z=-2)
        f.nod("Head", x=-9, z=-5, y=-3)
        f.knee = {"R_": (0.40, 1.0, 0.65), "L_": (-0.30, 1.0, 0.65)}
        f.stand("R_", (0.190, 0.330), 0.40)
        f.stand("L_", (-0.150, 0.385), 0.25)
        f.nod("R_Collar", z=8)
        f.nod("L_Collar", z=-6)
        f.reach("R_", (0.180, 0.520, 0.560), (1.0, -0.5, -0.3), (-0.45, 0.80, -0.30), (-0.55, -0.45, -0.70), curl=(48, 62, 40), thumb=(20, 20, 16))
        # The other lies over its knee.
        knee = f.spot("L_Shin")
        f.reach("L_", knee + Vector((0.060, 0.070, 0.060)), (-0.7, -0.6, -0.3), (0.45, 0.80, -0.40), (0.10, -0.30, -0.95), curl=(16, 20, 14), thumb=(8, 10, 8), gather=5)
    dressed(fig, bases, pose)
    fig.eyes = [(bases["Woman_Eye" + s], q, (0.06, 1.0, -0.42)) for s, q in zip("LR", e)]
    rest = seat("GathererSeat", 0.46, 0.38, high, 0.03)
    tunic = hide(fig, 1.215, 0.470, 1.010, 1.45, ("L_",), seed=33, ragged=0.050, stiff=6, ease=8, behind=0.10, props=(rest,))

    def hairs(f, p, n, tree):
        a = scalp(f.man)
        yield coils("Curls", p, n, np.where(a > 0.2, a, 0), 9000, 0.0034, 0.0210, 27, np.array(HAIR) * 1.05)
    h = fig.grip("R_")
    stick = pole(fig, "R_", (h.x - 0.13, h.y + 0.42, 0.03), (h.x + 0.10, h.y - 0.30, h.z + 0.36), 0.0105, (0.185, 0.112, 0.060), 2.0)
    return finish(fig, tunic, suede((0.300, 0.170, 0.080), 52), hairs, (0.128, 0.060, 0.034), [(*stick, "R_Hand")], puff=0.0150, lips=(0.175, 0.062, 0.052))


def pointer(bases):
    """He stands with a spear and shows another where to look."""
    man = co_of(bases["Man"])
    m, p, e, j = shape(bases, 0.0, lambda p, e, j: broader(p, e, j, man, 1.05, 0.95, 0.8))
    fig = Figure("Pointer", bases["Man"], m, p, None, j)

    def pose(f):
        f.root = Vector((-0.028, 0.0, -0.016))
        f.nod("Hips", y=-3, z=-6)
        f.nod("Waist", y=2.5, x=2)
        f.nod("Ribs", y=2, x=2, z=-3)
        f.nod("Chest", y=1, x=1, z=-4)
        f.nod("Neck", x=-2, z=-7)
        f.nod("Head", x=1, z=-12)
        f.knee = {"R_": (0.25, 1.0, 0), "L_": (-0.10, 1.0, 0)}
        f.stand("L_", (-0.108, -0.040), 0.22)
        f.stand("R_", (0.140, 0.120), 0.42)
        f.nod("R_Collar", y=-7, z=8)
        f.nod("L_Collar", y=3)
        f.reach("R_", (0.420, 0.560, 1.470), (0.55, -0.3, -1.0), (0.58, 0.80, 0.10), (-0.55, 0.30, -0.78), curl=(62, 78, 48), thumb=(24, 26, 20), gather=4)
        f.close("R_", "index", (3, 5, 4), 0)
        f.reach("L_", (-0.260, 0.300, 1.090), (-0.8, -0.7, -0.6), (0.25, 0.75, 0.45), (0.88, -0.10, -0.25), curl=(48, 62, 40), thumb=(20, 20, 16))
    dressed(fig, bases, pose)
    fig.eyes = [(bases["Man_Eye" + s], q, (0.06, 1.0, 0.02)) for s, q in zip("LR", e)]
    skirt = hide(fig, 1.018, 0.500, 1.000, 1.25, seed=61, ragged=0.050)

    def hairs(f, p, n, tree):
        a = scalp(f.man)
        yield coils("Curls", p, n, np.where(a > 0.2, a, 0), 7600, 0.0030, 0.0105, 41, HAIR)
        b = beard(f.man)
        yield coils("Beard", p, n, np.where(b > 0.4, b, 0), 1500, 0.0024, 0.0044, 43, np.array(HAIR) * 1.2)
    h = fig.grip("L_")
    spear = pole(fig, "L_", (h.x - 0.02, h.y + 0.06, 0.0), (h.x + 0.01, h.y - 0.04, 2.08), 0.0125, (0.215, 0.140, 0.076), 4.0)
    return finish(fig, skirt, suede((0.205, 0.118, 0.066), 71), hairs, (0.146, 0.069, 0.038), [(*spear, "L_Hand")], seated=False, puff=0.0080, bearded=True)


def one(who):
    fig = {"maker": maker, "learner": learner, "watcher": watcher, "gatherer": gatherer, "pointer": pointer}[who](base())
    if who == "maker":
        # The chips that fly.
        ob, rgb = stone("Flake", (0.026, 0.017, 0.004), (0, 0, 0), 0.0)
        el.paint(ob, rgb, 1.0)
    return fig
