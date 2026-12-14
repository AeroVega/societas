# One Continuous Zoom captures (--zoom-shots=<dir> --save=<path> --stage=<name> [--group=<id>]):
# the save opened paused, the interface hidden, and the wheel sent as a player
# would scroll it, with the pointer kept on a named village (--group, else the
# largest place). Stages:
#   scroll       orbit to the village's rooftops and back, six notches a second (frames in <dir>/scroll/)
#   slow         the same at two notches a second (<dir>/slow/)
#   edge         low over the land, sliding out across the patch's edge onto the globe (<dir>/edge/)
#   goto         from the far side of the planet, "go to" the village (a flight) (<dir>/goto/)
#   part1        before the age of life (no save: the default new planet), stills from the planet
#                down to the globe's nearest over its highest land (<dir>/part1_<n>.png)
#   timing       the scroll in real time, nothing saved but each frame's time and the
#                camera's distance (<dir>/timing.csv and a summary by distance)
# Frame stages step the camera by 1/30 s a frame, whatever the capture costs,
# so a clip plays at 30 frames a second as the player would see it.
extends "res://scripts/town_shots.gd"

const STEP := 1.0 / 30.0
const FAR := 2.2        # the planet, from the ground point looked at (globe radii)
const LOW := 0.006      # just above the rooftops
const FRAME_W := 1280

var _site := Vector3.UP
var _frame := 0
var _clip := ""
var _timing: Array = []


func run_zoom(main_node: Node, out_dir: String, save_path: String, stage: String, group_id: int) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out_dir
	DirAccess.make_dir_recursive_absolute(dir)
	if stage == "part1":
		await _part1()
		return
	if not await load_save(save_path):
		return
	Game.settings.reduce_motion = false
	var g: Dictionary = _group(group_id) if group_id >= 0 else _biggest()
	if g.is_empty():
		print("zoom shots: no place to zoom to")
		return
	_site = SocietyView.village_direction(g).normalized()
	print("zoom shots: %s \"%s\" (group %d, level %d, %d people), year %d" % [stage, String(g.get("name", "")), int(g["id"]),
		int(g.get("level", -1)), int(g["population"]), _year()])
	quiet()
	_hide_all_ui()
	main.ui.visible = false
	match stage:
		"scroll":
			await _scroll("scroll", 6.0, true)
		"slow":
			await _scroll("slow", 2.0, true)
		"timing":
			await _scroll("timing", 6.0, false)
			_write_timing()
		"edge":
			await _edge()
		"goto":
			await _goto()
	print("zoom shots done (%s): %d frames" % [stage, _frame])


func _part1() -> void:
	await _wait_for(func(): return main.state.get("has_planet", false) and not main.state.get("busy", true), 60.0)
	main.set_paused(true)
	main.ui.visible = false
	# The highest land the planet has, from a coarse look over it.
	var best := Vector3.UP
	var best_h := -1e9
	for i in 400:
		var y := 1.0 - 2.0 * (i + 0.5) / 400.0
		var r := sqrt(1.0 - y * y)
		var a := i * 2.39996
		var d := Vector3(cos(a) * r, y, sin(a) * r)
		var h := float(main.sim.cell_info(main.sim.cell_at(d)).get("elevation_m", -1e9))
		if h > best_h and absf(y) < 0.5:
			best_h = h
			best = d
	var n := 0
	for d in [2.2, 0.6, 0.25, 0.1, CameraRig.GLOBE_MIN_DIST]:
		main.rig.frame(best, d, 0.0)
		for _i in 30:
			await tree.process_frame
		await RenderingServer.frame_post_draw
		_scaled(FRAME_W).save_png(dir.path_join("part1_%d.png" % n))
		print("zoom shots: part1 %d at %.3f, tilt %.0f, exaggeration %.1f" % [n, main.rig.dist, rad_to_deg(main.rig.tilt), main.globe.exaggeration_now])
		n += 1
	_frame = n


# The wheel, kept on the village: closer until LOW, a hold, then out to FAR.
func _scroll(clip: String, notches_per_s: float, capture: bool) -> void:
	main.rig.frame(_site, FAR, 0.0)
	await _settle_view()
	_begin(clip, capture)
	var every := 1.0 / notches_per_s
	await _hold(0.6, capture)
	for dir_in in [true, false]:
		var since := every
		while (main.rig._target_dist > LOW * 1.02) if dir_in else (main.rig._target_dist < FAR * 0.98):
			since += STEP
			if since >= every:
				since -= every
				_wheel(dir_in)
			await _step(capture)
		await _hold(1.0 if dir_in else 0.6, capture)


