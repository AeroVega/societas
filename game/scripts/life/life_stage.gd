# The close views of the age of life: what the camera finds when it comes all the way down. A small
# stage in metres, drawn over the picture of the planet with the same lens, the same tilt and the same
# sun. On land its ground stands before the real land and the real sky; in the sea the picture goes
# under. Which of them is played, and where, is the chapter's (sim/ages.h: the kind, the detail, the
# habitat); the living things themselves are an artist's, not the simulation's: it counts no species.
#
# The models are built by assets/art/src/early_life.py; the shaders are in assets/shaders/life.
class_name LifeStage
extends RefCounted

enum { NONE, SEA, VENT, BLOOM, SHORE, HERD, CAMP }

const OPEN_S := {SEA: 1.1, VENT: 1.3, BLOOM: 1.0, SHORE: 1.8, HERD: 2.2, CAMP: 2.2}
const CLOSE_S := 0.9
const WARM := 3                          # the frames it is drawn out of sight
const UNDER := [SEA, VENT, BLOOM]       # these cover the whole picture
const COSMIC := preload("res://assets/textures/cosmic_noise.png")
const DETAIL := preload("res://assets/textures/asteroid_detail.png")
const FAMILIES := ["microbes", "pioneers", "crawlers", "grazers", "people_first"]
# The game's own surfaces (surface_detail.gdshaderinc): the layer, and its colour (surface_layers.json).
const SOIL := [2, Color(0.36, 0.29, 0.22)]
const SAND := [3, Color(0.74, 0.67, 0.54)]
const GRAVEL := [5, Color(0.46, 0.42, 0.37)]
const MUD := [6, Color(0.35, 0.30, 0.24)]
const TURF := [0, Color(0.26, 0.34, 0.15)]
const STRAW := [1, Color(0.56, 0.47, 0.32)]
const RINGS := 24

static var _models := {}                 # "family/Object" -> Mesh

var main: Node
var cast := NONE
var caption := ""                        # what is being looked at, for the line under the title
var cue := ""                            # a sound asked for this frame ("knap", "plunge", "surface")

var _port: SubViewport
var _picture: TextureRect
var _over: ShaderMaterial
var _root: Node3D
var _cam: Camera3D
var _sun: DirectionalLight3D
var _env: Environment
var _key := 0
var _s := 0.0                            # seconds into the scene
var _left := INF                         # and until it closes
var _told := false                       # show_at gave the time this frame
var _want := false
var _shown := 0.0
var _held := false
var _step := Callable()                  # the scene's own: what moves, and where the camera stands
var _says: Array = []                    # [[from, to, words]..]
var _mats: Array[ShaderMaterial] = []
var _rng := RandomNumberGenerator.new()
var _noise := FastNoiseLite.new()
var _warm := 0
var _covering := false
var _struck := -1


func setup(m: Node) -> void:
	main = m


# Loads the models ahead of the first scene that needs them, off the main thread.
static func fetch() -> void:
	for f in FAMILIES:
		if not _models.has(f + "/") and ResourceLoader.load_threaded_get_status(_path(f)) == ResourceLoader.THREAD_LOAD_INVALID_RESOURCE:
			ResourceLoader.load_threaded_request(_path(f))


static func _path(family: String) -> String:
	return "res://assets/art/life/%s.glb" % family


static func model(family: String, object: String) -> Mesh:
	if not _models.has(family + "/"):
		_models[family + "/"] = true
		var scene: PackedScene = ResourceLoader.load_threaded_get(_path(family)) if ResourceLoader.load_threaded_get_status(_path(family)) != ResourceLoader.THREAD_LOAD_INVALID_RESOURCE else load(_path(family))
		var top := scene.instantiate()
		for n in top.find_children("*", "MeshInstance3D", true, false):
			_models["%s/%s" % [family, n.name]] = (n as MeshInstance3D).mesh
		top.free()
	return _models.get("%s/%s" % [family, object])


# --- What the journey asks for ---------------------------------------------------------------------

# Which scene a chapter's passage comes down to, if any.
static func cast_of(chapter: Dictionary, passage: Dictionary) -> int:
	if float(passage.get("close", -1.0)) < 0.0:
		return NONE
	match int(chapter["kind"]):
		LifePassages.FIRST_LIFE:
			return SEA if int(chapter["detail"]) == 1 else VENT
		LifePassages.OXYGEN:
			return BLOOM
		LifePassages.ASHORE:
			return SHORE
		LifePassages.PRESSURE:
			return HERD
		LifePassages.PEOPLE:
			return CAMP
	return NONE


func prepare(chapter: Dictionary, passage: Dictionary) -> void:
	var next := cast_of(chapter, passage)
	var key := hash([next, chapter.get("years", 0), chapter.get("place", Vector3.UP)])
	if key == _key and _root != null:
		return
	dismiss()
	cast = next
	_key = key
	if cast == NONE:
		return
	_rng.seed = key
	_noise.seed = key & 0x7fffffff
	_noise.frequency = 1.0
	_set_up()
	match cast:
		SEA: _build_sea(chapter, false)
		VENT: _build_vent(chapter)
		BLOOM: _build_sea(chapter, true)
		SHORE: _build_shore(chapter)
		HERD: _build_herd(chapter)
		CAMP: _build_camp(chapter)
	# Drawn a few times out of sight, so that nothing has to be built when it is wanted; but not at
	# once: what stands there is first built for on the renderer's worker threads.
	_warm = WARM + 60
	_step.call(0.0, 0.0)


# The scene is `s` seconds in, and closes in `left` seconds.
func show_at(s: float, left: float) -> void:
	if cast == NONE:
		return
	_want = s >= 0.0 and left > 0.0
	_s = maxf(s, 0.0)
	_left = left
	_told = true


func active() -> bool:
	return cast != NONE and (_want or _shown > 0.0 or _warm > 0)


func _warming() -> bool:
	return _warm > 0 and _warm <= WARM


# Nothing of the planet can be seen behind it.
func covers() -> bool:
	return cast in UNDER and _shown >= 1.0


# How far under the sea the view is, 0 to 1.
func depth() -> float:
	return _shown if cast in UNDER else 0.0


func leave(now := false) -> void:
	_want = false
	if now:
		_shown = 0.0
		_lay_over()


func hold(on: bool) -> void:
	_held = on


func dismiss() -> void:
	_want = false
	_shown = 0.0
	_s = 0.0
	_key = 0
	caption = ""
	cast = NONE
	_step = Callable()
	_says = []
	_mats.clear()
	_cover(false)
	if _root != null:
		_root.queue_free()
		_root = null
	if _port != null:
		_port.render_target_update_mode = SubViewport.UPDATE_DISABLED
		_picture.visible = false


func advance(delta: float) -> void:
	cue = ""
	if cast == NONE:
		return
	var was := _shown
	var open: float = OPEN_S[cast] if not UiMotion.reduced() else 0.5
	if _told and _want:
		_shown = clampf(minf(_s / open, _left / CLOSE_S), 0.0, 1.0)
	else:
		_s += delta
		_shown = move_toward(_shown, 1.0 if _want else 0.0, maxf(delta, 0.0) / (open if _want else CLOSE_S))
	_told = false
	if was <= 0.0 and _shown > 0.0 and cast in UNDER:
		cue = "plunge"
	elif was >= 1.0 and _shown < 1.0 and cast in UNDER:
		cue = "surface"
	if _shown > 0.0 or _warming():
		_match_view()
		_step.call(_s, delta)
	caption = ""
	if _shown > 0.5:
		for line in _says:
			if _s >= line[0] and _s < line[1]:
				caption = line[2]
	if _warm > 0:
		_warm -= 1
	_lay_over()


