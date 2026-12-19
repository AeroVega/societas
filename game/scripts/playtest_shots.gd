# Scripted play-test captures on a paused save: framed shots, plus measured
# camera steadiness while panning and zooming close to the ground.
#   --playtest=<dir> --save=<path> [--steps=<json path>] [--hud | --labels]
# Without --steps it runs the default tour below. Each step is a dictionary:
#   {"shot": "name", "at": "largest"|"group:<id>"|"tier:<level>"|"far"|"river:big|mid|small|mouth"|"latlon:<lat>,<lon>",
#    "dist": 0.003, "heading": 0.35, "tilt": 40}
#   {"advance": 120}                                                      run the simulation this many years, then pause
#   {"layer": 9, "knowledge": 5}   a map layer (Globe.OVERLAYS index); for the knowledge layer, which knowledge
#   {"models": "workshop/"}        prints how many of each close-up model with that text in its key are drawn
#   {"night": true}                 later shots put the sun behind the planet from where they look (city lights);
#                                   {"night": false} lets it move again
#   "at": "people:<id>" frames that people's largest village.
#   "at": "plinth:<n>" frames the n-th plinth drawn close up (frame a place nearby first).
#   "at": "crossing:<kind>[:<n>]" frames the n-th (0 first) largest river of that kind of crossing:
#   any, ford, ferry, bridge or raft ("crossing:ferry:0:bank" frames the landing on its bank). {"crossings": "name"} prints every crossing the simulation has.
#   {"pan": "name", "at": ..., "dist": ..., "px": [6, 0], "frames": 90}   steadiness while panning
#   {"time": "name", "at": ..., "dist": ..., "frames": 120}              median frame time (ms) of a still view
#   {"zoom": "name", "at": ..., "from": 0.0004, "frames": 120, "steps": 0.06, "toward": [0.7, 0.4]}
#                                     steadiness while zooming in (toward a screen point, as the wheel does)
#   {"measure": "name", "at": ..., "dist": ..., "frames": 120}             the shot, plus instance counts and the frame-time median
#   {"audit": "name", "at": ..., "dist": ..., "radius_km": 3.0}            scenery and places: bases buried in or floating over the drawn ground
# "at" also takes "biome:<id>": settled land of that biome (the biome rows of scenery_view.gd PLANTS).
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
var _night := false    # {"night": true}: shots look at the dark side (Capabilities You Can See: city lights)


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
	PlacesView.log_placements = true  # the audits report what float32 origins cost the placed models
	main.sim.set_placement_audit(true)
	var load_t0 := Time.get_ticks_msec()
	if not await _load_save(opts.save):
		return 1
	print("PLAYTEST load_ms ", Time.get_ticks_msec() - load_t0, " rivers ", (main.sim.get_rivers().from as PackedVector3Array).size())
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
			if _night:
				main.sun_hold = -at.normalized()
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
		elif step.has("layer"):
			if step.has("knowledge"):
				main.knowledge_shown = int(step.knowledge)
			main.set_overlay(int(step.layer))
			for _i in 3:
				await tree.process_frame
			# A Ledger for a Growing World: a society view's picture is built on a worker; wait for it.
			var waited := 0
			while Globe.is_society(int(step.layer)) and (main._society_task >= 0 or main._society_key == "") and waited < 600:
				await tree.process_frame
				waited += 1
			for _i in 3:
				await tree.process_frame
		elif step.has("ledger"):
			# A Ledger for a Growing World: {"ledger": tab} opens the ledger at a tab (-1 closes it),
			# {"sort": column} sorts it ("down": false for ascending), {"shot": ...} then shoots it.
			main.refresh_ledger_now()
			var tab := int(step.ledger)
			if tab < 0:
				if UiMotion.is_shown(main.ledger_panel):
					main.ledger_panel.toggle()
			else:
				if not UiMotion.is_shown(main.ledger_panel):
					main.toggle_ledger()
				main.ledger_panel.show_tab(tab)
				if step.has("sort"):
					main.ledger_panel._table.sort_column = int(step.sort)
					main.ledger_panel._table.sort_down = bool(step.get("down", true))
					main.ledger_panel._table.set_rows(main.ledger_panel._table.count)
			for _i in 30:
				await tree.process_frame
			if step.has("ledger_shot"):
				await _shoot(String(step.ledger_shot))
		elif step.has("follow"):
			# {"follow": "people:<id>" | "group:<id>"}: follows it, so the outliner shows it.
			# "people:top<n>" / "group:top<n>": the n-th largest (0 the largest).
			var parts := String(step.follow).split(":")
			var kind := 0 if parts[0] == "people" else 1
			var id := int(parts[1])
			if parts[1].begins_with("top"):
				main.refresh_ledger_now()
				var t: Dictionary = main.ledger_book.get("peoples" if kind == 0 else "places", {})
				var order := []
				for i in int(t.get("count", 0)):
					order.append(i)
				order.sort_custom(func(a, b): return t.population[a] > t.population[b])
				var n := int(parts[1].substr(3))
				if n >= order.size():
					print("PLAYTEST skip follow ", step.follow)
					continue
				id = t.id[order[n]]
			main.follow(kind, id, true)
			main.refresh_ledger_now()
			for _i in 10:
				await tree.process_frame
		elif step.has("night"):
			_night = bool(step.night)
			if not _night:
				main.sun_hold = Vector3.ZERO
		elif step.has("crossings"):
			_print_crossings()
		elif step.has("measure") or step.has("audit"):
			var label := String(step.get("measure", step.get("audit", "")))
			var spot := _resolve(String(step.get("at", "largest")))
			if spot == Vector3.ZERO:
				print("PLAYTEST skip ", label, " (no place)")
				continue
			await _frame_and_settle(spot, float(step.get("dist", 0.003)), float(step.get("heading", 0.35)), float(step.get("tilt", 45.0)))
			if step.has("measure"):
				await _shoot(label)
				await _measure(label, int(step.get("frames", 120)))
			else:
				_audit(label, float(step.get("radius_km", 3.0)))
		elif step.has("pan"):
			await _steadiness(String(step.pan), step, false)
		elif step.has("zoom"):
			await _steadiness(String(step.zoom), step, true)
		elif step.has("time"):
			await _frame_times(String(step.time), step)
		elif step.has("print"):
			_print_groups()
		elif step.has("models"):
			# Capabilities You Can See: how many of each close-up model the places view draws
			# whose key holds the given text ({"models": "workshop/"}), LOD0 and LOD1 together.
			var want := String(step.models)
			var drawn := {}
			for key in main.society_view.places._mmi:
				var mmi: MultiMeshInstance3D = main.society_view.places._mmi[key]
				if String(key).contains(want) and mmi.visible:
					drawn[key] = mmi.multimesh.visible_instance_count if mmi.multimesh.visible_instance_count >= 0 else mmi.multimesh.instance_count
			print("PLAYTEST models ", want, " ", JSON.stringify(drawn))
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


