# Sprint 11: trade on the map. Everything drawn here comes from the
# snapshot's routes (society.routes): goods carried from one village to
# another along the trade network, by land, river and sea.
#
# - One line for each pair of villages that trade, coloured by the good it
#   carries most, wider for more; over the sea it turns pale blue.
# - Boats on a sea crossing: their number follows what the crossing carried
#   in its last full year. They stand for traffic, not crews or cargoes.
# - Dots in the good's colour move along a land route, from giver to taker.
# - A way open with nothing carried in a year is a thin, faint line (quiet). A
#   crossing closed by storms, or a route closed by war, stays a while as a
#   broken one, unless the two places trade by another way now. (Peoples who
#   have only met are joined by dots: SocietyView's contacts.)
# - The pointer on a line: the goods and how much arrives, the days by land
#   and by sea, and why it closed if it did. On a village (society_view):
#   what it makes, and what it gets and gives by trade.
# Regional and close-up views only; from orbit the planet's own detail.
class_name TradeView
extends Node3D

const GOOD_COLOURS := [Color(0.97, 0.80, 0.36), Color(0.80, 0.56, 0.38), Color(0.56, 0.80, 0.96), Color(0.78, 0.76, 0.86),
	Color(0.47, 0.72, 0.36), Color(0.78, 0.92, 0.46), Color("bc7751"), Color("a04b32"), Color("efe8c9"),
	Color("7586a2"), Color("c6d6ec"), Color("ffc451"), Color("494546"), Color("e8dc43"), Color("f2ead8"), Color(0.7, 0.7, 0.7),
	Color("adb6bf"), Color("4a3d5c"), Color("4c688a"), Color("8fd6c4"), Color("c9713f")]
const SEA := Color(0.80, 0.92, 1.0)
const SICK_RETURN := 20  # sim living.h kSickReturn: years after which a sickness that died out can strike again
const CLOSED := Color(0.75, 0.70, 0.66)
const SHOWN_CLOSED_YEARS := 10.0
# How a way between two places stands (sim RouteStory::Status), and how its line is drawn.
const STATUS := ["Active", "Quiet", "Closed", "No trade"]
const STATUS_WORDS := ["goods came in the last year", "open, but nothing has come in a year", "no goods can go", "no goods have gone between them"]
const BOAT_BANDS := [780.0, 1800.0, 45.0, 120.0, 140.0]
const SKIFF_BANDS := [660.0, 1200.0, 40.0, 90.0, 100.0]
const LANDING_BANDS := [540.0, 1400.0, 35.0, 100.0, 110.0]
const WAGON_BANDS := [660.0, 760.0, 40.0, 55.0, 45.0]
enum TravelMode { LAND, RIVER, SEA }

const TRADE_LINE_CHUNKS := 384
const TRADE_UPLOAD_US := 1500      # per-frame budget for sliced trade chunk & dock uploads when running

var main: Node
var view: Node            # the society view (its zoom band, ground placing and screen helpers)
var _lines: MeshInstance3D
var _line_chunks: Dictionary = {}  # chunk_id -> MeshInstance3D (created lazily on demand)
var _chunk_hashes := PackedInt64Array()
var _pending_line_chunks: Array = []
var _pending_docks := false
var _pending_cargo := false
var _boats: MultiMeshInstance3D
var _boats_lod1: MultiMeshInstance3D
var _wakes: MultiMeshInstance3D   # sprint 13: the foam a moving trade boat leaves
var _skiffs: MultiMeshInstance3D
var _skiffs_lod1: MultiMeshInstance3D
var _skiff_wakes: MultiMeshInstance3D
var _river_landings: MultiMeshInstance3D
var _river_landings_lod1: MultiMeshInstance3D
var _river_transfers: MultiMeshInstance3D
var _river_transfers_lod1: MultiMeshInstance3D
var _passage_key := 0
var _wagons: MultiMeshInstance3D  # trade wagons along open land roads (LOD0)
var _wagons_lod1: MultiMeshInstance3D
# Capabilities You Can See: where the villages at both ends do not cart their loads (the wheel),
# goods go by pack train (a travois), never on a wheeled wagon.
var _packs: MultiMeshInstance3D
var _packs_lod1: MultiMeshInstance3D
var _packs_bounds := AABB()
var _walkers: MultiMeshInstance3D  # the people who go with them, seen from close by
var _packs_sent := false  # set_trade_pack_meshes waits for the sim
var drive := -1.0                 # sprint 13 captures: the boats' step a frame while paused (-1: follow time)
var _dots: MultiMeshInstance3D
var _dots_mat: StandardMaterial3D
var _key := ""
var _lines_band := -1
var _lines_hash := 0
var _ranges_key := ""
var _pair_count := 0
var _phase := 0.0
var _sync_ms := 0
var _task := -1                  # the fetch on a worker thread (WorkerThreadPool), or -1
var _task_out: Dictionary = {}   # what it made: written by the task only, read once it is in
var _fetch_serial := 0           # forget_layout and clear drop a fetch that is out
var _ms := 0
var _move_ms := 0
var _move_serial := 0
var _last_move_phase := -1.0
var _last_move_cam := Vector3.ZERO
var _last_move_forward := Vector3.ZERO
var _last_move_serial := -1
var _last_move_rk := ""
var _last_move_dots := false
var _hull0: Mesh
var _sea_hull_bounds: AABB
var _skiff_bounds: AABB
var _wagon_bounds: AABB


var _lines_mat: ShaderMaterial
var _asked_again := false         # a sync came while a fetch was out
const WAY_FORMS_S := 10.0         # a new way settles into the others over this (trade_line.gdshader)
var _forming_until := 0.0


static func line_material(priority: int) -> ShaderMaterial:
	var mat := ShaderMaterial.new()
	mat.shader = preload("res://assets/shaders/trade_line.gdshader")
	mat.render_priority = priority
	return mat


