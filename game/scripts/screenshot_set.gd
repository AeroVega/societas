# Captures the documentation screenshots (run through tools/screenshots.ps1):
# the default planet in every overlay, a day-night terminator, a high-tilt
# planet, a tidally locked planet, and a sculpted mountain range with its
# rain shadow.
extends RefCounted

const Automation := preload("res://scripts/automation.gd")
const CaptureLog := preload("res://scripts/capture_log.gd")

var main: Node
var tree: SceneTree
var out_dir: String


func run(main_node: Node, dir: String) -> void:
	main = main_node
	tree = main.get_tree()
	out_dir = dir
	DirAccess.make_dir_recursive_absolute(out_dir)

	# Default planet, every overlay, from the same view.
	_view(25.0, 20.0, 2.9)
	for i in Globe.OVERLAYS.size():
		main.set_overlay(i)
		await _shot("default_%d_%s" % [i + 1, String(Globe.OVERLAYS[i]).to_lower().replace(" ", "_")])

	# Day-night terminator: slow time so the terminator is drawn.
	main.set_speed(0)
	main.set_overlay(0)
	await _wait_snapshots(3)
	var sun: Vector3 = main.state.get("orbit", {}).get("sun_direction", Vector3.RIGHT)
	_view_dir(sun.rotated(Vector3.UP, deg_to_rad(70.0)), 2.9)
	await _shot("day_night_terminator")

	# Inspector on a dry continental cell.
	main.set_speed(3)
	main.set_overlay(2)
	_view(25.0, 20.0, 2.9)
	_select(40.0, 40.0)
	await _wait_snapshots(4)
	await _shot("inspector_rain_explained")
	_clear_selection()

	# High tilt: 70 degrees, near the northern summer solstice.
	await _new_planet({"axial_tilt_deg": 70.0}, 0.5)
	main.set_overlay(1)
	_view(25.0, 35.0, 2.9)
	await _shot("high_tilt_70_temperature")

	# Tidally locked: the permanent day side.
	await _new_planet({"tidally_locked": true, "axial_tilt_deg": 0.0}, 0.0)
	main.set_speed(1)
	main.set_overlay(1)
	_view_dir(Automation.lat_lon_dir(15.0, 70.0), 3.0)
	await _shot("tidally_locked_temperature")
	main.set_overlay(4)
	await _shot("tidally_locked_winds")

	# A sculpted range: a water world, a raised continent in the westerlies
	# and a ridge along its west coast. Rain falls on the windward side.
	main.new_planet({"seed": 1, "start_mode": "blank", "params": {"ocean_level_m": 1000.0}, "developer_mode": true})
	await _wait_ready()
	main.set_paused(true)
	for lat in range(34, 64, 4):
		for lon in range(-20, 44, 5):
			main.sim.brush(0, Automation.lat_lon_dir(lat, lon), 520.0, 900.0)
	for lat in range(30, 66, 2):
		main.sim.brush(0, Automation.lat_lon_dir(lat, -14.0), 260.0, 1400.0)
	await _wait_snapshots(2)
	main.set_speed(4)
	main.set_paused(false)
	await _wait_seconds(5.0)
	main.set_speed(3)
	_view_dir(Automation.lat_lon_dir(42.0, 12.0), 2.4)
	main.set_overlay(0)
	await _shot("sculpted_range_terrain")
	main.set_overlay(2)
	await _shot("sculpted_range_rain_shadow")
	main.set_overlay(3)
	await _shot("sculpted_range_biomes")

	# Help overlay.
	main.ui.toggle_help()
	await _shot("help_overlay")
	main.ui.toggle_help()


func _view(yaw_deg: float, pitch_deg: float, dist: float) -> void:
	main.rig.set_view(deg_to_rad(yaw_deg), deg_to_rad(pitch_deg), dist)


# Camera looking straight down at a direction on the globe.
func _view_dir(d: Vector3, dist: float) -> void:
	main.rig.set_view(atan2(d.x, d.z), asin(clampf(d.y, -1.0, 1.0)), dist)


func _select(lat: float, lon: float) -> void:
	main.selected_cell = main.sim.cell_at(Automation.lat_lon_dir(lat, lon))
	main.globe.set_selected(main.selected_cell)
	main.ui.show_inspector(true)


func _clear_selection() -> void:
	main.selected_cell = -1
	main.globe.set_selected(-1)
	main.ui.show_inspector(false)


func _new_planet(params: Dictionary, start_fraction_of_year: float) -> void:
	main.new_planet({"seed": 1, "start_mode": "seeded", "params": params, "developer_mode": true})
	await _wait_ready()
	if start_fraction_of_year > 0.0:
		# Run to the requested point of the year at 1 year/s.
		main.set_speed(4)
		await _wait_seconds(start_fraction_of_year)
		main.set_speed(3)
	await _wait_snapshots(2)
	CaptureLog.mark("new_planet")


func _wait_ready() -> void:
	await _wait_seconds(0.5)
	while main.state.get("busy", true) or not main.state.get("has_planet", false):
		await tree.process_frame
	await _wait_snapshots(2)


func _wait_snapshots(n: int) -> void:
	var start: int = main.state.get("version", 0)
	var deadline := Time.get_ticks_msec() + 5000
	while main.state.get("version", 0) < start + n and Time.get_ticks_msec() < deadline:
		await tree.process_frame


func _wait_seconds(s: float) -> void:
	var end := Time.get_ticks_msec() + int(s * 1000.0)
	while Time.get_ticks_msec() < end:
		await tree.process_frame


func _shot(name: String) -> void:
	for i in 12:
		await tree.process_frame
	await RenderingServer.frame_post_draw
	var path := out_dir.path_join(name + ".png")
	main.get_viewport().get_texture().get_image().save_png(path)
	print("saved ", path)
	CaptureLog.mark("shot " + name)
