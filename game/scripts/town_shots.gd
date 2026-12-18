# A Living Town captures (--town-shots=<dir> --save=<path> --stage=<name>):
# Labels-off stills, matched open / storm-closed / recovered beats,
# save/reopen parity, slow-speed motion check, and 24 fps fixed-step clips.
extends "res://scripts/visual_shots.gd"

const CLIP_LEN := 96  # 4 s at 24 fps per beat (12 s combined sequence)


func run_town(main_node: Node, out_dir: String, save_path: String, stage: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	if not await load_save(save_path):
		return
	Game.settings.reduce_motion = false
	main.come_down(true)
	main.society_view.sync(main.state)
	await _wait_places_ready(stage != "slow")
	if stage in ["clip-open", "clip-storms", "clip-recovered"]:
		await _town_clip(stage)
	elif stage == "slow":
		await _slow_check()
	elif stage == "waterfront":
		await _waterfront_still()
	else:
		await _town_stills(stage)
	print("town shots done (%s), year %d" % [stage, _year()])


func _wait_places_ready(require_harbours: bool = false) -> void:
	for _i in 10:
		await tree.process_frame
	var p: PlacesView = main.society_view.places
	for _i in 240:
		await tree.process_frame
		if p._due.is_empty() and p._layout_due.is_empty() and p._jobs.is_empty() and p._pending.is_empty() and not p._chunks.is_empty() \
				and (not require_harbours or not p.harbours.is_empty()):
			break
	p._assign_bands(true)
	for _i in 16:
		await tree.process_frame


func _hide_all_ui() -> void:
	quiet()
	main.ui.visible = false
	if main.society_view._overlay:
		main.society_view._overlay.visible = false


func _bearing_deg(from_dir: Vector3, to_dir: Vector3) -> float:
	var f: Array = RegionView.frame_at(from_dir.normalized())
	var d := to_dir.normalized() - from_dir.normalized()
	return rad_to_deg(atan2(d.dot(f[2] as Vector3), d.dot(f[1] as Vector3)))


func _cam_spec_for(gid: int) -> Dictionary:
	var layouts: Dictionary = main.society_view.places.town_layouts
	var l: Dictionary = layouts.get(gid, {})
	var g := _group(gid)
	var site: Vector3 = l.get("site", SocietyView.village_direction(g) if not g.is_empty() else main.region_view.center)
	var quay: Vector3 = l.get("quay_pos", l.get("port_shore", site))
	var walk_target := quay.slerp(site, 0.48).normalized()
	var over_target := quay.slerp(site, 0.50).normalized()
	var h_walk := fposmod(_bearing_deg(quay, site) + 22.0, 360.0) if quay.angle_to(site) > 1e-4 else 35.0
	var h_over := fposmod(_bearing_deg(quay, site) + 42.0, 360.0) if quay.angle_to(site) > 1e-4 else 45.0
	return {
		"walk_target": walk_target,
		"walk_heading": h_walk,
		"over_target": over_target,
		"over_heading": h_over,
		"site": site,
		"quay": quay,
	}


func _snap(file_name: String, target: Vector3, dist: float, heading: float, tilt: float) -> void:
	await look(target, dist, heading, tilt)
	await _wait_places_ready()
	_hide_all_ui()
	await _still_shot(file_name)
	main.ui.visible = true


# Focus a real port in the loaded world instead of relying on settlement IDs
# from an earlier timeline.
func _waterfront_still() -> void:
	var places: PlacesView = main.society_view.places
	await _wait_for(func(): return not main.sim.get_sea_landings().is_empty(), 15.0)
	var best: Dictionary = {}
	for landing in main.sim.get_sea_landings():
		if landing.group_id < 0:
			continue
		if best.is_empty() or float(landing.amount) > float(best.amount):
			best = landing
	if best.is_empty():
		print("Waterfront capture has no sea landings in this save.")
		return
	var group_id := int(best.group_id)
	await look(best.land, 0.005, 45.0, 38.0)
	await _wait_places_ready(true)
	var layout: Dictionary = places.town_layouts.get(group_id, {})
	if not layout.has("port_shore"):
		push_error("Waterfront capture did not render the quay for group %d." % group_id)
		return
	var shore: Vector3 = layout.port_shore
	var sea: Vector3 = best.sea
	var site: Vector3 = layout.get("site", shore)
	var km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var road: PackedVector3Array = layout.get("dock_road", PackedVector3Array())
	var quay: Vector3 = layout.quay_pos
	var tip: Vector3 = layout.pier_tip
	var known: Array = main.society_view._known()
	var exag: float = main.globe.exaggeration_now
	var sea_radius := 1.0 + float(main.state.params.ocean_level_m) * exag / (km * 1000.0)
	var tip_surface: PackedVector3Array = main.sim.surface_points(known[0], known[1],
		PackedVector3Array([tip]), exag, true, 0.0, false)
	if road.size() < 3 or road[0].distance_to(quay) * km > 0.001 or road[-1].distance_to(site) * km > 0.001:
		push_error("Waterfront capture found no continuous approach between the town and quay.")
	if tip_surface.size() != 1 or tip_surface[0].length() >= sea_radius:
		push_error("Waterfront capture found the pier tip on dry land.")
	print("Waterfront group %d: %.2f km from homes to quay; %d approach points" % [
		group_id, site.angle_to(shore) * km, road.size()])
	var heading := _bearing_deg(sea, shore) + 35.0
	await _snap("waterfront_port_%d" % group_id, shore, 0.000045, heading, 39.0)
	var distance := maxf(site.angle_to(shore) * 1.5, 0.00013)
	await _snap("waterfront_approach_%d" % group_id, site.slerp(shore, 0.5), distance, heading, 38.0)


func _town_stills(stage: String) -> void:
	var c130 := _cam_spec_for(130)
	var c29 := _cam_spec_for(29)
	var c131 := _cam_spec_for(131)
	var cross := _crossing()
	var sea: Vector3 = _sea_point(cross) if not cross.is_empty() else main.region_view.center
	print("  #130 cam walk target=", c130["walk_target"], " heading=", c130["walk_heading"])
	print("  harbours=", main.society_view.places.harbours)

	await _snap("town_%s_130_walk" % stage, c130["walk_target"], 0.0046, c130["walk_heading"], 25.0)
	await _snap("town_%s_130_overview" % stage, c130["over_target"], 0.0115, c130["over_heading"], 42.0)
	await _snap("town_%s_crossing_regional" % stage, sea, 0.068, 225.0, 48.0)

	if stage in ["open", "storms"]:
		await _snap("town_%s_29_port" % stage, c29["over_target"], 0.0105, c29["over_heading"], 38.0)
		await _snap("town_%s_131_town" % stage, c131["over_target"], 0.0085, c131["over_heading"], 34.0)

	if stage == "storms":
		# Save/reopen parity check: save v14 bytes, reload, assert identical town flow & harbours, re-capture #130.
		var act_before: Dictionary = main.sim.get_town_activity().get(130, {})
		var hb_before: Dictionary = main.society_view.places.harbours.duplicate()
		var bytes: PackedByteArray = main.sim.save_bytes()
		main.sim.load_bytes(bytes)
		main.set_paused(true)
		main._forget_planet()
		await _wait_for(func(): return not main.state.get("busy", true) and main.state.get("locked", false), 60.0)
		main.set_paused(true)
		main.come_down(true)
		main.society_view.sync(main.state)
		await _wait_places_ready(true)
		var act_after: Dictionary = main.sim.get_town_activity().get(130, {})
		var hb_after: Dictionary = main.society_view.places.harbours.duplicate()
		var ok: bool = bool(act_before.get("sea_closed_by_storm", false)) == bool(act_after.get("sea_closed_by_storm", false)) \
			and int(act_before.get("storm_draw_goods", -1)) == int(act_after.get("storm_draw_goods", -2)) \
			and hb_before.get(130, "") == hb_after.get(130, "") \
			and hb_before.get(29, "") == hb_after.get(29, "")
		print("SAVE REOPEN PARITY: ", "OK" if ok else "MISMATCH", " before=", hb_before, " after=", hb_after)
		await _snap("town_storms_reopen_130_walk", c130["walk_target"], 0.0046, c130["walk_heading"], 25.0)


func _town_clip(stage: String) -> void:
	var c130 := _cam_spec_for(130)
	await look(c130["walk_target"], 0.0048, c130["walk_heading"], 25.0)
	await _wait_places_ready()
	_hide_all_ui()
	var clip_dir := dir.path_join(stage)
	DirAccess.make_dir_recursive_absolute(clip_dir)
	var tr: TradeView = main.society_view.trade
	var ta: TownActivityView = main.society_view.town_activity
	var flow0: float = main.flow_time
	for i in CLIP_LEN:
		main.flow_time = flow0 + i * CLIP_STEP
		tr.drive = CLIP_STEP * 0.035
		ta.drive = CLIP_STEP * 0.22
		await tree.process_frame
		await RenderingServer.frame_post_draw
		_scaled(CLIP_W).save_png(clip_dir.path_join("%04d.png" % i))
	tr.drive = -1.0
	ta.drive = -1.0
	main.ui.visible = true
	print("town clip %s: %d frames at %s" % [stage, CLIP_LEN, clip_dir])


func _slow_check() -> void:
	var c130 := _cam_spec_for(130)
	await look(c130["walk_target"], 0.0046, c130["walk_heading"], 25.0)
	await _wait_places_ready()
	var tr: TradeView = main.society_view.trade
	var ta: TownActivityView = main.society_view.town_activity
	tr.drive = -1.0
	ta.drive = -1.0
	main.set_speed(0)  # slowest society speed (1 day/s)
	main.set_paused(false)
	for _i in 20:
		await tree.process_frame
	var tp0: float = tr._phase
	var ap0: float = ta._phase
	for _i in 25:
		await tree.process_frame
	var tp1: float = tr._phase
	var ap1: float = ta._phase
	main.set_paused(true)
	for _i in 10:
		await tree.process_frame
	var tp2: float = tr._phase
	var ap2: float = ta._phase
	for _i in 15:
		await tree.process_frame
	var tp3: float = tr._phase
	var ap3: float = ta._phase
	var ran_ok := (tp1 > tp0 + 0.001) and (ap1 > ap0 + 0.01)
	var paused_ok := absf(tp3 - tp2) < 1e-6 and absf(ap3 - ap2) < 1e-6
	print("SLOW MOTION CHECK: ran_ok=%s paused_ok=%s d_trade=%.4f d_town=%.4f" % [str(ran_ok), str(paused_ok), tp1 - tp0, ap1 - ap0])
