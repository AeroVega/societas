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
	Color(0.47, 0.72, 0.36), Color(0.78, 0.92, 0.46), Color(0.7, 0.7, 0.7)]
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
enum TravelMode { LAND, RIVER, SEA }

var main: Node
var view: Node            # the society view (its zoom band, ground placing and screen helpers)
var _lines: MeshInstance3D
var _boats: MultiMeshInstance3D
var _wakes: MultiMeshInstance3D   # sprint 13: the foam a moving trade boat leaves
var _skiffs: MultiMeshInstance3D
var _skiff_wakes: MultiMeshInstance3D
var _river_landings: MultiMeshInstance3D
var _river_transfers: MultiMeshInstance3D
var _river_runs: Array = []
var _passage_key := 0
var _wagons: MultiMeshInstance3D  # close-up trade wagons along open land roads
var drive := -1.0                 # sprint 13 captures: the boats' step a frame while paused (-1: follow time)
var _dots: MultiMeshInstance3D
var _key := ""
var _pairs: Array = []    # [{a, b, points: PackedVector3Array, wet: PackedByteArray, goods: Array, open, sea, ...}]
var _phase := 0.0
var _sync_ms := 0
var routes_cache: Array = []     # the routes last fetched (get_trade_routes)
var _placed := {}                # a way's cells (hashed) -> its points on the ground
var _geo_key := ""               # what _placed was placed for
var _ms := 0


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
	# Sprint 13: the sailing hull model when the scenery's models are there (the old boat otherwise).
	var hull: Mesh = SceneryAssets.mesh("boats/sailing/LOD0")
	if hull != null:
		var bmm := _boats.multimesh
		bmm.instance_count = 0
		bmm.use_colors = false
		bmm.use_custom_data = true
		bmm.mesh = hull
		_boats.material_override = SceneryAssets.material(main, 5)
	_wakes = _multimesh("Wakes", _wake_mesh())
	_wakes.multimesh.use_colors = false
	_skiffs = _river_instances("RiverSkiffs", "skiff")
	_river_landings = _river_instances("RiverLandings", "landing")
	_river_transfers = _river_instances("RiverTransfers", "transfer")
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
	var wagon: Mesh = SceneryAssets.mesh("vehicles/wagon/LOD0")
	if wagon != null:
		var wmm := _wagons.multimesh
		wmm.instance_count = 0
		wmm.use_colors = false
		wmm.use_custom_data = true
		wmm.mesh = wagon
		_wagons.material_override = SceneryAssets.material(main, 5)
	else:
		_wagons.multimesh.instance_count = 0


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


func _river_instances(node_name: String, variant: String) -> MultiMeshInstance3D:
	var inst := _multimesh(node_name, SceneryAssets.mesh("river_craft/%s/LOD0" % variant))
	inst.multimesh.use_colors = false
	inst.multimesh.use_custom_data = true
	inst.material_override = SceneryAssets.material(main, 5)
	return inst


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
	_pairs.clear()
	_lines.mesh = null
	_boats.multimesh.instance_count = 0
	_wakes.multimesh.instance_count = 0
	_dots.multimesh.instance_count = 0
	_river_runs.clear()
	for node in [_skiffs, _skiff_wakes, _river_landings, _river_transfers]:
		node.multimesh.instance_count = 0
	_boats.visible = false
	_wakes.visible = false
	_dots.visible = false
	if _wagons != null:
		_wagons.multimesh.instance_count = 0
		_wagons.visible = false


func forget_layout() -> void:
	_key = ""


