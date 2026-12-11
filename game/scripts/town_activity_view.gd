# Truthful close-up town & dock activity driven strictly by SimCore TownFlow
# state (imported cargo between dock and storehouse when sea trade is open;
# zero dock-to-town import traffic when storms close the sea; continued local
# workshop/storehouse distribution and villager movement while towns endure).
class_name TownActivityView
extends Node3D

const CART_LOD0_KM := 65.0
const CART_LOD1_KM := 190.0
const CART_BLEND0_KM := 10.0
const CART_BLEND1_KM := 35.0
const CART_FADE_KM := 30.0
const PERSON_LOD0_KM := 50.0
const PERSON_LOD1_KM := 140.0
const PERSON_BLEND0_KM := 8.0
const PERSON_BLEND1_KM := 25.0
const PERSON_FADE_KM := 25.0
const MAX_ACTORS := 160
const PER_TOWN_CAP := 24

var main: Node
var view: Node
var drive := -1.0  # fixed-step capture drive (-1: follow simulation play/pause time)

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
var _last_phase := -1.0
var _last_serial := -1
var _last_rk := ""
var _last_geo := ""
var _actor_bounds: Array[AABB] = []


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
	_set_ranges()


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
	_town_paths.clear()
	_clear_counts()


func forget_layout() -> void:
	_cached_serial = -1
	_cached_geo = ""
	_last_phase = -1.0
	_town_paths.clear()


func sync(_state: Dictionary) -> void:
	pass


