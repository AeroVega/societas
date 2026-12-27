# A scripted play-through of the worldbuilding tools (Reimagine Part One), for
# playtests, captures and before-and-after comparisons:
#   Godot --path game -- --tour=<steps.json> --out=<dir>
# The file holds a list of steps, run in order; each is a dictionary with one
# of the keys below. Directions are [latitude, longitude] in degrees.
#   {"new": {config}}                        a new planet (SimCore.new_planet's config)
#   {"load": "path"}  {"save": "path"}     "<out>" in a path is the out folder
#   {"view": [lat, lon, distance, tilt?, heading?]}   {"fly": [lat, lon, distance, seconds]}
#   {"shape": "sculpt", "at": [lat, lon], ...order}   {"path": tool, "points": [[lat, lon]..], "half_km", "amount_m"}
#   {"stroke": [[lat, lon]..], ...sculpt order}       one brush stroke, a dab at each point
#   {"plates": edit, "from": [..], "to": [..], "rate": mm}  {"act": kind, "at": [..]}  {"moon": [mass, radii], "at": [..]}
#   {"params": {..}}  {"speed": n}  {"run_years": y}  {"pause": true}  {"undo": n}  {"redo": n}
#   {"throw": {impact order}, "at": [lat, lon]}       a body comes in and strikes (event_view); waits until it lands unless "clip"
#   {"wait": seconds}  {"settle": true}      until the water, the terrain and the climate view have caught up
#   {"hide": "node name"}                      leaves a part of the picture out, to see what draws what
#   {"overlay": n}  {"sun": degrees west of the view, or null}  {"clean": bool}  {"section": id}
#   {"weather": "now"|"winds"|"temperature"|"rain"|"sea"|"cyclones"|"fronts"|"thunder"|"off", "period": -1..4, "hold": bool, "difference": bool, "find": "cyclone"|"front"}
#                                              the climate and weather preview (ui/weather_preview.gd); "find" turns
#                                              the view to the strongest such storm, "distance" from it
#   {"pointer": [lat, lon]}                    the pointer resting there, for the preview's line at the pointer
#   {"shot": "name"}  {"clip": "name", "seconds": s, "fps": n}   PNGs into the out folder
#   {"film": "name", "fps": n}  {"film": ""}   films the steps between the two
#   {"times": "name"}  {"times": ""}          writes every frame's length between the two (name.csv), with what the journey showed; prints what took longest
#   {"setting": {"reduce_motion": true}}      a setting of the game, for this run only
#   {"tool": "river", "set": {"river_km": 10}}   takes a tool of the hand (world_hand.gd) and sets it; "" puts it down
#   {"point": [lat, lon]}   {"draw": [[lat, lon]..], "right": bool, "seconds": s}   the pointer resting, and a real drag with the mouse
#   {"commit_panel": true}                    the way into the age of life, opened
#   {"key": "undo"}                           an action of scripts/controls.gd
#   {"storm": "cyclone" | "front" | "thunder" | "monsoon" | "dust" | "any", "distance": d, "tilt"?, "heading"?, "pick"?: n, "min"?: strength}
#                                              frames the nth strongest storm of a kind, running time on for one if there is none
#   {"storms": true}                           prints the storms alive
#   {"to_year": y}                             runs time on to that year of the storms' clock (the planet's own years)
#   {"group": id, "distance": d, "tilt"?, "heading"?}   looks at where a settlement is drawn
#   {"track": storm id}                        prints a storm's whole track (SimCore.storm_track)
#   {"air_now": true}                          the close weather eased in at once (AirView.settle)
#   {"wettest": [lat, lon], "reach": degrees, "distance": d}   turns the view to the hardest rain round a place
#   {"cast": weather tool, "at": [lat, lon]}    casts weather as the player does (0 rain, 1 clear skies ...); needs the Mana
#   {"sky": "name"}                            prints the weather where the camera looks and what the air pass draws of it
#   {"record": "words"}                        opens the Record at the oldest entry whose title or text has these words
#   {"quiet": bool}                            hides every panel and dialog
#   {"frames": "name", "count": n}             every frame drawn, as JPGs: run Godot with --fixed-fps 60 for an exact film
#                                              ("descend": [lat, lon, from, to, tilt] comes down over a place meanwhile)
#   {"developer": true}                        developer mode, for params outside the tuning band (a tidally locked world)
#   {"flash": bool}                            holds lightning strokes alight in the storms that have it
#   {"charted": false}                         lifts the parchment from the land and sea the people do not know
#   {"gpu": "name", "seconds": s}              prints the picture's mean GPU time over s seconds
#   {"note": "text", "read": [lat, lon]}     prints what the simulation says there
#   {"map": true}                             prints the land as text (4 by 5 degrees a letter), to aim the steps by
#   {"probe": [x, y]}                         what lies under a point of the view (0 to 1 across and down)
#   {"backstage": true}                       what the title gets ready while it shows, before anything else
#   {"commit": true}                          straight through the ages of life to the first people, named
#   {"life": "begin" | "rest" | "go" | "skip" | "shape" | "restore" | "replay" | "faster" | "straight" | "seek" | "people" | "ahead" | "text" | "settings"}
#                                              the journey through the ages (_life below; "chapter", "mode", "limit"; "people" with "shots": the pages of the naming)
extends RefCounted

var main: Node
var out := ""
var _filming := ""
var _timing := ""


