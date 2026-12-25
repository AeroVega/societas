# One close view of the age of life: a small world of its own in metres, shot like a film. It is built
# whole from plain data (LifeSetting.read: what the planet is like there; LifeCasting.choose: which scene
# and which make-up of it), so it can be built on a worker thread before it is wanted, and is the same
# each time. LifeStage shows it; what is played lies in life_scenes/.
#
# A scene is cut from shots. Each has its own set (a node that is seen only while the shot runs), its own
# light and air (`look`), and its own camera, which moves along keys in time. -z is ahead.
class_name LifeScene
extends RefCounted

const COSMIC := preload("res://assets/textures/cosmic_noise.png")
const DETAIL := preload("res://assets/textures/asteroid_detail.png")
const PICTURES := {"leaves": "res://assets/art/foliage/leaves.png", "far_trees": "res://assets/art/foliage/far.png"}
const SHADERS := ["life_body", "life_cell", "life_coat", "life_drift", "life_far", "life_fire", "life_ground", "life_leaf", "life_plant", "life_rock", "life_ice", "life_sea", "life_swim", "life_jelly",
	"life_skin", "life_water"]
const KEEP := 1.0e9
const ROUND := ["tree_broadleaf", "tree_birch", "tree_kapok", "tree_scrub"]   # the trees with a round crown
# The game's own surfaces (surface_detail.gdshaderinc): the layer, and its colour (surface_layers.json).
const TURF := [0, Color(0.26, 0.34, 0.15)]
const STRAW := [1, Color(0.56, 0.47, 0.32)]
const SOIL := [2, Color(0.36, 0.29, 0.22)]
const SAND := [3, Color(0.74, 0.67, 0.54)]
const STONE := [4, Color(0.40, 0.38, 0.35)]
const GRAVEL := [5, Color(0.46, 0.42, 0.37)]
const MUD := [6, Color(0.35, 0.30, 0.24)]
const SNOW := [7, Color(0.88, 0.91, 0.95)]
const LITTER := [8, Color(0.34, 0.25, 0.15)]
const CLAY := [17, Color(0.52, 0.42, 0.31)]

var world: Dictionary                # LifeSetting.read
var part: Dictionary                 # LifeCasting.choose
var root := Node3D.new()
var shots: Array[Dictionary] = []
var words: Array = []                # [[from, to, what is being looked at]..]
var cue := ""                        # a sound asked for this frame
var opens := LifeStage.LEAVES        # what sweeps over the picture on the way in
var closes := LifeStage.LEAVES       # and on the way out
var turns: Array[Dictionary] = []    # {at: seconds, kind}: a sweep from one shot to the next
var matter := {}                     # kind -> [light, dark]: what it is made of here, where that differs
var hear := [0.08, 0.0, 0.0, 0.0]    # LifeStage.hears, where a shot has no `hear` of its own
var facing := 0.0                    # the bearing that lies ahead (radians)
var relit := false                   # the light of the shot has changed since the last frame (relight)
var mirrored := false                # shown the other way round (the land behind it is not)
var calm := false                    # nothing sweeps: the camera stands where each shot comes to rest

var _rng := RandomNumberGenerator.new()
var _noise := FastNoiseLite.new()
var _mats: Array[ShaderMaterial] = []
var _evergreen: ShaderMaterial       # for the trees that keep their green in a wood that turns (trees)
var _shot := -1
var _set: Node3D                     # what is being built
var _far_k := 1.0
var _eye := Vector3.ZERO             # where the camera stands now


static var _held := {}               # what a scene is made from, loaded (fetch)


# Loads what every scene is made from. On the main thread: a shader is compiled where it is loaded, and a
# worker that asked for one would wait for a main thread that may be waiting for it. One shader, or all.
static func fetch(one := "") -> void:
	for file: String in ([one] if one != "" else SHADERS):
		if not _held.has(file):
			_held[file] = load("res://assets/shaders/life/%s.gdshader" % file)
	for what: String in PICTURES:
		if not _held.has(what):
			_held[what] = load(PICTURES[what])


func _init(setting: Dictionary, chosen: Dictionary) -> void:
	world = setting
	part = chosen
	_rng.seed = int(setting["seed"])
	_noise.seed = int(setting["seed"]) & 0x7fffffff
	_noise.frequency = 1.0
	mirrored = _one_of(2, 3) == 1


# Builds it (on a worker thread, LifeStage).
func make() -> void:
	build()
	shots.sort_custom(func(a, b): return a["from"] < b["from"])


# One of `many`, always the same for this place on this planet: the hour, the side it is filmed from, what
# the land leaves open. `for_what` keeps two such choices apart.
func _one_of(many: int, for_what: int) -> int:
	return absi(hash([world["seed"], for_what])) % many


# What a scene is made of: overridden.
func build() -> void:
	pass


