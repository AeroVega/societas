# Repeatable frame-rate benchmark (technical design 6). Flies the camera
# around the default planet at several time speeds, up to 1 million years per
# second, switching overlays, and in two segments sculpts in drags (one of
# them undoing every second drag). Three segments run events (sprint 4): a
# volcanic age at 100,000 years per second, a new one every 3 s at 1 million
# years per second (one erupting while the last fades), and comets. Reports
# average and 1%-low frame rates plus the simulation's per-layer tick times.
# Then (sprint 6) it commits the world, lets the people live (sprint 7: five
# centuries and more, until several peoples have parted and met), and runs
# Part 2's speeds in the homeland view with the peoples, their routes and
# voices, the rivers and the close-up terrain on screen, one at the top
# speed from orbit, one with the rain tool armed (its preview runs with
# every snapshot) and one with the river tool armed (its plan too).
# Run through tools/benchmark.ps1.
extends RefCounted

const SEGMENT_SECONDS := 15.0   # a reportable run; --segment-seconds=<n> shortens it for a quick look (the 1% low is noisier)
var segment_seconds := SEGMENT_SECONDS
const WARMUP_SECONDS := 1.0
# [label, speed index, action: "" none, "sculpt" drags, "undo" drags with an
# undo after every second one, "age" one volcanic age, "ages" a new age every
# 3 s, "comets" a comet every 2.5 s]
const SEGMENTS := [
	["1 day/s", 1, ""],
	["1 month/s", 3, ""],
	["1 year/s", 4, ""],
	["10 years/s", 5, ""],
	["1,000 years/s", 7, ""],
	["1 million years/s", 10, ""],
	["1 month/s, sculpting", 3, "sculpt"],
	["1 month/s, sculpting with undo", 3, "undo"],
	["100,000 years/s, a volcanic age", 9, "age"],
	["1 million years/s, volcanic ages", 10, "ages"],
	["1 month/s, comets", 3, "comets"],
]
# Part 2's speeds, in years a second (sprint 11: by what they are, not their
# place in Part 2's table, which gained slower speeds): [label, speed, view].
const PART2_SEGMENTS := [
	["Part 2, 1 season/s, homeland", 0.25, "homeland"],
	["Part 2, 1 year/s, homeland", 1.0, "homeland"],
	["Part 2, 3 years/s, homeland", 3.0, "homeland"],
	["Part 2, 10 years/s, homeland", 10.0, "homeland"],
	["Part 2, 30 years/s, homeland", 30.0, "homeland"],
	["Part 2, 30 years/s, planet view", 30.0, "orbit"],
	["Part 2, 1 year/s, rain armed", 1.0, "tool"],
	["Part 2, 1 year/s, river tool armed", 1.0, "river"],
	# Sprint 13: the views the visual overhaul draws for, held at one zoom
	# each (the homeland segments above swing between them): close up over
	# the homeland's villages, and regional.
	["Part 2, 1 year/s, close-up", 1.0, "close"],
	["Part 2, 1 year/s, regional", 1.0, "regional"],
	# One Continuous Zoom: from orbit down to the homeland's villages and back
	# once a segment, the camera following its goal as it follows the wheel.
	["Part 2, 1 year/s, zoom from orbit to the land and back", 1.0, "zoom"],
	["Part 2, 1 year/s, planetwide flight", 1.0, "fly"],
	["Part 2, 1 year/s, village streets", 1.0, "street"],
]

var main: Node
var _street := Vector3.ZERO
var _stops: Array[Vector3] = []


