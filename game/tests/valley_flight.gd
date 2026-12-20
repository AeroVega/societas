# Two identical, uncapped, paused trips. Do no capture, logging or disk I/O
# inside a timed pass. Frame intervals include the renderer and view workers.
extends RefCounted

const STEPS := 180
var slice: Node
var main: Node
var tree: SceneTree
var out: String
var errors := 0
var baseline := []

func run(driver: Node) -> int:
	slice = driver
	main = slice.main
	tree = main.get_tree()
	out = slice.tour.out_dir
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	var version: int = main.state.tick
	var audit = load("res://scripts/playtest_shots.gd").new()
	audit.main = main
	audit.tree = tree
	for mode in ["a", "b"]:
		slice._frame(0)
		if mode == "b":
			await _compare()
		await slice.tour._settle()
		await _fly(mode)
		slice._frame(3)
		await slice.tour._settle()
		print("VALLEY ", mode, " homes ", main.society_view.places._village_layouts[6].homes.size())
		audit._audit(mode, 0.15)
		if mode == "b":
			await _probe()
	slice._frame(2)
	for i in 8:
		await tree.process_frame
	await _compare()
	_check(not slice.enabled and main.state.paused and version == main.state.tick, "returned to A at the original tick")
	print("VALLEY checks failed ", errors)
	return int(errors > 0)

func _check(ok: bool, what: String) -> void:
	print("VALLEY ", "ok " if ok else "FAIL ", what)
	if not ok:
		errors += 1

func _compare() -> void:
	var was: bool = slice.enabled
	var tile: MeshInstance3D = main.region_view._active_nodes[slice.patch.key]
	var before := tile.mesh
	var pose: Transform3D = main.rig.camera.global_transform
	var key := InputEventKey.new()
	key.keycode = KEY_F6
	key.pressed = true
	var t := Time.get_ticks_usec()
	Input.parse_input_event(key)
	await tree.process_frame
	await tree.process_frame
	print("VALLEY toggle to B=", slice.enabled, " two frames ms ", (Time.get_ticks_usec() - t) / 1000.0)
	_check(was != slice.enabled and tile.mesh != before, "F6 switches the mesh")
	_check(pose == main.rig.camera.global_transform, "F6 holds the camera")
	key.pressed = false
	Input.parse_input_event(key)

func _fly(mode: String) -> void:
	var rig: CameraRig = main.rig
	var rv: RegionView = main.region_view
	var frames := []
	var times := []
	var mismatch := 0
	var missing := 0
	var p: Node = main.society_view.places
	var s: Node = main.society_view.scenery
	for i in 25:
		await tree.process_frame
	var last := Time.get_ticks_usec()
	for i in STEPS * 2:
		var t := 1.0 - absf(float(i + 1) / STEPS - 1.0)
		var d := exp(lerpf(log(slice.VIEWS[0][1]), log(CameraRig.MIN_DIST), t))
		var tilt := lerpf(slice.VIEWS[0][3], 59.0, pow(t, 12))
		rig.frame(slice.center, d, lerpf(slice.VIEWS[0][2], 1.66 - TAU, t), deg_to_rad(tilt))
		await tree.process_frame
		var now := Time.get_ticks_usec()
		var ms := (now - last) / 1000.0
		last = now
		times.append(ms)
		frames.append([i, d, ms, rv.terrain_revision, rv._in_flight.size(), s._pending.size(), s.instances_drawn, p.instances_drawn])
		if not rv._active_nodes.has(slice.patch.key):
			missing += 1
		var pose := [rig.camera.global_transform, rig.world_origin, rig.camera.fov, main.sun_direction]
		if mode == "a":
			baseline.append(pose)
		elif pose != baseline[i]:
			mismatch += 1
	var file := FileAccess.open(out.path_join(mode + "_frames.csv"), FileAccess.WRITE)
	file.store_line("frame,distance,ms,revision,terrain_jobs,scenery_pending,scenery_instances,place_instances")
	for row in frames:
		file.store_csv_line(PackedStringArray(row))
	times.sort()
	print("VALLEY flight ", mode, " median ", times[STEPS], " p95 ", times[342], " p99 ", times[356],
		" worst ", times.back(), " over 33ms ", times.filter(func(x): return x > 33.33).size())
	_check(mismatch == 0 and missing == 0, "unmatched poses %d, absent tiles %d" % [mismatch, missing])

