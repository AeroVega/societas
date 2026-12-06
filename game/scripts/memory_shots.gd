# Sprint 8 captures (--memory-shots=<dir> --save=<path>): a world that
# remembers. Loads the walkthrough's starting save (the default world at year
# 351, written by tools/world-remembers.ps1), moves the river the walkthrough
# moves, then lets time run with no other command and captures the same
# place before the flood, in the flood, just after its people move above the
# flood line, and generations later: the old village site, its clue in the
# inspector, and the record traced back from it. The history from the save
# doesn't depend on the speed it is watched at (a native diagnostic checks
# it), so this is the history a player sees who does the same.
extends RefCounted

const MOVE_CELL := 173818   # the open land 190 km north-east of the homeland: where the river is moved to
const PLACE_CELL := 173112  # the river valley 460 km north-east of the homeland: the village the flood reaches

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


func _year() -> int:
	return int(floor(_years())) + 1


# Runs at the top speed, carrying on through any stop, until `cond` holds.
func _run_until(cond: Callable, seconds: float, speed := 4) -> bool:
	main.set_speed(main.part2_speed([0.25, 1.0, 3.0, 10.0, 30.0][speed]))  # sprint 8's speed numbers: a season to 30 years a second
	main.set_paused(false)
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		await tree.process_frame
		if cond.call():
			main.set_paused(true)
			await tree.create_timer(0.3).timeout
			return true
		if main.state.get("paused", false):
			main.set_paused(false)
	main.set_paused(true)
	return false


func _look(target: Vector3, dist: float, heading_deg := 20.0, tilt_deg := 50.0) -> void:
	if not main.region_view.active:
		main.region_view.enter(false)
	main.region_view.target = target.normalized()
	main.region_view.heading = deg_to_rad(heading_deg)
	main.region_view.tilt = deg_to_rad(tilt_deg)
	main.region_view._target_dist = dist
	await tree.create_timer(1.8).timeout


# Voice cards come and go; the pictures of the place are taken without them.
func _quiet() -> void:
	var sv = main.society_view
	for v in sv._voice_labels:
		(v["label"] as Node).queue_free()
	sv._voice_labels.clear()
	var voices: Array = main.sim.get_voices()
	if not voices.is_empty():
		sv._voice_seen = int(voices[-1]["id"])


func _group_at(cell: int) -> Dictionary:
	var at: Vector3 = main.sim.cell_center(cell)
	for g in main.state["society"]["groups"]:
		if (g["direction"] as Vector3).angle_to(at) < 1e-5:
			return g
	return {}


func _site() -> Dictionary:
	return SocietyView.old_site_at(main.state, PLACE_CELL)


func _flood_here() -> Dictionary:
	var at: Vector3 = main.sim.cell_center(PLACE_CELL)
	for p in main.state["society"]["problems"]:
		if int(p["kind"]) == 1 and int(p["stage"]) == 2 and (p["direction"] as Vector3).angle_to(at) * 6371.0 < 200.0:
			return p
	return {}


func _print_place() -> void:
	var g := _group_at(PLACE_CELL)
	print("  year %d: the village there: %s" % [_year(), "none" if g.is_empty() else "%d people, %s, above the flood line: %s" % [
		int(g["population"]), "hungry" if float(g["hunger"]) > 0.1 else "fed", str(g.get("above_flood", false))]])


func run(main_node: Node, out_dir: String, save_path: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	if not FileAccess.file_exists(save_path):
		print("memory shots: no save at ", save_path, " (tools/world-remembers.ps1 writes it)")
		return
	main.sim.load_bytes(FileAccess.get_file_as_bytes(save_path))
	main.set_paused(true)  # the save is paused; this keeps it so whatever the settings say
	main._forget_life()
	await _wait_for(func(): return not main.state.get("busy", true) and main.state.get("locked", false), 60.0)
	main.set_paused(true)
	await tree.create_timer(1.0).timeout
	print("memory shots: loaded year %d" % _year())
	var place: Vector3 = main.sim.cell_center(PLACE_CELL)
	var target: Vector3 = main.sim.cell_center(MOVE_CELL)
	# Before: the valley the river will come to, and the preview of the move.
	await _look(place, 0.04, 200.0, 52.0)
	_print_place()
	await _shot("memory_1_before")
	main.weather_tool = main.RIVER_TOOL
	main.set_tool_target(target)
	await _wait_for(func(): return main.state.get("river_preview", {}).get("valid", false), 5.0)
	await _look(target.slerp(place, 0.5), 0.07, 200.0, 55.0)
	print("  the move: ", main.state.get("river_preview", {}).get("summary", ""))
	await _shot("memory_2_move_preview")
	main.sim.move_river(target)
	main.weather_tool = -1
	main.set_tool_target(Vector3.ZERO)
	await _wait_for(func(): return main.state["society"]["river_moves"].size() > 0, 10.0)
	# The new course settled: a village on its flood ground, before the flood.
	await _run_until(func(): return _years() >= 405.0, 120.0)
	await _look(place, 0.04, 200.0, 52.0)
	_print_place()
	_quiet()
	await _shot("memory_3_on_the_flood_ground")
	# The flood: hunger in the village.
	var flooded := await _run_until(func(): return not _flood_here().is_empty(), 60.0, 1)
	print("  the flood: %s, year %d" % [str(flooded), _year()])
	await _look(place, 0.04, 200.0, 52.0)
	_print_place()
	await _shot("memory_4_the_flood")
	# Its people remember: the village moves above the flood line, and the old site stays.
	var moved := await _run_until(func(): return not _site().is_empty(), 60.0, 1)
	print("  moved above the flood line: %s, year %d" % [str(moved), _year()])
	await _look(place, 0.035, 200.0, 52.0)
	_print_place()
	_quiet()
	await _shot("memory_5_above_the_flood_line")
	# Generations later.
	await _run_until(func(): return _years() >= 620.0, 400.0)
	await _look(place, 0.035, 200.0, 52.0)
	_print_place()
	_quiet()
	await _shot("memory_6_generations_later")
	main.ui.visible = false
	await _shot("memory_6_generations_later_land")
	main.ui.visible = true
	# The site, inspected, and the record traced back from it.
	main.selected_cell = PLACE_CELL
	main.globe.set_selected(PLACE_CELL)
	main.ui.show_inspector(true)
	main.ui.refresh_inspector()
	await tree.create_timer(0.8).timeout
	_quiet()
	await _shot("memory_7_old_site")
	var site := _site()
	print("  the clue: ", site.get("clue", ""))
	main.ui.show_inspector(false)
	main.show_record_chain(int(site.get("record", -1)))
	await tree.create_timer(1.0).timeout
	await _shot("memory_8_traced_back")
	main.toggle_history()
	# The record's own words, from the old site back to the river.
	var by_id := {}
	for e in main.sim.get_record():
		by_id[int(e["id"])] = e
	var id := int(site.get("record", -1))
	while by_id.has(id):
		var e: Dictionary = by_id[id]
		print("  record y%d %s | %s | why: %s | did: %s" % [int(float(e["years"]) - main.state["species"]["emerged_years"]) + 1,
			e["title"], e["text"], e["cause"], e["effect"]])
		id = int(e.get("cause_record", -1))
	for e in by_id.values():
		if String(e.get("effect", "")).find("stayed dry") >= 0:
			print("  later: y%d %s | %s" % [int(float(e["years"]) - main.state["species"]["emerged_years"]) + 1, e["title"], e["effect"]])
	print("memory shots done, year %d" % _year())