func _clear_counts() -> void:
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
	if not view.visible or not main.region_view.active or view.zoom_band() == 2:
		_clear_counts()
		return
	var cam: Camera3D = main.region_view.camera
	var places: PlacesView = view.places
	if cam == null or places == null or places.town_layouts.is_empty():
		_clear_counts()
		return

	var moving := false
	if drive >= 0.0:
		_phase += drive
		moving = true
	elif not main.state.get("paused", true) and not UiMotion.reduced():
		_phase += minf(delta, 0.1) * 0.22
		moving = true

	var known: Array = view._known()
	var exag: float = view._exaggeration()
	var planet_km: float = view._planet_km()
	var rs := GraphicsQuality.range_scale()
	var rk := "%.1f|%.2f" % [planet_km, rs]
	if rk != _ranges_key:
		_set_ranges()
	var geo := "%s|%.1f|%.3f|%d|%d" % [str(known[0]), float(known[1]), exag,
		int(main.state.get("society", {}).get("land_serial", 0)), view.river_mask.serial]
	if geo != _cached_geo or places.layouts_serial != _cached_serial:
		_cached_geo = geo
		_cached_serial = places.layouts_serial
		_town_paths.clear()

	var cp := cam.global_position
	if not moving and _last_phase == _phase and _last_serial == places.layouts_serial \
			and _last_rk == rk and _last_geo == geo and cp.distance_to(_last_cam) * planet_km < 13.0 * rs \
			and cam.global_basis.z.dot(_last_forward) > CameraCull.TURN_DOT:
		return
	_last_cam = cp
	_last_forward = cam.global_basis.z
	var planes := cam.get_frustum()
	var actor_radius := 1.5 / planet_km
	var occupied := AssetClearance.new(2.0 / planet_km)
	var solids: AssetClearance = places.solid_clearance
	var rivers: RiverMask = view.river_mask
	var sea: float = 1.0 + float(main.state.get("params", {}).get("ocean_level_m", 0.0)) * exag / (planet_km * 1000.0)
	_last_phase = _phase
	_last_serial = places.layouts_serial
	_last_rk = rk
	_last_geo = geo
	var unit := SceneryAssets.KM_PER_M * PlacesView.PLACE_SCALE / planet_km
	var cart_s := unit * 1.15
	var person_s := unit * 1.12

	var cart_cull := (CART_LOD1_KM + CART_BLEND1_KM + 20.0) * rs
	var cart_lod0_max := (CART_LOD0_KM + CART_BLEND0_KM + 20.0) * rs
	var cart_lod1_min := maxf(0.0, (CART_LOD0_KM - CART_BLEND0_KM - 20.0) * rs)
	var person_cull := (PERSON_LOD1_KM + PERSON_BLEND1_KM + 20.0) * rs
	var person_lod0_max := (PERSON_LOD0_KM + PERSON_BLEND0_KM + 20.0) * rs
	var person_lod1_min := maxf(0.0, (PERSON_LOD0_KM - PERSON_BLEND0_KM - 20.0) * rs)

	var icarts0: Array = []
	var icarts1: Array = []
	var lcarts0: Array = []
	var lcarts1: Array = []
	var iporters0: Array = []
	var iporters1: Array = []
	var lporters0: Array = []
	var lporters1: Array = []
	var vils0: Array = []
	var vils1: Array = []
	var total := 0

	for gid in places.town_layouts:
		if total >= MAX_ACTORS:
			break
		var layout: Dictionary = places.town_layouts[gid]
		var site: Vector3 = layout.get("site", Vector3.ZERO)
		if site == Vector3.ZERO:
			continue
		var town_d := cp.distance_to(site) * planet_km
		if town_d > cart_cull:
			continue
		var paths: Dictionary = _get_town_paths(gid, layout, known, exag, planet_km)
		var act: Dictionary = layout.get("act", {})
		var biome := int(layout.get("biome", 8))
		var pop := float(layout.get("pop", 0.0))
		var town_used := 0
		var want_c0 := town_d <= cart_lod0_max
		var want_c1 := town_d >= cart_lod1_min
		var want_ppl := town_d <= person_cull
		var want_p0 := want_ppl and town_d <= person_lod0_max
		var want_p1 := want_ppl and town_d >= person_lod1_min

		# 1. Dock <-> town sea-cargo carts & porters (strictly open busy ports only; ZERO in storms).
		var imp_pts: PackedVector3Array = paths.get("import_pts", PackedVector3Array())
		if bool(paths["do_import"]) and imp_pts.size() >= 2:
			var imp_lifts: PackedFloat32Array = paths.get("import_lifts", PackedFloat32Array())
			var outbound := bool(paths["outbound"])
			var n_ic := int(paths["n_ic"])
			var n_ip := int(paths["n_ip"])
			for k in n_ic:
				if total >= MAX_ACTORS or town_used >= PER_TOWN_CAP:
					break
				var u := _loop_u(_phase * 0.45, k, n_ic, 0.07)
				var forward := not outbound
				var prog := u if forward else 1.0 - u
				var xf := _place_on_poly(imp_pts, imp_lifts, prog, cart_s, not forward, 0.35 / planet_km, 0.04, unit)
				if not CameraCull.includes(planes, cp, xf.origin, actor_radius) \
						or not _clear_actor(xf, _actor_bounds[0], occupied, solids, null, 0.0, planet_km):
					continue
				var row := [xf, biome, PlacesView._hash(int(gid) * 131 + k, 11)]
				if want_c0:
					icarts0.append(row)
				if want_c1:
					icarts1.append(row)
				total += 1
				town_used += 1
			if want_ppl:
				for k in n_ip:
					if total >= MAX_ACTORS or town_used >= PER_TOWN_CAP:
						break
					var u := _loop_u(_phase * 0.65, k, n_ip, 0.19)
					var forward := not outbound
					var prog := u if forward else 1.0 - u
					var bob := absf(sin((_phase * 22.0 + float(k) * 1.7) * TAU)) * 0.14 if moving else 0.0
					var xf := _place_on_poly(imp_pts, imp_lifts, prog, person_s, not forward, -0.35 / planet_km, bob, unit)
					if not CameraCull.includes(planes, cp, xf.origin, actor_radius) \
							or not _clear_actor(xf, _actor_bounds[1], occupied, solids, null, 0.0, planet_km):
						continue
					var row := [xf, biome, PlacesView._hash(int(gid) * 131 + k, 23)]
					if want_p0:
						iporters0.append(row)
					if want_p1:
						iporters1.append(row)
					total += 1
					town_used += 1

		# 2. Internal town distribution: storehouse <-> workshops / homes / square (continues during storms).
		var loc_routes: Array = paths.get("local_routes", [])
		if bool(paths["do_local"]) and not loc_routes.is_empty():
			var n_lc := int(paths["n_lc"])
			var n_lp := int(paths["n_lp"])
			for k in n_lc:
				if total >= MAX_ACTORS or town_used >= PER_TOWN_CAP:
					break
				var r_pts: PackedVector3Array = loc_routes[k % loc_routes.size()]
				var u := _shuttle_u(_phase * 0.55, k, n_lc, 0.11)
				var back := u > 0.5
				var prog := (u * 2.0) if not back else (2.0 - u * 2.0)
				var xf := _place_on_poly(r_pts, PackedFloat32Array(), prog, cart_s, back, 0.25 / planet_km, 0.04, unit)
				if not CameraCull.includes(planes, cp, xf.origin, actor_radius) \
						or not _clear_actor(xf, _actor_bounds[2], occupied, solids, rivers, sea, planet_km):
					continue
				var row := [xf, biome, PlacesView._hash(int(gid) * 131 + k, 37)]
				if want_c0:
					lcarts0.append(row)
				if want_c1:
					lcarts1.append(row)
				total += 1
				town_used += 1
			if want_ppl:
				for k in n_lp:
					if total >= MAX_ACTORS or town_used >= PER_TOWN_CAP:
						break
					var r_pts: PackedVector3Array = loc_routes[(k + 1) % loc_routes.size()]
					var u := _shuttle_u(_phase * 0.78, k, n_lp, 0.29)
					var back := u > 0.5
					var prog := (u * 2.0) if not back else (2.0 - u * 2.0)
					var bob := absf(sin((_phase * 22.0 + float(k) * 2.3) * TAU)) * 0.14 if moving else 0.0
					var xf := _place_on_poly(r_pts, PackedFloat32Array(), prog, person_s, back, -0.22 / planet_km, bob, unit)
					if not CameraCull.includes(planes, cp, xf.origin, actor_radius) \
							or not _clear_actor(xf, _actor_bounds[3], occupied, solids, rivers, sea, planet_km):
						continue
					var row := [xf, biome, PlacesView._hash(int(gid) * 131 + k, 41)]
					if want_p0:
						lporters0.append(row)
					if want_p1:
						lporters1.append(row)
					total += 1
					town_used += 1

		# 3. Everyday town life: residents walking between homes and town square.
		var vil_routes: Array = paths.get("villager_routes", [])
		if want_ppl and not vil_routes.is_empty() and pop >= 20.0:
			var n_v := clampi(int(round(sqrt(pop) * 0.24)), 2, 7)
			for k in n_v:
				if total >= MAX_ACTORS or town_used >= PER_TOWN_CAP:
					break
				var r_pts: PackedVector3Array = vil_routes[k % vil_routes.size()]
				var u := _shuttle_u(_phase * 0.62, k, n_v, 0.37)
				var back := u > 0.5
				var prog := (u * 2.0) if not back else (2.0 - u * 2.0)
				var bob := absf(sin((_phase * 20.0 + float(k) * 3.1) * TAU)) * 0.12 if moving else 0.0
				var xf := _place_on_poly(r_pts, PackedFloat32Array(), prog, person_s * 0.96, back, 0.18 / planet_km, bob, unit)
				if not CameraCull.includes(planes, cp, xf.origin, actor_radius) \
						or not _clear_actor(xf, _actor_bounds[4], occupied, solids, rivers, sea, planet_km):
					continue
				var row := [xf, biome, PlacesView._hash(int(gid) * 131 + k, 53)]
				if want_p0:
					vils0.append(row)
				if want_p1:
					vils1.append(row)
				total += 1
				town_used += 1

	_apply_mm(_import_carts, icarts0)
	_apply_mm(_import_carts_lod1, icarts1)
	_apply_mm(_local_carts, lcarts0)
	_apply_mm(_local_carts_lod1, lcarts1)
	_apply_mm(_import_porters, iporters0)
	_apply_mm(_import_porters_lod1, iporters1)
	_apply_mm(_local_porters, lporters0)
	_apply_mm(_local_porters_lod1, lporters1)
	_apply_mm(_villagers, vils0)
	_apply_mm(_villagers_lod1, vils1)


