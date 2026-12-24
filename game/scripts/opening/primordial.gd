# The place the game opens in: a young star, the disc of gas and dust that turns round it, and
# the rocks that have not yet become a planet. One node (the Game autoload keeps it while the
# title, the new-game screen and the formation film follow one another), with a camera of its
# own, so the scenes in front of it can change without a cut.
#
# Everything here moves as a function of clocks (drift_time, film_time): motion.gdshaderinc
# places the thousands of small things, so a frame costs the CPU a few uniforms and any moment
# of the film can be shown directly.
#
# The field's own axes: x toward the star, y above the plane the rocks drift in, z along their
# orbit, and the planet's centre at 0, one planet radius to the unit, as in the main scene.
# orient() turns all of it (camera, light and rocks together) into the real planet's frame.
class_name Primordial
extends Node3D

const SHADERS := "res://assets/shaders/opening/"
const ROCKS := "res://assets/art/opening/asteroids.glb"
const SHAPES := ["Slab", "Crag", "Anvil", "Lump", "Shard", "Twin", "Chip"]
const STAR_AT := Vector3(40.0, 0.0, 0.0)
const FOV := 40.0                      # the main camera's (CameraRig)
# How many of each thing the field holds, by graphics preset (Low, Medium, High).
const ROCKS_NEAR := [6, 14, 22]        # of each shape, the closer models
const ROCKS_FAR := [70, 130, 190]      # of each shape, the specks
const MOTES := [900, 2200, 3600]
const DUST := [26, 60, 90]
const DISC_LAYERS := [3, 4, 5]
const SPARKS := 260
const PIECES := 34
const CLASH_EVERY := 13.0              # seconds between collisions out in the field

# The great rocks beside the camera, in the title camera's own frame (right, up, back), with how
# large they are and how fast they turn.
const GREAT := [
	{"shape": "Crag", "at": Vector3(-0.42, -1.62, -4.7), "size": 1.42, "turn": Vector3(0.3, 1.0, 0.2), "rate": 0.010, "pose": Vector3(0.4, 0.6, 0.0)},
	{"shape": "Anvil", "at": Vector3(3.05, -2.05, -7.6), "size": 1.02, "turn": Vector3(-0.2, 1.0, 0.5), "rate": 0.022, "pose": Vector3(0.3, 2.4, 1.3)},
	{"shape": "Slab", "at": Vector3(-1.85, 0.05, -9.6), "size": 0.60, "turn": Vector3(0.8, 0.4, 0.3), "rate": 0.034, "pose": Vector3(2.0, 0.4, 1.1)},
	{"shape": "Crag", "at": Vector3(1.10, -1.02, -10.5), "size": 0.60, "turn": Vector3(0.1, 0.8, -0.6), "rate": 0.030, "pose": Vector3(0.9, 3.0, 2.1)},
	{"shape": "Anvil", "at": Vector3(3.45, 0.12, -10.0), "size": 0.46, "turn": Vector3(-0.5, 0.5, 0.7), "rate": 0.041, "pose": Vector3(1.4, 1.0, 0.2)},
]

var drift_time := 40.0                 # the field's clock, seconds
var pace := 1.0                        # how fast it runs; eases to 0 when motion is reduced
var clashes := true                    # collisions out in the field now and then
var filming := false                   # the formation film has the camera
var star_gain := 1.0:
	set(v):
		star_gain = v
		_all("star_gain", v)
# How much light reaches the lens, 0 none to 1: the splash's dawn, and what opens over the title.
# Dimmed here, the star keeps its colour; a dark sheet laid over it would turn it grey.
var exposure := 1.0:
	set(v):
		exposure = v
		env.tonemap_exposure = 0.98 * v
var env: Environment
var body: MeshInstance3D
var body_material: ShaderMaterial
var bursts: Array = []                 # [Burst]: the film's use 0 to 2, the field's collisions the last
var impactors: Array = []              # three rocks the film throws

