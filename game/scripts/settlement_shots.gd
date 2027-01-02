# Settlement captures (--settlement-shots=<dir> --save=<path> [--stage=shots|survey|water|ground|flight] [--views=<json>]
# [--group=<id>] [--film] [--graphics=0|1|2] [--advance=<years>] [--keep=<path>]): opens a save paused, runs it --advance years on
# (and writes the later world to --keep), hides the interface, and
#   --stage=shots   takes every view of a views file at 1920 x 1080. The same file against two builds
#                   gives matched before and after pictures. Each is printed with its GPU time
#   --stage=survey  writes <dir>/sites.json: where every settlement is drawn, with its people, rank, roles,
#                   water and climate, for choosing views and measuring how places are spread
#   --stage=water   writes <dir>/water.json: river mouths, climbing rivers, lakes and towns where the water breaks (water_survey.gd)
#   --stage=ground  writes <dir>/ground.json: how every place, road, river and harbour stands on the drawn land (ground_survey.gd);
#                   with --group or --groups, visits those places too and counts the buildings the ground turned away
#   --stage=flight  flies the camera route of PR #90 over --group (down from orbit to the streets, along
#                   them, out and back round the detail thresholds) and writes <dir>/flight_<id>.csv, a frame
#                   time a row; with --film, a fixed 16 frames a second is saved as pictures instead, and the
#                   times mean nothing
#
# The views file is {"shots": [{"name": n, "group": id or "dir": [x, y, z], "km": camera distance,
# "heading": deg, "tilt": deg above the horizon, "sun": [bearing deg, height deg], "map": true}]}.
# "lat" and "lon" (deg) name a place too. "ui": true keeps the interface, and "panel" opens one of its readings,
# "page" the page of the settlement of that name, "open" any page of the workspace, with its arguments in "about"
# ("press": a button on it, "scroll": pixels down it);
# "clock" holds the drift of the weather at that many seconds. "forecast": tool holds weather over the place (or
# over the community "for": id, or the first with "trouble": kind) and pictures the comparison as the game frames it.
# "animal": a species' id looks at its nearest herd, and "lens" narrows the view so many times.
# "cost": seconds, measures frames with the animals and without them instead of taking a picture.
# "until": the world runs on to that year first. "film" with "speed" lets it run on, at that speed, meanwhile.
# "film": seconds and "to": {km, heading, tilt} film a move from the view to that pose, 30 pictures a second.
# With "auto_tilt" the camera tips as the wheel would tip it.
# A "trouble" without a forecast is a place like any other.
# "lapse": {"speed": index, "seconds": s, "every": s} lets time run at that speed and keeps a picture every so often,
# to see what a player sees of the years going by. The world stays later for the views after it, so put it last.
# --cast=<weather tool, 0 to 8>,<lat>,<lon> casts weather over a place before the world runs on.
# "at": "landing" looks at where the first street meets the water; "at": "port" at its harbour, with the heading
# counted from the way its pier runs. "at": "fall" looks at the foot of the nearest waterfall, or with "sea": true
# of the nearest stream that leaps into the sea, with the heading counted from facing it. "at": "crossing" looks at the nearest crossing of a "kind"
# (CrossingView.Kind, a bridge unless it is named), with the heading counted from the way over it; "road": false at one no road
# goes over any more, "nth": n at the next ones out. "overlay": n shows that map (Globe.OVERLAYS; 9 is Knowledge) with its land glyphs. "map" keeps the settlement symbols and the
# routes, for the regional views. "view" is a view line copied from the game (scripts/playtest/view_line.gd) in place of
# the place, the pose and the sun: the picture is then of exactly that view, light and clouds. A view may name its "save" (a file
# name without its ending): a run takes only its own save's views. Run it with tools/settlement-shots.ps1.
extends RefCounted

const WIDTH := 1920
const HEIGHT := 1080
const IDLE_PLACES := ["_due", "_layout_due", "_jobs", "_pending"]
const IDLE_SCENERY := ["_wanted", "_pending", "_uploads", "_rb", "_up", "_tasks"]
const SUN := [235.0, 34.0]      # the light every view uses unless it names its own
const SEASON_SPEED := 5         # society::kSeasonSpeed

const CaptureLog := preload("res://scripts/capture_log.gd")

var main: Node
var tree: SceneTree
var dir := ""
var _wonder_maps: Array = []    # as they last were drawn


func run(main_node: Node, opts: Dictionary) -> int:
	main = main_node
	tree = main.get_tree()
	dir = String(opts["settlement-shots"])
	DirAccess.make_dir_recursive_absolute(dir)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	main._autosave.stop()
	if opts.has("graphics"):
		# For this run only: the player's settings file is not written.
		Game.settings["graphics"] = int(opts["graphics"])
		Game.settings_changed.emit()
	var save := String(opts.get("save", ""))
	if not await _load_save(save):
		return 1
	CaptureLog.mark("load_save")
	if opts.has("cast"):
		if not await _cast(String(opts["cast"])):
			return 1
		CaptureLog.mark("cast")
	if opts.has("advance"):
		if not await _advance(float(opts["advance"]), String(opts.get("keep", ""))):
			return 1
		CaptureLog.mark("advance")
	main.set_process_input(false)
	var win: Window = main.get_window()
	win.mode = Window.MODE_WINDOWED
	win.size = Vector2i(WIDTH, HEIGHT)
	for _i in 10:
		await tree.process_frame
	print("SETTLEMENTS graphics=%s build=%s seed=%s year=%.0f" % [GraphicsQuality.driver_report()["graphics_quality"],
		str(SimCore.build_info()), str(main.state.get("seed", 0)), float(main.state.get("era_years", 0.0))])
	match String(opts.get("stage", "shots")):
		"survey":
			_survey()
			_check_water()
			for id in String(opts.get("groups", "")).split(",", false):
				_plan(int(id))
		"water":
			load("res://scripts/water_survey.gd").new().run(main, dir)
		"ground":
			await load("res://scripts/ground_survey.gd").new().run(main, dir, String(opts.get("groups", "")), self)
		"flight":
			return await _flight(int(opts.get("group", "-1")), opts.has("film"))
		_:
			return await _shots(String(opts.get("views", "")), save.get_file().get_basename(), String(opts.get("only", "")))
	return 0


