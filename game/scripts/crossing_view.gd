# Where a route crosses a river (sprint: river crossings). The simulation decides how a land way
# crosses (sim/core/include/societas/sim/crossings.h) and `SimCore.get_crossing_places()` hands over
# each crossing at the point where the drawn road meets the drawn river, so a road comes to both its
# ends; this view draws exactly those and nothing else:
# - a ford (the water is shallow enough to wade): stepping stones across the river;
# - a ferry (a village on the river keeps boats): a landing on each bank, and a skiff that crosses
#   back and forth only while the crossing carried goods last season, moored otherwise;
# - a bridge (a people built one, and the record tells of it): the bridge model over the water;
# - a raft crossing (no ford, ferry or bridge): the way crosses with no work done on the river,
#   marked at region range by its colour only.
# A bridge outlasts the trade that built it: once no route goes that way any more it stands where it
# was built, at the end of an old track.
# The river's width comes from the river mask (the same ribbon the player sees), never from a
# number kept here.
class_name CrossingView
extends Node3D

enum Kind { FORD, FERRY, BRIDGE, RAFT }

const SHOW_KM := 14.0         # crossings this near the camera's focus are modelled
const MARK_KM := 400.0        # and marked on the map out to here
const MODEL_DIST := 0.012     # the camera must be this close (planet radii) for the models
const MARK_DIST := 0.12
const MARK_HIDE := 0.0006     # nearer than this the models speak for themselves
const STONE_STEP_M := 1.5     # stepping stones across a ford
const FERRY_SECONDS := 50.0   # one return trip of the ferry, while it carries goods
const REFRESH_MS := 1500
const BRIDGE_ABUTMENT_M := 23.0
const SQUARE_ENOUGH := 1.9    # a road that is over the water for more river widths than this turns to cross it squarely

var main: Node
var view: Node
var _bridges: MultiMeshInstance3D
var _piers: MultiMeshInstance3D
var _revision := -1
var _stones: MultiMeshInstance3D
var _landings: MultiMeshInstance3D
var _boats: MultiMeshInstance3D
var _marks: MultiMeshInstance3D
var _ferries: Array = []      # [bank a, bank b, up, moving] for each ferry in range
var _last_ms := -100000
var _key := ""
var _focus := Vector3.ZERO
var _mark_mat: ShaderMaterial
var _show_marks := true
var _dist := 0.0
# The models are drawn about this anchor (the floating origin when they were built, exact in float32),
# where float32 holds millimetres; rebuilt about a new one past SceneryView.REANCHOR.
var _draw_at := Vector3.ZERO
var _mask_serial := -1
var _placed: Array = []       # SimCore.get_crossing_places, kept while the camera stays near
var _placed_key := ""
var _placed_focus := Vector3.ZERO
var _placed_km := 0.0
var _placing := -1            # the worker's task that finds them, and what it found
var _found: Array = []
var report: Array = []        # what was last drawn, for captures and checks


func setup(main_node: Node, society_view: Node) -> void:
	main = main_node
	view = society_view
	name = "Crossings"
	SceneryAssets.load_all()
	var roads := SceneryAssets.material(main, 2)
	var stone := SceneryAssets.material(main, 3)
	var craft := SceneryAssets.material(main, 5)
	_bridges = _make("Bridges", SceneryAssets.mesh("ways/arcade/LOD0"), roads, true)
	var pier := CylinderMesh.new()
	pier.height = 1.0
	pier.top_radius = 0.5
	pier.bottom_radius = 0.62
	pier.radial_segments = 8
	pier.rings = 1
	var masonry := StandardMaterial3D.new()
	masonry.albedo_color = Color("917660")
	masonry.roughness = 0.94
	pier.material = masonry
	_piers = _make("BridgePiers", pier, null, false)
	_piers.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON
	_bridges.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON
	_stones = _make("FordStones", SceneryAssets.mesh("bank_stones/cobbles/LOD0"), stone, true)
	_landings = _make("FerryLandings", SceneryAssets.mesh("river_craft/landing/LOD0"), craft, true)
	_boats = _make("FerryBoats", SceneryAssets.mesh("river_craft/skiff/LOD0"), craft, true)
	_marks = _make("CrossingMarks", _mark_mesh(), null, false)
	for node in [_bridges, _stones, _landings, _boats]:
		_unlimit(node)