var _lens: Camera3D
var _materials: Array[ShaderMaterial] = []   # every material that includes primordial.gdshaderinc
var _field: Array[ShaderMaterial] = []       # and those that include motion.gdshaderinc
var _meshes := {}
var _great: Array = []
var _disc_mat: ShaderMaterial
var _star_mat: ShaderMaterial
var _dome_mat: ShaderMaterial
var _halo_mat: ShaderMaterial
var _stars: MultiMeshInstance3D
var _clash_rocks: Array = []
var _basis_now := Basis.IDENTITY
var _pose := Transform3D.IDENTITY            # the camera in the field's axes, before the sway
var _from := Transform3D.IDENTITY
var _to := Transform3D.IDENTITY
var _move := 1.0
var _move_time := 1.0
var _flash := [Vector4.ZERO, Vector4.ZERO]


# --- The pieces -------------------------------------------------------------------

class Burst:
	# One impact's sparks, pieces, flash and cloud. Shown by its age alone.
	extends Node3D
	var sparks: ShaderMaterial
	var pieces: ShaderMaterial
	var blast: ShaderMaterial
	var card: MeshInstance3D
	var _parts: Array = []

	func show_age(age: float) -> void:
		visible = age >= 0.0
		sparks.set_shader_parameter("age", age)
		pieces.set_shader_parameter("age", age)
		blast.set_shader_parameter("age", age)
		blast.set_shader_parameter("flash_gain", Game.flash_share())

	# at and out in the field's axes; size in planet radii.
	func aim(at: Vector3, out: Vector3, size: float, spread: float, pull := 0.0, life := 1.0) -> void:
		card.position = at
		for m in [sparks, pieces]:
			m.set_shader_parameter("centre", at)
			m.set_shader_parameter("out_dir", out)
			m.set_shader_parameter("spread", spread)
			m.set_shader_parameter("reach", size)
		sparks.set_shader_parameter("pull", pull)
		sparks.set_shader_parameter("life", 2.6 * life)
		pieces.set_shader_parameter("life", 6.0 * life)
		blast.set_shader_parameter("life", 6.0 * life)
		blast.set_shader_parameter("reach", size)
		blast.set_shader_parameter("seed", absf(at.x * 0.37 + at.z * 0.71))


# The stage of this run, made if there is none (Game keeps it across scenes).
static func ensure() -> Primordial:
	if Game.stage == null or not is_instance_valid(Game.stage):
		Game.stage = Primordial.new()
		Game.stage.name = "Primordial"
		Game.add_child(Game.stage)
	return Game.stage


static func dismiss() -> void:
	if Game.stage != null and is_instance_valid(Game.stage):
		Game.stage.queue_free()
	Game.stage = null


func _ready() -> void:
	var level: int = clampi(int(Game.settings.graphics), 0, 2)
	# As the main scene draws: a change of antialiasing builds every pipeline on screen anew.
	GraphicsQuality.apply(get_viewport())
	pace = 0.0 if UiMotion.reduced() else 1.0
	_load_meshes()
	_make_camera()
	_make_sky(level)
	_make_field(level)
	_make_great()
	_make_body()
	for i in 4:
		bursts.append(_make_burst())
	for i in 3:
		impactors.append(_rock(SHAPES[i], 0))
		impactors[i].visible = false
	for i in 2:
		_clash_rocks.append(_rock(SHAPES[3 + i], 1))
		_clash_rocks[i].visible = false
	orient(Basis.IDENTITY)
	_all("star_gain", star_gain)
	cut_to(title_pose())
	_process(0.0)


# The opening may stand open for hours: it draws no faster than the screen shows.
func _enter_tree() -> void:
	var shown := DisplayServer.screen_get_refresh_rate()
	Engine.max_fps = clampi(ceili(shown), 60, 165) if shown > 0.0 else 60


func _exit_tree() -> void:
	Engine.max_fps = 0


func _load_meshes() -> void:
	var scene: Node = (load(ROCKS) as PackedScene).instantiate()
	for node in scene.find_children("*", "MeshInstance3D", true, false):
		_meshes[String(node.name)] = (node as MeshInstance3D).mesh
	scene.free()


func rock_mesh(shape: String, lod: int) -> Mesh:
	return _meshes["%s_LOD%d" % [shape, lod]]


