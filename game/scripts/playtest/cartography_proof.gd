# Windowed visual proof, Level-8 simulation invariance check, and A/B/B/A
# rendering cost benchmark for Cartography, map-layer presentation and zoom.
# Run via:
#   godot --path game --resolution 1920x1080 --audio-driver Dummy -- \
#       --cartography-proof=<out_dir> --save=<save_path> --graphics=2 --settle=15
extends RefCounted

var main: Node
var tree: SceneTree
var _out_dir := ""


func _frames(n: int) -> void:
	for _i in n:
		await tree.process_frame


func _wait_for(cond: Callable, seconds := 45.0) -> bool:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		if cond.call():
			return true
		await tree.process_frame
	return cond.call()


func _shot(filename: String) -> void:
	await _frames(4)
	await RenderingServer.frame_post_draw
	var img: Image = tree.root.get_viewport().get_texture().get_image()
	var path := _out_dir.path_join(filename)
	if filename.ends_with(".jpg"):
		img.save_jpg(path, 0.92)
	else:
		img.save_png(path)
	print("SHOT ", path)


func _measure_frames(count: int, warmup := 20) -> Dictionary:
	await _frames(warmup)
	var samples := PackedFloat64Array()
	samples.resize(count)
	var prev := Time.get_ticks_usec()
	for i in count:
		await tree.process_frame
		var now := Time.get_ticks_usec()
		samples[i] = float(now - prev) / 1000.0
		prev = now
	var sorted := Array(samples)
	sorted.sort()
	var sum := 0.0
	for v in sorted:
		sum += float(v)
	var avg := sum / float(maxi(1, sorted.size()))
	var p50 := float(sorted[int(sorted.size() * 0.50)])
	var p95 := float(sorted[mini(sorted.size() - 1, int(sorted.size() * 0.95))])
	var p99 := float(sorted[mini(sorted.size() - 1, int(sorted.size() * 0.99))])
	return {
		"avg_ms": avg,
		"p50_ms": p50,
		"p95_ms": p95,
		"p99_ms": p99,
		"fps": 1000.0 / maxf(avg, 0.001),
	}


