# Sprint 11: trade on the map. Everything drawn here comes from the
# snapshot's routes (society.routes): goods carried from one village to
# another along the trade network, by land, river and sea.
#
# - One line for each pair of villages that trade, coloured by the good it
#   carries most, wider for more; over the sea it turns pale blue.
# - Boats on a sea crossing: their number follows what the crossing carried
#   in its last full year. They stand for traffic, not crews or cargoes.
# - Dots in the good's colour move along a land route, from giver to taker.
# - A crossing closed by storms, or a route closed by war, stays a while
#   as a faint dashed line.
# - The pointer on a line: the goods and how much arrives, the days by land
#   and by sea, and why it closed if it did. On a village (society_view):
#   what it makes, and what it gets and gives by trade.
# Regional and close-up views only; from orbit the planet's own detail.
class_name TradeView
extends Node3D

const GOOD_COLOURS := [Color(0.97, 0.80, 0.36), Color(0.80, 0.56, 0.38), Color(0.56, 0.80, 0.96), Color(0.78, 0.76, 0.86),
	Color(0.47, 0.72, 0.36), Color(0.78, 0.92, 0.46), Color("bc7751"), Color("a04b32"), Color("efe8c9"),
	Color("7586a2"), Color("c6d6ec"), Color("ffc451"), Color("494546"), Color("e8dc43"), Color(0.7, 0.7, 0.7)]
const SEA := Color(0.80, 0.92, 1.0)
const CLOSED := Color(0.75, 0.70, 0.66)
const BOATS_MAX := 48
const BOATS_ROUTE := 6
const DOTS_MAX := 80
const DOTS_ROUTE := 6
const SHOWN_CLOSED_YEARS := 10.0
const REST_ALPHA := 0.38           # a line's opacity at rest
const MODEL_BOAT_M := 14.0         # the sailing hull's length at the model's scale
const RIVER_BOATS_MAX := 32
const BOAT_BANDS := [130.0, 1800.0, 20.0, 120.0, 140.0]
const SKIFF_BANDS := [110.0, 1200.0, 18.0, 90.0, 100.0]
const LANDING_BANDS := [90.0, 1400.0, 15.0, 100.0, 110.0]
const WAGON_BANDS := [110.0, 360.0, 18.0, 55.0, 45.0]
enum TravelMode { LAND, RIVER, SEA }

var main: Node
var view: Node            # the society view (its zoom band, ground placing and screen helpers)
var _lines: MeshInstance3D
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
var _river_runs: Array = []
var _passage_key := 0
var _wagons: MultiMeshInstance3D  # trade wagons along open land roads (LOD0)
var _wagons_lod1: MultiMeshInstance3D
var drive := -1.0                 # sprint 13 captures: the boats' step a frame while paused (-1: follow time)
var _dots: MultiMeshInstance3D
var _key := ""
var _lines_band := -1
var _ranges_key := ""
var _pairs: Array = []    # [{a, b, points: PackedVector3Array, wet: PackedByteArray, goods: Array, open, sea, ...}]
var _phase := 0.0
var _sync_ms := 0
var _task := -1                  # the fetch on a worker thread (WorkerThreadPool), or -1
var _task_out: Dictionary = {}   # what it made: written by the task only, read once it is in
var _fetch_serial := 0           # forget_layout and clear drop a fetch that is out
var _mids := PackedVector3Array()     # each of _pairs' middle (its "mid") and reach round it,
var _reaches := PackedFloat32Array()  # for culling them in one call (SimCore.spheres_*)
var _view_radii := PackedFloat32Array()  # the reaches as _move culls them (made on first use)
var _flat := PackedVector3Array()     # every way's points, one after another, from _starts[i]
var _starts := PackedInt32Array([0])  # to _starts[i + 1] (for picking in one call)
var routes_cache: Array = []     # the routes last fetched (get_trade_view)
var pairs_cache: Dictionary = {}  # their pairs of villages, as get_trade_view gives them
var _placed := {}                # a way's cells (hashed) -> its points on the ground
var _geo_key := ""               # what _placed was placed for
var _ms := 0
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


func setup(main_node: Node, society_view: Node) -> void:
	main = main_node
	view = society_view
	name = "Trade"
	_lines = MeshInstance3D.new()
	_lines.name = "TradeRoutes"
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.vertex_color_is_srgb = true
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.render_priority = 2  # after the peoples' land tint
	_lines.material_override = mat
	_lines.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_lines.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(_lines)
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
	_pairs.clear()
	_mids = PackedVector3Array()
	_reaches = PackedFloat32Array()
	_view_radii = PackedFloat32Array()
	_flat = PackedVector3Array()
	_starts = PackedInt32Array([0])
	_lines.mesh = null
	_boats.multimesh.instance_count = 0
	_boats_lod1.multimesh.instance_count = 0
	_wakes.multimesh.instance_count = 0
	_dots.multimesh.instance_count = 0
	_river_runs.clear()
	for node in [_skiffs, _skiffs_lod1, _skiff_wakes, _river_landings, _river_landings_lod1, _river_transfers, _river_transfers_lod1]:
		node.multimesh.instance_count = 0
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