func run(main_node: Node, out_path: String) -> void:
	main = main_node
	main.profiling = OS.get_cmdline_user_args().has("--profile")
	var tree: SceneTree = main.get_tree()
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	RenderingServer.viewport_set_measure_render_time(main.get_viewport().get_viewport_rid(), true)
	main.ui.visible = true
	var results := []
	var t_start := Time.get_ticks_usec()
	var part1 := not OS.get_cmdline_user_args().has("--part2-only")
	var late := ""
	var only := ""  # --only=<text> picks segments in either part by label
	var jump_bench := 0.0  # --jump-bench=<years> benchmarks an in-game Time Jump on --part2-save
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--segment-seconds="):
			segment_seconds = clampf(float(a.trim_prefix("--segment-seconds=")), 3.0, 60.0)
		elif a.begins_with("--only="):
			only = a.trim_prefix("--only=")
		elif a.begins_with("--part2-save="):
			late = a.trim_prefix("--part2-save=")
		elif a.begins_with("--jump-bench="):
			jump_bench = maxf(1.0, float(a.trim_prefix("--jump-bench=")))
	if jump_bench > 0.0:
		if late != "":
			await _load_part2(tree, late)
		else:
			await _enter_part2(tree)
		var jump_report := await _run_jump_bench(tree, jump_bench, late)
		var jf := FileAccess.open(out_path, FileAccess.WRITE)
		jf.store_string(JSON.stringify(jump_report, "  "))
		jf.close()
		print(JSON.stringify(jump_report, "  "))
		return
	for seg in (SEGMENTS if part1 else []):
		if only != "" and not String(seg[0]).contains(only):
			continue
		# Each segment starts from the same planet, so events don't pile up.
		if String(seg[2]) in ["age", "ages", "comets"]:
			main.new_planet(Game.default_config())
			while not main.state.get("has_planet", false) or main.state.get("busy", true) or main._fate_seen < 0:
				await tree.process_frame
		results.append(await _segment(tree, seg[0], seg[1] if seg[1] is int else main.part2_speed(seg[1]), seg[2]))
	var part2_segments := PART2_SEGMENTS.filter(func(seg): return only == "" or String(seg[0]).contains(only))
	if not part2_segments.is_empty():
		if late != "":
			await _load_part2(tree, late)
		else:
			await _enter_part2(tree)
		_reading_tools()
		# Pick the route on the loaded world, before different machines can advance
		# different numbers of years at top speed.
		if part2_segments.any(func(seg): return seg[2] in ["fly", "street"]):
			var groups: Array = main.groups()
			if not groups.is_empty():
				var biggest: Dictionary = groups.reduce(func(a, b): return a if a.population >= b.population else b)
				_street = main.society_view.village_site(biggest)
			_stops = _flight_stops(main.state.species.direction, groups)
		for seg in part2_segments:
			results.append(await _segment(tree, seg[0], seg[1] if seg[1] is int else main.part2_speed(seg[1]), seg[2]))
	main.set_tool(-1)
	var all_frames := PackedFloat64Array()
	for r in results:
		all_frames.append_array(r["frames_ms"])
		r.erase("frames_ms")
	var report := {
		"date": Time.get_datetime_string_from_system(),
		"build": SimCore.build_info(),
		"part2_sha256": FileAccess.get_sha256(late) if late != "" else null,
		"cpu": OS.get_processor_name(),
		"cpu_threads": OS.get_processor_count(),
		"gpu": RenderingServer.get_video_adapter_name(),
		"gpu_driver": RenderingServer.get_video_adapter_api_version(),
		"godot": Engine.get_version_info()["string"],
		"renderer": GraphicsQuality.driver_report(),
		"viewport": "%dx%d" % [main.get_viewport().get_visible_rect().size.x, main.get_viewport().get_visible_rect().size.y],
		"window_mode": DisplayServer.window_get_mode(),
		"vsync": "disabled",
		"profile": main.profiling,
		"dismiss_naming": OS.get_cmdline_user_args().has("--dismiss-naming"),
		"street": str(_street),
		"flight_stops": str(_stops),
		"warmup_seconds": WARMUP_SECONDS,
		"grid_level": main.state.get("grid_level", -1),
		"cells": main.state.get("cell_count", -1),
		"climate_level": main.state.get("climate_level", -1),
		"segment_seconds": segment_seconds,
		"segments": results,
		"overall": _stats(all_frames),
		"wall_seconds": (Time.get_ticks_usec() - t_start) / 1e6,
	}
	var f := FileAccess.open(out_path, FileAccess.WRITE)
	f.store_string(JSON.stringify(report, "  "))
	f.close()
	print(JSON.stringify(report, "  "))