func run(main_node: Node, opts: Dictionary) -> int:
	main = main_node
	tree = main.get_tree()
	_out_dir = String(opts.get("cartography-proof", ""))
	var save_path := String(opts.get("save", ""))
	if _out_dir == "" or save_path == "":
		printerr("cartography-proof: --cartography-proof=<dir> and --save=<path> are required")
		return 2
	DirAccess.make_dir_recursive_absolute(_out_dir)

	# Disable vsync so frame-time measurements reflect actual GPU/CPU cost.
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Game.settings["thematic_projection"] = "flat"
	Game.settings["thematic_min_dist"] = CameraRig.THEMATIC_MIN_DIST
	Game.settings["management"] = false
	main.rig.set_thematic_min_dist(CameraRig.THEMATIC_MIN_DIST)

	var automation: Node = main.get_node("Automation")
	if not await automation._load_still(save_path):
		return 3
	main.name_dialog.hide()
	main.name_dialog.is_open = false
	main.ui.shell.close()
	if main.ui.layers.is_open:
		main.ui.layers.toggle()
	await _frames(8)
	main.society_view.sync(main.state)
	await _frames(6)

	var grid_lvl := int(main.state.get("grid_level", -1))
	var cell_cnt := int(main.state.get("cell_count", 0))
	var era_yr := float(main.state.get("era_years", 0.0))
	var groups: Array = main.groups()
	var peoples: Array = main.state.get("society", {}).get("peoples", [])
	print("WORLD loaded: grid_level=%d cells=%d era_years=%.2f groups=%d peoples=%d" % [
		grid_lvl, cell_cnt, era_yr, groups.size(), peoples.size()])
	if groups.is_empty():
		printerr("cartography-proof: loaded save has no settlements")
		return 3

	# Pick the largest living settlement as the focal subject across all matched views.
	var focal: Dictionary = groups[0]
	for g in groups:
		if float(g.get("population", 0.0)) > float(focal.get("population", 0.0)):
			focal = g
	var focal_dir: Vector3 = (focal["direction"] as Vector3).normalized()
	var focal_id := int(focal["id"])
	var focal_name := String(focal.get("name", "settlement"))
	print("FOCAL settlement: id=%d name=%s pop=%.0f" % [focal_id, focal_name, float(focal.get("population", 0.0))])

	# Stabilize lighting for deterministic matched comparisons.
	var fframe: Array = RegionView.frame_at(focal_dir)
	main.sun_hold = (focal_dir * 0.72 - (fframe[2] as Vector3) * 0.45 + (fframe[1] as Vector3) * 0.35).normalized()
	main.ui.day_night_enabled = true

	var rig = main.rig
	var flat = main.flat_map
	var results := {
		"world": {
			"grid_level": grid_lvl,
			"cells": cell_cnt,
			"era_years": era_yr,
			"groups": groups.size(),
			"peoples": peoples.size(),
			"focal_id": focal_id,
			"focal_name": focal_name,
		},
		"benchmarks": {},
		"invariance": {},
	}

	# --- 1. Matched PLANET views (True colour, 3D Thematic Peoples, 2D Flat Peoples, 2D Flat Temperature + LayerPanel) ---
	main.set_overlay(0)
	rig.frame(focal_dir, 2.2, 0.0, deg_to_rad(90.0))
	await _frames(12)
	await _shot("01-planet-true-color.jpg")

	main.set_thematic_projection("globe")
	main.set_overlay(Globe.SOCIETY + 1)  # Peoples
	await _wait_for(func(): return main._society_task < 0 and main._society_tex != null, 20.0)
	await _frames(10)
	await _shot("02-planet-3d-peoples.jpg")

	# Measure lazy 1024x512 MapLookup worker build + GPU upload on first entry to 2D Flat Map.
	var t_lu0 := Time.get_ticks_usec()
	main.set_thematic_projection("flat")
	await _wait_for(func(): return flat._lookup_cells != null, 20.0)
	var lookup_ms := float(Time.get_ticks_usec() - t_lu0) / 1000.0
	results["lookup_cold_ms"] = lookup_ms
	print("LOOKUP 1024x512 worker build + upload: %.2f ms" % lookup_ms)
	await _frames(10)
	await _shot("03-planet-2d-peoples.jpg")

	# 2D Flat Map — Temperature with LayerPanel open (shows projection switcher, compare arrows, zoom limit, legend).
	main.set_overlay(1)  # Temperature
	if not main.ui.layers.is_open:
		main.ui.layers.toggle()
	await _frames(10)
	await _shot("04-planet-2d-temperature.jpg")
	if main.ui.layers.is_open:
		main.ui.layers.toggle()
	await _frames(4)

	# --- 2. Matched REGION views (dist = 0.12, ~765 km) ---
	main.set_overlay(0)
	rig.frame(focal_dir, 0.12, 0.0, deg_to_rad(82.0))
	await _wait_for(func(): return main.region_view.is_settled(), 20.0)
	await _frames(12)
	await _shot("05-region-true-color.jpg")

	main.set_thematic_projection("globe")
	main.set_overlay(Globe.SOCIETY + 1)  # Peoples
	await _wait_for(func(): return main._society_task < 0, 15.0)
	rig.frame(focal_dir, 0.12, 0.0, deg_to_rad(82.0))
	await _frames(10)
	await _shot("06-region-3d-peoples.jpg")

	main.set_thematic_projection("flat")
	flat.frame(focal_dir, 0.12)
	await _frames(10)
	# Show live settlement hover tooltip on the 2D flat map to prove picking alignment.
	var fsp: Vector2 = flat.project(focal_dir)
	var ftip: Dictionary = main.society_view.hover_info(fsp)
	results["region_2d_hover"] = {
		"screen_pos": [fsp.x, fsp.y],
		"group": int(ftip.get("group", -1)),
		"title": String(ftip.get("title", "")),
	}
	main.ui.part2._set_tip(ftip)
	main.ui.part2._place_tip(fsp)
	await _frames(4)
	await _shot("07-region-2d-peoples.jpg")
	main.ui.part2._set_tip({})

	# --- 3. Historical Atlas + Time Scrub on 2D Flat Map ---
	main.ui.shell.open_atlas("settlement", focal_id, "new")
	await _frames(8)
	var cur_yr := int(floor(era_yr)) + 1
	var scrub_yr := maxi(1, int(cur_yr * 0.45))
	if main.ui.shell._page != null and main.ui.shell._page.has_method("_set_scrub_year"):
		main.ui.shell._page._set_scrub_year(scrub_yr)
	flat.frame(focal_dir, 0.16)
	await _frames(8)
	await _shot("08-region-2d-atlas-scrubbed.jpg")
	main.ui.shell.close()
	await _frames(6)

	# --- 4. Seam & Pole view in 2D Flat Map (centered across +-180 deg, high northern latitude) ---
	main.set_overlay(Globe.SOCIETY + 1)
	var seam_pole_dir: Vector3 = MapProjection.lat_lon_to_dir(deg_to_rad(68.0), deg_to_rad(179.0))
	flat.frame(seam_pole_dir, 0.42)
	await _frames(8)
	await _shot("09-seam-pole-2d.jpg")

	# --- 5. Close ground exploration restored in True colour ---
	main.set_overlay(0)
	rig.frame(focal_dir, 0.00055, 0.45, deg_to_rad(28.0))
	await _wait_for(func(): return main.region_view.is_settled(), 30.0)
	await _frames(24)
	await _shot("10-close-true-color.jpg")

	# --- 6. A/B/B/A Rendering Cost Benchmark (1920x1080 High, vsync off, 90 frames x 2 passes each) ---
	var bench_configs := [
		["planet_true_3d", 0, "globe", 2.2, false],
		["planet_thematic_3d_peoples", Globe.SOCIETY + 1, "globe", 2.2, false],
		["planet_thematic_2d_peoples", Globe.SOCIETY + 1, "flat", 2.2, false],
		["planet_thematic_2d_temp", 1, "flat", 2.2, false],
		["region_true_3d", 0, "globe", 0.12, false],
		["region_thematic_3d_peoples", Globe.SOCIETY + 1, "globe", 0.12, false],
		["region_thematic_2d_peoples", Globe.SOCIETY + 1, "flat", 0.12, false],
		["region_thematic_2d_atlas", Globe.SOCIETY + 1, "flat", 0.16, true],
	]
	var passes := {}
	for cfg in bench_configs:
		passes[cfg[0]] = []
	var schedule := bench_configs.duplicate()
	var rev := bench_configs.duplicate()
	rev.reverse()
	schedule.append_array(rev)
	for cfg in schedule:
		var cname: String = cfg[0]
		var ov: int = cfg[1]
		var proj: String = cfg[2]
		var d: float = cfg[3]
		var atlas_on: bool = cfg[4]
		main.ui.shell.close()
		main.set_thematic_projection(proj)
		main.set_overlay(ov)
		if ov >= Globe.SOCIETY:
			await _wait_for(func(): return main._society_task < 0, 15.0)
		if main.flat_map_active():
			flat.frame(focal_dir, d)
		else:
			rig.frame(focal_dir, d, 0.0, deg_to_rad(85.0))
			if d < 0.5:
				await _wait_for(func(): return main.region_view.is_settled(), 15.0)
		if atlas_on:
			main.ui.shell.open_atlas("settlement", focal_id, "new")
		var m := await _measure_frames(90, 20)
		passes[cname].append(m)
		print("BENCH %s pass %d: avg=%.2f ms p95=%.2f ms (%.1f fps)" % [
			cname, passes[cname].size(), m["avg_ms"], m["p95_ms"], m["fps"]])
	main.ui.shell.close()
	for cname in passes:
		var p0: Dictionary = passes[cname][0]
		var p1: Dictionary = passes[cname][1]
		var avg := 0.5 * (float(p0["avg_ms"]) + float(p1["avg_ms"]))
		results["benchmarks"][cname] = {
			"avg_ms": avg,
			"p50_ms": 0.5 * (float(p0["p50_ms"]) + float(p1["p50_ms"])),
			"p95_ms": 0.5 * (float(p0["p95_ms"]) + float(p1["p95_ms"])),
			"p99_ms": 0.5 * (float(p0["p99_ms"]) + float(p1["p99_ms"])),
			"fps": 1000.0 / maxf(avg, 0.001),
			"passes": [p0, p1],
		}

	# --- 7. Level-8 Simulation Invariance Proof (exact save-byte SHA-256 across 3 view modes) ---
	# Stop the background sim thread so run_ticks_now steps synchronously and deterministically.
	var raw_bytes := FileAccess.get_file_as_bytes(save_path)
	main.sim.stop()
	var hashes := {}
	var byte_sizes := {}
	var end_years := {}
	for mode_spec in [
		["true_color_close", 0, "globe", 0.001],
		["thematic_3d_orbit", Globe.SOCIETY + 1, "globe", 2.2],
		["thematic_2d_flat_atlas", Globe.SOCIETY + 1, "flat", 0.14],
	]:
		var mname: String = mode_spec[0]
		main.sim.load_bytes(raw_bytes)
		main.sim.run_ticks_now(0)
		main.sim.fetch_snapshot()
		main.sim.set_attention(0)
		main.sim.set_speed(6)  # 1 year/s
		main.sim.set_paused(false)
		main.set_thematic_projection(mode_spec[2])
		main.set_overlay(mode_spec[1])
		if main.flat_map_active():
			flat.frame(focal_dir, float(mode_spec[3]))
		else:
			rig.frame(focal_dir, float(mode_spec[3]), 0.0)
		# Advance 300 ticks across 3 legs, exercising layer switches, 2D pan, and Atlas queries in 2D mode.
		for step_i in 3:
			main.sim.run_ticks_now(100)
			main.sim.fetch_snapshot()
			if mname == "thematic_2d_flat_atlas":
				main.set_overlay(1 if step_i == 1 else (Globe.SOCIETY + 4 if step_i == 2 else Globe.SOCIETY + 1))
				flat.drag(Vector2(-80.0, 20.0))
				main.sim.get_historical_atlas_index()
				main.sim.get_historical_atlas_subject("settlement", focal_id)
		main.sim.set_paused(true)
		var out_bytes: PackedByteArray = main.sim.save_bytes()
		var ctx := HashingContext.new()
		ctx.start(HashingContext.HASH_SHA256)
		ctx.update(out_bytes)
		var hex := ctx.finish().hex_encode()
		hashes[mname] = hex
		byte_sizes[mname] = out_bytes.size()
		end_years[mname] = float(main.sim.get_state().get("era_years", 0.0))
		print("INVARIANCE %s: era_years=%.4f bytes=%d sha256=%s" % [mname, end_years[mname], out_bytes.size(), hex])
	var all_match: bool = hashes["true_color_close"] == hashes["thematic_3d_orbit"] \
		and hashes["true_color_close"] == hashes["thematic_2d_flat_atlas"] \
		and byte_sizes["true_color_close"] == byte_sizes["thematic_2d_flat_atlas"]
	results["invariance"] = {
		"grid_level": grid_lvl,
		"ticks": 300,
		"identical": all_match,
		"hashes": hashes,
		"byte_sizes": byte_sizes,
		"end_years": end_years,
	}
	print("INVARIANCE ALL_MATCH=", all_match)

	var jf := FileAccess.open(_out_dir.path_join("proof_results.json"), FileAccess.WRITE)
	jf.store_string(JSON.stringify(results, "  ", false))
	jf.close()
	print("PROOF_DONE")
	return 0 if all_match else 4
