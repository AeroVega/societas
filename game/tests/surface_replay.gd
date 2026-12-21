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
		[390, "town", 0.0, 0.188, -0.14, 20.0],
		[450, "lane", 0.48, 0.47, -0.22, 24.0],
		[540, "ground", 1.0, 0.244, -2.62, 15.0],
		[590, "bank", 1.0, CameraRig.MIN_DIST * km, -3.08, 61.0],
		[700, "return", 1.0, 15.0, -2.26, 39.0],
		[870, "orbit", 1.0, 2.34 * km, -0.45, 90.0]]
	if mode == "detail":
		# The closest zoom, tilted low, for the surface detail (surface_detail.gdshaderinc): the town,
		# the fields toward the river and the bank by the crossing.
		var near := CameraRig.MIN_DIST * km
		stops = [
			[0, "close-town", 0.0, near, -0.14, 13.0],
			[60, "close-roofs", 0.0, near, 0.9, 38.0],
			[120, "close-fields", 0.35, near, -1.2, 11.0],
			[180, "close-bank", 1.0, near, -2.62, 12.0]]
	if mode == "biomes":
		_biome_stops()
	if mode == "play":
		main.sun_hold = Vector3.ZERO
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


# Sample the loaded world's own cover and climate. Choose a snowy boreal
# cell, a hot desert (prefer a village), and a lowland rainforest.
func _biome_stops() -> void:
	var a: PackedByteArray = main.sim.get_texture_a()
	var b: PackedByteArray = main.sim.get_texture_b()
	var d: PackedByteArray = main.sim.get_texture_d()
	var villages := {}
	for g in main.sim.get_groups():
		villages[g.cell] = main.society_view.village_site(g)
	var best := {}
	var scores := {}
	var labels := {4: "boreal", 10: "desert", 14: "rainforest"}
	for i in int(main.state.cell_count):
		var biome := roundi(b.decode_half(i * 8))
		if not labels.has(biome):
			continue
		var height := a.decode_half(i * 8) - float(main.state.params.ocean_level_m)
		if height < 50.0:
			continue
		var score := -absf(height - 280.0) * 0.0001
		if biome == 4:
			var hemisphere := signf(main.sim.cell_center(i).y)
			score += a.decode_half(i * 8 + 6) + d.decode_half(i * 8 + 6) * main.globe.season_cos * hemisphere
		elif biome == 10 and villages.has(i):
			score += 1.0
		if score > scores.get(biome, -INF):
			best[biome] = i
			scores[biome] = score
	stops.clear()
	for biome in labels:
		_check(best.has(biome), "fixture contains " + labels[biome])
		if best.has(biome):
			var i: int = best[biome]
			var target: Vector3 = villages[i] if biome == 10 and villages.has(i) else main.sim.cell_center(i)
			print("SURFACE biome ", labels[biome], " cell ", i, " score ", scores[biome])
			stops.append([stops.size(), labels[biome], 0.0, 0.285, 0.55, 31.0, target])