# A Ledger for a Growing World: `--society-view=<0..8>` shows one of Part 2's society views
# through the segments, and `--follow-top` follows the two largest peoples and the three
# largest places, so the outliner keeps the ledger's rows building, to time what they cost.
func _reading_tools() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--society-view="):
			_part2_overlay = Globe.SOCIETY + clampi(int(a.trim_prefix("--society-view=")), 0, Globe.SOCIETY_VIEWS.size() - 1)
			main.set_overlay(_part2_overlay)
			print("benchmark: society view ", Globe.overlay_name(main.globe.overlay))
		elif a == "--follow-top":
			main.refresh_ledger_now()
			for kind in [0, 1]:
				var t: Dictionary = main.ledger_book.get("peoples" if kind == 0 else "places", {})
				var order := range(int(t.get("count", 0)))
				order.sort_custom(func(x, y): return t.population[x] > t.population[y])
				for i in mini(order.size(), 2 if kind == 0 else 3):
					main.follow(kind, int(t.id[order[i]]), true)


# Commits the world, names the people, calls rain on the plain (so they learn
# to sow) and lets two centuries pass, nothing stopping time.
func _enter_part2(tree: SceneTree) -> void:
	Game.set_setting("attention", 0)
	_choose_start_by_place()
	main.begin_age_of_life()
	while not main.in_ages() or main.journey.at < 0:
		await tree.process_frame
	main.journey.straight_to_people()
	while not main.name_dialog.is_open and String(main.state["species"]["name"]) == "":
		await tree.process_frame
	if main.name_dialog.is_open:
		main.name_dialog._edit.text = "Benchfolk"
		main.name_dialog._pick_mode(NameDialog.SANDBOX)  # every speed, as before the modes
		main.name_dialog._confirm()
	main._attention_sent = -1
	while not main.state.get("locked", false):
		await tree.process_frame
	main.sim.rain(main.state["species"]["plain_direction"])
	while main.state.get("era_years", 0.0) < 200.0 or (main.state["society"]["peoples"].size() < 3 and main.state.get("era_years", 0.0) < 900.0):
		main.take_generation_jump(100.0)
		while not main.jumping():
			await tree.process_frame
		while main.jumping():
			await tree.process_frame
	main.come_down(true)
	print("part 2 benchmark world: %d people in %d groups, %d peoples, %d contacts, known land %d km" % [
		int(main.state["society"]["population"]), main.state["society"]["group_count"], main.state["society"]["peoples"].size(),
		main.state["society"]["contacts"].size(), int(main.state["society"]["known_km"])])


# Sprint 8: Part 2 from a save (the walkthrough's late game, with old village
# sites), close up at the first old site if there is one.
func _load_part2(tree: SceneTree, path: String) -> void:
	Game.set_setting("attention", 0)
	main.sim.load_bytes(FileAccess.get_file_as_bytes(path))
	main.set_paused(true)
	main._forget_planet()
	while main.state.get("busy", true) or not main.state.get("locked", false):
		await tree.process_frame
	main._attention_sent = -1
	var at: Vector3 = main.state["species"]["direction"]
	var sites := 0
	for m in main.state["society"]["marks"]:
		if int(m["kind"]) == 2:
			if sites == 0:
				at = m["direction"]
			sites += 1
	main.travel.over(at)
	await tree.create_timer(2.0).timeout
	# Supplementary unobstructed play check. Keep the original saved-world
	# path intact so historical scorecards remain reproducible.
	if OS.get_cmdline_user_args().has("--dismiss-naming") and main.name_dialog.is_open:
		main.name_dialog._close()
	print("part 2 benchmark world (from %s): %d people in %d groups, %d peoples, %d old village sites, year %d" % [
		path, int(main.state["society"]["population"]), main.state["society"]["group_count"],
		main.state["society"]["peoples"].size(), sites,
		int(main.state["era_years"]) + 1])