func _load_save(save: String) -> bool:
	var bytes := FileAccess.get_file_as_bytes(save)
	if bytes.is_empty():
		printerr("settlement shots: cannot read save ", save)
		return false
	main.sim.load_bytes(bytes)
	main.set_paused(true)
	main._forget_planet()
	var deadline := Time.get_ticks_msec() + 180000
	while not main.state.get("locked", false) or main.state.get("busy", true):
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("settlement shots: timed out loading ", save, " ", main.state.get("message", ""))
			return false
	main.set_paused(true)
	main.come_down(true)
	main.society_view.sync(main.state)
	while main.region_view.side <= 0 or main.society_view.river_mask.is_empty():
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("settlement shots: no land or river mask")
			return false
	await tree.create_timer(1.0).timeout
	return true


# Casts weather as a player does, "tool,lat,lon": tool as in the core's weather list (0 rain, 1 clear skies ...).
func _cast(what: String) -> bool:
	var p := what.split_floats(",")
	var before := int(main.state.get("society", {}).get("last_weather", -1))
	var at := _lat_lon(p[1], p[2])
	match int(p[0]):
		0: main.sim.rain(at, 0)
		1: main.sim.clear_skies(at, 0)
		_: main.sim.climate(int(p[0]), at, 0)
	for _i in 600:
		await tree.process_frame
		if int(main.state.get("society", {}).get("last_weather", -1)) > before:
			return true
	printerr("settlement shots: the weather was not cast (mana %.0f)" % float(main.state.society.mana))
	return false


static func _lat_lon(lat: float, lon: float) -> Vector3:
	var a := deg_to_rad(lat)
	var o := deg_to_rad(lon)
	return Vector3(cos(a) * cos(o), sin(a), -cos(a) * sin(o))


# Every speed, in Chronicles too, for this run only.
func _uncap() -> void:
	Game.settings.developer_mode = true
	Game.settings.dev_uncapped = true
	while not main.state["playtest"]["uncapped"]:
		main.playtest.sync_core()   # (paused, no snapshot comes to tell it)
		await tree.process_frame


# Time running at a speed the player can choose, in real seconds: what grows, spreads and fades has to be judged at
# the pace it is seen.
func _lapse(v: Dictionary) -> void:
	var how: Dictionary = v["lapse"]
	var out := dir.path_join(String(v["name"]))
	DirAccess.make_dir_recursive_absolute(out)
	var from := float(main.state.get("era_years", 0.0))
	var every := float(how.get("every", 0.25))
	var pictures: Array[Image] = []
	var developer: bool = Game.settings.developer_mode
	await _uncap()
	main.sim.set_speed(int(how["speed"]))
	main.set_paused(false)
	var vp: RID = main.get_viewport().get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(vp, true)
	var start := Time.get_ticks_msec()
	var frames := 0
	var gpu := 0.0
	var draw := 0.0
	var longest := 0.0
	var last := 0   # 0: no frame to compare with, as after a picture is taken
	main.profile = {}
	main.profiling = true
	while true:
		await tree.process_frame
		frames += 1
		var now := Time.get_ticks_usec()
		if last > 0:
			longest = maxf(longest, (now - last) / 1000.0)
		last = now
		gpu += RenderingServer.viewport_get_measured_render_time_gpu(vp)
		draw += RenderingServer.viewport_get_measured_render_time_cpu(vp) + RenderingServer.get_frame_setup_time_cpu()
		if main.state.get("paused", false):
			main.set_paused(false)   # an event stopped the clock
		var gone := (Time.get_ticks_msec() - start) / 1000.0
		if gone >= pictures.size() * every:
			await RenderingServer.frame_post_draw
			var img: Image = main.get_viewport().get_texture().get_image()
			img.resize(WIDTH / 2, HEIGHT / 2, Image.INTERPOLATE_BILINEAR)
			pictures.append(img)
			last = 0
		if gone >= float(how["seconds"]):
			break
	main.profiling = false
	main.set_paused(true)
	Game.settings.developer_mode = developer
	while not main.state.get("paused", false):
		await tree.process_frame
	for i in pictures.size():
		pictures[i].save_jpg(out.path_join("%04d.jpg" % i), 0.93)
	print("LAPSE %s: year %.2f to %.2f, %d frames, %d pictures; mean ms: frame %.2f, gpu %.2f, draw %.2f; longest frame %.1f" % [v["name"], from,
		float(main.state.get("era_years", 0.0)), frames, pictures.size(), float(how["seconds"]) * 1000.0 / frames, gpu / frames, draw / frames, longest])
	var parts: Array = main.profile.keys()
	parts.sort_custom(func(a, b): return main.profile[a][1] > main.profile[b][1])
	for k in parts.slice(0, 6):
		print("LAPSE   %-24s longest %6.1f ms, %6.0f ms in %d" % [k, main.profile[k][1], main.profile[k][0], main.profile[k][2]])


# Runs the world on, for another season or a later age of the same places.
func _advance(years: float, keep: String, by_season := false) -> bool:
	var until := float(main.state.get("era_years", 0.0)) + years
	var fast := years > 4.0 and not by_season
	var developer: bool = Game.settings.developer_mode
	if fast:   # decades at Chronicles' own speed would take most of an hour
		await _uncap()
	main.sim.set_speed(main.max_speed_index() if fast else SEASON_SPEED)
	main.set_paused(false)
	while float(main.state.get("era_years", 0.0)) < until:
		await tree.process_frame
		if main.state.get("paused", false):
			main.set_paused(false)   # an event stopped the clock
	main.set_paused(true)
	Game.settings.developer_mode = developer
	while not main.state.get("paused", false):
		await tree.process_frame
	await tree.create_timer(1.0).timeout
	if keep != "":
		main.sim.save_to_file(keep, keep.get_file().get_basename(), Game.now_text(), "")
		await tree.create_timer(2.0).timeout
	print("SETTLEMENTS ran on to year %.2f" % float(main.state.get("era_years", 0.0)))
	return true


