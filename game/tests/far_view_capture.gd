extends RefCounted

const PULLBACK_START := 0.004
const PULLBACK_END := 0.10
const PULLBACK_TILT := 63.0
const HORIZON_DIST := 0.016
const HORIZON_TILT := 15.0
const HORIZON_SWEEP_RAD := deg_to_rad(90.0)
const STILL_DISTS := [0.006, 0.025, 0.055, 0.10]

var world: Node
var tree: SceneTree
var out: String
var mode: String
var reports := {}
var sites := {}


func run(main: Node, output: String, save: String, reference: String, capture_mode: String) -> int:
	world = main
	tree = main.get_tree()
	out = output
	mode = capture_mode
	DirAccess.make_dir_recursive_absolute(out)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	world._autosave.stop()
	if mode == "prepare":
		var save_out := save if save != "" else out.path_join("far-view.societas")
		return 0 if await _prepare_world(save_out) else 1
	if save == "":
		printerr("far_view_capture requires --save=<path> (or --far-view-mode=prepare)")
		return 1
	if not await _load_save(save):
		return 1
	var rv: RegionView = world.region_view
	var view: SocietyView = world.society_view
	_hide_overlays(view)
	world.set_process_input(false)
	var planet_km := float(world.state.get("params", {}).get("radius_km", 6371.0))
	reports["seed"] = world.state.get("seed", 0)
	reports["year"] = world.state.get("era_years", 0.0)
	reports["planet_km"] = planet_km
	reports["build"] = SimCore.build_info()
	reports["renderer"] = GraphicsQuality.driver_report()
	reports["viewport"] = "%dx%d" % [world.get_viewport().get_visible_rect().size.x, world.get_viewport().get_visible_rect().size.y]
	print("FAR_VIEW SAVE seed=%s year=%.2f preset=%s viewport=%s build=%s" % [
		str(reports["seed"]), float(reports["year"]), reports["renderer"]["graphics_quality"], reports["viewport"], str(reports["build"])])
	_log_save_inventory(view)

	if reference != "":
		var ref_data = JSON.parse_string(FileAccess.get_file_as_string(reference))
		if not ref_data is Dictionary or not ref_data.has("sites"):
			printerr("Could not parse camera reference: ", reference)
			return 1
		for k in ref_data["sites"]:
			var s: Dictionary = ref_data["sites"][k]
			sites[k] = {
				"dir": _parse_vec3(s["dir"]),
				"heading": float(s.get("heading", 0.9)),
			}
	else:
		await _discover_sites(view, rv)
		var ref_out := {"sites": {}}
		for k in sites:
			ref_out["sites"][k] = {"dir": str(sites[k]["dir"]), "heading": float(sites[k]["heading"])}
		var rf := FileAccess.open(out.path_join("camera-reference.json"), FileAccess.WRITE)
		rf.store_string(JSON.stringify(ref_out, "  "))
		rf.close()
	reports["sites"] = {}
	for k in sites:
		reports["sites"][k] = {"dir": str(sites[k]["dir"]), "heading": float(sites[k]["heading"])}

	if mode in ["measure", "all"]:
		await _run_measure(view, rv, planet_km)
	if mode in ["reopen", "all"]:
		var rc := await _run_reopen(save, view, rv)
		if rc != 0:
			return rc
	if mode in ["stills", "all"]:
		await _run_stills(view, rv)
	if mode in ["timing", "all"]:
		await _run_timing(view, rv)
	if mode in ["clip", "all"]:
		await _run_clips(view, rv)

	var jf := FileAccess.open(out.path_join("frames.json"), FileAccess.WRITE)
	jf.store_string(JSON.stringify(reports, "  "))
	jf.close()
	return 0