func _lay_over() -> void:
	if _port == null:
		return
	var seen := _shown > 0.0
	_picture.visible = seen
	_port.render_target_update_mode = SubViewport.UPDATE_ALWAYS if seen or _warming() else SubViewport.UPDATE_DISABLED
	_over.set_shader_parameter("shown", _shown if cast in UNDER and not UiMotion.reduced() else smoothstep(0.0, 1.0, _shown))
	_over.set_shader_parameter("plunge", cast in UNDER and not UiMotion.reduced())
	_over.set_shader_parameter("clock", _s)
	_cover(covers())


# While the sea fills the picture the planet behind it need not be drawn.
func _cover(on: bool) -> void:
	if on == _covering:
		return
	_covering = on
	main.get_viewport().disable_3d = on


# --- The stage -------------------------------------------------------------------------------------------

func _set_up() -> void:
	if _port == null:
		_port = SubViewport.new()
		_port.name = "LifeStage"
		_port.own_world_3d = true
		_port.transparent_bg = true
		_port.handle_input_locally = false
		_port.gui_disable_input = true
		_port.positional_shadow_atlas_size = 0
		_port.render_target_update_mode = SubViewport.UPDATE_DISABLED   # (_lay_over)
		main.add_child(_port)
		_env = Environment.new()
		_env.background_mode = Environment.BG_COLOR
		_env.background_color = Color.BLACK
		_env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
		_env.tonemap_mode = Environment.TONE_MAPPER_ACES
		_env.tonemap_exposure = 0.98
		_env.tonemap_white = 6.0
		_env.adjustment_enabled = true
		_env.adjustment_brightness = 1.02
		_env.adjustment_contrast = 1.05
		_env.adjustment_saturation = 1.07
		var held := WorldEnvironment.new()
		held.environment = _env
		_port.add_child(held)
		_cam = Camera3D.new()
		_port.add_child(_cam)
		_sun = DirectionalLight3D.new()
		_sun.shadow_enabled = true
		_sun.directional_shadow_mode = DirectionalLight3D.SHADOW_PARALLEL_2_SPLITS
		_sun.shadow_blur = 1.4
		_port.add_child(_sun)
		_picture = TextureRect.new()
		_picture.name = "Close"
		_picture.texture = _port.get_texture()
		_picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
		_picture.stretch_mode = TextureRect.STRETCH_SCALE
		_picture.mouse_filter = Control.MOUSE_FILTER_IGNORE
		_picture.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
		_over = ShaderMaterial.new()
		_over.shader = preload("res://assets/shaders/life/life_over.gdshader")
		_over.set_shader_parameter("cosmic", COSMIC)
		_picture.material = _over
		main.journey.hud.add_child(_picture)
		main.journey.hud.move_child(_picture, 0)
	var big: Viewport = main.get_viewport()
	_port.size = Vector2i(big.get_visible_rect().size) if big.get_window() == null else big.get_window().size
	_port.msaa_3d = big.msaa_3d if big.msaa_3d != Viewport.MSAA_DISABLED else Viewport.MSAA_2X
	_port.transparent_bg = not cast in UNDER
	_env.glow_enabled = cast in UNDER
	_env.glow_normalized = true
	_env.glow_intensity = 0.4
	_env.glow_bloom = 0.05
	_env.ssao_enabled = GraphicsQuality.level() != GraphicsQuality.LOW and not cast in UNDER
	_env.ssao_radius = 0.25 if cast != SHORE else 0.03
	_env.ssao_intensity = 1.6
	_root = Node3D.new()
	_port.add_child(_root)
	_struck = -1
	_sun.visible = true
	_sun.directional_shadow_max_distance = {SEA: 16.0, VENT: 10.0, BLOOM: 16.0, SHORE: 2.6, HERD: 34.0, CAMP: 14.0}[cast]
	_sun.directional_shadow_split_1 = 0.28
	_sun.shadow_bias = 0.02 if cast != SHORE else 0.004
	_sun.shadow_normal_bias = 1.0 if cast != SHORE else 0.5
	_cam.near = 0.05 if cast != SHORE else 0.01
	_cam.far = 90.0


# On land: the planet's own camera tilt and lens, and its sun where the picture has it.
func _match_view() -> void:
	var size: Vector2i = main.get_window().size
	if _port.size != size and size.x > 8:
		_port.size = size
	var eye: Camera3D = main.rig.camera
	var up: Vector3 = main.rig.eye().normalized()
	var toward := -eye.global_basis.z
	var level := (toward - up * toward.dot(up)).normalized()
	var right := level.cross(up)
	var sun: Vector3 = main.sun_hold if main.sun_hold != Vector3.ZERO else main.globe.sun_dir_shown
	var s := Vector3(sun.dot(right), sun.dot(up), -sun.dot(level)).normalized()
	if cast in UNDER:
		# Daylight comes down steeply through water.
		s = Vector3(-0.50 if s.x < 0.0 else 0.50, 1.0, 0.18).normalized()
	else:
		_cam.fov = eye.fov
		_cam.rotation = Vector3(asin(clampf(toward.dot(up), -1.0, 1.0)), 0.0, 0.0)
		var h := maxf(s.y, 0.0) + 0.07
		_sun.light_color = Color(exp(-0.030 / h), exp(-0.105 / h), exp(-0.265 / h))
		_sun.light_energy = 2.5 * smoothstep(-0.07, 0.10, s.y)
		_env.ambient_light_color = Color(0.42, 0.55, 0.78).lerp(Color(0.62, 0.50, 0.46), 1.0 - smoothstep(0.1, 0.5, s.y))
		_env.ambient_light_energy = lerpf(0.60, 0.80, smoothstep(0.0, 0.5, s.y))
	if absf(s.y) < 0.999:
		_sun.look_at_from_position(Vector3.ZERO, -s)
	for m in _mats:
		m.set_shader_parameter("toward_sun", s)


func _mat(shader: String, with := {}) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = load("res://assets/shaders/life/%s.gdshader" % shader)
	m.set_shader_parameter("cosmic", COSMIC)
	m.set_shader_parameter("detail", DETAIL)
	for k in with:
		m.set_shader_parameter(k, with[k])
	_mats.append(m)
	return m


func _set_all(what: String, value: Variant) -> void:
	for m in _mats:
		m.set_shader_parameter(what, value)


func _stand(mesh: Mesh, m: Material, at: Transform3D, under: Node3D = null) -> MeshInstance3D:
	var it := MeshInstance3D.new()
	it.mesh = mesh
	it.material_override = m
	it.transform = at
	(under if under != null else _root).add_child(it)
	return it


# Many of one thing: `spots` is [Transform3D, how late it grows]..
func _strew(mesh: Mesh, m: Material, spots: Array, shadows := true) -> MultiMeshInstance3D:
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
	it.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if shadows else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_root.add_child(it)
	return it


func _drift(kind: int, count: int, with: Dictionary) -> ShaderMaterial:
	var quad := QuadMesh.new()
	quad.size = Vector2(2, 2)
	var m := _mat("life_drift", with)
	m.set_shader_parameter("kind", kind)
	var spots := []
	for i in count:
		spots.append([Transform3D.IDENTITY, _rng.randf()])
	var it := _strew(quad, m, spots, false)
	it.custom_aabb = AABB(Vector3(-60, -20, -60), Vector3(120, 60, 120))
	return m