func set_routes_visible(show: bool) -> void:
	_lines.visible = show
	_dots.visible = show and _dots.multimesh.instance_count > 0


func forget_layout() -> void:
	_key = ""
	_fetch_serial += 1
	_lines_band = -1
	_move_serial += 1


func sync(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var band: int = view.zoom_band()
	var close := band != 2
	var now_years: float = state.get("era_years", 0.0)  # sprint 12: society times count from the emergence
	_check_river_passage()
	var layout := "%s|%.3f|%d|%d|%d|" % [str(close), view._exaggeration(), so.get("land_serial", 0),
		so.get("river_moves_made", 0), state.get("grid_generation", 0)]
	var key := layout + str(so.get("routes_key", 0))
	if key == _key:
		if band != _lines_band:
			_lines_band = band
			_rebuild_lines(band, view._planet_km())
		return
	# Traffic and overlays refresh at most once every two seconds while
	# time runs. Blocked skiffs stop immediately and edits refresh the layout.
	if _key.begins_with(layout) and not state.get("paused", false) and Time.get_ticks_msec() - _sync_ms < 2000:
		return
	if _task >= 0:
		return  # one fetch at a time: the next sync asks again when it is in
	_sync_ms = Time.get_ticks_msec()
	_key = key
	_lines_band = band
	if not close:
		_fetch_serial += 1  # a fetch still out is for the close view: it is dropped
		_apply_fetch({"routes": [], "pairs": {}, "ready": [], "lines": [], "band": band, "serial": _fetch_serial})
		return
	# Fetch all live/recent routes whenever inside RegionView regardless of zoom_band()
	# so roads and harbours never vanish at dist = 0.05 (318.5 km).
	# Planetwide sprint: the core pairs the routes (pairs_of in the script was about 90 ms a
	# fetch on a world of 14,000 routes), and while time runs the fetch, the placing of new
	# ways and the lines are made on a worker thread (about 250 ms a fetch on such a world);
	# the routes drawn stay until it is in. Stopped, it runs at once, as before.
	var known: Array = view._known()
	var planet_km: float = view._planet_km()
	var exaggeration: float = view._exaggeration()
	var geo_key := "%.3f|%s|%.1f|%d" % [exaggeration, str(known[0]), float(known[1]), int(so.get("land_serial", 0))]
	var job := {"now": now_years, "known": known, "planet_km": planet_km, "exaggeration": exaggeration,
		"lift": 20.0 * exaggeration / (planet_km * 1000.0), "band": band, "geo_key": geo_key,
		"placed": _placed if geo_key == _geo_key else {}, "serial": _fetch_serial}
	if state.get("paused", false):
		_apply_fetch(_fetch(job))
	else:
		_task = WorkerThreadPool.add_task(func(): _task_out = _fetch(job), false, "trade routes")


# The fetch: on a worker thread while time runs, so it touches nothing the main thread holds
# but `placed`, which it only reads (the main thread changes it only once the task is in).
func _fetch(job: Dictionary) -> Dictionary:
	var fetched: Dictionary = main.sim.get_trade_view(job["now"], SHOWN_CLOSED_YEARS)
	var pairs: Dictionary = fetched.get("pairs", {})
	var known: Array = job["known"]
	var planet_km: float = job["planet_km"]
	var placed: Dictionary = job["placed"]
	# The ways not yet placed go to the land in one call, not one call a way.
	var new_placed := {}
	var new_dirs := PackedVector3Array()
	var new_ways: Array = []    # [sig, start, count]
	for k in pairs:
		var p: Dictionary = pairs[k]
		var path: PackedVector3Array = p["path"]
		var sig: int = p["sig"]
		if path.size() >= 2 and not placed.has(sig) and not new_placed.has(sig):
			new_placed[sig] = PackedVector3Array()
			new_ways.append([sig, new_dirs.size(), path.size()])
			new_dirs.append_array(path)
	if not new_dirs.is_empty():
		var all_placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], new_dirs, job["exaggeration"], true, job["lift"])
		for w in new_ways:
			new_placed[w[0]] = all_placed.slice(w[1], w[1] + w[2])
	var ready: Array = []
	var mids := PackedVector3Array()
	var reaches := PackedFloat32Array()
	var flat := PackedVector3Array()
	var starts := PackedInt32Array([0])
	for k in pairs:
		var p: Dictionary = pairs[k]
		if (p["path"] as PackedVector3Array).size() < 2:
			continue
		var sig: int = p["sig"]
		var pts: PackedVector3Array = new_placed[sig] if new_placed.has(sig) else placed[sig]
		if pts.size() < 2:
			continue
		p["points"] = pts
		var p0 := pts[0]
		var p1 := pts[pts.size() - 1]
		var sump := p0 + p1
		var mid := sump.normalized() if sump.length_squared() > 1e-6 else p0.normalized()
		p["mid"] = mid
		p["half_km"] = p0.distance_to(p1) * planet_km * 0.55 + 35.0
		# A sphere round the whole way (about mid), for culling it whole each frame (_move).
		var reach := 0.0
		for pt in pts:
			reach = maxf(reach, pt.distance_to(mid))
		p["reach"] = reach
		ready.append(p)
		mids.append(mid)
		reaches.append(reach)
		flat.append_array(pts)
		starts.append(flat.size())
	return {"routes": fetched.get("routes", []), "pairs": pairs, "ready": ready, "mids": mids, "reaches": reaches,
		"flat": flat, "starts": starts,
		"new_placed": new_placed,
		"geo_key": job["geo_key"], "band": job["band"], "serial": job["serial"],
		"lines": _line_arrays(ready, job["band"], planet_km)}


