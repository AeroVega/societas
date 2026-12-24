# What flies close to the land: flocks that wheel over it by day, and fireflies over warm, wet ground
# after dark. Ornament only: it follows the climate and the hour of the place looked at, no snapshot
# holds it and nothing reads it back. Two instanced meshes, moved by their shaders from the clock.
class_name SkyLife
extends Node3D

const BIRDS := 84
const MOTES := 220
const SEEN_KM := 2.6            # eye height above which neither can be made out
const REANCHOR_KM := 0.8

var main: Node
var _birds: MultiMeshInstance3D
var _motes: MultiMeshInstance3D
var _at := Vector3.ZERO         # the place they were last gathered over
var _alive := 0.0               # how much life the place's climate holds, 0..1
var _damp := 0.0
var _birds_on := 0.0
var _motes_on := 0.0


func reset() -> void:
	_at = Vector3.ZERO
	_alive = 0.0
	_damp = 0.0
	_birds_on = 0.0
	_motes_on = 0.0
	visible = false


func setup(main_node: Node) -> void:
	main = main_node
	name = "SkyLife"
	_birds = _swarm(_bird_mesh(), "res://assets/shaders/birds.gdshader", BIRDS, 11)
	var quad := QuadMesh.new()
	quad.size = Vector2(1, 1)
	_motes = _swarm(quad, "res://assets/shaders/motes.gdshader", MOTES, 12)
	visible = false


func _swarm(mesh: Mesh, shader: String, count: int, seed_value: int) -> MultiMeshInstance3D:
	var rng := RandomNumberGenerator.new()
	rng.seed = seed_value
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_custom_data = true
	mm.mesh = mesh
	mm.instance_count = count
	for i in count:
		mm.set_instance_transform(i, Transform3D.IDENTITY)
		mm.set_instance_custom_data(i, Color(rng.randf(), rng.randf(), rng.randf(), rng.randf()))
	mm.custom_aabb = AABB(Vector3(-3000, -50, -3000), Vector3(6000, 1200, 6000))
	var mat := ShaderMaterial.new()
	mat.shader = load(shader)
	var node := MultiMeshInstance3D.new()
	node.multimesh = mm
	node.material_override = mat
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(node)
	return node


# A slim body along z and two bent wings along x, 1.6 m across.
func _bird_mesh() -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	for tri in [
			[Vector3(0, 0, 0.42), Vector3(0.07, 0, 0.0), Vector3(-0.07, 0, 0.0)],
			[Vector3(0.07, 0, 0.0), Vector3(0.10, 0, -0.46), Vector3(-0.07, 0, 0.0)],
			[Vector3(-0.07, 0, 0.0), Vector3(0.10, 0, -0.46), Vector3(-0.10, 0, -0.46)]]:
		for v in tri:
			st.add_vertex(v)
	for s in [-1.0, 1.0]:
		for tri in [
				[Vector3(0.05 * s, 0, 0.16), Vector3(0.40 * s, 0, 0.20), Vector3(0.05 * s, 0, -0.14)],
				[Vector3(0.40 * s, 0, 0.20), Vector3(0.40 * s, 0, -0.08), Vector3(0.05 * s, 0, -0.14)],
				[Vector3(0.40 * s, 0, 0.20), Vector3(0.82 * s, 0, -0.12), Vector3(0.40 * s, 0, -0.08)]]:
			for v in tri:
				st.add_vertex(v)
	st.generate_normals()
	return st.commit()


# Called each frame after the air (main.gd), whose weather they shelter from.
func update(sun: Vector3) -> void:
	var air: AirView = main.air
	var km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var ground: float = main.rig._pivot_shown
	var high: float = (main.rig.eye().length() - ground) * km
	visible = air.mix_on > 0.5 and high < SEEN_KM
	if not visible:
		return
	var target: Vector3 = main.rig.target
	if _at == Vector3.ZERO or _at.distance_to(target) * km > REANCHOR_KM:
		_at = target
		var info: Dictionary = main.sim.cell_info(main.sim.cell_at(target))
		var rain := float(info.get("annual_precipitation_mm", 0.0))
		var warm := float(info.get("annual_temperature_c", 0.0))
		var begun: bool = not (main.state.get("society", {}) as Dictionary).is_empty()   # flocks and fireflies come with the herds
		_alive = smoothstep(120.0, 700.0, rain) * smoothstep(-8.0, 6.0, warm) if begun else 0.0
		_damp = smoothstep(500.0, 1000.0, rain) * smoothstep(7.0, 15.0, warm) if begun else 0.0
	var f := RegionView.frame_at(_at)
	var metre := 1.0 / (km * 1000.0)
	transform = Transform3D(Basis(f[2], _at, (f[2] as Vector3).cross(_at)).scaled_local(Vector3.ONE * metre), _at * ground)
	var hour := _at.dot(sun)
	var calm := 1.0 - smoothstep(0.35, 0.8, air.mood.y)
	_birds_on = _alive * calm * smoothstep(-0.06, 0.05, hour) * (1.0 - smoothstep(1.6, SEEN_KM, high))
	_motes_on = _damp * calm * (1.0 - smoothstep(-0.16, -0.03, hour)) * (1.0 - smoothstep(0.5, 1.0, high))
	_birds.visible = _birds_on > 0.01
	_motes.visible = _motes_on > 0.01
	var m := high * 1000.0
	if _birds.visible:
		_put(_birds, {"shown": _birds_on, "large": clampf(m / 160.0, 1.0, 7.0),
			"reach": clampf(m * 1.1, 90.0, 1500.0), "ceiling": clampf(m * 0.42, 24.0, 700.0)})
	if _motes.visible:
		_put(_motes, {"shown": _motes_on, "large": clampf(m / 32.0, 0.6, 16.0), "reach": clampf(m * 1.3, 40.0, 600.0)})


func _put(node: MultiMeshInstance3D, values: Dictionary) -> void:
	for key in values:
		(node.material_override as ShaderMaterial).set_shader_parameter(key, values[key])
