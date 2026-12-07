# Sprint 9 captures (--motion-shots=<dir> --save=<path> [--stage=<name>]):
# peoples in motion. Opens a Part 2 save paused and takes the same views
# every time, so a before and an after compare at the same viewport and
# game state.
#   --stage=interface   the regional, close-up and planet views with the
#                       interface, and the regional view without it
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


func _year() -> int:
	return int(floor(main.state["time_years"] - main.state["species"]["emerged_years"])) + 1


func _look(target: Vector3, dist: float, heading_deg := 0.0, tilt_deg := 50.0) -> void:
	if not main.region_view.active:
		main.region_view.enter(false)
	main.region_view.target = target.normalized()
	main.region_view.heading = deg_to_rad(heading_deg)
	main.region_view.tilt = deg_to_rad(tilt_deg)
	main.region_view._target_dist = dist
	await tree.create_timer(1.8).timeout


# Voice cards come and go; views compared before and after are taken without
# them, and without whatever the window's real pointer happens to be over.
func _quiet() -> void:
	main.ui.part2.tip_frozen = true
	main.ui.part2._set_tip({})
	var sv = main.society_view
	for v in sv._voice_labels:
		(v["label"] as Node).queue_free()
	sv._voice_labels.clear()
	var voices: Array = main.sim.get_voices()
	if not voices.is_empty():
		sv._voice_seen = int(voices[-1]["id"])


func load_save(save_path: String) -> bool:
	if not FileAccess.file_exists(save_path):
		print("motion shots: no save at ", save_path)
		return false
	main.sim.load_bytes(FileAccess.get_file_as_bytes(save_path))
	main.set_paused(true)
	main._forget_life()
	await _wait_for(func(): return not main.state.get("busy", true) and main.state.get("locked", false), 60.0)
	main.set_paused(true)
	await tree.create_timer(1.0).timeout
	print("motion shots: loaded year %d" % _year())
	return true


