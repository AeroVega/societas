# Land glyphs for the high views: hand-inked trees where forests really stand, peaks on the real
# ranges, dunes on the deserts, reeds on the wetlands, shrub and acacia on the dry grasslands,
# hills on the uplands and wave strokes on open water. Each glyph stands on a point of a fixed
# lattice over the planet (so a pan never moves a glyph and a zoom never reshuffles them) and is
# chosen from what the simulation says is there: the cell's biome, the detailed height of that
# point (map_samples), the tree density the 3D forests use, and the land the peoples use.
#
# Density follows the zoom. The lattice comes in steps of the square root of two; the two steps
# nearest the screen's idea of "one glyph every twenty-odd spacings across" are drawn, crossfading,
# so a glyph is always a similar size on the screen and the map stays as sparse as it was. Nodes near
# a river, a settlement's symbol or the coast's sea keep clear, so the rivers, symbols and routes still read.
# The glyphs fade away over the globe (far) and into the terrain's own trees and stones (close).
# The layout is built a few hundred points a frame, off to the side, and swapped in when whole.
# Drawn by map_glyph.gdshader; the atlas is made by tools/map_atlas.py.
class_name MapGlyphs
extends Node3D

enum G { CONIFER, BROADLEAF, PALM, PEAK, SNOW_PEAK, HILLS, DUNES, MARSH, SHRUB, ACACIA, WAVES, TUFTS }

const S0_KM := 2.0                  # the finest lattice spacing
const STEP := 1.4142135
const LEVELS := 12                  # up to 2 * 1.41^11 = about 87 km
const PER_SCREEN := 22.0            # lattice spacings across the screen's height at the target
const WINDOW := 1.15                # the built window's radius, in camera distances
const CHUNK := 650                  # nodes classified a frame
const MAX_NODES := 9000
const NEAR_RADII := Vector2(0.0075, 0.026)   # about 48 and 165 km on an Earth: the terrain's own trees take over inside
const FAR_DIST := Vector2(0.30, 0.62)        # the globe takes over (camera distance to the target)
const RESYNC_MS := 20000            # the biomes follow a changing climate: cell facts are read again this often

# A glyph's size as a multiple of the lattice spacing, its opacity and its halo.
const SIZE_MUL := [0.95, 1.0, 1.0, 1.15, 1.15, 0.85, 1.2, 0.95, 0.85, 1.05, 1.15, 0.85]
const OPACITY := [0.9, 0.9, 0.9, 0.88, 0.88, 0.7, 0.72, 0.88, 0.82, 0.88, 0.32, 0.65]
const HALO := [0.0, 0.0, 0.0, 0.35, 0.35, 0.2, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0]
const INK := [Vector3(0.06, 0.16, 0.09), Vector3(0.07, 0.17, 0.08), Vector3(0.10, 0.20, 0.08), Vector3(0.25, 0.17, 0.11),
	Vector3(0.25, 0.17, 0.11), Vector3(0.30, 0.22, 0.12), Vector3(0.50, 0.34, 0.16), Vector3(0.14, 0.26, 0.14),
	Vector3(0.20, 0.25, 0.10), Vector3(0.22, 0.18, 0.08), Vector3(0.80, 0.92, 0.98), Vector3(0.30, 0.32, 0.15)]
const LIT := [Vector3(0.20, 0.42, 0.22), Vector3(0.38, 0.58, 0.24), Vector3(0.52, 0.64, 0.22), Vector3(0.66, 0.57, 0.42),
	Vector3(0.95, 0.95, 0.93), Vector3(0.52, 0.50, 0.28), Vector3(0.95, 0.84, 0.58), Vector3(0.46, 0.62, 0.30),
	Vector3(0.58, 0.62, 0.28), Vector3(0.62, 0.62, 0.28), Vector3(0.9, 0.95, 1.0), Vector3(0.62, 0.64, 0.34)]
