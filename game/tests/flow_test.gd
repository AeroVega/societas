# A scripted walk through the play scene (run by tools/smoke-test.ps1 with
# --flow): geological time, undo, named save slots, loading a slot and a
# sprint 1 (version 1) save, and the autosave rotation. Prints each check and
# quits with exit code 0 when all pass.
extends RefCounted

var main: Node
var tree: SceneTree
var _failures := 0


func _check(ok: bool, what: String) -> void:
	print(("  ok    " if ok else "  FAIL  ") + what)
	if not ok:
		_failures += 1


func _wait_for(cond: Callable, seconds := 30.0) -> bool:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		await tree.process_frame
		if cond.call():
			return true
	return false


func run(main_node: Node) -> int:
	main = main_node
	tree = main.get_tree()
	print("Societas flow test")
	# A private save folder and settings file: the player's own are never touched.
	Game.save_dir = "user://test_saves/"
	Game.settings_path = "user://test_settings.cfg"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(Game.save_dir))
	for slot in ["flow_test", "sprint_1_save", "near_life", Game.AUTOSAVE_SLOT, Game.AUTOSAVE_PREVIOUS_SLOT]:
		DirAccess.remove_absolute(Game.slot_absolute_path(slot))

	# Geological time and a nudge.
	main.set_speed(10)
	main.set_params({"orbit_ratio": 1.02})
	await _wait_for(func(): return main.state.get("time_years", 0.0) > 2e5)
	_check(main.state.get("annual_climate", false), "annual climate at 1 million years per second")
	_check(absf(main.state["params"]["orbit_ratio"] - 1.02) < 1e-9, "orbit nudged within the band")
	var life: Dictionary = main.state.get("life", {})
	_check(life.get("factors", {}).size() == 5 and life.get("pace", 0.0) > 0.0, "the odds of life, with five factors")
	_check(life.get("progress", 0.0) > 0.0 and not life.get("present", true), "life's chemistry builds at geological speed")
	_check(main.ui._life_pace.text.begins_with("Pace:") and main.ui._life_hint.text != "", "the life panel shows the pace and a hint")
	main.set_overlay(Globe.CRADLES)
	_check(main.globe.overlay == Globe.CRADLES, "the cradles overlay")
	main.set_overlay(0)

	# The living planet and the mini maps.
	var tex: Dictionary = main.globe.data_textures()
	_check(tex.has("d"), "the globe has the cloud, current and season texture")
	_check(main.illustrative_sky, "the day is shown slowed at geological speed")
	var maps: MinimapPanel = main.ui.minimaps
	await _wait_for(func(): return maps._lookup_cells != null)
	_check(maps._lookup_cells != null and maps._lookup_cells.get_width() == MinimapPanel.LOOKUP_SIZE.x,
		"the mini maps have their lookup")
	var was_shown := maps.shown
	main.ui.toggle_minimaps()
	_check(maps.shown != was_shown and Game.settings.minimaps_shown == maps.shown, "Tab hides and shows the maps")
	main.ui.toggle_minimaps()
	var click := InputEventMouseButton.new()
	click.button_index = MOUSE_BUTTON_LEFT
	click.pressed = true
	maps._on_map_input(click, 2)
	_check(main.globe.overlay == 2, "clicking a map puts its layer on the globe")
	maps._on_chip(false, 3)
	_check(not maps._cards[3].visible and not Game.settings.minimaps.has(3), "a map can be hidden")
	maps._on_chip(true, 3)
	_check(maps._cards[3].visible, "and shown again")
	var dir := Vector3(0.3, 0.5, -0.8).normalized()
	_check(MinimapPanel.uv_to_dir(MinimapPanel.dir_to_uv(dir)).distance_to(dir) < 1e-4, "map places and globe places agree")
	main.set_overlay(0)
	main.set_paused(true)

	# Undo a drag.
	var cell: int = main.sim.cell_at(Vector3(0.2, 0.9, 0.3))
	var before: float = main.sim.cell_info(cell)["elevation_m"]
	main.sim.begin_stroke()
	main.sim.brush(0, Vector3(0.2, 0.9, 0.3), 600.0, 900.0)
	main.sim.end_stroke()
	await _wait_for(func(): return main.state.get("undo_count", 0) >= 2)
	main.undo()
	await _wait_for(func(): return main.state.get("redo_count", 0) >= 1)
	await tree.process_frame
	_check(main.sim.cell_info(cell)["elevation_m"] == before, "Ctrl+Z restores the drag")

	# Save to a named slot; it is written on the sim thread.
	var saves: int = main.state.get("saves_done", 0)
	var saved_time: float = main.state["time_years"]
	main.save_to_slot("Flow test")
	await _wait_for(func(): return main.state.get("saves_done", 0) > saves)
	_check(main.state.get("last_save_ok", false), "saved to a named slot")
	var slots: Array = Game.list_slots()
	var found := {}
	for s in slots:
		if s["slot"] == "flow_test":
			found = s
	_check(found.get("name", "") == "Flow test", "the slot list shows the slot by name")
	_check(absf(found.get("time_years", -1.0) - saved_time) < 1.0, "the slot list shows the planet's age")
	_check(String(found.get("summary", "")).contains("Gentle"), "the slot list shows the presets")

	# A sprint 1 save in the folder lists and loads.
	var fixture := ProjectSettings.globalize_path("res://").path_join("../sim/tests/data/v1_level4.societas")
	var bytes := FileAccess.get_file_as_bytes(fixture)
	_check(bytes.size() == 67488, "version 1 fixture readable")
	var f := FileAccess.open(Game.slot_path("sprint_1_save"), FileAccess.WRITE)
	f.store_buffer(bytes)
	f.close()
	var v1 := {}
	for s in Game.list_slots():
		if s["slot"] == "sprint_1_save":
			v1 = s
	_check(v1.get("ok", false) and v1.get("version", 0) == 1, "a version 1 save lists")

	# Load the named slot back.
	main.load_slot("flow_test")
	await _wait_for(func(): return (main.state.get("has_planet", false) and not main.state.get("busy", true)
		and absf(main.state.get("time_years", 0.0) - saved_time) < 1.0))
	_check(absf(main.state.get("time_years", 0.0) - saved_time) < 1.0, "the slot loads back")
	_check(absf(main.state["params"]["orbit_ratio"] - 1.02) < 1e-9, "with its settings")
	_check(main.slot_name == "Flow test", "and remembers its name for the next save")

	# Load the sprint 1 save.
	main.load_slot("sprint_1_save")
	# The fixture is a level-4 planet with a 30 degree tilt, saved at tick 30 (it runs on from there).
	await _wait_for(func(): return main.state.get("grid_level", 0) == 4 and not main.state.get("busy", true))
	_check(main.state.get("grid_level", 0) == 4 and main.state.get("tick", 0) >= 30
		and absf(main.state["params"]["axial_tilt_deg"] - 30.0) < 1e-9, "a version 1 save loads into the new format")
	_check(main.state.get("message", "x") == "", "without an error")
	_check(main.state.get("life", {}).get("progress", 1.0) < 1e-3, "an old save starts with no chemistry (it runs on)")

	# First life: a planet whose chemistry is at 99%, run to the moment.
	var near := FileAccess.get_file_as_bytes(
		ProjectSettings.globalize_path("res://").path_join("../sim/tests/data/near_life_level4.societas"))
	_check(near.size() > 1000, "near-life fixture readable")
	f = FileAccess.open(Game.slot_path("near_life"), FileAccess.WRITE)
	f.store_buffer(near)
	f.close()
	main.load_slot("near_life")
	await _wait_for(func(): return (main.state.get("grid_level", 0) == 4 and not main.state.get("busy", true)
		and main.state.get("life", {}).get("progress", 0.0) > 0.98))
	_check(not main.state.get("life", {}).get("present", true), "the planet is on the verge of life")
	main.run_to_life()
	await _wait_for(func(): return main.state.get("life", {}).get("present", false))
	await _wait_for(func(): return main.state.get("paused", false))
	var born: Dictionary = main.state.get("life", {})
	_check(born.get("present", false) and born.get("first_life_cell", -1) >= 0, "first life appears")
	_check(main.state.get("paused", false) and not main.running_to_life, "the game pauses on the moment")
	_check(main.ui._banner.visible and main.ui._banner_title.text == "First life", "and says so")
	_check(main.ui._life_done.text.begins_with("Life began"), "the life panel tells when and where")
	_check(main.globe._life_marker_on, "the place is marked on the globe")
	# Loading a planet that already has life marks it without the fanfare.
	main.ui._banner.visible = false
	var with_life: PackedByteArray = main.sim.save_bytes()
	f = FileAccess.open(Game.slot_path("near_life"), FileAccess.WRITE)
	f.store_buffer(with_life)
	f.close()
	main.load_slot("near_life")
	await _wait_for(func(): return not main.state.get("busy", true) and main._life_known == 1)
	_check(main._life_known == 1 and not main.ui._banner.visible, "a loaded planet's life is no surprise")

	# Autosave keeps the one before it.
	saves = main.state.get("saves_done", 0)
	main._on_autosave()
	await _wait_for(func(): return main.state.get("saves_done", 0) > saves)
	main._on_autosave()
	await _wait_for(func(): return main.state.get("saves_done", 0) > saves + 1)
	_check(FileAccess.file_exists(Game.slot_path(Game.AUTOSAVE_SLOT)), "autosave written")
	_check(FileAccess.file_exists(Game.slot_path(Game.AUTOSAVE_PREVIOUS_SLOT)), "the previous autosave kept")

	# The moon-forming impact: once, before life; the moon appears and the
	# moon designer gives way to what the moon does.
	main.new_planet(Game.default_config())
	await _wait_for(func(): return main.state.get("has_planet", false) and not main.state.get("busy", true) and main._moon_known >= 0)
	_check(not main.state["fate"]["has_moon"] and main.ui._moon_design.visible, "a new planet has no moon, and the moon can be designed")
	_check(not main.has_safe_point(), "a new planet has no safe point from the one before")
	main.set_params({"axial_tilt_deg": main.state["params"]["axial_tilt_deg"] + 0.5})
	await _wait_for(func(): return main.has_safe_point())
	_check(main.has_safe_point(), "a big change on a calm planet saves a safe point first")
	main._moon_strike = Vector3(0.0, 0.3, 1.0).normalized()
	main.sim.moon_impact(main._moon_strike, 0.0123, 60.0)
	await _wait_for(func(): return main.state["fate"]["has_moon"])
	_check(main.state["fate"]["has_moon"] and absf(main.state["params"]["axial_tilt_deg"] - 23.4) < 0.01, "an Earth-like moon leaves an Earth-like tilt")
	await tree.create_timer(0.3).timeout
	_check(not main.ui._moon_design.visible, "the moon is made once")

	# Acts and the planet's fate: a comet raises the sea; piling up volcanic
	# ages tips the planet, the first warning sign saves a safe point, the
	# alarm pauses the game, and revert goes back to the safe point.
	main.new_planet(Game.default_config())
	await _wait_for(func(): return main.state.get("has_planet", false) and not main.state.get("busy", true) and main._fate_seen >= 0)
	var sea0: float = main.state["fate"]["sea_shift_m"]
	main.sim.act(1, Vector3(0.3, 0.5, 0.8).normalized())
	await _wait_for(func(): return main.state["fate"]["comets"] == 1)
	_check(main.state["fate"]["sea_shift_m"] > sea0 + 20.0, "an icy comet raises the sea")
	DirAccess.remove_absolute(Game.slot_absolute_path(Game.SAFE_SLOT))
	for i in 4:
		main.sim.act(2, Vector3(1.0, 0.1, 0.0).normalized())
	main.set_speed(10)
	main.set_paused(false)
	await _wait_for(func(): return main.state["fate"]["stage"] >= 3, 60.0)
	_check(main.state["fate"]["stage"] >= 3, "four volcanic ages at once bring the alarm")
	await _wait_for(func(): return main.state.get("paused", false))
	_check(main.state.get("paused", false), "the alarm pauses the game")
	_check(UiMotion.is_shown(main.ui._alarm), "and says what is happening")
	await _wait_for(func(): return main.has_safe_point())
	_check(main.has_safe_point(), "the first warning sign saved a safe point")
	main.ui._alarm.visible = false
	main.revert_to_safe_point()
	await _wait_for(func(): return not main.state.get("busy", true) and main._fate_seen >= 0)
	await _wait_for(func(): return main.state.get("paused", false))
	_check(main.state["fate"]["stage"] < 3 and main.state.get("paused", false), "revert goes back to the first sign, paused")
	DirAccess.remove_absolute(Game.slot_absolute_path(Game.SAFE_SLOT))

	# Settings round-trip through a settings file.
	var old_minutes: int = Game.settings.autosave_minutes
	Game.settings.autosave_minutes = 15
	Game.save_settings()
	Game.settings.autosave_minutes = 0
	Game.load_settings()
	_check(Game.settings.autosave_minutes == 15, "settings saved and read back")
	Game.settings.autosave_minutes = old_minutes
	DirAccess.remove_absolute(ProjectSettings.globalize_path(Game.settings_path))

	for slot in ["flow_test", "sprint_1_save", "near_life", Game.AUTOSAVE_SLOT, Game.AUTOSAVE_PREVIOUS_SLOT]:
		DirAccess.remove_absolute(Game.slot_absolute_path(slot))
	print("PASS" if _failures == 0 else "FAILED: %d" % _failures)
	return 0 if _failures == 0 else 1