func material(file: String) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = load(SHADERS + file + ".gdshader")
	m.set_shader_parameter("cosmic", load("res://assets/textures/cosmic_noise.png"))
	m.set_shader_parameter("detail", load("res://assets/textures/asteroid_detail.png"))
	_materials.append(m)
	m.set_shader_parameter("star_pos", _basis_now * STAR_AT)
	m.set_shader_parameter("field_up", _basis_now.y)
	m.set_shader_parameter("star_gain", star_gain)
	return m


func _all(param: String, value: Variant) -> void:
	for m in _materials:
		m.set_shader_parameter(param, value)


func field(param: String, value: Variant) -> void:
	for m in _field:
		m.set_shader_parameter(param, value)


func _make_camera() -> void:
	env = Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color.BLACK
	env.ambient_light_source = Environment.AMBIENT_SOURCE_DISABLED
	# The main scene's grade (main.gd _setup_environment), with more bloom: most of the light
	# here is something burning.
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.tonemap_exposure = 0.98
	env.tonemap_white = 6.0
	env.adjustment_enabled = true
	env.adjustment_brightness = 1.02
	env.adjustment_contrast = 1.05
	env.adjustment_saturation = 1.07
	env.glow_enabled = true
	env.glow_normalized = true
	env.glow_blend_mode = Environment.GLOW_BLEND_MODE_SCREEN
	env.glow_intensity = 0.62
	env.glow_strength = 0.95
	env.glow_bloom = 0.04
	env.glow_hdr_threshold = 0.95
	env.glow_hdr_scale = 2.0
	env.glow_hdr_luminance_cap = 8.0
	for i in 7:
		env.set_glow_level(i, [0.0, 0.35, 0.75, 0.8, 0.6, 0.4, 0.2][i])
	_lens = Camera3D.new()
	_lens.name = "Lens"
	_lens.fov = FOV
	_lens.near = 0.05
	_lens.far = 250.0
	_lens.environment = env
	add_child(_lens)
	_lens.make_current()


func _card(file: String) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = QuadMesh.new()
	mi.material_override = material(file)
	return _placed(mi)


func _placed(mi: GeometryInstance3D, parent: Node = self) -> GeometryInstance3D:
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.gi_mode = GeometryInstance3D.GI_MODE_DISABLED
	mi.custom_aabb = AABB(Vector3.ONE * -120.0, Vector3.ONE * 240.0)  # the shaders move things
	parent.add_child(mi)
	return mi


func _make_sky(level: int) -> void:
	var dome := MeshInstance3D.new()
	var ball := SphereMesh.new()
	ball.radial_segments = 48
	ball.rings = 24
	dome.mesh = ball
	_dome_mat = material("dome")
	dome.material_override = _dome_mat
	_dome_mat.render_priority = -40
	_placed(dome)
	_stars = star_field()
	add_child(_stars)
	warm_stars(1.0)

	var star := _card("star")
	_star_mat = star.material_override
	_star_mat.render_priority = -30
	_star_mat.set_shader_parameter("disc", 1.5)

	var slab := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2(150.0, 150.0)
	plane.subdivide_width = 24
	plane.subdivide_depth = 24
	slab.mesh = plane
	_disc_mat = material("disc")
	_disc_mat.render_priority = -35
	_disc_mat.set_shader_parameter("layers", DISC_LAYERS[level])
	slab.material_override = _disc_mat
	slab.name = "Disc"
	# The inner disc leans a little out of the rocks' plane, as young discs do: seen from the
	# rocks it opens up below the star.
	slab.transform = Transform3D(Basis(Vector3(0, 0, 1), deg_to_rad(13.0)) * Basis(Vector3(1, 0, 0), deg_to_rad(-7.0)), STAR_AT)
	_placed(slab)

	var halo := _card("halo")
	_halo_mat = halo.material_override
	halo.name = "Halo"


static var _shared_star_mm: MultiMesh
static var _shared_star_tex: GradientTexture2D

