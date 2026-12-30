# Truthful close-up town & dock activity driven strictly by SimCore TownFlow
# state (imported cargo between dock and storehouse when sea trade is open;
# zero dock-to-town import traffic when storms close the sea; continued local
# workshop/storehouse distribution and villager movement while towns endure).
class_name TownActivityView
extends Node3D

const CART_LOD0_KM := 2.0
const CART_LOD1_KM := 7.0
const CART_BLEND0_KM := 0.3
const CART_BLEND1_KM := 1.0
const CART_FADE_KM := 1.5
const PERSON_LOD0_KM := 0.8
const PERSON_LOD1_KM := 3.0
const PERSON_BLEND0_KM := 0.15
const PERSON_BLEND1_KM := 0.45
const PERSON_FADE_KM := 0.6

var main: Node
var view: Node
var drive := -1.0  # fixed-step capture drive (-1: follow simulation play/pause time)

var street: StreetLife     # the place the camera is close to: its people, as they are living it
var _phase := 0.0
var _import_carts: MultiMeshInstance3D
var _import_carts_lod1: MultiMeshInstance3D
var _local_carts: MultiMeshInstance3D
var _local_carts_lod1: MultiMeshInstance3D
var _import_porters: MultiMeshInstance3D
var _import_porters_lod1: MultiMeshInstance3D
var _local_porters: MultiMeshInstance3D
var _local_porters_lod1: MultiMeshInstance3D
var _villagers: MultiMeshInstance3D
var _villagers_lod1: MultiMeshInstance3D

var _cached_serial := -1
var _cached_geo := ""
var _ranges_key := ""
var _town_paths := {}  # gid -> {serial, import_pts, import_lifts, local_routes, villager_routes, counts}
var _last_cam := Vector3.ZERO
var _last_forward := Vector3.ZERO
var _gather_cam := Vector3.ZERO
var _gather_forward := Vector3.ZERO
var _last_phase := -1.0
var _step_ms := 0
var _last_serial := -1
var _last_rk := ""
var _last_geo := ""
var _actor_bounds: Array[AABB] = []
var _actor_nodes: Array[MultiMeshInstance3D] = []
var _meshes: Array[MultiMesh] = []
var _candidates := []
var _town_ids := []
var _town_centres := PackedVector3Array()
var _town_radii := PackedFloat32Array()
var _candidate_planes: Array[Plane] = []
var _gather_pending := false


func setup(main_node: Node, society_view: Node) -> void:
	main = main_node
	view = society_view
	name = "TownActivity"
	var mat := SceneryAssets.material(main, 5)
	_import_carts = _make_mm("ImportCarts", SceneryAssets.mesh("vehicles/cart_import/LOD0"), mat)
	_import_carts_lod1 = _make_mm("ImportCartsLOD1", _lod1_or_lod0("vehicles/cart_import"), mat)
	_local_carts = _make_mm("LocalCarts", SceneryAssets.mesh("vehicles/cart_local/LOD0"), mat)
	_local_carts_lod1 = _make_mm("LocalCartsLOD1", _lod1_or_lod0("vehicles/cart_local"), mat)
	_import_porters = _make_mm("ImportPorters", SceneryAssets.mesh("people/porter_import/LOD0"), mat)
	_import_porters_lod1 = _make_mm("ImportPortersLOD1", _lod1_or_lod0("people/porter_import"), mat)
	_local_porters = _make_mm("LocalPorters", SceneryAssets.mesh("people/porter_local/LOD0"), mat)
	_local_porters_lod1 = _make_mm("LocalPortersLOD1", _lod1_or_lod0("people/porter_local"), mat)
	_villagers = _make_mm("Villagers", SceneryAssets.mesh("people/villager/LOD0"), mat)
	_villagers_lod1 = _make_mm("VillagersLOD1", _lod1_or_lod0("people/villager"), mat)
	for pair in [[_import_carts, _import_carts_lod1], [_import_porters, _import_porters_lod1],
			[_local_carts, _local_carts_lod1], [_local_porters, _local_porters_lod1], [_villagers, _villagers_lod1]]:
		_actor_bounds.append(AssetClearance.lod_bounds(pair[0], pair[1]))
		for node in pair:
			_actor_nodes.append(node)
			_meshes.append(node.multimesh)
	_set_ranges()
	street = StreetLife.new()
	add_child(street)
	street.setup(main, view)


