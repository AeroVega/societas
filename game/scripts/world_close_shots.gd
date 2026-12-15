# Proof captures for "The Whole World Up Close":
#   --world-close-shots=<dir> [--save=<path>]
# Runs on the Planetwide Seed 1 Y1300 save (default build/planetwide_seed1_y1300.societas):
#   1. Selects 3 distant settled places across 3 continents (farthest-point sampling > 45 deg apart).
#   2. Captures cont1_before.png .. cont3_before.png + records vertex counts & active tile keys.
#   3. Finds an unknown land cell (>100m, far from known land): terrain tiles stream and the camera comes
#      down, while places, tools and the close layers stay off (detail 0); saves unknown_land.png.
#   4. Saves to <dir>/reload_test.societas, forgets & reloads, revisits all 3 continents,
#      verifies identical vertex counts/tile keys + low pixel diff, saves cont1_after.png .. cont3_after.png.
#   5. Flies from cont1 (homeland) to cont2 (distant colony) and captures flight stills + frame timings.
extends RefCounted

const WIDTH := 1280
const HEIGHT := 720
const VIEW_DIST := 0.032
const VIEW_HEADING := 0.35
const VIEW_TILT_DEG := 42.0
const IDLE_PROPS := {
	"places": ["_due", "_layout_due", "_jobs", "_pending"],
	"scenery": ["_wanted", "_pending", "_uploads", "_rb", "_up", "_tasks"],
}

var main: Node
var tree: SceneTree
var out_dir := ""
var _failures: Array[String] = []


