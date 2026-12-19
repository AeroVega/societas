# Matched landscape captures and settled frame times, using a paused save.
# --land-review=<directory> --save=<path> --group=1,2,largest [--timing]
# Add --season-close to --seasons for the original camera range.
# --sync-cost measures hot calls. --reload and --seasons run at the first numbered site.
extends "res://scripts/world_close_shots.gd"


func capture(scene: Node, opts: Dictionary) -> int:
	main = scene
	tree = main.get_tree()
	out_dir = opts["land-review"]
	DirAccess.make_dir_recursive_absolute(out_dir)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	if main._autosave:
		main._autosave.stop()
	if not await _load_save(opts.save):
		return 1
	_hide_hud()
	main.set_process_input(false)
	var groups: Array = main.sim.get_groups()
	print("LAND year ", main.state.era_years, " groups ", groups.size(), " people ", main.state.society.peoples.size())
	var file := FileAccess.open(out_dir.path_join("sites.tsv"), FileAccess.WRITE)
	file.store_line("id\tname\tpeople\tlevel\tpop\tway\tbiome\talt\tdegrees\tmm\triver\tcoast\tpractices\tx\ty\tz")
	for g in groups:
		var c: Dictionary = main.sim.cell_info(g.cell)
		file.store_line("%d\t%s\t%d\t%d\t%d\t%d\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%.8f\t%.8f\t%.8f" % [
			g.id, g.name, g.people, g.level, g.population, g.way, c.biome_name, c.elevation_m,
			c.annual_temperature_c, c.annual_precipitation_mm, int(g.on_river), int(g.fishing_water),
			g.practices, g.direction.x, g.direction.y, g.direction.z])
	file.close()
	if opts.has("sync-cost"):
		var sites_us := PackedInt64Array()
		var farms_us := PackedInt64Array()
		for i in 21:
			var t0 := Time.get_ticks_usec()
			main.sim.sync_land_sites(main.state.society.land_serial, main.state.society.river_moves_made)
			var mid := Time.get_ticks_usec()
			main.sim.sync_farm_layout()
			sites_us.append(mid - t0)
			farms_us.append(Time.get_ticks_usec() - mid)
		sites_us.sort()
		farms_us.sort()
		print("LAND cached sites / farms us median ", sites_us[10], " / ", farms_us[10])
	var passed := true
	for group in groups:
		if main.sim.cell_at(main.society_view.village_site(group)) != group.cell:
			print("LAND outside district ", group.id, " home ", group.cell, " above flood ", group.above_flood, " site ", main.society_view.village_site(group))
			passed = false
	print("LAND sites checked ", groups.size(), " passed ", passed)
	for id in String(opts.get("group", "")).split(",", false):
		if id == "largest":
			var biggest: Dictionary = groups[0]
			for candidate in groups:
				if candidate.population > biggest.population:
					biggest = candidate
			id = str(biggest.id)
			print("LAND largest ", biggest.name, " level ", biggest.level, " population ", biggest.population)
		var group: Dictionary = main.sim.get_group(int(id))
		if group.is_empty():
			return 2
		var centre: Vector3 = group.direction
		await _frame_and_settle(centre, 0.034, 0.35, 53.0)
		var site: Vector3 = main.society_view.village_site(group)
		print("LAND ", id, " site %.9f %.9f %.9f" % [site.x, site.y, site.z])
		var plan := _farm_record(group.cell)
		print("LAND ", id, " farm ", plan, " style ", main.society_view.people_look._pattern.get(group.people, -1))
		for view in ["region", "close", "fields", "street"]:
			if opts.has("street-only") and view != "street":
				continue
			if view == "close":
				await _frame_and_settle(site, 0.003, 0.35, 58.0)
			if view == "fields":
				await _frame_and_settle(site, 0.00024, 0.35, 39.0)
			if view == "street":
				if CameraRig.MIN_DIST > 0.00005:
					continue
				await _frame_and_settle(site, 0.000032, 0.35, 32.0)
			if opts.has("timing"):
				await _timing(id + "_" + view)
			await _shoot(id + "_" + view)
			if view == "street":
				var rig: CameraRig = main.rig
				print("LAND street ", rig.dist, " pivot ", rig._pivot, " position ", rig.camera.position, " site pixel ",
					rig.screen_point(rig.surface_at(site)), " homes ", main.society_view.places.town_layouts.get(group.id, {}).get("homes", []).size())
		if not _check_footprints():
			passed = false
		if opts.has("reload") and id == String(opts.group).get_slice(",", 0):
			await _frame_and_settle(site, 0.00024, 0.35, 39.0)
			var first := await _shoot(id + "_first")
			if not await _load_save(opts.save):
				return 3
			await _frame_and_settle(site, 0.00024, 0.35, 39.0)
			var second := await _shoot(id + "_reload")
			var loaded := _farm_record(group.cell)
			print("LAND loaded ", loaded)
			var same: bool = plan == loaded and site == main.society_view.village_site(group)
			print("LAND reload ", id, " same site and farm ", same, " image MAE ", _mean_abs_rgb_diff(first, second))
			if not same:
				passed = false
		if opts.has("seasons") and id == String(opts.group).get_slice(",", 0):
			if opts.has("season-close"):
				await _frame_and_settle(site, 0.003, 0.35, 58.0)
			else:
				await _frame_and_settle(site, 0.00024, 0.35, 39.0)
			var start := float(main.state.era_years)
			main.set_speed(main.part2_speed(0.25))
			for quarter in 5:
				var deadline := Time.get_ticks_msec() + 30000
				main.set_paused(false)
				while float(main.state.era_years) < start + 0.25 * quarter:
					await tree.process_frame
					if Time.get_ticks_msec() > deadline:
						main.set_paused(true)
						print("LAND season timeout ", main.state.era_years)
						return 5
				main.set_paused(true)
				await _settle()
				print("LAND season ", main.state.society.season, " year ", main.state.era_years)
				await _shoot(id + "_season_" + str(quarter))
	return 0 if passed else 6


