# Scripted play-test captures on a paused save: framed shots, plus measured
# camera steadiness while panning and zooming close to the ground.
#   --playtest=<dir> --save=<path> [--steps=<json path>] [--hud | --labels]
# Without --steps it runs the default tour below. Each step is a dictionary:
#   {"shot": "name", "at": "largest"|"group:<id>"|"tier:<level>"|"far"|"latlon:<lat>,<lon>",
#    "dist": 0.003, "heading": 0.35, "tilt": 40}
#   {"pan": "name", "at": ..., "dist": ..., "px": [6, 0], "frames": 90}   steadiness while panning
#   {"time": "name", "at": ..., "dist": ..., "frames": 120}              median frame time (ms) of a still view
#   {"zoom": "name", "at": ..., "from": 0.0004, "frames": 120}            steadiness while zooming in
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
var _labels := false   # --labels: the map's names stay on while the panels are hidden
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
		_labels = opts.has("labels")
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
			await _shoot(String(step.shot))
			_report.append({"shot": step.shot, "dist": main.rig.dist, "close": main.region_view.close,
				"detail": main.region_view.detail_at(at), "tiles": main.region_view._active_nodes.size()})
			print("PLAYTEST shot ", step.shot, " close ", main.region_view.close, " detail ", main.region_view.detail_at(at))
		elif step.has("pan"):
			await _steadiness(String(step.pan), step, false)
		elif step.has("zoom"):
			await _steadiness(String(step.zoom), step, true)
		elif step.has("time"):
			await _frame_times(String(step.time), step)
		elif step.has("print"):
			_print_groups()
	var f := FileAccess.open(out_dir.path_join("report.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify(_report, "  "))
	f.close()
	return 0


func _shoot(name: String) -> Image:
	if _labels:
		main.society_view._overlay.visible = true
	return await super(name)


# Where a step looks: a settlement by rank or id, the largest, the settlement
# farthest from the homeland, untouched land near home, or a latitude and longitude.
func _resolve(at: String) -> Vector3:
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
	for i in frames:
		if zooming:
			rig.zoom(0.06)
		else:
			rig.pan(Vector2(float(px[0]), float(px[1])))
		await tree.process_frame
		points.append(rig.camera.unproject_position(anchor))
		cams.append(rig.camera.global_position)
		if i == frames / 2:
			await _shoot(label)
	var sum := 0.0
	var worst := 0.0
	for i in range(2, points.size()):
		var j: float = (points[i] - 2.0 * points[i - 1] + points[i - 2]).length()
		sum += j * j
		worst = maxf(worst, j)
	var rms := sqrt(sum / maxf(points.size() - 2, 1))
	_report.append({"steadiness": label, "rms_px": rms, "worst_px": worst, "end_dist": rig.dist})
	print("PLAYTEST steadiness ", label, " rms %.3f px worst %.3f px end dist %.7f" % [rms, worst, rig.dist])


# {"print": "groups"}: how many settlements there are by way, rank and home, and the biggest few.
func _print_groups() -> void:
	var counts := {}
	var groups: Array = main.sim.get_groups()
	for g in groups:
		var k := "way %d level %d home %s" % [int(g.get("way", -1)), int(g.get("level", -1)), str(g.get("home", "-"))]
		counts[k] = int(counts.get(k, 0)) + 1
	print("PLAYTEST groups ", groups.size(), " ", JSON.stringify(counts))
	groups.sort_custom(func(a, b): return a.population > b.population)
	for i in mini(5, groups.size()):
		var g: Dictionary = groups[i]
		print("PLAYTEST biggest ", g.get("name", ""), " pop ", int(g.population), " level ", g.get("level", -1), " way ", g.get("way", -1), " id ", g.id)


# Median and 95th percentile frame time of a still view (SOCIETAS_NO_GLYPHS=1 leaves the land glyphs off, to measure their cost).
func _frame_times(label: String, step: Dictionary) -> void:
	var at := _resolve(String(step.get("at", "largest")))
	if at == Vector3.ZERO:
		return
	if OS.has_environment("SOCIETAS_NO_GLYPHS"):
		main.society_view.glyphs.enabled = false
	await _frame_and_settle(at, float(step.get("dist", 0.03)), float(step.get("heading", 0.35)), float(step.get("tilt", 50.0)))
	for _i in 90:
		await tree.process_frame   # the glyph layers build a few hundred points a frame
	var times: Array = []
	var last := Time.get_ticks_usec()
	for _i in int(step.get("frames", 150)):
		await tree.process_frame
		var now := Time.get_ticks_usec()
		times.append(float(now - last) / 1000.0)
		last = now
	times.sort()
	var med: float = times[times.size() / 2]
	var p95: float = times[int(times.size() * 0.95)]
	_report.append({"time": label, "median_ms": med, "p95_ms": p95})
	print("PLAYTEST time ", label, " median %.2f ms p95 %.2f ms" % [med, p95], " glyph layers ", main.society_view.glyphs.layer_counts(), " builds ", main.society_view.glyphs.builds)