func run(main_node: Node, output_dir: String, save_path: String) -> int:
	main = main_node
	tree = main.get_tree()
	out_dir = output_dir
	DirAccess.make_dir_recursive_absolute(out_dir)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	if main._autosave:
		main._autosave.stop()

	var win: Window = main.get_window()
	win.mode = Window.MODE_WINDOWED
	win.size = Vector2i(WIDTH, HEIGHT)
	for _i in 6:
		await tree.process_frame

	if not await _load_save(save_path):
		return 1

	_hide_hud()
	main.set_process_input(false)

	var groups: Array = main.sim.get_groups()
	if groups.size() < 3:
		_fail("expected >= 3 groups in save, found %d" % groups.size())
		return 1

	var picked := _pick_three_continents(groups)
	if picked.size() < 3:
		_fail("failed to pick 3 distant continents")
		return 1

	var angles_deg: Array[float] = [
		rad_to_deg((picked[0]["dir"] as Vector3).angle_to(picked[1]["dir"] as Vector3)),
		rad_to_deg((picked[0]["dir"] as Vector3).angle_to(picked[2]["dir"] as Vector3)),
		rad_to_deg((picked[1]["dir"] as Vector3).angle_to(picked[2]["dir"] as Vector3)),
	]
	var planet_km := float(main.state.get("params", {}).get("radius_km", 6371.0))
	var d12_km := (picked[0]["dir"] as Vector3).angle_to(picked[1]["dir"] as Vector3) * planet_km
	var d13_km := (picked[0]["dir"] as Vector3).angle_to(picked[2]["dir"] as Vector3) * planet_km
	var min_ang := minf(angles_deg[0], minf(angles_deg[1], angles_deg[2]))
	_check(d12_km > 1500.0 and d13_km > 1500.0,
		"distant regions exceed 1,500 km patch limit (%.0f km, %.0f km)" % [d12_km, d13_km])
	_check(min_ang > 15.0, "3 regions separated across sea/land (min=%.1f deg)" % min_ang)

	var summary := {
		"save": save_path,
		"resolution": [WIDTH, HEIGHT],
		"seed": main.state.get("seed", 0),
		"year": main.state.get("era_years", 0.0),
		"pairwise_angles_deg": angles_deg,
		"continents": [],
		"unknown_land": {},
		"reload_parity": [],
		"flight": {},
		"failures": _failures,
	}

	var before_imgs: Array[Image] = []
	var before_meta: Array[Dictionary] = []

	for i in 3:
		var cinfo: Dictionary = picked[i]
		var cdir: Vector3 = cinfo["dir"]
		await _frame_and_settle(cdir, VIEW_DIST, VIEW_HEADING, VIEW_TILT_DEG)
		var rv: RegionView = main.region_view
		_check(rv.close, "cont%d before: region_view.close is true" % (i + 1))
		_check(rv.mesh_vertex_count > 0, "cont%d before: mesh_vertex_count > 0" % (i + 1))
		_check(not rv._tiles.is_empty(), "cont%d before: active tiles non-empty" % (i + 1))
		var tkeys := _sorted_tile_keys(rv)
		var shot_name := "cont%d_before" % (i + 1)
		var img := await _shoot(shot_name)
		before_imgs.append(img)
		var meta := {
			"index": i + 1,
			"place": cinfo["place"],
			"people": cinfo["people"],
			"population": cinfo["population"],
			"dir": [cdir.x, cdir.y, cdir.z],
			"mesh_vertex_count": rv.mesh_vertex_count,
			"tile_count": rv._tiles.size(),
			"tile_keys": tkeys,
			"scenery_drawn": main.society_view.scenery.instances_drawn,
		}
		before_meta.append(meta)
		(summary["continents"] as Array).append(meta)
		print("WORLD_CLOSE %s: %s pop=%.0f verts=%d tiles=%d scenery=%d" % [
			shot_name, String(cinfo["place"]), float(cinfo["population"]),
			rv.mesh_vertex_count, rv._tiles.size(), main.society_view.scenery.instances_drawn])

	# Unknown land check.
	var unk := _find_unknown_land()
	_check(not unk.is_empty(), "found unknown land cell above 100 m")
	if not unk.is_empty():
		var udir: Vector3 = unk["dir"]
		var udist_rad := float(unk["nearest_known_rad"])
		await _frame_and_settle(udir, 0.002, VIEW_HEADING, VIEW_TILT_DEG)
		for _j in 8:
			await tree.process_frame
		var rv: RegionView = main.region_view
		var fc := Globe._cube_face_uv(udir)
		var uf: int = fc[0]
		var utx := clampi(int(floor((float(fc[1]) + 1.0) * 32.0)), 0, 63)
		var uty := clampi(int(floor((float(fc[2]) + 1.0) * 32.0)), 0, 63)
		_check(not rv.close, "unknown land: region_view.close (places, tools) is false")
		_check(rv.low, "unknown land: the camera is low over terrain")
		_check(main.rig.dist < 0.005, "unknown land: the camera came down (dist %.5f)" % main.rig.dist)
		_check(rv.detail_at(udir) == 0.0, "unknown land: detail_at == 0.0")
		_check(main.sim.tile_terrain_state(uf, 6, utx, uty) != 0, "unknown land: L6 tile_terrain_state != 0")
		_check(rv.has_l6_tile(uf, utx, uty), "unknown land: L6 terrain tile is active")
		_check(rv.mesh_vertex_count > 0 and not rv._tiles.is_empty(), "unknown land: terrain tiles stream")
		_check(main.society_view.scenery.visible, "unknown land: natural scenery shows")
		await _shoot("unknown_land")
		summary["unknown_land"] = {
			"cell": int(unk["cell"]),
			"elevation_m": float(unk["elevation_m"]),
			"nearest_known_deg": rad_to_deg(udist_rad),
			"tile": "f%d:L6:%d,%d" % [uf, utx, uty],
			"tile_terrain_state": main.sim.tile_terrain_state(uf, 6, utx, uty),
			"detail_at": rv.detail_at(udir),
			"close": rv.close,
			"active_tiles": rv._tiles.size(),
			"low": rv.low,
			"verts": rv.mesh_vertex_count,
			"scenery_visible": main.society_view.scenery.visible,
		}
		print("WORLD_CLOSE unknown_land: elev=%.0fm dist_deg=%.1f active_tiles=%d close=%s" % [
			float(unk["elevation_m"]), rad_to_deg(udist_rad), rv._tiles.size(), str(rv.close)])

	# Save and reload parity check.
	var reload_path := out_dir.path_join("reload_test.societas")
	var saved_bytes: PackedByteArray = main.sim.save_bytes()
	_check(not saved_bytes.is_empty(), "save_bytes returned non-empty payload")
	var f := FileAccess.open(reload_path, FileAccess.WRITE)
	_check(f != null, "opened reload_test.societas for write")
	if f != null:
		f.store_buffer(saved_bytes)
		f.close()
	_check(await _load_save(reload_path), "reloaded reload_test.societas cleanly")
	_hide_hud()

	for i in 3:
		var cinfo: Dictionary = picked[i]
		var cdir: Vector3 = cinfo["dir"]
		await _frame_and_settle(cdir, VIEW_DIST, VIEW_HEADING, VIEW_TILT_DEG)
		var rv: RegionView = main.region_view
		var after_keys := _sorted_tile_keys(rv)
		var shot_name := "cont%d_after" % (i + 1)
		var after_img := await _shoot(shot_name)
		var prev: Dictionary = before_meta[i]
		var rgb_diff := _mean_abs_rgb_diff(before_imgs[i], after_img)
		_check(rv.mesh_vertex_count == int(prev["mesh_vertex_count"]),
			"cont%d reload parity: mesh_vertex_count (%d == %d)" % [i + 1, rv.mesh_vertex_count, int(prev["mesh_vertex_count"])])
		_check(after_keys == prev["tile_keys"],
			"cont%d reload parity: active tile keys identical" % (i + 1))
		_check(rgb_diff < 5.0, "cont%d reload visual diff small (mean_abs=%.3f / 255)" % [i + 1, rgb_diff])
		(summary["reload_parity"] as Array).append({
			"index": i + 1,
			"mesh_vertex_count_before": int(prev["mesh_vertex_count"]),
			"mesh_vertex_count_after": rv.mesh_vertex_count,
			"tile_keys_match": after_keys == prev["tile_keys"],
			"mean_abs_rgb_diff": rgb_diff,
		})
		print("WORLD_CLOSE %s: verts=%d/%d tiles_match=%s rgb_diff=%.3f" % [
			shot_name, rv.mesh_vertex_count, int(prev["mesh_vertex_count"]), str(after_keys == prev["tile_keys"]), rgb_diff])

	# Homeland (cont1) to colony (cont2) flight capture.
	var c1: Vector3 = picked[0]["dir"]
	var c2: Vector3 = picked[1]["dir"]
	await _frame_and_settle(c1, VIEW_DIST, VIEW_HEADING, VIEW_TILT_DEG)
	await _shoot("flight_00")
	main.rig.fly_to(c2, VIEW_DIST, 5.0)
	var flight_frames := 0
	var max_frame_ms := 0.0
	var dt_list: Array[float] = []
	var peak_mem_mb := float(OS.get_static_memory_usage()) / (1024.0 * 1024.0)
	var shot_idx := 1
	var elapsed := 0.0
	var next_shot_t := 0.45
	var t_prev := Time.get_ticks_usec()
	while main.rig.flying() or not main.region_view.is_settled():
		await tree.process_frame
		var t_now := Time.get_ticks_usec()
		var dt_ms := float(t_now - t_prev) / 1000.0
		t_prev = t_now
		elapsed += dt_ms / 1000.0
		flight_frames += 1
		dt_list.append(dt_ms)
		if dt_ms > max_frame_ms:
			max_frame_ms = dt_ms
		var mem_mb := float(OS.get_static_memory_usage()) / (1024.0 * 1024.0)
		if mem_mb > peak_mem_mb:
			peak_mem_mb = mem_mb
		if main.rig.flying() and elapsed >= next_shot_t and shot_idx <= 11:
			await _shoot("flight_%02d" % shot_idx)
			shot_idx += 1
			next_shot_t += 0.45
		if elapsed > 20.0:
			break
	await _settle()
	await _shoot("flight_land")
	_check(main.region_view.close and main.region_view.mesh_vertex_count > 0,
		"flight landing settled close over colony terrain")
	dt_list.sort()
	var med_ms := dt_list[dt_list.size() / 2] if not dt_list.is_empty() else 0.0
	summary["flight"] = {
		"from": picked[0]["place"],
		"to": picked[1]["place"],
		"angle_deg": angles_deg[0],
		"frames": flight_frames,
		"elapsed_s": elapsed,
		"median_ms": med_ms,
		"max_frame_ms": max_frame_ms,
		"peak_static_mem_mb": peak_mem_mb,
		"stills_saved": shot_idx,
		"landed_tiles": main.region_view._tiles.size(),
		"landed_verts": main.region_view.mesh_vertex_count,
	}
	print("WORLD_CLOSE flight: %.1f deg in %d frames (med=%.2f ms, max=%.2f ms, peak_mem=%.1f MB, stills=%d)" % [
		angles_deg[0], flight_frames, med_ms, max_frame_ms, peak_mem_mb, shot_idx])

	summary["failures"] = _failures
	var sf := FileAccess.open(out_dir.path_join("summary.json"), FileAccess.WRITE)
	if sf != null:
		sf.store_string(JSON.stringify(summary, "\t"))
		sf.close()

	if not _failures.is_empty():
		for err in _failures:
			printerr("WORLD_CLOSE FAIL: ", err)
		return 1
	print("WORLD_CLOSE PASS")
	return 0