const SHADE := [Vector3(0.10, 0.26, 0.15), Vector3(0.20, 0.40, 0.15), Vector3(0.20, 0.46, 0.18), Vector3(0.42, 0.34, 0.27),
	Vector3(0.50, 0.45, 0.42), Vector3(0.36, 0.34, 0.18), Vector3(0.82, 0.66, 0.40), Vector3(0.28, 0.46, 0.22),
	Vector3(0.38, 0.46, 0.20), Vector3(0.40, 0.46, 0.20), Vector3(0.9, 0.95, 1.0), Vector3(0.45, 0.50, 0.25)]
# The 3D forests' own tree densities by biome (scenery_view.gd PLANTS), as a chance of a glyph.
const TREES := {4: 1.05, 8: 0.95, 9: 1.2, 13: 0.9, 14: 1.2}

var main: Node
var view: Node
var enabled := true
var _layers := {}                   # level -> {inst, mat, center, rho, count, idle}
var _planet_serial := -1
var _atlas: Texture2D
var _quad: ArrayMesh
var _lit_ms := 0
var _task_id := -1
var _task_serial := 0
var _task_meta := {}
var _task_box := [{}]
var builds := 0                      # layers built so far (the play-test driver reads it)


func setup(main_node: Node, society_view: Node) -> void:
	main = main_node
	view = society_view
	name = "MapGlyphs"
	_atlas = load("res://assets/art/map/land_glyphs.png")
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = PackedVector3Array([Vector3(-1, 0, -1), Vector3(1, 0, -1), Vector3(1, 0, 1),
		Vector3(-1, 0, -1), Vector3(1, 0, 1), Vector3(-1, 0, 1)])
	_quad = ArrayMesh.new()
	_quad.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)


func set_lighting(sun: Vector3, day_night: float, night_level: float) -> void:
	for l in _layers.values():
		var m: ShaderMaterial = l["mat"]
		m.set_shader_parameter("sun_dir", sun)
		m.set_shader_parameter("day_night", day_night)
		m.set_shader_parameter("night_level", night_level)
	_sun = [sun, day_night, night_level]


var _sun := [Vector3.RIGHT, 1.0, 0.03]


func _process(_delta: float) -> void:
	var rig = main.rig
	if rig == null or not enabled or not main.state.get("has_planet", false) or (Game.world_surface and main.globe.overlay == 0):
		visible = false
		return
	var d: float = rig.dist
	var far := 1.0 - smoothstep(FAR_DIST.x, FAR_DIST.y, d)
	if far <= 0.01 or d < NEAR_RADII.x * 1.2:
		visible = false
		return
	visible = true
	if int(main.state.get("planet_serial", 0)) != _planet_serial:
		_planet_serial = int(main.state.get("planet_serial", 0))
		_drop_all()
	var planet_km: float = view._planet_km()
	var tan_half := tan(deg_to_rad(rig.camera.fov) * 0.5)
	var ideal_km := 2.0 * d * planet_km * tan_half / PER_SCREEN
	var t := log(maxf(ideal_km, S0_KM) / S0_KM) / log(STEP)
	var lo := clampi(int(floor(t)), 0, LEVELS - 1)
	var mix_up := smoothstep(0.0, 1.0, t - float(lo)) if t < float(LEVELS - 1) else 0.0
	var want := {lo: 1.0 - mix_up}
	if mix_up > 0.0 and lo + 1 < LEVELS:
		want[lo + 1] = mix_up
	var exag: float = main.globe.exaggeration_now
	_poll_task()
	for level in want.keys():
		var l: Dictionary = _layers.get(level, {})
		var rho: float = clampf(WINDOW * d, 0.0004, 1.2)
		if l.is_empty() or (l["center"] as Vector3).angle_to(rig.target) > 0.28 * float(l["rho"]) or rho > float(l["rho"]) * 1.3:
			_request(level, rho, planet_km)
	for level in _layers.keys():
		var l: Dictionary = _layers[level]
		var w: float = float(want.get(level, 0.0)) * far
		var inst: MultiMeshInstance3D = l["inst"]
		inst.visible = w > 0.004
		var m: ShaderMaterial = l["mat"]
		m.set_shader_parameter("fade", w)
		m.set_shader_parameter("exaggeration", exag)
		if not want.has(level):
			l["idle"] = int(l.get("idle", 0)) + 1
			if int(l["idle"]) > 240:
				inst.queue_free()
				_layers.erase(level)
		else:
			l["idle"] = 0