func _probe() -> void:
	var rig: CameraRig = main.rig
	var c: Vector3 = slice.center
	var across: Vector3 = slice.span.across
	var meters: float = slice.patch.meters
	var dirs := PackedVector3Array()
	for offset in [-74, -66, -50, 0, 50, 66, 74]:
		dirs.append((c + across * offset / meters).normalized())
	var radii: PackedFloat64Array = main.sim.land_samples(c, 350.0, dirs, 12.0)[2]
	var profile := []
	for r in radii:
		profile.append(snappedf((r - radii[3]) * meters, 0.01))
	print("VALLEY cross-section m ", profile)
	_check(profile[0] > 5 and profile[6] > 5 and absf(profile[2]) < 0.5 and absf(profile[4]) < 0.5, "banks above level water")
	for probe in [["bridge", c, 205.0], ["bank", dirs[1], 132.0], ["edge", (c - across * 9600.0 / meters).normalized(), 2100.0], ["ridge", (c + across * 3100.0 / meters).normalized(), 1500.0]]:
		rig.frame(probe[1], probe[2] / meters, 1.75, deg_to_rad(48.0))
		for i in 40:
			await tree.process_frame
		var viewport := rig.camera.get_viewport().get_visible_rect().size
		var worst := 0.0
		var misses := 0
		for i in range(1, 10):
			for j in range(1, 10):
				var screen := viewport * Vector2(i, j) * 0.1
				var hit := rig.pick(screen)
				if hit == Vector3.ZERO:
					misses += 1
					continue
				worst = maxf(worst, screen.distance_to(rig.screen_point(rig.surface_at(hit))))
		_check(worst < 8.0 and misses == 0, "%s 81 ground picks, worst %.2f px, %d misses" % [probe[0], worst, misses])
		await slice.tour._shoot("probe_" + probe[0])
	slice._frame(2)
	for i in 8:
		await tree.process_frame
	await _compare()
	await _compare()
	# Exercise the player's pointer-anchored zoom independently of the
	# deterministic run above. Readbacks here never enter the timings.
	var screen := rig.camera.get_viewport().get_visible_rect().size * Vector2(0.46, 0.54)
	var d := rig.dist
	var margin := INF
	for button in [MOUSE_BUTTON_WHEEL_UP, MOUSE_BUTTON_WHEEL_DOWN]:
		for i in 4:
			var wheel := InputEventMouseButton.new()
			wheel.position = screen
			wheel.button_index = button
			wheel.pressed = true
			Input.parse_input_event(wheel)
			for j in 10:
				await tree.process_frame
			var size := rig.camera.get_viewport().get_visible_rect().size
			for j in 17:
				var bottom := size * Vector2(j / 16.0, 1.0)
				var point := rig.camera.project_position(bottom, rig.camera.near) + rig.world_origin
				var up := point.normalized()
				margin = minf(margin, (point - rig.surface_at(up)).dot(up) * meters)
			await slice.tour._shoot("wheel_%d_%d" % [button, i])
		for j in 50:
			await tree.process_frame
		if button == MOUSE_BUTTON_WHEEL_UP:
			_check(rig.dist < d * 0.7, "wheel descends at the bridge")
		else:
			_check(absf(rig.dist / d - 1.0) < 0.05, "wheel returns to crossing distance")
	_check(margin > 0.0, "minimum bottom edge clearance %.2f m" % margin)