# The routes as pairs of villages: what goes each way, and the way between them.
static func pairs_of(routes: Array, now_years: float) -> Dictionary:
	var out := {}
	for r in routes:
		var open: bool = r.get("open", false)
		if not open and now_years - float(r.get("closed_years", -1e9)) > SHOWN_CLOSED_YEARS:
			continue
		var a := mini(int(r["from"]), int(r["to"]))
		var b := maxi(int(r["from"]), int(r["to"]))
		var sea: bool = float(r.get("sea_days", 0.0)) > 0.0
		var path: PackedVector3Array = r["path"]
		var modes: PackedByteArray = r.get("modes", PackedByteArray())
		if int(r["from"]) != a:
			path = path.duplicate()
			path.reverse()
			modes = modes.duplicate()
			modes.reverse()
		var key := "%d-%d-%d-%d" % [a, b, hash(path), hash(modes)]
		if not out.has(key):
			var wet: PackedByteArray = r.get("wet", PackedByteArray())
			if int(r["from"]) != a:
				wet = wet.duplicate()
				wet.reverse()
			out[key] = {"a": a, "b": b, "sea": sea, "routes": [], "path": path, "wet": wet, "modes": modes,
				"open": false, "traffic": 0.0, "main_good": -1, "main_amount": -1.0}
		var p: Dictionary = out[key]
		p["routes"].append(r)
		var amount := float(r.get("arrived_last", 0.0)) + float(r.get("arrived", 0.0))
		if open:
			p["open"] = true
			p["traffic"] = float(p["traffic"]) + amount
		if open and amount > float(p["main_amount"]):
			p["main_amount"] = amount
			p["main_good"] = int(r["good"])
	return out