static func _lod1_or_lod0(prefix: String) -> Mesh:
	var m := SceneryAssets.mesh(prefix + "/LOD1")
	return m if m != null else SceneryAssets.mesh(prefix + "/LOD0")


func apply_quality() -> void:
	_last_phase = -1.0
	_set_ranges()


func _set_ranges() -> void:
	var pkm := float(view._planet_km()) if view else 6371.0
	var rs := GraphicsQuality.range_scale()
	_ranges_key = "%.1f|%.2f" % [pkm, rs]
	for pair in [
		[_import_carts, _import_carts_lod1, CART_LOD0_KM, CART_LOD1_KM, CART_BLEND0_KM, CART_BLEND1_KM, CART_FADE_KM],
		[_local_carts, _local_carts_lod1, CART_LOD0_KM, CART_LOD1_KM, CART_BLEND0_KM, CART_BLEND1_KM, CART_FADE_KM],
		[_import_porters, _import_porters_lod1, PERSON_LOD0_KM, PERSON_LOD1_KM, PERSON_BLEND0_KM, PERSON_BLEND1_KM, PERSON_FADE_KM],
		[_local_porters, _local_porters_lod1, PERSON_LOD0_KM, PERSON_LOD1_KM, PERSON_BLEND0_KM, PERSON_BLEND1_KM, PERSON_FADE_KM],
		[_villagers, _villagers_lod1, PERSON_LOD0_KM, PERSON_LOD1_KM, PERSON_BLEND0_KM, PERSON_BLEND1_KM, PERSON_FADE_KM],
	]:
		var n0: MultiMeshInstance3D = pair[0]
		var n1: MultiMeshInstance3D = pair[1]
		var d0 := float(pair[2]) * rs
		var d1 := float(pair[3]) * rs
		var b0 := float(pair[4]) * rs
		var b1 := float(pair[5]) * rs
		var fo := float(pair[6]) * rs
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


func _make_mm(node_name: String, m: Mesh, mat: ShaderMaterial) -> MultiMeshInstance3D:
	var inst := MultiMeshInstance3D.new()
	inst.name = node_name
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = false
	mm.use_custom_data = true
	if m != null:
		mm.mesh = m
	inst.multimesh = mm
	inst.material_override = mat
	inst.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	inst.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(inst)
	return inst


func clear() -> void:
	_cached_serial = -1
	_cached_geo = ""
	_gather_pending = false
	_town_paths.clear()
	_clear_counts()


func forget_layout() -> void:
	_candidates.clear()
	_cached_serial = -1
	_cached_geo = ""
	_last_phase = -1.0
	_gather_cam = Vector3.ZERO
	_gather_forward = Vector3.ZERO
	_gather_pending = false
	_town_paths.clear()


func _clear_counts() -> void:
	street.clear()
	_candidates.clear()
	_last_phase = -1.0
	for inst in [_import_carts, _import_carts_lod1, _local_carts, _local_carts_lod1,
			_import_porters, _import_porters_lod1, _local_porters, _local_porters_lod1,
			_villagers, _villagers_lod1]:
		if inst != null and inst.multimesh != null:
			inst.multimesh.instance_count = 0
			inst.visible = false


func _process(delta: float) -> void:
	var t0 := Time.get_ticks_usec()
	_update(delta)
	main._prof("town_activity", t0)