func _prepare_world(save_out: String) -> bool:
	var deadline := Time.get_ticks_msec() + 180000
	while not world.state.get("has_planet", false) or world.state.get("busy", true):
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("Timed out waiting for initial planet")
			return false
	Game.set_setting("attention", 0)
	world.begin_age_of_life()
	while not world.film.playing:
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("Timed out waiting for eon film")
			return false
	world.film.skip()
	world.film._finish()
	await tree.process_frame
	if world.name_dialog.is_open:
		world.name_dialog._edit.text = "FarView"
		world.name_dialog._confirm()
	world._attention_sent = -1
	while not world.state.get("locked", false) or world.state.get("busy", true):
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("Timed out waiting for Part 2 lock: ", world.state.get("message", ""))
			return false
	var sp: Dictionary = world.state.get("species", {})
	if sp.has("plain_direction"):
		world.sim.rain(sp["plain_direction"])
	world.set_speed(world.part2_speed(30.0))
	world.set_paused(false)
	var frames := 0
	var has_sea_trade := false
	while true:
		await tree.process_frame
		frames += 1
		if world.state.get("paused", false):
			world.set_paused(false)
		var yrs := float(world.state.get("era_years", 0.0))
		if frames % 20 == 0 and yrs >= 380.0:
			var tr: Array = world.sim.get_trade_routes(0.0, true)
			for r in tr:
				if bool(r.get("open", false)) and (r.get("modes", PackedByteArray()) as PackedByteArray).has(TradeView.TravelMode.SEA):
					has_sea_trade = true
					break
		if yrs >= 420.0 and (has_sea_trade or yrs >= 600.0):
			break
		if Time.get_ticks_msec() >= deadline:
			printerr("Timed out advancing Part 2 world at year ", yrs)
			return false
	world.set_paused(true)
	while not world.state.get("paused", false):
		await tree.process_frame
	if not world.region_view.active:
		world.region_view.enter(false)
	world.society_view.sync(world.state)
	while world.region_view.side <= 0 or world.society_view.river_mask.is_empty():
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("Timed out waiting for region patch and river mask during prepare")
			return false
	await _wait_views_settled(5.0)
	var base_dir := save_out.get_base_dir()
	if base_dir != "":
		DirAccess.make_dir_recursive_absolute(base_dir)
	var bytes: PackedByteArray = world.sim.save_bytes()
	var sf := FileAccess.open(save_out, FileAccess.WRITE)
	if sf == null:
		printerr("Could not open save_out for writing: ", save_out)
		return false
	sf.store_buffer(bytes)
	sf.close()
	print("PREPARED v19 SAVE path=%s bytes=%d year=%.2f has_sea_trade=%s" % [
		save_out, bytes.size(), float(world.state.get("era_years", 0.0)), str(has_sea_trade)])
	_log_save_inventory(world.society_view)
	return true


func _load_save(save: String) -> bool:
	var bytes := FileAccess.get_file_as_bytes(save)
	if bytes.is_empty():
		printerr("Could not read save: ", save)
		return false
	world.sim.load_bytes(bytes)
	world.set_paused(true)
	world._forget_planet()
	var deadline := Time.get_ticks_msec() + 30000
	while not world.state.get("locked", false) or world.state.get("busy", true):
		var msg := String(world.state.get("message", ""))
		if msg != "" and (msg.contains("version") or msg.contains("older") or msg.contains("Could not")):
			printerr("Save load rejected: ", msg)
			return false
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("Timed out waiting for save to load; state.message=", world.state.get("message", ""))
			return false
	world.set_paused(true)
	if not world.region_view.active:
		world.region_view.enter(false)
	world.society_view.sync(world.state)
	while world.region_view.side <= 0 or world.society_view.river_mask.is_empty():
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("Timed out waiting for region patch and river mask")
			return false
	await _wait_views_settled(5.0)
	return true