func _pose(frame: int) -> void:
	if mode == "biomes":
		if frame < stops.size():
			var target: Vector3 = stops[frame][6]
			var basis := RegionView.frame_at(target)
			main.sun_hold = (target * 0.55 - basis[1] * 0.8 + basis[2] * 0.27).normalized()
			rig.frame(target, stops[frame][3] / km, stops[frame][4], deg_to_rad(stops[frame][5]))
		return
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
	var poses := FileAccess.open(out_dir.path_join("poses.csv"), FileAccess.WRITE)
	poses.store_line("frame,name,tick,target,range_km,bearing,tilt,fov,sun,origin,camera,tiles,vertices,settled")
	for stop in stops.slice(0, 2 if mode == "overlays" else (stops.size() if mode == "detail" else 8)):
		_pose(stop[0])
		print("SURFACE loading ", stop[1])
		var stable := 0
		for j in 650:
			await tree.process_frame
			var places = main.society_view.places
			var ready := not rv._terrain_vis or rv.is_settled()
			if rv.close:
				ready = ready and _idle(places, IDLE_PROPS.places) and places._task < 0 and (places._chunks.is_empty() or places._upgraded_l6_set.is_empty())
			stable = stable + 1 if ready else 0
			if j >= 36 and stable >= 14 and (not rv.low or _idle(main.society_view.scenery, IDLE_PROPS.scenery)):
				break
		_check(not rv._terrain_vis or rv.is_settled(), "terrain settled at " + stop[1])
		_pose(stop[0])
		main.society_view.crossings._refresh()
		await tree.process_frame
		print("SURFACE ", stop[1], " ", rv._active_nodes.size(), " tiles ", rv.mesh_vertex_count,
			" vertices ", rv.tiles_installed, " installs, settled ", rv.is_settled(), " tilt ", rad_to_deg(rig.tilt_at(rig.dist)))
		await _shoot(stop[1])
		if mode == "detail":
			# The same frame without the close-range textures, for a like-for-like comparison.
			RenderingServer.global_shader_parameter_set("u_surface_detail", 0.0)
			await _shoot(stop[1] + "-plain")
			RenderingServer.global_shader_parameter_set("u_surface_detail", GraphicsQuality.value("surface_detail"))
		poses.store_csv_line(PackedStringArray([stop[0], stop[1], main.state.tick, rig.target, rig.dist * km,
			rig.heading, rad_to_deg(rig.tilt_at(rig.dist)), rig.camera.fov, main.sun_direction, rig.world_origin,
			rig.camera.global_transform, rv._active_nodes.size(), rv.mesh_vertex_count, rv.is_settled()]))
		if stop[1] == "bank":
			_probe()
			if Game.world_surface:
				_edges()
		if stop[1] == "region":
			for layer in [1, Globe.KNOWLEDGE, Globe.SOCIETY, 0]:
				main.set_overlay(layer)
				if Globe.is_society(layer):
					# The map is built by a worker. Selecting the layer does
					# not mean its texture has been uploaded yet.
					var deadline := Time.get_ticks_msec() + 10000
					while (main._society_task >= 0 or main._society_tex == null or main._society_view_built != layer - Globe.SOCIETY) and Time.get_ticks_msec() < deadline:
						await tree.process_frame
					_check(main._society_task < 0 and main._society_tex != null and main._society_view_built == layer - Globe.SOCIETY, "population texture ready")
				for i in 5:
					await tree.process_frame
				_check(main.globe.overlay == layer, "overlay %d" % layer)
				if layer != 0:
					await _shoot("overlay%d" % layer)
		if stop[1] == "town":
			_check_site()
			var audit = load("res://scripts/playtest_shots.gd").new()
			audit.main = main
			audit.tree = tree
			audit._audit("town", 0.15)
			var layout: Dictionary = main.society_view.places._village_layouts.get(site_id, {})
			print("SURFACE homes ", layout.get("homes", []).size())


# Test the settlement against the water beside it, not the crossing which
# may be kilometres upstream. Report displayed metres, not flood predictions.
func _check_site() -> void:
	for g in main.sim.get_groups():
		if g.id != site_id:
			continue
		_check(main.society_view.village_site(g) == site, "same village site at orbit and town")
		var water: Array = main.sim.river_nearest(site)
		print("SURFACE site cell ", g.cell, " above_flood ", g.above_flood, " gap km ", water[0])
		if water[4] >= 0:
			var points := PackedVector3Array([site, water[2]])
			var radii: PackedFloat64Array = main.sim.land_samples(rv.center, rv.radius_km, points, main.globe.exaggeration_now)[2]
			print("SURFACE yard above channel m ", (radii[0] - radii[1]) * km * 1000.0)
		return
	_fail("missing settlement at town")


