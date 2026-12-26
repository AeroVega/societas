# The waterfalls near the camera: the water in the air, the pool it beats into foam and the clouds of mist
# that stand over it (waterfall, fall_churn and fall_mist.gdshader). The land has already been given its lip,
# its cliff and its pool (core::DrawnLand); SimCore.waterfalls_near reads them off it. Ornament only: moved by
# the shaders from the clock, nothing here is kept or read back.
class_name FallsView
extends Node3D

const REACH_KM := 18.0          # how far from the place looked at falls are looked for
const SEEN_KM := 26.0           # from farther off the painted river stands for them
const REFRESH_KM := 1.5
const MOST := [3, 4, 6]         # falls at once, by graphics preset
const PUFFS := [30, 64, 110]     # and puffs of mist each
const SHEETS := [2, 3, 3]
const WEATHER_MS := 1500

var main: Node
var _falls: Array[Dictionary] = []   # {node, mats, dir, frozen}
var _at := Vector3.ZERO
var _key := ""
var _weather_ms := 0
var _sheets: ArrayMesh
var _pool: ArrayMesh


func setup(main_node: Node) -> void:
	main = main_node
	name = "FallsView"


func update(sun: Vector3) -> void:
	var km := float(main.state.get("params", {}).get("radius_km", 6371.0))
	visible = main.society_view != null and main.rig.dist * km < SEEN_KM and main.globe.overlay == 0
	if not visible:
		return
	var target: Vector3 = main.rig.target
	var level := GraphicsQuality.level()
	var key := "%d|%d|%d" % [main.society_view.river_geometry_serial, level, int(main.state.get("grid_generation", 0))]
	if key != _key or _at.distance_to(target) * km > REFRESH_KM:
		_key = key
		_at = target
		_gather(km, level)
	var now := Time.get_ticks_msec()
	var look := now - _weather_ms > WEATHER_MS
	if look:
		_weather_ms = now
	var eye: Vector3 = main.rig.eye()
	for fall in _falls:
		if look:
			_weather(fall)
		var node: Node3D = fall.node
		var shown := 1.0 - smoothstep(0.55, 1.0, eye.distance_to(fall.dir) * km / SEEN_KM)
		node.visible = shown > 0.0
		var moving: bool = fall.frozen < 0.5
		for mat: ShaderMaterial in fall.mats:
			mat.set_shader_parameter("shown", shown)
		fall.mats[2].set_shader_parameter("sun_ws", sun)
		node.get_child(1).visible = moving
		node.get_child(2).visible = moving


func _gather(km: float, level: int) -> void:
	for fall in _falls:
		fall.node.queue_free()
	_falls.clear()
	var found: Array = main.sim.waterfalls_near(_at, REACH_KM)
	for f: Dictionary in found.slice(0, MOST[level]):
		_falls.append(_fall(f, km, level))
		_weather(_falls.back())


# The river freezes with the air over it, and the wind takes the mist.
func _weather(fall: Dictionary) -> void:
	var info: Dictionary = main.sim.cell_info(main.sim.cell_at(fall.dir))
	fall.frozen = 1.0 if float(info.get("ice", 0.0)) > 0.55 or float(info.get("annual_temperature_c", 10.0)) < -3.0 else 0.0
	fall.mats[0].set_shader_parameter("frozen", fall.frozen)
	var f := RegionView.frame_at(fall.dir)
	var wind: Vector3 = (f[2] as Vector3) * float(info.get("wind_east_ms", 0.0)) + (f[1] as Vector3) * float(info.get("wind_north_ms", 0.0))
	var axes: Basis = fall.axes
	fall.mats[2].set_shader_parameter("wind", (Vector2(wind.dot(axes.x), wind.dot(axes.z)) / 7.0).limit_length(1.0))