func _make(node_name: String, mesh: Mesh, mat: ShaderMaterial, scenery: bool) -> MultiMeshInstance3D:
	var inst := MultiMeshInstance3D.new()
	inst.name = node_name
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = not scenery
	mm.use_custom_data = scenery
	if mesh != null:
		mm.mesh = mesh
	inst.multimesh = mm
	if mat != null:
		inst.material_override = mat
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(inst)
	return inst


# Models stay drawn as far as the camera can be from them here: the near band's reach, no fade.
func _unlimit(node: MultiMeshInstance3D) -> void:
	node.set_instance_shader_parameter("lod_near", 0.0)
	node.set_instance_shader_parameter("lod_far", 100.0)
	node.set_instance_shader_parameter("foliage_blend", Vector2.ZERO)
	node.set_instance_shader_parameter("fade_out", 0.0)


# A flat mark lying on the ground, one unit across: a dot of its kind's colour in an inked ring, darker by
# night like the other marks of the map (crossing_mark.gdshader).
func _mark_mesh() -> ArrayMesh:
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	var n := 14
	for i in n:
		var a0 := TAU * i / n
		var a1 := TAU * (i + 1) / n
		verts.append(Vector3.ZERO)
		verts.append(Vector3(cos(a1), 0.0, sin(a1)) * 0.5)
		verts.append(Vector3(cos(a0), 0.0, sin(a0)) * 0.5)
		for k in 3:
			cols.append(Color.WHITE)
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = verts
	arrays[Mesh.ARRAY_COLOR] = cols
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_mark_mat = ShaderMaterial.new()
	_mark_mat.shader = load("res://assets/shaders/crossing_mark.gdshader")
	_mark_mat.render_priority = -26   # under the towns (society_view.gd): a crossing in a town must not hide its lights
	mesh.surface_set_material(0, _mark_mat)
	return mesh


func set_lighting(sun: Vector3, day_night: float) -> void:
	_mark_mat.set_shader_parameter("sun_dir", sun)
	_mark_mat.set_shader_parameter("day_night", day_night)


func set_routes_visible(show: bool) -> void:
	_show_marks = show
	_marks.visible = show and _marks.multimesh.instance_count > 0


func clear() -> void:
	_key = ""
	_placed_key = ""
	_placed = []
	_last_ms = -100000
	_ferries.clear()
	report = []
	if main and main.region_view:
		main.region_view.set_approach(PackedVector3Array())
	for node in [_bridges, _stones, _landings, _boats, _marks, _piers]:
		if node != null:
			node.multimesh.instance_count = 0


func _process(_delta: float) -> void:
	if main == null or not main.state.get("locked", false):
		return
	var t0 := Time.get_ticks_usec() if main.profiling else 0
	var now := Time.get_ticks_msec()
	_move_ferries(now)
	var changed: bool = main.rig.dist < MODEL_DIST and _revision != main.region_view.terrain_revision
	if _placing >= 0 and WorkerThreadPool.is_task_completed(_placing):
		WorkerThreadPool.wait_for_task_completion(_placing)
		_placing = -1
		_placed = _found
		changed = true
	if not changed and now - _last_ms < REFRESH_MS:
		if main.profiling:
			main._prof("crossing_frame", t0)
		return
	_last_ms = now
	_refresh()
	if main.profiling:
		main._prof("crossing_frame", t0)


# The crossings the simulation has, drawn where the camera can see them.
func _refresh() -> void:
	var dist: float = main.rig.dist
	if dist > MARK_DIST or not main.region_view.close:
		if _key != "off":
			clear()
			_key = "off"
		return
	var focus: Vector3 = (main.rig.target as Vector3).normalized()
	var planet_km: float = view._planet_km()
	_revision = main.region_view.terrain_revision
	var mark_km := clampf(dist * planet_km * 2.5, 20.0, MARK_KM)
	var crossings := _places_near(focus, mark_km, planet_km)
	var models := []
	var marks := []
	for c in crossings:
		var km := (c.dir as Vector3).angle_to(focus) * planet_km
		if dist <= MODEL_DIST and km <= SHOW_KM:
			models.append(c)
		if dist > MARK_HIDE and km <= mark_km:
			marks.append(c)
	var ids := PackedInt32Array()
	for c in models + marks:
		ids.append(int(c.cell) * 8 + int(c.kind) + (4 if bool(c.busy) else 0))
		ids.append(hash(c.dir))
	var key := "%s|%d|%d|%d" % [str(hash(ids)), int(log(maxf(dist, 1e-6)) * 3.0), int(view._exaggeration() * 100.0), models.size()]
	if not models.is_empty():
		key += "|%d" % _revision
	var origin: Vector3 = main.rig.world_origin
	var reanchor := origin != Vector3.ZERO and origin.distance_to(_draw_at) > SceneryView.REANCHOR
	if key == _key and focus.angle_to(_focus) * planet_km < SHOW_KM * 0.25 and not reanchor:
		return
	if reanchor:
		_draw_at = origin
	_key = key
	_focus = focus
	_dist = dist
	_build_models(models, planet_km)
	_build_marks(marks, planet_km)