func _shots(views_path: String, save_name: String, only: String) -> int:
	var spec = JSON.parse_string(FileAccess.get_file_as_string(views_path))
	if not spec is Dictionary or not spec.has("shots"):
		printerr("settlement shots: cannot read views file ", views_path)
		return 1
	for v in spec["shots"]:
		if v.has("save") and String(v["save"]) != save_name:
			continue
		if only != "" and not String(v["name"]).begins_with(only):
			continue
		if v.has("view"):
			if not await _line_shot(v):
				return 1
			continue
		if v.has("forecast"):
			await _forecast_shot(v)
			continue
		if v.has("until") and float(v["until"]) > float(main.state.get("era_years", 0.0)) and not await _advance(float(v["until"]) - float(main.state.get("era_years", 0.0)), "", true):
			return 1
		var at := _place_of(v) if not v.has("animal") else await _animal_of(v)
		if at == Vector3.ZERO:
			printerr("settlement shots: no place for ", v["name"])
			continue
		main.sun_hold = _sun_of(at, v.get("sun", SUN))
		main.wonders.flood_hold = float(v.get("flood", -1.0))
		main.wonders.settle()
		main.wonders.hidden_for_test = bool(v.get("plain", false))
		var heading := deg_to_rad(float(v.get("heading", 0.0)))
		if v.get("at", "") == "port":
			main.rig.frame(at, 2.0 / _planet_km(), heading, deg_to_rad(40.0))
			await _settle(at)
			var port: Dictionary = main.society_view.places.town_layouts.get(int(v["group"]), {})
			if not port.has("port_shore"):
				printerr("settlement shots: no harbour for ", v["name"])
				continue
			at = port["port_shore"]
			var f := RegionView.frame_at(at)
			var out: Vector3 = (port["pier_tip"] as Vector3) - (port["quay_pos"] as Vector3)
			heading += atan2(out.dot(f[2]), out.dot(f[1]))
		elif v.get("at", "") == "mill":
			main.rig.frame(at, 2.0 / _planet_km(), heading, deg_to_rad(40.0))
			await _settle(at)
			var stood: Array = main.society_view.places.town_layouts.get(int(v["group"]), {}).get("mills", [])
			if stood.size() <= int(v.get("nth", 0)):
				printerr("settlement shots: no mill for ", v["name"])
				continue
			at = stood[int(v.get("nth", 0))]
			main.sun_hold = _sun_of(at, v.get("sun", SUN))
		elif v.get("at", "") == "civic" or v.get("at", "") == "works":
			main.rig.frame(at, 2.0 / _planet_km(), heading, deg_to_rad(40.0))
			await _settle(at)
			var seen_at: Dictionary = main.society_view.places.town_layouts.get(int(v["group"]), {}).get(String(v["at"]), {})
			if not seen_at.has(v.get("what", "well")):
				printerr("settlement shots: nothing of that kind for ", v["name"], " (there is ", seen_at.keys(), ")")
				continue
			at = seen_at[v.get("what", "well")]
			main.sun_hold = _sun_of(at, v.get("sun", SUN))
		elif v.get("at", "") == "fall":
			var falls: Array = main.sim.waterfalls_near(at, 3000.0).filter(func(w: Dictionary) -> bool: return w["to_sea"] == v.get("sea", false))
			if falls.is_empty():
				printerr("settlement shots: no waterfall for ", v["name"])
				continue
			at = falls[0]["foot"]
			var f := RegionView.frame_at(at)
			heading += atan2(-(falls[0]["way"] as Vector3).dot(f[2]), -(falls[0]["way"] as Vector3).dot(f[1]))
			main.sun_hold = _sun_of(at, v.get("sun", SUN))
		elif v.get("at", "") == "crossing":
			main.rig.frame(at, 60.0 / _planet_km(), 0.0, deg_to_rad(40.0))
			await _settle(at)   # the roads are laid over the drawn rivers, once they are in view
			var ways: Array = main.sim.get_crossing_places(at, 600.0).filter(func(c: Dictionary) -> bool:
				return int(c["kind"]) == int(v.get("kind", CrossingView.Kind.BRIDGE)) and bool(c.get("on_road", false)) == bool(v.get("road", true)))
			ways.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return at.dot(a["dir"]) > at.dot(b["dir"]))
			if ways.size() <= int(v.get("nth", 0)):
				printerr("settlement shots: no crossing for ", v["name"])
				continue
			var way: Dictionary = ways[int(v.get("nth", 0))]
			at = way["dir"]
			var f := RegionView.frame_at(at)
			var over: Vector3 = (way["b"] as Vector3) - (way["a"] as Vector3) if way.has("a") else (way["far"] as Vector3) - at
			heading += atan2(over.dot(f[2]), over.dot(f[1]))
			main.sun_hold = _sun_of(at, v.get("sun", SUN))
		main.set_overlay(int(v.get("overlay", 0)))
		main.rig.frame(at, float(v["km"]) / _planet_km(), heading, deg_to_rad(float(v["tilt"])))
		await _settle(at)
		if v.has("animal"):
			at = await _herd_near(v, at)
			if at == Vector3.ZERO:
				printerr("settlement shots: no animals for ", v["name"])
				continue
			main.rig.frame(at, float(v["km"]) / _planet_km(), heading, deg_to_rad(float(v["tilt"])))
			main.sun_hold = _sun_of(at, v.get("sun", SUN))
			await _settle(at)
		main.rig.lens = float(v.get("lens", 1.0))
		main.rig._lens_goal = main.rig.lens
		if v.get("ui", false):
			main.ui.show()
			if v.has("panel") and not main.ui.shell.panel_open(v["panel"]):
				main.ui.part2.toggle_panel(v["panel"])
			if v.has("page"):
				for g in main.groups():
					if String(g.get("name", "")) == v["page"]:
						main.ui.shell.open_place(int(g["id"]), false)
				await tree.create_timer(2.5).timeout   # the cloud opens round it
			if v.has("open"):
				var about: Dictionary = v.get("about", {}).duplicate()
				if about.has("species") and about["species"] is String:
					about["species"] = main.sim.wildlife_index(about["species"])
				main.ui.shell.open(v["open"], about)
			# A tab of that page ("press": its words) and how far down it is read ("scroll": pixels).
			if v.has("press"):
				await tree.create_timer(0.5).timeout
				for b in main.ui.shell.find_children("*", "Button", true, false):
					if b.text == v["press"]:
						b.pressed.emit()
						break
			if v.has("scroll"):
				await tree.create_timer(0.5).timeout
				main.ui.shell._scroll.scroll_vertical = int(v["scroll"])
		else:
			_hide_marks(bool(v.get("map", false)))
		main.flow_time = float(v.get("clock", 30.0))
		main.air.settle()
		await _settle(at)
		if v.has("doing"):
			at = await _herd_doing(v, at)
			main.rig.frame(at, float(v["km"]) / _planet_km(), heading, deg_to_rad(float(v["tilt"])))
			main.rig.lens = float(v.get("lens", 1.0))
			main.rig._lens_goal = main.rig.lens
		if v.has("cost"):
			await _cost(v)
		elif v.has("film"):
			await _film(v, at)
		elif v.has("lapse"):
			await _lapse(v)
		else:
			await _picture(String(v["name"]))
			if v.has("group"):
				var street: StreetLife = main.society_view.town_activity.street
				print("STREET %s shows %d: %s, %d people, set in %.1f ms" % [v["name"], street.focus, str(street.reading), street.folk, street.set_ms])
			print("VIEW ", v["name"], " ", ViewLine.of(main))      # to go there again: the developer panel and the flash check read it
	return 0