# The sky's stars: a few thousand faint points on a far sphere, generated once (no texture asset). The
# main scene shows the same ones, so they are already there when it takes over.
static func star_field() -> MultiMeshInstance3D:
	if _shared_star_mm == null:
		var rng := RandomNumberGenerator.new()
		rng.seed = 20261203
		var mm := MultiMesh.new()
		mm.transform_format = MultiMesh.TRANSFORM_3D
		mm.use_colors = true
		var quad := QuadMesh.new()
		quad.size = Vector2(0.17, 0.17)
		mm.mesh = quad
		mm.instance_count = 2500
		for i in mm.instance_count:
			var d := Vector3(rng.randf_range(-1, 1), rng.randf_range(-1, 1), rng.randf_range(-1, 1)).normalized() * 60.0
			var t := Transform3D(Basis.looking_at(-d), d)
			mm.set_instance_transform(i, t)
			var b := pow(rng.randf(), 3.0) * 0.8 + 0.1
			mm.set_instance_color(i, Color(b, b, b * 1.1))
		_shared_star_mm = mm
	if _shared_star_tex == null:
		var soft := GradientTexture2D.new()   # round, so a near one is a point and not a square
		soft.width = 32
		soft.height = 32
		soft.fill = GradientTexture2D.FILL_RADIAL
		soft.fill_from = Vector2(0.5, 0.5)
		soft.fill_to = Vector2(1.0, 0.5)
		soft.gradient = Gradient.new()
		soft.gradient.offsets = PackedFloat32Array([0.0, 0.62, 1.0])
		soft.gradient.colors = PackedColorArray([Color.WHITE, Color.WHITE, Color.BLACK])
		_shared_star_tex = soft
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	mat.albedo_texture = _shared_star_tex
	var stars := MultiMeshInstance3D.new()
	stars.multimesh = _shared_star_mm
	stars.material_override = mat
	stars.name = "Stars"
	return stars


# 1: the stars through the young system's dust. 0: as the main scene has them.
func warm_stars(k: float) -> void:
	(_stars.material_override as StandardMaterial3D).albedo_color = Color.WHITE.lerp(Color(1.0, 0.74, 0.50), k)


func _scatter(mesh: Mesh, file: String, count: int, place: Callable, shared: ShaderMaterial = null) -> ShaderMaterial:
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_custom_data = true
	mm.mesh = mesh
	mm.instance_count = count
	for i in count:
		var it: Array = place.call()   # [home, custom]
		mm.set_instance_transform(i, Transform3D(Basis.IDENTITY, it[0]))
		mm.set_instance_custom_data(i, it[1])
	var node := MultiMeshInstance3D.new()
	node.multimesh = mm
	var m := shared
	if m == null:
		m = material(file)
		_field.append(m)
	node.material_override = m
	_placed(node)
	return m


func _make_field(level: int) -> void:
	var rng := RandomNumberGenerator.new()
	rng.seed = 4600
	# Most of it lies in a sheet through the planet's place, some strays above and below.
	var home := func(thick: float) -> Vector3:
		var x := rng.randf_range(-24.0, 26.0)
		return Vector3(x, rng.randfn(0.0, thick) * (1.0 if rng.randf() < 0.8 else 2.2), rng.randf_range(-35.0, 35.0))
	var rock := material("rock_field")
	_field.append(rock)
	for shape in SHAPES:
		_scatter(rock_mesh(shape, 1), "", ROCKS_NEAR[level], func():
			return [home.call(1.9), Color(rng.randf(), 0.13 + 0.42 * pow(rng.randf(), 2.6), 0, 0)], rock)
		_scatter(rock_mesh(shape, 2), "", ROCKS_FAR[level], func():
			return [home.call(1.5), Color(rng.randf(), 0.025 + 0.13 * pow(rng.randf(), 2.4), 0, 0)], rock)
	var quad := QuadMesh.new()
	var motes := _scatter(quad, "motes", MOTES[level], func():
		return [home.call(2.1), Color(rng.randf(), 0.006 + 0.020 * pow(rng.randf(), 3.0), 0, 0)])
	motes.render_priority = 5
	var dust := _scatter(quad, "dust", DUST[level], func():
		return [home.call(1.0) - Vector3(0, 0.6, 0), Color(rng.randf(), rng.randf_range(4.0, 11.0), 0, 0)])
	dust.render_priority = -5