# The ground, from its height at each point (x, z), over a square `wide` metres about `middle`.
func _land(high: Callable, m: Material, wide: float, steps: int, middle := Vector2.ZERO) -> void:
	var pts := PackedVector3Array()
	var nrm := PackedVector3Array()
	var idx := PackedInt32Array()
	var n := steps + 1
	pts.resize(n * n)
	nrm.resize(n * n)
	var cell := wide / steps
	for j in n:
		for i in n:
			var x := middle.x + (i - steps * 0.5) * cell
			var z := middle.y + (j - steps * 0.5) * cell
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
			idx[p] = k
			idx[p + 1] = k + 1
			idx[p + 2] = k + n
			idx[p + 3] = k + 1
			idx[p + 4] = k + n + 1
			idx[p + 5] = k + n
			p += 6
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = pts
	arrays[Mesh.ARRAY_NORMAL] = nrm
	arrays[Mesh.ARRAY_INDEX] = idx
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_stand(mesh, m, Transform3D.IDENTITY)


func _ground_mat(a: Array, b: Array, with := {}) -> ShaderMaterial:
	var m := _mat("life_ground", {"surface_albedo": Globe.SURFACE_ALBEDO, "surface_normal": Globe.SURFACE_NORMAL,
		"layer_a": a[0], "layer_b": b[0], "ground_a": a[1], "ground_b": b[1]})
	for k in with:
		m.set_shader_parameter(k, with[k])
	return m


func _spot(x: float, z: float, y: float, size: float, tip := 0.0) -> Transform3D:
	var b := Basis(Vector3.UP, _rng.randf() * TAU)
	if tip > 0.0:
		b = Basis(Vector3(_rng.randf_range(-1, 1), 0, _rng.randf_range(-1, 1)).normalized(), _rng.randf() * tip) * b
	return Transform3D(b.scaled(Vector3.ONE * size), Vector3(x, y, z))


# Along [[seconds, Vector3]..], without a corner.
static func _along(keys: Array, s: float) -> Vector3:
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


# A reader who asked for less motion sees each scene from where its camera comes to rest.
static func _seen_from(keys: Array, s: float, calm: float) -> Vector3:
	return _along(keys, calm if UiMotion.reduced() else s)


# --- The first sea: mounds in the shallows, and the cells that build them -----------------------------------

func _build_sea(_chapter: Dictionary, bloom: bool) -> void:
	var depth := 5.2 if bloom else 4.2
	var bed := func(x: float, z: float) -> float:
		return 0.34 * _noise.get_noise_2d(x * 0.16, z * 0.16) + 0.05 * _noise.get_noise_2d(x * 0.9, z * 0.9)
	var film := 0.56 if bloom else 0.40
	_land(bed, _ground_mat(SAND, GRAVEL, {"mixed": 0.40, "ripples": 1.0, "film": film, "film_colour": Color(0.30, 0.37, 0.15), "tile_m": 1.4}), 60.0, 150)
	var rock := _mat("life_rock", {"film": 0.86 if bloom else 0.66, "film_colour": Color(0.30, 0.41, 0.16), "film_other": Color(0.50, 0.40, 0.17), "tint": Color(1.0, 0.95, 0.85)})
	var hero := Vector3(0.62, 0.0, -1.6)
	_stand(model("microbes", "Mound_A"), rock, Transform3D(Basis(Vector3.UP, 0.7).scaled(Vector3.ONE * 1.15), hero + Vector3.UP * (bed.call(hero.x, hero.z) - 0.03)))
	var set_down: Array[Vector3] = [hero]
	var tries := 0
	while set_down.size() < 54 and tries < 900:
		tries += 1
		var p := Vector3(_rng.randf_range(-13, 13), 0, _rng.randf_range(-22, 7))
		var clear := absf(p.x - 0.1) > (0.95 if p.z > -0.9 else 0.3)
		for q in set_down:
			clear = clear and p.distance_to(q) > 1.05
		if not clear:
			continue
		set_down.append(p)
		var size := _rng.randf_range(0.55, 1.5) if p.z < -3.0 else _rng.randf_range(0.5, 1.05)
		var which: String = ["Mound_A", "Mound_B", "Mound_B", "Mound_C"][_rng.randi() % 4]
		_stand(model("microbes", which), rock, _spot(p.x, p.z, bed.call(p.x, p.z) - 0.05 * size, size * (1.5 if which == "Mound_C" else 1.0), 0.10))
	var ball := SphereMesh.new()
	ball.radius = 70.0
	ball.height = 140.0
	ball.radial_segments = 48
	ball.rings = 24
	var sky := _stand(ball, _mat("life_sea"), Transform3D.IDENTITY)
	_drift(1, 420, {"room": Vector3(16, 4.5, 16), "large": 0.012, "colour": Color(0.75, 0.90, 0.80), "share": 0.9})
	var air := _drift(0, 1300 if bloom else 260, {"room": Vector3(9, depth, 11), "middle": Vector3(0, 0.1, -2.5), "large": 0.026, "share": 0.0})
	_set_all("sea", depth)
	_env.ambient_light_color = Color(0.42, 0.72, 0.76)
	_env.ambient_light_energy = 1.0
	_sun.light_color = Color(1.0, 0.97, 0.86)
	_sun.light_energy = 2.7
	_cam.fov = 52.0
	if bloom:
		var rust := _drift(2, 2200, {"room": Vector3(12, depth, 14), "middle": Vector3(0, 0, -3), "large": 0.0075, "colour": Color(0.56, 0.33, 0.16), "share": 0.8})
		_says = [[0.6, 5.0, "They take light, and give off oxygen"], [5.0, 10.4, "The iron in the sea rusts, and sinks to the bottom"], [10.4, 99.0, "What the sea cannot hold goes into the air"]]
		var at := [[0.0, Vector3(-1.5, 2.3, 7.0)], [3.0, Vector3(-0.35, 1.05, 3.4)], [6.5, Vector3(0.10, 0.80, 0.5)], [9.0, Vector3(0.05, 1.35, -1.6)], [13.4, Vector3(-0.3, depth - 0.25, -4.6)]]
		var look := [[0.0, Vector3(0.4, 0.4, -2.0)], [3.0, Vector3(0.5, 0.6, -2.5)], [6.5, Vector3(0.60, 0.80, -2.2)], [9.0, Vector3(0.4, 2.6, -6.0)], [13.4, Vector3(-0.4, depth + 5.0, -8.0)]]
		_step = func(s: float, _d: float) -> void:
			var clear := smoothstep(2.5, 9.0, s)
			_set_all("water", Color(0.285, 0.310, 0.130).lerp(Color(0.070, 0.410, 0.500), clear))
			_set_all("murk", lerpf(0.170, 0.075, clear))
			_set_all("beams", lerpf(0.55, 1.15, clear))
			air.set_shader_parameter("share", 0.10 + 0.90 * smoothstep(0.5, 8.0, s))
			rust.set_shader_parameter("share", 0.85 * (1.0 - smoothstep(5.5, 11.0, s)))
			var eye := _seen_from(at, s, 6.5)
			_cam.look_at_from_position(eye, _seen_from(look, s, 6.5))
			sky.position = eye
		return
	# The closest view of all: cells adrift in their own water, dividing.
	var far := Vector3(0, 300, 0)
	var cells := []
	var skin := _mat("life_cell")
	var other := _mat("life_cell", {"skin": Color(0.60, 0.86, 0.95), "within": Color(0.03, 0.20, 0.30), "knot": Color(0.85, 0.95, 1.0)})
	for i in 19:
		var which: String = ["Cell_Ball", "Cell_Ball", "Cell_Rod", "Cell_Rod", "Cell_Thread"][i % 5]
		var deep := -2.4 - 0.55 * i
		var p := Vector3(_rng.randf_range(-0.42, 0.42) * absf(deep) * 1.15, _rng.randf_range(-0.27, 0.27) * absf(deep) * 1.05, deep)
		if i == 0:
			p = Vector3(0.25, 0.05, -3.6)
		var it := _stand(model("microbes", which), skin if i % 3 != 1 else other, Transform3D(Basis.from_euler(Vector3(_rng.randf() * TAU, _rng.randf() * TAU, 0.3)) if i > 0 else Basis.from_euler(Vector3(0.2, 0.15, 0.35)), far + p))
		var size := _rng.randf_range(0.5, 0.9) if which != "Cell_Thread" else 0.55
		it.scale = Vector3.ONE * size
		it.set_instance_shader_parameter("own", _rng.randf())
		it.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		cells.append([it, far + p, _rng.randf(), which == "Cell_Ball", it.transform.basis])
	_drift(1, 160, {"room": Vector3(9, 6, 9), "middle": far + Vector3(0, -3, -5), "large": 0.02, "colour": Color(0.80, 1.0, 0.85)})
	_says = [[0.6, 6.4, "Mounds built in the shallows, layer on layer, by what lives on them"], [6.4, 21.8, "The builders: each too small to see, and dividing"], [21.8, 1e9, "Mounds built in the shallows, layer on layer, by what lives on them"]]
	var at := [[0.0, Vector3(-1.9, 2.7, 8.6)], [2.2, Vector3(-0.75, 1.25, 5.2)], [4.8, Vector3(0.10, 0.98, 1.4)], [7.2, Vector3(0.50, 0.99, -0.72)]]
	var look := [[0.0, Vector3(0.2, 0.3, -1.0)], [2.2, Vector3(0.4, 0.5, -2.0)], [4.8, Vector3(0.62, 0.70, -1.9)], [7.2, Vector3(0.66, 0.74, -1.8)]]
	var after := [[0.0, Vector3(1.6, 1.5, 4.6)], [26.0, Vector3(-1.0, 1.1, 3.4)], [60.0, Vector3(0.8, 1.7, 4.2)]]
	_step = func(s: float, _d: float) -> void:
		# In through the living film, and out again.
		var small := s >= 6.8 and s < 21.8 and not UiMotion.reduced()
		var dive := maxf(smoothstep(5.7, 6.8, s) * (1.0 - smoothstep(6.8, 8.0, s)), smoothstep(20.8, 21.8, s) * (1.0 - smoothstep(21.8, 23.2, s))) if not UiMotion.reduced() else 0.0
		_set_all("water", Color(0.085, 0.390, 0.410).lerp(Color(0.055, 0.170, 0.090), maxf(dive, 0.80 if small else 0.0)))
		_set_all("murk", lerpf(0.105, 3.5, pow(dive, 3.0)))
		air.set_shader_parameter("share", 0.5)
		var eye: Vector3
		if small:
			var u := s - 6.8
			eye = far + Vector3(0.10 * sin(u * 0.20), 0.05 * sin(u * 0.27), 1.6 - 0.105 * u + 1.4 * pow(1.0 - clampf(u / 2.2, 0.0, 1.0), 3.0))
			_cam.look_at_from_position(eye, eye + Vector3(0.02 * sin(u * 0.3), 0.0, -1.0))
			_cam.rotation.z = 0.05 * sin(u * 0.13)
			for c in cells:
				var it: MeshInstance3D = c[0]
				var own: float = c[2]
				it.position = c[1] + Vector3(sin(u * 0.21 + own * 9.0), cos(u * 0.17 + own * 7.0), 0.4 * sin(u * 0.13 + own * 5.0)) * 0.14
				it.basis = Basis(Vector3(own - 0.5, 0.7, 0.3).normalized(), u * (0.10 + 0.10 * own) * (0.25 if c[1].x == 0.25 else 1.0)) * (c[4] as Basis)
				if c[3]:
					var part := smoothstep(0.0, 1.0, clampf((u + own * 9.0 - 2.0) / 9.0, 0.0, 1.0))
					it.set_instance_shader_parameter("split", lerpf(-0.30, 0.34, part) + 0.02 * sin(u * 2.0 + own * 20.0))
		else:
			var late := s >= 21.8
			eye = _along(after, pingpong(s - 21.8, 60.0)) if late and not UiMotion.reduced() else _seen_from(at, s, 6.0)
			_cam.look_at_from_position(eye, Vector3(0.5, 0.55, -2.6) if late else _seen_from(look, s, 6.0))
		sky.position = eye
	_set_all("sea", depth)


