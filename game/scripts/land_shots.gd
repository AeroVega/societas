# Sprint 10 captures (--land-shots=<dir> --save=<path> [--stage=<name>]):
# a bigger hand. Opens a Part 2 save paused and takes the same views every
# time, so a before and an after compare at the same viewport and state.
#   --stage=land     the land itself, interface hidden: the homeland's river
#                    valleys, the high country to the north-west and the
#                    dry plain to the north-east, each regional and close up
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


# A direction `km` from `from` toward a compass bearing (degrees from north).
func offset(from: Vector3, bearing_deg: float, km: float) -> Vector3:
	var f: Array = RegionView.frame_at(from)
	var toward: Vector3 = ((f[1] as Vector3) * cos(deg_to_rad(bearing_deg)) + (f[2] as Vector3) * sin(deg_to_rad(bearing_deg))).normalized()
	var radius_km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var a := km / radius_km
	return (from.normalized() * cos(a) + toward * sin(a)).normalized()


func look(target: Vector3, dist: float, heading_deg := 0.0, tilt_deg := 50.0) -> void:
	if not main.region_view.active:
		main.region_view.enter(false)
	main.region_view.target = target.normalized()
	main.region_view.heading = deg_to_rad(heading_deg)
	main.region_view.tilt = deg_to_rad(tilt_deg)
	main.region_view._target_dist = dist
	await tree.create_timer(1.8).timeout


func quiet() -> void:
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
		print("land shots: no save at ", save_path)
		return false
	main.sim.load_bytes(FileAccess.get_file_as_bytes(save_path))
	main.set_paused(true)
	main._forget_life()
	await _wait_for(func(): return not main.state.get("busy", true) and main.state.get("locked", false), 60.0)
	main.set_paused(true)
	await tree.create_timer(1.0).timeout
	print("land shots: loaded year %d" % _year())
	return true


# The views every stage compares: name, target, distance, heading, tilt.
func views() -> Array:
	var home: Vector3 = main.region_view.center
	var dry := offset(home, 35.0, 380.0)
	for p in main.state["society"]["peoples"]:
		if int(p["id"]) == 1 and p.has("direction"):
			dry = p["direction"]
	return [
		["home_regional", home, 0.12, 0.0, 55.0],
		["home_close", home, 0.035, 0.0, 52.0],
		["high_regional", offset(home, 315.0, 220.0), 0.12, 315.0, 40.0],
		["high_close", offset(home, 315.0, 300.0), 0.035, 315.0, 35.0],
		["dry_regional", dry, 0.12, 35.0, 55.0],
		["dry_close", dry, 0.035, 35.0, 52.0],
	]


func run(main_node: Node, out_dir: String, save_path: String, stage: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	if not await load_save(save_path):
		return
	if stage == "land" or stage == "":
		await _land()
	if stage == "probe":
		await _probe()
	print("land shots done, year %d" % _year())


func _probe() -> void:
	var home: Vector3 = main.region_view.center
	for km in [0.0, 150.0, 300.0, 450.0]:
		var d := offset(home, 315.0, km)
		var info: Dictionary = main.sim.cell_info(main.sim.cell_at(d))
		print("probe %d km: elevation %.0f, exaggeration %.1f, region active %s, verts %d, day_night %s" % [km, info.get("elevation_m", -1.0),
			main.globe.exaggeration_now, str(main.region_view.active), main.region_view.mesh_vertex_count, str(main.globe.get("day_night"))])
	await look(offset(home, 315.0, 150.0), 0.05, 315.0, 10.0)
	print("sun height over home: %.3f, day_night enabled %s" % [main.sun_direction.dot(home), str(main.ui.day_night_enabled)])
	main.ui.visible = false
	await _shot("probe_low")
	await look(home, 0.035, 0.0, 52.0)
	await _shot("probe_home_close_sun")
	main.ui.day_night_enabled = false
	await _shot("probe_home_close_even")
	main.ui.day_night_enabled = true
	main.sun_hold = offset(home, 225.0, 3000.0) * 0.6 + home * 0.4
	await _shot("probe_home_close_lowsun")
	await look(offset(home, 315.0, 300.0), 0.035, 315.0, 35.0)
	await _shot("probe_high_close_lowsun")
	main.sun_hold = Vector3.ZERO
	main.ui.visible = true


func _land() -> void:
	var ways := {}
	for g in main.state["society"]["groups"]:
		var k := "people %d way %d" % [int(g.get("people", -1)), int(g.get("way", -1))]
		ways[k] = int(ways.get(k, 0)) + 1
	print("land shots: villages by people and way: ", ways)
	for v in views():
		await look(v[1], v[2], v[3], v[4])
		quiet()
		main.ui.visible = false
		await _shot("land_" + String(v[0]))
		main.ui.visible = true
	main.toggle_region_view()
	await tree.create_timer(2.0).timeout
	main.ui.visible = false
	await _shot("land_planet")
	main.ui.visible = true