func _drop_all() -> void:
	_cancel_task()
	for l in _layers.values():
		(l["inst"] as Node).queue_free()
	_layers.clear()


func _exit_tree() -> void:
	_cancel_task()


func _cancel_task() -> void:
	_task_serial += 1
	if _task_id >= 0:
		WorkerThreadPool.wait_for_task_completion(_task_id)
		_task_id = -1
	_task_meta = {}
	_task_box = [{}]


func _request(level: int, rho: float, planet_km: float) -> void:
	if _task_id >= 0:
		return
	var center: Vector3 = main.rig.target
	var serial := _task_serial
	var sim_ref: SimCore = main.sim
	var box := [{}]
	_task_box = box
	_task_meta = {"level": level, "center": center, "rho": rho, "serial": serial, "planet_km": planet_km}
	_task_id = WorkerThreadPool.add_task(func():
		box[0] = sim_ref.build_map_glyphs(level, center, rho, planet_km)
	, false, "map glyphs")


func _poll_task() -> void:
	if _task_id < 0 or not WorkerThreadPool.is_task_completed(_task_id):
		return
	WorkerThreadPool.wait_for_task_completion(_task_id)
	_task_id = -1
	var meta := _task_meta
	var res: Dictionary = _task_box[0] if not _task_box.is_empty() else {}
	_task_meta = {}
	_task_box = [{}]
	if int(meta.get("serial", -1)) != _task_serial or res.is_empty():
		return
	var level := int(meta["level"])
	var planet_km := float(meta["planet_km"])
	var n := int(res.get("count", 0))
	var buf: PackedFloat32Array = res.get("buffer", PackedFloat32Array())
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	mm.use_custom_data = true
	mm.mesh = _quad
	mm.instance_count = n
	if n > 0 and buf.size() == n * 20:
		mm.buffer = buf
	var l: Dictionary = _layers.get(level, {})
	if l.is_empty():
		var inst := MultiMeshInstance3D.new()
		inst.name = "Glyphs%d" % level
		inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
		var mat := _make_material(planet_km)
		inst.material_override = mat
		add_child(inst)
		l = {"inst": inst, "mat": mat}
		_layers[level] = l
	(l["inst"] as MultiMeshInstance3D).multimesh = mm
	l["center"] = meta["center"]
	l["rho"] = meta["rho"]
	l["count"] = n
	builds += 1


func _make_material(planet_km: float) -> ShaderMaterial:
	var mat := ShaderMaterial.new()
	mat.shader = load("res://assets/shaders/map_glyph.gdshader")
	mat.set_shader_parameter("glyph_atlas", _atlas)
	mat.set_shader_parameter("pal_ink", PackedVector3Array(INK))
	mat.set_shader_parameter("pal_lit", PackedVector3Array(LIT))
	mat.set_shader_parameter("pal_shade", PackedVector3Array(SHADE))
	var opacity := PackedVector2Array()
	for i in OPACITY.size():
		opacity.append(Vector2(float(OPACITY[i]), float(HALO[i])))
	mat.set_shader_parameter("pal_opacity", opacity)
	mat.set_shader_parameter("radius_m", planet_km * 1000.0)
	mat.set_shader_parameter("near_radii", NEAR_RADII)
	mat.set_shader_parameter("sun_dir", _sun[0])
	mat.set_shader_parameter("day_night", _sun[1])
	mat.set_shader_parameter("night_level", _sun[2])
	return mat


# The tangent plane at a point (north up the screen, as RegionView.frame_at makes it), for distances in km.
class RegionViewFrame extends RefCounted:
	var up: Vector3
	var north: Vector3
	var east: Vector3

	func _init(at: Vector3) -> void:
		var f := RegionView.frame_at(at)
		up = f[0]
		north = f[1]
		east = f[2]

	func to_km(dir: Vector3, planet_km: float) -> Vector2:
		return Vector2(dir.dot(east), dir.dot(north)) * planet_km


func layer_counts() -> Array:
	var out := []
	for level in _layers.keys():
		out.append([level, _layers[level]["count"], (_layers[level]["inst"] as Node3D).visible])
	return out
