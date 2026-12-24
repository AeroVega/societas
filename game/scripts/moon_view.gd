# The moon on screen, and the collision that makes it (design notes, sprint 3;
# Reimagine Part One).
#
# Once the core says the planet has a moon, a grey moon circles the globe:
# its size follows its mass, its distance is drawn compressed (60 planet
# radii would put it off screen), and it turns once every ORBIT_S seconds
# while time runs, an illustrative month like the illustrative day.
#
# strike() plays the collision: a small planet comes in at the angle the core
# worked out, the act reaches the simulation as it touches, both bodies' rock
# melts and is thrown out, the pieces spread into a disc and gather into a
# moon that glows and then cools. The basin, the new spin and tilt and the
# heat are the simulation's; this draws the day it happened. (The real disc
# took from weeks to centuries to gather: a logged distortion.)
extends Node3D

const ORBIT_S := 45.0
const ARRIVE_S := 2.8
const SPREAD_S := 3.4
const GATHER_S := 5.5
const GATHERED_S := 11.0
const COOL_S := 19.0
const PIECES := 1500

var _moon: MeshInstance3D
var _moon_mat: ShaderMaterial
var _impactor: MeshInstance3D
var _impactor_mat: ShaderMaterial
var _flash: MeshInstance3D
var _flash_mat: ShaderMaterial
var _debris: MultiMeshInstance3D
var _debris_mat: ShaderMaterial
var _has_moon := false
var _radius := 0.27        # the moon's drawn radius (planet radii)
var _distance := 3.8       # its drawn orbit (planet radii)
var _phase := 0.0
var _impact_t := -1.0      # seconds into the collision; -1 when none
var _impact_dir := Vector3.RIGHT
var _impact_angle := 45.0
var _impactor_radius := 0.5
var _on_contact: Callable
var _touched := false
var globe: Globe           # its rock melts (main.gd)
var sun_dir := Vector3.RIGHT
var show_moon := true  # the player can hide the moon (Shift+M); its making still plays


func _ready() -> void:
	_moon_mat = ShaderMaterial.new()
	_moon_mat.shader = load("res://assets/shaders/moon.gdshader")
	var sphere := SphereMesh.new()
	sphere.radius = 1.0
	sphere.height = 2.0
	sphere.radial_segments = 64
	sphere.rings = 32
	_moon = _part("Moon", sphere, _moon_mat)
	_impactor_mat = ShaderMaterial.new()
	_impactor_mat.shader = _moon_mat.shader
	_impactor_mat.set_shader_parameter("tint", Color(0.62, 0.45, 0.36))
	_impactor = _part("Impactor", sphere, _impactor_mat)
	_flash_mat = ShaderMaterial.new()
	_flash_mat.shader = load("res://assets/shaders/impact_glow.gdshader")
	_flash = _part("ImpactFlash", sphere, _flash_mat)
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_custom_data = true
	var bit := QuadMesh.new()
	bit.size = Vector2(2, 2)
	mm.mesh = bit
	mm.instance_count = PIECES
	var rng := RandomNumberGenerator.new()
	rng.seed = 42
	for i in PIECES:
		mm.set_instance_transform(i, Transform3D.IDENTITY)
		mm.set_instance_custom_data(i, Color(rng.randf(), rng.randf(), rng.randf(), rng.randf()))
	_debris_mat = ShaderMaterial.new()
	_debris_mat.shader = load("res://assets/shaders/debris.gdshader")
	_debris_mat.set_shader_parameter("spread_s", SPREAD_S)
	_debris_mat.set_shader_parameter("gather_s", GATHER_S)
	_debris_mat.set_shader_parameter("gathered_s", GATHERED_S)
	_debris_mat.set_shader_parameter("slant", deg_to_rad(18.0))
	_debris = MultiMeshInstance3D.new()
	_debris.name = "Debris"
	_debris.multimesh = mm
	_debris.material_override = _debris_mat
	_debris.custom_aabb = AABB(Vector3(-5, -5, -5), Vector3(10, 10, 10))
	_debris.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_debris.visible = false
	add_child(_debris)