static func dir_of(ll: Array) -> Vector3:
	var la := deg_to_rad(float(ll[0]))
	var lo := deg_to_rad(float(ll[1]))
	return Vector3(cos(la) * cos(lo), sin(la), -cos(la) * sin(lo))


func run(main_node: Node, steps_path: String, out_dir: String) -> int:
	main = main_node
	out = out_dir
	# A playtest neither takes the keyboard from whoever is at the machine nor hears it.
	DisplayServer.window_set_flag(DisplayServer.WINDOW_FLAG_NO_FOCUS, true)
	DisplayServer.window_set_flag(DisplayServer.WINDOW_FLAG_MOUSE_PASSTHROUGH, true)
	DirAccess.make_dir_recursive_absolute(out)
	var steps = JSON.parse_string(FileAccess.get_file_as_string(steps_path).replace("<out>", out.replace("\\", "/")))
	if not steps is Array:
		printerr("tour: no steps in ", steps_path)
		return 2
	for step in steps:
		var began := Time.get_ticks_msec()
		if not await _do(step):
			printerr("tour: failed at ", step)
			return 1
		print("tour %6.1fs  %s" % [(Time.get_ticks_msec() - began) / 1000.0, JSON.stringify(step).left(150)])
	return 0


func _frames(n: int) -> void:
	for i in n:
		await main.get_tree().process_frame


func _until(ready: Callable, seconds: float) -> bool:
	# A film with sound (--write-movie) is written slower than it plays.
	var slower := 12.0 if OS.has_feature("movie") else 1.0
	var end := Time.get_ticks_msec() + int(seconds * slower * 1000.0)
	while not ready.call():
		if Time.get_ticks_msec() > end:
			return false
		await main.get_tree().process_frame
	return true


func _planet_ready() -> bool:
	return main.state.get("has_planet", false) and not main.state.get("busy", true) \
		and int(main.state.get("planet_serial", -1)) == main.sim.planet_requested()


# An order given now shows in a later snapshot.
func _next_snapshot() -> void:
	var before: int = main._version
	await _until(func(): return main._version != before, 5.0)


func _settled() -> bool:
	var shaping: Dictionary = main.state.get("shaping", {})
	if not main.state.get("locked", false) and (shaping.get("water_behind", false) or not shaping.get("water_ready", false)):
		return false
	if main.water_preview and main.water_preview.pending():
		return false
	if main.weather_preview and main.weather_preview.pending():
		return false
	return main.region_view.is_settled() and main.society_view._river_build_task < 0 and main.globe.marks_ready()


# The ages of life (scripts/life/life_journey.gd).
func _life(s: Dictionary) -> bool:
	var j: LifeJourney = main.journey
	match String(s["life"]):
		"begin":
			main.begin_age_of_life()
			return await _until(func(): return j.mode != LifeJourney.WAITING and j.at >= 0, 60.0)
		"rest":
			# "skip": past the passages on the way, as the player's key does it.
			var want := int(s.get("chapter", -1))
			return await _until(func():
				if s.get("skip", false):
					j.skip()
				return j.mode == LifeJourney.REST and j._dip == 0 and (want < 0 or j.at == want), float(s.get("limit", 120.0)))
		"go":
			j.go_on()
		"skip":
			j.skip()
		"shape":
			j.shape()
			await main.get_tree().create_timer(2.8).timeout
		"restore":
			j.restore()
			await _next_snapshot()
		"replay":
			j.replay(int(s.get("chapter", 0)))
		"faster":
			j.set_fast(bool(s.get("on", true)))
		"straight":
			j.straight_to_people()
		"seek":
			# To a moment of the passage under way, to look at one picture of it.
			if j.mode == LifeJourney.REST and j.at == int(s.get("chapter", j.at)):
				j.mode = LifeJourney.DOWN
				j.hud.flying()
			await _until(func(): return j.mode == LifeJourney.DOWN and j.at == int(s.get("chapter", j.at)), 60.0)
			# "close": so many seconds into the close view, whatever the way down took.
			j.t = float(j.passage["close"]) + float(s["close"]) if s.has("close") else float(s["to"])
			j.paused = bool(s.get("hold", false))
		"people":
			return await _name_them(int(s.get("mode", NameDialog.SANDBOX)), float(s.get("limit", 90.0)), bool(s.get("shots", false)))
		"text":
			print("tour: %s | %s | %s" % [j.hud._title.text, j.hud._cause.text, j.hud._band_says.text])
			for i in j.chapters.size():
				var c: Dictionary = j.planned(i)
				var at: Vector3 = c["place"]
				print("tour:   %d.%d  %.0f My  [%.1f, %.1f]  %.3f  %s, %s" % [c["kind"], c["detail"], float(c["years"]) / 1e6,
					rad_to_deg(asin(at.y)), rad_to_deg(atan2(-at.z, at.x)), c["share"], c["title"], c["where"]])
		"settings":
			# What each chapter's close view would be set in, as the world stands now ("out": kept in a file for life_lab.gd).
			# The one under way, last, as it was read for the film.
			var kept := []
			for i in j.chapters.size() + (1 if not j.stage.setting.is_empty() else 0):
				var set_in: Dictionary = LifeSetting.read(main, j.planned(i)) if i < j.chapters.size() else j.stage.setting
				kept.append([j.planned(i), set_in])
				var says := []
				for k in set_in:
					if not set_in[k] is Dictionary and not k in ["place", "seed", "detail", "edits", "sky_tint"]:
						says.append("%s %s" % [k, snappedf(float(set_in[k]), 0.01)])
				print("tour: setting %d.%d  %s" % [set_in["kind"], set_in["detail"], ", ".join(says)])
			if s.has("out"):
				FileAccess.open(String(s["out"]), FileAccess.WRITE).store_buffer(var_to_bytes(kept))
		"ahead":
			# Until what the changes would do is worked out.
			return await _until(func():
				var way: Dictionary = main.state.get("journey", {}).get("outlook", {})
				return int(main.state["journey"]["edits"]) > 0 and way.get("ready", false) and not main.state["journey"].get("outlook_behind", true), 120.0)
	return true