# Measures a full in-game Time Jump on the loaded Part 2 world: wall-clock
# duration from click to final report snapshot, plus frame pacing throughout
# the jump and the settle frame at completion.
func _run_jump_bench(tree: SceneTree, years: float, late: String) -> Dictionary:
	if main.name_dialog.is_open:
		main.name_dialog._close()
	if main.play_mode() == 0:
		main.sim.choose_mode(NameDialog.SANDBOX)
		while main.play_mode() != NameDialog.SANDBOX:
			await tree.process_frame
	main.come_down(true, main.region_view.center)
	main.set_paused(true)
	for _i in 30:
		await tree.process_frame
	var from_era := float(main.state.get("era_years", 0.0))
	var start_ver := int(main.state.get("version", 0))
	var start_jumps := int(main.state.get("society", {}).get("jump", {}).get("jumps", 0))
	main.ui.shell.open("generations", {}, "new")
	await tree.process_frame
	var frames := PackedFloat64Array()
	var t_start := Time.get_ticks_usec()
	var prev := t_start
	main.ui.shell.take_jump(years)
	var saw_jumping := false
	while true:
		await tree.process_frame
		var now := Time.get_ticks_usec()
		frames.append((now - prev) / 1000.0)
		prev = now
		if main.jumping():
			saw_jumping = true
		var j: Dictionary = main.state.get("society", {}).get("jump", {})
		if int(j.get("jumps", 0)) > start_jumps and not bool(j.get("running", false)) and bool(main.state.get("paused", false)):
			break
		if (now - t_start) / 1e6 > 180.0:
			break
	# Include 3 post-jump frames so the completion snapshot upload and report build are measured.
	for _i in 3:
		await tree.process_frame
		var now := Time.get_ticks_usec()
		frames.append((now - prev) / 1000.0)
		prev = now
	var wall_s := (Time.get_ticks_usec() - t_start) / 1e6
	var stats := _stats(frames)
	var end_era := float(main.state.get("era_years", 0.0))
	return {
		"date": Time.get_datetime_string_from_system(),
		"save": late,
		"part2_sha256": FileAccess.get_sha256(late) if late != "" else null,
		"requested_years": years,
		"elapsed_years": snappedf(end_era - from_era, 0.001),
		"wall_seconds": snappedf(wall_s, 0.001),
		"years_per_second": snappedf((end_era - from_era) / maxf(wall_s, 1e-6), 0.01),
		"snapshots_published": int(main.state.get("version", 0)) - start_ver,
		"saw_jumping": saw_jumping,
		"groups": int(main.state.get("society", {}).get("group_count", 0)),
		"population": int(round(float(main.state.get("society", {}).get("population", 0.0)))),
		"report_changes": main.state.get("society", {}).get("jump", {}).get("report", []).size(),
		"frames": stats,
	}


func _flight_stops(home: Vector3, groups: Array) -> Array[Vector3]:
	var stops: Array[Vector3] = [home]
	for _k in 2:
		var best := Vector3.ZERO
		var best_d := -1.0
		for g in groups:
			var d := 1e9
			for stop in stops:
				d = minf(d, stop.angle_to(g.direction))
			if d > best_d:
				best_d = d
				best = g.direction
		if best != Vector3.ZERO and best_d > 0.1:
			stops.append(best)
	return stops


var _proc_sum := 0.0
var _proc_n := 0
var _draw_sum := 0.0
var _prim_sum := 0.0
var _gpu_sum := 0.0               # sprint 13: the viewport's GPU render time (ms)
var _render_cpu_sum := 0.0        # planetwide sprint: the viewport's render time on the CPU (ms)