func _fall(f: Dictionary, km: float, level: int) -> Dictionary:
	var lip: Vector3 = f["lip"]
	var foot: Vector3 = f["foot"]
	var metre := 1.0 / (km * 1000.0)
	var lift := RegionView.EXAGGERATION * metre
	var way: Vector3 = f["way"]
	way = (way - lip * way.dot(lip)).normalized()
	var axes := Basis(lip.cross(way), lip, way)
	var half := float(f["half_km"]) * 1000.0
	var drop := (float(f["lip_m"]) - float(f["foot_m"])) * RegionView.EXAGGERATION
	var run := lip.distance_to(foot) / metre
	var cloud := clampf(0.22 * drop + 1.2 * half, 10.0, minf(0.5 * drop, 240.0))
	var node := Node3D.new()
	node.transform = Transform3D(axes.scaled_local(Vector3.ONE * metre), lip * (1.0 + lift * float(f["foot_m"])))
	add_child(node)
	var noise: Texture2D = main.globe.terrain_noise()
	var curtain := _part(node, _sheet_mesh(SHEETS[level]), "waterfall", -9, AABB(Vector3(-2.0 * half, -10, -30), Vector3(4.0 * half, drop + 20.0, run + 60.0)))
	_give(curtain, {"noise_tex": noise, "drop_m": drop, "run_m": run, "half_m": half})
	var churn := _part(node, _pool_mesh(), "fall_churn", -10, AABB(Vector3(-3.0 * half - 40.0, -10, -80), Vector3(6.0 * half + 80.0, 60, 14.0 * half + 400.0)))
	churn.position = Vector3(0, 0, run + 4.0)
	var pool := half * 1.15 + 3.0   # (within the river's own banks)
	_give(churn, {"noise_tex": noise, "pool_m": Vector3(pool, minf(0.8 * pool, run), 4.5 * pool + 60.0), "heave_m": clampf(0.05 * drop, 3.0, 18.0)})
	var mist := MultiMeshInstance3D.new()
	mist.multimesh = _puffs(PUFFS[level], hash(lip))
	_dress(mist, "fall_mist", -8, AABB(Vector3(-4, -1, -4) * cloud - Vector3(half, 0, 0), Vector3(8, 6, 8) * cloud + Vector3(2.0 * half, 0, 0)))
	mist.position = Vector3(0, 0, run + 4.0)
	node.add_child(mist)
	_give(mist, {"cloud_volume": AirView.volume(), "half_m": half, "drop_m": drop, "cloud_m": cloud})
	return {"node": node, "dir": lip, "axes": axes, "frozen": 0.0,
		"mats": [curtain.material_override, churn.material_override, mist.material_override]}


func _part(node: Node3D, mesh: Mesh, shader: String, order: int, box: AABB) -> MeshInstance3D:
	var part := MeshInstance3D.new()
	part.mesh = mesh
	_dress(part, shader, order, box)
	node.add_child(part)
	return part


func _dress(part: GeometryInstance3D, shader: String, order: int, box: AABB) -> void:
	var mat := ShaderMaterial.new()
	mat.shader = load("res://assets/shaders/%s.gdshader" % shader)
	mat.render_priority = order   # over the air (air_view.gd, -20)
	part.material_override = mat
	part.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	part.custom_aabb = box


func _give(part: GeometryInstance3D, values: Dictionary) -> void:
	for key in values:
		(part.material_override as ShaderMaterial).set_shader_parameter(key, values[key])


# One grid a sheet, the farthest back first (waterfall.gdshader lays them out).
func _sheet_mesh(sheets: int) -> ArrayMesh:
	if _sheets != null and _sheets.get_meta("sheets") == sheets:
		return _sheets
	const ACROSS := 14
	const DOWN := 30
	var verts := PackedVector3Array()
	var index := PackedInt32Array()
	for k in sheets:
		var base := verts.size()
		for j in DOWN + 1:
			for i in ACROSS + 1:
				verts.append(Vector3(2.0 * i / ACROSS - 1.0, -0.10 + 1.10 * j / DOWN, k))
		for j in DOWN:
			for i in ACROSS:
				var a := base + j * (ACROSS + 1) + i
				index.append_array([a, a + 1, a + ACROSS + 1, a + 1, a + ACROSS + 2, a + ACROSS + 1])
	_sheets = _mesh(verts, index)
	_sheets.set_meta("sheets", sheets)
	return _sheets


func _pool_mesh() -> ArrayMesh:
	if _pool != null:
		return _pool
	const ROUND := 40
	const RINGS := 16
	var verts := PackedVector3Array([Vector3.ZERO])
	var index := PackedInt32Array()
	for r in RINGS:
		for i in ROUND:
			var a := TAU * i / ROUND
			verts.append(Vector3(cos(a), 0, sin(a)) * (float(r + 1) / RINGS))
	for i in ROUND:
		index.append_array([0, 1 + (i + 1) % ROUND, 1 + i])
	for r in RINGS - 1:
		for i in ROUND:
			var a := 1 + r * ROUND + i
			var b := 1 + r * ROUND + (i + 1) % ROUND
			index.append_array([a, b, a + ROUND, b, b + ROUND, a + ROUND])
	_pool = _mesh(verts, index)
	return _pool


static func _mesh(verts: PackedVector3Array, index: PackedInt32Array) -> ArrayMesh:
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	var normals := PackedVector3Array()
	normals.resize(verts.size())
	normals.fill(Vector3.UP)
	arrays[Mesh.ARRAY_NORMAL] = normals
	arrays[Mesh.ARRAY_INDEX] = index
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


static func _puffs(count: int, seed_value: int) -> MultiMesh:
	var rng := RandomNumberGenerator.new()
	rng.seed = seed_value
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_custom_data = true
	mm.mesh = QuadMesh.new()
	mm.instance_count = count
	for i in count:
		mm.set_instance_transform(i, Transform3D.IDENTITY)
		mm.set_instance_custom_data(i, Color(rng.randf(), rng.randf(), rng.randf(), (i + 0.5) / count))
	return mm
