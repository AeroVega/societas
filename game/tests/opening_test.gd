# The opening, from the title to the first moment in Part One, run by tools/smoke-test.ps1:
#   godot --headless --path game --script res://tests/opening_test.gd
# The menu and going back; that nothing is made before the player confirms; that a watched, a
# skipped and a reduced-motion formation hand over the same planet, byte for byte, with no time
# passed; that a load plays no film; and that repeated games leave nothing behind.
extends SceneTree

const SMALL := {"size": "small", "day_length": "locked", "tilt": "steep", "orbit": "warm", "year_length": "short", "oceans": "dry"}

var game: Node
var failures := 0


func _initialize() -> void:
	_run.call_deferred()


func _check(ok: bool, what: String) -> void:
	print(("  ok    " if ok else "  FAIL  ") + what)
	if not ok:
		failures += 1


func _until(cond: Callable, seconds := 40.0) -> bool:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		if cond.call():
			return true
		await process_frame
	return false


func _press(action: String) -> void:
	for down in [true, false]:
		var e := InputEventAction.new()
		e.action = action
		e.pressed = down
		Input.parse_input_event(e)
		await process_frame


func _escape() -> void:
	for down in [true, false]:
		var e := InputEventKey.new()
		e.physical_keycode = KEY_ESCAPE
		e.keycode = KEY_ESCAPE
		e.pressed = down
		Input.parse_input_event(e)
		await process_frame


func _scene(path: String) -> bool:
	return await _until(func(): return current_scene != null and current_scene.scene_file_path == path and current_scene.is_node_ready(), 20.0)


# From the title to a confirmed planet, through the real screen. how: watch, skip (Esc), reduced, off.
func _new_game(how: String, seed_no: int, axes := {}, start := 0) -> Dictionary:
	game.settings.reduce_motion = how == "reduced"
	game.settings.formation_film = how != "off"
	game.go_to_new_game()
	await _scene(game.NEW_GAME_SCENE)
	var page = current_scene
	page._seed.value = seed_no
	page._start.select(start)
	page._update_start()
	var chosen := 0
	for axis in axes:
		for a in page._table:
			if a["id"] == axis:
				for i in (a["options"] as Array).size():
					if a["options"][i]["id"] == axes[axis]:
						page._choose(axis, i)
						chosen += 1
	if chosen != axes.size():
		_check(false, "every asked preset exists (%d of %d)" % [chosen, axes.size()])
	page._create()
	page._create()   # a second press does nothing
	var film = game.formation
	var cues: Dictionary = film._said   # outlives the film
	var began := Time.get_ticks_msec()
	if how == "watch":
		Engine.time_scale = 5.0
	elif how == "skip":
		await _until(func(): return film.t > 0.3)
		await _escape()
		_check(film.skipped, "Esc skips the film")
	# The last picture before the hand-over: the planet is shown and still held.
	await _until(func(): return film._taken and film.t > film.BARE_FROM)
	var main = current_scene
	var out := {"held": main.state.get("held", false), "tick": int(main.state.get("tick", -1)), "bytes": main.sim.save_bytes()}
	await _until(func(): return not game.forming())
	Engine.time_scale = 1.0
	out["seconds"] = (Time.get_ticks_msec() - began) / 1000.0
	await process_frame
	await process_frame
	out["clean"] = game.stage == null and root.find_children("*", "FormationFilm", false, false).is_empty() and Engine.max_fps == 0
	out["camera"] = main.rig.camera.current and main.get_node("UI").visible and main.world_root.visible
	out["runs"] = await _until(func(): return int(main.state.get("tick", 0)) > 0 and not main.state.get("held", true), 10.0)
	main.sim.set_paused(true)
	out["serial"] = int(main.state.get("planet_serial", 0))
	var late := cues.keys().filter(func(cue): return cue in ["first", "second", "fall", "giant", "reveal"])
	_check(cues.has("end") and late.size() == (5 if how == "watch" else 0), "%s: the cues given are %s" % [how, cues.keys()])
	return out


func _title() -> void:
	if current_scene != null and current_scene.has_method("quit_to_title"):
		current_scene.quit_to_title()
	else:
		game.go_to_title()
	await _scene(game.TITLE_SCENE)