func _hide_overlays(view: SocietyView) -> void:
	world.ui.hide()
	for node in [view._overlay.get_parent(), view._routes, view._territory, view._outline, view.trade._lines, view.trade._dots]:
		if node != null:
			node.hide()
	for extra in [view._war_lines, view._land_lines, view._preview_lines, view._focus_lines]:
		if extra != null:
			extra.hide()


func _log_save_inventory(view: SocietyView) -> void:
	var so: Dictionary = world.state.get("society", {})
	var groups: Array = so.get("groups", [])
	var marks: Array = so.get("marks", [])
	var routes: Array = view.trade.routes_cache
	var busy_ports := 0
	for k in view.places.harbours:
		if view.places.harbours[k] == "busy":
			busy_ports += 1
	print("INVENTORY groups=%d marks=%d routes=%d harbours=%d (busy=%d) town_layouts=%d places_chunks=%d" % [
		groups.size(), marks.size(), routes.size(), view.places.harbours.size(), busy_ports,
		view.places.town_layouts.size(), view.places._chunks.size()])


func _wait_views_settled(max_sec := 4.0) -> void:
	var p: PlacesView = world.society_view.places
	var s: SceneryView = world.society_view.scenery
	var deadline := Time.get_ticks_msec() + int(max_sec * 1000.0)
	for _i in 3:
		await tree.process_frame
	if world.region_view.active and world.region_view.camera != null:
		s._scan(world.region_view.camera)
		p._assign_bands(false)
	for _i in 3:
		await tree.process_frame
	while Time.get_ticks_msec() < deadline:
		var p_done := p._due.is_empty() and p._layout_due.is_empty() and p._jobs.is_empty() and p._pending.is_empty()
		var s_done := s._wanted.is_empty() and s._pending.is_empty() and s._uploads.is_empty() and s._rb.is_empty() and s._up.is_empty() and s._tasks.is_empty() and not s._sc_on and not s._dirty
		if p_done and s_done:
			break
		await tree.process_frame
	for _i in 4:
		await tree.process_frame