# Where to look for "animal": id (of sim/core wildlife_species.cpp), "" for whatever lives there: about "place"
# (lat, lon) if there is one, or where the "nth" most of them live. "kept": id of a place, for the animals it keeps.
func _animal_of(v: Dictionary) -> Vector3:
	if v.has("group") or v.has("lat") or v.has("dir"):
		return _place_of(v)
	var best: PackedVector3Array = main.sim.wildlife_range(String(v["animal"]), int(v.get("nth", 0)) + 1)
	return best[int(v.get("nth", 0))] if best.size() > int(v.get("nth", 0)) else Vector3.ZERO


# The nearest herd of them, looked for from place to place about there.
func _herd_near(v: Dictionary, about: Vector3) -> Vector3:
	var f := RegionView.frame_at(about)
	var kg: float = main.sim.wildlife_info(main.sim.wildlife_index(v["animal"])).get("kg", 200.0) if v["animal"] != "" else 200.0
	var small := kg < 15.0
	for k in 8:
		var at := about
		if k > 0:
			var a := k * 2.4
			at = (about + ((f[1] as Vector3) * cos(a) + (f[2] as Vector3) * sin(a)) * (0.5 if small else 1.6) * sqrt(k) / _planet_km()).normalized()
			if v.has("group"):
				break
		var kind: int = main.sim.wildlife_index(v["animal"])
		if kind >= 0 and not v.has("group"):
			at = main.sim.wildlife_spot(kind, at, CameraRig.exaggeration_at(0.2 / _planet_km()))
			if at == Vector3.ZERO:
				continue
		main.rig.frame(at, (0.2 if small else 0.5 if kg < 200.0 else 1.1) / _planet_km(), 0.0, deg_to_rad(50.0))
		await _settle(at)
		main.rig.lens = 4.0 if small else 1.0
		main.rig._lens_goal = main.rig.lens
		main.wildlife.drive = 0.1
		for _i in 40:
			await tree.process_frame
		main.wildlife.drive = -1.0
		var best := _nearest_herd(v, at)
		if not best.is_empty():
			print("WILDLIFE %s: %s x%d %s" % [v["name"], best["species"], best["count"], best["doing"]])
			return best["direction"]
	return Vector3.ZERO


func _nearest_herd(v: Dictionary, at: Vector3) -> Dictionary:
	var best := {}
	for herd: Dictionary in main.sim.wildlife_shown():
		if (v["animal"] == "" or herd["species"] == v["animal"]) and (int(herd["group"]) >= 0) == bool(v.get("kept", false)):
			if best.is_empty() or (herd["direction"] as Vector3).distance_to(at) < (best["direction"] as Vector3).distance_to(at):
				best = herd
	return best


# "doing" (moving, resting, fleeing, flying, stalking, chasing): waits, up to ten minutes of theirs, for the herd to do it.
func _herd_doing(v: Dictionary, at: Vector3) -> Vector3:
	main.wildlife.drive = 0.1
	var herd := {}
	for _i in 6000:
		await tree.process_frame
		herd = _nearest_herd(v, at)
		if herd.is_empty() or herd["doing"] == v["doing"]:
			break
	for _i in 10:
		await tree.process_frame   # they are under way
	main.wildlife.drive = 0.0
	herd = _nearest_herd(v, at)
	print("WILDLIFE %s: %s" % [v["name"], herd.get("doing", "gone")])
	return herd.get("direction", at)