# The crossings round `focus` on the drawn land, as last found. Where the roads or the rivers have changed, or the
# camera has gone some way, a worker finds them again (it may have to lay the roads first).
func _places_near(focus: Vector3, reach_km: float, planet_km: float) -> Array:
	var key := str(main.sim.get_crossing_places_key())
	if _placing < 0 and (key != _placed_key or reach_km > _placed_km
			or focus.angle_to(_placed_focus) * planet_km > _placed_km - reach_km):
		_placed_key = key
		_placed_focus = focus
		_placed_km = reach_km * 1.35
		_placing = WorkerThreadPool.add_task(_find_places.bind(focus, _placed_km), false, "river crossings")
	return _placed


func _find_places(focus: Vector3, reach_km: float) -> void:
	_found = main.sim.get_crossing_places(focus, reach_km)


func _exit_tree() -> void:
	if _placing >= 0:
		WorkerThreadPool.wait_for_task_completion(_placing)
		_placing = -1


func _build_marks(list: Array, planet_km: float) -> void:
	var known: Array = view._known()
	var dirs := PackedVector3Array()
	for c in list:
		dirs.append(c.dir)
	var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, view._exaggeration(), true) if not dirs.is_empty() else PackedVector3Array()
	var mm := _marks.multimesh
	mm.instance_count = list.size()
	var size := maxf(0.18, _dist * planet_km * 0.0085) / planet_km
	for i in list.size():
		var c: Dictionary = list[i]
		var p: Vector3 = placed[i] * (1.0 + 0.00002)
		var up := p.normalized()
		var fwd := up.cross(Vector3.RIGHT)
		if fwd.length() < 0.1:
			fwd = up.cross(Vector3.FORWARD)
		fwd = fwd.normalized()
		var right := up.cross(fwd).normalized()
		mm.set_instance_transform(i, Transform3D(Basis(right * size, up * size, fwd * size), p))
		mm.set_instance_color(i, _kind_colour(int(c.kind), bool(c.busy)))
	_marks.visible = _show_marks and not list.is_empty()


static func _kind_colour(kind: int, busy: bool) -> Color:
	var col := Color(0.86, 0.80, 0.62)         # a ford: pale gravel
	match kind:
		Kind.FERRY:
			col = Color(0.30, 0.62, 0.95)      # a ferry: blue
		Kind.BRIDGE:
			col = Color(0.55, 0.33, 0.16)      # a bridge: timber
		Kind.RAFT:
			col = Color(0.85, 0.30, 0.22)      # no crossing work: red
	return col if busy else col.lerp(Color(0.5, 0.5, 0.5), 0.35)


