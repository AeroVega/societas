# "Where the story begins" captures (--start-shots=<dir> --start-at=<polar | latitude,longitude>):
# the picker on a start, then the opening on that start with the interface and labels off, at the
# beginning and three years in. One start per launch (the commit locks it). The place is chosen as
# in the benchmark's --start-at (the nearest place the picker accepts).
extends RefCounted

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


func _quiet() -> void:
	main.society_view.sync(main.state)
	main.ui.part2.tip_frozen = true
	main.ui.part2._set_tip({})
	var sv = main.society_view
	for v in sv._voice_labels:
		(v["label"] as Node).queue_free()
	sv._voice_labels.clear()


func _views(tag: String) -> void:
	var home: Vector3 = main.state["species"]["direction"]
	for v in [["regional", 0.12, 55.0], ["close", 0.035, 52.0]]:
		if not main.region_view.active:
			main.region_view.enter(false)
		main.region_view.target = home.normalized()
		main.region_view.heading = 0.0
		main.region_view.tilt = deg_to_rad(v[2])
		main.region_view._target_dist = v[1]
		await tree.create_timer(1.8).timeout
		_quiet()
		main.ui.visible = false
		await _shot("%s_%s" % [tag, v[0]])
		main.ui.visible = true


func run(main_node: Node, out_dir: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	Game.set_setting("attention", 0)
	var chooser = load("res://scripts/benchmark.gd").new()
	chooser.main = main
	main.start_picker.open()
	await _wait_for(func(): return main.start_picker.is_open and not main.start_picker.reading.is_empty(), 90.0)
	var r: Dictionary = chooser._choose_start_by_place()
	main.start_picker.pick(r["direction"])
	await _shot("picker_default", 30)
	main.start_picker._confirm()
	await _wait_for(func(): return main.film.playing, 60.0)
	main.film.skip()
	main.film._finish()
	await tree.process_frame
	if main.name_dialog.is_open:
		main.name_dialog._edit.text = "Shotfolk"
		main.name_dialog._confirm()
	await _wait_for(func(): return main.state.get("locked", false) and main.state["species"]["name"] == "Shotfolk", 60.0)
	main.set_paused(true)
	await tree.create_timer(1.0).timeout
	print("start shots: ", main.state["species"]["start_kind"], " difficulty ", main.state["species"]["start_difficulty"])
	await _views("opening")
	main.set_speed(main.part2_speed(1.0))
	main.set_paused(false)
	await _wait_for(func(): return main.state.get("era_years", 0.0) >= 3.0, 120.0)
	main.set_paused(true)
	await tree.create_timer(1.0).timeout
	await _views("year3")
	print("start shots done")