# A move at 30 pictures a second, whatever the computer manages: from the view's own pose to "to", its changed
# parts, over "film" seconds. Time stays paused and the weather runs on. Encode it with tools/encode_clip.py.
func _film(v: Dictionary, at: Vector3) -> void:
	var out := dir.path_join(String(v["name"]))
	DirAccess.make_dir_recursive_absolute(out)
	var to: Dictionary = v.duplicate()
	to.merge(v.get("to", {}), true)
	var count := int(float(v["film"]) * 30.0)
	var street: StreetLife = main.society_view.town_activity.street
	street.start_over()   # the same people at the same steps in every run
	if v.has("speed"):    # the world runs on meanwhile
		main.sim.set_speed(int(v["speed"]))
		main.set_paused(false)
	for i in count:
		await tree.process_frame
		var u := smoothstep(0.0, 1.0, i / float(count - 1))
		var mix := func(key: String) -> float: return lerpf(float(v.get(key, 0.0)), float(to.get(key, 0.0)), u)
		var dist := exp(lerpf(log(float(v["km"])), log(float(to["km"])), u)) / _planet_km()
		if v.get("follow", false):
			at = _nearest_herd(v, at).get("direction", at)
		main.rig.frame(at, dist, deg_to_rad(mix.call("heading")), CameraRig.auto_tilt(dist) if v.get("auto_tilt", false) else deg_to_rad(mix.call("tilt")))
		main.rig.lens = lerpf(float(v.get("lens", 1.0)), float(to.get("lens", 1.0)), u)
		main.rig._lens_goal = main.rig.lens
		main.flow_time += 1.0 / 30.0
		main.air.film_step = 1.0 / 30.0
		main.wildlife.drive = 1.0 / 30.0
		main.society_view.town_activity.drive = 1.0 / 30.0
		await RenderingServer.frame_post_draw
		main.air.film_step = 0.0
		main.wildlife.drive = 0.0
		main.society_view.town_activity.drive = 0.0
		var img: Image = main.get_viewport().get_texture().get_image()
		if img.get_width() != WIDTH or img.get_height() != HEIGHT:
			img.resize(WIDTH, HEIGHT, Image.INTERPOLATE_LANCZOS)
		img.save_jpg(out.path_join("%04d.jpg" % i), 0.93)
		for _k in 2:
			await tree.process_frame   # the land goes on loading between two pictures, as it would in play
	main.air.film_step = -1.0
	main.wildlife.drive = -1.0
	main.society_view.town_activity.drive = -1.0
	if v.has("speed"):
		main.set_paused(true)
	print("STREET %s shows %d: %s, %d people" % [v["name"], street.focus, str(street.reading), street.folk])
	print("filmed %s, %d pictures" % [v["name"], count])


# What the animals in view cost: "cost" seconds with them and without them by turns, four times over, to one line.
# With "of": "street" it is the people of the village street (street_life.gd) against the plain walkers.
func _cost(v: Dictionary) -> void:
	var view: RID = main.get_viewport().get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(view, true)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	var street: StreetLife = main.society_view.town_activity.street
	var of_street: bool = v.get("of", "") == "street"
	if of_street:
		main.society_view.town_activity.drive = 1.0 / 60.0   # they walk, though time is stopped
	var got := {false: [[], [], []], true: [[], [], []]}   # hidden or not: frame, CPU and GPU ms
	for turn in 8:
		var hidden := turn % 2 == 1
		if of_street:
			street.hidden_for_test = hidden
		else:
			main.wildlife.hidden_for_test = hidden
		for _i in 90:
			await tree.process_frame   # herds stand again, and the last turn's frames leave the queue
		var until := Time.get_ticks_msec() + int(float(v["cost"]) * 1000.0)
		var last := Time.get_ticks_usec()
		while Time.get_ticks_msec() < until:
			await tree.process_frame
			var now := Time.get_ticks_usec()
			got[hidden][0].append((now - last) / 1000.0)
			got[hidden][1].append(RenderingServer.viewport_get_measured_render_time_cpu(view))
			got[hidden][2].append(RenderingServer.viewport_get_measured_render_time_gpu(view))
			last = now
	main.wildlife.hidden_for_test = false
	street.hidden_for_test = false
	main.society_view.town_activity.drive = -1.0
	for _i in 30:
		await tree.process_frame
	var drawn := 0
	for herd: Dictionary in main.sim.wildlife_shown():
		drawn += int(herd["count"])
	for hidden: bool in [false, true]:
		var cells := PackedStringArray()
		for k in 3:
			var ms: Array = got[hidden][k]
			ms.sort()
			cells.append("%s %.2f / %.2f / %.2f" % [["frame", "cpu", "gpu"][k], ms[ms.size() / 2], ms[int(ms.size() * 0.95)], ms[int(ms.size() * 0.99)]])
		print("COST %s, %s (%d animals in herds near): median / 95%% / 99%% ms: %s over %d frames" % [
			v["name"], "without" if hidden else "with", drawn, ", ".join(cells), got[hidden][0].size()])


# The first community with a trouble of this kind, or -1.
func _troubled(kind: String) -> int:
	for p in main.state.society.problems:
		if String(p["kind_name"]) == kind and int(p["stage"]) in [1, 2]:
			for g in main.groups():
				if int(g.get("problem", -1)) == int(p["id"]):
					return int(g["id"])
	return -1


# Weather opened for a community and held over a place, seen as the game itself frames the comparison.
func _forecast_shot(v: Dictionary) -> void:
	Game.settings.management = true   # the forecast belongs to the powers, which a watched world has put away
	var tool := int(v["forecast"])
	var id := int(v.get("for", -1))
	if v.has("trouble"):
		id = _troubled(v["trouble"])
	if id < 0:
		printerr("settlement shots: no community for ", v["name"])
		return
	var at := _place_of(v)
	if at == Vector3.ZERO:
		at = main.sim.get_group(id).get("direction", Vector3.ZERO)
	main.sun_hold = _sun_of(at, SUN)
	main.ui.show()
	main.rig.frame(at, 0.02, 0.0, deg_to_rad(60.0))
	await _settle(at)
	main.choose_weather(tool, id)
	main.aim_weather(tool, at)
	var until := Time.get_ticks_msec() + 8000
	while (main._frame_weather or main.rig.flying()) and Time.get_ticks_msec() < until:
		await tree.process_frame
	await _settle(main.rig.target)
	print("SETTLEMENTS forecast for %s, ready=%s" % [str(main.sim.get_group(id).get("name", id)), str(main.forecast_ready(main.state.get("preview", {})))])
	await _picture(String(v["name"]))
	main.set_tool(-1)