# Where the sea has no shallows: life by the hot springs of the deep.
func _build_vent(_chapter: Dictionary) -> void:
	var bed := func(x: float, z: float) -> float:
		return 0.55 * _noise.get_noise_2d(x * 0.22, z * 0.22) + 0.16 * _noise.get_noise_2d(x * 1.1, z * 1.1) - 0.05
	_land(bed, _ground_mat([4, Color(0.12, 0.105, 0.10)], [5, Color(0.17, 0.10, 0.065)], {"mixed": 0.5, "film": 0.30, "film_colour": Color(0.50, 0.44, 0.34), "tile_m": 1.7}), 40.0, 120)
	var rock := _mat("life_rock", {"film": 0.62, "film_colour": Color(0.72, 0.66, 0.52), "film_other": Color(0.62, 0.30, 0.10), "heat": 1.0, "detail_m": 0.32})
	var threads := _mat("life_plant", {"size": 0.34, "wind": 2.2})
	var tuft := _tuft(22, 0.15)
	var spires := [[Vector3(0.35, 0, -2.4), "Vent_A", 1.0], [Vector3(-2.3, 0, -4.4), "Vent_B", 1.15], [Vector3(2.9, 0, -5.4), "Vent_B", 1.0], [Vector3(-0.6, 0, -8.0), "Vent_A", 1.35], [Vector3(-4.8, 0, -7.6), "Vent_A", 1.0], [Vector3(1.7, 0, -0.4), "Vent_B", 0.42]]
	for i in spires.size():
		var v: Array = spires[i]
		var p: Vector3 = v[0]
		p.y = bed.call(p.x, p.z)
		var stood := Transform3D(Basis(Vector3.UP, i * 1.9).scaled(Vector3.ONE * float(v[2])), p)
		var spire := _stand(model("microbes", v[1]), rock, stood)
		var tall: float = (2.45 if v[1] == "Vent_A" else 1.6) * float(v[2])
		spire.set_instance_shader_parameter("mouth", tall)
		var top := p + Vector3.UP * tall
		_drift(3, 150 if i < 4 else 60, {"room": Vector3(1.0, 3.8, 1.0) * float(v[2]), "middle": top, "large": 0.19 * float(v[2]), "colour": Color(0.235, 0.25, 0.27)})
		if i < 3 or i == 5:
			_strew(tuft, threads, _on_the_warm_side(spire.mesh, stood, tall, 700 if i == 0 else 320), false)
		if i < 3:
			var glow := OmniLight3D.new()
			glow.light_color = Color(1.0, 0.42, 0.14)
			glow.light_energy = 0.6
			glow.omni_range = 1.7
			glow.position = top + Vector3(0, 0.12, 0.16)
			_root.add_child(glow)
	var lamp := OmniLight3D.new()
	lamp.light_color = Color(0.62, 0.86, 1.0)
	lamp.light_energy = 5.0
	lamp.omni_range = 10.0
	lamp.omni_attenuation = 0.9
	_root.add_child(lamp)
	var ball := SphereMesh.new()
	ball.radius = 70.0
	ball.height = 140.0
	var sky := _stand(ball, _mat("life_sea"), Transform3D.IDENTITY)
	_drift(1, 520, {"room": Vector3(12, 6, 12), "large": 0.010, "colour": Color(0.62, 0.78, 0.85)})
	_set_all("sea", 3.4)
	_set_all("beams", 0.0)
	_set_all("water", Color(0.062, 0.185, 0.250))
	_set_all("murk", 0.13)
	_sun.visible = false
	_env.ambient_light_color = Color(0.10, 0.22, 0.34)
	_env.ambient_light_energy = 0.55
	_cam.fov = 48.0
	_says = [[0.6, 9.0, "No light reaches here. The heat of the rock does"], [9.0, 1e9, "They live on what the hot water carries"]]
	var at := [[0.0, Vector3(-2.2, 3.7, 5.0)], [4.0, Vector3(-0.9, 1.0, 2.6)], [9.0, Vector3(-0.35, 1.55, 0.3)], [15.0, Vector3(-0.55, 2.35, 0.2)], [34.0, Vector3(1.5, 2.0, 1.2)], [60.0, Vector3(-1.2, 1.6, 1.8)]]
	var look := [[0.0, Vector3(0.0, 1.2, -3.0)], [4.0, Vector3(0.3, 1.3, -2.6)], [9.0, Vector3(0.38, 1.9, -2.4)], [15.0, Vector3(0.36, 2.5, -2.4)], [34.0, Vector3(0.1, 1.9, -3.0)], [60.0, Vector3(0.2, 1.8, -3.0)]]
	_step = func(s: float, _d: float) -> void:
		var when := s if s < 60.0 else 34.0 + pingpong(s - 60.0, 26.0)
		var eye := _seen_from(at, when, 12.0)
		_cam.look_at_from_position(eye, _seen_from(look, when, 12.0))
		lamp.position = eye + Vector3(-0.9, 0.9, -0.6)
		sky.position = eye