func sync(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var band: int = view.zoom_band()
	var now_years: float = state.get("era_years", 0.0)  # sprint 12: society times count from the emergence
	_check_river_passage()
	var layout := "%d|%.3f|%d|%d|%d|" % [band, view._exaggeration(), so.get("land_serial", 0),
		so.get("river_moves_made", 0), state.get("grid_generation", 0)]
	var key := layout + str(so.get("routes_key", 0))
	if key == _key:
		return
	# Traffic and overlays refresh at most once every two seconds while
	# time runs. Blocked skiffs stop immediately and edits refresh the layout.
	if _key.begins_with(layout) and not state.get("paused", false) and Time.get_ticks_msec() - _sync_ms < 2000:
		return
	_sync_ms = Time.get_ticks_msec()
	_key = key
	# The routes and their cells, fetched only now (too heavy for every state).
	var routes: Array = main.sim.get_trade_routes(10.0 if band == 1 else 0.0, band == 0) if band != 2 else []
	routes_cache = routes
	_pairs.clear()
	_river_runs.clear()
	_river_landings.multimesh.instance_count = 0
	_river_transfers.multimesh.instance_count = 0
	_river_transfers.visible = true
	if band == 2 or routes.is_empty():
		_lines.mesh = null
		return
	var close: bool = band != 2
	var known: Array = view._known()
	var planet_km: float = view._planet_km()
	var lift: float = 20.0 * view._exaggeration() / (planet_km * 1000.0)
	# Sprint 12: a way placed on the ground stays placed until the view, the
	# known land or the ground changes; only new ways are placed again (the
	# rebuild every two seconds placed every way each time).
	var geo_key := "%d|%.3f|%s|%.1f|%d" % [band, view._exaggeration(), str(known[0]), float(known[1]), int(so.get("land_serial", 0))]
	if geo_key != _geo_key:
		_geo_key = geo_key
		_placed.clear()
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var pairs := pairs_of(routes, now_years)
	var landings := {}
	for k in pairs:
		var p: Dictionary = pairs[k]
		var path: PackedVector3Array = p["path"]
		if path.size() < 2:
			continue
		var sig := hash(path)
		var placed: PackedVector3Array
		if _placed.has(sig):
			placed = _placed[sig]
		else:
			placed = main.sim.surface_points(known[0], known[1], path, view._exaggeration(), close)
			for i in placed.size():
				placed[i] = placed[i] + placed[i].normalized() * lift
			_placed[sig] = placed
		p["points"] = placed
		var open: bool = p["open"]
		var traffic: float = p["traffic"]
		if band == 1 and open and traffic < 10.0:
			continue  # regional: only routes that carry something worth seeing
		_pairs.append(p)
		if open and (p["modes"] as PackedByteArray).has(TravelMode.RIVER):
			_collect_river_run(p, landings)
		# Sprint 14: thinner and fainter at rest; the pointer on a line brightens it (hover_info).
		var width_km := (0.24 if band == 0 else 1.0) * (1.0 + 0.3 * clampf(log(1.0 + traffic) / log(10.0) - 1.0, 0.0, 3.0))
		var col: Color = GOOD_COLOURS[clampi(int(p["main_good"]), 0, 6)] if open else CLOSED
		col.a = (REST_ALPHA * 0.65 if band == 0 else REST_ALPHA) if open else REST_ALPHA * 0.6
		var modes: PackedByteArray = p["modes"]
		for i in placed.size() - 1:
			if i < modes.size() and modes[i] == TravelMode.RIVER:
				continue  # the channel, working skiffs and landings carry this information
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
	_place_river_landings(landings, known, band, planet_km)
	if verts.is_empty():
		_lines.mesh = null
		return
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_lines.mesh = mesh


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
			_river_transfers.visible = false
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


func _place_river_landings(landings: Dictionary, known: Array, band: int, planet_km: float) -> void:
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
	_set_river_instances(_river_landings, "landing", band, docks)
	_set_river_instances(_river_transfers, "transfer", band, cargoes)


func _set_river_instances(node: MultiMeshInstance3D, variant: String, band: int, transforms: Array) -> void:
	var mesh := SceneryAssets.mesh("river_craft/%s/LOD%d" % [variant, band])
	var mm := node.multimesh
	if mesh == null:
		return
	if mm.mesh != mesh:
		mm.mesh = mesh
	mm.instance_count = transforms.size()
	for i in transforms.size():
		mm.set_instance_transform(i, transforms[i])
		mm.set_instance_custom_data(i, Color(-1.0, 8.0, 0.0, 0.0))


func _segment(a: Vector3, b: Vector3, width: float, col: Color, verts: PackedVector3Array, cols: PackedColorArray) -> void:
	var side := a.normalized().cross(b - a).normalized() * width * 0.5
	for v in [a - side, a + side, b - side, a + side, b + side, b - side]:
		verts.append(v)
		cols.append(col)


# How many boats (or dots) a pair's traffic shows: none when it carried nothing.
static func traffic_count(amount: float, most: int) -> int:
	if amount < 1.0:
		return 0
	return clampi(int(round(log(1.0 + amount) / log(10.0) * 1.5)) - 1, 1, most)


func _process(delta: float) -> void:
	var t0 := Time.get_ticks_usec()
	_move(delta)
	main._prof("trade_frame", t0)


func _move(delta: float) -> void:
	if not view.visible or _pairs.is_empty() or view.zoom_band() == 2:
		_boats.multimesh.instance_count = 0
		_wakes.multimesh.instance_count = 0
		_dots.multimesh.instance_count = 0
		_skiffs.multimesh.instance_count = 0
		_skiff_wakes.multimesh.instance_count = 0
		_boats.visible = false
		_wakes.visible = false
		_dots.visible = false
		if _wagons != null:
			_wagons.multimesh.instance_count = 0
			_wagons.visible = false
		return
	var running: bool = not main.state.get("paused", true)
	if drive >= 0.0:
		_phase += drive  # a capture steps the boats a fixed amount a frame (sprint 13)
	elif running and not UiMotion.reduced():
		# Human pace: boats cross in about half a minute whatever the speed.
		_phase += minf(delta, 0.1) * 0.035
	var planet_km: float = view._planet_km()
	var band: int = view.zoom_band()
	_move_skiffs(band, planet_km)
	# Sprint 13: the sailing model is slimmer than the old boat; it draws longer to read as well.
	# Sprint 14: the same size at every zoom, and the size of the harbours' own boats (a 14 m
	# hull at the places' scale), not three times larger from the regional view.
	var boat_km := MODEL_BOAT_M * SceneryAssets.KM_PER_M * PlacesView.PLACE_SCALE * 1.1
	var dot_km := 0.45
	var wagon_mesh := SceneryAssets.mesh("vehicles/wagon/LOD0") if band == 0 else null
	var use_wagons := wagon_mesh != null and _wagons != null
	var wagon_s := SceneryAssets.KM_PER_M * PlacesView.PLACE_SCALE * 0.95 / planet_km
	var boats: Array = []  # [Transform3D]
	var dots: Array = []   # [Transform3D, Color]
	var wagons: Array = [] # [Transform3D, float good_seed]
	for p in _pairs:
		if not p["open"]:
			continue
		var pts: PackedVector3Array = p.get("points", PackedVector3Array())
		var wet: PackedByteArray = p["wet"]
		var modes: PackedByteArray = p["modes"]
		if pts.size() < 2:
			continue
		# The sea part (first to last wet point) and the land around it.
		var first := -1
		var last := -1
		for i in mini(wet.size(), pts.size()):
			if wet[i] == 1:
				if first < 0:
					first = i
				last = i
		var amount: float = p["traffic"]
		if first >= 0 and last > first and boats.size() < BOATS_MAX:
			var n := traffic_count(amount, BOATS_ROUTE)
			for j in n:
				var f := fposmod(_phase + (float(j) + 0.5) / n, 1.0)
				var u := f if j % 2 == 0 else 1.0 - f  # both ways: goods cross each way on separate lanes
				var lane_km := 0.55 if j % 2 == 0 else -0.55
				boats.append(_on_path(pts, first + u * (last - first), boat_km / planet_km, j % 2 == 1, lane_km / planet_km, 0.15))
		# Land leg traffic: close-up trade wagons, regional goods dots.
		for r in p["routes"]:
			if not r.get("open", false):
				continue
			if (use_wagons and wagons.size() >= DOTS_MAX) or (not use_wagons and dots.size() >= DOTS_MAX):
				continue
			var n2 := traffic_count(float(r.get("arrived_last", 0.0)) + float(r.get("arrived", 0.0)), DOTS_ROUTE)
			var forward := int(r["from"]) == int(p["a"])
			var col: Color = GOOD_COLOURS[clampi(int(r["good"]), 0, 6)]
			for j in n2:
				var f2 := fposmod(_phase * 1.6 + (float(j) + 0.5 + 0.13 * int(r["good"])) / n2, 1.0)
				var x := f2 if forward else 1.0 - f2
				var at := x * (pts.size() - 1)
				var k := mini(int(at), pts.size() - 2)
				if k < modes.size() and modes[k] != TravelMode.LAND:
					continue  # on water the boats and skiffs carry it
				if use_wagons:
					var lane_land := 0.28 / planet_km
					wagons.append([_on_path(pts, at, wagon_s, not forward, lane_land, 0.22), float(int(r["good"])) / 7.0])
				else:
					var pt := pts[k].lerp(pts[k + 1], at - k)
					var s := dot_km / planet_km
					dots.append([Transform3D(Basis().scaled(Vector3(s, s, s)), pt + pt.normalized() * s), col])
	var bm := _boats.multimesh
	# Sprint 13: the sailing hull made in Blender (14 m at the model's scale) at the old boat's
	# drawn length, its sail set, with a wake behind it: the trade's boats. Boats that only
	# dress a harbour (PlacesView) are smaller, their sails furled, moored or drawn up, and never move.
	var hull: Mesh = SceneryAssets.mesh("boats/sailing/%s" % ("LOD0" if band == 0 else "LOD1"))
	if hull != null and bm.mesh != hull:
		bm.mesh = hull
	var per_m := 1.0 / 14.0 if hull != null else 1.0
	bm.instance_count = boats.size()
	_boats.visible = boats.size() > 0
	_wakes.multimesh.instance_count = boats.size() if hull != null else 0
	_wakes.visible = hull != null and boats.size() > 0
	for i in boats.size():
		var t: Transform3D = boats[i]
		var hb := Transform3D(t.basis.scaled_local(Vector3(per_m, per_m, per_m)), t.origin)
		bm.set_instance_transform(i, hb if hull != null else t)
		if hull != null:
			bm.set_instance_custom_data(i, Color(-1.0, 8.0, fposmod(i * 0.618, 1.0), 0.0))
			_wakes.multimesh.set_instance_transform(i, t)
		else:
			bm.set_instance_color(i, Color.WHITE)
	var dm := _dots.multimesh
	dm.instance_count = dots.size()
	_dots.visible = dots.size() > 0
	for i in dots.size():
		dm.set_instance_transform(i, dots[i][0])
		dm.set_instance_color(i, dots[i][1])
	if _wagons != null:
		var wm := _wagons.multimesh
		if use_wagons and wm.mesh != wagon_mesh:
			wm.mesh = wagon_mesh
		wm.instance_count = wagons.size()
		_wagons.visible = wagons.size() > 0
		for i in wagons.size():
			wm.set_instance_transform(i, wagons[i][0])
			wm.set_instance_custom_data(i, Color(-1.0, 8.0, wagons[i][1], 0.0))


func _move_skiffs(band: int, planet_km: float) -> void:
	var boat_m := SceneryAssets.KM_PER_M * PlacesView.PLACE_SCALE / planet_km
	var hulls: Array = []
	var wakes: Array = []
	for run in _river_runs:
		if hulls.size() >= RIVER_BOATS_MAX:
			break
		if not run["active"]:
			continue
		var pts: PackedVector3Array = run["points"]
		for direction in 2:
			var count := mini(traffic_count(run["traffic"][direction], 3), RIVER_BOATS_MAX - hulls.size())
			for j in count:
				var phase := fposmod(_phase * 0.75 + (float(j) + 0.28 + direction * 0.18) / count, 1.0)
				var progress := smoothstep(0.0, 1.0, phase)
				var t := progress if direction == 0 else 1.0 - progress
				var pose := _on_path(pts, clampf(t, 0.015, 0.985) * (pts.size() - 1), boat_m * 8.0, direction != 0)
				hulls.append(Transform3D(pose.basis.scaled_local(Vector3.ONE / 8.0), pose.origin))
				wakes.append(pose)
	_set_river_instances(_skiffs, "skiff", band, hulls)
	_skiff_wakes.multimesh.instance_count = wakes.size()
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
	var groups := {}
	for g in so.get("groups", []):
		groups[int(g["id"])] = g
	for p in _pairs:
		var pts: PackedVector3Array = p.get("points", PackedVector3Array())
		var prev := Vector2(-1e9, -1e9)
		for k in pts.size():
			var s: Vector2 = view._screen_point(cam, pts[k])
			if s.x > -1e8 and prev.x > -1e8 and Geometry2D.get_closest_point_to_segment(screen, prev, s).distance_to(screen) < 7.0:
				var tip := route_info(p, groups, so)
				var lit: Color = SEA if p["wet"].has(1) and p["open"] else (GOOD_COLOURS[clampi(int(p["main_good"]), 0, 6)] if p["open"] else CLOSED)
				tip["focus"] = {"path": pts, "colour": Color(lit.lerp(Color.WHITE, 0.3), 0.95), "width_km": 1.2 if view.zoom_band() == 0 else 2.6}
				return tip
			prev = s
	return {}


static func place_short(g: Dictionary) -> String:
	if g.is_empty():
		return "a village now gone"
	return String(g.get("place", "a village"))


static func route_info(p: Dictionary, groups: Dictionary, so: Dictionary) -> Dictionary:
	var goods: PackedStringArray = so.get("goods", PackedStringArray(["grain", "livestock", "fish", "salt", "timber", "fiber", "wild food"]))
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
	return {"icon": "trade", "colour": GOOD_COLOURS[clampi(good, 0, 6)] if p["open"] else CLOSED,
		"title": title, "lines": lines}


static func _days(d: float) -> String:
	var n := maxi(1, int(round(d)))
	return "%d %s" % [n, "day" if n == 1 else "days"]


# What a village makes and trades, in a line or two (for its pointer tip).
static func village_lines(g: Dictionary, so: Dictionary, econ: Dictionary = {}) -> Array:
	var ec: Dictionary = econ if not econ.is_empty() else g.get("econ", {})
	if ec.is_empty():
		return []
	var goods: PackedStringArray = so.get("goods", PackedStringArray(["grain", "livestock", "fish", "salt", "timber", "fiber", "wild food"]))
	var made: PackedFloat64Array = ec.get("made", PackedFloat64Array())
	var got: PackedFloat64Array = ec.get("in", PackedFloat64Array())
	var sent: PackedFloat64Array = ec.get("out", PackedFloat64Array())
	if made.size() < 6:
		return []
	var lines: Array = []
	# What they make most of, a head (trade goods only).
	var pop := maxf(float(g.get("population", 1.0)), 1.0)
	var order: Array = []
	for k in 6:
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
	for k in 6:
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