# Check the first hit separately from the camera fallback. Reprojection
# includes the public API's float32 conversion of a unit planet direction.
func _probe() -> void:
	var cam := rig.camera
	var size := cam.get_viewport().get_visible_rect().size
	var clearance := INF
	var max_error := 0.0
	var hits := 0
	var picked := 0
	for i in 9:
		for j in 9:
			var pixel := size * Vector2(i / 8.0, j / 8.0)
			var p := cam.project_position(pixel, cam.near) + rig.world_origin
			clearance = minf(clearance, (p - rig.surface_at(p.normalized())).dot(p.normalized()) * km * 1000.0)
			if main.sim.surface_hit(rig.world_origin, cam.project_ray_origin(pixel), cam.project_ray_normal(pixel),
					main.globe.exaggeration_now, cam.far) != Vector3.ZERO:
				hits += 1
			var d := rig.pick(pixel)
			if d != Vector3.ZERO:
				picked += 1
				max_error = maxf(max_error, rig.screen_point(rig.surface_at(d)).distance_to(pixel))
	print("SURFACE bank grid 81 hits ", hits, " picks ", picked, " max pixels ", max_error, " min near clearance m ", clearance)
	_check(clearance > 0.0 and picked == 81, "bank clearance and picks")
	if Game.world_surface:
		_check(hits == 81, "bank triangle hits")
	var section := PackedVector3Array()
	for offset in [-0.032, -0.010, 0.0, 0.010, 0.032]:
		var lateral: float = signf(offset) * (span.half_km + absf(offset))
		section.append((centre + span.across * lateral / km).normalized())
	var radii: PackedFloat64Array = main.sim.land_samples(rv.center, rv.radius_km, section, main.globe.exaggeration_now)[2]
	var heights := []
	for r in radii:
		heights.append(snappedf((r - radii[2]) * km * 1000.0, 0.01))
	print("SURFACE cross section m ", heights, " trail points ", rv._material.get_shader_parameter("approach_count"))


func _edges() -> void:
	var knots := {}
	var paired := 0
	var mixed := 0
	var worst := 0.0
	var finest := 0
	for e in rv._tile_entries:
		if e.level < 6:
			continue
		finest = maxi(finest, e.level)
		var vertices: PackedVector3Array = e.arrays[Mesh.ARRAY_VERTEX]
		var n: int = e.side - 1
		for edge in 4:
			for i in n:
				var x: int = [i, n, n - i, 0][edge]
				var y: int = [0, i, n, n - i][edge]
				var key := Vector3i(e.face, (e.tx * n + x) << (16 - e.level), (e.ty * n + y) << (16 - e.level))
				var v := vertices[x + e.side * y]
				if knots.has(key):
					var a: Array = knots[key]
					paired += 1
					mixed += int(a[2] != e.level)
					var delta: Vector3 = (a[0] - e.anchor) + (a[1] - v)
					worst = maxf(worst, delta.length() * km * 1000.0)
				else:
					knots[key] = [e.anchor, v, e.level]
	print("SURFACE seams paired ", paired, " mixed ", mixed, " worst m ", worst, " finest ", finest)
	_check(mixed > 0 and worst < 0.05, "coincident edge samples within 5 cm")


func _bottom_clearance() -> float:
	var cam := rig.camera
	var size := cam.get_viewport().get_visible_rect().size
	var gap := INF
	for i in 9:
		var p := cam.project_position(size * Vector2(i / 8.0, 1.0), cam.near) + rig.world_origin
		gap = minf(gap, (p - rig.surface_at(p.normalized())).dot(p.normalized()) * km * 1000.0)
	return gap


func _fly() -> void:
	var minimum := INF
	var worst := -1
	var clips := 0
	for lap in (2 if mode == "timing" else 1):
		var last := Time.get_ticks_usec()
		for i in 871:
			_pose(i)
			await tree.process_frame
			if mode == "clip":
				await _shoot("%04d" % i)
				if rig.dist < 0.001:
					var gap := _bottom_clearance()
					if gap < minimum:
						minimum = gap
						worst = i
					clips += int(gap <= 0.0)
				continue
			var now := Time.get_ticks_usec()
			frames.append([lap, i, rig.dist, (now - last) * 0.001, rv._active_nodes.size(), rv.mesh_vertex_count,
				rv.terrain_revision, rv.tile_builds, rv.tiles_installed, rv._in_flight.size(), main.society_view.scenery._pending.size()])
			last = now
	if mode == "clip":
		print("SURFACE bottom edge minimum m ", minimum, " frame ", worst, " clipped frames ", clips)
		_check(clips == 0, "near plane above ground through flight")
	if not frames.is_empty():
		var file := FileAccess.open(out_dir.path_join("frames.csv"), FileAccess.WRITE)
		file.store_line("lap,frame,distance,ms,tiles,vertices,revision,builds,installs,jobs,scenery_pending")
		for row in frames:
			file.store_csv_line(PackedStringArray(row))
