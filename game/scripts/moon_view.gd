# The moon on screen, and the impact that made it (design notes, sprint 3).
#
# Once the core says the planet has a moon, a grey moon circles the globe:
# its size follows its mass, its distance is drawn compressed (60 planet
# radii would put it off screen), and it turns once every ORBIT_S seconds
# while time runs, an illustrative month like the illustrative day.
#
# play_impact() shows what must have happened: the impactor sweeps in at the
# angle the core worked out, a flash at the strike, a ring of debris thrown
# out to the moon's orbit, and the moon gathering from it.
extends Node3D

const ORBIT_S := 45.0
const IMPACT_S := 4.2

var _moon: MeshInstance3D
var _moon_mat: ShaderMaterial
var _impactor: MeshInstance3D
var _flash: MeshInstance3D
var _flash_mat: StandardMaterial3D
var _debris: MultiMeshInstance3D
var _has_moon := false
var _radius := 0.27        # the moon's drawn radius (planet radii)
var _distance := 3.8       # its drawn orbit (planet radii)
var _phase := 0.0
var _impact_t := -1.0      # seconds into the impact animation; -1 when none
var _impact_dir := Vector3.RIGHT
var _impact_angle := 45.0
var _impactor_radius := 0.5
var sun_dir := Vector3.RIGHT
var show_moon := true  # the player can hide the moon (Shift+M); its impact still plays


func _ready() -> void:
	_moon_mat = ShaderMaterial.new()
	_moon_mat.shader = load("res://assets/shaders/moon.gdshader")
	var sphere := SphereMesh.new()
	sphere.radius = 1.0
	sphere.height = 2.0
	sphere.radial_segments = 48
	sphere.rings = 24
	_moon = MeshInstance3D.new()
	_moon.name = "Moon"
	_moon.mesh = sphere
	_moon.material_override = _moon_mat
	_moon.visible = false
	add_child(_moon)
	_impactor = MeshInstance3D.new()
	_impactor.name = "Impactor"
	_impactor.mesh = sphere
	var imp_mat := ShaderMaterial.new()
	imp_mat.shader = _moon_mat.shader
	imp_mat.set_shader_parameter("tint", Color(0.62, 0.45, 0.36))
	_impactor.material_override = imp_mat
	_impactor.visible = false
	add_child(_impactor)
	_flash_mat = StandardMaterial3D.new()
	_flash_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_flash_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	_flash_mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	_flash_mat.albedo_color = Color(1.0, 0.8, 0.5, 1.0)
	_flash = MeshInstance3D.new()
	_flash.name = "ImpactFlash"
	_flash.mesh = sphere
	_flash.material_override = _flash_mat
	_flash.visible = false
	add_child(_flash)
	# Debris: small glowing fragments, thrown out into a ring.
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	var bit := SphereMesh.new()
	bit.radius = 0.011
	bit.height = 0.022
	bit.radial_segments = 6
	bit.rings = 3
	mm.mesh = bit
	mm.instance_count = 160
	_debris = MultiMeshInstance3D.new()
	_debris.name = "Debris"
	_debris.multimesh = mm
	var dmat := StandardMaterial3D.new()
	dmat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	dmat.vertex_color_use_as_albedo = true
	_debris.material_override = dmat
	_debris.visible = false
	add_child(_debris)


# The moon from the core's state: mass in planet masses, distance in radii.
func set_moon(has_moon: bool, mass: float, distance: float) -> void:
	_has_moon = has_moon
	_radius = clampf(0.27 * pow(maxf(mass, 1e-4) / 0.0123, 1.0 / 3.0), 0.12, 0.4)
	_distance = 1.8 + clampf((distance - 20.0) / 70.0, 0.0, 1.0) * 0.7  # compressed so the camera frames the whole orbit
	if _impact_t < 0.0:
		_moon.visible = has_moon and show_moon