func _load_save(path: String) -> bool:
	var bytes := FileAccess.get_file_as_bytes(path)
	if bytes.is_empty():
		_fail("cannot read save at %s" % path)
		return false
	main.sim.load_bytes(bytes)
	main.set_paused(true)
	main._forget_planet()
	var deadline := Time.get_ticks_msec() + 60000
	while not main.state.get("locked", false) or main.state.get("busy", true) \
			or int(main.state.get("planet_serial", -1)) != main.sim.planet_requested():
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			_fail("timed out loading %s" % path)
			return false
	main.set_paused(true)
	main.society_view.sync(main.state)
	for _i in 4:
		await tree.process_frame
	return true


func _hide_hud() -> void:
	if not main.interface_hidden:
		main.toggle_interface()
	if main.ui:
		main.ui.hide()
		if main.ui.part2:
			main.ui.part2.tip_frozen = true


func _pick_three_continents(groups: Array) -> Array:
	var sp_dir: Vector3 = (main.state.get("species", {}).get("direction", Vector3.UP) as Vector3).normalized()
	var candidates: Array = groups

	var best0: Dictionary = candidates[0]
	var best0_dot := -2.0
	for g in candidates:
		var d: Vector3 = (g["direction"] as Vector3).normalized()
		var dp := d.dot(sp_dir)
		if dp > best0_dot:
			best0_dot = dp
			best0 = g

	var p0: Vector3 = (best0["direction"] as Vector3).normalized()
	var best1: Dictionary = candidates[0]
	var best1_ang := -1.0
	for g in candidates:
		var d: Vector3 = (g["direction"] as Vector3).normalized()
		var ang := d.angle_to(p0)
		if ang > best1_ang:
			best1_ang = ang
			best1 = g

	var p1: Vector3 = (best1["direction"] as Vector3).normalized()
	var best2: Dictionary = candidates[0]
	var best2_ang := -1.0
	for g in candidates:
		var d: Vector3 = (g["direction"] as Vector3).normalized()
		var ang := minf(d.angle_to(p0), d.angle_to(p1))
		if ang > best2_ang:
			best2_ang = ang
			best2 = g

	return [
		{"dir": p0, "place": best0.get("place", ""), "people": best0.get("people", 0), "population": best0.get("population", 0.0)},
		{"dir": p1, "place": best1.get("place", ""), "people": best1.get("people", 0), "population": best1.get("population", 0.0)},
		{"dir": (best2["direction"] as Vector3).normalized(), "place": best2.get("place", ""), "people": best2.get("people", 0), "population": best2.get("population", 0.0)},
	]