# Each crossing's models, laid across the river as the mask draws it.
func _build_models(list: Array, planet_km: float) -> void:
	var known: Array = view._known()
	var unit: float = SceneryAssets.KM_PER_M / planet_km
	var exag: float = view._exaggeration()
	var bridges := PackedFloat32Array()
	var stones := PackedFloat32Array()
	var landings := PackedFloat32Array()
	var piers: Array[Transform3D] = []
	var trail := PackedVector3Array()
	var deck := Vector4.ZERO
	var deck_at := Vector3.ZERO
	var nearest := INF
	_ferries.clear()
	report = []
	var spans := []
	var dirs := PackedVector3Array()
	for c in list:
		var span := _span_of(c, planet_km)
		spans.append(span)
		if span.is_empty():
			continue
		span["first"] = dirs.size()
		for p in span["dirs"]:
			dirs.append(p)
	var placed: PackedVector3Array = main.sim.surface_points(known[0], known[1], dirs, exag, true) if not dirs.is_empty() else PackedVector3Array()
	var at0 := _draw_at
	for i in list.size():
		var c: Dictionary = list[i]
		var span: Dictionary = spans[i]
		if span.is_empty():
			continue
		var f: int = span["first"]
		var a: Vector3 = placed[f]
		var b: Vector3 = placed[f + 1]
		var mid: Vector3 = placed[f + 2]
		var kind := int(c.kind)
		var width_m: float = float(span["half_km"]) * 2000.0
		report.append({"cell": c.cell, "kind": kind, "busy": c.busy, "width_m": width_m, "flow_km3": c.flow_km3,
			"api_width_m": c.width_m, "on_road": bool(c.get("on_road", false))})
		if kind != Kind.RAFT and mid.angle_to(_focus) < nearest:
			nearest = mid.angle_to(_focus)
			trail = _road_ends(c, span, planet_km) if bool(c.get("on_road", false)) else _old_track(span, planet_km)
			deck = Vector4.ZERO
			if kind == Kind.BRIDGE:
				var clearance := maxf(0.0, (a.lerp(b, 0.5) - mid).dot(mid.normalized()) / unit)
				var axis := b - a
				deck_at = a.normalized()
				deck = Vector4(axis.x, axis.y, axis.z, 1.0 + clearance)
		match kind:
			Kind.BRIDGE:
				var bays := maxi(1, ceili(a.distance_to(b) / (unit * 19.0)))
				for j in bays:
					var start := a.lerp(b, float(j) / bays)
					var end := a.lerp(b, float(j + 1) / bays)
					var segment := PlacesView._stretch_segment(start, end, unit, 14.0, 0.95, 1, float(c.cell % 97), 0.0)
					bridges.append_array(SimCore.offset_instances(segment, -at0))
					if j > 0:
						var foot: Vector3 = main.rig.surface_at(start.normalized())
						var basis := _basis_at(start, (b - a).normalized(), unit)
						var height := maxf(0.0, (start - foot).dot(start.normalized()) / unit)
						basis.x *= 5.2
						basis.y *= height + 1.5
						basis.z *= 2.35
						piers.append(Transform3D(basis, (foot - at0).lerp(start - at0, 0.5)))
			Kind.FORD:
				var count := clampi(int(ceil(width_m / STONE_STEP_M)), 3, 90)
				var line := PackedVector3Array()
				for k in count:
					var t := (float(k) + 0.5) / count
					var jitter := (fmod(float(c.cell * 7 + k * 13), 5.0) - 2.0) * 0.12
					line.append(a.lerp(b, t) + (b - a).normalized().cross(a.normalized()) * jitter * unit)
				line = main.sim.surface_points(known[0], known[1], line, exag, true)
				var s := unit * 1.1
				for k in line.size():
					var p: Vector3 = line[k]
					var basis := _basis_at(p, (b - a).normalized(), s * (0.8 + 0.4 * fmod(float(k * 31 + c.cell), 3.0) / 3.0))
					stones.append_array(_row(basis, p - p.normalized() * 0.15 * unit - at0, float(k), 8.0))
			Kind.FERRY:
				var across := (b - a).normalized()
				var s := unit * 3.0   # a jetty, drawn a little large so it reads from the bank
				landings.append_array(_row(_basis_at(a, across, s), a - at0, 1.0, 8.0))
				landings.append_array(_row(_basis_at(b, -across, s), b - at0, 2.0, 8.0))
				_ferries.append([a + across * 7.0 * unit, b - across * 7.0 * unit, mid, bool(c.busy), across, unit, int(c.cell)])
	main.region_view.set_approach(trail, deck, deck_at)
	_piers.position = at0
	_piers.multimesh.instance_count = piers.size()
	for i in piers.size():
		_piers.multimesh.set_instance_transform(i, piers[i])
		_piers.multimesh.set_instance_color(i, Color.WHITE)
	for node in [_bridges, _stones, _landings, _boats]:
		node.position = at0
	_bridges.multimesh.instance_count = int(bridges.size() / 16.0)
	if bridges.size() > 0:
		_bridges.multimesh.buffer = bridges
	_stones.multimesh.instance_count = int(stones.size() / 16.0)
	if stones.size() > 0:
		_stones.multimesh.buffer = stones
	_landings.multimesh.instance_count = int(landings.size() / 16.0)
	if landings.size() > 0:
		_landings.multimesh.buffer = landings
	_boats.multimesh.instance_count = _ferries.size()
	_move_ferries(Time.get_ticks_msec())


static func _basis_at(p: Vector3, fwd_hint: Vector3, s: float) -> Basis:
	var up := p.normalized()
	var fwd := (fwd_hint - up * fwd_hint.dot(up)).normalized()
	var right := up.cross(fwd).normalized()
	return Basis(right * s, up * s, fwd * s)