func _apply_fetch(out: Dictionary) -> void:
	if int(out.get("serial", -1)) != _fetch_serial:
		_key = ""  # placed for a layout since forgotten: fetch again
		return
	routes_cache = out["routes"]
	pairs_cache = out["pairs"]
	if out.has("geo_key"):
		if out["geo_key"] != _geo_key:
			_geo_key = out["geo_key"]
			_placed = {}
		_placed.merge(out["new_placed"], true)
	_pairs = out["ready"]
	_mids = out.get("mids", PackedVector3Array())
	_reaches = out.get("reaches", PackedFloat32Array())
	_flat = out.get("flat", PackedVector3Array())
	_starts = out.get("starts", PackedInt32Array([0]))
	_view_radii = PackedFloat32Array()
	_move_serial += 1
	_river_runs.clear()
	for node in [_river_landings, _river_landings_lod1, _river_transfers, _river_transfers_lod1]:
		node.multimesh.instance_count = 0
		node.visible = false
	if _pairs.is_empty():
		_lines.mesh = null
		return
	var landings := {}
	for p in _pairs:
		if p["open"] and (p["modes"] as PackedByteArray).has(TravelMode.RIVER):
			_collect_river_run(p, landings)
	_place_river_landings(landings, view._known(), view._planet_km())
	var band: int = view.zoom_band()
	_lines_band = band
	if band == int(out["band"]):
		_set_lines(out["lines"])
	else:
		_rebuild_lines(band, view._planet_km())


func _rebuild_lines(band: int, planet_km: float) -> void:
	_set_lines(_line_arrays(_pairs, band, planet_km))


func _set_lines(arrays: Array) -> void:
	if arrays.is_empty():
		_lines.mesh = null
		return
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_lines.mesh = mesh


# The routes as ribbons: the mesh's arrays, or [] for none.
static func _line_arrays(pairs: Array, band: int, planet_km: float) -> Array:
	if band == 2 or pairs.is_empty():
		return []
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	for p in pairs:
		var placed: PackedVector3Array = p.get("points", PackedVector3Array())
		if placed.size() < 2:
			continue
		var open: bool = p["open"]
		var traffic: float = p["traffic"]
		if band == 1 and open and traffic < 10.0:
			continue  # regional overlay: only routes that carry something worth seeing
		var width_km := (0.24 if band == 0 else 1.0) * (1.0 + 0.3 * clampf(log(1.0 + traffic) / log(10.0) - 1.0, 0.0, 3.0))
		var col: Color = GOOD_COLOURS[clampi(int(p["main_good"]), 0, GOOD_COLOURS.size() - 1)] if open else CLOSED
		col.a = (REST_ALPHA * 0.65 if band == 0 else REST_ALPHA) if open else REST_ALPHA * 0.6
		var modes: PackedByteArray = p["modes"]
		for i in placed.size() - 1:
			if i < modes.size() and modes[i] == TravelMode.RIVER:
				continue
			var at_sea := i < modes.size() and modes[i] == TravelMode.SEA
			if not open:
				var seg_km := placed[i].distance_to(placed[i + 1]) * planet_km
				var n_sub := maxi(2, int(round(seg_km / 4.0)))
				for si in n_sub:
					if si % 2 == 1:
						continue
					var u0 := float(si) / n_sub
					var u1 := float(si + 1) / n_sub
					_segment(placed[i].lerp(placed[i + 1], u0), placed[i].lerp(placed[i + 1], u1), width_km / planet_km, col, verts, cols)
			else:
				var c := Color(SEA.r, SEA.g, SEA.b, col.a) if at_sea else col
				_segment(placed[i], placed[i + 1], width_km / planet_km, c, verts, cols)
	if verts.is_empty():
		return []
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	return arrays


func _check_river_passage() -> void:
	var passage_key: int = view.river_passage_key
	if passage_key == _passage_key:
		return
	_passage_key = passage_key
	for run in _river_runs:
		if not run["active"]:
			continue
		var cells: PackedVector3Array = run["cells"]
		for i in cells.size() - 1:
			if not (view.river_path(cells[i], cells[i + 1]) as PackedVector3Array).is_empty():
				continue
			run["active"] = false
			_move_serial += 1
			if _river_transfers != null:
				_river_transfers.visible = false
			if _river_transfers_lod1 != null:
				_river_transfers_lod1.visible = false
			break