func _segment(tree: SceneTree, label: String, speed: int, sculpt: String) -> Dictionary:
	main.set_paused(false)
	main.set_speed(speed)
	var frames := PackedFloat64Array()
	var tick := []
	var climate := []
	var publish := []
	var terrain := []
	var last_version := -1
	var start := Time.get_ticks_usec()
	var prev := start
	var first_interval_ms := -1.0
	var overlay := 0
	var last_overlay_switch := 0.0
	var last_stroke := 0.0
	var drag_started := -1.0
	var drags := 0
	var undos := 0
	var last_event := -100.0
	var events := 0
	var part2 := sculpt in ["homeland", "orbit", "tool", "river", "close", "regional", "zoom", "fly", "street"]
	var first_year := float(main.state.get("era_years", 0.0))
	if part2:
		if sculpt == "orbit" and main.region_view.close:
			main.toggle_region_view()
		elif sculpt != "orbit" and not main.region_view.close:
			main.come_down(true, main.region_view.center)
		main.set_tool(0 if sculpt == "tool" else (main.RIVER_TOOL if sculpt == "river" else -1))
	var home: Vector3 = main.state.get("species", {}).get("direction", Vector3.UP)
	var fly_stops := _stops
	var fly_leg := -1
	var worst_frames: Array = []
	var prev_phases := {}
	var prev_pipe_draw := int(Performance.get_monitor(Performance.PIPELINE_COMPILATIONS_DRAW))
	var prev_pipe_spec := int(Performance.get_monitor(Performance.PIPELINE_COMPILATIONS_SPECIALIZATION))
	while true:
		await tree.process_frame
		var now := Time.get_ticks_usec()
		# Keep the transition visible even if it finishes inside the warmup.
		if first_interval_ms < 0.0:
			first_interval_ms = (now - start) / 1000.0
		var t := (now - start) / 1e6
		if t >= segment_seconds:
			break
		if t >= WARMUP_SECONDS:
			if frames.is_empty():
				main.profile = {}  # the main thread's timings cover the frames measured, not the settling
				main.profile_frame = {}
			var fms := (now - prev) / 1000.0
			frames.append(fms)
			var pms := Performance.get_monitor(Performance.TIME_PROCESS) * 1000.0
			var gms := RenderingServer.viewport_get_measured_render_time_gpu(main.get_viewport().get_viewport_rid())
			var vrcpu := RenderingServer.viewport_get_measured_render_time_cpu(main.get_viewport().get_viewport_rid())
			var fscpu := RenderingServer.get_frame_setup_time_cpu()
			var rcms := vrcpu + fscpu
			_proc_sum += pms
			_proc_n += 1
			_draw_sum += Performance.get_monitor(Performance.RENDER_TOTAL_DRAW_CALLS_IN_FRAME)
			_prim_sum += Performance.get_monitor(Performance.RENDER_TOTAL_PRIMITIVES_IN_FRAME)
			_gpu_sum += gms
			_render_cpu_sum += rcms
			if main.profiling:
				var pd := int(Performance.get_monitor(Performance.PIPELINE_COMPILATIONS_DRAW))
				var ps := int(Performance.get_monitor(Performance.PIPELINE_COMPILATIONS_SPECIALIZATION))
				if fms > 8.0 or worst_frames.size() < 8:
					worst_frames.append({
						"ms": snappedf(fms, 0.01),
						"t": snappedf(t, 0.02),
						"gpu": snappedf(gms, 0.01),
						"vrcpu": snappedf(vrcpu, 0.01),
						"fscpu": snappedf(fscpu, 0.01),
						"rcpu": snappedf(rcms, 0.01),
						"pipe_d": pd - prev_pipe_draw,
						"pipe_s": ps - prev_pipe_spec,
						"phases": main.profile_frame.duplicate(),
						"prev_phases": prev_phases,
					})
					if worst_frames.size() > 24:
						worst_frames.sort_custom(func(a, b): return float(a["ms"]) > float(b["ms"]))
						worst_frames.resize(10)
				prev_pipe_draw = pd
				prev_pipe_spec = ps
				prev_phases = main.profile_frame.duplicate()
				main.profile_frame = {}
		elif main.profiling:
			prev_phases = main.profile_frame.duplicate()
			main.profile_frame = {}
		prev = now
		if main.state.get("paused", false) and part2:
			main.set_paused(false)
		if sculpt == "street":
			main.rig.frame(_street if _street != Vector3.ZERO else home, 0.32 / float(main.state.params.radius_km), t * TAU / 30.0, deg_to_rad(16.0))
		elif sculpt in ["homeland", "tool", "river"]:
			# Around the homeland, low over the land, coming closer and going higher.
			main.rig.frame(home, 0.07 + 0.035 * sin(t * 0.4), t * TAU / 20.0, deg_to_rad(32.0 + 12.0 * sin(t * 0.5)))
			if sculpt in ["tool", "river"]:
				main.set_tool_target(home.rotated(Vector3.UP, 0.04 * sin(t * 0.9)).rotated(Vector3.RIGHT, 0.04 * cos(t * 0.7)))
			continue_overlays(t)
		elif sculpt in ["close", "regional"]:
			# Sprint 13: a slow turn around the homeland at one zoom.
			main.rig.frame(home, (0.018 + 0.006 * sin(t * 0.4)) if sculpt == "close" else (0.10 + 0.02 * sin(t * 0.4)),
				t * TAU / 30.0, deg_to_rad(38.0 + 6.0 * sin(t * 0.5)))
			continue_overlays(t)
		elif sculpt == "zoom":
			# ln(distance) on a cosine from 2.0 (the planet) to 0.006 (above the rooftops) and back.
			var lo := log(0.006)
			var hi := log(2.0)
			var k := 0.5 + 0.5 * cos(TAU * t / segment_seconds)
			if t < 0.05:
				main.rig.frame(home, 2.0, 0.6)
			main.rig._target_dist = exp(lerpf(lo, hi, k))
			continue_overlays(t)
		elif sculpt == "fly":
			var leg_dur := maxf(2.0, segment_seconds / float(maxi(1, fly_stops.size())))
			var leg := mini(int(t / leg_dur), fly_stops.size() - 1)
			if leg != fly_leg:
				fly_leg = leg
				var stop_dir := fly_stops[(leg + 1) % fly_stops.size()]
				main.rig.fly_to(stop_dir, 0.055, leg_dur * 0.72)
			continue_overlays(t)
		elif sculpt == "orbit":
			main.rig.set_view(atan2(home.x, home.z) + 0.6 * sin(t * TAU / 15.0), asin(home.y) + 0.2 * sin(t * 0.5), 1.8 + 0.6 * sin(t * 0.45))
		else:
			# Camera path: a full turn every 10 s, bobbing in latitude and zoom.
			main.rig.set_view(t * TAU / 10.0, deg_to_rad(25.0 * sin(t * 0.7)), 2.6 + 1.1 * sin(t * 0.45))
		if not part2 and t - last_overlay_switch > 2.5:
			overlay = (overlay + 1) % 6
			main.set_overlay(overlay)
			last_overlay_switch = t
		if sculpt in ["sculpt", "undo"] and t - last_stroke > 0.05:
			# Half-second drags at 20 strokes a second, as a player sculpts.
			if drag_started < 0.0:
				main.sim.begin_stroke()
				drag_started = t
			last_stroke = t
			var dir := Vector3(cos(t), 0.4 * sin(t * 1.7), sin(t)).normalized()
			main.sim.brush(0 if int(t) % 2 == 0 else 2, dir, 400.0, 150.0 if int(t) % 2 == 0 else 0.5)
			if t - drag_started >= 0.5:
				main.sim.end_stroke()
				drag_started = -1.0
				drags += 1
				if sculpt == "undo" and drags % 2 == 0:
					main.sim.undo()
					undos += 1
		# Events face the camera's path, so their columns and air are on screen.
		var every: float = {"age": 1e9, "ages": 3.0, "comets": 2.5}.get(sculpt, -1.0)
		if every > 0.0 and t - last_event >= every:
			last_event = t
			var at := Vector3(sin(t * TAU / 10.0 + 0.6), 0.25, cos(t * TAU / 10.0 + 0.6)).normalized()
			if sculpt == "comets":
				main.event_view.launch_comet(at, func(): main.sim.act(1, at))
			else:
				main.sim.act(2, at)
			events += 1
		var st: Dictionary = main.state
		if st.get("version", -1) != last_version and st.has("timings"):
			last_version = st["version"]
			var tm: Dictionary = st["timings"]
			tick.append(tm["tick_ms"])
			climate.append(tm["climate_ms"])
			publish.append(tm["publish_ms"])
			terrain.append(tm["terrain_ms"])
	var r := _stats(frames)
	r["first_interval_ms"] = first_interval_ms
	r["label"] = label
	r["speed_index"] = speed
	r["sim_tick_ms_avg"] = _avg(tick)
	r["sim_climate_ms_avg"] = _avg(climate)
	r["sim_terrain_ms_avg"] = _avg(terrain)
	r["sim_snapshot_build_ms_avg"] = _avg(publish)
	r["snapshots_received"] = tick.size()
	r["drags"] = drags
	r["undos"] = undos
	r["events"] = events
	r["fate_stage_at_end"] = int(main.state.get("fate", {}).get("stage", 0))
	if main.profiling:
		var prof := {}
		for k in main.profile:
			var e: Array = main.profile[k]
			prof[k] = {"avg_ms": e[0] / maxi(e[2], 1), "max_ms": e[1], "calls": e[2]}
		if part2:
			# Count only completed CPU staging images. Never read a worker's live box.
			var view: SocietyView = main.society_view
			if view._river_gpu_task < 0:
				var held_bytes := 0
				if not view._river_gpu_box.is_empty():
					var data: Dictionary = view._river_gpu_box[0].get("data", {})
					for key in ["grid_img", "segs_img"]:
						var img: Image = data.get(key)
						if img != null:
							held_bytes += img.get_data_size()
				r["river_staging_bytes"] = held_bytes
			var places: PlacesView = main.society_view.places
			var actors := 0
			for node in main.society_view.town_activity.get_children():
				if node is MultiMeshInstance3D and node.visible:
					actors += node.multimesh.instance_count
			r["places"] = {"actor_instances": actors, "models": places.instances_drawn, "chunks": places._chunks.size(),
				"towns": places.town_layouts.size(), "harbours": places.harbours.size(),
				"roads": places.has_far_roads(),
				"pending_jobs": places._jobs.size(), "pending_uploads": places._pending.size()}
		r["main_thread"] = prof
		worst_frames.sort_custom(func(a, b): return float(a["ms"]) > float(b["ms"]))
		if worst_frames.size() > 10:
			worst_frames.resize(10)
		r["worst_frames"] = worst_frames
		main.profile = {}
	if part2:
		r["terrain_requested"] = main.region_view._terrain_vis
		r["terrain_visible"] = main.region_view._terrain.is_visible_in_tree()
		r["terrain_tiles"] = main.region_view._tiles.size()
		r["naming_dialog"] = main.name_dialog.is_open
		r["start_year"] = first_year
		r["end_year"] = float(main.state.era_years)
		r["years_per_second"] = (r.end_year - first_year) / ((Time.get_ticks_usec() - start) / 1e6)
		r["people"] = int(main.state.get("society", {}).get("population", 0))
		r["groups"] = main.state.get("society", {}).get("group_count", 0)
		main.set_tool_target(Vector3.ZERO)
	r["paused_at_end"] = main.state.get("paused", false)
	r["frames_ms"] = frames
	r["process_ms"] = _proc_sum / maxf(1.0, _proc_n)
	r["draw_calls"] = _draw_sum / maxf(1.0, _proc_n)
	r["primitives"] = _prim_sum / maxf(1.0, _proc_n)
	r["gpu_ms"] = _gpu_sum / maxf(1.0, _proc_n)
	r["render_cpu_ms"] = _render_cpu_sum / maxf(1.0, _proc_n)
	r["static_memory_mb"] = Performance.get_monitor(Performance.MEMORY_STATIC) / (1024.0 * 1024.0)
	r["peak_memory_mb"] = Performance.get_monitor(Performance.MEMORY_STATIC_MAX) / (1024.0 * 1024.0)
	var video := Performance.get_monitor(Performance.RENDER_VIDEO_MEM_USED)
	r["video_memory_mb"] = video / 1048576.0 if video > 0.0 else null
	_gpu_sum = 0.0
	_render_cpu_sum = 0.0
	_proc_sum = 0.0
	_proc_n = 0
	_draw_sum = 0.0
	_prim_sum = 0.0
	return r