# Low over the land near the patch's edge, sliding out across it and on over the globe.
func _edge() -> void:
	var rv: RegionView = main.region_view
	var f := RegionView.frame_at(rv.center)
	# The bearing whose land runs on furthest past the patch's edge.
	var best := 0.0
	var best_land := -1
	for k in 16:
		var bearing := TAU * k / 16.0
		var way: Vector3 = (f[1] as Vector3) * cos(bearing) + (f[2] as Vector3) * sin(bearing)
		var land := 0
		for i in range(8, 20):
			var at := rv.center.rotated(rv.center.cross(way).normalized(), rv.angle() * i / 10.0)
			if float(main.sim.cell_info(main.sim.cell_at(at)).get("elevation_m", -1.0)) > float(main.state["params"].get("ocean_level_m", 0.0)):
				land += 1
		if land > best_land:
			best_land = land
			best = bearing
	var way: Vector3 = (f[1] as Vector3) * cos(best) + (f[2] as Vector3) * sin(best)
	var start := rv.center.rotated(rv.center.cross(way).normalized(), rv.angle() * 0.75).normalized()
	var sf := RegionView.frame_at(start)
	var heading := atan2(way.dot(sf[2] as Vector3), way.dot(sf[1] as Vector3))
	main.rig.frame(start, 0.03, heading)  # facing the way it slides
	await _settle_view()
	_begin("edge", true)
	await _hold(0.5, true)
	for i in int(10.0 / STEP):
		main.rig.pan(Vector2(0.0, 220.0 * STEP))  # forward, as a held key moves it
		await _step(true)
	await _hold(0.8, true)
	print("zoom shots: edge on bearing %.0f (land %d of 12 steps beyond), from %.2f to %.2f of the patch's reach, camera at %.4f" % [
		rad_to_deg(best), best_land, start.angle_to(rv.center) / rv.angle(), main.rig.target.angle_to(rv.center) / rv.angle(), main.rig.dist])


# From the far side, the village's "Look at them" (show_problem): a flight.
func _goto() -> void:
	main.rig.set_view(atan2(-_site.x, -_site.z) + 0.9, -asin(_site.y) * 0.5, 3.0)
	await _settle_view()
	_begin("goto", true)
	await _hold(0.5, true)
	main.show_problem(_site)
	while main.rig.flying():
		await _step(true)
	await _hold(1.2, true)


func _wheel(closer: bool) -> void:
	var cam: Camera3D = main.rig.camera
	var at: Vector3 = main.rig.surface_at(_site)
	var pos := cam.get_viewport().get_visible_rect().size * 0.5
	if not cam.is_position_behind(at):
		pos = cam.unproject_position(at)
	var mb := InputEventMouseButton.new()
	mb.button_index = MOUSE_BUTTON_WHEEL_UP if closer else MOUSE_BUTTON_WHEEL_DOWN
	mb.pressed = true
	mb.position = pos
	main._unhandled_input(mb)


func _begin(clip: String, capture: bool) -> void:
	_clip = clip
	_frame = 0
	if capture:
		DirAccess.make_dir_recursive_absolute(dir.path_join(clip))
		main.rig.set_process(false)  # stepped by hand, a fixed 1/30 s a frame


func _hold(seconds: float, capture: bool) -> void:
	for _i in int(seconds / STEP):
		await _step(capture)


func _step(capture: bool) -> void:
	if capture:
		main.rig._process(STEP)
		await tree.process_frame
		await RenderingServer.frame_post_draw
		_scaled(FRAME_W).save_png(dir.path_join(_clip).path_join("%04d.png" % _frame))
	else:
		var t0 := Time.get_ticks_usec()
		await tree.process_frame
		_timing.append([main.rig.dist, (Time.get_ticks_usec() - t0) / 1000.0, main.region_view.close])
	_frame += 1


# Paused, nothing publishes: let the layers lay out for the view now shown.
func _settle_view() -> void:
	main.rig.set_process(true)
	for _i in 20:
		await tree.process_frame
	main.society_view.sync(main.state)
	await _wait_places_ready()
	for _i in 10:
		await tree.process_frame


func _write_timing() -> void:
	var f := FileAccess.open(dir.path_join("timing.csv"), FileAccess.WRITE)
	f.store_line("dist,frame_ms,close")
	var bands := {}
	for r in _timing:
		f.store_line("%.5f,%.3f,%d" % [r[0], r[1], 1 if r[2] else 0])
		var band := "%s" % _band(float(r[0]))
		if not bands.has(band):
			bands[band] = []
		(bands[band] as Array).append(float(r[1]))
	f.close()
	for band in ["orbit (>= 0.6)", "high (0.2 to 0.6)", "regional (0.05 to 0.2)", "close (< 0.05)"]:
		var ms: Array = bands.get(band, [])
		if ms.is_empty():
			continue
		ms.sort()
		var total := 0.0
		for m in ms:
			total += m
		var p99: float = ms[mini(ms.size() - 1, int(ms.size() * 0.99))]
		print("ZOOMTIME %s: %d frames, mean %.2f ms (%.1f fps), 99th percentile %.2f ms, longest %.2f ms" % [
			band, ms.size(), total / ms.size(), 1000.0 * ms.size() / total, p99, ms[-1]])


static func _band(d: float) -> String:
	if d >= 0.6:
		return "orbit (>= 0.6)"
	if d >= 0.2:
		return "high (0.2 to 0.6)"
	if d >= 0.05:
		return "regional (0.05 to 0.2)"
	return "close (< 0.05)"