func _part(node_name: String, mesh: Mesh, material: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.name = node_name
	mi.mesh = mesh
	mi.material_override = material
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	mi.visible = false
	add_child(mi)
	return mi


# The moon from the core's state: mass in planet masses, distance in radii.
func set_moon(has_moon: bool, mass: float, distance: float) -> void:
	_has_moon = has_moon
	if has_moon:
		_size(mass, distance)
	if _impact_t < 0.0:
		_moon.visible = has_moon and show_moon


func _size(mass: float, distance: float) -> void:
	_radius = clampf(0.27 * pow(maxf(mass, 1e-4) / 0.0123, 1.0 / 3.0), 0.12, 0.4)
	_distance = 1.8 + clampf((distance - 20.0) / 70.0, 0.0, 1.0) * 0.7  # compressed so the camera frames the whole orbit


func playing() -> bool:
	return _impact_t >= 0.0


# Seconds the whole sequence takes, for scripts that film it.
static func length_s() -> float:
	return ARRIVE_S + COOL_S


# The collision that makes the moon: where it strikes (a unit direction), and
# the core's design of it (SimCore.design_moon). `on_contact` sends the act.
func strike(where: Vector3, mass: float, distance: float, design: Dictionary, on_contact: Callable) -> void:
	_size(mass, distance)
	_impact_dir = where.normalized()
	_impact_angle = design.get("angle_deg", 45.0)
	_impactor_radius = clampf(0.53 * pow(maxf(float(design.get("impactor_mass", 0.1)), 1e-3) / 0.1, 1.0 / 3.0), 0.2, 0.8)
	_on_contact = on_contact
	_touched = false
	_impact_t = 0.0
	_moon.visible = false


# The same from the moment of contact, for a moon the simulation already made (scripts).
func play_impact(where: Vector3, mass: float, distance: float, design: Dictionary) -> void:
	strike(where, mass, distance, design, Callable())
	_impact_t = ARRIVE_S * 0.6


# Another planet: nothing of the last one's collision goes on.
func cancel() -> void:
	_impact_t = -1.0
	_touched = true
	for part in [_impactor, _flash, _debris]:
		part.visible = false
	_moon_mat.set_shader_parameter("heat", 0.0)
	if globe:
		globe.set_molten(Vector3.UP, 0.0)


func _moon_position(phase: float) -> Vector3:
	# A slightly inclined orbit, so the moon passes in front of and behind the globe.
	var p := Vector3(cos(phase), 0.0, sin(phase)) * _distance
	return p.rotated(Vector3.RIGHT, deg_to_rad(18.0))


func advance(delta: float, running: bool, reduced: bool) -> void:
	_moon_mat.set_shader_parameter("sun_dir", sun_dir)
	_impactor_mat.set_shader_parameter("sun_dir", sun_dir)
	if (running or _impact_t >= 0.0) and not reduced:
		_phase = fmod(_phase + TAU / ORBIT_S * delta, TAU)
	if _impact_t >= 0.0:
		_impact_t += delta
		_animate_impact(_impact_t)
		if _impact_t > ARRIVE_S + COOL_S:
			cancel()
			_moon.visible = _has_moon and show_moon
	if _moon.visible and _impact_t < 0.0:
		_moon.position = _moon_position(_phase)
		_moon.scale = Vector3.ONE * _radius


func _animate_impact(t: float) -> void:
	var d := _impact_dir
	var side := d.cross(Vector3.UP)
	if side.length() < 1e-3:
		side = d.cross(Vector3.RIGHT)
	side = side.normalized()
	# The approach: in along a line tilted from straight down by the angle.
	var a := deg_to_rad(_impact_angle)
	var approach := (d * cos(a) + side * sin(a)).normalized()
	var contact := d * (1.0 + _impactor_radius * 0.75)
	if t < ARRIVE_S + 0.35:
		var k := minf(t / ARRIVE_S, 1.0)
		k = pow(k, 2.2)  # it accelerates as it falls in
		var sink := clampf((t - ARRIVE_S) / 0.35, 0.0, 1.0)
		_impactor.visible = true
		_impactor.position = contact + approach * (6.0 * (1.0 - k)) - d * sink * _impactor_radius * 1.6
		# The planet's pull draws it out in the last moments.
		_impactor.scale = Vector3.ONE * _impactor_radius * (1.0 - 0.35 * sink)
		_impactor_mat.set_shader_parameter("heat", 0.8 * smoothstep(0.80, 1.0, k) * Game.flash_share())   # its glowing crust sweeps by fast
	else:
		_impactor.visible = false
	if t < ARRIVE_S:
		return
	if not _touched:
		_touched = true
		if _on_contact.is_valid():
			_on_contact.call()
	var st := t - ARRIVE_S
	if st < 2.4:
		_flash.visible = true
		_flash.position = d
		_flash.scale = Vector3.ONE * (0.3 + 1.1 * (1.0 - pow(1.0 - minf(st / 0.9, 1.0), 3.0)))
		_flash_mat.set_shader_parameter("tone", Color(1.0, 0.74, 0.44, pow(clampf(1.0 - st / 2.4, 0.0, 1.0), 1.5) * Game.flash_share()))
	else:
		_flash.visible = false
	if globe:
		# Molten rock spreads from the strike over the whole planet, then crusts over.
		globe.set_molten(d, smoothstep(0.0, 1.6, st) * (1.0 - smoothstep(4.0, COOL_S, st)))
	var moon_at := _moon_position(_phase)
	_debris.visible = st < GATHERED_S + 0.5
	_debris_mat.set_shader_parameter("since", st)
	_debris_mat.set_shader_parameter("strength", Game.flash_share())   # thousands of sparks crossing the globe shimmer
	_debris_mat.set_shader_parameter("orbit", _distance)
	_debris_mat.set_shader_parameter("strike", d)
	_debris_mat.set_shader_parameter("moon", moon_at)
	# The moon grows out of the disc, glowing, and cools to grey rock.
	var gather := clampf((st - GATHER_S - 0.6) / (GATHERED_S - GATHER_S), 0.0, 1.0)
	_moon.visible = gather > 0.0
	_moon.position = moon_at
	_moon.scale = Vector3.ONE * maxf(_radius * pow(gather, 0.45), 0.001)
	_moon_mat.set_shader_parameter("heat", 1.0 - smoothstep(GATHERED_S - 2.0, COOL_S, st))
