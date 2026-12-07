# Sprint 7 captures (--peoples-shots=<dir>): peoples that geography sets
# apart, on the default planet. Commits the world, skips the film, calls the
# first harvest's rain, then lets centuries pass at the top speed until
# peoples have parted and met; captures them and the land between, a route,
# the chronicles close up and in their panel, a river before and after it is
# moved, and a raid's aftermath. Prints the record and the voices.
extends RefCounted

var main: Node
var tree: SceneTree
var dir := ""


func _shot(name: String, frames := 14) -> void:
	for i in frames:
		await tree.process_frame
	await RenderingServer.frame_post_draw
	var path := dir.path_join(name + ".png")
	main.get_viewport().get_texture().get_image().save_png(path)
	print("saved ", path)


func _wait_for(cond: Callable, seconds := 60.0) -> bool:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		await tree.process_frame
		if cond.call():
			return true
	return false


func _years() -> float:
	return main.state["time_years"] - main.state["species"]["emerged_years"]


# Runs at the top speed, carrying on through any stop, until `cond` holds.
func _run_until(cond: Callable, seconds: float) -> bool:
	main.set_speed(main.part2_speed(30.0))
	main.set_paused(false)
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	var note := 0
	while Time.get_ticks_msec() < end:
		await tree.process_frame
		if cond.call():
			main.set_paused(true)
			return true
		if main.state.get("paused", false):
			main.set_paused(false)
		if Time.get_ticks_msec() > note:
			note = Time.get_ticks_msec() + 5000
			var so: Dictionary = main.state["society"]
			print("  year %d: %d people in %d places, %d peoples, %d contacts, %d marks, %d stories, mana %d" % [
				int(_years()) + 1, int(so["population"]), so["groups"].size(), so["peoples"].size(), so["contacts"].size(),
				so["marks"].size(), so["myths"].size(), int(so["mana"])])
	main.set_paused(true)
	return false


func _look(target: Vector3, dist: float, heading_deg := 20.0, tilt_deg := 48.0) -> void:
	if not main.region_view.active:
		main.region_view.enter(false)
	main.region_view.target = target.normalized()
	main.region_view.heading = deg_to_rad(heading_deg)
	main.region_view.tilt = deg_to_rad(tilt_deg)
	main.region_view._target_dist = dist
	await tree.create_timer(1.8).timeout


func _print_record() -> void:
	var emerged: float = main.state["species"]["emerged_years"]
	for e in main.sim.get_record():
		if int(e["kind"]) in [3, 5]:
			continue  # problems and mana: many, and told elsewhere
		print("record y%d %s | %s | why: %s | did: %s | next: %s" % [int(float(e["years"]) - emerged) + 1,
			e["title"], e["text"], e["cause"], e["effect"], e["next"]])


func _contact(state_wanted: int) -> Dictionary:
	for c in main.state["society"]["contacts"]:
		if c.get("current", true) and int(c["state"]) == state_wanted and (c["path"] as PackedVector3Array).size() >= 2:
			return c
	return {}


func _people(id: int) -> Dictionary:
	for p in main.state["society"]["peoples"]:
		if int(p["id"]) == id:
			return p
	return {}