func _collect_river_run(pair: Dictionary, landings: Dictionary) -> void:
	var path: PackedVector3Array = pair["path"]
	var modes: PackedByteArray = pair["modes"]
	var traffic := [0.0, 0.0]
	for route in pair["routes"]:
		if route["open"] and route["carried_last_season"]:
			var direction := 0 if int(route["from"]) == int(pair["a"]) else 1
			traffic[direction] += float(route["arrived_last"]) + float(route["arrived"])
	if traffic[0] + traffic[1] < 1.0:
		return
	var i := 0
	while i < modes.size():
		if modes[i] != TravelMode.RIVER:
			i += 1
			continue
		var first := i
		var pts := PackedVector3Array()
		var valid := true
		while i < modes.size() and modes[i] == TravelMode.RIVER:
			var edge: PackedVector3Array = view.river_path(path[i], path[i + 1])
			if edge.is_empty():
				valid = false
			elif valid:
				pts.append_array(edge if pts.is_empty() else edge.slice(1))
			i += 1
		if not valid or pts.size() < 2:
			continue
		_river_runs.append({"points": pts, "cells": path.slice(first, i + 1), "traffic": traffic, "active": true})
		_river_landing(landings, path[first], pts[1], path[first - 1] if first > 0 else Vector3.ZERO, first > 0)
		_river_landing(landings, path[i], pts[-2], path[i + 1] if i + 1 < path.size() else Vector3.ZERO, i < modes.size())


func _river_landing(landings: Dictionary, cell: Vector3, water: Vector3, land: Vector3, transfer: bool) -> void:
	if landings.has(cell) and (landings[cell][2] or not transfer):
		return
	var side := cell.cross(water.normalized() - cell).normalized()
	if land == Vector3.ZERO:
		var best := 1e10
		for site in view.village_sites.values():
			var dist := cell.distance_squared_to(site)
			if dist < best:
				land = site
				best = dist
	if side.dot(land - cell) < 0.0:
		side = -side
	landings[cell] = [cell, side, transfer]


func _place_river_landings(landings: Dictionary, known: Array, planet_km: float) -> void:
	if landings.is_empty():
		return
	var dirs := PackedVector3Array()
	var placements: Array = []
	var metre := SceneryAssets.KM_PER_M * PlacesView.PLACE_SCALE / planet_km
	var mask: RiverMask = view.river_mask
	for landing in landings.values():
		var cell: Vector3 = landing[0]
		var outward: Vector3 = landing[1]
		var shore := mask.nearest(mask.local_of(cell + outward * 0.00001))
		var width: float = shore[3]
		var bank := (cell + outward * width / planet_km).normalized()
		var cargo := (bank + outward * metre * 4.5).normalized()
		dirs.append(bank)
		dirs.append(cargo)
		placements.append([outward, landing[2]])
	var ground: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, view._exaggeration(), true)
	var docks: Array = []
	var cargoes: Array = []
	for i in placements.size():
		var p := ground[2 * i]
		var up := p.normalized()
		var side: Vector3 = placements[i][0]
		var basis := Basis(up.cross(side).normalized(), up, side).scaled(Vector3.ONE * metre)
		docks.append(Transform3D(basis, p))
		if placements[i][1]:
			cargoes.append(Transform3D(basis, ground[2 * i + 1]))
	_set_river_instances(_river_landings, docks, 19)
	_set_river_instances(_river_landings_lod1, docks, 19)
	_set_river_instances(_river_transfers, cargoes, 31)
	_set_river_instances(_river_transfers_lod1, cargoes, 31)


func _set_river_instances(node: MultiMeshInstance3D, transforms: Array, seed_salt := 17) -> void:
	if node == null or node.multimesh == null or node.multimesh.mesh == null:
		return
	var mm := node.multimesh
	mm.instance_count = transforms.size()
	node.visible = not transforms.is_empty()
	for i in transforms.size():
		mm.set_instance_transform(i, transforms[i])
		mm.set_instance_custom_data(i, Color(-1.0, 8.0, PlacesView._hash(i, seed_salt), 0.0))


static func _segment(a: Vector3, b: Vector3, width: float, col: Color, verts: PackedVector3Array, cols: PackedColorArray) -> void:
	var side := a.normalized().cross(b - a).normalized() * width * 0.5
	for v in [a - side, a + side, b - side, a + side, b + side, b - side]:
		verts.append(v)
		cols.append(col)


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
		t0 = main._prof("trade_apply", t0)
	_move(delta)
	main._prof("trade_frame", t0)