func _discover_sites(view: SocietyView, rv: RegionView) -> void:
	var so: Dictionary = world.state.get("society", {})
	var groups: Array = so.get("groups", [])
	var town := Vector3.UP
	var town_pop := -1.0
	for g in groups:
		var site: Vector3 = view.village_site(g).normalized()
		if site.angle_to(rv.center) > rv.angle() * 0.80:
			continue
		var pop := float(g.get("population", 0.0))
		if int(g.get("home", 0)) == PlacesView.Home.VILLAGE and pop > town_pop:
			town_pop = pop
			town = site
	if town_pop < 0.0:
		town = rv.center
	var farm := town
	var farm_score := -1.0
	var farm_fallback := town
	var farm_fallback_score := -1.0
	for g in groups:
		if int(g.get("way", 0)) != 1:
			continue
		var site: Vector3 = view.village_site(g).normalized()
		if site.angle_to(rv.center) > rv.angle() * 0.80:
			continue
		var sc := float(g.get("population", 0.0)) + float(g.get("level", 0)) * 300.0
		if sc > farm_fallback_score:
			farm_fallback_score = sc
			farm_fallback = site
		if site.angle_to(town) > 0.015 and sc > farm_score:
			farm_score = sc
			farm = site
	if farm_score < 0.0:
		farm = farm_fallback

	var forest := town
	set_camera(town, 0.016, 0.9, 63.0)
	await _wait_views_settled(3.5)
	var most := 0
	for tile in view.scenery._tiles.values():
		var count := 0
		for item in tile["items"]:
			if String(item).begins_with("tree_"):
				count += (tile["items"][item] as PackedFloat32Array).size() / 16
		if count > most and town.angle_to(tile["centre"]) < 0.04:
			most = count
			forest = tile["centre"]

	# Coast with a harbour: prefer busiest port layout; else coast near a village.
	var coast := Vector3.ZERO
	var coast_heading := 0.9
	var coast_status := "fallback"
	var best_port_flow := -1.0
	for gid in view.places._harbour_layouts:
		var hl: Dictionary = view.places._harbour_layouts[gid]
		var shore: Vector3 = hl.get("port_shore", Vector3.ZERO)
		if shore == Vector3.ZERO or shore.angle_to(rv.center) > rv.angle() * 0.85:
			continue
		var act: Dictionary = hl
		var flow := _sum_arr(act.get("port_sea_in", PackedFloat64Array())) + _sum_arr(act.get("port_sea_out", PackedFloat64Array()))
		if bool(hl.get("busy_port", false)):
			flow += 1000.0
		if flow > best_port_flow:
			best_port_flow = flow
			coast_status = "busy" if bool(hl.get("busy_port", false)) else "idle"
			var quay: Vector3 = hl.get("quay_pos", shore)
			var pier: Vector3 = hl.get("pier_tip", shore)
			coast = shore.slerp(quay, 0.5).normalized()
			var f := RegionView.frame_at(coast)
			var to_sea := (pier - shore).normalized()
			coast_heading = atan2(to_sea.dot(f[2] as Vector3), to_sea.dot(f[1] as Vector3)) + 0.5
	if coast == Vector3.ZERO:
		var dirs := PackedVector3Array()
		var f := RegionView.frame_at(rv.center)
		for ring in [60.0, 120.0, 180.0, 240.0]:
			for a in 24:
				var ang := deg_to_rad(a * 15.0)
				var rad: float = float(ring) / 6371.0
				var dir := (rv.center * cos(rad) + ((f[1] as Vector3) * cos(ang) + (f[2] as Vector3) * sin(ang)) * sin(rad)).normalized()
				dirs.append(dir)
		var ms: Dictionary = world.sim.map_samples(dirs)
		var hm: PackedFloat32Array = ms.get("height_m", PackedFloat32Array())
		for i in dirs.size():
			if hm[i] > 5.0 and hm[i] < 80.0:
				coast = dirs[i]
				break
		if coast == Vector3.ZERO:
			coast = town

	# Mountain boulder field: sample grid across known land, find high & steep spot, verify boulder instances.
	var mountain := town
	var mdirs := PackedVector3Array()
	var mf := RegionView.frame_at(rv.center)
	var span_km := rv.radius_km * 0.72
	for gy in range(-8, 9):
		for gx in range(-8, 9):
			var lx := gx * (span_km / 8.0)
			var ly := gy * (span_km / 8.0)
			var r := sqrt(lx * lx + ly * ly)
			if r > span_km:
				continue
			var a := r / 6371.0
			var d := (rv.center * cos(a) + ((mf[2] as Vector3) * lx + (mf[1] as Vector3) * ly) * (sin(a) / maxf(r, 1e-6))).normalized()
			mdirs.append(d)
	var mms: Dictionary = world.sim.map_samples(mdirs)
	var mhm: PackedFloat32Array = mms.get("height_m", PackedFloat32Array())
	var best_h := -1e9
	for i in mdirs.size():
		if mhm[i] > best_h:
			best_h = mhm[i]
			mountain = mdirs[i]
	set_camera(mountain, 0.012, 0.9, 55.0)
	await _wait_views_settled(3.5)
	var best_rocks := -1
	for tile in view.scenery._tiles.values():
		var rocks := 0
		for item in tile["items"]:
			if String(item).begins_with("boulders/"):
				rocks += (tile["items"][item] as PackedFloat32Array).size() / 16
		if rocks > best_rocks and mountain.angle_to(tile["centre"]) < 0.06:
			best_rocks = rocks
			mountain = tile["centre"]

	sites = {
		"wooded-town": {"dir": town, "heading": 0.9},
		"dense-forest": {"dir": forest, "heading": 0.9},
		"coast-harbour": {"dir": coast, "heading": coast_heading},
		"farmland-valley": {"dir": farm, "heading": 0.9},
		"mountain-boulders": {"dir": mountain, "heading": 0.9},
	}
	print("SITE DIAGNOSTICS: town_pop=%.1f farm_score=%.1f forest_trees=%d harbour=%s rocks=%d mountain_elev=%.1fm" % [
		town_pop, farm_score, most, coast_status, best_rocks, best_h])
	print("DISCOVERED SITES: ", sites)