func _rock(shape: String, lod: int) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = rock_mesh(shape, lod)
	mi.material_override = material("rock")
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(mi)
	return mi


func _make_great() -> void:
	var from := title_pose()
	for g in GREAT:
		var mi := _rock(g["shape"], 0)
		mi.position = from * (g["at"] as Vector3)
		_great.append(mi)


func _make_body() -> void:
	body_material = material("molten_body")
	var ball := SphereMesh.new()
	ball.radius = 1.0
	ball.height = 2.0
	ball.radial_segments = 256
	ball.rings = 128
	body = MeshInstance3D.new()
	body.name = "Body"
	body.mesh = ball
	body.material_override = body_material
	body.visible = false
	_placed(body)


func _make_burst() -> Burst:
	var b := Burst.new()
	add_child(b)
	var rng := RandomNumberGenerator.new()
	rng.seed = 77 + bursts.size()
	var ball := func() -> Vector3:
		var v := Vector3(rng.randfn(), rng.randfn(), rng.randfn())
		return v.normalized() * pow(rng.randf(), 0.33)
	var quad := QuadMesh.new()
	var made := []
	for spec in [["sparks", quad, SPARKS], ["rock_fragments", rock_mesh("Chip", 2), PIECES]]:
		var mm := MultiMesh.new()
		mm.transform_format = MultiMesh.TRANSFORM_3D
		mm.use_custom_data = true
		mm.mesh = spec[1]
		mm.instance_count = spec[2]
		for i in mm.instance_count:
			mm.set_instance_transform(i, Transform3D(Basis.IDENTITY, ball.call()))
			var sparks: bool = spec[0] == "sparks"
			var size := 0.004 + 0.012 * pow(rng.randf(), 3.0) if sparks else 0.02 + 0.10 * pow(rng.randf(), 3.0)
			var speed := 0.25 + 2.0 * pow(rng.randf(), 2.2) if sparks else 0.15 + 1.1 * pow(rng.randf(), 1.6)
			mm.set_instance_custom_data(i, Color(rng.randf(), size, speed, rng.randf()))
		var node := MultiMeshInstance3D.new()
		node.multimesh = mm
		var m := material(spec[0])
		_field.append(m)
		node.material_override = m
		_placed(node, b)
		made.append(m)
	b.sparks = made[0]
	b.sparks.render_priority = 8
	b.pieces = made[1]
	b.card = MeshInstance3D.new()
	b.card.mesh = quad
	b.blast = material("blast")
	b.blast.render_priority = 6
	b.card.material_override = b.blast
	_placed(b.card, b)
	b.show_age(-1.0)
	return b


# --- The camera -------------------------------------------------------------------

# A camera at `eye` that sees the star at the given place on screen (in half heights from the
# middle: right, up), with the horizon rolled.
static func _seeing_star(eye: Vector3, at: Vector2, roll_deg: float) -> Transform3D:
	var k := tan(deg_to_rad(FOV) * 0.5)
	var toward := (STAR_AT - eye).normalized()
	var straight := Basis.looking_at(toward, Vector3.UP.rotated(toward, deg_to_rad(roll_deg)))
	var on_screen := Vector3(at.x * k, at.y * k, -1.0).normalized()
	return Transform3D(straight * Basis(Quaternion(on_screen, Vector3.FORWARD)), eye)


static func title_pose() -> Transform3D:
	return _seeing_star(Vector3(-11.5, 5.4, 2.0), Vector2(0.80, 0.47), 13.0)


# The new-game screen: a step in, toward the place the planet will gather.
static func setup_pose() -> Transform3D:
	return _seeing_star(Vector3(-9.6, 4.5, 2.4), Vector2(0.92, 0.55), 10.0)


func cut_to(pose: Transform3D) -> void:
	_from = pose
	_to = pose
	_move = 1.0
	_pose = pose