func _shoot(name: String) -> Image:
	if _labels:
		main.society_view._overlay.visible = true
	return await super(name)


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
	if at.begins_with("people:"):
		# Capabilities You Can See: a people's largest village ({"print": 1} lists the peoples' ids).
		var pid := int(at.get_slice(":", 1))
		var best := {}
		for g in groups:
			if int(g.get("people", -1)) == pid and (best.is_empty() or g.population > best.population):
				best = g
		return Vector3.ZERO if best.is_empty() else main.society_view.village_site(best)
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
	if at.begins_with("biome:"):
		return _find_biome(int(at.get_slice(":", 1)), groups, biggest)
	if at == "unknown" or at == "beyond" or at == "frontier":
		var found := _find_land_for(at)
		if found != Vector3.ZERO:
			var nk: Vector3 = main.sim.nearest_known_place(found)
			print("PLAYTEST ", at, " ", rad_to_deg(found.angle_to(nk)), " deg from known land, detail ", main.region_view.detail_at(found))
		return found
	if at.begins_with("plinth:"):
		# The n-th plinth drawn close up (a levelled building on a slope), once a place nearby is framed.
		var mmi: MultiMeshInstance3D = main.society_view.places._mmi.get(PlacesView.PLINTH_KEY + "/LOD0")
		var n := int(at.get_slice(":", 1))
		if mmi == null or mmi.multimesh == null or mmi.multimesh.instance_count <= n:
			return Vector3.ZERO
		var buf := mmi.multimesh.buffer
		return (mmi.position + AssetClearance.transform_at(buf, n * (buf.size() / mmi.multimesh.instance_count)).origin).normalized()
	if at.begins_with("latlon:"):
		var ll := at.get_slice(":", 1).split(",")
		return load("res://scripts/automation.gd").lat_lon_dir(float(ll[0]), float(ll[1]))
	return Vector3.ZERO