# The impact that made the moon: where it struck (a unit direction), at what
# angle from straight down, and how big the impactor was (planet masses).
func play_impact(where: Vector3, angle_deg: float, impactor_mass: float) -> void:
	_impact_dir = where.normalized()
	_impact_angle = angle_deg
	_impactor_radius = clampf(0.53 * pow(maxf(impactor_mass, 1e-3) / 0.1, 1.0 / 3.0), 0.2, 0.8)
	_impact_t = 0.0
	_moon.visible = false


func _moon_position(phase: float) -> Vector3:
	# A slightly inclined orbit, so the moon passes in front of and behind the globe.
	var p := Vector3(cos(phase), 0.0, sin(phase)) * _distance
	return p.rotated(Vector3.RIGHT, deg_to_rad(18.0))


func advance(delta: float, running: bool, reduced: bool) -> void:
	_moon_mat.set_shader_parameter("sun_dir", sun_dir)
	(_impactor.material_override as ShaderMaterial).set_shader_parameter("sun_dir", sun_dir)
	if running and not reduced:
		_phase = fmod(_phase + TAU / ORBIT_S * delta, TAU)
	if _impact_t >= 0.0:
		_impact_t += delta
		_animate_impact(_impact_t)
		if _impact_t > IMPACT_S:
			_impact_t = -1.0
			_impactor.visible = false
			_flash.visible = false
			_debris.visible = false
			_moon.visible = _has_moon and show_moon
			_moon.scale = Vector3.ONE * _radius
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
	var contact := d * (1.0 + _impactor_radius * 0.6)
	var arrive := 1.4
	if t < arrive:
		var k := t / arrive
		k = k * k  # it accelerates as it falls in
		_impactor.visible = true
		_impactor.scale = Vector3.ONE * _impactor_radius
		_impactor.position = contact + approach * (7.0 * (1.0 - k))
	else:
		_impactor.visible = false
	# The flash where it strikes.
	var ft := t - arrive
	if ft >= 0.0 and ft < 1.2:
		_flash.visible = true
		var s := 0.1 + 0.35 * (1.0 - pow(1.0 - minf(ft / 0.5, 1.0), 3.0))
		_flash.position = d * 1.0
		_flash.scale = Vector3.ONE * s
		_flash_mat.albedo_color = Color(1.0, 0.75, 0.45, clampf(1.0 - ft / 1.2, 0.0, 1.0))
	else:
		_flash.visible = false
	# Debris thrown out into a ring at the moon's orbit, then gathering.
	var dt := t - arrive - 0.15
	if dt >= 0.0:
		_debris.visible = true
		var mm := _debris.multimesh
		var gather := clampf((dt - 1.4) / 1.2, 0.0, 1.0)
		var moon_at := _moon_position(_phase)
		var rng := RandomNumberGenerator.new()
		rng.seed = 42
		for i in mm.instance_count:
			var spread := rng.randf()
			var ang := rng.randf() * TAU
			var out := 1.0 - pow(1.0 - clampf(dt / (1.0 + spread), 0.0, 1.0), 3.0)
			var ring := Vector3(cos(ang + dt * 0.8), rng.randf_range(-0.08, 0.08), sin(ang + dt * 0.8))
			ring = ring.rotated(Vector3.RIGHT, deg_to_rad(18.0)) * lerpf(1.0, _distance * (0.85 + 0.3 * spread), out)
			var p := (d * 1.02).lerp(ring, out).lerp(moon_at, gather * gather)
			mm.set_instance_transform(i, Transform3D(Basis.IDENTITY, p))
			var glow := lerpf(1.0, 0.35, out)
			mm.set_instance_color(i, Color(1.0 * glow + 0.4, 0.6 * glow + 0.3, 0.35, 1.0))
		# The moon gathers out of the debris.
		if gather > 0.0:
			_moon.visible = true
			_moon.position = moon_at
			_moon.scale = Vector3.ONE * _radius * gather