# A route lit up: its path as one bright line (the strips the shader reads, as sim_trade.cpp lays them).
static func lit_line(path: PackedVector3Array, colour: Color, lift: float) -> ArrayMesh:
	var verts := PackedVector3Array()
	var sides := PackedVector3Array()
	var uvs := PackedVector2Array()
	var styles := PackedVector2Array()
	var cols := PackedColorArray()
	var indices := PackedInt32Array()
	for i in path.size() - 1:
		var a := path[i] * (1.0 + lift)
		var b := path[i + 1] * (1.0 + lift)
		var side := a.cross(b - a).normalized()
		var base := verts.size()
		for k in 4:
			verts.append(a if k < 2 else b)
			sides.append(side)
			uvs.append(Vector2(0.0, -1e-4 if k % 2 == 0 else 1e-4))
			styles.append(Vector2(3.0, 0.0))
			cols.append(colour)
		indices.append_array(PackedInt32Array([base, base + 1, base + 2, base + 1, base + 3, base + 2]))
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_NORMAL] = sides
	arrays[Mesh.ARRAY_TEX_UV] = uvs
	arrays[Mesh.ARRAY_TEX_UV2] = styles
	arrays[Mesh.ARRAY_COLOR] = cols
	arrays[Mesh.ARRAY_INDEX] = indices
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


# One Continuous Zoom: the routes' lines fade in as the camera comes down past the close detail's edge.
func set_fade(amount: float) -> void:
	if _lines_mat:
		_lines_mat.set_shader_parameter("fade", amount)


func set_lighting(sun: Vector3, day_night: float) -> void:
	if _lines_mat:
		_lines_mat.set_shader_parameter("sun_dir", sun)
		_lines_mat.set_shader_parameter("day_night", day_night)
	if _dots_mat:
		var day := smoothstep(-0.1, 0.16, (main.rig.target as Vector3).normalized().dot(sun))
		_dots_mat.albedo_color = Color.WHITE * lerpf(1.0, lerpf(0.3, 1.0, day), day_night)


func setup(main_node: Node, society_view: Node) -> void:
	main = main_node
	view = society_view
	name = "Trade"
	_lines = MeshInstance3D.new()
	_lines.name = "TradeRoutes"
	var mat := line_material(2)  # after the peoples' land tint
	_lines.material_override = mat
	_lines_mat = mat
	_lines.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_lines.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(_lines)
	_chunk_hashes.resize(TRADE_LINE_CHUNKS)
	_chunk_hashes.fill(0)
	_line_chunks.clear()
	_boats = _multimesh("Boats", _boat_mesh())
	_boats_lod1 = _multimesh("BoatsLOD1", _boat_mesh())
	var hull0: Mesh = SceneryAssets.mesh("boats/sailing/LOD0")
	var hull1: Mesh = SceneryAssets.mesh("boats/sailing/LOD1")
	_hull0 = hull0
	if hull0 != null:
		var bmm := _boats.multimesh
		bmm.instance_count = 0
		bmm.use_colors = false
		bmm.use_custom_data = true
		bmm.mesh = hull0
		_boats.material_override = SceneryAssets.material(main, 5)
		if hull1 != null:
			var bmm1 := _boats_lod1.multimesh
			bmm1.instance_count = 0
			bmm1.use_colors = false
			bmm1.use_custom_data = true
			bmm1.mesh = hull1
			_boats_lod1.material_override = SceneryAssets.material(main, 5)
	_sea_hull_bounds = AssetClearance.lod_bounds(_boats, _boats_lod1) if hull1 != null or hull0 == null else hull0.get_aabb()
	_wakes = _multimesh("Wakes", _wake_mesh())
	_wakes.multimesh.use_colors = false
	_skiffs = _river_instances("RiverSkiffs", "skiff", 0)
	_skiffs_lod1 = _river_instances("RiverSkiffsLOD1", "skiff", 1)
	_skiff_bounds = AssetClearance.lod_bounds(_skiffs, _skiffs_lod1)
	_river_landings = _river_instances("RiverLandings", "landing", 0)
	_river_landings_lod1 = _river_instances("RiverLandingsLOD1", "landing", 1)
	_river_transfers = _river_instances("RiverTransfers", "transfer", 0)
	_river_transfers_lod1 = _river_instances("RiverTransfersLOD1", "transfer", 1)
	_skiff_wakes = _multimesh("SkiffWakes", _wake_mesh())
	_skiff_wakes.multimesh.use_colors = false
	var dot := SphereMesh.new()
	dot.radius = 1.0
	dot.height = 2.0
	dot.radial_segments = 8
	dot.rings = 4
	var dmat := StandardMaterial3D.new()
	dmat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	dmat.vertex_color_use_as_albedo = true
	dot.material = dmat
	_dots_mat = dmat
	_dots = _multimesh("GoodsTraffic", dot)
	_wagons = _multimesh("TradeWagons", _boat_mesh())
	_wagons_lod1 = _multimesh("TradeWagonsLOD1", _boat_mesh())
	var wagon0: Mesh = SceneryAssets.mesh("vehicles/wagon/LOD0")
	var wagon1: Mesh = SceneryAssets.mesh("vehicles/wagon/LOD1")
	if wagon0 != null:
		var wmm := _wagons.multimesh
		wmm.instance_count = 0
		wmm.use_colors = false
		wmm.use_custom_data = true
		wmm.mesh = wagon0
		_wagons.material_override = SceneryAssets.material(main, 5)
		var wmm1 := _wagons_lod1.multimesh
		wmm1.instance_count = 0
		wmm1.use_colors = false
		wmm1.use_custom_data = true
		wmm1.mesh = wagon1 if wagon1 != null else wagon0
		_wagons_lod1.material_override = SceneryAssets.material(main, 5)
	else:
		_wagons.multimesh.instance_count = 0
		_wagons_lod1.multimesh.instance_count = 0
	_wagon_bounds = AssetClearance.lod_bounds(_wagons, _wagons_lod1)
	var pack0: Mesh = SceneryAssets.mesh("vehicles/travois/LOD0")
	if pack0 != null:
		var pack1: Mesh = SceneryAssets.mesh("vehicles/travois/LOD1")
		_packs = _multimesh("TradePacks", pack0)
		_packs_lod1 = _multimesh("TradePacksLOD1", pack1 if pack1 != null else pack0)
		for node in [_packs, _packs_lod1]:
			node.multimesh.instance_count = 0
			node.multimesh.use_colors = false
			node.multimesh.use_custom_data = true
			node.material_override = SceneryAssets.material(main, 5)
		_packs_bounds = AssetClearance.lod_bounds(_packs, _packs_lod1)
		_walkers = _multimesh("TradeWalkers", SceneryAssets.mesh("people/porter_local/LOD0"))
		_walkers.multimesh.use_colors = false
		_walkers.multimesh.use_custom_data = true
		_walkers.material_override = SceneryAssets.material(main, 5)
	_set_ranges()


