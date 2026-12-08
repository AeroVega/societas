# Truthful close-up town & dock activity driven strictly by SimCore TownFlow
# state (imported cargo between dock and storehouse when sea trade is open;
# zero dock-to-town import traffic when storms close the sea; continued local
# workshop/storehouse distribution and villager movement while towns endure).
class_name TownActivityView
extends Node3D

const CULL_KM := 65.0
const MAX_ACTORS := 160
const PER_TOWN_CAP := 24

var main: Node
var view: Node
var drive := -1.0  # fixed-step capture drive (-1: follow simulation play/pause time)

var _phase := 0.0
var _import_carts: MultiMeshInstance3D
var _local_carts: MultiMeshInstance3D
var _import_porters: MultiMeshInstance3D
var _local_porters: MultiMeshInstance3D
var _villagers: MultiMeshInstance3D

var _cached_serial := -1
var _cached_geo := ""
var _town_paths := {}  # gid -> {serial, import_pts, import_lifts, local_routes, villager_routes}


func setup(main_node: Node, society_view: Node) -> void:
	main = main_node
	view = society_view
	name = "TownActivity"
	var mat := SceneryAssets.material(main, 5)
	_import_carts = _make_mm("ImportCarts", SceneryAssets.mesh("vehicles/cart_import/LOD0"), mat)
	_local_carts = _make_mm("LocalCarts", SceneryAssets.mesh("vehicles/cart_local/LOD0"), mat)
	_import_porters = _make_mm("ImportPorters", SceneryAssets.mesh("people/porter_import/LOD0"), mat)
	_local_porters = _make_mm("LocalPorters", SceneryAssets.mesh("people/porter_local/LOD0"), mat)
	_villagers = _make_mm("Villagers", SceneryAssets.mesh("people/villager/LOD0"), mat)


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
	_town_paths.clear()


func sync(_state: Dictionary) -> void:
	pass


func _clear_counts() -> void:
	for inst in [_import_carts, _local_carts, _import_porters, _local_porters, _villagers]:
		if inst != null and inst.multimesh != null:
			inst.multimesh.instance_count = 0
			inst.visible = false


func _process(delta: float) -> void:
	var t0 := Time.get_ticks_usec()
	_update(delta)
	main._prof("town_activity", t0)


