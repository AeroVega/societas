# Scripted play-test captures on a paused save: framed shots, plus measured
# camera steadiness while panning and zooming close to the ground.
#   --playtest=<dir> --save=<path> [--steps=<json path>] [--hud]
# Without --steps it runs the default tour below. Each step is a dictionary:
#   {"shot": "name", "at": "largest"|"group:<id>"|"tier:<level>"|"far"|"river:big|mid|small|mouth"|"latlon:<lat>,<lon>",
#    "dist": 0.003, "heading": 0.35, "tilt": 40}
#   {"advance": 120}                                                      run the simulation this many years, then pause
#   "at": "crossing:<kind>[:<n>]" frames the n-th (0 first) largest river of that kind of crossing:
#   any, ford, ferry, bridge or raft ("crossing:ferry:0:bank" frames the landing on its bank). {"crossings": "name"} prints every crossing the simulation has.
#   {"pan": "name", "at": ..., "dist": ..., "px": [6, 0], "frames": 90}   steadiness while panning
#   {"zoom": "name", "at": ..., "from": 0.0004, "frames": 120, "steps": 0.06, "toward": [0.7, 0.4]}
#                                     steadiness while zooming in (toward a screen point, as the wheel does)
# Steadiness: a fixed ground point is projected each frame. Its screen motion
# should be smooth, so the RMS of its second difference (px) measures shake.
extends "res://scripts/world_close_shots.gd"

const DEFAULT_STEPS := [
	{"shot": "orbit", "at": "largest", "dist": 1.2, "heading": 0.0},
	{"shot": "continent", "at": "largest", "dist": 0.12, "heading": 0.0},
	{"shot": "region", "at": "largest", "dist": 0.03, "heading": 0.35, "tilt": 53},
	{"shot": "valley", "at": "largest", "dist": 0.006, "heading": 0.35, "tilt": 50},
	{"shot": "close", "at": "largest", "dist": 0.002, "heading": 0.35, "tilt": 45},
	{"shot": "fields", "at": "largest", "dist": 0.00024, "heading": 0.35, "tilt": 39},
	{"shot": "street", "at": "largest", "dist": 0.00003, "heading": 0.35, "tilt": 30},
	{"shot": "village_close", "at": "tier:2", "dist": 0.0006, "heading": 0.8, "tilt": 40},
	{"shot": "wild_close", "at": "wild", "dist": 0.0004, "heading": 0.8, "tilt": 30},
	{"shot": "far_colony_region", "at": "far", "dist": 0.03, "heading": 0.2, "tilt": 53},
	{"shot": "far_colony_close", "at": "far", "dist": 0.0006, "heading": 0.2, "tilt": 40},
	{"pan": "pan_street", "at": "largest", "dist": 0.00003, "px": [5, 2], "frames": 90},
	{"zoom": "zoom_in", "at": "largest", "from": 0.0006, "frames": 150},
]

var _hud := false
var _report: Array = []


