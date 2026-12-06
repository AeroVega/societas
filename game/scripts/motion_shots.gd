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


# Voice cards come and go; views compared before and after are taken without them.
func _quiet() -> void:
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
	hud.tip_frozen = false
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
		main.set_speed(0)
		main.set_paused(false)
		for f in 3:
			await tree.create_timer(0.7).timeout
			await _shot("route_busy_moving_%d" % (f + 1), 2)
		main.set_paused(true)