func _move(delta: float) -> void:
	if not view.visible or _pairs.is_empty() or view.zoom_band() == 2:
		_last_move_phase = -1.0
		for node in [_boats, _boats_lod1, _wakes, _dots, _skiffs, _skiffs_lod1, _skiff_wakes, _wagons, _wagons_lod1]:
			if node != null:
				node.multimesh.instance_count = 0
				node.visible = false
		return
	var running: bool = not main.state.get("paused", true)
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
	var cam: Camera3D = main.region_view.camera
	var cp := cam.global_position if cam != null else Vector3.ZERO
	var forward_axis := cam.global_basis.z if cam != null else Vector3.ZERO
	var show_dots := _lines.visible
	if not running and drive < 0.0 and _last_move_phase == _phase and _last_move_serial == _move_serial \
			and _last_move_rk == rk and _last_move_dots == show_dots and cp.distance_to(_last_move_cam) * planet_km < 18.0 * rs \
			and forward_axis.dot(_last_move_forward) > CameraCull.TURN_DOT:
		return
	_last_move_phase = _phase
	_last_move_cam = cp
	_last_move_forward = forward_axis
	_last_move_serial = _move_serial
	_last_move_rk = rk
	_last_move_dots = show_dots
	var planes: Array[Plane] = cam.get_frustum() if cam != null else []
	var actor_radius := 4.0 / planet_km
	var occupied := AssetClearance.new(4.0 / planet_km)
	var solids: AssetClearance = view.places.solid_clearance
	var sea_r: float = 1.0 + float(main.state.get("params", {}).get("ocean_level_m", 0.0)) * view._exaggeration() / (planet_km * 1000.0)
	_move_skiffs(planet_km, rs, cp, planes, actor_radius, occupied, solids)
	var boat_km := MODEL_BOAT_M * SceneryAssets.KM_PER_M * PlacesView.PLACE_SCALE * 1.1
	var dot_km := 0.45
	var wagon_s := SceneryAssets.KM_PER_M * PlacesView.PLACE_SCALE * 0.95 / planet_km
	var boats0: Array = []
	var boats1: Array = []
	var wakes: Array = []
	var dots: Array = []
	var wagons0: Array = []
	var wagons1: Array = []
	var boat_lod0_max := (BOAT_BANDS[0] + BOAT_BANDS[2] + 22.0) * rs
	var boat_lod1_min := maxf(0.0, (BOAT_BANDS[0] - BOAT_BANDS[2] - 22.0) * rs)
	var boat_far_max := (BOAT_BANDS[1] + BOAT_BANDS[3] + 22.0) * rs
	var wagon_lod0_max := (WAGON_BANDS[0] + WAGON_BANDS[2] + 22.0) * rs
	var wagon_lod1_min := maxf(0.0, (WAGON_BANDS[0] - WAGON_BANDS[2] - 22.0) * rs)
	var wagon_far_max := (WAGON_BANDS[1] + WAGON_BANDS[3] + 22.0) * rs
	var dot_min_km := 330.0 * rs
	var hull0: Mesh = _hull0
	var per_m := 1.0 / 14.0 if hull0 != null else 1.0
	# Planetwide sprint: a way wholly out of view or beyond every band is passed over whole.
	# Everything it carries lies within its reach of its middle, give or take `pad` (a lane, a
	# hull above the water), and each is shown only inside the frustum with actor_radius
	# (CameraCull.includes), so the test below never drops one that would show.
	var nearest_band := maxf(boat_far_max, wagon_far_max)
	var order := PackedInt32Array()
	var nears := PackedFloat32Array()
	if cam != null and _reaches.size() == _pairs.size():
		if _view_radii.size() != _reaches.size():
			_view_radii.resize(_reaches.size())
			var pad := 5.0 / planet_km
			for i in _reaches.size():
				_view_radii[i] = actor_radius + (_reaches[i] + pad) * (1.0 + CameraCull.TURN_MARGIN)
		var seen: Array = SimCore.spheres_in_view(planes, cp, CameraCull.TURN_MARGIN, _mids, _view_radii)
		order = seen[0]
		nears = seen[1]
	else:
		order.resize(_pairs.size())
		nears.resize(_pairs.size())
		for i in _pairs.size():
			order[i] = i
			nears[i] = 0.0

	for oi in order.size():
		# The nearest anything on the way can be to the camera. Dots show far off and only up
		# to DOTS_MAX, boats up to BOATS_MAX: once they are all out, a way beyond the bands of
		# what is left (wagons, boats) has nothing left to show.
		var near_km := nears[oi] * planet_km
		if (not show_dots or dots.size() >= DOTS_MAX) \
				and near_km > (wagon_far_max if wakes.size() >= BOATS_MAX else nearest_band):
			continue
		var p: Dictionary = _pairs[order[oi]]
		if not p["open"]:
			continue
		var pts: PackedVector3Array = p.get("points", PackedVector3Array())
		var modes: PackedByteArray = p["modes"]
		if pts.size() < 2:
			continue
		var first: int = p.get("wet_first", -1)
		var last: int = p.get("wet_last", -1)
		var amount: float = p["traffic"]
		if first >= 0 and last > first and wakes.size() < BOATS_MAX and near_km <= boat_far_max:
			var n := traffic_count(amount, BOATS_ROUTE)
			for j in n:
				var f := fposmod(_phase + (float(j) + 0.5) / n, 1.0)
				var u := f if j % 2 == 0 else 1.0 - f
				var lane_km := 0.55 # the right vector flips for the return trip
				var bt := _on_path(pts, first + u * (last - first), boat_km / planet_km, j % 2 == 1, lane_km / planet_km, 0.15)
				var segment := clampi(int(first + u * (last - first)), 0, pts.size() - 2)
				if segment >= modes.size() or modes[segment] != TravelMode.SEA:
					continue
				bt.origin = bt.origin.normalized() * (sea_r + bt.basis.y.length() * 0.15)
				var d := cp.distance_to(bt.origin) * planet_km if cam != null else 0.0
				if d <= boat_far_max and CameraCull.includes(planes, cp, bt.origin, actor_radius):
					var sd := PlacesView._hash(int(p["a"]) * 73 + int(p["b"]), j * 13)
					var hb := Transform3D(bt.basis.scaled_local(Vector3.ONE * per_m), bt.origin)
					var box := hb * _sea_hull_bounds
					if occupied.overlaps(box) or (solids != null and solids.overlaps(box)):
						continue
					var known: Array = view._known()
					var ground: PackedVector3Array = main.sim.surface_points(known[0], known[1], AssetClearance.footprint(hb, _sea_hull_bounds), view._exaggeration(), true)
					if not _below_water(ground, sea_r):
						continue
					occupied.add("traffic", box)
					wakes.append(bt)
					if d <= boat_lod0_max:
						boats0.append([hb if hull0 != null else bt, sd])
					if d >= boat_lod1_min:
						boats1.append([hb if hull0 != null else bt, sd])
		if cam != null and not show_dots and (cp.distance_to(p["mid"] as Vector3) * planet_km - float(p["half_km"])) > wagon_far_max:
			continue
		if (not show_dots or dots.size() >= DOTS_MAX) and near_km > wagon_far_max:
			continue
		var pair_wagons := 0
		for r in p["routes"]:
			if not r.get("open", false):
				continue
			if pair_wagons + wagons0.size() + wagons1.size() >= DOTS_MAX * 2 and dots.size() >= DOTS_MAX:
				continue
			var n2 := traffic_count(float(r.get("arrived_last", 0.0)) + float(r.get("arrived", 0.0)), DOTS_ROUTE)
			var forward := int(r["from"]) == int(p["a"])
			var col: Color = GOOD_COLOURS[clampi(int(r["good"]), 0, GOOD_COLOURS.size() - 1)]
			for j in n2:
				var f2 := fposmod(_phase * 1.6 + (float(j) + 0.5 + 0.13 * int(r["good"])) / n2, 1.0)
				var x := f2 if forward else 1.0 - f2
				var at := x * (pts.size() - 1)
				var k := mini(int(at), pts.size() - 2)
				if k < modes.size() and modes[k] != TravelMode.LAND:
					continue
				var wt := _on_path(pts, at, wagon_s, not forward, 0.28 / planet_km, 0.22)
				var d := cp.distance_to(wt.origin) * planet_km if cam != null else 0.0
				if not CameraCull.includes(planes, cp, wt.origin, actor_radius):
					continue
				if _wagons != null and d <= wagon_far_max and pair_wagons < DOTS_MAX:
					var box := wt * _wagon_bounds
					if occupied.overlaps(box) or (solids != null and solids.overlaps(box)):
						continue
					var mask: RiverMask = view.river_mask
					if not mask.is_empty() and mask.clearance(mask.local_of(wt.origin)) < box.size.length() * planet_km * 0.5:
						continue
					occupied.add("traffic", box)
					var wseed := PlacesView._hash(int(r["from"]) * 131 + int(r["to"]), j * 7 + int(r["good"]))
					if d <= wagon_lod0_max:
						wagons0.append([wt, wseed])
					if d >= wagon_lod1_min:
						wagons1.append([wt, wseed])
					pair_wagons += 1
				elif show_dots and d > dot_min_km and dots.size() < DOTS_MAX:
					var pt := pts[k].lerp(pts[k + 1], at - k)
					var s := dot_km / planet_km
					dots.append([Transform3D(Basis().scaled(Vector3(s, s, s)), pt + pt.normalized() * s), col])

	_set_scenery_mm(_boats, boats0, hull0 != null)
	_set_scenery_mm(_boats_lod1, boats1, hull0 != null)
	_wakes.multimesh.instance_count = wakes.size() if hull0 != null else 0
	_wakes.visible = hull0 != null and not wakes.is_empty()
	if hull0 != null:
		for i in wakes.size():
			_wakes.multimesh.set_instance_transform(i, wakes[i])
	var dm := _dots.multimesh
	dm.instance_count = dots.size()
	_dots.visible = not dots.is_empty()
	for i in dots.size():
		dm.set_instance_transform(i, dots[i][0])
		dm.set_instance_color(i, dots[i][1])
	_set_scenery_mm(_wagons, wagons0, true)
	_set_scenery_mm(_wagons_lod1, wagons1, true)