static func _clear_actor(xf: Transform3D, model: AABB, occupied: AssetClearance,
		solids: AssetClearance, rivers: RiverMask, sea: float, planet_km: float) -> bool:
	var box := xf * model
	if occupied.overlaps(box) or (solids != null and solids.overlaps(box)):
		return false
	if rivers != null and (xf.origin.length() <= sea or (not rivers.is_empty() and
			rivers.clearance(rivers.local_of(xf.origin)) < box.size.length() * planet_km * 0.5)):
		return false
	occupied.add("town activity", box)
	return true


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
		var rivers: RiverMask = view.river_mask
		for i in raw.size():
			var d := raw[i].normalized()
			dirs.append(d)
			var extra_m := 0.0
			if i == 0:
				extra_m = 0.78
			elif i == 1:
				extra_m = 0.62
			elif i >= 3 and not rivers.is_empty() and rivers.clearance(rivers.local_of(d)) < 0.45:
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
		if st_pt.angle_to(sq_pt) * planet_km > 0.2:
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
	_town_paths[gid] = out
	return out


static func _loop_u(phase: float, k: int, n: int, salt: float) -> float:
	return fposmod(phase + (float(k) + 0.5) / maxf(1.0, float(n)) + salt, 1.0)


static func _shuttle_u(phase: float, k: int, n: int, salt: float) -> float:
	return fposmod(phase + (float(k) + 0.37) / maxf(1.0, float(n)) + salt, 1.0)