static func _row(basis: Basis, at: Vector3, seed: float, biome: float) -> PackedFloat32Array:
	return PackedFloat32Array([basis.x.x, basis.y.x, basis.z.x, at.x,
		basis.x.y, basis.y.y, basis.z.y, at.y,
		basis.x.z, basis.y.z, basis.z.z, at.z,
		-1.0, biome, seed, 0.0])


# A ferry's skiff: moored at its near landing, and crossing and returning while the simulation
# says the crossing carried goods.
func _move_ferries(now_ms: int) -> void:
	if _boats == null or _ferries.is_empty():
		return
	var mm := _boats.multimesh
	if mm.instance_count != _ferries.size():
		return
	for i in _ferries.size():
		var f: Array = _ferries[i]
		var a: Vector3 = f[0]
		var b: Vector3 = f[1]
		var t := 0.0
		if bool(f[3]):
			var phase := fmod(float(now_ms) / 1000.0 / FERRY_SECONDS + float(int(f[6]) % 7) * 0.13, 1.0)
			t = 1.0 - absf(2.0 * phase - 1.0)
			t = t * t * (3.0 - 2.0 * t)
		var p := a.lerp(b, t)
		# Along the crossing about the anchor: in planet space float32 would step the boat by 0.4 m.
		var local := (a - _boats.position).lerp(b - _boats.position, t)
		var up := p.normalized()
		local += up * (main.rig.surface_at(up) - p).dot(up)
		var across: Vector3 = f[4]
		var forward := across if (not bool(f[3]) or fmod(float(now_ms) / 1000.0 / FERRY_SECONDS, 1.0) < 0.5) else -across
		var basis := _basis_at(p, forward, float(f[5]))
		mm.set_instance_transform(i, Transform3D(basis, local + up * 0.1 * float(f[5])))
		mm.set_instance_custom_data(i, Color(-1.0, 8.0, float(i) * 0.37, 0.0))


# The river's width and the line across it where the way crosses, from the mask the player sees:
# the points just past each bank and the river's middle. Empty where the mask has no river here.
func _span_of(c: Dictionary, planet_km: float) -> Dictionary:
	var here: Vector3 = c.dir
	if bool(c.get("on_road", false)):
		# The road's own way over, where it comes to the river squarely enough.
		var a: Vector3 = c.a
		var b: Vector3 = c.b
		var chord := a.distance_to(b) * planet_km
		var wide := 2.0 * float(c.half_km)
		if wide > 0.0 and chord > 1e-4 and chord <= maxf(SQUARE_ENOUGH * wide, wide + 0.03):
			var along := (b - a).normalized()
			var past := (BRIDGE_ABUTMENT_M if c.kind == Kind.BRIDGE else 1.0) * SceneryAssets.KM_PER_M / planet_km
			return {"dirs": [(a - along * past).normalized(), (b + along * past).normalized(), here],
				"half_km": float(c.half_km), "across": (along - here * along.dot(here)).normalized()}
	var axis := ((c.far as Vector3) - here)
	axis = (axis - here * axis.dot(here)).normalized()
	var hit: Array = main.sim.river_nearest(here)
	if float(hit[0]) > 1.0e5 or int(hit[4]) < 0:
		return {}
	var middle: Vector3 = hit[2]
	var half_km := float(hit[3])
	if half_km <= 0.0:
		return {}
	# Across the river is the way from its middle to a point beside it, so a crooked reach is crossed squarely.
	var probe := (middle + axis * (half_km + 0.02) / planet_km).normalized()
	var beside: Array = main.sim.river_nearest(probe)
	var across: Vector3 = beside[1]
	if across.length() < 0.5 or int(beside[4]) < 0:
		across = axis
	across = (across - middle * across.dot(middle)).normalized()
	if across.dot(axis) < 0.0:
		across = -across
	half_km = maxf(half_km, float(beside[3]) if int(beside[4]) == int(hit[4]) else half_km)
	var margin := BRIDGE_ABUTMENT_M if c.kind == Kind.BRIDGE else 1.0
	var reach := (half_km + margin * SceneryAssets.KM_PER_M) / planet_km
	return {
		"dirs": [(middle - across * reach).normalized(), (middle + across * reach).normalized(), middle],
		"half_km": half_km, "across": across,
	}


