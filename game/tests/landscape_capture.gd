extends RefCounted

var world: Node
var tree: SceneTree
var out: String
var reports := {}
var mode: String

func run(main: Node, output: String, save: String, reference: String, capture_mode: String) -> int:
	world = main
	tree = main.get_tree()
	out = output
	mode = capture_mode
	DirAccess.make_dir_recursive_absolute(out)
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	Engine.max_fps = 0
	world._autosave.stop()
	if save == "":
		await _prepare_world()
	else:
		var bytes := FileAccess.get_file_as_bytes(save)
		if bytes.is_empty():
			printerr("Could not read ", save)
			return 1
		print("Loading landscape save ", save, " (", bytes.size(), " bytes)")
		world.sim.load_bytes(bytes)
		world.set_paused(true)
		world._forget_planet()
	var deadline := Time.get_ticks_msec() + 20000
	while not world.state.get("locked", false) or world.state.get("busy", true):
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("Save did not open in Part 2: ", world.state.get("message", ""))
			return 1
	print("World ready at year ", world.state.era_years)
	var rv = world.region_view
	rv.enter(false)
	if mode != "badges":
		world.ui.hide()
	while rv.side <= 0 or world.society_view.river_mask.is_empty():
		await tree.process_frame
		if Time.get_ticks_msec() >= deadline:
			printerr("No river mask for the loaded homeland")
			return 1
	print("LANDSCAPE SAVE ", world.state.seed, " year ", world.state.era_years, " build ", world.sim.build_info())
	var view = world.society_view
	if mode == "badges":
		return await watch_trouble()
	for node in [view._overlay.get_parent(), view._routes, view.trade]:
		node.hide()
	world.set_process_input(false)
	reports["seed"] = world.state.seed
	reports["year"] = world.state.era_years
	reports["build"] = SimCore.build_info()
	reports["viewport"] = str(world.get_viewport().get_visible_rect().size)
	var rivers: Dictionary = world.sim.get_rivers()
	var from: PackedVector3Array = rivers.from
	var to: PackedVector3Array = rivers.to
	var incoming := {}
	var junction := -1
	var junction_score := 0.0
	var mouth := -1
	var mouth_score := 0.0
	for i in from.size():
		if rivers.mouth[i] == 0:
			if not incoming.has(to[i]):
				incoming[to[i]] = []
			incoming[to[i]].append(i)
		elif from[i].angle_to(rv.center) < rv.angle() * 0.82 and rivers.flow_km3[i] > mouth_score:
			mouth = i
			mouth_score = rivers.flow_km3[i]
	for i in from.size():
		var arms: Array = incoming.get(from[i], [])
		if arms.size() < 2 or from[i].angle_to(rv.center) > rv.angle() * 0.82:
			continue
		var score := float(rivers.flow_km3[arms[0]]) * float(rivers.flow_km3[arms[1]])
		if score > junction_score:
			junction = i
			junction_score = score
	print("LANDSCAPE reaches=", from.size(), " junction=", junction, " mouth=", mouth)
	if junction < 0 or mouth < 0:
		printerr("The homeland needs both a confluence and a river mouth")
		return 1
	if mode != "timing":
		var arm: int = incoming[from[junction]][0]
		var frame: Array = rv.frame_at(from[junction])
		var aim := (from[arm] - from[junction]).normalized()
		var head := atan2(aim.dot(frame[2]), aim.dot(frame[1]))
		await shot("confluence", from[junction], 0.005, head, 63.0)
		await shot("confluence-oblique", from[junction], 0.005, head + 1.6, 30.0)
	if mode != "timing":
		var at := from[mouth].slerp(to[mouth], 0.55)
		var frame: Array = rv.frame_at(at)
		var aim := (to[mouth] - at).normalized()
		await shot("mouth", at, 0.008, atan2(aim.dot(frame[2]), aim.dot(frame[1])), 63.0)
	var town := biggest_town()
	var forest := town
	set_camera(town, 0.038, 0.9, 63.0)
	await tree.create_timer(3.0).timeout
	var most := 0
	for tile in view.scenery._tiles.values():
		var count := 0
		for item in tile.items:
			if String(item).begins_with("tree_"):
				count += tile.items[item].size()
		if count > most and town.angle_to(tile.centre) < 0.036:
			most = count
			forest = tile.centre
	if reference != "":
		var baseline = JSON.parse_string(FileAccess.get_file_as_string(reference))
		if not baseline is Dictionary or not baseline.has("places"):
			printerr("Camera reference could not be read: ", reference)
			return 1
		town = str_to_var("Vector3" + baseline.places.town)
		forest = str_to_var("Vector3" + baseline.places.forest)
	reports["places"] = {"town": str(town), "forest": str(forest)}
	if mode != "stills":
		await pullback("town", town)
		await pullback("forest", forest)
	var file := FileAccess.open(out.path_join("frames.json"), FileAccess.WRITE)
	file.store_string(JSON.stringify(reports, "  "))
	return 0

func biggest_town() -> Vector3:
	var at: Vector3 = world.state["species"]["direction"]
	var most := 0.0
	for group in world.state["society"]["groups"]:
		if int(group.get("home", 0)) == PlacesView.Home.VILLAGE and float(group["population"]) > most:
			at = group["direction"]
			most = float(group["population"])
	return at