func _run_measure(view: SocietyView, rv: RegionView, planet_km: float) -> void:
	var specs := {}
	var probe_list := []
	for k in view.scenery._mmi:
		probe_list.append(["scenery", k, view.scenery._mmi[k]])
	for k in view.places._mmi:
		probe_list.append(["places", k, view.places._mmi[k]])
	for child in view.town_activity.get_children():
		if child is MultiMeshInstance3D:
			probe_list.append(["town_activity", child.name, child])
	for child in view.trade.get_children():
		if child is MultiMeshInstance3D:
			probe_list.append(["trade", child.name, child])
	probe_list.append(["society", "Settlements", view._settlements])
	probe_list.append(["society", "Marks", view._marks_mm])
	probe_list.append(["society", "OldSiteGround", view._site_ground])
	probe_list.append(["society", "OldSiteFootings", view._footings])

	for entry in probe_list:
		var mmi: MultiMeshInstance3D = entry[2]
		var near = mmi.get_instance_shader_parameter("lod_near")
		var far = mmi.get_instance_shader_parameter("lod_far")
		var blend = mmi.get_instance_shader_parameter("foliage_blend")
		var fade = mmi.get_instance_shader_parameter("fade_out")
		specs["%s/%s" % [entry[0], entry[1]]] = {
			"lod_near_km": float(near) * planet_km if near != null else null,
			"lod_far_km": float(far) * planet_km if far != null else null,
			"blend_near_km": float((blend as Vector2).x) * planet_km if blend is Vector2 else null,
			"blend_far_km": float((blend as Vector2).y) * planet_km if blend is Vector2 else null,
			"fade_out_km": float(fade) * planet_km if fade != null else null,
			"instance_count": mmi.multimesh.instance_count if mmi.multimesh else 0,
			"visible": mmi.visible,
		}

	var sweep_dists := [0.004, 0.008, 0.012, 0.016, 0.022, 0.030, 0.042, 0.055, 0.075, 0.100, 0.120, 0.140, 0.175, 0.210]
	var sweeps := {}
	for site_name in ["wooded-town", "coast-harbour", "farmland-valley", "mountain-boulders"]:
		var s: Dictionary = sites[site_name]
		for tilt in [63.0, 15.0]:
			var key := "%s_t%d" % [site_name, int(tilt)]
			var rows := []
			for d in sweep_dists:
				set_camera(s["dir"], d, s["heading"], tilt)
				await _wait_views_settled(2.5)
				var active_scenery := {}
				for k in view.scenery._mmi:
					var inst: MultiMeshInstance3D = view.scenery._mmi[k]
					if inst.visible and inst.multimesh.instance_count > 0:
						var fam_lod := "%s/%s" % [String(k).get_slice("/", 0), String(k).get_file()]
						active_scenery[fam_lod] = int(active_scenery.get(fam_lod, 0)) + inst.multimesh.instance_count
				var active_places := {}
				for k in view.places._mmi:
					var inst: MultiMeshInstance3D = view.places._mmi[k]
					if inst.visible and inst.multimesh.instance_count > 0:
						var fam_lod := "%s/%s" % [String(k).get_slice("/", 0), String(k).get_file()]
						active_places[fam_lod] = int(active_places.get(fam_lod, 0)) + inst.multimesh.instance_count
				var act_counts := {}
				for child in view.town_activity.get_children():
					if child is MultiMeshInstance3D and child.visible and child.multimesh.instance_count > 0:
						act_counts[child.name] = child.multimesh.instance_count
				var trade_counts := {}
				for child in view.trade.get_children():
					if child is MultiMeshInstance3D and child.visible and child.multimesh.instance_count > 0:
						trade_counts[child.name] = child.multimesh.instance_count
				var far_roads_node = view.places.get("_far_roads") if "_far_roads" in view.places else null
				var far_road_verts := 0
				if far_roads_node is MeshInstance3D and far_roads_node.mesh != null and far_roads_node.visible:
					far_road_verts = far_roads_node.mesh.surface_get_array_len(0)
				var mid_chunks: Variant = view.places.get("_mid") if "_mid" in view.places else {}
				rows.append({
					"dist_radii": d,
					"dist_km": d * planet_km,
					"cam_alt_km": (rv.camera.global_position.length() - 1.0) * planet_km,
					"cam_to_target_km": rv.camera.global_position.distance_to(rv.target) * planet_km,
					"scenery_assign_tiles": view.scenery._assign.size(),
					"scenery_drawn": view.scenery.instances_drawn,
					"scenery_families": active_scenery,
					"places_near_chunks": view.places._near.size(),
					"places_mid_chunks": (mid_chunks as Dictionary).size() if mid_chunks is Dictionary else 0,
					"places_drawn": view.places.instances_drawn,
					"places_families": active_places,
					"far_road_verts": far_road_verts,
					"zoom_band": view.zoom_band(),
					"huts_shown": view._settlement_mat.get_shader_parameter("huts_shown"),
					"marks_count": view._marks_mm.multimesh.instance_count,
					"site_ground_count": view._site_ground.multimesh.instance_count,
					"footings_count": view._footings.multimesh.instance_count,
					"activity": act_counts,
					"trade": trade_counts,
				})
			sweeps[key] = rows

	var mat := rv._material
	var shader_uniforms := {
		"forest_handoff_km": str(mat.get_shader_parameter("forest_handoff_km")),
		"boulder_handoff_km": str(mat.get_shader_parameter("boulder_handoff_km")),
		"cluster_near_km": float(view._settlement_mat.get_shader_parameter("cluster_near")) * planet_km if view._settlement_mat.get_shader_parameter("cluster_near") != null else null,
		"cluster_blend_km": float(view._settlement_mat.get_shader_parameter("cluster_blend")) * planet_km if view._settlement_mat.get_shader_parameter("cluster_blend") != null else null,
	}
	var far_road_mat = view.places.get("_far_road_mat") if "_far_road_mat" in view.places else null
	if far_road_mat != null:
		shader_uniforms["road_handoff_km"] = str(far_road_mat.get_shader_parameter("road_handoff_km"))
	var mf := FileAccess.open(out.path_join("measurement.json"), FileAccess.WRITE)
	mf.store_string(JSON.stringify({"specs": specs, "shader_uniforms": shader_uniforms, "sweeps": sweeps}, "  "))
	mf.close()