# --- Shots --------------------------------------------------------------------------------------------

# A new set to build in. Everything stood up from here on belongs to it.
func stage_set() -> Node3D:
	_set = Node3D.new()
	root.add_child(_set)
	return _set


# {from: seconds, set, look: {..} (LifeStage._light_up), eye: keys, at: keys, fov, still: the second a calm
# camera stands at, sway, step: Callable(seconds into the shot, delta), focus: keys of metres}
func shot(from: float, plan: Dictionary) -> void:
	plan["from"] = from
	if not plan.has("set"):
		plan["set"] = _set
	shots.append(plan)


func shot_at(s: float) -> int:
	if calm:
		return shots.size() - 1
	var i := 0
	while i + 1 < shots.size() and s >= float(shots[i + 1]["from"]):
		i += 1
	return i


# The picture `s` seconds in. True when it was cut to another shot.
func play(s: float, delta: float, cam: Camera3D) -> bool:
	cue = ""
	relit = false
	var i := shot_at(s)
	var cut := i != _shot
	if cut:
		_shot = i
		for k in shots.size():
			(shots[k]["set"] as Node3D).visible = false
		(shots[i]["set"] as Node3D).visible = true
	var plan := shots[i]
	var u := s - float(plan["from"])
	if calm:
		u = maxf(u, float(plan.get("still", 6.0)))
	var when := float(plan.get("still", 6.0)) if calm else _over(plan, u)
	var eye := along(plan["eye"], when)
	var at := along(plan["at"], when)
	var sway: float = float(plan.get("sway", 1.0)) * (0.0 if calm else 1.0) * eye.distance_to(at)
	at += Vector3(sin(u * 0.61) + 0.5 * sin(u * 1.37 + 1.0), 0.7 * sin(u * 0.83 + 2.0) + 0.3 * sin(u * 1.71), 0.0) * 0.0021 * sway
	_eye = eye
	if eye.distance_to(at) > 1e-5:
		cam.look_at_from_position(eye, at)
	if plan.has("roll"):
		cam.rotate_object_local(Vector3.BACK, _value(plan["roll"], when))
	cam.fov = _value(plan.get("fov", 40.0), when)
	if plan.has("focus") and cam.attributes is CameraAttributesPractical:
		var a := cam.attributes as CameraAttributesPractical
		var f := _value(plan["focus"], when)
		var deep := float(plan.get("deep", 0.35))       # how much round it is sharp, of the distance
		a.dof_blur_far_distance = f * (1.0 + deep)
		a.dof_blur_far_transition = f * 1.6
		a.dof_blur_near_distance = f * (1.0 - minf(deep, 0.9) * 0.8)
		a.dof_blur_near_transition = f * 0.45
	if plan.has("step"):
		(plan["step"] as Callable).call(u, delta)
	return cut


# Another light on the shot that runs: called from its step.
func relight(look: Dictionary) -> void:
	shots[_shot]["look"] = look
	relit = true


# The last keys of a shot are gone over to and fro for as long as it is looked at.
static func _over(plan: Dictionary, u: float) -> float:
	var last: float = float((plan["eye"] as Array)[-1][0])
	var back: float = float(plan.get("again", last))
	if u <= last or back >= last:
		return u
	return last - pingpong(u - last, last - back)


# Between two lots of uniforms or looks, colour by colour and number by number.
static func between(a: Variant, b: Variant, u: float) -> Variant:
	if a is Dictionary:
		var out := {}
		for k in a:
			out[k] = between(a[k], b[k], u) if (b as Dictionary).has(k) else a[k]
		return out
	if a is Array:
		var out := []
		for i in (a as Array).size():
			out.append(between(a[i], b[i], u))
		return out
	if a is Color or a is Vector3 or a is Vector2 or a is Vector4:
		return a.lerp(b, u)
	if a is float or a is int:
		return lerpf(float(a), float(b), u)
	return a


static func _value(what: Variant, u: float) -> float:
	if what is Array:
		return along((what as Array).map(func(k): return [k[0], Vector3(k[1], 0, 0)]), u).x
	return float(what)


# Along [[seconds, Vector3]..], without a corner.
static func along(keys: Array, s: float) -> Vector3:
	var last := keys.size() - 1
	if s <= keys[0][0]:
		return keys[0][1]
	if s >= keys[last][0]:
		return keys[last][1]
	var i := 0
	while s > keys[i + 1][0]:
		i += 1
	var a: Array = keys[maxi(i - 1, 0)]
	var b: Array = keys[i]
	var c: Array = keys[i + 1]
	var d: Array = keys[mini(i + 2, last)]
	var span := float(c[0]) - float(b[0])
	var u := (s - float(b[0])) / span
	var m0: Vector3 = Vector3.ZERO if i == 0 else (c[1] - a[1]) * (span / (float(c[0]) - float(a[0])))
	var m1: Vector3 = Vector3.ZERO if i + 1 == last else (d[1] - b[1]) * (span / (float(d[0]) - float(b[0])))
	var u2 := u * u
	var u3 := u2 * u
	return b[1] * (2.0 * u3 - 3.0 * u2 + 1.0) + m0 * (u3 - 2.0 * u2 + u) + c[1] * (3.0 * u2 - 2.0 * u3) + m1 * (u3 - u2)