# Land the people do not know: `unknown` is the farthest from known land, `beyond`
# the nearest just past the frontier, `frontier` known land on the first ring in.
func _find_land_for(kind: String) -> Vector3:
	var best := Vector3.ZERO
	var best_score := INF if kind != "unknown" else -1.0
	var c := 0
	while true:
		var info: Dictionary = main.sim.cell_info(c)
		if info.is_empty():
			break
		c += 7 if kind == "frontier" else 23
		if not bool(info.get("land", false)) or float(info.get("elevation_m", 0.0)) < 60.0:
			continue
		var d: Vector3 = (info["direction"] as Vector3).normalized()
		var kn: float = main.region_view.detail_at(d)
		if kind == "frontier":
			if kn > 0.0 and kn < 0.3 and d.angle_to((main.state.species.direction as Vector3).normalized()) < best_score:
				best_score = d.angle_to((main.state.species.direction as Vector3).normalized())
				best = d
			continue
		if kn > 0.0:
			continue
		var ang := d.angle_to(main.sim.nearest_known_place(d))
		if kind == "unknown" and ang > best_score or kind == "beyond" and ang > 0.0 and ang < best_score:
			best_score = ang
			best = d
	return best


func _frame_median_ms(frames: int) -> float:
	var dts: Array[float] = []
	var t_prev := Time.get_ticks_usec()
	for _i in frames:
		await tree.process_frame
		var t := Time.get_ticks_usec()
		dts.append(float(t - t_prev) / 1000.0)
		t_prev = t
	dts.sort()
	return dts[dts.size() / 2]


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


# Settled land (a village's own cell, or land near one) in biome `want`: the nearest to the largest settlement.
func _find_biome(want: int, groups: Array, biggest: Dictionary) -> Vector3:
	var home: Vector3 = biggest.direction
	var order: Array = groups.duplicate()
	order.sort_custom(func(a, b): return (a.direction as Vector3).angle_to(home) < (b.direction as Vector3).angle_to(home))
	for g in order.slice(0, 400):
		var c: Vector3 = g.direction
		var f := RegionView.frame_at(c)
		for r in [0.0, 0.002, 0.004, 0.007]:
			for k in (1 if r == 0.0 else 8):
				var a := TAU * k / 8.0
				var d: Vector3 = (c + ((f[1] as Vector3) * cos(a) + (f[2] as Vector3) * sin(a)) * r).normalized()
				var info: Dictionary = main.sim.cell_info(main.sim.cell_at(d))
				if bool(info.get("land", false)) and int(info.get("biome", -1)) == want and main.region_view.detail_at(d) > 0.9:
					print("PLAYTEST biome ", want, " at ", rad_to_deg((d).angle_to(home)), " deg from the largest settlement")
					return d
	return Vector3.ZERO