static func _place_on_poly(pts: PackedVector3Array, lifts: PackedFloat32Array, t: float, scale: float,
		back: bool, lane_offset: float, bob_m: float, unit_per_m: float) -> Transform3D:
	var n := pts.size()
	var u := clampf(t, 0.0, 0.9999) * float(n - 1)
	var idx := clampi(int(u), 0, n - 2)
	var frac := u - float(idx)
	var p := pts[idx].lerp(pts[idx + 1], frac)
	var up := p.normalized()
	var fwd := pts[idx + 1] - pts[idx]
	if back:
		fwd = -fwd
	fwd = fwd - up * fwd.dot(up)
	if fwd.length_squared() < 1e-12:
		fwd = up.cross(Vector3.UP)
	fwd = fwd.normalized()
	var right := up.cross(fwd).normalized()
	if lane_offset != 0.0:
		p += right * lane_offset
	var extra_m := 0.0
	if lifts.size() == n:
		extra_m = lerpf(lifts[idx], lifts[idx + 1], frac)
	return Transform3D(Basis(right * scale, up * scale, -fwd * scale), p + up * (extra_m * unit_per_m + bob_m * scale))


static func _apply_mm(inst: MultiMeshInstance3D, items: Array) -> void:
	if inst == null or inst.multimesh == null or inst.multimesh.mesh == null:
		if inst != null and inst.multimesh != null:
			inst.multimesh.instance_count = 0
		return
	var mm := inst.multimesh
	if items.is_empty() and mm.instance_count == 0:
		if inst.visible:
			inst.visible = false
		return
	mm.instance_count = items.size()
	inst.visible = not items.is_empty()
	for i in items.size():
		mm.set_instance_transform(i, items[i][0])
		mm.set_instance_custom_data(i, Color(-1.0, float(items[i][1]), float(items[i][2]), 0.0))