static func _set_scenery_mm(node: MultiMeshInstance3D, items: Array, custom: bool) -> void:
	if node == null or node.multimesh == null:
		return
	var mm := node.multimesh
	if items.is_empty() and mm.instance_count == 0:
		if node.visible:
			node.visible = false
		return
	mm.instance_count = items.size()
	node.visible = not items.is_empty()
	for i in items.size():
		mm.set_instance_transform(i, items[i][0])
		if custom:
			mm.set_instance_custom_data(i, Color(-1.0, 8.0, float(items[i][1]), 0.0))
		else:
			mm.set_instance_color(i, Color.WHITE)


static func _below_water(ground: PackedVector3Array, waterline: float) -> bool:
	if ground.size() != 5:
		return false
	for pt in ground:
		if pt.length() > waterline + 0.0000002: # sampled sea is already clamped to the waterline
			return false
	return true


func _move_skiffs(planet_km: float, rs: float, cp: Vector3, planes: Array[Plane], radius: float,
		occupied: AssetClearance, solids: AssetClearance) -> void:
	var boat_m := SceneryAssets.KM_PER_M * PlacesView.PLACE_SCALE / planet_km
	var hulls0: Array = []
	var hulls1: Array = []
	var wakes: Array = []
	var lod0_max := (SKIFF_BANDS[0] + SKIFF_BANDS[2] + 22.0) * rs
	var lod1_min := maxf(0.0, (SKIFF_BANDS[0] - SKIFF_BANDS[2] - 22.0) * rs)
	var far_max := (SKIFF_BANDS[1] + SKIFF_BANDS[3] + 22.0) * rs
	var has_cam := cp != Vector3.ZERO
	var mask: RiverMask = view.river_mask
	for run_idx in _river_runs.size():
		if wakes.size() >= RIVER_BOATS_MAX:
			break
		var run: Dictionary = _river_runs[run_idx]
		if not run["active"]:
			continue
		var pts: PackedVector3Array = run["points"]
		for direction in 2:
			var count := mini(traffic_count(run["traffic"][direction], 3), RIVER_BOATS_MAX - wakes.size())
			for j in count:
				var phase := fposmod(_phase * 0.75 + (float(j) + 0.28 + direction * 0.18) / count, 1.0)
				var progress := smoothstep(0.0, 1.0, phase)
				var t := progress if direction == 0 else 1.0 - progress
				var pose := _on_path(pts, clampf(t, 0.015, 0.985) * (pts.size() - 1), boat_m * 8.0, direction != 0)
				var d := cp.distance_to(pose.origin) * planet_km if has_cam else 0.0
				if d > far_max or not CameraCull.includes(planes, cp, pose.origin, radius):
					continue
				var sd := PlacesView._hash(run_idx * 37 + direction, j * 11)
				var scaled := Transform3D(pose.basis.scaled_local(Vector3.ONE / 8.0), pose.origin)
				var box := scaled * _skiff_bounds
				if occupied.overlaps(box) or (solids != null and solids.overlaps(box)):
					continue
				var afloat := true
				for dir in AssetClearance.footprint(scaled, _skiff_bounds):
					if mask.clearance(mask.local_of(dir)) > 0.0:
						afloat = false
						break
				if not afloat:
					continue
				occupied.add("traffic", box)
				if d <= lod0_max:
					hulls0.append([scaled, sd])
				if d >= lod1_min:
					hulls1.append([scaled, sd])
				wakes.append(pose)
	_set_scenery_mm(_skiffs, hulls0, true)
	_set_scenery_mm(_skiffs_lod1, hulls1, true)
	_skiff_wakes.multimesh.instance_count = wakes.size()
	_skiff_wakes.visible = not wakes.is_empty()
	for i in wakes.size():
		_skiff_wakes.multimesh.set_instance_transform(i, wakes[i])