func _update(delta: float) -> void:
	if not view.visible or not main.region_view.active or view.zoom_band() != 0:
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
	var geo := "%s|%.1f|%.3f|%d|%d" % [str(known[0]), float(known[1]), exag,
		int(main.state.get("society", {}).get("land_serial", 0)), view.river_mask.serial]
	if geo != _cached_geo or places.layouts_serial != _cached_serial:
		_cached_geo = geo
		_cached_serial = places.layouts_serial
		_town_paths.clear()

	var cp := cam.global_position
	var unit := SceneryAssets.KM_PER_M * PlacesView.PLACE_SCALE / planet_km
	var cart_s := unit * 1.15
	var person_s := unit * 1.12

	var icarts: Array = []
	var lcarts: Array = []
	var iporters: Array = []
	var lporters: Array = []
	var vils: Array = []
	var total := 0

	for gid in places.town_layouts:
		if total >= MAX_ACTORS:
			break
		var layout: Dictionary = places.town_layouts[gid]
		var site: Vector3 = layout.get("site", Vector3.ZERO)
		if site == Vector3.ZERO or cp.distance_to(site) * planet_km > CULL_KM:
			continue
		var paths: Dictionary = _get_town_paths(gid, layout, known, exag, planet_km)
		var act: Dictionary = layout.get("act", {})
		var biome := int(layout.get("biome", 8))
		var pop := float(layout.get("pop", 0.0))
		var town_used := 0

		# 1. Dock <-> town sea-cargo carts & porters (strictly open busy ports only; ZERO in storms).
		var pin := PlacesView._sum_arr(act.get("port_sea_in", PackedFloat64Array()))
		var pout := PlacesView._sum_arr(act.get("port_sea_out", PackedFloat64Array()))
		var port_flow := pin + pout
		var busy_port := bool(layout.get("busy_port", false))
		var storm_closed := bool(layout.get("storm_closed", false)) or bool(act.get("sea_closed_by_storm", false))
		var imp_pts: PackedVector3Array = paths.get("import_pts", PackedVector3Array())
		if busy_port and not storm_closed and port_flow > 0.5 and imp_pts.size() >= 2:
			var imp_lifts: PackedFloat32Array = paths.get("import_lifts", PackedFloat32Array())
			var outbound := pout > pin
			var n_ic := clampi(1 + int(log(1.0 + port_flow) / log(6.0)), 1, 4)
			var n_ip := clampi(2 + int(log(1.0 + port_flow) / log(5.0)), 2, 5)
			for k in n_ic:
				if total >= MAX_ACTORS or town_used >= PER_TOWN_CAP:
					break
				var u := _loop_u(_phase * 0.45, k, n_ic, 0.07)
				var forward := not outbound
				var prog := u if forward else 1.0 - u
				icarts.append([_place_on_poly(imp_pts, imp_lifts, prog, cart_s, not forward, 0.35 / planet_km, 0.04, unit), biome, float(k) / n_ic])
				total += 1
				town_used += 1
			for k in n_ip:
				if total >= MAX_ACTORS or town_used >= PER_TOWN_CAP:
					break
				var u := _loop_u(_phase * 0.65, k, n_ip, 0.19)
				var forward := not outbound
				var prog := u if forward else 1.0 - u
				var bob := absf(sin((_phase * 22.0 + float(k) * 1.7) * TAU)) * 0.14 if moving else 0.0
				iporters.append([_place_on_poly(imp_pts, imp_lifts, prog, person_s, not forward, -0.35 / planet_km, bob, unit), biome, float(k) / n_ip])
				total += 1
				town_used += 1

		# 2. Internal town distribution: storehouse <-> workshops / homes / square (continues during storms).
		var made_sum := PlacesView._sum_arr(act.get("season_made", PackedFloat64Array()))
		var used_sum := PlacesView._sum_arr(act.get("season_used", PackedFloat64Array()))
		var draw_sum := PlacesView._sum_arr(act.get("reserve_draw", PackedFloat64Array()))
		var storm_draw := int(act.get("storm_draw_goods", 0)) != 0
		var local_shift := bool(act.get("local_work_shift", false))
		var loc_routes: Array = paths.get("local_routes", [])
		if not loc_routes.is_empty() and (used_sum > 0.5 or made_sum > 0.5 or draw_sum > 0.5):
			var boost := 1 if (storm_draw or local_shift) else 0
			var n_lc := clampi(1 + int(log(1.0 + used_sum + made_sum) / log(12.0)) + boost, 1, 4)
			var n_lp := clampi(2 + int(sqrt(used_sum + made_sum) * 0.16) + boost, 2, 6)
			for k in n_lc:
				if total >= MAX_ACTORS or town_used >= PER_TOWN_CAP:
					break
				var r_pts: PackedVector3Array = loc_routes[k % loc_routes.size()]
				var u := _shuttle_u(_phase * 0.55, k, n_lc, 0.11)
				var back := u > 0.5
				var prog := (u * 2.0) if not back else (2.0 - u * 2.0)
				lcarts.append([_place_on_poly(r_pts, PackedFloat32Array(), prog, cart_s, back, 0.25 / planet_km, 0.04, unit), biome, float(k) / n_lc])
				total += 1
				town_used += 1
			for k in n_lp:
				if total >= MAX_ACTORS or town_used >= PER_TOWN_CAP:
					break
				var r_pts: PackedVector3Array = loc_routes[(k + 1) % loc_routes.size()]
				var u := _shuttle_u(_phase * 0.78, k, n_lp, 0.29)
				var back := u > 0.5
				var prog := (u * 2.0) if not back else (2.0 - u * 2.0)
				var bob := absf(sin((_phase * 22.0 + float(k) * 2.3) * TAU)) * 0.14 if moving else 0.0
				lporters.append([_place_on_poly(r_pts, PackedFloat32Array(), prog, person_s, back, -0.22 / planet_km, bob, unit), biome, float(k) / n_lp])
				total += 1
				town_used += 1

		# 3. Everyday town life: residents walking between homes and town square.
		var vil_routes: Array = paths.get("villager_routes", [])
		if not vil_routes.is_empty() and pop >= 20.0:
			var n_v := clampi(int(round(sqrt(pop) * 0.24)), 2, 7)
			for k in n_v:
				if total >= MAX_ACTORS or town_used >= PER_TOWN_CAP:
					break
				var r_pts: PackedVector3Array = vil_routes[k % vil_routes.size()]
				var u := _shuttle_u(_phase * 0.62, k, n_v, 0.37)
				var back := u > 0.5
				var prog := (u * 2.0) if not back else (2.0 - u * 2.0)
				var bob := absf(sin((_phase * 20.0 + float(k) * 3.1) * TAU)) * 0.12 if moving else 0.0
				vils.append([_place_on_poly(r_pts, PackedFloat32Array(), prog, person_s * 0.96, back, 0.18 / planet_km, bob, unit), biome, float(k) / n_v])
				total += 1
				town_used += 1

	_apply_mm(_import_carts, icarts)
	_apply_mm(_local_carts, lcarts)
	_apply_mm(_import_porters, iporters)
	_apply_mm(_local_porters, lporters)
	_apply_mm(_villagers, vils)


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
			var s0 := dirs.size()
			dirs.append(st_pt)
			dirs.append((wdir as Vector3).normalized())
			loc_spans.append([s0, 2])
		if st_pt.angle_to(sq_pt) * planet_km > 0.2:
			var s0 := dirs.size()
			dirs.append(st_pt)
			dirs.append(sq_pt)
			loc_spans.append([s0, 2])
		for i in mini(homes.size(), 4):
			var s0 := dirs.size()
			dirs.append(st_pt)
			dirs.append((homes[i] as Vector3).normalized())
			loc_spans.append([s0, 2])

	var vil_spans: Array = []
	if sq_pt != Vector3.ZERO:
		for i in homes.size():
			var s0 := dirs.size()
			dirs.append((homes[i] as Vector3).normalized())
			dirs.append(sq_pt)
			vil_spans.append([s0, 2])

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

	var out := {"import_pts": import_pts, "import_lifts": imp_lifts, "local_routes": local_routes, "villager_routes": villager_routes}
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
	mm.instance_count = items.size()
	inst.visible = not items.is_empty()
	for i in items.size():
		mm.set_instance_transform(i, items[i][0])
		mm.set_instance_custom_data(i, Color(-1.0, float(items[i][1]), float(items[i][2]), 0.0))
