# The hard world's film captures (--film-shots=<dir> --world=<earth|winter|arid|volcanic|locked>):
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