# Leaves every last choice alone, names the first people and starts the mode.
func _name_them(mode := NameDialog.SANDBOX, limit := 90.0, shots := false) -> bool:
	var end := Time.get_ticks_msec() + int(limit * (12.0 if OS.has_feature("movie") else 1.0) * 1000.0)   # (_until)
	while not main.name_dialog.is_open:
		if main.journey.mode == LifeJourney.ASK:
			main.journey.leave_alone()
		if Time.get_ticks_msec() > end:
			return false
		await main.get_tree().process_frame
	await main.get_tree().create_timer(0.4).timeout
	if shots:
		await _do({"wait": 1.0, "shot": "naming_who"})
		main.name_dialog._inheritance()
		await _do({"wait": 0.5, "shot": "naming_world"})
		main.name_dialog._who()
	main.name_dialog._edit.text = "Tourfolk"
	main.name_dialog._confirm()
	await main.get_tree().create_timer(0.4).timeout
	main.name_dialog._pick_mode(mode)
	if shots:
		await _do({"wait": 0.5, "shot": "naming_mode"})
	main.name_dialog._confirm()
	return await _until(func(): return int(main.state["society"].get("mode", 0)) == mode, 5.0)


func _do(s: Dictionary) -> bool:
	if s.has("to_year"):
		# Watched on the storms' own clock (the planet's years): in Part 2 time_years stands still.
		var target := float(s["to_year"])
		var clock := func() -> float: return float(main.weather_view.frame.get("years", 0.0))
		var more: float = target - clock.call()
		if more <= 0.0:
			return true
		var part_two: bool = not (main.state.get("society", {}) as Dictionary).is_empty()
		var speeds: PackedFloat64Array = SimCore.society_rules()["speeds"] if part_two else SimCore.speed_values()
		# The slowest that gets there in a few seconds: slow speeds show the world's own moment.
		var best := speeds.size() - 1
		for i in speeds.size():
			if speeds[i] >= more / float(s.get("seconds", 20.0)):
				best = i
				break
		main.set_speed(best)
		main.set_paused(false)
		var ok := await _until(func(): return clock.call() >= target, float(s.get("limit", 60.0)))
		main.set_paused(true)
		await _next_snapshot()
		print("tour: at year %.4f (asked %.4f, speed %d = %.5f years a second)%s" % [clock.call(), target, best, speeds[best], "" if ok else " ran out of time"])
		return ok
	if s.has("group"):
		var g: Dictionary = main.sim.get_group(int(s["group"]))
		if g.is_empty():
			print("tour: no group ", s["group"])
			return false
		main.rig.frame(main.society_view.village_site(g), float(s.get("distance", 0.001)), deg_to_rad(float(s.get("heading", 0.0))),
			deg_to_rad(float(s["tilt"])) if s.has("tilt") else NAN)
	if s.has("track"):
		var t: Dictionary = main.sim.storm_track(int(s["track"]))
		if not t.is_empty():
			print("tour: track %s from %.4f to %.4f, peak %.0f m/s, landfall node %s" % [t["kind"], t["start_years"], t["end_years"], t["peak_ms"], t["landfall"]])
			for i in range(0, (t["at"] as PackedVector3Array).size(), 2):
				var d: Vector3 = t["at"][i]
				print("tour: node %2d [%.2f, %.2f] strength %.2f wind %.0f" % [i, rad_to_deg(asin(d.y)), rad_to_deg(atan2(-d.z, d.x)), t["strength"][i], t["wind_ms"][i]])
	if s.has("new"):
		main.new_planet(s["new"])
		return await _until(_planet_ready, 90.0)
	elif s.has("load"):
		main.sim.load_bytes(FileAccess.get_file_as_bytes(String(s["load"])))
		main._forget_planet()
		await _frames(2)
		return await _until(_planet_ready, 90.0)
	elif s.has("save"):
		var bytes: PackedByteArray = main.sim.save_bytes()
		var f := FileAccess.open(String(s["save"]), FileAccess.WRITE)
		if f == null or bytes.is_empty():
			return false
		f.store_buffer(bytes)
	elif s.has("view"):
		var v: Array = s["view"]
		main.rig.frame(dir_of(v), float(v[2]), deg_to_rad(float(v[4])) if v.size() > 4 else 0.0,
			deg_to_rad(float(v[3])) if v.size() > 3 else NAN)
	elif s.has("fly"):
		var v: Array = s["fly"]
		main.rig.fly_to(dir_of(v), float(v[2]), float(v[3]) if v.size() > 3 else -1.0)
		if not s.has("clip") and not s.has("frames"):
			await _until(func(): return not main.rig.flying(), 30.0)
	elif s.has("storm"):
		if not await _storm(s):
			return false
	if s.has("weather"):
		if main.name_dialog.is_open:
			main.name_dialog._close()   # a save of the emergence asks for a name over the view
		var w: WeatherPreview = main.weather_preview
		w.set_on(String(s["weather"]) != "off")
		if w.on:
			var views := {"now": -1, "winds": 0, "temperature": 1, "rain": 2, "sea": 3, "cyclones": 4, "fronts": 5, "thunder": 6}
			if s.has("hold"):
				w.hold(bool(s["hold"]))
			w.show_view(views.get(String(s["weather"]), w.view), int(s.get("period", w.period)))
			if s.has("difference"):
				w.set_difference(bool(s["difference"]))
			# The notes wait for a climate that holds still (weather_preview.gd, STEADY_MS).
			if not await _until(func(): return not w.pending(), 60.0):
				return false
			if s.has("find"):
				await _frames(20)
				var best := {}
				for storm: Dictionary in main.sim.forecast_storms():
					if storm["kind"] == String(s["find"]) and (best.is_empty() or storm["wind_ms"] > best["wind_ms"]):
						best = storm
				print("tour: found ", best.get("kind", "no " + String(s["find"])), " ", best.get("wind_ms", 0.0))
				if not best.is_empty():
					main.rig.frame(best["at"], float(s.get("distance", 2.0)), 0.0, NAN)
	if s.has("pointer"):
		var at: Vector3 = main.rig.surface_at(dir_of(s["pointer"]))
		main.weather_preview._mouse = main.rig.screen_point(at)
		await _frames(12)
	if s.has("shape"):
		var order: Dictionary = s.duplicate()
		order["at"] = dir_of(s["at"]) if s.has("at") else Vector3.UP
		main.last_edit_ms = Time.get_ticks_msec()
		if not main.sim.shape(String(s["shape"]), order):
			return false
		await _next_snapshot()
		var no := String(main.state.get("shaping", {}).get("refusal", ""))
		if no != "":
			print("tour: refused: ", no)
	elif s.has("path"):
		var points := PackedVector3Array()
		for p in s["points"]:
			points.append(dir_of(p))
		main.last_edit_ms = Time.get_ticks_msec()
		if not main.sim.shape_path(int(s["path"]), points, float(s.get("half_km", 15.0)), float(s.get("amount_m", 400.0))):
			return false
		await _next_snapshot()
		var no := String(main.state.get("shaping", {}).get("refusal", ""))
		if no != "":
			print("tour: refused: ", no)
	elif s.has("stroke"):
		main.sim.begin_stroke()
		var points: Array = s["stroke"]
		for i in points.size():
			var a := dir_of(points[i])
			var b := dir_of(points[mini(i + 1, points.size() - 1)])
			var order: Dictionary = s.duplicate()
			var gap: float = a.angle_to(b) * float(main.state["params"]["radius_km"])
			var dabs := maxi(1, int(ceil(gap / (float(s.get("radius_km", 100.0)) * 0.35))))
			for k in dabs:
				order["at"] = a.slerp(b, float(k) / dabs)
				main.sim.shape("sculpt", order)
			main.last_edit_ms = Time.get_ticks_msec()
			await _frames(2)
		main.sim.end_stroke()
		await _next_snapshot()
	elif s.has("plates"):
		main.sim.edit_plates(int(s["plates"]), dir_of(s["from"]), dir_of(s.get("to", s["from"])), float(s.get("rate", 50.0)))
		await _next_snapshot()
		if String(main.state.get("plate_refusal", "")) != "":
			print("tour: refused: ", main.state["plate_refusal"])
	elif s.has("throw"):
		main.throw_impactor(dir_of(s["at"]), s["throw"])
		if not s.has("clip") and not s.has("frames"):
			await _until(func(): return not main.event_view.comet_in_flight(), 10.0)
			await _next_snapshot()
	elif s.has("act"):
		main.sim.act(int(s["act"]), dir_of(s["at"]))
		await _next_snapshot()
	elif s.has("cast"):
		var tool := int(s["cast"])
		var before := int(main.state.get("society", {}).get("last_weather", -1))
		match tool:
			0: main.sim.rain(dir_of(s["at"]), 0)
			1: main.sim.clear_skies(dir_of(s["at"]), 0)
			_: main.sim.climate(tool, dir_of(s["at"]), 0)
		if not await _until(func(): return int(main.state.get("society", {}).get("last_weather", -1)) > before, 10.0):
			print("tour: the weather was not cast (mana %.0f)" % float(main.state.get("society", {}).get("mana", 0.0)))
	elif s.has("moon"):
		main.make_moon(dir_of(s["at"]), float(s["moon"][0]) * 0.0123, float(s["moon"][1]))
	if s.has("params"):
		main.set_params(s["params"])
		await _next_snapshot()
	if s.has("speed"):
		main.set_speed(int(s["speed"]))
	if s.has("pause"):
		main.set_paused(bool(s["pause"]))
	if s.has("undo"):
		for i in int(s["undo"]):
			main.sim.undo()
		await _next_snapshot()
	if s.has("redo"):
		for i in int(s["redo"]):
			main.sim.redo()
		await _next_snapshot()
	if s.has("run_years"):
		var until := float(main.state["time_years"]) + float(s["run_years"])
		# At the speed that takes a few seconds, unless the step says which.
		if not s.has("speed"):
			var speeds: PackedFloat64Array = main.state["speed_values"]  # (Part 2 has its own)
			var best := 0
			for i in speeds.size():
				if speeds[i] <= float(s["run_years"]) / float(s.get("seconds", 5.0)) * 1.5:
					best = i
			main.set_speed(best)
		main.set_paused(false)
		var ok := await _until(func(): return float(main.state["time_years"]) >= until, float(s.get("limit", 120.0)))
		main.set_paused(true)
		await _next_snapshot()
		if not ok:
			print("tour: ran out of time at ", main.state["time_years"])
	if s.has("life"):
		return await _life(s)
	if s.has("backstage"):
		main.add_child(Backstage.new())
		return await _until(Backstage.done, 180.0)
	if s.has("commit"):
		main.begin_age_of_life()
		if not await _until(func(): return main.in_ages() and main.journey.at >= 0, 60.0):
			return false
		main.journey.straight_to_people()
		return await _name_them()
	if s.has("overlay"):
		main.set_overlay(int(s["overlay"]))
	if s.has("clean"):
		main.ui.visible = not bool(s["clean"])
	if s.has("section"):
		main.ui._show_section(int(s["section"]))
	if s.has("sun"):
		if s["sun"] == null:
			main.sun_hold = Vector3.ZERO
		else:
			var f := RegionView.frame_at(main.rig.target)
			var a := deg_to_rad(float(s["sun"]))
			var up := deg_to_rad(float(s.get("sun_up", 35.0)))
			main.sun_hold = ((f[0] as Vector3) * sin(up) + ((f[1] as Vector3) * 0.5 - (f[2] as Vector3)).normalized() * cos(up)).normalized() \
				if s.get("near", false) else (main.rig.target.rotated(Vector3.UP, -a) + Vector3.UP * 0.3).normalized()
	if s.has("hide"):
		var part: Node = main.world_root.find_child(String(s["hide"]), true, false)
		if part:
			part.visible = false
		else:
			print("tour: nothing named ", s["hide"])
	if s.has("tool"):
		main.hand.take(String(s["tool"]))
	if s.has("set"):
		for k in s["set"]:
			main.hand.set_value(k, float(s["set"][k]))
	if s.has("point"):
		main.set_tool_target(dir_of(s["point"]) if s["point"] != null else Vector3.ZERO)
	if s.has("draw"):
		await _draw_with_mouse(s)
	if s.has("commit_panel"):
		main.commit_panel.open()
	if s.has("key"):
		main.do_action(String(s["key"]))
		await _next_snapshot()
	if s.has("wait"):
		await main.get_tree().create_timer(float(s["wait"])).timeout
	if s.has("settle"):
		await _frames(8)
		if not await _until(_settled, 20.0):
			var rv: RegionView = main.region_view
			print("tour: still catching up: behind %s, in flight %d, completed %d, waiting %s, refresh %d, builds %d, river task %d" % [
				main.state.get("shaping", {}).get("water_behind"), rv._in_flight.size(), rv._completed.size(), rv._waiting,
				rv._refresh.size(), rv.tile_builds, main.society_view._river_build_task])
		await _frames(int(s.get("frames", 20)))
	if s.has("record"):
		if main.name_dialog.is_open:
			main.name_dialog._close()
		var words := String(s["record"])
		var entries: Array = main.sim.get_record().filter(func(e): return (String(e["title"]) + " " + String(e["text"])).contains(words))
		if entries.is_empty():
			print("tour: no entry has the words ", words)
			return false
		main.show_record_chain(int(entries[0]["id"]))
		print("tour: record %d, year %.2f: %s. %s" % [entries[0]["id"], entries[0]["years"], entries[0]["title"], entries[0]["text"]])
	if s.has("quiet"):
		(main.get_node("UI") as CanvasLayer).visible = not bool(s["quiet"])
	if s.has("developer"):
		Game.settings.developer_mode = true   # (this run only: never written)
		Game.settings.dev_engine_ranges = bool(s["developer"])
		main._sync_developer_mode()
		await _next_snapshot()
	if s.has("flash"):
		main.weather_view.hold_flash = bool(s["flash"])
	if s.has("charted"):
		main.globe.set_known_shown(bool(s["charted"]))
	if s.has("storms"):
		_print_storms()
	if s.has("air_now"):
		main.air.settle()   # the weather as it is once eased in
	if s.has("wettest"):
		var best := [float(s["wettest"][0]), float(s["wettest"][1])]
		var most := -1.0
		var reach := float(s.get("reach", 8.0))
		for i in 33:
			for j in 33:
				var ll := [float(s["wettest"][0]) + reach * (i - 16) / 16.0, float(s["wettest"][1]) + reach * (j - 16) / 16.0]
				var rain := float(main.weather_view.at(dir_of(ll)).get("rain_mm_h", 0.0))
				if rain > most:
					most = rain
					best = ll
		print("tour: wettest %.2f %.2f, %.1f mm/h" % [best[0], best[1], most])
		if not await _do({"view": [best[0], best[1], float(s.get("distance", 0.0063))]}):
			return false
	if s.has("sky"):
		_print_sky(String(s["sky"]))
	if s.has("gpu"):
		await _gpu(String(s["gpu"]), float(s.get("seconds", 3.0)))
	if s.has("probe"):
		_probe(s["probe"])
	if s.has("map"):
		_map()
	if s.has("note"):
		_note(s)
	if s.has("setting"):
		for k in s["setting"]:
			var value = s["setting"][k]
			if k == "resolution":   # [width, height]; the window takes it at once
				Game.settings[k] = Vector2i(int(value[0]), int(value[1]))
				Game.apply_display_settings()
				await _frames(20)
			else:
				Game.settings[k] = value
				if k == "ui_scale":
					Game.apply_ui_scale()
				elif k == "text_size":
					Game.apply_text_size()
		if s["setting"].has("graphics"):
			main._on_settings_changed()
	if s.has("shot"):
		await _frames(3)
		await RenderingServer.frame_post_draw
		main.get_viewport().get_texture().get_image().save_png("%s/%s.png" % [out, s["shot"]])
	if s.has("film"):
		_filming = String(s["film"])
		if _filming != "":
			_clip(_filming, 600.0, float(s.get("fps", 12.0)))
	if s.has("times"):
		_timing = String(s["times"])
		main.profiling = _timing != ""
		if _timing != "":
			main.profile.clear()
			_time_frames(_timing)
		else:
			var parts: Array = main.profile.keys()
			parts.sort_custom(func(a, b): return main.profile[a][1] > main.profile[b][1])
			for k in parts.slice(0, 14):
				print("tour: %-24s longest %6.1f ms, %6.0f ms in %d" % [k, main.profile[k][1], main.profile[k][0], main.profile[k][2]])
	if s.has("frames"):
		var folder := "%s/%s" % [out, s["frames"]]
		DirAccess.make_dir_recursive_absolute(folder)
		var began := Time.get_ticks_msec()
		var kept: Array[Image] = []   # "keep": held until the end, so that saving does not slow a film of running time
		for i in int(s.get("count", 600)):
			if s.has("descend"):   # [lat, lon, from, to, tilt]: straight down over a place while filming ("group": over a settlement)
				var v: Array = s["descend"]
				var over: Vector3 = main.society_view.village_site(main.sim.get_group(int(s["group"]))) if s.has("group") else dir_of(v)
				var t := smoothstep(0.0, 1.0, float(i) / maxf(float(s.get("count", 600)) - 1.0, 1.0))
				main.rig.frame(over, exp(lerpf(log(float(v[2])), log(float(v[3])), t)), 0.0, deg_to_rad(float(v[4])))
			await RenderingServer.frame_post_draw
			var picture: Image = main.get_viewport().get_texture().get_image()
			if s.get("keep", false):
				kept.append(picture)
			else:
				picture.save_jpg("%s/%04d.jpg" % [folder, i], 0.93)
			await main.get_tree().process_frame
		print("tour: %s, %.1f frames a second" % [s["frames"], float(s.get("count", 600)) * 1000.0 / maxf(Time.get_ticks_msec() - began, 1.0)])
		for i in kept.size():
			kept[i].save_jpg("%s/%04d.jpg" % [folder, i], 0.93)
	if s.has("clip"):
		await _clip(String(s["clip"]), float(s.get("seconds", 5.0)), float(s.get("fps", 12.0)))
	return true