func _run_reopen(save: String, view: SocietyView, rv: RegionView) -> int:
	var target: Vector3 = sites["wooded-town"]["dir"]
	set_camera(target, 0.11, 0.9, 18.0)
	await _wait_views_settled(4.0)
	var before := {
		"places_chunks": view.places._chunks.size(),
		"routes_cache": view.trade.routes_cache.size(),
		"settlements": view._settlements.multimesh.instance_count,
		"marks": view._marks_mm.multimesh.instance_count,
		"scenery_assign": view.scenery._assign.size(),
	}
	var bytes: PackedByteArray = world.sim.save_bytes()
	var tmp_save := out.path_join("reopen_far.societas")
	var sf := FileAccess.open(tmp_save, FileAccess.WRITE)
	sf.store_buffer(bytes)
	sf.close()
	world.sim.load_bytes(FileAccess.get_file_as_bytes(tmp_save))
	world.set_paused(true)
	world._forget_planet()
	var deadline := Time.get_ticks_msec() + 30000
	while not world.state.get("locked", false) or world.state.get("busy", true):
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("Reopen timed out")
			return 1
	world.set_paused(true)
	if not rv.active:
		rv.enter(false)
	world.society_view.sync(world.state)
	while rv.side <= 0 or world.society_view.river_mask.is_empty():
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("Reopen river mask timed out")
			return 1
	set_camera(target, 0.11, 0.9, 18.0)
	await _wait_views_settled(5.0)
	_hide_overlays(view)
	var after := {
		"places_chunks": view.places._chunks.size(),
		"routes_cache": view.trade.routes_cache.size(),
		"settlements": view._settlements.multimesh.instance_count,
		"marks": view._marks_mm.multimesh.instance_count,
		"scenery_assign": view.scenery._assign.size(),
	}
	reports["reopen"] = {"before": before, "after": after}
	print("REOPEN before=", before, " after=", after)
	# Reload original save cleanly if continuing to other modes.
	if mode != "reopen":
		await _load_save(save)
		_hide_overlays(view)
	if after["places_chunks"] <= 0 or after["settlements"] != before["settlements"]:
		printerr("Reopen check failed")
		return 1
	return 0