func move_to(pose: Transform3D, seconds: float) -> void:
	if UiMotion.reduced() or seconds <= 0.0:
		cut_to(pose)
		return
	_from = _pose
	_to = pose
	_move = 0.0
	_move_time = seconds


# Where the camera is now, in the field's axes, with its sway: the film starts from here.
func pose_now() -> Transform3D:
	return Transform3D(_lens.transform.basis, _lens.transform.origin)


# The film's camera: the place it stands, in the field's axes.
func film_pose(pose: Transform3D) -> void:
	_lens.transform = pose


# The camera's place in the world, which the main scene culls by while the film has the screen.
func eye() -> Vector3:
	return transform * _lens.transform.origin


func use_environment(e: Environment) -> void:
	env = e
	_lens.environment = e


# --- The planet's frame -------------------------------------------------------------

# The field's axes in the planet's frame, given the direction of its star and the tilt of its
# axis: the orbit's plane holds the star, and stands to the pole as the tilt says.
static func planet_axes(sun: Vector3, tilt_deg: float) -> Basis:
	var x := sun.normalized()
	# The pole's part across the star's direction, and how far the orbit's normal leans from it.
	var pole := (Vector3.UP - x * x.y)
	if pole.length_squared() < 1e-6:
		pole = Vector3.FORWARD
	var up := pole.normalized()
	var want := cos(deg_to_rad(tilt_deg)) / maxf(pole.length(), 1e-4)
	var lean := acos(clampf(want, -1.0, 1.0))
	var y := up.rotated(x, lean)
	return Basis(x, y, x.cross(y))


# Turns the whole stage: what the camera sees stays exactly the same.
func orient(axes: Basis) -> void:
	_basis_now = axes
	transform = Transform3D(axes, Vector3.ZERO)
	_all("star_pos", axes * STAR_AT)
	_all("field_up", axes.y)
	_dome_mat.set_shader_parameter("field_basis", axes)
	field("field_basis", axes)
	var slab := get_node("Disc") as MeshInstance3D
	_disc_mat.set_shader_parameter("disc_basis", axes * slab.basis)


func axes_now() -> Basis:
	return _basis_now


func star_quad() -> ShaderMaterial:
	return _star_mat


func halo() -> ShaderMaterial:
	return _halo_mat


func all(param: String, value: Variant) -> void:
	_all(param, value)


# The light of up to two impacts, in the field's axes.
func flash(slot: int, at: Vector3, strength: float) -> void:
	var p := _basis_now * at
	_flash[slot] = Vector4(p.x, p.y, p.z, strength * Game.flash_share())
	_all("flash_a" if slot == 0 else "flash_b", _flash[slot])


# How much of the scenery round the planet still shows: 1 the whole young system, 0 the clear
# space the main scene has.
func scenery(amount: float) -> void:
	_dome_mat.set_shader_parameter("amount", amount)
	_disc_mat.set_shader_parameter("amount", amount)
	field("amount", amount)
	field("field_show", amount)
	_all("dust_gain", amount)
	warm_stars(amount)
	for g in _great:
		g.visible = amount > 0.02
	(get_node("Disc") as Node3D).visible = amount > 0.002


# --- Each frame ---------------------------------------------------------------------

func _process(delta: float) -> void:
	var still := UiMotion.reduced()
	pace = move_toward(pace, 0.0 if still else 1.0, delta * 1.2)
	drift_time += delta * pace
	field("drift_time", drift_time)
	_disc_mat.set_shader_parameter("turn_time", drift_time)
	_star_mat.set_shader_parameter("boil", drift_time)
	_dome_mat.set_shader_parameter("drift", drift_time)
	for i in _great.size():
		var g: Dictionary = GREAT[i]
		var turn := Basis.from_euler(g["pose"]) * Basis((g["turn"] as Vector3).normalized(), drift_time * float(g["rate"]) * 1.8)
		_great[i].basis = turn.scaled(Vector3.ONE * float(g["size"]))
	var size := get_viewport().get_visible_rect().size.y * maxf(get_viewport().get_final_transform().get_scale().y, 0.01)
	var pixel := tan(deg_to_rad(_lens.fov) * 0.5) / maxf(size, 1.0)
	field("pixel", pixel)
	if clashes:
		_clash()
	if not filming:
		if _move < 1.0:
			_move = minf(_move + delta / _move_time, 1.0)
			var k := _ease(_move)
			_pose = Transform3D(Basis(_from.basis.get_rotation_quaternion().slerp(_to.basis.get_rotation_quaternion(), k)),
				_from.origin.lerp(_to.origin, k))
		# A slow sway, so the nearest rocks slide over the far ones.
		var sway := Vector3(sin(drift_time * 0.075) * 0.42, sin(drift_time * 0.052 + 1.0) * 0.20, 0.0) * minf(pace, 1.0)
		_lens.transform = Transform3D(_pose.basis * Basis(Vector3(0, 0, 1), sin(drift_time * 0.023) * 0.012 * pace), _pose * sway)