const STORM_KINDS := ["cyclone", "front", "thunder", "monsoon", "dust", "called", "cleared"]


# The storms of the frame, strongest first: {kind, at, radius (radians), strength, lightning, shape, id}.
func _storms() -> Array:
	var frame: Dictionary = main.weather_view.frame
	var data: PackedFloat32Array = frame["data"]
	var list := []
	for i in int(frame["count"]):
		var k := i * WeatherView.STRIDE
		list.append({"kind": STORM_KINDS[int(data[k + 4])], "at": Vector3(data[k], data[k + 1], data[k + 2]), "radius": data[k + 3],
			"strength": data[k + 8], "lightning": data[k + 10], "shape": data[k + 15], "wind": data[k + 16], "age": data[k + 17], "id": frame["ids"][i]})
	list.sort_custom(func(a, b): return a["strength"] * sqrt(a["radius"]) > b["strength"] * sqrt(b["radius"]))
	return list


func _print_storms() -> void:
	print("tour: the planet is %stidally locked" % ("" if main.state.get("params", {}).get("tidally_locked", false) else "not "))
	for w in _storms():
		var d: Vector3 = w["at"]
		print("tour: storm %-8s [%.1f, %.1f]  %4.0f km  strength %.2f  wind %2.0f  age %.2f  lightning %.2f  shape %.2f  id %d" % [w["kind"],
			rad_to_deg(asin(d.y)), rad_to_deg(atan2(-d.z, d.x)), w["radius"] * float(main.state["params"]["radius_km"]),
			w["strength"], w["wind"], w["age"], w["lightning"], w["shape"], w["id"]])