func _update(delta: float) -> void:
	if not view.visible or not main.region_view.close or view.zoom_band() == 2:
		_clear_counts()
		return
	var cam: Camera3D = main.rig.camera
	var places: PlacesView = view.places
	if cam == null or places == null or places.town_layouts.is_empty():
		_clear_counts()
		return

	var moving := false
	if drive >= 0.0:
		_phase += drive * 0.22
		moving = true
	elif not main.state.get("paused", true) and not UiMotion.reduced():
		_phase += minf(delta, 0.1) * 0.22
		moving = true

	var was := street.focus
	street.drive = drive
	street.update(delta)
	if street.focus != was:
		_last_phase = -1.0   # the plain walkers leave the place to its own people, or take it back

	var known: Array = view._known()
	var exag: float = view._exaggeration()
	var planet_km: float = view._planet_km()
	var rs := GraphicsQuality.range_scale()
	if main.rig.dist * planet_km > (CART_LOD1_KM + CART_BLEND1_KM + 6.0) * rs:
		if _last_phase >= 0.0:
			_clear_counts()
		return
	var rk := "%.1f|%.2f" % [planet_km, rs]
	if rk != _ranges_key:
		_set_ranges()
	var geo := "%.3f|%d|%d" % [exag,
		int(main.state.get("society", {}).get("land_serial", 0)), view.river_geometry_serial]
	if geo != _cached_geo:
		_cached_geo = geo
		_town_paths.clear()
	if places.layouts_serial != _cached_serial:
		_cached_serial = places.layouts_serial
		_town_ids = places.town_layouts.keys()
		_town_centres.clear()
		_town_radii.clear()
		for gid in _town_ids:
			var layout: Dictionary = places.town_layouts[gid]
			_town_centres.append(layout.get("site", Vector3.ZERO))
			# A port route may run all the way to a remote quay. Leave
			# those in the candidate set for individual actor tests.
			_town_radii.append(2.0 if layout.has("quay_pos") else 38.0 / planet_km)
		for gid in _town_paths.keys():
			if not is_same(_town_paths[gid].layout, places.town_layouts.get(gid)):
				_town_paths.erase(gid)

	var cp: Vector3 = main.rig.eye()
	var fwd := cam.global_basis.z
	var cam_still := cp.distance_to(_last_cam) * planet_km < 1.5 * rs and fwd.dot(_last_forward) > CameraCull.TURN_DOT
	var state_same := _last_serial == places.layouts_serial and _last_rk == rk and _last_geo == geo
	if not moving and _last_phase == _phase and state_same and cam_still and not _gather_pending:
		return
	var now_ms := Time.get_ticks_msec()
	if moving and drive < 0.0 and _last_phase >= 0.0 and state_same and cam_still and not _gather_pending and now_ms - _step_ms < 33:
		return
	_step_ms = now_ms
	var planes: Array[Plane] = main.rig.frustum()
	var sea: float = 1.0 + float(main.state.params.ocean_level_m) * exag / (planet_km * 1000.0)
	var cam_moved := _gather_cam == Vector3.ZERO or cp.distance_to(_gather_cam) * planet_km >= 1.0 * rs \
			or fwd.dot(_gather_forward) <= CameraCull.TURN_DOT
	if _gather_pending or _last_phase < 0.0 or _last_serial != places.layouts_serial or rk != _last_rk or geo != _last_geo or cam_moved:
		_candidate_planes = planes
		_last_cam = cp
		_last_forward = fwd
		_gather_cam = cp
		_gather_forward = fwd
		_last_serial = places.layouts_serial
		_last_rk = rk
		_last_geo = geo
		_gather(places, cp, planes, known, exag, planet_km, rs, drive < 0.0 and not main.state.get("paused", false))
	_last_phase = _phase
	# The walkers and carts are drawn about the floating origin (exact in float32): about it the core
	# moves them smoothly, where in planet space float32 would step them along by 0.4 m.
	var anchor: Vector3 = main.rig.world_origin
	var counts: PackedInt32Array = main.sim.step_town_activity(_candidates, _actor_bounds, _meshes,
		_phase, moving, planet_km, sea, cp, planes, CameraCull.TURN_MARGIN, anchor)
	for i in counts.size():
		_actor_nodes[i].position = anchor
		_actor_nodes[i].visible = counts[i] > 0