var _great_hidden := false
var _title_pose_cached := Transform3D.IDENTITY
var _has_title_pose := false
var _clash_n := -1
var _clash_at := Vector3.ZERO
var _clash_way := Vector3.RIGHT
var _clash_axis := Vector3.FORWARD
var _clash_size := 0.2
var _clash_lit := false


func _cached_title_pose() -> Transform3D:
	if not _has_title_pose:
		_title_pose_cached = title_pose()
		_has_title_pose = true
	return _title_pose_cached


# In the film the camera flies on between the great rocks; they part to let it through.
func part_rocks(film_time: float) -> void:
	var shown := film_time < 12.0
	if not shown:
		if not _great_hidden:
			_great_hidden = true
			for g in _great:
				g.visible = false
		return
	_great_hidden = false
	var from := _cached_title_pose()
	for i in _great.size():
		var at: Vector3 = GREAT[i]["at"]
		var aside := Vector3(at.x, at.y, 0.0).normalized() * 0.11 * film_time * film_time
		_great[i].position = from * (at + aside)
		_great[i].visible = true


static func _ease(x: float) -> float:
	return x * x * x * (x * (x * 6.0 - 15.0) + 10.0)


# The collisions out in the field: every CLASH_EVERY seconds two rocks meet somewhere in view,
# where and how hard decided by the count alone.
func _clash() -> void:
	var b: Burst = bursts[3]
	var n := floori(drift_time / CLASH_EVERY)
	var t := drift_time - n * CLASH_EVERY
	if n != _clash_n:
		_clash_n = n
		var rng := RandomNumberGenerator.new()
		rng.seed = 9001 + n * 7919
		var home := _cached_title_pose()
		var depth := rng.randf_range(11.0, 24.0)
		var k := tan(deg_to_rad(FOV) * 0.5) * depth
		_clash_at = home * Vector3(rng.randf_range(0.05, 1.45) * k, rng.randf_range(-0.55, 0.20) * k, -depth)
		_clash_way = Vector3(rng.randfn(), rng.randfn() * 0.5, rng.randfn()).normalized()
		_clash_axis = _clash_way.cross(Vector3.UP).normalized()
		_clash_size = rng.randf_range(0.16, 0.34)
	var at := _clash_at
	var way := _clash_way
	var size := _clash_size
	var meet := 6.0
	for i in 2:
		var r: MeshInstance3D = _clash_rocks[i]
		var s := 1.0 if i == 0 else -1.0
		var mine := size * (1.0 if i == 0 else 0.7)
		var left := meet - t
		r.visible = left > 0.0
		if r.visible:
			r.position = at + way * s * (left * 0.42 + mine * 0.8)
			var turn := Basis(_clash_axis, t * 0.5 * s + n)
			r.basis = turn.scaled(Vector3.ONE * maxf(mine * smoothstep(0.0, 2.5, t), 0.0001))
	var age := t - meet
	if age >= 0.0 and age < CLASH_EVERY - meet:
		if not _clash_lit:
			b.aim(at, _clash_axis, size * 3.4, 0.9)
			_clash_lit = true
		b.show_age(age)
		flash(1, at, exp(-age * 3.0) * 5.0 * size)
	elif _clash_lit:
		_clash_lit = false
		b.show_age(-1.0)
		flash(1, at, 0.0)