# --- Materials ----------------------------------------------------------------------------------------

# `with` may hold "air": the shared uniforms of the shot's air or water (LifeCasting.air, sea).
func mat(shader: String, with := {}) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = _held[shader]
	m.set_shader_parameter("cosmic", COSMIC)
	if shader == "life_rock":
		m.set_shader_parameter("detail", DETAIL)
	elif shader == "life_ground":
		m.set_shader_parameter("surface_albedo", Globe.SURFACE_ALBEDO)
		m.set_shader_parameter("surface_normal", Globe.SURFACE_NORMAL)
	elif shader == "life_leaf":
		for what: String in PICTURES:
			m.set_shader_parameter(what, _held[what])
	elif shader == "life_water":
		m.render_priority = -1      # under every other transparent thing: sorted by its middle, it would hide steam that rises from it
	for k in with:
		m.set_shader_parameter(k, with[k])
	_mats.append(m)
	if _set != null:
		var own: Array = _set.get_meta("mats", [])
		own.append(m)
		_set.set_meta("mats", own)
	return m


# Set on every material made for a set.
func tell(of: Node3D, with: Dictionary) -> void:
	for m: ShaderMaterial in of.get_meta("mats", []):
		for k in with:
			m.set_shader_parameter(k, with[k])


func ground_mat(a: Array, b: Array, with := {}) -> ShaderMaterial:
	var all := {"layer_a": a[0], "layer_b": b[0], "ground_a": a[1], "ground_b": b[1]}
	all.merge(with, true)
	return mat("life_ground", all)


# The green of this place's woods, as they stand reflected or far away.
static func greens(setting: Dictionary) -> Color:
	return SceneryPalette.colour(int(setting["biome"]), SceneryPalette.LEAF)


# A tree, bush or grass of the game in this place's own greens.
func leaf_mat(with := {}) -> ShaderMaterial:
	var biome := int(world["biome"])
	var all := {"bark": SceneryPalette.colour(biome, SceneryPalette.BARK), "deep": SceneryPalette.colour(biome, SceneryPalette.LEAF),
		"light": SceneryPalette.colour(biome, SceneryPalette.LEAF2)}
	all.merge(with, true)
	return mat("life_leaf", all)


# --- Things -------------------------------------------------------------------------------------------

func stand(mesh: Mesh, m: Material, at: Transform3D, under: Node3D = null, shadow := true) -> MeshInstance3D:
	var it := MeshInstance3D.new()
	it.mesh = mesh
	it.material_override = m
	it.transform = at
	if not shadow:
		it.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	(under if under != null else _set).add_child(it)
	return it


# Many of one thing: `spots` is [Transform3D, how late it grows (or its own number)]..
func strew(mesh: Mesh, m: Material, spots: Array, shadow := true) -> MultiMeshInstance3D:
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_custom_data = true
	mm.mesh = mesh
	mm.instance_count = spots.size()
	for i in spots.size():
		mm.set_instance_transform(i, spots[i][0])
		mm.set_instance_custom_data(i, Color(spots[i][1], _rng.randf(), _rng.randf(), _rng.randf()))
	var it := MultiMeshInstance3D.new()
	it.multimesh = mm
	it.material_override = m
	if not shadow:
		it.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_set.add_child(it)
	return it


# What drifts through the picture (life_drift.gdshader): {kind, room, middle, large, colour, share}.
func drift(kind: int, count: int, with: Dictionary) -> ShaderMaterial:
	var quad := QuadMesh.new()
	quad.size = Vector2(2, 2)
	var m := mat("life_drift", with)
	m.set_shader_parameter("kind", kind)
	var spots := []
	for i in count:
		spots.append([Transform3D.IDENTITY, _rng.randf()])
	var it := strew(quad, m, spots, false)
	it.custom_aabb = AABB(Vector3(-80, -20, -80), Vector3(160, 80, 160))
	return m


# Pearls of gas on `spots` ([Vector3]..), that swell and let go.
func pearls(spots: Array, with: Dictionary) -> void:
	var quad := QuadMesh.new()
	quad.size = Vector2(2, 2)
	var m := mat("life_drift", with)
	m.set_shader_parameter("kind", 5)
	var it := strew(quad, m, spots.map(func(p): return [Transform3D(Basis.IDENTITY, p), _rng.randf()]), false)
	it.custom_aabb = AABB(Vector3(-80, -20, -80), Vector3(160, 80, 160))