func _picture(name: String) -> void:
	CaptureLog.mark("settle " + name)
	await tree.process_frame
	await RenderingServer.frame_post_draw
	var img: Image = main.get_viewport().get_texture().get_image()
	if img.get_width() != WIDTH or img.get_height() != HEIGHT:
		img.resize(WIDTH, HEIGHT, Image.INTERPOLATE_LANCZOS)
	img.save_png(dir.path_join(name + ".png"))
	print("saved %s gpu_ms=%.2f" % [name, await _gpu_ms()])
	CaptureLog.mark("picture " + name)


# A view line's picture, without the interface but with the map's own marks unless "map" is false.
func _line_shot(v: Dictionary) -> bool:
	var view := ViewLine.parse(String(v["view"]))
	var wrong: String = view["error"] if view.has("error") else ViewLine.differs(main, view)
	if wrong != "":
		printerr("settlement shots: %s: %s" % [v["name"], wrong])
		return false
	main.sun_hold = Vector3.ZERO
	ViewLine.go(main, view)
	await _settle(main.rig.target)
	if v.get("map", true):
		main.ui.hide()
		main.name_dialog.hide()
	else:
		_hide_marks(false)
	await _picture(String(v["name"]))
	return true


# The settled view's cost on the graphics card: the middle of 31 frames.
func _gpu_ms() -> float:
	var view: RID = main.get_viewport().get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(view, true)
	var times: Array[float] = []
	for _i in 31:
		await tree.process_frame
		times.append(RenderingServer.viewport_get_measured_render_time_gpu(view))
	times.sort()
	return times[15]


func _planet_km() -> float:
	return maxf(float(main.state.get("params", {}).get("radius_km", 6371.0)), 1.0)


func _place_of(v: Dictionary) -> Vector3:
	if v.has("lat"):
		return _lat_lon(v["lat"], v["lon"])
	if v.has("wonder"):
		return _wonder_place(v) if not v.has("village") else _village_beside(v)
	if v.has("dir"):
		var d: Array = v["dir"]
		return Vector3(d[0], d[1], d[2]).normalized()
	for g in main.groups():
		if int(g["id"]) == (_troubled(v["trouble"]) if v.has("trouble") else int(v.get("group", -1))):
			var site: Vector3 = main.society_view.village_site(g)
			if v.get("at", "") == "landing" and main.sim.has_method("town_plan"):
				var plan: Dictionary = main.sim.town_plan(int(g["id"]), -1)
				if plan.has("landing"):
					var f := RegionView.frame_at(site)
					var l: Vector3 = plan.landing
					return (site + ((f[2] as Vector3) * l.x + (f[1] as Vector3) * l.y) * 0.001 / _planet_km()).normalized()
			return site
	return Vector3.ZERO


# In a legendary biome: "wonder": its id, "held": how fully it should hold the place (1), "nth" (0) another such place.
# "plain": true draws ordinary land in their place. "flood": 0 to 1 holds the season's water there. "beside": km beyond it, away from its heart, for the neighbouring country.
func _wonder_place(v: Dictionary) -> Vector3:
	if not main.wonders.hidden_for_test:
		_wonder_maps = main.wonders.maps
	for m: Dictionary in _wonder_maps:
		if m["name"] != v["wonder"]:
			continue
		var want := float(v.get("held", 1.0))
		var best := Vector3.ZERO
		var best_off := INF
		var turn := 2.39996 * int(v.get("nth", 0))
		for i in 4000:      # outward in a spiral from the heart, to the first that will do
			var r := sqrt(i / 4000.0) * float(m["reach"])
			var a := 2.39996 * i + turn
			var x := r * cos(a)
			var y := r * sin(a)
			var at: Vector3 = ((m["heart"] as Vector3) * sqrt(1.0 - x * x - y * y) + (m["east"] as Vector3) * x + (m["north"] as Vector3) * y).normalized()
			if main.sim.ground_height_m(at) < 5.0:
				continue
			var off := absf(WondersView.at([m], at).y - want) + 0.25 * r / float(m["reach"])
			if off < best_off:
				best_off = off
				best = at
		if best != Vector3.ZERO and v.has("beside"):
			var heart: Vector3 = m["heart"]
			best = (best + (best - heart * best.dot(heart)).normalized() * float(v["beside"]) / _planet_km()).normalized()
		return best
	return Vector3.ZERO


# "village": n, the n-th nearest settlement to the heart of a biome.
func _village_beside(v: Dictionary) -> Vector3:
	var heart := _wonder_place(v)
	if heart == Vector3.ZERO:
		return heart
	var sites: Array = main.groups().map(func(g: Dictionary) -> Vector3: return main.society_view.village_site(g))
	sites.sort_custom(func(a: Vector3, b: Vector3) -> bool: return a.dot(heart) > b.dot(heart))
	return sites[mini(int(v["village"]), sites.size() - 1)] if not sites.is_empty() else Vector3.ZERO


func _sun_of(at: Vector3, sun: Array) -> Vector3:
	var f := RegionView.frame_at(at)
	var bearing := deg_to_rad(float(sun[0]))
	var height := deg_to_rad(float(sun[1]))
	var flat: Vector3 = (f[1] as Vector3) * cos(bearing) + (f[2] as Vector3) * sin(bearing)
	return ((f[0] as Vector3) * sin(height) + flat * cos(height)).normalized()