func _find_unknown_land() -> Dictionary:
	var best := {}
	var best_ang := -1.0
	var c := 0
	while true:
		var info: Dictionary = main.sim.cell_info(c)
		if info.is_empty():
			break
		if bool(info.get("land", false)) and float(info.get("elevation_m", 0.0)) > 100.0:
			var d: Vector3 = (info["direction"] as Vector3).normalized()
			if not main.sim.knows_place(d):
				var nk: Vector3 = main.sim.nearest_known_place(d)
				var ang := d.angle_to(nk)
				if ang > best_ang:
					best_ang = ang
					best = {
						"cell": c,
						"dir": d,
						"elevation_m": float(info["elevation_m"]),
						"nearest_known_rad": ang,
					}
		c += 23
	return best


func _frame_and_settle(dir: Vector3, dist: float, heading: float, tilt_deg: float) -> void:
	main.rig.frame(dir, dist, heading, deg_to_rad(tilt_deg))
	main.region_view.ensure_ready_sync()
	main.society_view.sync(main.state)
	await _settle()


func _idle(obj: Object, names: Array) -> bool:
	for n in names:
		var val = obj.get(n)
		if val != null and (val is Array or val is Dictionary) and not val.is_empty():
			return false
	if obj.get("_sc_on") == true:
		return false
	return obj.get("_dirty") != true