func run(main_node: Node, out_dir: String, save_path: String, stage: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	if not await load_save(save_path):
		return
	if stage == "interface" or stage == "":
		await _interface()
	if stage == "borders":
		await _borders()
	if stage == "trace":
		await _trace()
	if stage == "split":
		await _split()
	if stage == "war":
		await _war()
	print("motion shots done, year %d" % _year())


# Phase 1: the same Part 2 state in three views, with and without the interface.
func _interface() -> void:
	var home: Vector3 = main.region_view.center
	await _look(home, 0.12, 0.0, 55.0)
	_quiet()
	await _shot("interface_regional")
	main.ui.visible = false
	await _shot("interface_regional_land")
	main.ui.visible = true
	await _look(home, 0.035, 0.0, 52.0)
	_quiet()
	await _shot("interface_close")
	# On demand: a people's card pinned, what the pointer says over a village,
	# a tool armed over the land, and a pin where time stopped.
	await _look(home, 0.06, 0.0, 52.0)
	_quiet()
	var hud: Part2Hud = main.ui.part2
	var peoples: Array = main.state["society"]["peoples"]
	if peoples.size() > 1:
		hud.pin_people(int(peoples[1]["id"]))
	var cam: Camera3D = main.get_viewport().get_camera_3d()
	var at := Vector2(-1, -1)
	var sv = main.society_view
	for i in sv._settle_points.size():
		var p: Vector2 = sv._screen_point(cam, sv._settle_points[i])
		var screen: Vector2 = main.get_viewport().get_visible_rect().size
		if p.x > screen.x * 0.45 and p.x < screen.x * 0.7 and p.y > screen.y * 0.35 and p.y < screen.y * 0.7:
			at = p
			break
	if at.x >= 0.0:
		hud.show_tip_at(at)
	await _shot("interface_on_demand")
	hud.pin_people(-1)
	# A stop: what the player sees when time stops for hunger somewhere.
	var groups: Array = main.state["society"]["groups"]
	if not groups.is_empty():
		var g: Dictionary = groups[mini(5, groups.size() - 1)]
		main.ui.on_interrupt({"kind": 1, "paused": true, "has_place": true, "direction": g["direction"],
			"text": "A dry year at %s: the harvest failed and their stores run out before the next." % g["place"]})
		await tree.create_timer(2.2).timeout
		await _shot("interface_stopped")
		main.society_view.clear_pins()
		main.ui.hide_interrupt()
	# A tool armed: rain over a village.
	if not groups.is_empty():
		main.set_tool(0)
		main.set_tool_target(groups[mini(8, groups.size() - 1)]["direction"])
		await _wait_for(func(): return main.state.get("preview", {}).get("valid", false), 5.0)
		await tree.create_timer(0.6).timeout
		main.ui.part2.update(main.state, true)
		await _shot("interface_tool")
		main.set_tool(-1)
		main.set_tool_target(Vector3.ZERO)
	main.toggle_region_view()
	await tree.create_timer(2.0).timeout
	await _shot("interface_planet")


# Phase 2: who uses which land (one people's, shared, no one's), and routes
# busy and quiet, running and still.
func _borders() -> void:
	var so: Dictionary = main.state["society"]
	var names := {}
	for p in so["peoples"]:
		names[int(p["id"])] = String(p["name"])
	var trading: Array = []
	for c in so["contacts"]:
		print("  route %s - %s: state %d, current %s, traffic %.0f, salt %s, step %d" % [names.get(int(c["a"]), "?"), names.get(int(c["b"]), "?"),
			int(c["state"]), str(c["current"]), float(c.get("traffic", 0.0)), str(c["salt_ab"] or c["salt_ba"]), SocietyView.traffic_step(c)])
		if c["current"] and int(c["state"]) == 1:
			trading.append(c)
	var lu: Dictionary = so["land_use"]
	var mixed := 0
	for o in lu["other"]:
		mixed += 1 if int(o) >= 0 else 0
	print("  land used: %d cells, %d of them shared" % [lu["cells"].size(), mixed])
	var home: Vector3 = main.region_view.center
	await _look(home, 0.13, 0.0, 60.0)
	_quiet()
	await _shot("borders_regional")
	main.ui.visible = false
	await _shot("borders_regional_land")
	main.ui.visible = true
	# The busiest and the quietest trading route at the same moment (the
	# save's), paused: their breadth and dots; then the busy one running.
	trading.sort_custom(func(a, b): return SocietyView.traffic_step(a) > SocietyView.traffic_step(b))
	for i in mini(2, trading.size()):
		var c: Dictionary = trading[0 if i == 0 else trading.size() - 1]
		var path: PackedVector3Array = c["path"]
		var mid: Vector3 = path[path.size() / 2]
		await _look(mid, 0.075, 0.0, 58.0)
		_quiet()
		var tag := "busy" if i == 0 else "quiet"
		print("  %s route: %s - %s, traffic %.0f, dots %d" % [tag, names.get(int(c["a"]), "?"), names.get(int(c["b"]), "?"),
			float(c.get("traffic", 0.0)), SocietyView.traffic_step(c)])
		await _shot("route_%s" % tag)
	if not trading.is_empty():
		var path: PackedVector3Array = trading[0]["path"]
		await _look(path[path.size() / 2], 0.075, 0.0, 58.0)
		main.set_speed(main.part2_speed(0.25))
		main.set_paused(false)
		for f in 3:
			await tree.create_timer(0.7).timeout
			await _shot("route_busy_moving_%d" % (f + 1), 2)
		main.set_paused(true)


# Runs at `speed` until `cond` holds or `seconds` pass, carrying on through
# any stop except the ones in `stop_kinds` (the interrupt's kind), where it
# returns with time stopped.
func _run_until(cond: Callable, seconds: float, speed: int, stop_kinds := []) -> bool:
	main.set_speed(main.part2_speed([0.25, 1.0, 3.0, 10.0, 30.0][speed]))  # sprint 9's speed numbers: a season to 30 years a second
	main.set_paused(false)
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		await tree.process_frame
		if cond.call():
			main.set_paused(true)
			await tree.create_timer(0.3).timeout
			return true
		if main.state.get("paused", false):
			var kind := int(main.state["society"]["interrupt"].get("kind", -1))
			if kind in stop_kinds:
				return true
			main.set_paused(false)
	main.set_paused(true)
	return false


func _find_badge(list_name: String) -> Vector2:
	var sv = main.society_view
	for d in sv.get(list_name):
		var b: Control = d["badge"]
		if b.visible:
			return b.position + b.size * 0.5
	return Vector2(-1, -1)


func _record_titles(prefix: String) -> Array:
	var out: Array = []
	for e in main.sim.get_record():
		if String(e["title"]).begins_with(prefix):
			out.append(e)
	return out


# Phase 3: a village drifting apart (year 100), then a people of their own.
func _split() -> void:
	var drifting: Dictionary = {}
	for g in main.state["society"]["groups"]:
		if float(g.get("apart_since", -1.0)) >= 0.0 and float(g.get("diverged_since", -1.0)) >= 0.0:
			drifting = g
	if drifting.is_empty():
		print("  no village drifting apart in this save")
		return
	print("  drifting: %s, apart since %.0f, living differently since %.0f, divergence %d" % [drifting["place"],
		float(drifting["apart_since"]) - main.state["species"]["emerged_years"], float(drifting["diverged_since"]) - main.state["species"]["emerged_years"],
		int(drifting["divergence"])])
	var home: Vector3 = main.region_view.center
	var at: Vector3 = (drifting["direction"] as Vector3).slerp(home, 0.35)
	await _look(at, 0.10, 0.0, 58.0)
	_quiet()
	await _shot("split_1_drifting")
	var badge := _find_badge("_drift")
	if badge.x >= 0.0:
		main.ui.part2.show_tip_at(badge)
		await _shot("split_2_drifting_why")
		main.ui.part2._set_tip({})
	var parted := await _run_until(func(): return main.state["society"]["peoples"].size() > 1, 90.0, 2)
	print("  parted: %s, year %d" % [str(parted), _year()])
	await _look(at, 0.10, 0.0, 58.0)
	_quiet()
	await _shot("split_3_a_people_of_their_own")
	for e in _record_titles("Drifting apart") + _record_titles("A people of their own"):
		print("  record: %s | %s | %s" % [e["title"], e["cause"], e["effect"]])
	var people := _record_titles("A people of their own")
	if not people.is_empty():
		main.show_record_chain(int(people[0]["id"]))
		await tree.create_timer(1.0).timeout
		await _shot("split_4_the_record")
		main.toggle_history()


# Phase 4: the year-510 save; the war that begins at 518 and ends at 526.
func _war() -> void:
	var c0: Dictionary = {}
	for c in main.state["society"]["contacts"]:
		c0 = c
	var path: PackedVector3Array = c0.get("path", PackedVector3Array())
	var front: Vector3 = path[path.size() / 2] if path.size() > 0 else main.region_view.center
	await _look(front, 0.10, 0.0, 58.0)
	_quiet()
	await _shot("war_1_before")
	var began := await _run_until(func(): return _war_on(), 120.0, 1, [11])
	print("  war began: %s, year %d" % [str(began), _year()])
	await tree.create_timer(2.2).timeout  # the view glides to it
	await _shot("war_2_onset")
	var c := _war_contact()
	if not c.is_empty():
		await _look(c["war_place"], 0.10, 0.0, 58.0)
	if main.ui.part2._notice:
		main.ui.part2._notice.visible = false
	_quiet()
	await _shot("war_3_the_shared_land")
	# It goes on: a few years in, the pointer on its mark.
	await _run_until(func(): return _war_on() and int(_war_contact().get("war_seasons", 0)) >= 14, 60.0, 1)
	c = _war_contact()
	if not c.is_empty():
		await _look(c["war_place"], 0.10, 0.0, 58.0)
		_quiet()
		await _shot("war_4_years_in")
		var badge := _find_badge("_war_badges")
		if badge.x >= 0.0:
			main.ui.part2.show_tip_at(badge)
			await _shot("war_5_years_in_why")
			main.ui.part2._set_tip({})
	# The motion of it: frames a second apart at a season a second.
	main.set_speed(main.part2_speed(0.25))
	main.set_paused(false)
	for f in 4:
		await tree.create_timer(1.0).timeout
		await _shot("war_motion_%d" % (f + 1), 2)
	var ended := await _run_until(func(): return not _war_on(), 120.0, 1, [12])
	print("  peace: %s, year %d" % [str(ended), _year()])
	await tree.create_timer(2.2).timeout
	await _shot("war_6_peace")
	for e in _record_titles("War:") + _record_titles("Peace:"):
		print("  record y%d: %s | %s | %s | %s" % [int(float(e["years"]) - main.state["species"]["emerged_years"]) + 1, e["title"], e["text"], e["cause"], e["effect"]])
	# A generation later: the route between them.
	await _run_until(func(): return _year() >= 560, 120.0, 3)
	for k in main.state["society"]["contacts"]:
		print("  route %d-%d: state %d, traffic %.0f, war %s" % [k["a"], k["b"], k["state"], float(k.get("traffic", 0.0)), str(k.get("war", false))])
	await _look(front, 0.10, 0.0, 58.0)
	_quiet()
	await _shot("war_7_a_generation_later")


func _war_contact() -> Dictionary:
	for c in main.state["society"]["contacts"]:
		if c.get("war", false):
			return c
	return {}


func _war_on() -> bool:
	return not _war_contact().is_empty()


# Sprint 8's trace, still there: an old village site, clicked, and its record.
func _trace() -> void:
	var site: Dictionary = {}
	for m in main.state["society"]["marks"]:
		if int(m["kind"]) == 2:
			site = m
	if site.is_empty():
		print("  no old village site in this save")
		return
	await _look(site["direction"], 0.035, 200.0, 52.0)
	_quiet()
	main.selected_cell = int(site["cell"])
	main.globe.set_selected(main.selected_cell)
	main.ui.show_inspector(true)
	main.ui.refresh_inspector()
	await tree.create_timer(0.8).timeout
	await _shot("trace_1_old_site")
	print("  the clue: ", site.get("clue", ""))
	main.ui.show_inspector(false)
	main.show_record_chain(int(site.get("record", -1)))
	await tree.create_timer(1.0).timeout
	await _shot("trace_2_traced_back")