func _multimesh(node_name: String, mesh: Mesh) -> MultiMeshInstance3D:
	var inst := MultiMeshInstance3D.new()
	inst.name = node_name
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	mm.mesh = mesh
	inst.multimesh = mm
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(inst)
	return inst


func _river_instances(node_name: String, variant: String, lod := 0) -> MultiMeshInstance3D:
	var m := SceneryAssets.mesh("river_craft/%s/LOD%d" % [variant, lod])
	if m == null:
		m = SceneryAssets.mesh("river_craft/%s/LOD0" % variant)
	var inst := _multimesh(node_name, m)
	inst.multimesh.use_colors = false
	inst.multimesh.use_custom_data = true
	inst.material_override = SceneryAssets.material(main, 5)
	return inst


func apply_quality() -> void:
	_move_serial += 1
	_last_move_phase = -1.0
	_set_ranges()


func _set_ranges() -> void:
	var pkm := float(view._planet_km()) if view else 6371.0
	var rs := GraphicsQuality.range_scale()
	_ranges_key = "%.1f|%.2f" % [pkm, rs]
	for pair in [
		[_boats, _boats_lod1, BOAT_BANDS],
		[_skiffs, _skiffs_lod1, SKIFF_BANDS],
		[_river_landings, _river_landings_lod1, LANDING_BANDS],
		[_river_transfers, _river_transfers_lod1, LANDING_BANDS],
		[_wagons, _wagons_lod1, WAGON_BANDS],
		[_packs, _packs_lod1, WAGON_BANDS],
	]:
		var n0: MultiMeshInstance3D = pair[0]
		var n1: MultiMeshInstance3D = pair[1]
		var b: Array = pair[2]
		var d0 := float(b[0]) * rs
		var d1 := float(b[1]) * rs
		var b0 := float(b[2]) * rs
		var b1 := float(b[3]) * rs
		var fo := float(b[4]) * rs
		if n0 != null:
			n0.set_instance_shader_parameter("lod_near", 0.0)
			n0.set_instance_shader_parameter("lod_far", d0 / pkm)
			n0.set_instance_shader_parameter("foliage_blend", Vector2(0.0, b0) / pkm)
			n0.set_instance_shader_parameter("fade_out", 0.0)
		if n1 != null:
			n1.set_instance_shader_parameter("lod_near", d0 / pkm)
			n1.set_instance_shader_parameter("lod_far", d1 / pkm)
			n1.set_instance_shader_parameter("foliage_blend", Vector2(b0, b1) / pkm)
			n1.set_instance_shader_parameter("fade_out", fo / pkm)


# A small boat: a hull and a sail, about a unit long (along -Z), standing up along +Y.
func _boat_mesh() -> ArrayMesh:
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var hull := Color(0.42, 0.28, 0.18)
	var sail := Color(0.98, 0.95, 0.86)
	var bow := Vector3(0, 0.05, -0.55)
	var stern := Vector3(0, 0.05, 0.45)
	var port := Vector3(-0.16, 0.1, 0.0)
	var star := Vector3(0.16, 0.1, 0.0)
	var keel := Vector3(0, -0.06, 0.0)
	for tri in [[bow, port, keel], [bow, keel, star], [stern, keel, port], [stern, star, keel], [bow, star, port], [stern, port, star]]:
		for v in tri:
			verts.append(v)
			cols.append(hull)
	var mast_base := Vector3(0, 0.1, -0.05)
	for tri in [[mast_base, Vector3(0, 0.75, -0.05), Vector3(0, 0.12, 0.38)]]:
		for v in tri:
			verts.append(v)
			cols.append(sail)
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.vertex_color_is_srgb = true
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mesh.surface_set_material(0, mat)
	return mesh


# Sprint 13: a boat's wake, a pale V spreading behind the stern on the water, in the
# old boat's unit (a unit long, bow along -Z); faint at its far end.
func _wake_mesh() -> ArrayMesh:
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var foam := Color(0.92, 0.96, 1.0, 0.75)
	var fade := Color(0.92, 0.96, 1.0, 0.0)
	for side in [-1.0, 1.0]:
		var a := Vector3(side * 0.10, 0.02, 0.30)
		var b := Vector3(side * 0.16, 0.02, 0.36)
		var c := Vector3(side * 0.62, 0.02, 1.70)
		var d := Vector3(side * 0.48, 0.02, 1.70)
		for v in [[a, b, c], [a, c, d]]:
			for k in 3:
				verts.append(v[k])
				cols.append(foam if (v[k] == a or v[k] == b) else fade)
	# The churned water right behind the stern.
	for v in [Vector3(-0.1, 0.02, 0.3), Vector3(0.1, 0.02, 0.3), Vector3(0.0, 0.02, 0.9)]:
		verts.append(v)
		cols.append(foam if v.z < 0.5 else fade)
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.vertex_color_is_srgb = true
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.render_priority = 3
	mesh.surface_set_material(0, mat)
	return mesh