# Part 2 stays in True colour, or in the society view --society-view asked for.
var _part2_overlay := 0


func continue_overlays(_t: float) -> void:
	if main.globe.overlay != _part2_overlay:
		main.set_overlay(_part2_overlay)


func _avg(a: Array) -> float:
	if a.is_empty():
		return 0.0
	var s := 0.0
	for v in a:
		s += v
	return s / a.size()


func _stats(frames: PackedFloat64Array) -> Dictionary:
	if frames.is_empty():
		return {}
	var sorted := frames.duplicate()
	sorted.sort()
	var total := 0.0
	for v in frames:
		total += v
	var n := sorted.size()
	var worst := maxi(1, n / 100)
	var worst_sum := 0.0
	for i in worst:
		worst_sum += sorted[n - 1 - i]
	var hitches := {}
	for limit in [33, 50, 100]:
		var durations := []
		for ms in frames:
			if ms > limit:
				durations.append(ms)
		hitches[str(limit)] = {"count": durations.size(), "total_ms": durations.reduce(func(a, b): return a + b, 0.0),
				"durations_ms": durations}
	return {
		"frames": n,
		"measured_ms": total,
		"hitches": hitches,
		"avg_fps": 1000.0 * n / total,
		"low_1pct_fps": 1000.0 * worst / worst_sum,
		"avg_frame_ms": total / n,
		"p50_frame_ms": sorted[int(0.5 * (n - 1))],
		"p95_frame_ms": sorted[int(0.95 * (n - 1))],
		"p99_frame_ms": sorted[int(0.99 * (n - 1))],
		"max_frame_ms": sorted[n - 1],
		"frames_over_16_7ms": frames.size() - _count_below(sorted, 16.7),
	}