# The ground worn at both ends of a crossing: the road's last stretch to the one, and from the other on. Where
# the road slants over the river and the crossing goes squarely, it turns to meet it.
func _road_ends(c: Dictionary, span: Dictionary, km: float) -> PackedVector3Array:
	var ends := [span.dirs[0], span.dirs[1]]
	var on_road := [c.a, c.b]
	if (ends[0] as Vector3).distance_squared_to(c.a) + (ends[1] as Vector3).distance_squared_to(c.b) \
			> (ends[1] as Vector3).distance_squared_to(c.a) + (ends[0] as Vector3).distance_squared_to(c.b):
		ends.reverse()
	var way: Vector3 = ((c.b as Vector3) - (c.a as Vector3)).normalized()
	var path := PackedVector3Array()
	for e in 2:
		var back := -way if e == 0 else way
		var from: Vector3 = on_road[e] + back * (0.13 / km)   # on the road, clear of the bank
		var lip: Vector3 = ends[e]
		var out: Vector3 = (lip - (span.dirs[2] as Vector3)).normalized()
		var leg := PackedVector3Array()
		for i in 8:
			var t := i / 7.0
			var elbow := lip + out * minf(0.05 / km, 0.4 * from.distance_to(lip))
			leg.append(from.lerp(elbow, t).lerp(elbow.lerp(lip, t), t).normalized())
		if e == 1:
			leg.reverse()
		path.append_array(leg)
	return path


# The track to a bridge no route uses any more: from the nearest settlement if one is close, and on past the
# far end until the grass has taken it back.
func _old_track(span: Dictionary, km: float) -> PackedVector3Array:
	var near := _approach(span, km)
	var centre: Vector3 = span.dirs[2]
	var path := PackedVector3Array()
	var side := 1
	if not near.is_empty():
		for i in range(0, 16, 2):
			path.append(near[i])
		path[7] = near[15]
		side = 1 - int((near[15] - centre).dot(span.across) > 0.0)
	else:
		path.append_array(_fading(span, 0, km))
		path.reverse()
	path.append_array(_fading(span, side, km))
	return path


# Eight points out from one end of a crossing, winding a little, some 700 m.
func _fading(span: Dictionary, side: int, km: float) -> PackedVector3Array:
	var lip: Vector3 = span.dirs[side]
	var out: Vector3 = (lip - (span.dirs[2] as Vector3)).normalized()
	var beside := lip.cross(out).normalized()
	var lean := 1.0 if fposmod(lip.x * 7919.0, 1.0) < 0.5 else -1.0
	var path := PackedVector3Array()
	for i in 8:
		var far := 0.1 * i
		path.append((lip + (out * far + beside * lean * 0.11 * sin(far * 5.0)) / km).normalized())
	return path


# Local wear between a nearby settlement and the nearer end of a real
# crossing. Never extend the trade graph or draw a second water crossing.
func _approach(span: Dictionary, km: float) -> PackedVector3Array:
	var centre: Vector3 = span.dirs[2]
	var site := Vector3.ZERO
	var limit := 4.0 / km
	for point: Vector3 in view.village_sites.values():
		var gap := centre.angle_to(point)
		if gap < limit:
			site = point
			limit = gap
	var path := PackedVector3Array()
	if site == Vector3.ZERO:
		return path
	var across: Vector3 = span.across
	var side := int((site - centre).dot(across) > 0.0)
	var lip: Vector3 = span.dirs[side]
	var away := (lip - centre).normalized()
	var turn := (lip + away * minf(0.086 / km, limit * 0.4)).normalized()
	var start := site.move_toward(turn, minf(0.042 / km, limit * 0.15))
	for i in 15:
		var t := i / 14.0
		# Approach through an easy bend, tangent to the landing at the end.
		var elbow := turn + away * minf(0.057 / km, limit * 0.16)
		var curve := start.lerp(elbow, t).lerp(elbow.lerp(turn, t), t)
		var bend := away * (0.013 / km * sin(t * TAU * 1.5) * sin(t * PI))
		var d := (curve + bend).normalized()
		var hit: Array = main.sim.river_nearest(d)
		if hit[0] < 0.035:
			d = (d + (hit[1] as Vector3) * (0.035 - float(hit[0])) / km).normalized()
		path.append(d)
	path.append((lip + away * 0.004 / km).normalized())
	for i in range(1, path.size()):
		if PlacesView._road_over_river(main.sim, path[i - 1], path[i], 0.002 / km, 0.001):
			return PackedVector3Array()
	return path