func _print_sky(name: String) -> void:
	var air: AirView = main.air
	var sky: Dictionary = main.weather_view.at(main.rig.target)
	var km := float(main.state["params"]["radius_km"])
	var up: Vector3 = main.rig.target.normalized()
	print("tour: at year %.4f  [%.2f, %.2f]" % [float(main.weather_view.frame.get("years", 0.0)), rad_to_deg(asin(up.y)), rad_to_deg(atan2(-up.z, up.x))])
	print("tour: sky %-14s height %7.1f km  storm %d %-8s cloud %.2f clear %.2f rain %5.1f mm/h wind %5.1f %5.1f lightning %.2f | mood cover %.2f storm %.2f dust %.2f mist %.2f  shell %.2f weather %.2f" % [name,
		(main.rig.eye().length() - main.rig._pivot_shown) * km, int(sky.get("storm", 0)), sky.get("kind", ""), sky.get("cloud", 0.0), sky.get("clear", 0.0),
		sky.get("rain_mm_h", 0.0), sky.get("wind_east", 0.0), sky.get("wind_north", 0.0), sky.get("lightning", 0.0),
		air.mood.x, air.mood.y, air.mood.z, air.mood.w, air.shell_share(), air.weather_on()])


func _storm(s: Dictionary) -> bool:
	var want := String(s["storm"])
	var found := func() -> Array:
		var least := float(s.get("min", 0.3))
		var limit := deg_to_rad(float(s.get("lat", 75.0)))
		return _storms().filter(func(w): return (want == "any" or w["kind"] == want) and w["strength"] >= least and absf(asin((w["at"] as Vector3).y)) < limit)
	if s.has("id"):   # one storm, by its number: run on until it is there
		found = func() -> Array:
			return _storms().filter(func(w): return w["id"] == int(s["id"]))
	await _frames(3)
	var list: Array = found.call()
	var pick := int(s.get("pick", 0))
	var tries := 0
	while list.size() <= pick and tries < 40:
		# A few days on: the sky changes.
		await _do({"run_years": 0.02, "seconds": 1.0, "limit": 15.0})
		await _frames(3)
		list = found.call()
		tries += 1
	if list.size() <= pick:
		print("tour: no such storm")
		return false
	var w: Dictionary = list[pick]
	var at: Vector3 = w["at"]
	main.rig.frame(at, float(s.get("distance", 0.5)), deg_to_rad(float(s.get("heading", 0.0))),
		deg_to_rad(float(s["tilt"])) if s.has("tilt") else NAN)
	print("tour: framed %s [%.1f, %.1f] strength %.2f wind %.0f age %.2f radius %.0f km at year %.5f" % [w["kind"], rad_to_deg(asin(at.y)),
		rad_to_deg(atan2(-at.z, at.x)), w["strength"], w["wind"], w["age"], w["radius"] * float(main.state["params"]["radius_km"]),
		float(main.state["time_years"])])
	return true