# Instances drawn and the frame-time median/p95 at the current view (paused world: the cost of the draw).
func _measure(label: String, frames: int) -> void:
	var sv = main.society_view
	var counts := {"trees": 0, "rocks": 0, "cover": 0}
	var all_mmi: Dictionary = sv.scenery._mmi.duplicate()
	for key in (sv.scenery._fmmi if "_fmmi" in sv.scenery else {}):
		all_mmi["fine/" + String(key)] = sv.scenery._fmmi[key]
	for key in all_mmi:
		var mmi: MultiMeshInstance3D = all_mmi[key]
		if not mmi.visible:
			continue
		if String(key).begins_with("fine/"):
			key = String(key).trim_prefix("fine/")
		var cls := SceneryView.class_of(String(key).get_slice("/", 0))
		var name: String = "trees" if cls == SceneryView.CLASS_TREE else ("cover" if cls == SceneryView.CLASS_COVER else "rocks")
		counts[name] += mmi.multimesh.instance_count
	var fine_bands := {}
	for key in (sv.scenery._fmmi if "_fmmi" in sv.scenery else {}):
		var fm: MultiMeshInstance3D = sv.scenery._fmmi[key]
		if fm.visible:
			var cls_name: String = ["trees", "rocks", "cover", "banks"][SceneryView.class_of(String(key).get_slice("/", 0))]
			var bk := "%s %s" % [cls_name, String(key).get_file()]
			fine_bands[bk] = int(fine_bands.get(bk, 0)) + fm.multimesh.instance_count
	print("PLAYTEST fine buffers ", fine_bands)
	if "_ftiles" in sv.scenery:
		print("PLAYTEST fine tiles held ", sv.scenery._ftiles.size(), " assigned ", sv.scenery._fassign.size(), " wanted ", sv.scenery._fwanted.size(),
			" instances ", sv.scenery.fine_instances)
	var times := PackedFloat64Array()
	var last := Time.get_ticks_usec()
	for i in frames + 20:
		await tree.process_frame
		var now := Time.get_ticks_usec()
		if i >= 20:
			times.append(float(now - last) / 1000.0)
		last = now
	times.sort()
	var med := times[times.size() / 2]
	var p95 := times[int(times.size() * 0.95)]
	_report.append({"measure": label, "scenery_instances": counts, "places_instances": sv.places.instances_drawn,
		"median_ms": med, "p95_ms": p95})
	print("PLAYTEST measure ", label, " trees ", counts.trees, " rocks ", counts.rocks, " cover ", counts.cover,
		" places ", sv.places.instances_drawn, " median %.2f ms p95 %.2f ms" % [med, p95])


# Where a model actually meets the ground: its box's footprint in a 3 x 5 grid, and in each cell the
# lowest vertex within 0.5 m of the model's base. Cells with no geometry that low are left out, so a
# stone ring or a drive's walls is judged where it stands, not at the empty corners of its box.
var _bases := {}
func _base_points(mesh: Mesh) -> PackedVector3Array:
	if _bases.has(mesh):
		return _bases[mesh]
	var box := mesh.get_aabb()
	var low := {}
	for surf in mesh.get_surface_count():
		var verts: PackedVector3Array = mesh.surface_get_arrays(surf)[Mesh.ARRAY_VERTEX]
		for v in verts:
			if v.y > box.position.y + 0.5:
				continue
			var cell := Vector2i(clampi(int((v.x - box.position.x) / maxf(box.size.x, 1e-6) * 3.0), 0, 2),
				clampi(int((v.z - box.position.z) / maxf(box.size.z, 1e-6) * 5.0), 0, 4))
			if not low.has(cell) or v.y < (low[cell] as Vector3).y:
				low[cell] = v
	var out := PackedVector3Array(low.values())
	if out.is_empty():
		out.append(Vector3(box.get_center().x, box.position.y, box.get_center().z))
	_bases[mesh] = out
	return out


