# Simulation pace in the running game (--pace-check=<seconds> --save=<path> [--speed=<index>] [--zoom=<globe radii>] [--home]):
# loads a Part 2 save, runs time at the given speed (default: the fastest) for
# the given real seconds, and prints once a second the speed chosen, the pace
# time really keeps (SimRunner's measure) and what the time bar shows. Use it to
# see how many simulated years a second a large world gets in the real game,
# with the view drawing. --home looks at the homeland, --zoom sets the camera's
# distance from the ground (otherwise the save's own view), and each line shows how far the screen
# reaches: the land that far from the view is simulated in full (sim/aggregates.h).
# Nothing is written to the player's settings or saves.
extends RefCounted

var main: Node
var tree: SceneTree


func load_save(path: String) -> bool:
	if not FileAccess.file_exists(path):
		push_error("pace_check: missing save %s" % path)
		return false
	main.sim.load_bytes(FileAccess.get_file_as_bytes(path))
	main.set_paused(true)
	main._forget_planet()
	while main.state.get("busy", true) or main.state.get("planet_serial", -1) != main.sim.planet_requested():
		await tree.process_frame
	if not main.state.get("locked", false):
		push_error("pace_check: save %s did not load a locked Part 2 world" % path)
		return false
	return true


func _year() -> int:
	return int(floor(float(main.state.get("era_years", 0.0)))) + 1


func run_pace(main_node: Node, seconds: float, save_path: String, speed: int, zoom := -1.0, home := false) -> void:
	main = main_node
	tree = main.get_tree()
	if not await load_save(save_path):
		return
	if zoom > 0.0 or home:
		main.rig.frame(main.region_view.center if home else main.rig.target, zoom if zoom > 0.0 else main.rig.dist, main.rig.heading)
	main.sim.set_attention(0)
	main.set_speed(speed if speed >= 0 else main.max_speed_index())
	main.set_paused(false)
	var era0 := float(main.state.get("era_years", 0.0))
	var t0 := Time.get_ticks_msec()
	for i in int(ceil(seconds)):
		await tree.create_timer(1.0).timeout
		var s: Dictionary = main.state
		print("PACE t=%2d s: chosen %s years/s, achieved %s years/s, time bar '%s', year %d, tick %.0f ms, publish %.0f ms, reach %.0f km" % [
			i + 1, str(s.get("speed_years_per_second", 0.0)), str(snappedf(float(s.get("achieved_years_per_second", -1.0)), 0.01)),
			main.ui._speed_label.text, _year(), float(s.get("timings", {}).get("tick_ms", 0.0)),
			float(s.get("timings", {}).get("publish_ms", 0.0)),
			main.rig.reach() * float(s.get("params", {}).get("radius_km", 6371.0))])
	var wall := (Time.get_ticks_msec() - t0) / 1000.0
	var years := float(main.state.get("era_years", 0.0)) - era0
	main.set_paused(true)
	var groups: int = (main.sim.get_state().get("society", {}).get("groups", []) as Array).size()
	var t: Vector3 = main.rig.target
	print("PACE overall: %.1f years in %.1f s = %.2f years/s with %d villages; the view at %.1f, %.1f (lat, lon), distance %.3f" % [
		years, wall, years / wall, groups, rad_to_deg(asin(clampf(t.y, -1.0, 1.0))), rad_to_deg(atan2(t.x, t.z)), main.rig.dist])