func _gpu(name: String, seconds: float) -> void:
	var vp: RID = main.get_viewport().get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(vp, true)
	# And the air pass's picture of the storms, which draws in a viewport of its own.
	var field: SubViewport = main.air.get("_field")
	if field != null:
		RenderingServer.viewport_set_measure_render_time(field.get_viewport_rid(), true)
	await _frames(30)
	var times := PackedFloat64Array()
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		await main.get_tree().process_frame
		var all := RenderingServer.viewport_get_measured_render_time_gpu(vp)
		if field != null and field.render_target_update_mode != SubViewport.UPDATE_DISABLED:
			all += RenderingServer.viewport_get_measured_render_time_gpu(field.get_viewport_rid())
		times.append(all)
	times.sort()
	print("tour: gpu %-20s median %.3f ms  mean of middle half %.3f ms  (%d frames)" % [name, times[times.size() / 2],
		_mean(times.slice(times.size() / 4, times.size() * 3 / 4)), times.size()])


func _mean(a: PackedFloat64Array) -> float:
	var sum := 0.0
	for v in a:
		sum += v
	return sum / maxf(a.size(), 1.0)


# A drag as the player makes it: press, move, release, through the game's own input.
func _draw_with_mouse(s: Dictionary) -> void:
	var way: Array = s["draw"]
	var button := MOUSE_BUTTON_RIGHT if s.get("right", false) else MOUSE_BUTTON_LEFT
	var steps := maxi(1, int(float(s.get("seconds", 0.6)) * 30.0))
	var at := func(t: float) -> Vector3:
		var x := t * (way.size() - 1)
		var i := mini(int(x), maxi(way.size() - 2, 0))
		return dir_of(way[i]) if way.size() == 1 else dir_of(way[i]).slerp(dir_of(way[i + 1]), x - i)
	var from: Vector3 = at.call(0.0)
	main.set_tool_target(from)
	_mouse_button(button, true, from)
	for k in range(1, steps + 1):
		var p: Vector3 = at.call(float(k) / steps)
		main.set_tool_target(p)
		var mm := InputEventMouseMotion.new()
		mm.position = main.rig.screen_point(main.rig.surface_at(p))
		main._unhandled_input(mm)
		if s.has("shot_at") and k == int(steps * float(s["shot_at"])):
			await RenderingServer.frame_post_draw
			main.get_viewport().get_texture().get_image().save_png("%s/%s.png" % [out, s.get("shot_name", "draw")])
		await main.get_tree().process_frame
		await main.get_tree().create_timer(0.02).timeout
	_mouse_button(button, false, at.call(1.0))
	await _next_snapshot()
	var no := String(main.state.get("shaping", {}).get("refusal", ""))
	if no != "":
		print("tour: refused: ", no)


