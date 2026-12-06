# Sprint 5 captures (--part2-shots=<dir>): the way from the built world to
# the first tool users, on the default planet, as a set of screenshots: the
# commit with its lock list, each beat of the eon film, naming, the homeland
# close up, a paid rain over the dry plain, and the history. Also prints the
# history's numbers, for the report.
extends RefCounted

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


# A rough frame-time reading (vsync off for it): mean and worst over 3 s.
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


func run(main_node: Node, out_dir: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	main.set_speed(9)
	main.set_paused(false)
	# A little geological time first, so the world has a climate of its own.
	await _wait_for(func(): return main.state.get("time_years", 0.0) > 3e6, 60.0)
	main.set_paused(true)
	main.rig.set_view(deg_to_rad(20.0), deg_to_rad(15.0), 3.2)
	await _shot("p1_world_before")
	main.commit_panel.open()
	await _shot("commit_panel", 20)
	var t0 := Time.get_ticks_msec()
	main.commit_panel._confirm()
	await _wait_for(func(): return main.film.playing, 60.0)
	print("commit took ", Time.get_ticks_msec() - t0, " ms to reach the film")
	var eon: Dictionary = main.state["eon"]
	for m in eon["milestones"]:
		print("milestone ", m["title"], " at ", m["years"] / 1e6, " Myr: ", m["where"], " | ", m["cause"])
	for s in main.state["species"]["circumstances"]:
		print("circumstance ", s["title"], (" (your choice)" if s["your_choice"] else ""), ": ", s["text"])
	print("plain: ", main.state["species"]["plain_where"], ", ", main.state["species"]["plain_rain_mm"], " of ",
		main.state["species"]["grain_need_mm"])
	# Each beat, near its end, paused.
	await _measure("eon film")
	var names := ["film_1_world", "film_2_first_life", "film_3_oxygen", "film_4_ashore", "film_5_tool_users"]
	var at := [6.0, 8.0, 11.0, 13.0, 7.0]
	for b in 5:
		main.film.t = float(main.film._starts[b]) + at[b]
		main.film.paused = false
		await tree.process_frame
		main.film.paused = true
		await tree.create_timer(0.5).timeout
		await _shot(names[b])
	# Mid-spread of life ashore, for the frames between.
	for k in 3:
		main.film.t = float(main.film._starts[3]) + 4.0 + 3.0 * k
		main.film.paused = false
		await tree.process_frame
		main.film.paused = true
		await tree.create_timer(0.3).timeout
		await _shot("film_ashore_%d" % (k + 1))
	main.film.skip()
	await tree.create_timer(RegionView.BLEND_S + 0.5).timeout
	await _shot("film_end_homeland")
	main.film._finish()
	await tree.create_timer(0.5).timeout
	await _shot("naming", 20)
	main.name_dialog._confirm()
	await tree.create_timer(0.8).timeout
	await _shot("homeland_part2_panel")
	main.ui.visible = false
	main.region_view.heading = deg_to_rad(40.0)
	main.region_view.tilt = deg_to_rad(28.0)
	main.region_view._target_dist = 0.05
	await tree.create_timer(1.0).timeout
	await _shot("homeland_close")
	await _measure("homeland view")
	# A paid rain over the dry plain: its clouds, its rain, its wet ground.
	var plain: Vector3 = main.state["species"]["plain_direction"]
	main.region_view.target = plain
	main.region_view._target_dist = 0.09
	Game.set_setting("attention", 0)
	main.sim.rain(plain)
	main.set_speed(main.part2_speed(0.25))
	main.set_paused(false)
	await _wait_for(func(): return main.state["society"]["events"].size() > 0 and main.state["society"]["events"][0]["clouds"] > 0.9, 30.0)
	await tree.create_timer(1.5).timeout
	await _shot("rain_clouds_homeland")
	await _measure("homeland view under rain, time running")
	main.ui.visible = true
	main.toggle_region_view()
	main.rig.set_view(atan2(plain.x, plain.z), asin(plain.y) + 0.15, 1.9)
	await tree.create_timer(0.6).timeout
	await _shot("rain_from_orbit")
	main.set_speed(main.part2_speed(1.0))
	await _wait_for(func(): return main.state["society"]["first_harvest_years"] > 0.0, 60.0)
	main.set_paused(true)
	await tree.create_timer(0.5).timeout
	await _shot("first_harvest")
	main.toggle_history()
	await tree.create_timer(0.8).timeout
	await _shot("history")
	main.toggle_history()
	main.ui.visible = false
	main.rig.set_view(deg_to_rad(20.0), deg_to_rad(15.0), 3.2)
	await tree.create_timer(0.6).timeout
	await _shot("p2_world_after")
	print("part2 shots done")