# The interface, the labels and the lines go; `map` keeps the settlement symbols and the routes.
func _hide_marks(map: bool) -> void:
	var view: SocietyView = main.society_view
	main.ui.hide()
	main.name_dialog.hide()
	for layer in main.find_children("*", "CanvasLayer", true, false):
		layer.hide()
	for node in view.get_children():
		if node is MultiMeshInstance3D or node is MeshInstance3D:
			node.visible = node.name == "FarTowns" or map and (node == view._settlements or node == view._routes)
	for node in [view._overlay.get_parent(), view.trade._lines, view.trade._dots]:
		if node != null:
			node.visible = false
	view.glyphs.visible = false
	main.globe.set_marks([])


# Waits for the terrain, the places and the scenery to stream in, then for two matching frames.
func _settle(_at: Vector3) -> void:
	var p = main.society_view.places
	var s = main.society_view.scenery
	main.region_view.ensure_ready_sync()
	main.society_view.sync(main.state)
	for _i in 3:
		await tree.process_frame
	s._scan(main.rig.camera)
	p._assign_bands(false)
	var from := Time.get_ticks_msec()
	while Time.get_ticks_msec() - from < 90000:
		await tree.process_frame
		var slice := Time.get_ticks_msec()
		while Time.get_ticks_msec() - slice < 100 and _waiting(p, s) != "":
			p._process(0.0)
			s._process(0.0)
		if _waiting(p, s) == "" and p._task < 0:
			break
	var left := _waiting(p, s)
	if left != "":
		print("settlement shots: still waiting on ", left)
	var last := await _small_frame()
	for _i in 40:
		for _j in 3:
			await tree.process_frame
		var now := await _small_frame()
		var diff := _diff(last, now)
		last = now
		if diff < 0.0015:
			return


func _waiting(p: Object, s: Object) -> String:
	var out := "" if main.region_view.is_settled() or not main.region_view._terrain.visible else "terrain "
	if main.society_view.rivers_behind():
		out += "rivers "
	if not main.wildlife.ready_to_show():
		out += "animals "
	if not main.region_view.close:   # high over the land its models are away, and nothing works through what waits
		return out
	if main.society_view.trade._task >= 0:
		out += "roads "
	for pair in [[p, IDLE_PLACES], [s, IDLE_SCENERY]]:
		for n in pair[1]:
			var held = pair[0].get(n)
			if held != null and not held.is_empty():
				out += "%s(%d) " % [n, held.size()]
	if main.wonders.busy():
		out += "biomes "
	return out + ("scan " if s._sc_on else "") + ("dirty " if s._dirty else "") + ("" if s.groves.settled() else "groves ")


func _small_frame() -> Image:
	await RenderingServer.frame_post_draw
	var img: Image = main.get_viewport().get_texture().get_image()
	img.resize(240, 135, Image.INTERPOLATE_BILINEAR)
	return img


func _diff(a: Image, b: Image) -> float:
	var da := a.get_data()
	var db := b.get_data()
	var total := 0
	for i in da.size():
		total += absi(da[i] - db[i])
	return float(total) / float(da.size()) / 255.0


func _survey() -> void:
	for g in main.groups():
		for k: Dictionary in main.sim.wildlife_kept(int(g["id"])):
			if k["tame"]:
				print("SETTLEMENTS keeps %d %s pop %.0f: %s bond %.2f stock %.2f %s" % [g["id"], g.get("name", ""), g.get("population", 0.0), k["species"], k["bond"], k["stock"], k["line"]])
	var sites := []
	var outlying := []
	for g in main.groups():
		if float(g.get("population", 0.0)) <= 0.0:
			continue
		var s: Vector3 = main.society_view.village_site(g)
		var cell: int = int(g["cell"])
		var ci: Dictionary = main.sim.cell_info(cell)
		var c: Vector3 = main.sim.cell_center(cell)
		var water: Array = main.sim.river_nearest(s)
		sites.append({"id": g["id"], "name": g.get("name", ""), "cell": cell, "pop": int(g["population"]), "level": g.get("level", 0),
			"roles": g.get("roles", 0), "people": g.get("people", -1), "way": g.get("way", 0), "home": g.get("home", 0),
			"town": g.get("town", -1), "dir": [s.x, s.y, s.z], "cell_dir": [c.x, c.y, c.z], "biome": ci.get("biome", -1),
			"t": ci.get("annual_temperature_c", 0.0), "rain": ci.get("annual_precipitation_mm", 0.0),
			"elev": ci.get("elevation_m", 0.0), "river_km": water[0] if water.size() > 0 else -1.0,
			"on_river": g.get("on_river", false), "coast": g.get("coast_direction", Vector3.ZERO) != Vector3.ZERO,
			"founded": g.get("founded_years", 0.0)})
		if main.sim.has_method("outlying_places"):   # (not in builds before the settlement sprint)
			var away: Array = main.sim.outlying_places(int(g["id"]))
			for k in away[0].size():
				var o: Vector3 = away[0][k]
				outlying.append({"of": g["id"], "pop": int(away[1][k]), "dir": [o.x, o.y, o.z]})
	var f := FileAccess.open(dir.path_join("sites.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify({"seed": main.state.get("seed", 0), "year": main.state["era_years"],
		"radius_km": _planet_km(), "sites": sites, "outlying": outlying}))
	f.close()
	print("settlement shots: %d settlements, %d outlying places" % [sites.size(), outlying.size()])