func spot(x: float, z: float, y: float, size: float, tip := 0.0) -> Transform3D:
	var b := Basis(Vector3.UP, _rng.randf() * TAU)
	if tip > 0.0:
		b = Basis(Vector3(_rng.randf_range(-1, 1), 0, _rng.randf_range(-1, 1)).normalized(), _rng.randf() * tip) * b
	return Transform3D(b.scaled(Vector3.ONE * size), Vector3(x, y, z))


# How far (x, z) lies from a camera's way over the ground [Vector2 (x, z)..]: what stands on it would fill the picture.
static func off_way(x: float, z: float, way: Array) -> float:
	var p := Vector2(x, z)
	var least := INF
	for i in way.size() - 1:
		least = minf(least, p.distance_to(Geometry2D.get_closest_point_to_segment(p, way[i], way[i + 1])))
	return least


func noise(x: float, z: float) -> float:
	return _noise.get_noise_2d(x, z)


# A sheet from its height at each point (x, z), over a square `wide` metres about `middle`. `finer` packs
# its lines closer round the middle: 1 evenly, 2 four times as close there as on average.
func sheet(high: Callable, m: Material, wide: float, steps: int, middle := Vector2.ZERO, finer := 1.0) -> MeshInstance3D:
	var n := steps + 1
	var line := PackedFloat32Array()
	for i in n:
		var u := i * 2.0 / steps - 1.0
		line.append(signf(u) * pow(absf(u), finer) * wide * 0.5)
	var pts := PackedVector3Array()
	var nrm := PackedVector3Array()
	var idx := PackedInt32Array()
	pts.resize(n * n)
	nrm.resize(n * n)
	for j in n:
		for i in n:
			var x := middle.x + line[i]
			var z := middle.y + line[j]
			pts[j * n + i] = Vector3(x, high.call(x, z), z)
	for j in n:
		for i in n:
			var l := pts[j * n + maxi(i - 1, 0)]
			var r := pts[j * n + mini(i + 1, steps)]
			var a := pts[maxi(j - 1, 0) * n + i]
			var b := pts[mini(j + 1, steps) * n + i]
			nrm[j * n + i] = (b - a).cross(r - l).normalized()
	idx.resize(steps * steps * 6)
	var p := 0
	for j in steps:
		for i in steps:
			var k := j * n + i
			for v in [k, k + 1, k + n, k + 1, k + n + 1, k + n]:
				idx[p] = v
				p += 1
	return stand(_mesh(pts, nrm, idx), m, Transform3D.IDENTITY)


# The height of the ground as a picture, for the water over it and the wet it leaves (life_wash.gdshaderinc).
func height_map(high: Callable, wide: float, px: int, middle := Vector2.ZERO) -> Dictionary:
	var data := PackedFloat32Array()
	data.resize(px * px)
	for j in px:
		for i in px:
			data[j * px + i] = high.call(middle.x + ((i + 0.5) / px - 0.5) * wide, middle.y + ((j + 0.5) / px - 0.5) * wide)
	return {"ground_high": ImageTexture.create_from_image(Image.create_from_data(px, px, false, Image.FORMAT_RF, data.to_byte_array())),
		"ground_over": Vector4(middle.x, middle.y, wide, high.call(middle.x, middle.y + wide * 0.49))}


# The sea from inside it: a ball round the camera (moved with it by the shot).
func sea_round() -> MeshInstance3D:
	var ball := SphereMesh.new()
	ball.radius = 70.0
	ball.height = 140.0
	ball.radial_segments = 48
	ball.rings = 24
	return stand(ball, mat("life_sea"), Transform3D.IDENTITY, null, false)


# A tuft of threads, `long` metres: what lives where water moves grows like this. Alpha says how far along.
func tuft(count: int, long: float, thick := 0.0021, root := Color(0.86, 0.84, 0.76), tip := Color(0.97, 0.93, 0.88)) -> ArrayMesh:
	var pts := PackedVector3Array()
	var nrm := PackedVector3Array()
	var col := PackedColorArray()
	var idx := PackedInt32Array()
	for k in count:
		var a := TAU * (k + 0.6 * _rng.randf()) / count
		var out := Vector3(cos(a), 0, sin(a))
		var side := Vector3(-out.z, 0, out.x)
		var far := long * _rng.randf_range(0.45, 1.0)
		var lean := _rng.randf_range(0.15, 0.95)
		var curl := _rng.randf_range(-0.35, 0.35)
		var parts := 8 if long < 0.6 else 16
		for s in parts:
			var u := s / (parts - 1.0)
			var at := out * (long * 0.13 * _rng.randf() if s == 0 else long * 0.08 + far * lean * u) + Vector3.UP * far * (u - 0.62 * lean * u * u)
			at += side * far * (curl * u * u + 0.05 * sin(u * 9.0 + k))
			var first := pts.size()
			for e in [-1.0, 1.0]:
				pts.append(at + side * thick * e * (1.0 - 0.75 * u))
				nrm.append((out * 0.4 + Vector3.UP).normalized())
				col.append(Color(root, u).lerp(Color(tip, u), u))
			if s > 0:
				idx.append_array([first - 2, first - 1, first, first - 1, first + 1, first])
	return _mesh(pts, nrm, idx, col)


