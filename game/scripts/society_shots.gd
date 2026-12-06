# Sprint 6 captures (--society-shots=<dir>): the first society loop on the
# default planet. Commits the world, skips the film, lets the people live,
# and when the first warning stops time captures the crisis building; then
# from the same moment (a save) once answered with the weather and once
# ignored. Prints the record and the frame times, for the report.
extends RefCounted

const COMPARE_YEARS := 0.6  # when the answered and ignored branches are compared

var main: Node
var tree: SceneTree
var dir := ""


func _shot(name: String, frames := 12) -> void:
	for i in frames:
		await tree.process_frame
	await RenderingServer.frame_post_draw
	var path := dir.path_join(name + ".png")
	main.get_viewport().get_texture().get_image().save_png(path)
	print("saved ", path)


func _measure(what: String) -> void:
	var vsync := DisplayServer.window_get_vsync_mode()
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	await tree.create_timer(0.5).timeout
	var worst := 0.0
	var total := 0.0
	var n := 0
	var end := Time.get_ticks_msec() + 3000
	var last := Time.get_ticks_usec()
	while Time.get_ticks_msec() < end:
		await tree.process_frame
		var now := Time.get_ticks_usec()
		var ms := (now - last) / 1000.0
		last = now
		total += ms
		worst = maxf(worst, ms)
		n += 1
	DisplayServer.window_set_vsync_mode(vsync)
	print("frame time in the %s: mean %.2f ms (%.0f fps), worst %.2f ms over %d frames" % [what, total / n, 1000.0 * n / total, worst, n])


func _wait_for(cond: Callable, seconds := 60.0) -> bool:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		await tree.process_frame
		if cond.call():
			return true
	return false


func _open_problem() -> Dictionary:
	for p in main.state.get("society", {}).get("problems", []):
		if int(p["stage"]) == 1 or int(p["stage"]) == 2:
			return p
	return {}


func _look_at(p: Dictionary) -> void:
	main.show_problem(p["direction"])
	main.region_view.heading = deg_to_rad(25.0)
	main.region_view.tilt = deg_to_rad(40.0)
	main.region_view._target_dist = 0.035


func _print_record(tag: String) -> void:
	var emerged: float = main.state["species"]["emerged_years"]
	for e in main.sim.get_record():
		print("%s record y%d %s | %s | why: %s | did: %s | next: %s" % [tag, int(float(e["years"]) - emerged) + 1,
			e["title"], e["text"], e["cause"], e["effect"], e["next"]])