# The camera selects the towns and their detail levels. Motion along the
# selected paths and collision checks run together on the native spatial grid.
func _gather(places: PlacesView, cp: Vector3, planes: Array[Plane], known: Array, exag: float, planet_km: float, rs: float, budgeted := false) -> void:
	_candidates.clear()
	_gather_pending = false
	var cart_cull := (CART_LOD1_KM + CART_BLEND1_KM + 1.5) * rs
	var cart_lod0_max := (CART_LOD0_KM + CART_BLEND0_KM + 1.5) * rs
	var cart_lod1_min := maxf(0.0, (CART_LOD0_KM - CART_BLEND0_KM - 1.5) * rs)
	var person_cull := (PERSON_LOD1_KM + PERSON_BLEND1_KM + 1.5) * rs
	var person_lod0_max := (PERSON_LOD0_KM + PERSON_BLEND0_KM + 1.5) * rs
	var person_lod1_min := maxf(0.0, (PERSON_LOD0_KM - PERSON_BLEND0_KM - 1.5) * rs)

	var visible_towns := SimCore.spheres_in_view(planes, cp, CameraCull.TURN_MARGIN, _town_centres, _town_radii)
	var ranked: Array = []
	for i in visible_towns[0]:
		var site := _town_centres[i]
		if site == Vector3.ZERO:
			continue
		var town_d := cp.distance_to(site) * planet_km
		if town_d > cart_cull:
			continue
		ranked.append([town_d, i])
	if ranked.size() > 1:
		ranked.sort_custom(func(a: Array, b: Array) -> bool: return float(a[0]) < float(b[0]))
	if ranked.size() > 24:
		ranked.resize(24)
	var t_gather := Time.get_ticks_usec()
	var built_uncached := 0
	for entry: Array in ranked:
		var town_d: float = entry[0]
		var i: int = entry[1]
		var gid: int = _town_ids[i]
		var layout: Dictionary = places.town_layouts[gid]
		if not _town_paths.has(gid):
			if budgeted and built_uncached > 0 and (built_uncached >= 2 or Time.get_ticks_usec() - t_gather >= 600):
				_gather_pending = true
				continue
			built_uncached += 1
		var paths: Dictionary = _get_town_paths(gid, layout, known, exag, planet_km)
		var biome := int(layout.get("biome", 8))
		var pop := float(layout.get("pop", 0.0))
		var want_c0 := town_d <= cart_lod0_max
		var want_c1 := town_d >= cart_lod1_min
		var want_ppl := town_d <= person_cull
		var want_p0 := want_ppl and town_d <= person_lod0_max
		var want_p1 := want_ppl and town_d >= person_lod1_min

		var villagers := clampi(int(round(sqrt(pop) * 0.24)), 2, 7) if pop >= 20.0 else 0
		if gid == street.focus:
			villagers = 0
			paths = paths.duplicate()
			paths.n_lp = 0
			if not street.cart_ways.is_empty():
				paths.local_routes = street.cart_ways
		_candidates.append({"id": gid, "paths": paths, "biome": biome, "villagers": villagers,
			"cart0": want_c0, "cart1": want_c1, "person0": want_p0, "person1": want_p1})


static func _land_span(dirs: PackedVector3Array, a: Vector3, b: Vector3, planet_km: float) -> Array:
	var start := dirs.size()
	var steps := clampi(ceili(a.angle_to(b) * planet_km / 0.6), 1, 32)
	for i in steps + 1:
		dirs.append(a.slerp(b, float(i) / steps))
	return [start, steps + 1]