# A tube through points, as thick as `thick` (a number, or a Callable of 0..1 along it).
func tube(path: PackedVector3Array, thick: Variant, sides := 8) -> ArrayMesh:
	var pts := PackedVector3Array()
	var nrm := PackedVector3Array()
	var idx := PackedInt32Array()
	var n := path.size()
	var up := Vector3(0.31, 0.93, 0.17).normalized()
	for i in n:
		var d := (path[mini(i + 1, n - 1)] - path[maxi(i - 1, 0)]).normalized()
		var a := d.cross(up).normalized()
		up = a.cross(d).normalized()
		var r: float = (thick as Callable).call(i / float(n - 1)) if thick is Callable else float(thick)
		for k in sides:
			var w := TAU * k / sides
			var out := a * cos(w) + up * sin(w)
			pts.append(path[i] + out * r)
			nrm.append(out)
		if i > 0:
			for k in sides:
				var j := (k + 1) % sides
				var b := (i - 1) * sides
				idx.append_array([b + k, b + sides + k, b + j, b + j, b + sides + k, b + sides + j])
	return _mesh(pts, nrm, idx)


func _mesh(pts: PackedVector3Array, nrm: PackedVector3Array, idx: PackedInt32Array, col := PackedColorArray(), uv := PackedVector2Array(), uv2 := PackedVector2Array()) -> ArrayMesh:
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = pts
	arrays[Mesh.ARRAY_NORMAL] = nrm
	arrays[Mesh.ARRAY_INDEX] = idx
	if not col.is_empty():
		arrays[Mesh.ARRAY_COLOR] = col
	if not uv.is_empty():
		arrays[Mesh.ARRAY_TEX_UV] = uv
	if not uv2.is_empty():
		arrays[Mesh.ARRAY_TEX_UV2] = uv2
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


# The way a wave stands at the edge, 0 to 1, by its phase: life_wash.gdshaderinc's wash_of.
static func wash(phase: float) -> float:
	var u := fposmod(phase, 1.0)
	return smoothstep(0.0, 0.30, u) if u < 0.30 else pow(1.0 - (u - 0.30) / 0.70, 1.6)


# --- What moves ---------------------------------------------------------------------------------------------

# Sets a swimmer on its way along `keys` (as a camera's) `s` seconds in: it looks where it goes and leans
# into its turns.
func follow(it: Node3D, keys: Array, s: float, size: float, lean := 0.6) -> void:
	var at := along(keys, s)
	var ahead := along(keys, s + 0.12) - along(keys, s - 0.12)
	if ahead.length() < 1e-5:
		ahead = along(keys, s) - along(keys, s - 1.0)
	var b := Basis.looking_at(ahead.normalized(), Vector3.UP)
	var next := along(keys, s + 0.5) - along(keys, s + 0.3)
	if next.length() > 1e-5:
		b = b * Basis(Vector3.BACK, clampf(ahead.normalized().cross(next.normalized()).y * lean * 4.0, -0.7, 0.7))
	it.transform = Transform3D(b.scaled(Vector3.ONE * size), at)


# A grazer of the open land or a beast of the cold, on its way to (x, z) from `way` metres off
# (LifeGrazer's plan).
func beast(family: String, coat: Material, plan: Dictionary) -> LifeGrazer:
	if family == "shaggy":
		plan.merge({"bows": LifeGrazer.NUZZLE, "heavy": 1.0, "horned": not plan.get("young", false)})
	var g := LifeGrazer.new(LifeStage.figure(family), coat, plan)
	_set.add_child(g.it)
	return g


# Grass in tufts: `want` of them, in drifts, from `far` metres ahead to `near` behind the start of the shot.
func grass(want: int, high: Callable, with: Dictionary, far := 24.0, wide := 0.62, clump := -0.05, keep := Callable(), size := 1.0) -> ShaderMaterial:
	var all := {"size": 0.46, "wind": 1.0}
	all.merge(with, true)
	var blades := mat("life_plant", all)
	var spots := {"Tuft_A": [], "Tuft_B": []}
	for i in want * 8:
		var z := _rng.randf_range(-far, 5.0)
		var x := _rng.randf_range(-wide, wide) * (9.0 - z)
		if noise(x * 0.33, z * 0.33) < clump or (keep.is_valid() and not keep.call(x, z)):
			continue
		spots["Tuft_A" if i % 3 != 0 else "Tuft_B"].append([spot(x, z, high.call(x, z), size * _rng.randf_range(0.6, 1.25)), _rng.randf()])
		if spots["Tuft_A"].size() + spots["Tuft_B"].size() >= want:
			break
	for k: String in spots:
		if not spots[k].is_empty():
			strew(LifeStage.model("pioneers", k), blades, spots[k], k == "Tuft_A")
	return blades