# Whether the plans stand clear of the rivers as they are drawn: every street and plot of the 400 largest places.
func _check_water() -> void:
	var groups: Array = main.groups().duplicate()
	groups.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return a["population"] > b["population"])
	var checked := 0
	var wet_streets := 0
	var wet_plots := 0
	var wet_places := []
	for g in groups.slice(0, 400):
		for k in mini(5, 1 + (main.sim.outlying_places(int(g["id"]))[0] as Array).size()):
			var p: Dictionary = main.sim.town_plan(int(g["id"]), k - 1)
			if p.is_empty():
				continue
			checked += 1
			var f := RegionView.frame_at(p["site"])
			var wet := 0
			for way: PackedVector3Array in p["streets"]:
				for v in way:
					if v.z <= float(p["age"]) and _river_m(p["site"], f, v.x, v.y) < 0.0:
						wet += 1
			wet_streets += wet
			var homes: PackedFloat32Array = p["homes"]
			for i in int(p["lived"]):
				if _river_m(p["site"], f, homes[i * 7], homes[i * 7 + 1]) < 5.0:
					wet += 1
					wet_plots += 1
			if wet > 0:
				wet_places.append("%d/%d:%d" % [int(g["id"]), k - 1, wet])
	print("SETTLEMENTS water: %d plans, %d street corners and %d homes in a river; %s" % [checked, wet_streets, wet_plots, ", ".join(wet_places.slice(0, 12))])


func _river_m(site: Vector3, f: Array, x: float, y: float) -> float:
	var m := 0.001 / _planet_km()
	return main.sim.river_clearance((site + (f[2] as Vector3) * (x * m) + (f[1] as Vector3) * (y * m)).normalized()) * 1000.0


# The plan a place is laid out by, main place and hamlets, to <dir>/plan_<id>.json (metres east and north).
func _plan(id: int) -> void:
	var out := []
	var away: Array = main.sim.outlying_places(id)
	for k in range(-1, away[0].size()):
		var p: Dictionary = main.sim.town_plan(id, k)
		var streets := []
		for way: PackedVector3Array in p["streets"]:
			var line := []
			for v in way:
				line.append([v.x, v.y, v.z])
			streets.append(line)
		out.append({"homes": Array(p["homes"]), "yards": Array(p["yards"]), "compounds": Array(p["compounds"]), "lived": p["lived"],
			"age": p["age"], "ranks": Array(p["ranks"]), "front": p["front"], "streets": streets})
	var f := FileAccess.open(dir.path_join("plan_%d.json" % id), FileAccess.WRITE)
	f.store_string(JSON.stringify(out))
	f.close()


# PR #90's route, in seconds: [time, distance km, tilt deg, sideways km, turn deg]. Between two rows
# the distance moves by its logarithm and the rest smoothly.
const ROUTE := [
	[0.0, 541.0, 78.0, 0.0, 0.0], [4.8, 0.54, 26.0, 0.0, 0.0], [8.4, 0.51, 22.0, 0.45, 12.0],
	[11.4, 0.31, 15.5, 0.05, 100.0], [13.8, 4.6, 34.0, 0.0, 118.0], [15.8, 0.89, 24.0, 0.0, 128.0],
	[18.9, 605.0, 74.0, 0.0, 140.0], [20.6, 834.0, 78.0, 0.0, 146.0], [22.0, 583.0, 74.0, 0.0, 150.0],
]


func _flight(group_id: int, film: bool) -> int:
	var at := _place_of({"group": group_id})
	if at == Vector3.ZERO:
		printerr("settlement shots: no settlement ", group_id)
		return 1
	main.sun_hold = _sun_of(at, SUN)
	_hide_marks(false)
	var out := FileAccess.open(dir.path_join("flight_%d.csv" % group_id), FileAccess.WRITE)
	var view: RID = main.get_viewport().get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(view, true)
	out.store_line("pass,t,frame_ms,km,places,render_ms,gpu_ms")
	var f := RegionView.frame_at(at)
	for pass_name in (["film"] if film else ["cold", "warm"]):
		_pose(at, f, 0.0)
		await _settle(at)
		_hide_marks(false)
		CaptureLog.mark("settle flight " + pass_name)
		var t := 0.0
		var i := 0
		var last := Time.get_ticks_usec()
		while t <= 22.0:
			_pose(at, f, t)
			await tree.process_frame
			var now := Time.get_ticks_usec()
			var ms := (now - last) / 1000.0
			last = now
			if film:
				# Let the work of the frames between two pictures run, as it would have in play.
				for _k in 3:
					await tree.process_frame
				await RenderingServer.frame_post_draw
				var img: Image = main.get_viewport().get_texture().get_image()
				img.resize(1280, 720, Image.INTERPOLATE_BILINEAR)
				img.save_png(dir.path_join("flight_%d_%04d.png" % [group_id, i]))
				t += 0.0625
			else:
				out.store_line("%s,%.4f,%.3f,%.2f,%d,%.3f,%.3f" % [pass_name, t, ms, main.rig.dist * _planet_km(),
					main.society_view.places.instances_drawn, RenderingServer.viewport_get_measured_render_time_cpu(view),
					RenderingServer.viewport_get_measured_render_time_gpu(view)])
				t += ms / 1000.0
			i += 1
		CaptureLog.mark("flight " + pass_name)
	out.close()
	print("flight %d done" % group_id)
	return 0


func _pose(at: Vector3, f: Array, t: float) -> void:
	var k := 0
	while k < ROUTE.size() - 2 and t > float(ROUTE[k + 1][0]):
		k += 1
	var a: Array = ROUTE[k]
	var b: Array = ROUTE[k + 1]
	var u := smoothstep(0.0, 1.0, clampf((t - float(a[0])) / (float(b[0]) - float(a[0])), 0.0, 1.0))
	var km := exp(lerpf(log(float(a[1])), log(float(b[1])), u))
	var side: float = lerpf(float(a[3]), float(b[3]), u) / _planet_km()
	main.rig.frame((at + (f[2] as Vector3) * side).normalized(), km / _planet_km(),
		deg_to_rad(lerpf(float(a[4]), float(b[4]), u)), deg_to_rad(lerpf(float(a[2]), float(b[2]), u)))