func _get_town_paths(gid: int, layout: Dictionary, known: Array, exag: float, planet_km: float) -> Dictionary:
	if _town_paths.has(gid):
		return _town_paths[gid]
	var dirs := PackedVector3Array()
	var imp_span := [0, 0]
	var imp_lifts := PackedFloat32Array()

	# Build dock -> quay warehouse -> dock road -> storehouse path.
	if layout.has("quay_pos") and layout.has("storehouse_pos"):
		var raw := PackedVector3Array()
		var p_shore: Vector3 = layout.get("port_shore", layout["quay_pos"])
		var p_tip: Vector3 = layout.get("pier_tip", p_shore)
		var q_pos: Vector3 = layout["quay_pos"]
		var qw_pos: Vector3 = layout.get("quay_warehouse_pos", q_pos)
		var dock_rd: PackedVector3Array = layout.get("dock_road", PackedVector3Array())
		var st_pos: Vector3 = layout["storehouse_pos"]
		raw.append(p_shore.slerp(p_tip, 0.35).normalized())
		raw.append(q_pos)
		raw.append(qw_pos)
		for pt in dock_rd:
			raw.append(pt)
		raw.append(st_pos)
		var start := dirs.size()
		for i in raw.size():
			var d := raw[i].normalized()
			dirs.append(d)
			var extra_m := 0.0
			if i == 0:
				extra_m = 0.78
			elif i == 1:
				extra_m = 0.62
			elif i >= 3 and main.sim.river_clearance(d) < 0.04:
				extra_m = 1.4  # cross atop stone bridge arch
			imp_lifts.append(extra_m)
		imp_span = [start, dirs.size() - start]

	var loc_spans: Array = []
	var st_pt: Vector3 = layout.get("storehouse_pos", layout.get("site", Vector3.ZERO))
	var sq_pt: Vector3 = layout.get("square_pos", st_pt)
	var ws_list: Array = layout.get("workshops", [])
	var homes: Array = layout.get("homes", [])
	if st_pt != Vector3.ZERO:
		for wdir in ws_list:
			loc_spans.append(_land_span(dirs, st_pt, (wdir as Vector3).normalized(), planet_km))
		if st_pt.angle_to(sq_pt) * planet_km > 0.002:
			loc_spans.append(_land_span(dirs, st_pt, sq_pt, planet_km))
		for i in mini(homes.size(), 4):
			loc_spans.append(_land_span(dirs, st_pt, (homes[i] as Vector3).normalized(), planet_km))

	var vil_spans: Array = []
	if sq_pt != Vector3.ZERO:
		for i in homes.size():
			vil_spans.append(_land_span(dirs, (homes[i] as Vector3).normalized(), sq_pt, planet_km))

	var pts := PackedVector3Array()
	if not dirs.is_empty():
		pts = main.sim.surface_points(known[0], known[1], dirs, exag, true)

	var import_pts := PackedVector3Array()
	if imp_span[1] >= 2 and pts.size() >= imp_span[0] + imp_span[1]:
		for i in imp_span[1]:
			import_pts.append(pts[imp_span[0] + i])
	var local_routes: Array = []
	for sp in loc_spans:
		if pts.size() >= sp[0] + sp[1]:
			var arr := PackedVector3Array()
			for i in sp[1]:
				arr.append(pts[sp[0] + i])
			local_routes.append(arr)
	var villager_routes: Array = []
	for sp in vil_spans:
		if pts.size() >= sp[0] + sp[1]:
			var arr := PackedVector3Array()
			for i in sp[1]:
				arr.append(pts[sp[0] + i])
			villager_routes.append(arr)

	var act: Dictionary = layout.get("act", {})
	var pin := PlacesView._sum_arr(act.get("port_sea_in", PackedFloat64Array()))
	var pout := PlacesView._sum_arr(act.get("port_sea_out", PackedFloat64Array()))
	var port_flow := pin + pout
	var busy_port := bool(layout.get("busy_port", false))
	var storm_closed := bool(layout.get("storm_closed", false)) or bool(act.get("sea_closed_by_storm", false))
	var made_sum := PlacesView._sum_arr(act.get("season_made", PackedFloat64Array()))
	var used_sum := PlacesView._sum_arr(act.get("season_used", PackedFloat64Array()))
	var draw_sum := PlacesView._sum_arr(act.get("reserve_draw", PackedFloat64Array()))
	var storm_draw := int(act.get("storm_draw_goods", 0)) != 0
	var local_shift := bool(act.get("local_work_shift", false))
	var boost := 1 if (storm_draw or local_shift) else 0
	var out := {
		"import_pts": import_pts,
		"import_lifts": imp_lifts,
		"local_routes": local_routes,
		"villager_routes": villager_routes,
		"do_import": busy_port and not storm_closed and port_flow > 0.5,
		"outbound": pout > pin,
		"n_ic": clampi(1 + int(log(1.0 + port_flow) / log(6.0)), 1, 4),
		"n_ip": clampi(2 + int(log(1.0 + port_flow) / log(5.0)), 2, 5),
		"do_local": used_sum > 0.5 or made_sum > 0.5 or draw_sum > 0.5,
		"n_lc": clampi(1 + int(log(1.0 + used_sum + made_sum) / log(12.0)) + boost, 1, 4),
		"n_lp": clampi(2 + int(sqrt(used_sum + made_sum) * 0.16) + boost, 2, 6),
	}
	out.layout = layout
	_town_paths[gid] = out
	return out