# A boat or wagon at fractional index `x` along points, facing along the way.
func _on_path(pts: PackedVector3Array, x: float, size: float, back: bool, lane_offset_world := 0.0, lift_factor := 0.15) -> Transform3D:
	var k := clampi(int(x), 0, pts.size() - 2)
	var p := pts[k].lerp(pts[k + 1], x - k)
	var up := p.normalized()
	var fwd := (pts[k + 1] - pts[k])
	if back:
		fwd = -fwd
	fwd = (fwd - up * fwd.dot(up)).normalized()
	if fwd.length_squared() < 1e-8:
		fwd = up.cross(Vector3.UP).normalized()
	var right := fwd.cross(up).normalized()
	if lane_offset_world != 0.0:
		p += right * lane_offset_world
	# The mesh's front/bow is -Z: the basis' +Z points back along the way.
	var basis := Basis(right * size, up * size, -fwd * size)
	return Transform3D(basis, p + up * size * lift_factor)


# --- The pointer ----------------------------------------------------------------------------

func hover_info(screen: Vector2, cam: Camera3D, so: Dictionary) -> Dictionary:
	# Planetwide sprint: the core projects the ways whose sphere reaches near the pointer's ray
	# (each point of every way in the script, every frame the view moved, was 100 ms on 14,000
	# routes), as _screen_point does, and gives the first within 7 pixels.
	if cam == null or _pairs.is_empty() or _starts.size() != _pairs.size() + 1:
		return {}
	var ray := SocietyView.pointer_ray(cam, screen)
	var order := PackedInt32Array()
	if not ray.is_empty():
		order = SimCore.spheres_near_ray(ray[0], ray[1], 7.0 * float(ray[2]) * 1.01 + 1e-5, _mids, _reaches)
	else:
		order.resize(_pairs.size())
		for i in _pairs.size():
			order[i] = i
	var hit := SimCore.first_polyline_near(screen, cam.get_camera_transform(), cam.get_camera_projection(),
		cam.get_viewport().get_visible_rect().size, cam.near, 7.0, order, _flat, _starts)
	if hit < 0:
		return {}
	var p: Dictionary = _pairs[hit]
	var pts: PackedVector3Array = p["points"]
	var groups := {}
	for g in so.get("groups", []):
		groups[int(g["id"])] = g
	var tip := route_info(p, groups, so)
	var lit: Color = SEA if p["wet"].has(1) and p["open"] else (GOOD_COLOURS[clampi(int(p["main_good"]), 0, GOOD_COLOURS.size() - 1)] if p["open"] else CLOSED)
	tip["focus"] = {"path": pts, "colour": Color(lit.lerp(Color.WHITE, 0.3), 0.95), "width_km": 1.2 if view.zoom_band() == 0 else 2.6}
	return tip


