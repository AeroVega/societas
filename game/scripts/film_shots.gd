# The hard world's film captures (--film-shots=<dir> --world=<earth|winter|arid|volcanic|locked|genesis>):
# a contrasting world is built, committed with the eons' own pick for the start, and its film
# is captured at the end of each beat with the interface as the player sees it, then on its
# closing summary. Prints what the film dwells on (each beat's hardship, score, place and cause),
# its length, the dials and a frame-time reading while it plays. One world per launch (the commit
# locks it). The worlds are the sprint's contrasts: the default Earth-like world, a long-winter
# world (extreme tilt), an arid world (dry oceans), a volcanic world (six volcanic ages beside the
# land best for the people) and a tidally locked world.
extends RefCounted

const WORLDS := {
	"earth": {},
	"winter": {"tilt": "extreme"},
	"arid": {"oceans": "dry"},
	"volcanic": {},
	"locked": {"day_length": "locked"},
}

var main: Node
var tree: SceneTree
var dir := ""


func _shot(name: String, frames := 14) -> void:
	for i in frames:
		await tree.process_frame
	await RenderingServer.frame_post_draw
	main.get_viewport().get_texture().get_image().save_png(dir.path_join(name + ".png"))
	print("saved ", name)


func _wait_for(cond: Callable, seconds := 60.0) -> bool:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		await tree.process_frame
		if cond.call():
			return true
	return false


# Mean frame time and the 1% low over the seconds given, vsync off, with the film running.
func _measure(what: String, seconds: float) -> void:
	var vsync := DisplayServer.window_get_vsync_mode()
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	var times: Array = []
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	var last := Time.get_ticks_usec()
	while Time.get_ticks_msec() < end:
		await tree.process_frame
		var now := Time.get_ticks_usec()
		times.append((now - last) / 1000.0)
		last = now
	DisplayServer.window_set_vsync_mode(vsync)
	times.sort()
	var total := 0.0
	for ms in times:
		total += ms
	var worst: int = maxi(1, int(ceil(times.size() * 0.01)))
	var low := 0.0
	for i in worst:
		low += times[times.size() - 1 - i]
	low /= worst
	print("frame time in %s: mean %.2f ms (%.0f fps), 1%% low %.0f fps, worst %.2f ms over %d frames" % [
		what, total / times.size(), 1000.0 * times.size() / total, 1000.0 / low, times[times.size() - 1], times.size()])