func run(main_node: Node, out_dir: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	Game.set_setting("attention", 0)
	main.set_paused(true)
	main.commit_panel.open()
	await tree.create_timer(0.3).timeout
	main.commit_panel._confirm()
	await _wait_for(func(): return main.film.playing, 60.0)
	main.film.skip()
	await tree.create_timer(RegionView.BLEND_S + 0.5).timeout
	main.film._finish()
	await tree.create_timer(0.3).timeout
	main.name_dialog._edit.text = "Hearthfolk"
	main.name_dialog._confirm()
	await tree.create_timer(0.5).timeout
	main.sim.rain(main.state["species"]["plain_direction"])
	# Centuries pass: the people spread, part and meet.
	var t0 := Time.get_ticks_msec()
	var parted := await _run_until(func(): return main.state["society"]["peoples"].size() >= 3 and main.state["society"]["contacts"].size() >= 2, 120.0)
	print("peoples parted: %s, year %d, after %.0f s" % [str(parted), int(_years()) + 1, (Time.get_ticks_msec() - t0) / 1000.0])
	var so: Dictionary = main.state["society"]
	for p in so["peoples"]:
		print("people %s: %s, %d people in %d places; %s; salt %s/%s; apart by %s" % [p["name"], p["way_name"], int(p["population"]),
			int(p["groups"]), p["food"], str(p["salt"]), str(p["salt_traded"]), p["barrier"]])
	# Two peoples and the land between: the first people and the second.
	if so["peoples"].size() >= 2:
		var a: Vector3 = so["peoples"][0]["heart"]
		var b: Vector3 = so["peoples"][1]["heart"]
		var mid := a.slerp(b, 0.5)
		var span: float = a.angle_to(b)
		await _look(mid, clampf(span * 1.6, 0.05, 0.16), 10.0, 55.0)
		await _shot("peoples_apart")
		main.ui.visible = false
		await _shot("peoples_apart_land")
		main.ui.visible = true
	# A route between peoples that trade (or simply meet).
	var c := _contact(1)
	if c.is_empty():
		c = _contact(0)
	if not c.is_empty():
		var path: PackedVector3Array = c["path"]
		var mid: Vector3 = path[path.size() / 2]
		await _look(mid, 0.045, 35.0, 52.0)
		await _shot("route")
	# The chronicles: close up where the latest voices speak, and the panel.
	main.set_speed(main.part2_speed(1.0))
	main.set_paused(false)
	await tree.create_timer(0.2).timeout
	main.set_paused(true)
	var voices: Array = main.sim.get_voices()
	if not voices.is_empty():
		var v: Dictionary = voices[-1]
		await _look(v["direction"], 0.03, 25.0, 45.0)
		main.society_view._voice_seen = int(v["id"]) - 3
		main.set_speed(main.part2_speed(1.0))
		main.set_paused(false)
		await tree.create_timer(1.2).timeout
		main.set_paused(true)
		await _shot("chronicles_close")
		main.toggle_chronicles()
		await tree.create_timer(0.8).timeout
		await _shot("chronicles_panel")
		main.toggle_chronicles()
	for v in main.sim.get_voices():
		print("voice y%d %s%s, %s of %s at %s: \"%s\"%s" % [int(float(v["years"]) - main.state["species"]["emerged_years"]) + 1,
			"[wrong] " if v["misleading"] else "", v["speaker"], v["role"], v["people_name"], v["where"], v["text"],
			(" | truth: " + String(v["truth"])) if v["misleading"] else ""])
	# A river, before and after it is moved: beside the first people's biggest place if one is near.
	var heart: Vector3 = so["peoples"][0]["heart"]
	var r: Dictionary = main.sim.get_rivers()
	var from: PackedVector3Array = r.get("from", PackedVector3Array())
	var flow: PackedFloat32Array = r.get("flow_km3", PackedFloat32Array())
	var order: Array = []
	for i in from.size():
		if flow[i] >= float(SimCore.society_rules()["river"]["min_flow_km3"]):
			order.append([from[i].angle_to(heart), i])
	order.sort()
	var chosen := Vector3.ZERO
	main.weather_tool = main.RIVER_TOOL
	for o in order.slice(0, 40):
		var p: Vector3 = from[o[1]]
		var east := Vector3.UP.cross(p).normalized()
		for k in 6:
			var target := (p + east.rotated(p, k * TAU / 6.0) * 55.0 / 6371.0).normalized()
			main.set_tool_target(target)
			await _wait_for(func(): return main.state.get("river_preview", {}).get("armed", false), 3.0)
			await tree.process_frame
			await tree.process_frame
			var rp: Dictionary = main.state["river_preview"]
			if rp.get("valid", false) and (rp.get("effects", []) as Array).size() > 0:
				chosen = target
				break
		if chosen != Vector3.ZERO:
			break
	if chosen != Vector3.ZERO:
		var rp: Dictionary = main.state["river_preview"]
		print("river plan: ", rp["summary"])
		main.weather_tool = -1
		main.set_tool_target(Vector3.ZERO)
		await _look(rp["from"], 0.035, 15.0, 55.0)
		await _shot("river_before")
		main.weather_tool = main.RIVER_TOOL
		main.set_tool_target(chosen)
		await tree.create_timer(1.0).timeout
		await _shot("river_preview")
		print("river preview drawn: %s, new course %d cells, old bed %d cells" % [str(main.society_view._preview_lines.mesh != null),
			(main.state["river_preview"].get("new_course", PackedVector3Array()) as PackedVector3Array).size(),
			(main.state["river_preview"].get("old_course", PackedVector3Array()) as PackedVector3Array).size()])
		print("mana before moving: ", main.state["society"]["mana"])
		main.sim.move_river(chosen)
		main.weather_tool = -1
		main.set_tool_target(Vector3.ZERO)
		await _wait_for(func(): return main.state["society"]["river_moves"].size() > 0, 10.0)
		main.set_speed(main.part2_speed(1.0))
		main.set_paused(false)
		await tree.create_timer(1.5).timeout
		main.set_paused(true)
		await _shot("river_after")
		# Decades later: what came of it.
		var moved_at := _years()
		await _run_until(func(): return _years() > moved_at + 60.0, 30.0)
		await _look(rp["from"], 0.05, 15.0, 55.0)
		await _shot("river_later")
	else:
		main.weather_tool = -1
		print("no river could be moved near the first people")
	# A raid's aftermath.
	var raided := await _run_until(func(): return main.state["society"]["marks"].size() > 0, 150.0)
	if raided:
		var m: Dictionary = main.state["society"]["marks"][0]
		await _look(m["direction"], 0.03, 30.0, 50.0)
		await _shot("raid_aftermath")
		main.toggle_history()
		await tree.create_timer(0.8).timeout
		await _shot("record_raid")
		main.toggle_history()
	else:
		print("no raid came in time")
	# From orbit, the peoples on their continent.
	main.toggle_region_view()
	var home: Vector3 = main.state["species"]["direction"]
	main.rig.set_view(atan2(home.x, home.z), asin(home.y) + 0.05, 1.7)
	await tree.create_timer(1.2).timeout
	await _shot("peoples_from_orbit")
	_print_record()
	print("peoples shots done, year %d" % (int(_years()) + 1))