func _count_below(sorted: PackedFloat64Array, limit: float) -> int:
	var c := 0
	for v in sorted:
		if v <= limit:
			c += 1
	return c

# `--start-at=<latitude>,<longitude>` (degrees), or `--start-at=polar`: begins the opening at that
# place (or the nearest the picker accepts), or at the most poleward place that passes the floor,
# so a hard start can be timed like the default one. Without it the opening begins where the eons
# would have put it.
func _choose_start_by_place() -> Dictionary:
	var want := ""
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--start-at="):
			want = a.trim_prefix("--start-at=")
	if want == "":
		return {}
	var at := Vector3.ZERO
	if want == "polar":
		const W := 224
		const H := 112
		var bytes: PackedByteArray = main.sim.start_floor_map(W, H)
		for row in range(H / 2):  # from the poles in
			for north in [true, false]:
				var y: int = row if north else H - 1 - row
				for x in range(W):
					if bytes[2 * (y * W + x) + 1] > 0 and at == Vector3.ZERO:
						var lat := PI * (0.5 - (y + 0.5) / H)
						var lon := TAU * ((x + 0.5) / W - 0.5)
						at = Vector3(cos(lat) * cos(lon), sin(lat), -cos(lat) * sin(lon))  # the core's (x, y, z) as Godot's (x, z, -y)
			if at != Vector3.ZERO:
				break
	else:
		var parts := want.split(",")
		var lat2 := deg_to_rad(float(parts[0]))
		var lon2 := deg_to_rad(float(parts[1]))
		at = Vector3(cos(lat2) * cos(lon2), sin(lat2), -cos(lat2) * sin(lon2))
	var r: Dictionary = main.sim.start_reading(at) if at != Vector3.ZERO else {}
	if not r.is_empty() and not r["passes"] and r["has_nearest"]:
		r = main.sim.start_reading(r["nearest_direction"])
	if r.is_empty() or not r["passes"]:
		push_error("no place near %s passes the floor" % want)
		return {}
	main.sim.choose_start(r["direction"])
	print("benchmark start: %s at %s (difficulty %.0f%%, mana x%.2f)" % [r["kind"], r["region"], 100.0 * r["difficulty"], r["mana_scale"]])
	return r