func clear() -> void:
	_key = ""
	_fetch_serial += 1
	_lines_band = -1
	_move_serial += 1
	_last_move_phase = -1.0
	_pair_count = 0
	if _task >= 0:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
		_task_out = {}
		_asked_again = false
	if main != null and main.sim != null:
		main.sim.clear_trade_view()
		_packs_sent = false  # it lets go of their meshes too
	_clear_line_chunks()
	_pending_docks = false
	_pending_cargo = false
	_boats.multimesh.instance_count = 0
	_boats_lod1.multimesh.instance_count = 0
	_wakes.multimesh.instance_count = 0
	_dots.multimesh.instance_count = 0
	for node in [_skiffs, _skiffs_lod1, _skiff_wakes, _river_landings, _river_landings_lod1, _river_transfers, _river_transfers_lod1]:
		node.multimesh.instance_count = 0
		node.visible = false
	_boats.visible = false
	_boats_lod1.visible = false
	_wakes.visible = false
	_dots.visible = false
	if _wagons != null:
		_wagons.multimesh.instance_count = 0
		_wagons.visible = false
	if _wagons_lod1 != null:
		_wagons_lod1.multimesh.instance_count = 0
		_wagons_lod1.visible = false
	for node in [_packs, _packs_lod1, _walkers]:
		if node != null:
			node.multimesh.instance_count = 0
			node.visible = false


func set_routes_visible(show: bool) -> void:
	_lines.visible = show
	_dots.visible = show and _dots.multimesh.instance_count > 0


func _clear_line_chunks() -> void:
	_pending_line_chunks.clear()
	_chunk_hashes.fill(0)
	_lines.mesh = null
	for ch in _line_chunks.values():
		(ch as MeshInstance3D).mesh = null
		(ch as MeshInstance3D).visible = false


func forget_layout() -> void:
	_key = ""
	_fetch_serial += 1
	_lines_band = -1
	_lines_hash = 0
	_pending_line_chunks.clear()
	_chunk_hashes.fill(0)
	_pending_docks = false
	_pending_cargo = false
	_move_serial += 1