# A tuft of pale threads, `long` metres: what lives on the vents grows like this. Alpha says how far along.
func _tuft(count: int, long: float) -> ArrayMesh:
	var pts := PackedVector3Array()
	var nrm := PackedVector3Array()
	var col := PackedColorArray()
	var idx := PackedInt32Array()
	for k in count:
		var a := TAU * (k + 0.6 * _rng.randf()) / count
		var out := Vector3(cos(a), 0, sin(a))
		var side := Vector3(-out.z, 0, out.x) * 0.0021
		var far := long * _rng.randf_range(0.45, 1.0)
		var lean := _rng.randf_range(0.15, 0.95)
		var curl := _rng.randf_range(-0.35, 0.35)
		for s in 8:
			var u := s / 7.0
			var at := out * (0.02 * _rng.randf() if s == 0 else 0.012 + far * lean * u) + Vector3.UP * far * (u - 0.62 * lean * u * u)
			at += side.normalized() * far * (curl * u * u + 0.05 * sin(u * 9.0 + k))
			var first := pts.size()
			for e in [-1.0, 1.0]:
				pts.append(at + side * e * (1.0 - 0.75 * u))
				nrm.append((out * 0.4 + Vector3.UP).normalized())
				col.append(Color(0.86, 0.84, 0.76, u).lerp(Color(0.97, 0.93, 0.88, u), u))
			if s > 0:
				idx.append_array([first - 2, first - 1, first, first - 1, first + 1, first])
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = pts
	arrays[Mesh.ARRAY_NORMAL] = nrm
	arrays[Mesh.ARRAY_COLOR] = col
	arrays[Mesh.ARRAY_INDEX] = idx
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


# Spots on a vent where the water is warm and not too hot: in patches, under its mouth and above its foot.
func _on_the_warm_side(mesh: Mesh, stood: Transform3D, tall: float, count: int) -> Array:
	var arrays := mesh.surface_get_arrays(0)
	var pts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var nrm: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
	var out := []
	for tries in count * 12:
		if out.size() >= count:
			break
		var i := _rng.randi() % pts.size()
		var p := stood * pts[i]
		var high := (p.y - stood.origin.y) / tall
		if high < 0.16 or high > 0.80 or _noise.get_noise_3d(p.x * 2.3, p.y * 2.3, p.z * 2.3) < 0.04 + 0.35 * absf(high - 0.48):
			continue
		var up := ((stood.basis * nrm[i]).normalized() + Vector3.UP * 0.35).normalized()
		var side := up.cross(Vector3(0.31, 0.2, 0.93)).normalized().rotated(up, _rng.randf() * TAU)
		out.append([Transform3D(Basis(side, up, side.cross(up)).scaled(Vector3.ONE * _rng.randf_range(0.55, 1.25)), p), _rng.randf()])
	return out


# --- The first of the land: ribbons, cushions and forking stalks at the water's edge ---------------------------