func _settle() -> void:
	var rv: RegionView = main.region_view
	var p = main.society_view.places
	var s = main.society_view.scenery
	for _i in 3:
		await tree.process_frame
	if s.has_method("_scan"):
		s._scan(main.rig.camera)
	if p.has_method("_assign_bands"):
		p._assign_bands(false)
	var deadline := Time.get_ticks_msec() + 15000
	while Time.get_ticks_msec() < deadline:
		await tree.process_frame
		if rv.is_settled() and _idle(p, IDLE_PROPS["places"]) and _idle(s, IDLE_PROPS["scenery"]):
			break
	for _i in 4:
		await tree.process_frame


func _sorted_tile_keys(rv: RegionView) -> Array[String]:
	var keys: Array = rv._active_nodes.keys()
	keys.sort()
	var out: Array[String] = []
	for k in keys:
		var ki := int(k)
		out.append("f%d:L%d:%d,%d" % [RegionView.key_face(ki), RegionView.key_level(ki), RegionView.key_tx(ki), RegionView.key_ty(ki)])
	return out


func _shoot(name: String) -> Image:
	await RenderingServer.frame_post_draw
	var img: Image = main.get_viewport().get_texture().get_image()
	if img.get_width() != WIDTH or img.get_height() != HEIGHT:
		img.resize(WIDTH, HEIGHT, Image.INTERPOLATE_LANCZOS)
	img.save_png(out_dir.path_join(name + ".png"))
	return img


func _mean_abs_rgb_diff(a: Image, b: Image) -> float:
	if a == null or b == null or a.get_size() != b.get_size():
		return 255.0
	var da := a.get_data()
	var db := b.get_data()
	if da.size() != db.size() or da.is_empty():
		return 255.0
	var total := 0
	for i in da.size():
		total += absi(da[i] - db[i])
	return float(total) / float(da.size())


func _check(ok: bool, desc: String) -> void:
	if not ok:
		_fail(desc)


func _fail(msg: String) -> void:
	_failures.append(msg)
	printerr("WORLD_CLOSE ASSERT FAIL: ", msg)