func _run_stills(_view: SocietyView, _rv: RegionView) -> void:
	for site_name in sites:
		var s: Dictionary = sites[site_name]
		for d in STILL_DISTS:
			set_camera(s["dir"], d, s["heading"], PULLBACK_TILT)
			await _wait_views_settled(3.5)
			await RenderingServer.frame_post_draw
			var img := world.get_viewport().get_texture().get_image()
			img.resize(1280, roundi(1280.0 * img.get_height() / img.get_width()), Image.INTERPOLATE_BILINEAR)
			var p := out.path_join("%s_pull_%03d.jpg" % [site_name, int(round(d * 1000.0))])
			img.save_jpg(p, 0.90)
			print("saved ", p)
		for k in 3:
			var h := float(s["heading"]) + (k - 1) * (HORIZON_SWEEP_RAD * 0.5)
			set_camera(s["dir"], HORIZON_DIST, h, HORIZON_TILT)
			await _wait_views_settled(3.5)
			await RenderingServer.frame_post_draw
			var img := world.get_viewport().get_texture().get_image()
			img.resize(1280, roundi(1280.0 * img.get_height() / img.get_width()), Image.INTERPOLATE_BILINEAR)
			var p := out.path_join("%s_horizon_%d.jpg" % [site_name, k])
			img.save_jpg(p, 0.90)
			print("saved ", p)