func _build_shore(chapter: Dictionary) -> void:
	var chill := 1.0 if int(chapter.get("habitat", 0)) in [2, 3, 4] else 0.0    # tundra, taiga: paler, sparser
	var rise := func(x: float, z: float) -> float:
		var h := 0.030 * _noise.get_noise_2d(x * 1.5, z * 1.5) + 0.010 * _noise.get_noise_2d(x * 6.0, z * 6.0)
		h += 0.05 * smoothstep(0.35, 1.1, absf(x + 0.1))
		return h - 0.42 * pow(maxf(-z - 0.62, 0.0), 1.6)
	_land(rise, _ground_mat(MUD, GRAVEL, {"mixed": 0.42, "tile_m": 0.55, "patch_m": 0.30, "wet_below": -0.004}), 4.4, 180, Vector2(0, -0.35))
	var rock := _mat("life_rock", {"detail_m": 0.10, "film": 0.34, "film_colour": Color(0.27, 0.30, 0.17), "film_other": Color(0.42, 0.30, 0.10)})
	for r in [[-0.36, -0.30, 0.13, "Rock_A"], [0.44, -0.44, 0.17, "Rock_C"], [-0.62, -0.62, 0.20, "Rock_B"], [0.27, 0.02, 0.045, "Rock_B"], [0.72, -0.10, 0.12, "Rock_A"], [-0.20, 0.00, 0.030, "Rock_C"], [0.05, -0.66, 0.09, "Rock_B"], [-0.80, -0.12, 0.11, "Rock_C"]]:
		_stand(model("pioneers", r[3]), rock, _spot(r[0], r[1], rise.call(r[0], r[1]) - 0.25 * r[2], r[2], 0.3))
	var green := Color(1, 1, 1) if chill == 0.0 else Color(0.92, 0.90, 0.86)
	var low := _mat("life_plant", {"size": 0.0, "tint": green})
	var tall := _mat("life_plant", {"size": 0.085, "tint": green})
	var spots := {"Ribbon_A": [], "Moss_A": [], "Moss_B": [], "Stalks_A": [], "Stalks_B": []}
	var many := 0.6 if chill > 0.0 else 1.0
	for plan in [["Ribbon_A", 34, 0.8, 1.3], ["Moss_A", 16, 0.7, 1.3], ["Moss_B", 26, 0.7, 1.4], ["Stalks_A", 26, 0.75, 1.15], ["Stalks_B", 34, 0.8, 1.3]]:
		var set_down := 0
		var tries := 0
		while set_down < int(plan[1] * many) and tries < 500:
			tries += 1
			var x := _rng.randf_range(-1.05, 1.05)
			var z := _rng.randf_range(-0.80, 0.34)
			# In drifts, not evenly; and the crossing in front is left open.
			if _noise.get_noise_2d(x * 2.6 + (7.0 if plan[0].begins_with("Stalks") else 0.0), z * 2.6) < -0.06:
				continue
			if absf(z - _crossing(x)) < 0.062 or (z > _crossing(x) and absf(x) < 0.5 and not plan[0].begins_with("Ribbon")):
				continue
			spots[plan[0]].append([_spot(x, z, rise.call(x, z) - 0.002, _rng.randf_range(plan[2], plan[3])), clampf(0.5 + 0.5 * _noise.get_noise_2d(x * 1.1, z * 1.1) + _rng.randf_range(-0.3, 0.3), 0.0, 1.0)])
			set_down += 1
	for k in spots:
		_strew(model("pioneers", k), tall if k.begins_with("Stalks") else low, spots[k])
	_drift(4, 26, {"room": Vector3(1.6, 0.35, 1.2), "middle": Vector3(0, 0.08, -0.5), "large": 0.0016, "colour": Color(1.0, 0.95, 0.8)})
	var beast := _millipede()
	_says = [[0.8, 7.0, "The first plants to stand are no taller than a finger"], [7.0, 26.0, "Long after the plants, the first animals follow them out of the water"], [26.0, 1e9, "The first plants to stand are no taller than a finger"]]
	var at := [[0.0, Vector3(-0.22, 0.62, 1.35)], [3.2, Vector3(-0.06, 0.205, 0.80)], [12.0, Vector3(0.05, 0.165, 0.68)], [30.0, Vector3(-0.07, 0.170, 0.66)], [60.0, Vector3(0.05, 0.185, 0.72)]]
	_step = func(s: float, _d: float) -> void:
		var calm := UiMotion.reduced()
		low.set_shader_parameter("grown", 1.0 if calm else smoothstep(0.8, 5.0, s))
		tall.set_shader_parameter("grown", 1.0 if calm else clampf((s - 2.2) / 6.0, 0.0, 1.0))
		_cam.position = _seen_from(at, s if s < 60.0 else 30.0 + pingpong(s - 60.0, 30.0), 30.0)
		var gone := s - 7.0
		_crawl(beast, fmod(gone, 46.0) if gone > 0.0 else -1.0, rise)


# The line the first animal takes: across the picture, round the stones.
static func _crossing(x: float) -> float:
	return 0.115 + 0.030 * sin(x * 7.0) + 0.012 * sin(x * 13.0 + 1.0)


const BEAST := 0.0098     # metres to a unit of its model
const RING_M := 0.0052    # from one ring to the next

func _millipede() -> Array:
	var body := _mat("life_body", {"shell": true})
	var legs := _mat("life_body", {"stepping": true})
	var out := []
	for i in RINGS + 2:
		var n := Node3D.new()
		_root.add_child(n)
		var which := "Head" if i == 0 else ("Tail" if i == RINGS + 1 else "Ring")
		_stand(model("crawlers", which), body, Transform3D.IDENTITY, n)
		var limb := _stand(model("crawlers", "Feelers" if i == 0 else "Legs"), legs, Transform3D.IDENTITY, n) if i <= RINGS else null
		out.append([n, limb])
	return out


func _crawl(beast: Array, s: float, rise: Callable) -> void:
	for i in beast.size():
		var n: Node3D = beast[i][0]
		var x := 0.48 - 0.044 * s + i * RING_M
		n.visible = s >= 0.0 and x > -0.86 and x < 0.90
		if not n.visible:
			continue
		var z := _crossing(x)
		var y: float = rise.call(x, z)
		var on := Vector3(x - 0.004, rise.call(x - 0.004, _crossing(x - 0.004)), _crossing(x - 0.004)) - Vector3(x, y, z)
		n.transform = Transform3D(Basis.looking_at(on.normalized(), Vector3.UP).scaled(Vector3.ONE * BEAST * (1.0 - 0.35 * smoothstep(0.75, 1.0, i / float(RINGS + 1)))), Vector3(x, y - 0.0004, z))
		if beast[i][1] != null:
			(beast[i][1] as MeshInstance3D).set_instance_shader_parameter("phase", s * 11.0 + i * 0.62)
			(beast[i][1] as MeshInstance3D).set_instance_shader_parameter("pace", 1.0)


# --- A hard age: what still grazes where life held on ------------------------------------------------------------

func _build_herd(chapter: Dictionary) -> void:
	var cold := int(chapter["detail"]) == 1
	var dry := int(chapter["detail"]) == 2
	var rise := func(x: float, z: float) -> float:
		var h := 0.35 * _noise.get_noise_2d(x * 0.10, z * 0.10) + 0.07 * _noise.get_noise_2d(x * 0.5, z * 0.5)
		return h - 0.050 * pow(maxf(-z - 9.0, 0.0), 1.7) - 0.02 * pow(maxf(absf(x) - 12.0, 0.0), 1.5)
	var ground: ShaderMaterial = _ground_mat([0, Color(0.42, 0.42, 0.21)] if dry else TURF, SOIL if not cold else GRAVEL, {"mixed": 0.46 if dry else 0.42, "tile_m": 1.8, "patch_m": 2.2, "snow": 0.42 if cold else 0.0})
	_land(rise, ground, 52.0, 150, Vector2(0, -8))
	var blades := _mat("life_plant", {"size": 0.46, "dried": 0.62 if dry else (0.55 if cold else 0.25), "snow": 0.35 if cold else 0.0, "wind": 1.3})
	var spots := {"Tuft_A": [], "Tuft_B": []}
	var want := 620 if not cold else 420
	for i in want * 3:
		var z := _rng.randf_range(-19.0, 4.6)
		var x := _rng.randf_range(-0.62, 0.62) * (9.0 - z)
		if _noise.get_noise_2d(x * 0.35, z * 0.35) < -0.12 or Vector2(x, z - 6.4).length() < 1.6:
			continue
		var which := "Tuft_A" if i % 3 != 0 else "Tuft_B"
		spots[which].append([_spot(x, z, rise.call(x, z), _rng.randf_range(0.65, 1.25)), 0.0])
		if spots["Tuft_A"].size() + spots["Tuft_B"].size() >= want:
			break
	for k in spots:
		_strew(model("pioneers", k), blades, spots[k], k == "Tuft_A")
	var rock := _mat("life_rock", {"detail_m": 0.5, "film": 0.35, "film_colour": Color(0.30, 0.31, 0.20), "film_other": Color(0.40, 0.28, 0.11), "snow": 0.55 if cold else 0.0})
	for r in [[-4.6, -5.5, 0.8, "Rock_A"], [5.4, -8.5, 1.1, "Rock_C"], [2.7, -0.6, 0.30, "Rock_B"], [-2.6, 1.1, 0.26, "Rock_C"], [-8.0, -10.0, 1.2, "Rock_B"]]:
		_stand(model("pioneers", r[3]), rock, _spot(r[0], r[1], rise.call(r[0], r[1]) - 0.25 * r[2], r[2], 0.2))
	var coat := _mat("life_body", {"breath": 0.8})
	var herd := []
	for h in [[0.9, -3.6, 9.5, 1.0, 0.0], [-2.3, -5.0, 9.0, 0.96, 1.7], [2.9, -6.0, 11.5, 1.04, 0.6], [-0.7, -7.6, 8.5, 0.94, 2.9], [-4.2, -8.2, 10.0, 1.0, 4.1], [0.1, -3.0, 9.8, 0.60, 0.9], [4.6, -8.8, 12.5, 0.97, 5.0]]:
		herd.append(_grazer(coat, h))
	_drift(4, 40, {"room": Vector3(12, 2.0, 12), "middle": Vector3(0, 0.3, -5), "large": 0.006, "colour": Color(1.0, 0.94, 0.80) if not cold else Color(0.95, 0.97, 1.0)})
	var held := "Here the winters stay mild enough" if cold else ("Here the rain still comes" if dry else "Here the seasons stay within reach")
	_says = [[1.0, 1e9, held + ", and what can walk has come"]]
	var at := [[0.0, Vector3(-1.2, 3.8, 9.5)], [3.6, Vector3(-0.2, 1.75, 6.4)], [24.0, Vector3(0.5, 1.55, 5.9)], [54.0, Vector3(-0.4, 1.65, 6.2)]]
	_step = func(s: float, d: float) -> void:
		_cam.position = _seen_from(at, s if s < 54.0 else 24.0 + pingpong(s - 54.0, 30.0), 24.0)
		for g in herd:
			_walk(g, s if not UiMotion.reduced() else maxf(s, 16.0), d, rise)