func watch_trouble() -> int:
	# Other milestones use their normal bell setting. Suppress those stops for
	# this recording so the camera and clock can be checked through food trouble.
	Game.set_setting("attention", 0)
	var rv: RegionView = world.region_view
	var view = world.society_view
	var watched := biggest_town()
	set_camera(watched, 0.018, 0.9, 55.0)
	var selected: int = world.selected_cell
	var speed: int = world.part2_speed(30.0)
	world.set_speed(speed)
	world.set_paused(false)
	var seen := {}
	var before: Dictionary = view.town_troubles(world.state.get("society", {}))
	var final: Dictionary
	var deadline := Time.get_ticks_msec() + 24000
	while Time.get_ticks_msec() < deadline:
		await tree.process_frame
		var current: Dictionary = view.town_troubles(world.state.get("society", {}))
		for id in current:
			var trouble: Dictionary = current[id]
			if watched.angle_to(trouble["group"]["direction"]) < 0.035:
				continue
			var stage: int = trouble["stage"]
			var previous: Dictionary = before.get(id, {})
			if previous.get("stage", 0) != stage and not seen.has(stage) and (stage == 1 or seen.has(1)):
				seen[stage] = world.state["era_years"]
				final = trouble
		before = current
		if seen.size() == 2:
			break
	var clock_held: bool = not world.state.get("paused", true) and int(world.state["speed_index"]) == speed
	var view_held: bool = rv.target.is_equal_approx(watched) and world.selected_cell == selected 		and is_equal_approx(rv.dist, 0.018) and is_equal_approx(rv.heading, 0.9)
	print("Landscape trouble stages and years ", seen, ", clock held ", clock_held, ", view held ", view_held)
	if final.is_empty():
		return 1
	world.set_speed(world.part2_speed(1.0))
	set_camera(view.village_site(final["group"]), 0.038, 0.9, 55.0)
	await tree.create_timer(0.25).timeout
	await RenderingServer.frame_post_draw
	world.get_viewport().get_texture().get_image().save_png(out.path_join("town-badges.png"))
	var badge: Dictionary = view._trouble_badges.get(final["group"]["id"], {})
	if not badge.is_empty():
		var button: Button = badge["button"]
		world.ui.part2.show_tip_at(button.get_global_rect().get_center())
		await RenderingServer.frame_post_draw
		world.get_viewport().get_texture().get_image().save_png(out.path_join("town-badge-explanation.png"))
	return 0 if seen.size() == 2 and clock_held and view_held else 1


func _prepare_world() -> void:
	Game.set_setting("attention", 0)
	world.begin_age_of_life()
	while not world.film.playing:
		await tree.process_frame
	world.film.skip()
	world.film._finish()
	await tree.process_frame
	if world.name_dialog.is_open:
		world.name_dialog._edit.text = "Landscape"
		world.name_dialog._confirm()
	world.set_speed(world.part2_speed(30.0))
	world.set_paused(false)
	while world.state.get("era_years", 0.0) < 400.0:
		await tree.process_frame
	world.set_paused(true)
	while not world.state.get("paused", false):
		await tree.process_frame
	var f := FileAccess.open(out.path_join("landscape.societas"), FileAccess.WRITE)
	f.store_buffer(world.sim.save_bytes())


func set_camera(at: Vector3, dist: float, heading: float, tilt: float) -> void:
	var rv = world.region_view
	rv.look_at_place(at)
	rv.dist = dist
	rv._target_dist = dist
	rv.heading = heading
	rv.tilt = deg_to_rad(tilt)
	rv._apply()

func shot(name: String, at: Vector3, dist: float, heading: float, tilt: float) -> void:
	set_camera(at, dist, heading, tilt)
	await tree.create_timer(2.0).timeout
	await RenderingServer.frame_post_draw
	world.get_viewport().get_texture().get_image().save_png(out.path_join(name + ".png"))

func pullback(name: String, at: Vector3) -> void:
	set_camera(at, 0.004, 0.9, 63.0)
	await tree.create_timer(3.0).timeout
	if mode != "clip":
		var start := Time.get_ticks_usec()
		var last := start
		var frames := []
		while true:
			await tree.process_frame
			var now := Time.get_ticks_usec()
			var sec := (now - start) / 1000000.0
			var d := lerpf(0.004, 0.10, clampf(sec / 15.0, 0.0, 1.0))
			set_camera(at, d, 0.9, 63.0)
			frames.append([(now - last) / 1000.0, d])
			last = now
			if sec >= 15.0:
				break
		reports[name] = frames
	if mode == "timing":
		return
	set_camera(at, 0.004, 0.9, 63.0)
	await tree.create_timer(2.0).timeout
	for i in 61:
		set_camera(at, lerpf(0.004, 0.10, i / 60.0), 0.9, 63.0)
		await tree.create_timer(0.09).timeout
		await RenderingServer.frame_post_draw
		var frame := world.get_viewport().get_texture().get_image()
		frame.resize(1280, roundi(1280.0 * frame.get_height() / frame.get_width()), Image.INTERPOLATE_BILINEAR)
		frame.save_jpg(out.path_join("%s-%02d.jpg" % [name, i]), 0.90)
