# Replay the actual rig and streamed scene. Camera destinations live in the
# test arguments. None of the world presentation code knows about these cases.
extends "res://scripts/world_close_shots.gd"

var km: float
var site: Vector3
var centre: Vector3
var span: Dictionary
var heading: float
var site_id: int
var crossing: Dictionary
var rig: CameraRig
var rv: RegionView
var stops := []
var frames := []
var mode: String

func replay(scene: Node, args: Dictionary) -> int:
	main = scene
	tree = main.get_tree()
	rig = main.rig
	rv = main.region_view
	mode = args.get("mode", "stills")
	out_dir = args["surface-replay"]
	DirAccess.make_dir_recursive_absolute(out_dir)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	main._autosave.stop()
	if not await _load_save(args.get("save", "")):
		return 1
	km = main.state.params.radius_km
	var view: Node = main.society_view
	for c in main.sim.get_river_crossings():
		if c.cell == int(args.get("crossing", -1)):
			crossing = c
			break
	if crossing.is_empty():
		push_error("Missing crossing")
		return 1
	# Populate the same site and course caches in the comparison at orbit.
	view._sync_rivers()
	view._sync_sites_and_farms(main.state, main.state.society.land_serial, main.state.society.river_moves_made)
	span = view.crossings._span_of(crossing, km)
	if span.is_empty():
		return 1
	centre = span.dirs[2]
	var best := INF
	for g in main.sim.get_groups():
		var here: Vector3 = view.village_site(g)
		var gap := centre.angle_to(here)
		if gap < best:
			best = gap
			site_id = g.id
			site = here
	var basis := RegionView.frame_at(centre)
	heading = atan2((centre - site).dot(basis[2]), (centre - site).dot(basis[1]))
	main.sun_hold = (centre * 0.48 - basis[1] * 0.36 - basis[2] * 0.80).normalized()
	print("SURFACE year ", main.state.era_years, " crossing ", crossing.cell, " group ", site_id, " site ", site,
		" km ", best * km, " width m ", span.half_km * 2000, " heading ", heading, " replacement ", Game.world_surface)
	var tick: int = main.state.tick
	# Frames at 24 samples per second, focus along the route, range in km,
	# bearing relative to the road and tilt. Legs share their endpoints.
	stops = [
		[0, "globe", 1.0, 2.34 * km, -0.45, 90.0],
		[120, "region", 1.0, 230.0, -0.45, 53.0],
		[240, "valley", 0.55, 7.2, -0.58, 14.0],
		[320, "approach", 0.0, 1.4, -0.18, 21.0],
		[390, "town", 0.0, 0.188, -0.14, 16.0],
		[450, "lane", 0.48, 0.47, -0.22, 24.0],
		[540, "ground", 1.0, 0.219, -1.75, 17.0],
		[590, "bank", 1.0, CameraRig.MIN_DIST * km, -2.62, 61.0],
		[700, "return", 1.0, 15.0, -2.26, 39.0],
		[870, "orbit", 1.0, 2.34 * km, -0.45, 90.0]]
	if mode == "play":
		_pose(240)
		return -1
	Game.settings.show_routes = false
	Game.settings.show_labels = false
	_hide_hud()
	view.apply_view_settings()
	view.glyphs.enabled = false
	view._settlements.hide()
	main.set_process_input(false)
	_pose(0)
	for i in 35:
		await tree.process_frame
	if mode == "timing" or mode == "clip":
		await _fly()
	else:
		await _stills()
	_check(main.state.tick == tick and main.state.paused, "unchanged paused tick")
	print("SURFACE END failures ", _failures.size())
	return int(not _failures.is_empty())


func _pose(frame: int) -> void:
	for i in range(1, stops.size()):
		var a: Array = stops[i - 1]
		var b: Array = stops[i]
		if frame > b[0]:
			continue
		var t := smoothstep(a[0], b[0], frame)
		var target := site.lerp(centre, lerpf(a[2], b[2], t)).normalized()
		var distance := exp(lerpf(log(a[3]), log(b[3]), t)) / km
		rig.frame(target, distance, heading + lerpf(a[4], b[4], t), deg_to_rad(lerpf(a[5], b[5], t)))
		return


func _stills() -> void:
	for stop in stops.slice(0, 8):
		_pose(stop[0])
		print("SURFACE loading ", stop[1])
		for j in 320:
			await tree.process_frame
			if j >= 24 and (not rv.low or (rv.is_settled() and _idle(main.society_view.places, IDLE_PROPS.places) and _idle(main.society_view.scenery, IDLE_PROPS.scenery))):
				break
		_pose(stop[0])
		main.society_view.crossings._refresh()
		await tree.process_frame
		print("SURFACE ", stop[1], " ", rv._active_nodes.size(), " tiles ", rv.mesh_vertex_count,
			" vertices ", rv.tiles_installed, " installs, settled ", rv.is_settled(), " tilt ", rad_to_deg(rig.tilt_at(rig.dist)))
		await _shoot(stop[1])
		if stop[1] == "town":
			var audit = load("res://scripts/playtest_shots.gd").new()
			audit.main = main
			audit.tree = tree
			audit._audit("town", 0.15)
			var layout: Dictionary = main.society_view.places._village_layouts.get(site_id, {})
			print("SURFACE homes ", layout.get("homes", []).size())


func _fly() -> void:
	for lap in (2 if mode == "timing" else 1):
		var last := Time.get_ticks_usec()
		for i in 871:
			_pose(i)
			await tree.process_frame
			if mode == "clip":
				await _shoot("%04d" % i)
				continue
			var now := Time.get_ticks_usec()
			frames.append([lap, i, rig.dist, (now - last) * 0.001, rv._active_nodes.size(), rv.mesh_vertex_count,
				rv.terrain_revision, rv.tile_builds, rv.tiles_installed, rv._in_flight.size(), main.society_view.scenery._pending.size()])
			last = now
	if not frames.is_empty():
		var file := FileAccess.open(out_dir.path_join("frames.csv"), FileAccess.WRITE)
		file.store_line("lap,frame,distance,ms,tiles,vertices,revision,builds,installs,jobs,scenery_pending")
		for row in frames:
			file.store_csv_line(PackedStringArray(row))