# One of them, hung together from its parts: [it, trunk, neck, legs, its plan, how far its head is down].
func _grazer(coat: ShaderMaterial, plan: Array) -> Array:
	var it := Node3D.new()
	it.scale = Vector3.ONE * float(plan[3])
	_root.add_child(it)
	var trunk := Node3D.new()
	it.add_child(trunk)
	var skin := _stand(model("grazers", "Trunk"), coat, Transform3D.IDENTITY, trunk)
	skin.set_instance_shader_parameter("phase", plan[4])
	var neck := _stand(model("grazers", "Neck"), coat, Transform3D(Basis.IDENTITY, Vector3(0, 0.98, -0.40)), trunk)
	var legs := []
	for l in [["Fore", -1, -0.33, 0.83, 0.25], ["Fore", 1, -0.33, 0.83, 0.75], ["Hind", -1, 0.42, 0.815, 0.0], ["Hind", 1, 0.42, 0.815, 0.5]]:
		var upper := _stand(model("grazers", l[0] + "_Upper"), coat, Transform3D(Basis.IDENTITY, Vector3(l[1] * 0.105, l[3], l[2])), it)
		var lower := _stand(model("grazers", l[0] + "_Lower"), coat, Transform3D(Basis.IDENTITY, Vector3(0, -0.40, 0.012 if l[0] == "Fore" else 0.075)), upper)
		legs.append([upper, lower, l[4], l[0] == "Hind"])
	return [it, trunk, neck, legs, plan, 0.0]


# It walks in from the side, slows and stands, and puts its head down to the grass, up again now and then.
func _walk(g: Array, s: float, delta: float, rise: Callable) -> void:
	var plan: Array = g[4]
	var stop: float = plan[0]
	var way: float = plan[2]
	const SPEED := 0.95
	var ease_in := way / SPEED * 1.25
	var u := clampf(s / ease_in, 0.0, 1.0)
	var left := way * pow(1.0 - u, 1.6)          # still to go
	var pace := clampf(1.6 * pow(1.0 - u, 0.6), 0.0, 1.0) if u < 1.0 else 0.0
	var x := stop + left
	var z: float = plan[1] + 0.35 * sin(x * 0.5 + plan[4])
	var turned: float = sin(plan[4] * 3.1) * 0.55 * (1.0 - pace)
	var it: Node3D = g[0]
	var size: float = plan[3]
	var y: float = rise.call(x, z)
	it.position = Vector3(x, y - 0.012, z)
	it.rotation = Vector3(atan2(rise.call(x - 0.4, z) - rise.call(x + 0.4, z), 0.8) * 0.8, PI * 0.5 + turned, 0.0)
	it.scale = Vector3.ONE * size
	var step := left / (0.78 * size) * TAU
	for l in g[3]:
		var p := -step + float(l[2]) * TAU
		var reach: float = 0.40 * pace
		(l[0] as Node3D).rotation.x = reach * sin(p)
		(l[1] as Node3D).rotation.x = -(0.95 * pace * maxf(cos(p), 0.0)) * (1.0 if not l[3] else -0.55) - (0.0 if not l[3] else 0.02)
	(g[1] as Node3D).position.y = 0.014 * pace * sin(step * 2.0)
	(g[1] as Node3D).rotation.z = 0.010 * pace * sin(step)
	# Heads go down by turns; one or two always watch.
	var turn := sin(s * 0.21 + float(plan[4]) * 2.3)
	var down := (1.0 - smoothstep(0.0, 0.25, pace)) * smoothstep(-0.25, 0.15, turn)
	g[5] = move_toward(float(g[5]), down, delta * 0.55)
	var bow := smoothstep(0.0, 1.0, float(g[5]))
	(g[2] as Node3D).rotation.x = -lerpf(0.0, 1.92, bow) + 0.05 * pace * sin(step * 2.0 + 0.6) + 0.04 * bow * sin(s * 5.0 + plan[4])
	(g[2] as Node3D).rotation.y = (1.0 - bow) * 0.35 * sin(s * 0.33 + float(plan[4]) * 5.0) * (1.0 - pace)


# --- The first tool users -------------------------------------------------------------------------------------------