func rocks(count: int, m: Material, high: Callable, least: float, most: float, where: Callable) -> void:
	for i in count:
		var p: Vector2 = where.call(i)
		var big := lerpf(least, most, pow(_rng.randf(), 2.0))
		stand(LifeStage.model("pioneers", ["Rock_A", "Rock_B", "Rock_C"][i % 3]), m, spot(p.x, p.y, float(high.call(p.x, p.y)) - 0.25 * big, big, 0.3))


# A shoal that goes along `keys` together, each a little behind, beside and above another, and each with its
# own small mind. `room`: how far to each side, up, and back in seconds.
class Shoal:
	var it: MultiMeshInstance3D
	var keys: Array
	var _own: Array = []
	var _size: float

	func _init(scene: LifeScene, mesh: Mesh, m: Material, count: int, way: Array, room: Vector3, size: float) -> void:
		keys = way
		_size = size
		var spots := []
		for i in count:
			var r := scene._rng
			var a := r.randf() * TAU
			var far := sqrt(r.randf())
			_own.append([Vector3(cos(a) * far * room.x, sin(a) * far * room.y, 0.0), (r.randf() - 0.3) * room.z, r.randf() * 40.0, r.randf_range(0.7, 1.2)])
			spots.append([Transform3D.IDENTITY, 0.0])
		it = scene.strew(mesh, m, spots)
		it.custom_aabb = AABB(Vector3(-40, -10, -40), Vector3(80, 40, 80))

	func _at(i: int, s: float) -> Vector3:
		var o: Array = _own[i]
		var t := s - float(o[1])
		var way := LifeScene.along(keys, t + 0.1) - LifeScene.along(keys, t - 0.1)
		var b := Basis.looking_at(way.normalized(), Vector3.UP) if way.length() > 1e-4 else Basis.IDENTITY
		var ph: float = o[2]
		var off: Vector3 = o[0]
		off *= 1.0 + 0.25 * sin(t * 0.7 + ph * 0.05)
		return LifeScene.along(keys, t) + b * (off + Vector3(sin(t * 1.3 + ph), sin(t * 1.1 + ph * 1.7), 0.0) * 0.12 * _size * 3.0)

	func move(s: float) -> void:
		for i in _own.size():
			var at := _at(i, s)
			var way := _at(i, s + 0.08) - _at(i, s - 0.08)
			if way.length() < 1e-5:
				way = Vector3.FORWARD
			it.multimesh.set_instance_transform(i, Transform3D(Basis.looking_at(way.normalized(), Vector3.UP).scaled(Vector3.ONE * _size * float(_own[i][3])), at))


# --- The planet behind it ---------------------------------------------------------------------------------

# What the land looks like by what grows on it: [colour, how much of it is under trees].
const LAND := {
	0: [Color(0.40, 0.37, 0.31), 0.0], 1: [Color(0.80, 0.84, 0.88), 0.0], 2: [Color(0.82, 0.86, 0.91), 0.0],
	3: [Color(0.40, 0.40, 0.28), 0.04], 4: [Color(0.31, 0.34, 0.21), 0.80], 5: [Color(0.55, 0.49, 0.40), 0.0],
	6: [Color(0.66, 0.55, 0.40), 0.02], 7: [Color(0.42, 0.47, 0.22), 0.08], 8: [Color(0.34, 0.41, 0.19), 0.66],
	9: [Color(0.27, 0.37, 0.18), 0.86], 10: [Color(0.76, 0.61, 0.42), 0.0], 11: [Color(0.50, 0.46, 0.27), 0.24],
	12: [Color(0.56, 0.49, 0.25), 0.18], 13: [Color(0.36, 0.41, 0.17), 0.66], 14: [Color(0.24, 0.36, 0.14), 0.94],
}
const BARE := Color(0.47, 0.40, 0.33)