func run(main_node: Node, out_dir: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	Game.set_setting("attention", 2)
	main.set_speed(9)
	main.set_paused(false)
	await _wait_for(func(): return main.state.get("time_years", 0.0) > 3e6, 60.0)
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
	var groups: Array = main.state["society"]["groups"]
	print("start: ", groups.size(), " bands, ", main.state["society"]["population"], " people; plain ",
		main.state["species"]["plain_where"])
	await _shot("p2_start")
	# The player calls rain over the dry plain: the first harvest.
	var plain: Vector3 = main.state["species"]["plain_direction"]
	main.sim.rain(plain)
	main.set_speed(main.part2_speed(1.0))
	main.set_paused(false)
	await _measure("homeland view, a year a second")
	# Let them live until the first warning stops time.
	var start_ms := Time.get_ticks_msec()
	main.set_speed(main.part2_speed(1.0))
	# Other stops (the first harvest, mana) are read and passed, as a player would.
	var deadline := Time.get_ticks_msec() + 300000
	var next_note := 0
	while Time.get_ticks_msec() < deadline:
		await tree.process_frame
		if Time.get_ticks_msec() > next_note:
			next_note = Time.get_ticks_msec() + 5000
			print("  t=%.1f years, paused %s, speed %d, tick %.1f ms, publish %.1f ms, interrupt %s" % [
				main.state["time_years"] - main.state["species"]["emerged_years"], str(main.state.get("paused", false)),
				main.state.get("speed_index", -1), main.state.get("timings", {}).get("tick_ms", 0.0),
				main.state.get("timings", {}).get("publish_ms", 0.0), main.state["society"]["interrupt"].get("text", "")])
		if main.state.get("paused", false):
			if not _open_problem().is_empty():
				break
			await tree.create_timer(0.3).timeout
			main.set_paused(false)
	var p := _open_problem()
	var years: float = main.state["time_years"] - main.state["species"]["emerged_years"]
	print("first warning after %.1f s at a year a second (year %d): %s" % [(Time.get_ticks_msec() - start_ms) / 1000.0, int(years) + 1, str(p)])
	if p.is_empty():
		print("no warning came")
		_print_record("none")
		return
	_look_at(p)
	await tree.create_timer(1.5).timeout
	await _shot("crisis_building")
	main.ui.visible = false
	await _shot("crisis_building_land")
	main.ui.visible = true
	# Keep this moment.
	var moment: PackedByteArray = main.sim.save_bytes()
	# Answered: the tool the advice names, aimed where it says.
	var tool := 1 if int(p["kind"]) == 1 or int(p["kind"]) == 2 else 0
	var mana: float = main.state["society"]["mana"]
	print("mana at the warning: ", mana)
	main.set_tool(tool)
	main.set_tool_target(p["target"])
	await _wait_for(func(): return main.state.get("preview", {}).get("valid", false) and main.state["preview"]["tool"] == tool, 10.0)
	await tree.create_timer(0.5).timeout
	print("preview: ", main.tool_preview_text())
	await _shot("crisis_preview")
	var casts := 0
	while casts < 2 and float(main.state["society"]["mana"]) >= float(SimCore.society_rules()["tools"][tool]["cost"]):
		if tool == 0:
			main.sim.rain(p["target"])
		else:
			main.sim.clear_skies(p["target"])
		casts += 1
		await tree.create_timer(0.3).timeout
	main.set_tool(-1)
	main.set_tool_target(Vector3.ZERO)
	Game.set_setting("attention", 0)
	main.set_paused(false)
	# Both branches are captured at the same moment after the warning: once
	# the harvest it warned of is in.
	await _wait_for(func(): return main.state["time_years"] - main.state["species"]["emerged_years"] > years + COMPARE_YEARS, 30.0)
	main.set_paused(true)
	_look_at(p)
	await tree.create_timer(1.5).timeout
	await _shot("crisis_answered")
	main.toggle_history()
	await tree.create_timer(0.8).timeout
	await _shot("record_answered")
	main.toggle_history()
	_print_record("answered")
	# Ignored: the same moment, left alone.
	main.sim.load_bytes(moment)
	main._attention_sent = -1  # the save keeps its own attention: send ours again
	await _wait_for(func(): return not main.state.get("busy", true) and main.state.get("locked", false), 30.0)
	await tree.create_timer(0.5).timeout
	main.set_paused(false)
	await _wait_for(func(): return main.state["time_years"] - main.state["species"]["emerged_years"] > years + COMPARE_YEARS, 30.0)
	main.set_paused(true)
	_look_at(p)
	await tree.create_timer(1.5).timeout
	await _shot("crisis_ignored")
	main.ui.visible = false
	await _shot("crisis_ignored_land")
	main.ui.visible = true
	main.toggle_history()
	await tree.create_timer(0.8).timeout
	await _shot("record_ignored")
	main.toggle_history()
	_print_record("ignored")
	# Later: a fuller people, from orbit and close up, at speed.
	main.set_speed(main.part2_speed(30.0))
	main.set_paused(false)
	await _wait_for(func(): return main.state["time_years"] - main.state["species"]["emerged_years"] > years + 250.0, 60.0)
	main.set_paused(true)
	main.region_view.heading = deg_to_rad(-30.0)
	main.region_view.tilt = deg_to_rad(52.0)
	main.region_view._target_dist = 0.11
	main.region_view.target = main.state["species"]["direction"]
	await tree.create_timer(1.5).timeout
	await _shot("people_later")
	main.set_paused(false)
	await _measure("homeland view, 30 years a second")
	main.set_paused(true)
	main.toggle_region_view()
	var home: Vector3 = main.state["species"]["direction"]
	main.rig.set_view(atan2(home.x, home.z), asin(home.y) + 0.1, 1.8)
	await tree.create_timer(1.0).timeout
	await _shot("people_from_orbit")
	print("society shots done")