# The mark is put together from its parts, and each is in its place before the picture they were
# cut from takes over.
func _check_mark(mark: Emblem) -> void:
	_check(mark._making != null and mark._making.visible and mark._whole.modulate.a == 0.0, "the mark is put together from its parts")
	if mark._making == null:
		return
	var kinds := {}
	var last := 0.0
	for p in mark._parts + mark._letters:
		kinds[p.kind] = kinds.get(p.kind, 0) + 1
		last = maxf(last, p.start + p.length)
	for n in mark._nodes:
		last = maxf(last, n.start + 1.35)
	_check(kinds.size() == 5 and mark._letters.size() == 8 and mark._planets.size() == 3 and mark._nodes.size() > 100,
		"with its leaves, bushes, stones, windows and letters (%s)" % kinds)
	_check(last <= Emblem.WHOLE_AT and Emblem.RIVER_TO <= Emblem.WHOLE_AT and Emblem.ORBIT_TO <= Emblem.WHOLE_AT,
		"and all of it is in place in time (%.2f of %.2f s)" % [last, Emblem.WHOLE_AT])


func _run() -> void:
	game = root.get_node("Game")
	print("Societas opening test")
	# As a player's run, but with saves and settings of its own.
	game.automated = false
	game.save_dir = "user://test_saves/opening_%d/" % OS.get_process_id()
	game.settings_path = game.save_dir + "settings.cfg"
	game.returning_profile = false
	game._tutorial_saved = false
	game.settings.autosave_minutes = 0
	game.settings.reduce_motion = false
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(game.save_dir))

	game.go_to_title()
	await _scene(game.TITLE_SCENE)
	var title = current_scene
	_check(title._splash >= 0.0, "the first title opens with the splash")
	_check(title._preparing.visible and title._preparing.text.contains("first launch"), "explain a long launch with the first frame of the mark")
	_check_mark(title._emblem)
	var backstage = load("res://scripts/opening/backstage.gd")
	title._splash = Emblem.LENGTH
	title._process(0.016)
	_check(title._preparing.visible and backstage.wait, "explain the wait before compiling shaders")
	_check(title._preparing.text.begins_with(backstage.phase()), "name the current preparation work")
	title._process(0.016)
	_check(title._preparing.visible and not backstage.wait, "keep the explanation up while preparing")
	await _escape()
	_check(not title._preparing.visible, "skipping clears the preparation message")
	_check(title._splash < 0.0 and current_scene == title, "any key passes the splash and does nothing else")
	_check(title._emblem._whole.modulate.a == 1.0 and not title._emblem._making.visible, "and leaves the mark whole")
	await _until(func(): return title._menu.modulate.a > 0.99, 5.0)
	var names: Array = title._menu.get_children().map(func(b): return b.text)
	_check(names.slice(-4) == ["New Game", "Load Game", "Options", "Quit"], "the menu holds %s" % ", ".join(names))
	_check(title._first.has_focus(), "the keyboard starts on the first item")
	var before = root.gui_get_focus_owner()
	await _press("ui_down")
	_check(root.gui_get_focus_owner() != before and title._menu.is_ancestor_of(root.gui_get_focus_owner()), "and moves down the menu")
	title._show_options()
	await process_frame
	await _escape()
	_check(not title._overlay.visible and title._menu.visible, "Esc closes a panel, back to the menu")
	_check(title.get_node("BuildLabel").text.begins_with("Build "), "the build is named")

	# The new-game page is the same place, and makes nothing by itself.
	var stage = game.stage
	game.go_to_new_game()
	await _scene(game.NEW_GAME_SCENE)
	await create_timer(0.3).timeout
	_check(game.stage == stage and is_instance_valid(stage), "the new-game page stands in the same field of rocks")
	_check(not game.forming() and game._pending.is_empty() and not "sim" in current_scene, "no planet is made before the player confirms")
	_check(current_scene._start.item_count == game.templates.size() + 2 and current_scene._table.size() == 6, "every start and all six axes are offered")
	_check(current_scene._curated_mode and current_scene._tutorial.button_pressed, "New Game offers the recommended world with Guided tutorial ON by default on a fresh profile")
	await _escape()
	await _scene(game.TITLE_SCENE)
	_check(game.stage == stage and current_scene._splash < 0.0, "going back returns to the title, without the splash")

	# The same settings, seen four ways.
	var watched := await _new_game("watch", 11, SMALL)
	_check(watched.held and watched.tick == 0, "through the film the planet waits at its first moment (tick %d)" % watched.tick)
	_check(watched.camera and watched.runs, "then the player has the camera, the interface and running time")
	_check(watched.clean, "and nothing of the film is left")
	var nodes := {}
	var others := {}
	for how in ["skip", "reduced", "off"]:
		await _title()
		others[how] = await _new_game(how, 11, SMALL)
		_check(others[how].bytes == watched.bytes and watched.bytes.size() > 1000,
			"%s: the same planet as the watched one, byte for byte (%d bytes)" % [how, watched.bytes.size()])
		_check(others[how].held and others[how].tick == 0 and others[how].clean and others[how].camera and others[how].runs, "%s: the same hand-over" % how)
		await process_frame
		nodes[how] = [Performance.get_monitor(Performance.OBJECT_NODE_COUNT), Performance.get_monitor(Performance.OBJECT_ORPHAN_NODE_COUNT)]
	_check(nodes.off[0] <= nodes.skip[0] + 40 and nodes.off[1] <= nodes.skip[1], "repeated games leave no nodes behind (%s)" % nodes)

	# A save made there loads straight in: no film, the same world.
	var main = current_scene
	await _until(func(): return main.state.get("paused", false), 10.0)
	await create_timer(0.3).timeout
	main.save_to_slot("Opening test")
	await _until(func(): return FileAccess.file_exists(game.slot_absolute_path("opening_test")), 10.0)
	var kept := SimCore.read_save_info(main.sim.save_bytes().slice(0, 8192))
	await _title()
	game.start_load("opening_test")
	await _scene(game.MAIN_SCENE)
	main = current_scene
	_check(not game.forming() and game.stage == null, "a load plays no film")
	await _until(func(): return main.planet_shown(), 30.0)
	_check(not main.state.get("held", false), "nor waits for one")
	var loaded := SimCore.read_save_info(main.sim.save_bytes().slice(0, 8192))
	_check(loaded.time_years == kept.time_years and loaded.time_years > 0.0 and loaded.summary == kept.summary,
		"with the saved world at its saved moment (%s, %.4f years)" % [loaded.summary, loaded.time_years])

	# Other planets: a template, and a blank slate on a large world.
	await _title()
	var other := await _new_game("skip", 11, {}, 1)
	_check(other.bytes != watched.bytes and other.held and other.clean, "a template's planet is handed over too")
	await _title()
	other = await _new_game("skip", 3, {"size": "super_earth", "oceans": "water_world"}, game.templates.size() + 1)
	_check(other.held and other.clean and other.runs, "and a blank slate's")

	# Curated ready-made world ("A World to Begin With"): returning profile & immediate Chronicles entry.
	await _title()
	game.returning_profile = false
	game._tutorial_saved = false
	game.go_to_new_game()
	await _scene(game.NEW_GAME_SCENE)
	var curated_ng = current_scene
	_check(curated_ng._curated_mode and not curated_ng._tutorial.button_pressed, "with existing saves on disk, New Game keeps Tutorial OFF by default until re-enabled")
	curated_ng._begin_curated()
	await _scene(game.MAIN_SCENE)
	main = current_scene
	var curated_ok := await _until(func(): return not main.curated_booting and main.locked() and main.play_mode() == 2 and main.planet_shown(), 45.0)
	await process_frame
	await process_frame
	_check(curated_ok and int(main.state.get("seed", -1)) == 7 and main.groups().size() >= 3,
		"the curated world enters Chronicles directly on Seed 7 with living communities")
	for _i in 300:
		if int(main.state["society"].get("attention", -1)) == 0:
			break
		await process_frame
	_check(int(main.state["society"].get("attention", -1)) == 0, "and nothing that happens there will stop time")
	_check(not main.ui.shell.guide.visible and main.ui.shell.showing() == "world",
		"turning Tutorial off allows immediate unrestricted Chronicles play")

	await _title()
	print("  film watched in %.1f s at five times the speed, skipped in %.1f s, reduced in %.1f s" % [watched.seconds, others.skip.seconds, others.reduced.seconds])
	var folder: String = ProjectSettings.globalize_path(game.save_dir)
	for file in DirAccess.get_files_at(folder):
		DirAccess.remove_absolute(folder.path_join(file))
	DirAccess.remove_absolute(folder.trim_suffix("/"))
	print("PASS" if failures == 0 else "FAILED: %d" % failures)
	await process_frame
	quit(0 if failures == 0 else 1)