# How high the land stands `x`, `z` metres off (0 at the place itself), as the far land is drawn.
func far_high(x: float, z: float) -> float:
	var r := maxf(Vector2(x, z).length(), LifeSetting.FAR_FROM_M)
	var u := log(r / LifeSetting.FAR_FROM_M) / log(LifeSetting.FAR_TO_M / LifeSetting.FAR_FROM_M) * (LifeSetting.FAR_RINGS - 1)
	var v := fposmod((atan2(-x if mirrored else x, -z) + facing) / TAU, 1.0) * LifeSetting.FAR_SPOKES
	var i := mini(int(u), LifeSetting.FAR_RINGS - 2)
	var j := int(v) % LifeSetting.FAR_SPOKES
	var fu := clampf(u - i, 0.0, 1.0)
	var fv := v - floorf(v)
	return lerpf(lerpf(_far_y(i, j), _far_y(i, j + 1), fv), lerpf(_far_y(i + 1, j), _far_y(i + 1, j + 1), fv), fu)


func _far_y(ring: int, spoke: int) -> float:
	var h := _far_high
	return (maxf(h[1 + ring * LifeSetting.FAR_SPOKES + spoke % LifeSetting.FAR_SPOKES], 0.0) - _far_base) * _far_k


var _far_base := 0.0
var _far_high := PackedFloat32Array()


# The planet's own land, from the edge of the set to the horizon, turned so that `facing` lies ahead. It is
# drawn steeper than it is, as the view over the planet draws it, but no more than looks like land.
# with: {"life": 0 bare rock to 1, "near": metres from which it is seen, "base": metres above the sea the
# set lies at, "meets": the set's own ground, where that falls away, "parch", "whiten", "steepest": degrees,
# "ridge": how broken the skyline is, for a set whose near hills would stand as a wall against a bright sky}
func far_land(air: Dictionary, with := {}) -> MeshInstance3D:
	var far: Dictionary = world["far"]
	var high: PackedFloat32Array = far["high"]
	var biomes: PackedByteArray = far["biome"]
	var rings := LifeSetting.FAR_RINGS
	var spokes := LifeSetting.FAR_SPOKES
	var life: float = with.get("life", 1.0)
	var near: float = with.get("near", 60.0)
	var ridge: float = with.get("ridge", 0.0)
	_far_base = with.get("base", maxf(high[0], 0.0))
	# A scene at the water's edge has open water before it, whatever stands beyond that.
	var open_m: float = with.get("sea_ahead", 0.0)
	if open_m > 0.0:
		high = high.duplicate()
		for r in rings:
			var m := LifeSetting.far_radius(r)
			for s in spokes:
				var b := absf(wrapf(TAU * s / spokes - facing, -PI, PI))
				var i := 1 + r * spokes + s
				if b < deg_to_rad(86.0) and m < open_m * maxf(cos(b), 0.12) * 1.3:
					high[i] = minf(high[i], -20.0)
				elif b >= deg_to_rad(86.0) and m < 4000.0:
					high[i] = maxf(high[i], 0.0)
				elif m < 4000.0 and high[i] > 0.0:
					high[i] *= smoothstep(open_m, 4000.0, m)
	_far_high = high
	var steepest := 0.0
	for r in rings:
		var m := LifeSetting.far_radius(r)
		if m < 900.0:
			continue
		for s in spokes:
			steepest = maxf(steepest, (maxf(high[1 + r * spokes + s], 0.0) - _far_base) / m)
	_far_k = clampf(tan(deg_to_rad(float(with.get("steepest", 7.0)))) / maxf(steepest, 1e-5), 1.0, RegionView.EXAGGERATION)
	var pts := PackedVector3Array()
	var nrm := PackedVector3Array()
	var col := PackedColorArray()
	var uv := PackedVector2Array()
	var idx := PackedInt32Array()
	pts.resize(rings * (spokes + 1))
	nrm.resize(pts.size())
	col.resize(pts.size())
	uv.resize(pts.size())
	var bend: float = 0.5 / float(far["radius_m"])
	var temp: float = world["temp_c"]
	for r in rings:
		var m := LifeSetting.far_radius(r)
		var settle := smoothstep(near, near * 3.5, m)
		for s in spokes + 1:
			var k := r * (spokes + 1) + s
			var i := 1 + r * spokes + s % spokes
			var b := (TAU * s / spokes - facing) * (-1.0 if mirrored else 1.0)
			var y := _far_y(r, s) - m * m * bend
			if ridge > 0.0 and high[i] >= 0.0:
				y += ridge * m * (noise(sin(b) * 5.0 + log(m) * 1.7, cos(b) * 5.0) + 0.5 * noise(sin(b) * 13.0, cos(b) * 13.0 + log(m) * 3.1))
			var foot := -0.6
			if with.has("meets") and settle < 1.0:
				var c := minf(m, near * 1.5)
				foot = float((with["meets"] as Callable).call(sin(b) * c, -cos(b) * c)) - 0.4
			pts[k] = Vector3(sin(b) * m, lerpf(minf(y, foot), y, settle), -cos(b) * m)
			var kind: Array = LAND.get(int(biomes[i]), LAND[7])
			var c: Color = BARE.lerp(kind[0], life).srgb_to_linear()
			c.a = float(kind[1]) * life
			col[k] = c
			# Colder with height: snow above where it freezes the year round.
			var cold := temp - 6.5 * (maxf(high[i], 0.0) - maxf(high[0], 0.0)) * 0.001
			uv[k] = Vector2(1.0 if high[i] < 0.0 else 0.0, 1.0 - smoothstep(-5.0, 2.5, cold) if high[i] >= 0.0 else 0.0)
	for r in rings:
		for s in spokes + 1:
			var k := r * (spokes + 1) + s
			var a := pts[maxi(r - 1, 0) * (spokes + 1) + s]
			var b := pts[mini(r + 1, rings - 1) * (spokes + 1) + s]
			var l := pts[r * (spokes + 1) + (s - 1 if s > 0 else spokes - 1)]
			var t := pts[r * (spokes + 1) + (s + 1 if s < spokes else 1)]
			nrm[k] = (t - l).cross(b - a).normalized()
			if nrm[k].y < 0.0:
				nrm[k] = -nrm[k]
	for r in rings - 1:
		if LifeSetting.far_radius(r + 1) < near * 0.5:
			continue
		for s in spokes:
			var k := r * (spokes + 1) + s
			if mirrored:
				idx.append_array([k, k + 1, k + spokes + 1, k + 1, k + spokes + 2, k + spokes + 1])
			else:
				idx.append_array([k, k + spokes + 1, k + 1, k + 1, k + spokes + 1, k + spokes + 2])
	var m := mat("life_far", air)
	m.set_shader_parameter("rock", BARE)
	m.set_shader_parameter("wood_colour", SceneryPalette.colour(int(world["biome"]), SceneryPalette.LEAF).darkened(0.35))
	for k in ["parch", "whiten", "sea_colour"]:
		if with.has(k):
			m.set_shader_parameter(k, with[k])
	return stand(_mesh(pts, nrm, idx, col, uv), m, Transform3D.IDENTITY, null, false)