func _run_timing(_view: SocietyView, _rv: RegionView) -> void:
	var do_prof := OS.get_cmdline_user_args().has("--profile")
	if do_prof:
		world.profiling = true
	for site_name in sites:
		var s: Dictionary = sites[site_name]
		# 1. Slow pullback (63 deg tilt, 15s, 0.004 -> 0.10)
		set_camera(s["dir"], PULLBACK_START, s["heading"], PULLBACK_TILT)
		await tree.create_timer(3.0).timeout
		if do_prof:
			world.profile.clear()
		var start := Time.get_ticks_usec()
		var last := start
		var frames := []
		while true:
			await tree.process_frame
			var now := Time.get_ticks_usec()
			var sec := (now - start) / 1000000.0
			var d := lerpf(PULLBACK_START, PULLBACK_END, clampf(sec / 15.0, 0.0, 1.0))
			set_camera(s["dir"], d, s["heading"], PULLBACK_TILT)
			frames.append([(now - last) / 1000.0, d])
			last = now
			if sec >= 15.0:
				break
		reports["%s_pullback" % site_name] = frames
		if do_prof:
			print("PROF %s_pullback n=%d dc=%s prim=%s" % [site_name, frames.size(),
				str(int(Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME))),
				str(int(Performance.get_monitor(Performance.RENDER_TOTAL_PRIMITIVES_IN_FRAME)))])
			var pkeys: Array = world.profile.keys()
			pkeys.sort()
			for pk in pkeys:
				var e: Array = world.profile[pk]
				print("  %-18s avg=%.4f ms  max=%.3f ms  calls=%d" % [pk, float(e[0]) / max(1, int(e[2])), float(e[1]), int(e[2])])

		# 2. Low horizon pan (15 deg tilt, dist 0.016, 10s, 90 deg sweep)
		var h0 := float(s["heading"]) - HORIZON_SWEEP_RAD * 0.5
		var h1 := float(s["heading"]) + HORIZON_SWEEP_RAD * 0.5
		set_camera(s["dir"], HORIZON_DIST, h0, HORIZON_TILT)
		await tree.create_timer(3.0).timeout
		start = Time.get_ticks_usec()
		last = start
		var hframes := []
		while true:
			await tree.process_frame
			var now := Time.get_ticks_usec()
			var sec := (now - start) / 1000000.0
			var h := lerpf(h0, h1, clampf(sec / 10.0, 0.0, 1.0))
			set_camera(s["dir"], HORIZON_DIST, h, HORIZON_TILT)
			hframes.append([(now - last) / 1000.0, h - float(s["heading"])])
			last = now
			if sec >= 10.0:
				break
		reports["%s_horizon" % site_name] = hframes


func _run_clips(_view: SocietyView, _rv: RegionView) -> void:
	for site_name in sites:
		var s: Dictionary = sites[site_name]
		var pull_dir := out.path_join("%s-pullback-frames" % site_name)
		DirAccess.make_dir_recursive_absolute(pull_dir)
		set_camera(s["dir"], PULLBACK_START, s["heading"], PULLBACK_TILT)
		await _wait_views_settled(3.0)
		for i in 61:
			set_camera(s["dir"], lerpf(PULLBACK_START, PULLBACK_END, i / 60.0), s["heading"], PULLBACK_TILT)
			await _wait_views_settled(0.35)
			await RenderingServer.frame_post_draw
			var img := world.get_viewport().get_texture().get_image()
			img.resize(1280, roundi(1280.0 * img.get_height() / img.get_width()), Image.INTERPOLATE_BILINEAR)
			img.save_png(pull_dir.path_join("%04d.png" % i))

		var hor_dir := out.path_join("%s-horizon-frames" % site_name)
		DirAccess.make_dir_recursive_absolute(hor_dir)
		var h0 := float(s["heading"]) - HORIZON_SWEEP_RAD * 0.5
		var h1 := float(s["heading"]) + HORIZON_SWEEP_RAD * 0.5
		set_camera(s["dir"], HORIZON_DIST, h0, HORIZON_TILT)
		await _wait_views_settled(3.0)
		for i in 41:
			set_camera(s["dir"], HORIZON_DIST, lerpf(h0, h1, i / 40.0), HORIZON_TILT)
			await _wait_views_settled(0.35)
			await RenderingServer.frame_post_draw
			var img := world.get_viewport().get_texture().get_image()
			img.resize(1280, roundi(1280.0 * img.get_height() / img.get_width()), Image.INTERPOLATE_BILINEAR)
			img.save_png(hor_dir.path_join("%04d.png" % i))


func set_camera(at: Vector3, dist: float, heading: float, tilt: float) -> void:
	var rv: RegionView = world.region_view
	rv.look_at_place(at)
	rv.dist = dist
	rv._target_dist = dist
	rv.heading = heading
	rv.tilt = deg_to_rad(tilt)
	rv._apply()


static func _sum_arr(arr) -> float:
	var total := 0.0
	for x in arr:
		total += float(x)
	return total


static func _parse_vec3(raw: String) -> Vector3:
	var s := raw.strip_edges()
	if s.begins_with("Vector3"):
		return str_to_var(s)
	return str_to_var("Vector3" + s)