func _mouse_button(button: MouseButton, pressed: bool, at: Vector3) -> void:
	var e := InputEventMouseButton.new()
	e.button_index = button
	e.pressed = pressed
	e.position = main.rig.screen_point(main.rig.surface_at(at))
	main._unhandled_input(e)


func _clip(name: String, seconds: float, fps: float) -> void:
	DirAccess.make_dir_recursive_absolute("%s/%s" % [out, name])
	var began := Time.get_ticks_msec()
	var n := 0
	while Time.get_ticks_msec() - began < seconds * 1000.0 and (seconds < 600.0 or _filming == name):
		await RenderingServer.frame_post_draw
		if Time.get_ticks_msec() - began >= n * 1000.0 / fps:
			var img := main.get_viewport().get_texture().get_image()
			var path := "%s/%s/%04d.jpg" % [out, name, n]
			WorkerThreadPool.add_task(func():
				img.resize(1280, roundi(1280.0 * img.get_height() / img.get_width()), Image.INTERPOLATE_BILINEAR)
				img.save_jpg(path, 0.92))
			n += 1
		await main.get_tree().process_frame


func _time_frames(name: String) -> void:
	var f := FileAccess.open("%s/%s.csv" % [out, name], FileAccess.WRITE)
	f.store_line("ms,frame_ms,cpu_ms,gpu_ms,mode,chapter,t,dist_km,tiles_waiting,tile_builds,video_mb,process_ms,pipelines")
	var vp: RID = main.get_viewport().get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(vp, true)
	var last := Time.get_ticks_usec()
	var began := last
	while _timing == name:
		await main.get_tree().process_frame
		var now := Time.get_ticks_usec()
		var rv: RegionView = main.region_view
		f.store_line("%.1f,%.2f,%.2f,%.2f,%d,%d,%.2f,%.2f,%d,%d,%.0f,%.2f,%s" % [(now - began) / 1000.0, (now - last) / 1000.0,
			RenderingServer.viewport_get_measured_render_time_cpu(vp), RenderingServer.viewport_get_measured_render_time_gpu(vp),
			main.journey.mode, main.journey.at, main.journey.t, main.rig.dist * float(main.state["params"]["radius_km"]),
			rv._in_flight.size() + rv._completed.size(), rv.tile_builds, Performance.get_monitor(Performance.RENDER_VIDEO_MEM_USED) / 1048576.0,
			Performance.get_monitor(Performance.TIME_PROCESS) * 1000.0, _pipelines()])
		last = now
	f.close()