func run_playtest(scene: Node, opts: Dictionary) -> int:
	main = scene
	tree = main.get_tree()
	out_dir = opts["playtest"]
	_hud = opts.has("hud")
	DirAccess.make_dir_recursive_absolute(out_dir)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	var win: Window = main.get_window()
	win.mode = Window.MODE_WINDOWED
	win.size = Vector2i(WIDTH, HEIGHT)
	if main._autosave:
		main._autosave.stop()
	if not await _load_save(opts.save):
		return 1
	if not _hud:
		_hide_hud()
	var steps: Array = DEFAULT_STEPS
	if opts.has("steps"):
		var parsed = JSON.parse_string(FileAccess.get_file_as_string(opts.steps))
		if parsed is Array:
			steps = parsed
	for step: Dictionary in steps:
		if step.has("shot"):
			var at := _resolve(String(step.get("at", "largest")))
			if at == Vector3.ZERO:
				print("PLAYTEST skip ", step.shot, " (no place)")
				continue
			await _frame_and_settle(at, float(step.get("dist", 0.003)), float(step.get("heading", 0.35)), float(step.get("tilt", 45.0)))
			var t0 := Time.get_ticks_usec()
			main.society_view.crossings._key = ""
			main.society_view.crossings._refresh()
			print("PLAYTEST crossings refresh ", step.shot, " ", snappedf((Time.get_ticks_usec() - t0) / 1000.0, 0.01), " ms")
			for _i in 3:
				await tree.process_frame
			await _shoot(String(step.shot))
			var median_ms := await _median_frame_ms(60)
			_report.append({"shot": step.shot, "dist": main.rig.dist, "close": main.region_view.close,
				"detail": main.region_view.detail_at(at), "tiles": main.region_view._active_nodes.size(), "median_ms": median_ms})
			print("PLAYTEST shot ", step.shot, " close ", main.region_view.close, " detail ", main.region_view.detail_at(at),
				" median_ms %.2f" % median_ms)
			print("PLAYTEST drawn ", step.shot, " ", JSON.stringify(main.society_view.crossings.report))
		elif step.has("advance"):
			await _advance(float(step.advance))
		elif step.has("crossings"):
			_print_crossings()
		elif step.has("pan"):
			await _steadiness(String(step.pan), step, false)
		elif step.has("zoom"):
			await _steadiness(String(step.zoom), step, true)
	var f := FileAccess.open(out_dir.path_join("report.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify(_report, "  "))
	f.close()
	return 0


# The median frame time (ms) over `frames` frames of the unchanged view.
func _median_frame_ms(frames: int) -> float:
	var times := PackedFloat64Array()
	var last := Time.get_ticks_usec()
	for i in frames:
		await tree.process_frame
		var now := Time.get_ticks_usec()
		times.append((now - last) / 1000.0)
		last = now
	times.sort()
	return times[times.size() / 2]


# A drawn river within 900 km of `home` on known land: `big` (the most flow), `mid` (flow near
# 20 km3), `small` (flow near 2 km3, a stream), each from a reach that stays on land, or `mouth`
# (the biggest river's last stretch before the sea).
func _river_at(kind: String, home: Vector3) -> Vector3:
	var reaches: Dictionary = main.society_view._river_reaches
	var courses: Array = main.society_view._courses
	var mouths: PackedByteArray = reaches.mouth if reaches.has("mouth") else main.sim.get_rivers().mouth
	var want: float = {"big": INF, "mouth": INF, "mid": 20.0, "small": 2.0}.get(kind, 2.0)
	var best := -1
	var best_score := INF
	for i in mini(courses.size(), reaches.flow_km3.size()):
		var course: PackedVector3Array = courses[i]
		if course.size() < 3 or (mouths[i] != 0) != (kind == "mouth"):
			continue
		var mid: Vector3 = course[course.size() / 2].normalized()
		if mid.angle_to(home) * 6371.0 > 900.0 or not main.sim.knows_place(mid):
			continue
		var flow: float = reaches.flow_km3[i]
		var score := -flow if want == INF else absf(log(flow / want))
		if score < best_score:
			best_score = score
			best = i
	if best < 0:
		return Vector3.ZERO
	var c: PackedVector3Array = courses[best]
	print("PLAYTEST river ", kind, " flow ", reaches.flow_km3[best], " reach ", best)
	return c[c.size() * 2 / 5 if kind == "mouth" else c.size() / 2].normalized()

# Runs the simulation on for `years` and pauses it again.
func _advance(years: float) -> void:
	var t0 := float(main.state.get("era_years", 0.0))
	main.set_speed(main.part2_speed(30.0))
	main.set_paused(false)
	var deadline := Time.get_ticks_msec() + 600000
	while float(main.state.get("era_years", 0.0)) - t0 < years and Time.get_ticks_msec() < deadline:
		await tree.process_frame
		if main.state.get("paused", false):
			main.set_paused(false)
	main.set_paused(true)
	for _i in 10:
		await tree.process_frame
	print("PLAYTEST advanced ", float(main.state.get("era_years", 0.0)) - t0, " years")


func _crossings_sorted(kind: String) -> Array:
	var names := {"ford": 0, "ferry": 1, "bridge": 2, "raft": 3}
	var list: Array = []
	for c in main.sim.get_river_crossings():
		if kind == "any" or int(c.kind) == int(names.get(kind, -1)):
			list.append(c)
	list.sort_custom(func(a, b): return float(a.flow_km3) * (1.0 + float(a.traffic)) > float(b.flow_km3) * (1.0 + float(b.traffic)))
	return list


func _print_crossings() -> void:
	var counts := [0, 0, 0, 0]
	for c in main.sim.get_river_crossings():
		counts[int(c.kind)] += 1
	print("PLAYTEST crossings ford ", counts[0], " ferry ", counts[1], " bridge ", counts[2], " raft ", counts[3])
	for kind in ["bridge", "ferry", "raft", "ford"]:
		var list := _crossings_sorted(kind)
		for i in mini(3, list.size()):
			var c: Dictionary = list[i]
			var d: Vector3 = c.dir
			print("PLAYTEST   ", kind, " #", i, " cell ", c.cell, " flow ", snappedf(float(c.flow_km3), 0.1), " km3 width ",
				snappedf(float(c.width_m), 1.0), " m days ", snappedf(float(c.days), 0.01), " traffic ", snappedf(float(c.traffic), 1.0),
				" busy ", c.busy, " latlon ", snappedf(rad_to_deg(asin(d.y)), 0.001), ",", snappedf(rad_to_deg(atan2(-d.z, d.x)), 0.001))


func _resolve(at: String) -> Vector3:
	if at.begins_with("crossing:"):
		var parts := at.split(":")
		var list := _crossings_sorted(parts[1] if parts.size() > 1 else "any")
		var n := int(parts[2]) if parts.size() > 2 else 0
		if n >= list.size():
			return Vector3.ZERO
		var c: Dictionary = list[n]
		print("PLAYTEST crossing ", at, " cell ", c.cell, " kind ", c.kind, " flow ", snappedf(float(c.flow_km3), 0.1), " width ", snappedf(float(c.width_m), 1.0))
		if parts.size() > 3 and parts[3] == "bank":
			var span: Dictionary = main.society_view.crossings._span_of(c, main.society_view._planet_km())
			if not span.is_empty():
				return span["dirs"][0]
		return c.dir
	return _resolve_site(at)


# Where a step looks: a settlement by rank or id, the largest, the settlement
# farthest from the homeland, untouched land near home, or a latitude and longitude.
func _resolve_site(at: String) -> Vector3:
	var groups: Array = main.sim.get_groups()
	if groups.is_empty():
		return Vector3.ZERO
	var biggest: Dictionary = groups[0]
	for g in groups:
		if g.population > biggest.population:
			biggest = g
	if at == "largest":
		return main.society_view.village_site(biggest)
	if at.begins_with("group:"):
		var g: Dictionary = main.sim.get_group(int(at.get_slice(":", 1)))
		return Vector3.ZERO if g.is_empty() else main.society_view.village_site(g)
	if at.begins_with("tier:"):
		var want := int(at.get_slice(":", 1))
		for g in groups:
			if int(g.get("level", 0)) == want and int(g.get("way", 1)) == 1:
				return main.society_view.village_site(g)
		return Vector3.ZERO
	if at == "far":
		var home: Vector3 = (main.state.get("species", {}).get("direction", biggest.direction) as Vector3).normalized()
		var best: Dictionary = biggest
		for g in groups:
			if (g.direction as Vector3).angle_to(home) > (best.direction as Vector3).angle_to(home):
				best = g
		print("PLAYTEST far ", best.get("place", ""), " ", rad_to_deg((best.direction as Vector3).angle_to(home)), " deg from home")
		return main.society_view.village_site(best)
	if at == "wild":
		# Known land near the largest settlement with nobody living in the cell.
		var c: Vector3 = biggest.direction
		var f := RegionView.frame_at(c)
		for r in [0.004, 0.006, 0.009, 0.013]:
			for k in 12:
				var a := TAU * k / 12.0
				var d: Vector3 = (c + ((f[1] as Vector3) * cos(a) + (f[2] as Vector3) * sin(a)) * r).normalized()
				var info: Dictionary = main.sim.cell_info(main.sim.cell_at(d))
				if bool(info.get("land", false)) and main.region_view.detail_at(d) > 0.9:
					return d
		return c
	if at.begins_with("river:"):
		return _river_at(at.get_slice(":", 1), biggest.direction)
	if at.begins_with("latlon:"):
		var ll := at.get_slice(":", 1).split(",")
		return load("res://scripts/automation.gd").lat_lon_dir(float(ll[0]), float(ll[1]))
	return Vector3.ZERO


func _steadiness(label: String, step: Dictionary, zooming: bool) -> void:
	var at := _resolve(String(step.get("at", "largest")))
	if at == Vector3.ZERO:
		return
	var rig: CameraRig = main.rig
	var start_dist := float(step.get("from", step.get("dist", 0.00003)))
	await _frame_and_settle(at, start_dist, 0.35, 35.0)
	var anchor: Vector3 = rig.surface_at(rig.target)
	var px: Array = step.get("px", [5, 2])
	var frames := int(step.get("frames", 90))
	var points := PackedVector2Array()
	var cams := PackedVector3Array()
	# Even frames, so time-based easing and per-frame input agree.
	Engine.max_fps = 30
	for i in frames:
		if zooming:
			var toward := Vector3.ZERO
			if step.has("toward"):
				var frac: Array = step.toward
				toward = rig.pick(Vector2(WIDTH * float(frac[0]), HEIGHT * float(frac[1])))
			rig.zoom(float(step.get("steps", 0.06)), toward)
		else:
			rig.pan(Vector2(float(px[0]), float(px[1])))
		await tree.process_frame
		points.append(rig.screen_point(anchor))
		cams.append(rig.eye())
	await _shoot(label)
	Engine.max_fps = 0
	# Only while the point is on screen: off to the side perspective magnifies everything.
	var sum := 0.0
	var worst := 0.0
	var counted := 0
	var screen := Rect2(0, 0, WIDTH, HEIGHT)
	for i in range(2, points.size()):
		if not (screen.has_point(points[i]) and screen.has_point(points[i - 1]) and screen.has_point(points[i - 2])):
			continue
		var j: float = (points[i] - 2.0 * points[i - 1] + points[i - 2]).length()
		sum += j * j
		worst = maxf(worst, j)
		counted += 1
	var trace := FileAccess.open(out_dir.path_join(label + "_trace.tsv"), FileAccess.WRITE)
	trace.store_line("frame\tx\ty\teye_km")
	for i in points.size():
		trace.store_line("%d\t%.3f\t%.3f\t%.4f" % [i, points[i].x, points[i].y, (cams[i].length() - 1.0) * 6371.0])
	trace.close()
	var rms := sqrt(sum / maxf(counted, 1))
	_report.append({"steadiness": label, "rms_px": rms, "worst_px": worst, "end_dist": rig.dist})
	print("PLAYTEST steadiness ", label, " rms %.3f px worst %.3f px over %d frames end dist %.7f" % [rms, worst, counted, rig.dist])