# What storing planet-space origins in float32 moved the placed models, against the origins their
# placement meant in doubles: places as PlacesView logged them while laid out this run, scenery as its
# held tiles were fitted. Radial: positive is stored higher. Origins more than 5 m from the meaning are
# models anchored to something other than the ground under their direction, and are counted apart.
func _rounding_report(label: String) -> void:
	var by := {}
	# The same placements against today's ground: a change is the ground moving under a laid-out model
	# (the streamed tiles refined or coarsened since), not rounding.
	var dirs := PackedVector3Array()
	var lifts := PackedFloat64Array()
	var origins := PackedVector3Array()
	var anchors := PackedVector3Array()
	for e in PlacesView.placement_log:
		dirs.append(e[3])
		lifts.append(e[4])
		origins.append(e[5])
		anchors.append(e[6])
	var known: Array = main.society_view._known()
	var now: PackedFloat64Array = main.sim.placement_rounding(known[0], known[1], dirs, lifts, origins, anchors, main.globe.exaggeration_now)
	var moved := {}
	var lift_span := {}
	for i in PlacesView.placement_log.size():
		var e: Array = PlacesView.placement_log[i]
		var fam := "places " + String(e[0]).get_slice("/", 0)
		if not by.has(fam):
			by[fam] = [PackedFloat64Array(), PackedFloat64Array()]
		by[fam][0].append(e[1])
		by[fam][1].append(e[2])
		if now.size() == dirs.size() * 2 and e[2] <= 5.0:
			moved[fam] = maxf(moved.get(fam, 0.0), absf(now[i * 2] - e[1]))
		var lift_m: float = float(e[4]) * main.state.params.radius_km * 1000.0
		var span: Vector2 = lift_span.get(fam, Vector2(INF, -INF))
		lift_span[fam] = Vector2(minf(span.x, lift_m), maxf(span.y, lift_m))
	var sv = main.society_view
	var scen := [PackedFloat64Array(), PackedFloat64Array()]
	for tiles in [sv.scenery._tiles, sv.scenery._ftiles]:
		for key in tiles:
			var r: PackedFloat64Array = tiles[key].get("rounding", PackedFloat64Array())
			for i in range(0, r.size(), 2):
				scen[0].append(r[i])
				scen[1].append(r[i + 1])
	by["scenery (held tiles)"] = scen
	var names := by.keys()
	names.sort()
	for fam in names:
		var radial: PackedFloat64Array = by[fam][0]
		var whole: PackedFloat64Array = by[fam][1]
		var mags := PackedFloat64Array()
		var whole_kept := PackedFloat64Array()
		var signed_sum := 0.0
		var elsewhere := 0
		for i in radial.size():
			if whole[i] > 5.0:
				elsewhere += 1
				continue
			mags.append(absf(radial[i]))
			whole_kept.append(whole[i])
			signed_sum += radial[i]
		if mags.is_empty():
			print("PLAYTEST rounding %s | %s: n 0 (%d anchored elsewhere)" % [label, fam, elsewhere])
			continue
		mags.sort()
		whole_kept.sort()
		print("PLAYTEST rounding %s | %s: n %d radial |median| %.3f m p99 %.3f m max %.3f m mean %+.3f m, whole max %.3f m (%d anchored elsewhere)" % [
			label, fam, mags.size(), mags[mags.size() / 2], mags[mini(mags.size() - 1, int(mags.size() * 0.99))],
			mags[mags.size() - 1], signed_sum / mags.size(), whole_kept[whole_kept.size() - 1], elsewhere])
		if moved.has(fam):
			print("PLAYTEST rounding %s | %s: origins meant %.2f to %.2f m off the ground; the ground under them has moved up to %.3f m since they were laid out" % [
				label, fam, lift_span[fam].x, lift_span[fam].y, moved[fam]])