# The game's trees of this biome, standing about: `where` gives {x, z} spots; the mix is the scenery's own,
# or only those of it that shed their leaves (`sheds`), where a scene shows them bare, or that are `like` one.
func trees(spots: Array, m: ShaderMaterial, high: Callable, level := "LOD0", size := 1.0, shadow := true, sheds := false, like := "") -> void:
	var mix: Array = SceneryView.PLANTS.get(int(world["biome"]), SceneryView.PLANTS[8])[1]
	if sheds:
		var those := mix.filter(func(one): return one[0] in ["tree_broadleaf", "tree_scrub"])
		mix = those if not those.is_empty() else [["tree_broadleaf", "mature", 1.0]]
	elif like != "" and mix.any(func(one): return one[0] == like):
		mix = mix.filter(func(one): return one[0] == like)
	var by := {}
	for at: Vector2 in spots:
		var pick := _rng.randf()
		var it: Array = mix[-1]
		for one: Array in mix:
			pick -= one[2]
			if pick <= 0.0:
				it = one
				break
		var family: String = it[0]
		for swap: Array in SceneryView.SWAPS.get(int(world["biome"]), {}).get(family, []):
			if _rng.randf() < swap[1] and like == "":
				family = SceneryView.SPECIES[swap[0]]
		if sheds and family == "tree_kapok":
			family = it[0]
		var key := "%s/%s/%s" % [family, it[1], level]
		if SceneryAssets.mesh(key) == null:
			key = "%s/%s/%s" % [it[0], it[1], level]
		if not by.has(key):
			by[key] = []
		by[key].append([spot(at.x, at.y, high.call(at.x, at.y) - 0.15, size * _rng.randf_range(0.75, 1.2)), 0.0])
	for key: String in by:
		var mesh := SceneryAssets.mesh(key)
		if mesh == null:
			continue
		if key.get_slice("/", 0) in ROUND:
			for one: Array in by[key]:
				one[1] = mesh.get_aabb().end.y * 0.62      # (life_leaf.gdshader)
		strew(mesh, m if _evergreen == null or key.get_slice("/", 0) in ROUND else _evergreen, by[key], shadow)


# Spots scattered over a ring round the camera's way, thinned by noise: [Vector2 (x, z)..].
func scatter(count: int, near: float, far: float, half_angle: float, clump := 0.0, keep := Callable()) -> Array:
	var out := []
	for i in count * 6:
		if out.size() >= count:
			break
		var r := sqrt(lerpf(near * near, far * far, _rng.randf()))
		var a := _rng.randf_range(-half_angle, half_angle)
		var p := Vector2(sin(a), -cos(a)) * r
		if clump != 0.0 and noise(p.x * 3.0 / far + 5.0, p.y * 3.0 / far) < clump - 0.3:
			continue
		if keep.is_valid() and not keep.call(p.x, p.y):
			continue
		out.append(p)
	return out