# Verify building corners against the terrain shader's unconditional
# reservations. Read the submitted transforms and the actual GPU table.
func _check_footprints() -> bool:
	var places: PlacesView = main.society_view.places
	var tex: ImageTexture = main.sim.sync_farm_layout()
	var data := tex.get_image().get_data().to_float32_array()
	var land: PackedByteArray = main.sim.get_texture_g()
	var radius: float = main.state.params.radius_km
	var checked := 0
	var missed := 0
	for chunk in places._chunks:
		for key: String in chunk.items:
			if key.get_slice("/", 0) not in ["hut", "town_house", "quarters", "hall", "granary", "warehouse", "commons", "seats", "workshop", "early", "dock"]:
				continue
			var buf: PackedFloat32Array = chunk.items[key]
			var model: AABB = places._model_bounds[key]
			for i in range(0, buf.size(), 16):
				var xf := AssetClearance.transform_at(buf, i)
				xf.origin += chunk.centre  # a chunk stores its models about its centre
				var cell: int = main.sim.cell_at(xf.origin.normalized())
				if land[cell * 4 + 1] == 0 or land[cell * 4 + 1] > 191:
					continue
				var at := int(data[cell]) * 4
				if at == 0:
					missed += 1
					continue
				var core := Vector3(data[at + 4], data[at + 5], data[at + 6])
				var bounds := xf * model
				checked += 1
				for k in 8:
					var corner := bounds.get_endpoint(k).normalized()
					if corner.distance_to(core) * radius <= data[at + 7]:
						continue
					var reserved := false
					for disk in int(data[at + 19]):
						var j := at + 20 + disk * 4
						if corner.distance_to(Vector3(data[j], data[j+1], data[j+2])) * radius <= data[j+3]:
							reserved = true
							break
					if not reserved:
						if missed < 3:
							print("LAND uncovered ", key, " at ", cell, " radius ", corner.distance_to(core) * radius)
						missed += 1
						break
	print("LAND protected buildings ", checked, " missed ", missed)
	return missed == 0


func _farm_record(cell: int) -> PackedFloat32Array:
	var tex: ImageTexture = main.sim.sync_farm_layout()
	var data := tex.get_image().get_data().to_float32_array()
	var start := int(data[cell]) * 4
	return data.slice(start, start + 16)


# Scenery retains a queue of out-of-range tiles. Wait for visible
# layouts and uploads, with a bounded warmup for the camera cut.
func _settle() -> void:
	var places: PlacesView = main.society_view.places
	for i in 750:
		await tree.process_frame
		if i > 80 and main.region_view.is_settled() and places._task < 0 and _idle(places, IDLE_PROPS.places):
			return
	print("LAND settle limit")


func _timing(label: String) -> void:
	var times := PackedFloat64Array()
	for i in 150:
		var start := Time.get_ticks_usec()
		await tree.process_frame
		if i >= 30:
			times.append((Time.get_ticks_usec() - start) / 1000.0)
	times.sort()
	print("LAND ", label, " p50 %.2f p95 %.2f max %.2f ms" % [times[60], times[114], times[-1]])