static func place_short(g: Dictionary) -> String:
	if g.is_empty():
		return "a village now gone"
	return String(g.get("place", "a village"))


static func route_info(p: Dictionary, groups: Dictionary, so: Dictionary) -> Dictionary:
	var goods: PackedStringArray = so.get("goods", PackedStringArray(["grain", "livestock", "fish", "salt", "timber", "fiber", "copper", "iron", "guano", "lead", "silver", "gold", "coal", "sulfur", "wild food"]))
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
	if open_routes.is_empty() and not closed_routes.is_empty():
		var c: Dictionary = closed_routes[0]
		lines.append("Closed in year %d: %s" % [Game.part2_year(float(c.get("closed_years", 0.0))), String(c.get("closed_why", ""))])
	var title := "%s ⇄ %s" % [EonFilm._sentence(place_short(a)), place_short(b)]
	var good := int(p.get("main_good", -1))
	return {"icon": "trade", "colour": GOOD_COLOURS[clampi(good, 0, GOOD_COLOURS.size() - 1)] if p["open"] else CLOSED,
		"title": title, "lines": lines}


static func _days(d: float) -> String:
	var n := maxi(1, int(round(d)))
	return "%d %s" % [n, "day" if n == 1 else "days"]


# What a village makes and trades, in a line or two (for its pointer tip).
static func village_lines(g: Dictionary, so: Dictionary, econ: Dictionary = {}) -> Array:
	var ec: Dictionary = econ if not econ.is_empty() else g.get("econ", {})
	if ec.is_empty():
		return []
	var goods: PackedStringArray = so.get("goods", PackedStringArray(["grain", "livestock", "fish", "salt", "timber", "fiber", "copper", "iron", "guano", "lead", "silver", "gold", "coal", "sulfur", "wild food"]))
	var made: PackedFloat64Array = ec.get("made", PackedFloat64Array())
	var got: PackedFloat64Array = ec.get("in", PackedFloat64Array())
	var sent: PackedFloat64Array = ec.get("out", PackedFloat64Array())
	if made.size() < 6:
		return []
	var lines: Array = []
	# What they make most of, a head (trade goods only).
	var pop := maxf(float(g.get("population", 1.0)), 1.0)
	var order: Array = []
	for k in mini(made.size(), goods.size() - 1):
		if made[k] > 0.05 * pop:
			order.append(k)
	order.sort_custom(func(x, y): return made[x] > made[y])
	if not order.is_empty():
		var parts: Array = []
		for k in order.slice(0, 3):
			parts.append(String(goods[k]))
		lines.append("Makes " + ", ".join(parts))
	var ins: Array = []
	var outs: Array = []
	for k in mini(made.size(), goods.size() - 1):
		if got.size() > k and got[k] >= 1.0:
			ins.append(String(goods[k]))
		if sent.size() > k and sent[k] >= 1.0:
			outs.append(String(goods[k]))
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
	var craft := float(ec.get("craft", 0.0))
	if craft >= 0.05:
		lines.append("%d%% of their hands work for trade" % int(round(craft * 100.0)))
	return lines
