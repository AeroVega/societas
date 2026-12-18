# Towns and Cities captures (--towns-shots=<dir> --save=<path> --group=<id>):
# one place of the save, framed twice with labels and UI off: close up (towns_<id>_close.png) and at
# regional zoom, where its footprint shows (towns_<id>_regional.png). --dist=<radii> and --tilt=<deg> reframe the
# close shot (0.00024 is street level). --group=-1 picks the place of
# the highest level (ties by people). Prints the place's id, name, level, people and footprint size.
extends "res://scripts/town_shots.gd"


func run_towns(main_node: Node, out_dir: String, save_path: String, group_id: int, close_dist := 0.0105, close_tilt := 42.0) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	if not await load_save(save_path):
		return
	Game.settings.reduce_motion = false
	var g := _pick_place(group_id)
	if g.is_empty():
		print("towns shots: no such place (group ", group_id, ")")
		return
	var feet: PackedVector3Array = g.get("footprint", PackedVector3Array())
	print("towns shots: group %d \"%s\" level %d, %d people, footprint %d cells, roles %d" % [
		int(g["id"]), String(g.get("name", "")), int(g.get("level", -1)), int(g["population"]), feet.size(), int(g.get("roles", 0))])
	main.come_down(true)
	main.society_view.sync(main.state)
	await _wait_places_ready()
	var site: Vector3 = main.society_view.village_site(g).normalized()
	var spread := 0.0   # how far the footprint reaches from the place, as an angle
	var sum := site
	for d in feet:
		spread = maxf(spread, site.angle_to((d as Vector3).normalized()))
		sum += (d as Vector3).normalized()
	var centre := sum.normalized()
	var tag := "towns_%d" % int(g["id"])
	await _snap(tag + "_close", site, close_dist, 25.0, close_tilt)
	await _snap(tag + "_regional", centre, clampf(spread * 5.0 + 0.02, 0.035, 0.12), 20.0, 48.0)
	print("towns shots done, year %d" % _year())


func _pick_place(id: int) -> Dictionary:
	if id >= 0:
		return _group(id)
	var best: Dictionary = {}
	for g in main.groups():
		if best.is_empty() or int(g.get("level", 0)) > int(best.get("level", 0)) \
				or (int(g.get("level", 0)) == int(best.get("level", 0)) and float(g["population"]) > float(best["population"])):
			best = g
	return best