func _build_camp(chapter: Dictionary) -> void:
	var habitat := int(chapter.get("habitat", 0))
	var dry := habitat in [5, 6, 7, 10, 11, 12]
	var rise := func(x: float, z: float) -> float:
		var h := 0.10 * _noise.get_noise_2d(x * 0.25, z * 0.25) + 0.022 * _noise.get_noise_2d(x * 1.6, z * 1.6)
		return h * smoothstep(0.2, 1.6, Vector2(x + 0.5, z).length()) - 0.11 * pow(maxf(-z - 2.9, 0.0), 1.7) - 0.03 * pow(maxf(absf(x) - 5.0, 0.0), 1.5)
	_land(rise, _ground_mat(STRAW if dry else TURF, SOIL, {"mixed": 0.60, "tile_m": 1.5, "patch_m": 1.1}), 22.0, 150, Vector2(0, -2))
	var blades := _mat("life_plant", {"size": 0.46, "dried": 0.85 if dry else 0.30, "wind": 1.0})
	var spots := {"Tuft_A": [], "Tuft_B": [], "Fern_A": []}
	for i in 900:
		var z := _rng.randf_range(-6.5, 2.4)
		var x := _rng.randf_range(-0.66, 0.66) * (5.6 - z)
		var worn := Vector2(x + 0.55, z - 0.15).length() < 1.35 or Vector2(x - 1.05, z + 1.75).length() < 0.4 or absf(x - 0.2) < 0.5 and z > -0.3
		if worn or _noise.get_noise_2d(x * 0.55, z * 0.55) < -0.02:
			continue
		var which := "Tuft_A" if i % 3 != 0 else "Tuft_B"
		if not dry and i % 11 == 0:
			which = "Fern_A"
		spots[which].append([_spot(x, z, rise.call(x, z), _rng.randf_range(0.55, 1.05)), 0.0])
	for k in spots:
		if not spots[k].is_empty():
			_strew(model("pioneers", k), blades, spots[k])
	var rock := _mat("life_rock", {"detail_m": 0.35, "film": 0.32, "film_colour": Color(0.30, 0.31, 0.20), "film_other": Color(0.40, 0.28, 0.11)})
	for r in [[-2.25, -0.95, 0.62, "Rock_A"], [2.6, -1.3, 0.85, "Rock_C"], [-1.30, 0.75, 0.13, "Rock_B"], [-3.4, -2.3, 0.9, "Rock_B"], [0.35, 0.62, 0.075, "Rock_A"], [-0.2, 0.95, 0.06, "Rock_C"], [1.75, 0.8, 0.22, "Rock_B"]]:
		_stand(model("pioneers", r[3]), rock, _spot(r[0], r[1], rise.call(r[0], r[1]) - 0.25 * r[2], r[2], 0.2))
	var skin := _mat("life_body", {"breath": 0.62})
	var tall := _mat("life_body", {"breath": 1.10})
	var stone := _mat("life_body")
	var maker := _sitter(skin, stone, Vector3(-0.72, rise.call(-0.72, 0.0), 0.0), -0.62 + PI, 1.0)
	var young := _sitter(skin, stone, Vector3(-1.62, rise.call(-1.62, -0.35), -0.35), 0.95 + PI, 0.66)
	(young[3] as Node3D).visible = false
	(young[4] as Node3D).visible = false
	# One stands at the edge of the rise and looks out over the land they will name.
	var by := Vector3(1.05, rise.call(1.05, -1.75), -1.75)
	var watcher := Node3D.new()
	watcher.position = by
	watcher.rotation.y = 0.32
	_root.add_child(watcher)
	_stand(model("people_first", "Watcher"), tall, Transform3D.IDENTITY, watcher)
	var gaze := _stand(model("people_first", "Head_A"), skin, Transform3D(Basis.IDENTITY, Vector3(0, 1.372, -0.012)), watcher)
	_stand(model("people_first", "Stick"), stone, Transform3D(Basis(Vector3.RIGHT, 0.06), Vector3(0.305, -0.02, -0.38)), watcher)
	var chips := []
	for i in 7:
		var c := _stand(model("people_first", "Flake"), stone, Transform3D(Basis.IDENTITY, Vector3(0, -9, 0)))
		chips.append([c, Vector3.ZERO, Vector3.ZERO, -1.0])
	_drift(4, 40, {"room": Vector3(6, 0.7, 4), "middle": Vector3(0, 0.15, -1.0), "large": 0.0028, "colour": Color(1.0, 0.86, 0.62)})
	_says = [[1.0, 1e9, "They break stone to make an edge, and teach it"]]
	var at := [[0.0, Vector3(1.0, 3.0, 5.6)], [3.6, Vector3(0.25, 1.42, 3.10)], [14.0, Vector3(-0.10, 1.32, 2.75)], [40.0, Vector3(0.35, 1.40, 3.0)]]
	_step = func(s: float, d: float) -> void:
		_cam.position = _seen_from(at, s if s < 40.0 else 14.0 + pingpong(s - 40.0, 26.0), 14.0)
		# Three blows and a look at the edge; the young one's eyes follow the hands.
		var beat := fmod(s, 5.2)
		var blow := -1.0
		for b in [0.9, 1.75, 2.6]:
			if beat >= b - 0.55 and beat < b + 0.30:
				blow = beat - b
		var lift := 0.0
		if blow > -0.55 and blow <= 0.0:
			lift = sin(clampf((blow + 0.55) / 0.40, 0.0, 1.0) * PI * 0.5) if blow < -0.12 else pow(-blow / 0.12, 0.7)
		var fore: Node3D = maker[3]
		var rest_dir := Vector3(-0.245, 0.02, -0.20)
		var up_dir := Vector3(-0.10, 0.235, -0.105)
		var elbow := fore.position
		fore.transform = Transform3D(Basis.looking_at(rest_dir.lerp(up_dir, lift).normalized(), Vector3.UP), elbow)
		var count := int(s / 5.2) * 3 + (3 if beat >= 2.6 else (2 if beat >= 1.75 else (1 if beat >= 0.9 else 0)))
		if count != _struck:
			if _struck >= 0 and count == _struck + 1:
				cue = "knap"
				var from: Vector3 = (maker[0] as Node3D).transform * Vector3(0.03, 0.46, -0.55)
				for k in 2:
					var c: Array = chips[(count * 2 + k) % chips.size()]
					c[1] = from
					c[2] = Vector3(_rng.randf_range(-0.5, 0.5), _rng.randf_range(0.5, 1.1), _rng.randf_range(0.1, 0.8))
					c[3] = 0.0
			_struck = count
		for c in chips:
			if c[3] < 0.0:
				continue
			c[3] += d
			var p: Vector3 = c[1] + c[2] * c[3] + Vector3.DOWN * 4.9 * c[3] * c[3]
			var floor_y: float = rise.call(p.x, p.z) + 0.004
			if p.y <= floor_y:
				p.y = floor_y
				c[1] = p
				c[2] = Vector3.ZERO
				(c[0] as Node3D).transform = Transform3D(Basis(Vector3.UP, p.x * 40.0), p)
				c[3] = -1.0
			else:
				(c[0] as Node3D).transform = Transform3D(Basis(Vector3(0.6, 0.3, 0.7).normalized(), c[3] * 19.0), p)
		var look := smoothstep(3.0, 3.5, beat) * (1.0 - smoothstep(4.6, 5.1, beat))
		(maker[1] as Node3D).rotation = Vector3(-0.72 + 0.10 * look, 0.10 * look, 0.16 * look)
		(maker[2] as Node3D).rotation = Vector3(0.30 * look, 0.5 * look, 0.0)
		(young[1] as Node3D).rotation = Vector3(-0.28 - 0.08 * sin(s * 0.7), -0.42 + 0.05 * sin(s * 0.9), 0.05)
		gaze.rotation = Vector3(0.02, 0.30 * sin(s * 0.16 + 0.6), 0.0)


# Someone sitting on their heels: [body, head, the held stone, the striking forearm, its stone].
func _sitter(skin: ShaderMaterial, stone: ShaderMaterial, at: Vector3, turn: float, size: float) -> Array:
	var body := Node3D.new()
	body.transform = Transform3D(Basis(Vector3.UP, turn).scaled(Vector3.ONE * size), at)
	_root.add_child(body)
	_stand(model("people_first", "Knapper"), skin, Transform3D.IDENTITY, body)
	var top := _stand(model("people_first", "Head_A"), skin, Transform3D(Basis.IDENTITY.scaled(Vector3.ONE * (1.0 if size > 0.9 else 1.18)), Vector3(0, 0.858, -0.232)), body)
	var core := _stand(model("people_first", "Core"), stone, Transform3D(Basis.IDENTITY, Vector3(0.012, 0.475, -0.545)), body)
	var fore := Node3D.new()
	fore.position = Vector3(0.285, 0.530, -0.270)
	body.add_child(fore)
	_stand(model("people_first", "Forearm"), skin, Transform3D.IDENTITY, fore)
	var hammer := _stand(model("people_first", "Hammer"), stone, Transform3D(Basis.IDENTITY, Vector3(0, -0.012, -0.335)), fore)
	if size < 0.9:
		var rest := _stand(model("people_first", "Forearm"), skin, Transform3D(Basis.looking_at(Vector3(-0.10, -0.045, -0.24).normalized(), Vector3.UP), fore.position), body)
		rest.name = "Rest"
	return [body, top, core, fore, hammer]
