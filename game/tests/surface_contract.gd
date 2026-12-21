# Exercise both presentations with identical authoritative inputs. No live
# runner or user save directory. A failed load must not count as equality.
extends SceneTree

var failed := false


func _check(ok: bool, message: String) -> void:
	if not ok:
		failed = true
		printerr("FAIL ", message)


func _initialize() -> void:
	_verify.call_deferred()


func _verify() -> void:
	_partial_cut()
	var paths := OS.get_cmdline_user_args()
	_check(not paths.is_empty(), "supply a Part 2 save")
	for path in paths:
		var data := FileAccess.get_file_as_bytes(path)
		var old := _run(data, false)
		var current := _run(data, true)
		var same := old.size() > 1000 and old == current
		print("SURFACE ", path.get_file(), " saved bytes ", current.size(), " identical ", same)
		_check(same, "world changed with presentation")
		if not current.is_empty():
			var restored := SimCore.new()
			restored.load_bytes(current)
			restored.run_ticks_now(0)
			restored.fetch_snapshot()
			_check(restored.get_state().get("locked", false), "command result must load")
	print("SURFACE CONTRACT ", "FAIL" if failed else "PASS")
	quit(int(failed))


# Finish descendants before one missing parent. No publication can
# uncover a hole, overlap its parent or split beside a coarser neighbour.
func _partial_cut() -> void:
	var sim := SimCore.new()
	var region = load("res://scripts/region_view.gd")
	var root: int = region.tile_key(0, 6, 32, 32)
	var focus: Vector3 = region._cube_tile_center_dir(0, 6, 32, 32)
	var roots := PackedInt64Array([root])
	var ready := PackedInt64Array()
	var request := sim.surface_cut(roots, ready, focus, 0.00002)
	_check(request[0] == roots and request[1].size() > 4, "request fine levels while retaining the root")
	var children := PackedInt64Array()
	for key in request[1]:
		if region.key_level(key) == 7:
			children.append(key)
		else:
			ready.append(key)
	_check(children.size() == 4, "four children")
	if children.size() != 4:
		return
	for i in 3:
		ready.append(children[i])
	var partial := sim.surface_cut(roots, ready, focus, 0.00002)
	_check(partial[0] == roots, "hold partial sibling set")
	roots.append(region.tile_key(0, 6, 31, 32))
	ready.append(children[3])
	var published := sim.surface_cut(roots, ready, focus, 0.00002)
	var area := 0.0
	for key in published[0]:
		var level: int = region.key_level(key)
		area += pow(0.25, level - 6)
		if level > 6 and region.key_tx(key) == (32 << (level - 6)):
			_check(level == 7, "2 to 1 edge at the unrefined neighbour")
	_check(area == 2.0 and not published[0].has(root), "complete disjoint cut")
	_check(sim.surface_cut(roots, ready, focus, 1.0)[0].size() == 2, "coarsen on ascent")


# Compare the shader's packed taper with the mask that places models and
# carves terrain. Sample inside long segments to avoid junctions.
func _check_channel_widths(sim: SimCore, gpu: Dictionary, km: float) -> void:
	if gpu.empty:
		_check(false, "missing river geometry in the fixture's home region")
		return
	var grid: PackedFloat32Array = gpu.grid_img.get_data().to_float32_array()
	var data: PackedFloat32Array = gpu.segs_img.get_data().to_float32_array()
	var seen := {}
	var checked := 0
	for cell in range(0, grid.size(), 2):
		for i in int(grid[cell + 1]):
			var entry := 4 * (int(grid[cell]) + i)
			var delta := data[entry + 1]
			var index := 4 * int(data[entry])
			if absf(delta) < 0.003 or seen.has(index):
				continue
			seen[index] = true
			var a := Vector2(data[index], data[index + 1])
			var b := Vector2(data[index + 2], data[index + 3])
			if a.distance_to(b) < 0.3:
				continue
			for t in [0.25, 0.75]:
				var dir := RiverMask.dir_of_frame(a.lerp(b, t), gpu.up, gpu.north, gpu.east, km)
				var hit := sim.river_nearest(dir)
				if hit[4] != int(data[index + 5]):
					continue
				var expected: float = data[index + 4] - maxf(delta, 0.0) + t * delta
				_check(absf(hit[3] - expected) < 0.001, "render and placement radii agree within one metre")
				checked += 1
			if checked >= 32:
				print("SURFACE channel radius samples ", checked)
				return
	_check(checked > 0, "sampled a tapered river segment")


func _run(data: PackedByteArray, replacement: bool) -> PackedByteArray:
	var sim := SimCore.new()
	sim.load_bytes(data)
	sim.set_paused(true)
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	var state := sim.get_state()
	if not state.get("locked", false):
		_check(false, "could not load Part 2 save")
		return PackedByteArray()
	var home: Vector3 = state.species.direction
	var km: float = state.params.radius_km
	sim.set_view(home, 0.002)
	sim.set_attention(0)
	var rivers := sim.build_river_geometry(1, km, home, 500, replacement)
	sim.sync_land_sites(state.society.land_serial, state.society.river_moves_made)
	if replacement:
		_check(sim.basin_map() != null, "missing drainage map")
		_check_channel_widths(sim, rivers.gpu, km)
	var level := 16 if replacement else 6
	var fc: Array = load("res://scripts/globe.gd")._cube_face_uv(home)
	var n := 1 << level
	var x := clampi(floori((fc[1] + 1.0) * n * 0.5), 0, n - 1)
	var y := clampi(floori((fc[2] + 1.0) * n * 0.5), 0, n - 1)
	var tile := sim.build_terrain_tile_arrays(fc[0], level, x, y, 41, 12.0, replacement)
	_check(tile.has("arrays"), "home tile")
	sim.commit_terrain_tiles(PackedInt32Array([fc[0]]), PackedInt32Array([level]), PackedInt32Array([x]), PackedInt32Array([y]))
	var ground := sim.land_samples(home, 350, PackedVector3Array([home]), 12.0)
	print("SURFACE level ", level, " home radius ", ground[2][0])
	sim.rain(state.species.get("plain_direction", home))
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	var paid: float = state.society.mana - sim.get_state().society.mana
	_check(paid > 0 and not sim.get_weather_traces().is_empty(), "paid rain")
	sim.set_speed(SimCore.society_rules().speeds.size() - 1)
	sim.set_paused(false)
	sim.run_ticks_now(4)
	sim.set_paused(true)
	sim.run_ticks_now(0)
	sim.fetch_snapshot()
	print("SURFACE rain mana ", paid, " ticks ", state.tick, " to ", sim.get_state().tick)
	_check(sim.get_state().tick == state.tick + 4, "four fixed ticks")
	return sim.save_bytes()