func run(main_node: Node, out_dir: String, world: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	Game.set_setting("attention", 0)
	if world == "genesis":
		await _genesis()
		return
	if world == "glaciation":
		await _glaciation()
		return
	var presets: Dictionary = WORLDS.get(world, {})
	main.new_planet({"seed": 1, "start_mode": "seeded", "presets": presets})
	await tree.create_timer(2.0).timeout
	await _wait_for(func(): return main.state.get("has_planet", false) and not main.state.get("busy", false), 120.0)
	main.set_paused(true)
	await tree.create_timer(1.0).timeout
	if world == "volcanic":
		# A belt of volcanic ages around the land that grows the most.
		var at: Vector3 = main.state["hardships"]["readings"][8]["direction"]
		for k in 6:
			main.sim.act(2, at.rotated(Vector3.UP, deg_to_rad(20.0 * (k % 3 - 1))).rotated(at.cross(Vector3.UP).normalized(), deg_to_rad(20.0 * (k / 3 - 0.5))).normalized())
			await tree.create_timer(0.5).timeout
	await tree.create_timer(1.0).timeout
	# The way on is the picker; it opens on the eons' own suggestion and confirming commits.
	main.start_picker.open()
	await _wait_for(func(): return main.start_picker.is_open and not main.start_picker.reading.is_empty(), 90.0)
	main.start_picker._confirm()
	await _wait_for(func(): return main.film.playing, 120.0)
	var eon: Dictionary = main.state["eon"]
	var film: Dictionary = eon["film"]
	print("world ", world, ": Time ", film["time_years"] / 1e9, " bn years, film ", main.film.total, " s, ", main.film.beats.size(), " beats")
	for b in film["beats"]:
		print("  hardship beat: ", b["title"], " (", b["hardship"], ", score ", b["score"], ") at ", b["where"], " | ", b["cause"])
	for d in film["dials"]:
		print("  dial ", d["name"], " ", d["value"], ": ", d["story"])
	print("  choice: ", film["choice_title"], " | ", film["choice_text"])
	await _measure("the %s film" % world, 6.0)
	for b in main.film.beats.size():
		main.film.t = float(main.film._starts[b]) + float(main.film.beats[b]["seconds"]) * 0.8
		main.film.paused = false
		await tree.process_frame
		main.film.paused = true
		await tree.create_timer(0.6).timeout
		await _shot("%s_%d_%s" % [world, b + 1, String(main.film.beats[b]["label"]).to_lower().replace(" ", "_")])
	main.film.skip()
	await tree.create_timer(RegionView.BLEND_S + 0.8).timeout
	await _shot("%s_summary" % world, 20)
	print("film shots done: ", world)


# A blank sea, a continent and a closing plate boundary. Compare the
# same view before the stamp and after several million years of uplift.
func _genesis() -> void:
	main._autosave.stop()
	var serial: int = main.state.planet_serial
	main.new_planet({"seed": 1, "start_mode": "blank", "params": {"ocean_level_m": 1000.0}, "developer_mode": true})
	if not await _wait_for(func(): return main.state.get("planet_serial", serial) != serial and not main.state.busy):
		push_error("Blank world did not load")
		return
	main.set_paused(true)
	# Put the cut well inside one large plate, away from existing seams.
	var at := Vector3.ZERO
	var largest := 0.0
	for plate in main.plate_info.plates:
		if absf(plate.direction.y) < 0.65 and plate.share > largest:
			at = plate.direction
			largest = plate.share
	if at == Vector3.ZERO:
		push_error("No low-latitude plate")
		return
	var east := Vector3.UP.cross(at).normalized()
	var north := at.cross(east)
	main.rig.set_view(atan2(at.x, at.z), asin(at.y), 2.65)
	main.sun_hold = (at - east * 0.75 + north * 0.3).normalized()
	main.ui._show_section(0)
	main.set_overlay(0)
	await _shot("blank")
	for dab in [Vector3(-0.4, 0.08, 1900), Vector3(-0.21, 0.16, 2500), Vector3(0.05, 0, 2850),
			Vector3(0.33, -0.1, 2100), Vector3(0.46, -0.27, 1550), Vector3(-0.12, -0.25, 1670),
			Vector3(0.02, 0.32, 1300), Vector3(0.43, 0.21, 1050)]:
		main.sim.brush(0, (at + east * dab.x + north * dab.y).normalized(), dab.z, 1900.0)
	await tree.create_timer(2.0).timeout
	await _survey_shot("before")
	var plates: int = main.plate_info.plates.size()
	main.ui._show_section(3)
	main.set_act(main.PLATE_ACT + main.PLATE_RANGE)
	var axis := (east - north * 0.37).normalized()
	main.sim.edit_plates(main.PLATE_RANGE, (at - axis * 0.12).normalized(),
		(at + axis * 0.12).normalized(), main.plate_rate_mm)
	if not await _wait_for(func(): return main.plate_info.plates.size() > plates, 10.0):
		push_error("Range failed: " + str(main.state.plate_refusal))
		return
	await _shot("range")
	main.set_act(0)
	main.ui._show_section(0)
	main.set_overlay(0)
	main.set_speed(10)
	main.set_paused(false)
	var start: float = main.state.time_years
	if not await _wait_for(func(): return main.state.time_years >= start + 4.0e6, 90.0):
		push_error("Uplift did not finish")
		return
	main.set_paused(true)
	await tree.create_timer(1.0).timeout
	await _survey_shot("after")
	for pulse in [[main.ERODE, "eroded"], [main.DRIFT, "drifted"]]:
		var count: int = main.state.undo_count
		var start_ms := Time.get_ticks_msec()
		main.geological_pulse(pulse[0])
		if not await _wait_for(func(): return main.state.undo_count > count, 30.0):
			push_error("No change after " + str(pulse[1]))
			return
		print(pulse[1], " command to snapshot ms ", Time.get_ticks_msec() - start_ms)
		await _survey_shot(pulse[1])
	main.begin_age_of_life()
	if not await _wait_for(func(): return main.film.playing, 60.0):
		push_error("Could not commit the new land")
		return
	main.film.t = float(main.film._starts[4]) - 0.6
	if not await _wait_for(func(): return main.film._at_refuge, 5.0):
		push_error("No refuge on this world")
		return
	await tree.create_timer(0.5).timeout
	await _shot("refuge")
	main.film._refuge_row.get_child(0).pressed.emit()
	if not await _wait_for(func(): return not main.state.eon.has("refuge"), 10.0):
		push_error("Refuge did not resolve")
		return
	await _shot("sheltered")
	print(main.state.eon.milestones[3].cause)
	main.film.toggle_pause()
	main.film.t = float(main.film._starts.back())
	if await _wait_for(func(): return main.film._at_herd, 3.0):
		await _shot("migration")
		main.film._refuge_row.get_child(0).pressed.emit()
		await _wait_for(func(): return not main.state.eon.has("herd"), 5.0)
		await _shot("passage")
	main.film.skip()
	await tree.create_timer(1.0).timeout
	await _shot("inheritance")


func _glaciation() -> void:
	main.new_planet({"seed": 40, "start_mode": "seeded", "presets": {}, "grid_level": 5, "climate_level": 3})
	if not await _wait_for(func(): return main.state.get("has_planet", false) and not main.state.get("busy", false), 120.0):
		push_error("Glaciation world did not load")
		return
	main.begin_age_of_life()
	if not await _wait_for(func(): return main.film.playing, 120.0):
		push_error("Glaciation world could not commit")
		return
	main.film._close_refuge()
	main.film.t = float(main.film._starts.back())
	main.film.paused = false
	if not await _wait_for(func(): return main.film._at_glaciation, 20.0):
		push_error("No glacial crossing offered")
		return
	await _shot("glaciation")
	main.film._cross_glaciation()
	if not await _wait_for(func(): return not main.state.eon.has("glaciation"), 20.0):
		push_error("Glacial crossing did not resolve")
		return
	await _shot("crossed")
	main.film.toggle_pause()
	if not await _wait_for(func(): return main.film._at_herd, 20.0):
		push_error("The next chapter did not appear")
		return
	main.film.skip()
	await _shot("inheritance")


func _survey_shot(label: String) -> void:
	await _shot(label)
	print(label, " at ", main.state.time_years, " years")
	for reading in main.state.hardships.readings:
		print(reading.name, " ", reading.score)
