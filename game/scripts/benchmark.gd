# Repeatable frame-rate benchmark (technical design 6). Flies the camera
# around the default planet at several time speeds, up to 1 million years per
# second, switching overlays, and in two segments sculpts in drags (one of
# them undoing every second drag). Three segments run events (sprint 4): a
# volcanic age at 100,000 years per second, a new one every 3 s at 1 million
# years per second (one erupting while the last fades), and comets. Reports
# average and 1%-low frame rates plus the simulation's per-layer tick times.
# Run through tools/benchmark.ps1.
extends RefCounted

const SEGMENT_SECONDS := 15.0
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

var main: Node


func run(main_node: Node, out_path: String) -> void:
	main = main_node
	var tree: SceneTree = main.get_tree()
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	main.ui.visible = true
	var results := []
	var t_start := Time.get_ticks_usec()
	for seg in SEGMENTS:
		# Each segment starts from the same planet, so events don't pile up.
		if String(seg[2]) in ["age", "ages", "comets"]:
			main.new_planet(Game.default_config())
			while not main.state.get("has_planet", false) or main.state.get("busy", true) or main._fate_seen < 0:
				await tree.process_frame
		results.append(await _segment(tree, seg[0], seg[1], seg[2]))
	var all_frames := PackedFloat64Array()
	for r in results:
		all_frames.append_array(r["frames_ms"])
		r.erase("frames_ms")
	var report := {
		"date": Time.get_datetime_string_from_system(),
		"cpu": OS.get_processor_name(),
		"cpu_threads": OS.get_processor_count(),
		"gpu": RenderingServer.get_video_adapter_name(),
		"gpu_driver": RenderingServer.get_video_adapter_api_version(),
		"godot": Engine.get_version_info()["string"],
		"viewport": "%dx%d" % [main.get_viewport().get_visible_rect().size.x, main.get_viewport().get_visible_rect().size.y],
		"window_mode": DisplayServer.window_get_mode(),
		"vsync": "disabled",
		"grid_level": main.state.get("grid_level", -1),
		"cells": main.state.get("cell_count", -1),
		"climate_level": main.state.get("climate_level", -1),
		"segment_seconds": SEGMENT_SECONDS,
		"segments": results,
		"overall": _stats(all_frames),
		"wall_seconds": (Time.get_ticks_usec() - t_start) / 1e6,
	}
	var f := FileAccess.open(out_path, FileAccess.WRITE)
	f.store_string(JSON.stringify(report, "  "))
	f.close()
	print(JSON.stringify(report, "  "))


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
	var overlay := 0
	var last_overlay_switch := 0.0
	var last_stroke := 0.0
	var drag_started := -1.0
	var drags := 0
	var undos := 0
	var last_event := -100.0
	var events := 0
	while true:
		await tree.process_frame
		var now := Time.get_ticks_usec()
		var t := (now - start) / 1e6
		if t >= SEGMENT_SECONDS:
			break
		if t >= WARMUP_SECONDS:
			frames.append((now - prev) / 1000.0)
		prev = now
		# Camera path: a full turn every 10 s, bobbing in latitude and zoom.
		main.rig.set_view(t * TAU / 10.0, deg_to_rad(25.0 * sin(t * 0.7)), 2.6 + 1.1 * sin(t * 0.45))
		if t - last_overlay_switch > 2.5:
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
	r["paused_at_end"] = main.state.get("paused", false)
	r["frames_ms"] = frames
	return r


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
	return {
		"frames": n,
		"avg_fps": 1000.0 * n / total,
		"low_1pct_fps": 1000.0 * worst / worst_sum,
		"avg_frame_ms": total / n,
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