func sync(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var band: int = view.zoom_band()
	var close := band != 2
	var now_years: float = state.get("era_years", 0.0)  # sprint 12: society times count from the emergence
	if close:
		_check_river_passage()
	var base_layout := "%s|%.3f|%d|%d|%d|" % [str(close), view._exaggeration(), so.get("land_serial", 0),
		so.get("river_moves_made", 0), state.get("grid_generation", 0)]
	var settled_rev: int = main.region_view.terrain_revision if (close and main.region_view.is_settled()) else 0
	var layout := "%s%d|" % [base_layout, settled_rev]
	var key := layout + str(so.get("routes_key", 0))
	if key == _key:
		if band != _lines_band:
			_lines_band = band
			if state.get("paused", false):
				_rebuild_lines(band, view._planet_km())
			elif _task < 0:
				_key = ""
		return
	# Traffic and overlays refresh at most once every three seconds while
	# time runs. Blocked skiffs stop immediately and edits refresh the layout.
	if not state.get("paused", false) and _key.begins_with(base_layout):
		var dt := Time.get_ticks_msec() - _sync_ms
		if _key.begins_with(layout) and dt < 3000:
			return
		if dt < 1500:
			return
	if _task >= 0:
		_asked_again = true  # one fetch at a time: this one waits until it is in
		return
	var same_land := _key.begins_with(base_layout)
	_sync_ms = Time.get_ticks_msec()
	_key = key
	_lines_band = band
	if not close:
		_fetch_serial += 1  # a fetch still out is for the close view: it is dropped
		main.sim.clear_trade_view()
		_packs_sent = false  # it lets go of their meshes too
		_pair_count = 0
		_clear_line_chunks()
		_pending_docks = false
		_pending_cargo = false
		for node in [_river_landings, _river_landings_lod1, _river_transfers, _river_transfers_lod1]:
			if node != null:
				node.multimesh.instance_count = 0
				node.visible = false
		return
	var known: Array = view._known()
	var planet_km: float = view._planet_km()
	var exaggeration: float = view._exaggeration()
	var job := {"now": now_years, "known": known, "planet_km": planet_km, "exaggeration": exaggeration,
		"lift": 20.0 * exaggeration / (planet_km * 1000.0), "band": band,
		"land_serial": int(so.get("land_serial", 0)), "grid_generation": int(state.get("grid_generation", 0)),
		"serial": _fetch_serial, "prev_hashes": _chunk_hashes.duplicate()}
	# While paused an edit or a new view shows at once. Two things must not hold up the frame, and come some frames
	# later: ways that changed on the same land, where an event stops time, and roads to lay past new rivers.
	if state.get("paused", false) and not same_land and main.sim.roads_laid():
		_apply_fetch(_fetch(job), true)
	else:
		_task = WorkerThreadPool.add_task(func(): _task_out = _fetch(job), false, "trade routes")


# Runs C++ snapshot/geometry prep on the worker thread; ArrayMesh is built on the main thread.
func _fetch(job: Dictionary) -> Dictionary:
	var out: Dictionary = main.sim.prepare_trade_view(job["now"], SHOWN_CLOSED_YEARS,
		job["known"][0], job["known"][1], job["exaggeration"], job["lift"],
		true, job["band"], job["land_serial"], job["grid_generation"], job["prev_hashes"])
	out["serial"] = job["serial"]
	return out


func _apply_chunk_entry(entry: Array) -> void:
	var ci: int = int(entry[0])
	if ci < 0 or ci >= TRADE_LINE_CHUNKS:
		return
	var chash: int = int(entry[1])
	var arrays: Array = entry[2]
	var box: AABB = entry[3]
	_chunk_hashes[ci] = chash
	if arrays.is_empty():
		if _line_chunks.has(ci):
			var old_node: MeshInstance3D = _line_chunks[ci]
			old_node.mesh = null
			old_node.visible = false
	else:
		var node: MeshInstance3D = _line_chunks.get(ci)
		if node == null:
			node = MeshInstance3D.new()
			node.name = "TradeRoutes_%d" % ci
			node.material_override = _lines_mat
			node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			_lines.add_child(node)
			_line_chunks[ci] = node
		var mesh := ArrayMesh.new()
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
		node.mesh = mesh
		node.custom_aabb = box
		node.visible = true


func _sync_river_visibility() -> void:
	for node in [_river_landings, _river_landings_lod1, _river_transfers, _river_transfers_lod1]:
		if node != null:
			node.visible = _pair_count > 0 and node.multimesh.instance_count > 0


# `whole`: every part of it in this frame, or the lines first and the rest over the next ones.
func _apply_fetch(out: Dictionary, whole := false) -> void:
	_forming_until = Time.get_ticks_msec() / 1000.0 + WAY_FORMS_S
	if int(out.get("serial", -1)) != _fetch_serial:
		_key = ""  # placed for a layout since forgotten: fetch again
		return
	var paused: bool = bool(main.state.get("paused", false))
	var step_mask := 7 if whole else 1
	var cinfo: Dictionary = main.sim.commit_trade_view_step(
		_river_landings.multimesh, _river_landings_lod1.multimesh,
		_river_transfers.multimesh, _river_transfers_lod1.multimesh, step_mask)
	_pair_count = int(cinfo.get("pair_count", 0))
	_pending_docks = bool(cinfo.get("docks_dirty", false))
	_pending_cargo = bool(cinfo.get("cargo_dirty", false))
	if whole or _pair_count == 0:
		_sync_river_visibility()
	_move_serial += 1
	if _pair_count == 0:
		_clear_line_chunks()
		return
	var band: int = view.zoom_band()
	if band != int(out.get("band", -1)) and not paused:
		# Avoid a synchronous main-thread rebuild when the camera crossed a zoom band during the worker fetch:
		# install whatever the worker already built and let the next sync refresh asynchronously.
		_lines_band = int(out.get("band", band))
		var lc_old: Dictionary = out.get("line_chunks", {})
		_pending_line_chunks = lc_old.get("dirty", [])
		_key = ""
		return
	_lines_band = band
	var lc: Dictionary = out.get("line_chunks", {}) if band == int(out.get("band", -1)) \
		else main.sim.build_trade_line_chunks(band, view._planet_km(), _chunk_hashes)
	var dirty: Array = lc.get("dirty", [])
	if whole:
		_pending_line_chunks.clear()
		for entry in dirty:
			_apply_chunk_entry(entry)
	else:
		_pending_line_chunks = dirty


func _drain_uploads() -> void:
	var t0 := Time.get_ticks_usec()
	if _pending_docks:
		_pending_docks = false
		main.sim.commit_trade_view_step(
			_river_landings.multimesh, _river_landings_lod1.multimesh,
			_river_transfers.multimesh, _river_transfers_lod1.multimesh, 2)
		_sync_river_visibility()
		if Time.get_ticks_usec() - t0 >= TRADE_UPLOAD_US:
			return
	if _pending_cargo:
		_pending_cargo = false
		main.sim.commit_trade_view_step(
			_river_landings.multimesh, _river_landings_lod1.multimesh,
			_river_transfers.multimesh, _river_transfers_lod1.multimesh, 4)
		_sync_river_visibility()
		if Time.get_ticks_usec() - t0 >= TRADE_UPLOAD_US:
			return
	while not _pending_line_chunks.is_empty():
		var entry: Array = _pending_line_chunks.pop_front()
		_apply_chunk_entry(entry)
		if Time.get_ticks_usec() - t0 >= TRADE_UPLOAD_US:
			return


func _rebuild_lines(band: int, planet_km: float) -> void:
	var lc: Dictionary = main.sim.build_trade_line_chunks(band, planet_km, _chunk_hashes)
	var dirty: Array = lc.get("dirty", [])
	if bool(main.state.get("paused", false)):
		_pending_line_chunks.clear()
		for entry in dirty:
			_apply_chunk_entry(entry)
	else:
		_pending_line_chunks = dirty


func _check_river_passage() -> void:
	var passage_key: int = view.river_passage_key
	if passage_key == _passage_key:
		return
	_passage_key = passage_key
	if main.sim.sync_river_passages_from_snapshot():
		_move_serial += 1
		if _river_transfers != null:
			_river_transfers.visible = false
		if _river_transfers_lod1 != null:
			_river_transfers_lod1.visible = false


# How many boats (or dots) a pair's traffic shows: none when it carried nothing.
static func traffic_count(amount: float, most: int) -> int:
	if amount < 1.0:
		return 0
	return clampi(int(round(log(1.0 + amount) / log(10.0) * 1.5)) - 1, 1, most)


func _exit_tree() -> void:
	if _task >= 0:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1


func _process(delta: float) -> void:
	var t0 := Time.get_ticks_usec()
	if _task >= 0 and WorkerThreadPool.is_task_completed(_task):
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
		var out := _task_out
		_task_out = {}
		_apply_fetch(out)
		if _asked_again:  # no snapshot comes to ask while time stands still
			_asked_again = false
			if view.visible:
				sync(main.state)
		t0 = main._prof("trade_apply", t0)
	if _pending_docks or _pending_cargo or not _pending_line_chunks.is_empty():
		_drain_uploads()
		t0 = main._prof("trade_apply", t0)
	_move(delta)
	# The lines need the clock only while a new way is forming.
	var now := Time.get_ticks_msec() / 1000.0
	if now < _forming_until + 0.5:
		# (Stopped, a new way is shown whole.)
		_lines_mat.set_shader_parameter("now_s", minf(now, _forming_until) if main.motion_running() else _forming_until)
	main._prof("trade_frame", t0)


func _move(delta: float) -> void:
	if not view.visible or _pair_count == 0 or view.zoom_band() == 2:
		_last_move_phase = -1.0
		for node in [_boats, _boats_lod1, _wakes, _dots, _skiffs, _skiffs_lod1, _skiff_wakes, _wagons, _wagons_lod1, _packs, _packs_lod1, _walkers]:
			if node != null:
				node.multimesh.instance_count = 0
				node.visible = false
		return
	var running: bool = main.motion_running()
	if drive >= 0.0:
		_phase += drive  # a capture steps the boats a fixed amount a frame (sprint 13)
	elif running and not UiMotion.reduced():
		# Human pace: boats cross in about half a minute whatever the speed.
		_phase += minf(delta, 0.1) * 0.035
	var planet_km: float = view._planet_km()
	var rs := GraphicsQuality.range_scale()
	var rk := "%.1f|%.2f" % [planet_km, rs]
	if rk != _ranges_key:
		_set_ranges()
	var cam: Camera3D = main.rig.camera
	var cp: Vector3 = main.rig.eye() if cam != null else Vector3.ZERO
	var forward_axis := cam.global_basis.z if cam != null else Vector3.ZERO
	var show_dots := _lines.visible
	var cam_still := cp.distance_to(_last_move_cam) * planet_km < 18.0 * rs \
			and forward_axis.dot(_last_move_forward) > CameraCull.TURN_DOT
	var state_same := _last_move_serial == _move_serial and _last_move_rk == rk and _last_move_dots == show_dots
	if not running and drive < 0.0 and _last_move_phase == _phase and state_same and cam_still:
		return
	var now_ms := Time.get_ticks_msec()
	var cam_near_still := cp.distance_to(_last_move_cam) * planet_km < 90.0 * rs \
			and forward_axis.dot(_last_move_forward) > 0.965
	if running and drive < 0.0 and _last_move_phase >= 0.0 and state_same and cam_near_still and now_ms - _move_ms < 50:
		return
	_move_ms = now_ms
	_last_move_phase = _phase
	_last_move_cam = cp
	_last_move_forward = forward_axis
	_last_move_serial = _move_serial
	_last_move_rk = rk
	_last_move_dots = show_dots
	var planes: Array[Plane] = main.rig.frustum() if cam != null else []
	var sea_r: float = 1.0 + float(main.state.get("params", {}).get("ocean_level_m", 0.0)) * view._exaggeration() / (planet_km * 1000.0)
	var known: Array = view._known()
	if _packs != null and not _packs_sent:
		# The sim is made after this view's setup: hand it the pack trains' meshes on first use.
		main.sim.set_trade_pack_meshes(_packs.multimesh, _packs_lod1.multimesh, _packs_bounds, _walkers.multimesh)
		_packs_sent = true
	# The movers are drawn about the floating origin (exact in float32), where they move smoothly.
	var anchor: Vector3 = main.rig.world_origin
	var counts: PackedInt32Array = main.sim.step_trade_traffic(
		_phase, planet_km, rs, sea_r, view._exaggeration(), known[0], known[1], view.zoom_band() == 0,
		show_dots, _hull0 != null, _sea_hull_bounds, _wagon_bounds, _skiff_bounds,
		cp, planes, CameraCull.TURN_MARGIN,
		_boats.multimesh, _boats_lod1.multimesh, _wakes.multimesh, _dots.multimesh,
		_wagons.multimesh if _wagons != null else null,
		_wagons_lod1.multimesh if _wagons_lod1 != null else null,
		_skiffs.multimesh, _skiffs_lod1.multimesh, _skiff_wakes.multimesh, anchor)
	for node in [_boats, _boats_lod1, _wakes, _dots, _wagons, _wagons_lod1, _skiffs, _skiffs_lod1, _skiff_wakes, _packs, _packs_lod1, _walkers]:
		if node != null:
			(node as Node3D).position = anchor
	_boats.visible = counts[0] > 0
	_boats_lod1.visible = counts[1] > 0
	_wakes.visible = counts[2] > 0
	_dots.visible = show_dots and counts[3] > 0
	if _wagons != null:
		_wagons.visible = counts[4] > 0
	if _wagons_lod1 != null:
		_wagons_lod1.visible = counts[5] > 0
	_skiffs.visible = counts[6] > 0
	_skiffs_lod1.visible = counts[7] > 0
	_skiff_wakes.visible = counts[8] > 0
	if _packs != null:
		_packs.visible = counts.size() > 9 and counts[9] > 0
		_packs_lod1.visible = counts.size() > 10 and counts[10] > 0
		_walkers.visible = counts.size() > 11 and counts[11] > 0


# --- The pointer ----------------------------------------------------------------------------

func hover_info(screen: Vector2, cam: Camera3D, so: Dictionary) -> Dictionary:
	if cam == null or _pair_count == 0:
		return {}
	var ray := SocietyView.pointer_ray(cam, screen)
	var ray_o: Vector3 = (ray[0] as Vector3) + main.rig.world_origin if not ray.is_empty() else Vector3.ZERO
	var ray_d: Vector3 = ray[1] if not ray.is_empty() else Vector3.FORWARD
	var ray_ang: float = 7.0 * float(ray[2]) * 1.01 + 1e-5 if not ray.is_empty() else 0.0
	var p: Dictionary = main.sim.hover_trade_route(screen, main.rig.view_transform(), cam.get_camera_projection(),
		cam.get_viewport().get_visible_rect().size, cam.near, 7.0, ray_o, ray_d, ray_ang)
	if not p.get("hit", false):
		return {}
	var groups := {}
	if so.has("groups"):
		for g in so["groups"]:
			groups[int(g["id"])] = g
	else:
		var need_ids := {int(p["a"]): true, int(p["b"]): true}
		for r in p.get("routes", []):
			need_ids[int(r["to"])] = true
		for gid in need_ids:
			var gd: Dictionary = main.sim.get_group(gid)
			if not gd.is_empty():
				groups[gid] = gd
	var tip := route_info(p, groups, so)
	# Sandbox and Chronicles: the pinned route opens from both ends (Part2Hud.pin_route).
	tip["pair_a"] = int(p["a"])
	tip["pair_b"] = int(p["b"])
	if main.ui:   # the towns, as the page a click opens names them
		tip["title"] = "%s and %s" % [main.ui.shell.group_name(tip["pair_a"]), main.ui.shell.group_name(tip["pair_b"])]
	tip["pair_points"] = p.get("points", PackedVector3Array())
	if so.get("trade_lens", false):
		var manifests: Array[Dictionary] = []
		for r in p.get("routes", []):
			var cargo: Dictionary = main.sim.get_trade_manifest(r.id)
			if not cargo.is_empty():
				cargo["good"] = r.good
				manifests.append(cargo)
		manifests.sort_custom(func(x, y): return x.years > y.years)
		if not manifests.is_empty():
			var cargo := manifests[0]
			var goods: PackedStringArray = so.goods
			tip.lines.append("Last %s cargo · year %d" % [goods[cargo.good], Game.part2_year(cargo.years)])
			tip.lines.append(" → ".join(cargo.stops))
			tip.lines.append("%.1f sent · %.1f arrived · %.1f lost" % [
				cargo.sent, cargo.arrived, maxf(0.0, cargo.sent - cargo.arrived)])
		else:
			tip.lines.append("The trade lens has no cargo record for this route yet.")
	var lit: Color = SEA if p.get("has_wet", false) and p["open"] else (GOOD_COLOURS[clampi(int(p["main_good"]), 0, GOOD_COLOURS.size() - 1)] if p["open"] else CLOSED)
	tip["focus"] = {"path": p["points"], "colour": Color(lit.lerp(Color.WHITE, 0.3), 0.95)}
	return tip


static func place_short(g: Dictionary) -> String:
	if g.is_empty():
		return "a village now gone"
	return String(g.get("place", "a village"))


static func route_info(p: Dictionary, groups: Dictionary, so: Dictionary) -> Dictionary:
	var goods: PackedStringArray = so.get("goods", PackedStringArray(["grain", "livestock", "fish", "salt", "timber", "fiber", "copper", "iron", "guano", "lead", "silver", "gold", "coal", "sulfur", "wool", "wild food", "tin", "obsidian", "lodestone", "glasswood", "wares"]))
	var lines: Array = []
	var open_routes: Array = []
	var closed_routes: Array = []
	for r in p["routes"]:
		(open_routes if r.get("open", false) else closed_routes).append(r)
	open_routes.sort_custom(func(x, y): return float(x.get("arrived_last", 0.0)) > float(y.get("arrived_last", 0.0)))
	var a: Dictionary = groups.get(int(p["a"]), {})
	var b: Dictionary = groups.get(int(p["b"]), {})
	var most := 0.0
	for r in open_routes:
		most = maxf(most, float(r.get("arrived_last", 0.0)))
	var shown := 0
	for r in open_routes:
		var to: Dictionary = groups.get(int(r["to"]), {})
		var amount := float(r.get("arrived_last", 0.0))
		if shown >= 3 or (shown > 0 and amount < maxf(10.0, 0.02 * most)):
			continue  # a trickle beside the main goods
		shown += 1
		var what := "%s to %s" % [String(goods[clampi(int(r["good"]), 0, goods.size() - 1)]).capitalize(), place_short(to)]
		if amount >= 1.0:
			lines.append("%s: %s a year · %d%% arrives" % [what, Part2Hud.num(amount), int(round(float(r.get("delivered", 1.0)) * 100.0))])
		else:
			lines.append("%s: when they are short · %d%% arrives" % [what, int(round(float(r.get("delivered", 1.0)) * 100.0))])
	var any: Dictionary = open_routes[0] if not open_routes.is_empty() else (closed_routes[0] if not closed_routes.is_empty() else {})
	if not any.is_empty():
		var land := float(any.get("land_days", 0.0))
		var river := float(any.get("river_days", 0.0))
		var sea := float(any.get("sea_days", 0.0))
		var way := PackedStringArray()
		if land > 0.0:
			way.append("%s overland" % _days(land))
		if river > 0.0:
			way.append("%s by river" % _days(river))
		if sea > 0.0:
			way.append("%s by sea" % _days(sea))
		if not way.is_empty():
			lines.append(", ".join(way))
	var carried := 0.0
	for r in open_routes:
		carried += float(r.get("arrived_last", 0.0)) + float(r.get("arrived", 0.0))
	if not open_routes.is_empty() and carried < 1.0:
		lines.push_front(STATUS[1] + ": " + STATUS_WORDS[1])
	if open_routes.is_empty() and not closed_routes.is_empty():
		var c: Dictionary = closed_routes[0]
		lines.append("Closed in year %d: %s" % [Game.part2_year(float(c.get("closed_years", 0.0))), String(c.get("closed_why", ""))])
	var title := "%s ⇄ %s" % [Game.sentence(place_short(a)), place_short(b)]
	var good := int(p.get("main_good", -1))
	return {"icon": "trade", "colour": GOOD_COLOURS[clampi(good, 0, GOOD_COLOURS.size() - 1)] if p["open"] else CLOSED,
		"title": title, "lines": lines}


static func _days(d: float) -> String:
	var n := maxi(1, int(round(d)))
	return "%d %s" % [n, "day" if n == 1 else "days"]


# What a village makes and trades, in a line or two (for its pointer tip).
# Living Resources: the wild kinds' names, in living::kind order.
static var _kind_names: Array = []


static func kind_name(k: int) -> String:
	if _kind_names.is_empty():
		for e in SimCore.society_rules().get("living_kinds", []):
			_kind_names.append(String(e.get("name", "")))
	return _kind_names[k] if k >= 0 and k < _kind_names.size() else ""


# Kinds by bits, as words: "the marsh grain and the root crop".
static func kinds_words(bits: int) -> String:
	var names: Array = []
	for k in 16:
		if (bits >> k) & 1 and kind_name(k) != "":
			names.append("the " + kind_name(k))
	if names.size() <= 1:
		return "".join(names)
	return ", ".join(names.slice(0, names.size() - 1)) + " and " + String(names[-1])


# A good as this village has it: grain and livestock by the crop and herd they come from.
static func good_word(goods: PackedStringArray, k: int, crop: int, herd: int) -> String:
	if k == 0 and kind_name(crop) != "":
		return kind_name(crop)
	if k == 1 and kind_name(herd) != "":
		return "livestock (%s)" % kind_name(herd)
	if String(goods[k]) == "wool" and kind_name(herd) != "":
		return "wool (%s)" % kind_name(herd)
	return String(goods[k])


# Living Resources, a place's own: the crop, fibre and herd it lives by, how
# far they are bred for its land, and the herd sicknesses it has come through.
static func living_lines(g: Dictionary) -> Array:
	var lines: Array = []
	var way := int(g.get("way", 0))
	var parts: Array = []
	var crop := int(g.get("crop", -1)) if way == 1 else -1
	var fibre := int(g.get("fibre_crop", -1))
	var herd := int(g.get("herd", -1)) if way != 0 else -1
	if crop >= 0:
		parts.append("grows the " + kind_name(crop))
	if fibre >= 0:
		parts.append("sows the %s for cloth" % kind_name(fibre))
	if herd >= 0:
		parts.append("keeps the " + kind_name(herd))
	if not parts.is_empty():
		lines.append(Game.sentence("; ".join(parts)))
	var bred: PackedFloat32Array = g.get("bred", PackedFloat32Array())
	for k in [crop, fibre, herd]:
		if k >= 0 and k < bred.size() and absf(bred[k]) > 0.0:
			lines.append("Their %s is bred for land %s° %s than its wild kind" % [kind_name(k), str(snappedf(absf(bred[k]), 0.5)),
				"colder" if bred[k] < 0.0 else "hotter"])
	# Sickness by contact: each herd sickness goes round among them, came through lately, or died
	# out long enough ago that those born since have no defence (sim living.h, kSickReturn).
	var ills := int(g.get("ills", 0))
	var ago: PackedInt32Array = g.get("ill_ago", PackedInt32Array())
	for k in range(4, 7):
		if not (ills >> k) & 1:
			continue
		var years := ago[k - 4] if k - 4 < ago.size() else 0
		var when := "more than 250 years ago" if years >= 255 else "%s ago" % Part2Hud.count(years, "year")
		if years == 0:
			lines.append("The %s's sickness goes round among them: they are seasoned against it" % kind_name(k))
		elif years < SICK_RETURN:
			lines.append("Came through the %s's sickness %s: seasoned against it" % [kind_name(k), when])
		else:
			lines.append("Came through the %s's sickness %s: those born since have no defence" % [kind_name(k), when])
	var exposed := int(g.get("exposed", 0))
	for k in range(4, 7):
		if (exposed >> k) & 1:
			lines.append("Long among keepers of the %s: its sickness would strike them lightly" % kind_name(k))
	return lines


static func village_lines(g: Dictionary, so: Dictionary, econ: Dictionary = {}) -> Array:
	var ec: Dictionary = econ if not econ.is_empty() else g.get("econ", {})
	if ec.is_empty():
		return []
	var goods: PackedStringArray = so.get("goods", PackedStringArray(["grain", "livestock", "fish", "salt", "timber", "fiber", "copper", "iron", "guano", "lead", "silver", "gold", "coal", "sulfur", "wool", "wild food", "tin", "obsidian", "lodestone", "glasswood", "wares"]))
	var made: PackedFloat64Array = ec.get("made", PackedFloat64Array())
	var got: PackedFloat64Array = ec.get("in", PackedFloat64Array())
	var sent: PackedFloat64Array = ec.get("out", PackedFloat64Array())
	if made.size() < 6:
		return []
	var lines: Array = []
	# What they make most of, a head (trade goods only).
	var pop := maxf(float(g.get("population", 1.0)), 1.0)
	var order: Array = []
	for k in mini(made.size(), goods.size()):
		if k == 15:
			continue
		if made[k] > 0.05 * pop:
			order.append(k)
	order.sort_custom(func(x, y): return made[x] > made[y])
	if not order.is_empty():
		var parts: Array = []
		for k in order.slice(0, 3):
			parts.append(good_word(goods, k, int(g.get("crop", -1)), int(g.get("herd", -1))))
		lines.append("Makes " + ", ".join(parts))
	var ins: Array = []
	var outs: Array = []
	for k in mini(made.size(), goods.size()):
		if k == 15:
			continue
		if got.size() > k and got[k] >= 1.0:
			# Grain and livestock by the kinds the routes bring.
			var bits := int(ec.get("grain_in", 0)) if k == 0 else (int(ec.get("livestock_in", 0)) if k == 1 else 0)
			ins.append(String(goods[k]) + (" (%s)" % kinds_words(bits).replace("the ", "") if bits != 0 else ""))
		if sent.size() > k and sent[k] >= 1.0:
			outs.append(good_word(goods, k, int(g.get("crop", -1)), int(g.get("herd", -1))))
	if not ins.is_empty() or not outs.is_empty():
		var t := ""
		if not ins.is_empty():
			t = "Gets " + ", ".join(ins.slice(0, 3))
		if not outs.is_empty():
			t += ("; gives " if t != "" else "Gives ") + ", ".join(outs.slice(0, 3))
		lines.append(t)
	var food_in := got[0] + got[1] + got[2]
	if food_in >= 0.03 * pop:
		lines.append("%d%% of their food comes by trade" % int(round(100.0 * food_in / pop)))
	var crafts := float(ec.get("crafts", ec.get("craft", 0.0)))
	if crafts >= 0.05:
		lines.append("%d%% of them live by crafts and trade" % int(round(crafts * 100.0)))
	return lines