# Where each placed instance's base stands against the ground as drawn. For every instance within
# `radius_km` of the camera target, SimCore.ground_gaps measures in doubles: the base point is taken
# through the float32 transform the MultiMesh holds, and the ground is the streamed tile's triangle as
# its float32 vertices draw it (and, separately, the modelled ground the placement aims at, whose
# difference is the vertices' rounding). Places are judged where their geometry meets the ground
# (_base_points); a model is `buried` by how far the ground stands above its deepest point, `floating`
# when any of its points stands more than 0.5 m above the ground. Scenery is judged at its origin,
# less the sink its placement gives it on purpose (0.3 m for a tree or stone), so 0.5 m is the
# threshold printed.
func _audit(label: String, radius_km: float) -> void:
	var sv = main.society_view
	var planet_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var exag: float = main.globe.exaggeration_now
	var m_per_unit := planet_km * 1000.0
	var centre: Vector3 = main.rig.surface_at(main.rig.target).normalized()
	var reach := radius_km / planet_km
	var groups := {}
	var nodes: Array = []
	for key in sv.scenery._mmi:
		if String(key).ends_with("/CARD"):
			continue
		nodes.append(["scenery", String(key), sv.scenery._mmi[key]])
	for key in (sv.scenery._fmmi if "_fmmi" in sv.scenery else {}):
		if String(key).ends_with("/CARD"):
			continue
		nodes.append(["scenery", String(key), sv.scenery._fmmi[key]])
	for key in sv.places._mmi:
		if String(key).begins_with(PlacesView.PLINTH_KEY):
			continue  # meant to be in the ground: judged with the building it levels
		nodes.append(["places", String(key), sv.places._mmi[key]])
	for n: MultiMeshInstance3D in sv.town_activity._actor_nodes:
		nodes.append(["activity", String(n.name), n])
	for entry in nodes:
		var mmi: MultiMeshInstance3D = entry[2]
		var mm := mmi.multimesh
		if mm == null or mm.mesh == null or mm.instance_count == 0:
			continue
		var buf := mm.buffer
		var stride := buf.size() / mm.instance_count  # 12 floats of transform, then any colour and custom data
		var box := mm.mesh.get_aabb()
		var scenery: bool = entry[0] == "scenery" or String(entry[1]).begins_with("tree_")  # trees stand on their trunks
		# A levelled building stands clear of the downhill ground on its plinth: only burying counts.
		var levelled: bool = entry[0] == "places" and sv.places._feet.has(String(entry[1]).get_base_dir())
		var locals := PackedVector3Array([Vector3.ZERO]) if scenery else _base_points(mm.mesh)
		var offsets := PackedInt32Array()
		var anchors := PackedVector3Array()
		var allow := PackedFloat64Array()
		# The buffers hold origins about the node's position (its draw anchor, under the floating origin's root).
		var anchor := mmi.position
		for i in mm.instance_count:
			var xf := AssetClearance.transform_at(buf, i * stride)
			if (anchor + xf.origin).normalized().distance_to(centre) > reach:
				continue
			offsets.append(i * stride)
			anchors.append(anchor)
			if scenery:
				var sink := 0.08 if SceneryView.class_of(String(entry[1]).get_slice("/", 0)) == SceneryView.CLASS_COVER else 0.3
				allow.append(sink * xf.basis.x.length() * m_per_unit)
		if offsets.is_empty():
			continue
		var gaps: PackedFloat64Array = main.sim.ground_gaps(buf, offsets, anchors, locals, exag)
		if gaps.size() != offsets.size() * locals.size() * 2:
			push_error("audit %s: ground_gaps returned %d values" % [entry[1], gaps.size()])
			continue
		var fam := String(entry[1]).get_slice("/", 0)
		var gname: String = "%s %s" % [entry[0], ("trees" if fam.begins_with("tree_") else fam) if entry[0] == "scenery" else fam]
		if entry[0] == "scenery":
			var cls := SceneryView.class_of(fam)
			gname = "scenery " + ["trees", "rocks", "cover", "bank stones"][cls]
		var g: Dictionary = groups.get(gname, {"n": 0, "buried05": 0, "buried2": 0, "float05": 0, "worst": 0.0, "worst_key": "",
			"model_worst": 0.0, "rounding": 0.0, "off_tiles": 0, "outliers": []})
		var per := locals.size()
		for j in offsets.size():
			var deepest := -INF
			var shallowest := INF
			var model_deepest := -INF
			var sink: float = allow[j] if scenery else 0.0
			var off_tiles := false
			for k in per:
				var model := gaps[(j * per + k) * 2] - sink
				var drawn := gaps[(j * per + k) * 2 + 1] - sink
				if is_nan(drawn):
					off_tiles = true
					drawn = model
				g.rounding = maxf(g.rounding, absf(drawn - model))
				model_deepest = maxf(model_deepest, model)
				deepest = maxf(deepest, drawn)
				shallowest = minf(shallowest, drawn)
			g.n += 1
			if off_tiles:
				g.off_tiles += 1
			if deepest > 0.5:
				g.buried05 += 1
			if deepest > 2.0:
				g.buried2 += 1
			if shallowest < -0.5 and not levelled:
				g.float05 += 1
			g.model_worst = maxf(g.model_worst, model_deepest)
			if (deepest > 0.5 or (shallowest < -0.5 and not levelled)) and g.outliers.size() < 8:
				var xf := AssetClearance.transform_at(buf, offsets[j])
				var pts := PackedFloat64Array()
				for k in per:
					pts.append(gaps[(j * per + k) * 2 + 1] - sink)
				g.outliers.append("%s scale %.2f box y %.2f..%.2f m, %.0f m from the target, sink %.2f m, drawn %s, model-drawn %.3f m" % [
					entry[1], xf.basis.x.length() * m_per_unit, box.position.y, box.end.y,
					(anchor + xf.origin).normalized().distance_to(centre) * m_per_unit, sink,
					str(Array(pts).map(func(v): return snappedf(v, 0.01))), model_deepest - deepest])
			if deepest > g.worst:
				g.worst = deepest
				g.worst_key = String(entry[1])
		groups[gname] = g
	var names := groups.keys()
	names.sort()
	var total := {"n": 0, "buried05": 0, "buried2": 0, "float05": 0}
	for gname in names:
		var g: Dictionary = groups[gname]
		print("PLAYTEST audit %s | %s: n %d buried>0.5m %d buried>2m %d floating>0.5m %d worst %.3f m (%s) vs model %.3f m, vertex rounding up to %.3f m, off tiles %d" % [
			label, gname, g.n, g.buried05, g.buried2, g.float05, g.worst, g.worst_key, g.model_worst, g.rounding, g.off_tiles])
		for line in g.outliers:
			print("PLAYTEST audit %s |   outlier %s" % [label, line])
		for k in total:
			total[k] += g[k]
	print("PLAYTEST audit %s | ALL within %.1f km: n %d buried>0.5m %d buried>2m %d floating>0.5m %d" % [
		label, radius_km, total.n, total.buried05, total.buried2, total.float05])
	var depths := PackedFloat64Array()
	var pmmi: MultiMeshInstance3D = sv.places._mmi.get(PlacesView.PLINTH_KEY + "/LOD0")
	if pmmi and pmmi.multimesh and pmmi.multimesh.instance_count > 0:
		var pbuf := pmmi.multimesh.buffer
		var pstride := pbuf.size() / pmmi.multimesh.instance_count
		for i in pmmi.multimesh.instance_count:
			var pxf := AssetClearance.transform_at(pbuf, i * pstride)
			if (pmmi.position + pxf.origin).normalized().distance_to(centre) <= reach:
				depths.append(pxf.basis.y.length() * m_per_unit)
	depths.sort()
	var levelled_keys: Array = sv.places._feet.keys()
	levelled_keys.sort()
	print("PLAYTEST audit %s | levelled on plinths when on a slope: %s" % [label, ", ".join(levelled_keys)])
	if depths.is_empty():
		print("PLAYTEST audit %s | plinths: none within %.1f km" % [label, radius_km])
	else:
		print("PLAYTEST audit %s | plinths: %d within %.1f km, depth median %.2f m, max %.2f m (%.2f m of it below the downhill ground)" % [
			label, depths.size(), radius_km, depths[depths.size() / 2], depths[depths.size() - 1], PlacesView.PLINTH_FOOT_M - PlacesView.PLINTH_TOP_M])
	_rounding_report(label)
	_report.append({"audit": label, "radius_km": radius_km, "groups": groups, "total": total})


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
	for p in main.state.get("society", {}).get("peoples", []):
		print("PLAYTEST people ", p.get("id", -1), " ", p.get("name", ""))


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