# How many pipelines the renderer has built so far: canvas/mesh/surface/draw/specialization. Those of
# "draw" were not ready when they were wanted, and held up the frame.
func _pipelines() -> String:
	var n := PackedStringArray()
	for kind in [Performance.PIPELINE_COMPILATIONS_CANVAS, Performance.PIPELINE_COMPILATIONS_MESH, Performance.PIPELINE_COMPILATIONS_SURFACE,
			Performance.PIPELINE_COMPILATIONS_DRAW, Performance.PIPELINE_COMPILATIONS_SPECIALIZATION]:
		n.append(str(int(Performance.get_monitor(kind))))
	return "/".join(n)


func _probe(at: Array) -> void:
	var size: Vector2 = main.get_viewport().get_visible_rect().size
	var d: Vector3 = main.pick(Vector2(at[0], at[1]) * size)
	if d == Vector3.ZERO:
		print("note probe: nothing there")
		return
	print("note probe %.2f %.2f: %.2f N %.2f E ground %.0f m " % [at[0], at[1], rad_to_deg(asin(d.y)), rad_to_deg(atan2(-d.z, d.x)),
		main.sim.ground_height_m(d)], main.sim.cell_info(main.sim.cell_at(d)), main.sim.water_at(d))


func _map() -> void:
	var head := "      "
	for lo in range(-180, 180, 20):
		head += "%-5d" % lo
	print(head)
	for la in range(85, -90, -5):
		var dirs := PackedVector3Array()
		for lo in range(-180, 180, 4):
			dirs.append(dir_of([la, lo]))
		var row := "%4d  " % la
		for h in main.sim.map_samples(dirs).get("height_m", PackedFloat32Array()):
			row += "~" if h < -3000.0 else ("-" if h < 0.0 else ("." if h < 300.0 else ("o" if h < 1000.0 else ("O" if h < 2500.0 else "A"))))
		print(row)


func _note(s: Dictionary) -> void:
	var st: Dictionary = main.state
	var line := "note %s | years %.0f T %.2f C sea %.0f m" % [s["note"], st["time_years"],
		st.get("climate", {}).get("annual_mean_temperature_c", 0.0), st["params"]["ocean_level_m"]]
	var sh: Dictionary = st.get("shaping", {})
	line += " | rivers %s lakes %s volcanoes %s/%s scars %s dust %.2f | undo '%s'" % [sh.get("rivers", "-"), sh.get("lakes", "-"),
		sh.get("volcanoes_active", 0), sh.get("volcanoes", 0), sh.get("scars", 0), sh.get("dust_wm2", 0.0), sh.get("undo", {}).get("text", "")]
	if s.has("read"):
		var at := dir_of(s["read"])
		var c: Dictionary = main.sim.cell_info(main.sim.cell_at(at))
		line += " | ground %.1f m cell %.1f T %.2f rain %.0f %s" % [main.sim.ground_height_m(at), c.get("elevation_m", 0.0),
			c.get("annual_temperature_c", 0.0), c.get("annual_precipitation_mm", 0.0), c.get("biome_name", "")]
		var w: Dictionary = main.sim.water_at(at)
		w.erase("way")
		line += " water " + JSON.stringify(w)
		if main.locked():
			line += " | people at %s | ground %s" % [main.state["species"]["direction"], JSON.stringify(main.sim.ground_at(at))]
	print(line)
