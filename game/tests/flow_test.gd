# A scripted walk through the play scene (run by tools/smoke-test.ps1 with
# --flow): geological time, undo, named save slots, loading a slot, refusing
# a sprint 1 (version 1) save, and the autosave rotation. Prints each check and
# quits with exit code 0 when all pass.
extends RefCounted

var main: Node
var tree: SceneTree
var _failures := 0
var _section_started_usec := 0
var _section_name := ""


func _timing_start(section: String) -> void:
	if not _section_name.is_empty():
		_timing_end()
	_section_name = section
	_section_started_usec = Time.get_ticks_usec()


func _timing_end() -> void:
	if _section_name.is_empty():
		return
	var elapsed_ms := float(Time.get_ticks_usec() - _section_started_usec) / 1000.0
	print("TIMING flow section: %s %.0f ms" % [_section_name, elapsed_ms])
	_section_name = ""


func _check(ok: bool, what: String) -> void:
	print(("  ok    " if ok else "  FAIL  ") + what)
	if not ok:
		_failures += 1


# Waits for a condition on the state; then a frame more, since the interface
# follows each snapshot a frame after its textures (main.gd).
func _wait_for(cond: Callable, seconds := 30.0) -> bool:
	var end := Time.get_ticks_msec() + int(seconds * 1000.0)
	while Time.get_ticks_msec() < end:
		await tree.process_frame
		if cond.call():
			await tree.process_frame
			await tree.process_frame
			return true
	return false


func _remove_save_folder() -> void:
	var folder: String = ProjectSettings.globalize_path(Game.save_dir)
	if not DirAccess.dir_exists_absolute(folder):
		return
	for file in DirAccess.get_files_at(folder):
		DirAccess.remove_absolute(folder.path_join(file))
	DirAccess.remove_absolute(folder.trim_suffix("/"))


func run(main_node: Node) -> int:
	main = main_node
	tree = main.get_tree()
	print("Societas flow test")
	_timing_start("preflight checks")
	_check_asset_clearance()
	_check_river_meanders()
	_check_river_widths()
	_timing_start("geological time, maps, undo and controls")
	# Saves and settings in a folder of this run's own: never the player's, and
	# never another run's, since every worktree shares user://.
	Game.save_dir = "user://test_saves/flow_%d/" % OS.get_process_id()
	Game.settings_path = Game.save_dir + "settings.cfg"
	_remove_save_folder()  # a stopped run with the same process number may have left one
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(Game.save_dir))

	# The retired management layer stays whole behind its setting, so most of this test plays with it on;
	# _check_watching plays the world as it opens by default.
	_check(Game.settings.management == false, "the world is watched unless the management layer is brought back")
	Game.settings.management = true

	# The title screen names the build's commit.
	var sha := String(SimCore.build_info().get("sha", ""))
	_check(TitleScreen.build_text().begins_with("Build " + sha) and sha.length() >= 7, "the title screen names the build's commit (%s)" % sha)

	# Geological time and a nudge.
	main.set_speed(10)
	main.set_params({"orbit_ratio": 1.02})
	await _wait_for(func(): return main.state.get("time_years", 0.0) > 2e5)
	_check(main.state.get("annual_climate", false), "annual climate at 1 million years per second")
	_check(absf(main.state["params"]["orbit_ratio"] - 1.02) < 1e-9, "orbit nudged within the band")
	var survey: Dictionary = main.state.get("hardships", {})
	_check(survey.get("readings", []).size() == 9 and not main.state.has("life"), "nine hardships replace the first-life odds")
	_check(survey.get("years", 0.0) > 4.0e9 and SimCore.hardship_presets().size() == 19, "Time and the preset comparisons are available")
	main.set_overlay(Globe.HARDSHIPS)
	_check(main.globe.overlay == Globe.HARDSHIPS and main.ui.hardships._cards.size() == 9, "the hardship overlay has nine selectable maps")
	_check(main.ui.hardships._textures.size() == 9 and main.ui.hardships.selected >= 0, "the cards and the globe have the survey textures")
	await _check_hardship_layers_stay_put()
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
	_check(maps.shown != was_shown and Game.settings.minimaps_shown == maps.shown and maps.shown == main.ui.layers.is_open, "Tab hides and shows the maps, in the layer panel")
	if not maps.shown:
		main.ui.toggle_minimaps()
	var click := InputEventMouseButton.new()
	click.button_index = MOUSE_BUTTON_LEFT
	click.pressed = true
	maps._on_map_input(click, 2)
	_check(main.globe.overlay == 2, "clicking a map puts its layer on the globe")
	_check(maps._cards.all(func(c): return c.is_visible_in_tree()), "every layer has its map there")
	main.ui.toggle_minimaps()
	await _wait_for(func(): return not maps.is_visible_in_tree(), 2.0)
	_check(not maps.shown and not maps.is_visible_in_tree() and main.globe.overlay == 2, "and closed, the layer stays on the globe")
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

	# Brush mode: left applies, right moves the ground, middle turns,
	# Shift-scroll sizes the brush, Ctrl-scroll sets its strength.
	await _brush_mode()
	await _view_toggles()
	await _plates()
	await _controls()

	# Save to a named slot; it is written on the sim thread.
	_timing_start("save slots, loading and planet fate")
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

	# An older save version in the folder is flagged as unreadable and refused cleanly.
	var bytes := FileAccess.get_file_as_bytes(Game.slot_path("flow_test"))
	_check(bytes.size() > 16, "saved file readable")
	bytes.encode_u32(8, 1)
	var f := FileAccess.open(Game.slot_path("older_version_save"), FileAccess.WRITE)
	f.store_buffer(bytes)
	f.close()
	var old_slot := {}
	for s in Game.list_slots():
		if s["slot"] == "older_version_save":
			old_slot = s
	_check(not old_slot.get("ok", true) and String(old_slot.get("error", "")).contains("older version"),
		"an older save is flagged in the slot list")

	# Load the named slot back.
	main.load_slot("flow_test")
	await _wait_for(func(): return (main.state.get("has_planet", false) and not main.state.get("busy", true)
		and absf(main.state.get("time_years", 0.0) - saved_time) < 1.0))
	_check(absf(main.state.get("time_years", 0.0) - saved_time) < 1.0, "the slot loads back")
	_check(absf(main.state["params"]["orbit_ratio"] - 1.02) < 1e-9, "with its settings")
	_check(main.slot_name == "Flow test", "and remembers its name for the next save")

	# An older save is refused with a message, and the planet in play stays.
	var level_before: int = main.state.get("grid_level", 0)
	main.load_slot("older_version_save")
	await _wait_for(func(): return not main.state.get("busy", true) and String(main.state.get("message", "")) != "")
	_check(String(main.state.get("message", "")).contains("older version"), "an old save is refused with a message")
	_check(main.state.get("grid_level", 0) == level_before and main.state.get("has_planet", false),
		"and the planet in play stays")

	# A completed edit moves the live survey and its ghost. Reopening the
	# same paused world restores its measurements without replaying the ripple.
	main.set_paused(true)
	await _wait_for(func(): return main.state.get("paused", false))
	var old_edit: int = main.state["hardships"]["edit"]
	var at: Vector3 = main.state["hardships"]["readings"][8]["direction"]
	main.sim.act(2, at)
	_check(await _wait_for(func(): return int(main.state.get("hardships", {}).get("edit", -1)) > old_edit), "a volcanic age refreshes the hardship survey")
	var edited: Dictionary = main.state["hardships"]
	_check(edited["readings"][7]["score"] > edited["before"]["readings"][7]["score"], "the volcanic province increases risk and leaves a ghost")
	_check(main.ui.get_node("Ripple").label.visible, "the edit has a visible ripple")
	var pulse: Vector4 = main.globe._smooth_material.get_shader_parameter("hardship_pulse")
	_check(Vector3(pulse.x, pulse.y, pulse.z).length() > 0.99 and pulse.w != 0.0,
		"the ordinary globe receives the direction and sign of the survey change")
	var survey_time: float = edited["years"]
	var hardship_save: PackedByteArray = main.sim.save_bytes()
	f = FileAccess.open(Game.slot_path("hardships"), FileAccess.WRITE)
	f.store_buffer(hardship_save)
	f.close()
	main.load_slot("hardships")
	_check(await _wait_for(func(): return (not main.state.get("busy", true) and main.state.get("planet_serial", 0) == main._planet_wanted
		and main.state.get("hardships", {}).get("years", 0.0) == survey_time)), "the paused survey Time is identical after reopening")
	_check(not main.ui.get_node("Ripple").label.visible and not main.globe._life_marker_on, "loading a survey clears its transient markers")

	# Autosave keeps the one before it.
	saves = main.state.get("saves_done", 0)
	main._on_autosave()
	await _wait_for(func(): return main.state.get("saves_done", 0) > saves)
	main._on_autosave()
	await _wait_for(func(): return main.state.get("saves_done", 0) > saves + 1)
	_check(FileAccess.file_exists(Game.slot_path(Game.AUTOSAVE_SLOT)), "autosave written")
	_check(FileAccess.file_exists(Game.slot_path(Game.AUTOSAVE_PREVIOUS_SLOT)), "the previous autosave kept")

	# The moon-forming impact: once, in Part 1; the moon appears and the
	# moon designer gives way to what the moon does.
	main.new_planet(Game.default_config())
	await _wait_for(func(): return main.state.get("has_planet", false) and not main.state.get("busy", true) and main._moon_known >= 0)
	_check(not main.state["fate"]["has_moon"] and main.hand.can_use("moon"), "a new planet has no moon, and one can be made")
	_check(not main.has_safe_point(), "a new planet has no safe point from the one before")
	main.set_params({"axial_tilt_deg": main.state["params"]["axial_tilt_deg"] + 0.5})
	await _wait_for(func(): return main.has_safe_point())
	_check(main.has_safe_point(), "a big change on a calm planet saves a safe point first")
	main._moon_strike = Vector3(0.0, 0.3, 1.0).normalized()
	main.sim.moon_impact(main._moon_strike, 0.0123, 60.0)
	await _wait_for(func(): return main.state["fate"]["has_moon"])
	_check(main.state["fate"]["has_moon"] and absf(main.state["params"]["axial_tilt_deg"] - 23.4) < 0.01, "an Earth-like moon leaves an Earth-like tilt")
	await tree.create_timer(0.3).timeout
	main.hand.take("moon")
	_check(main.hand.tool == "" and main.ui.toolbox.buttons["moon"].disabled, "the moon is made once")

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
	# (The alarm had already paused the game, so a pause alone does not say the safe point is loaded.)
	await _wait_for(func(): return not main.state.get("busy", true) and main._fate_seen >= 0 and int(main.state.get("fate", {}).get("stage", 3)) < 3)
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

	_timing_start("weather preview")
	await _weather_preview()
	_timing_start("planet events")
	await _events_on_the_planet()
	await _age_of_life()
	_timing_end()

	_remove_save_folder()
	print("PASS" if _failures == 0 else "FAILED: %d" % _failures)
	return 0 if _failures == 0 else 1


func _check_weather_names(panel: Control) -> void:
	var trace: Dictionary = panel._trace.duplicate(true)
	var home: Dictionary = main.groups()[0]
	var change := {"group": home.id, "place": "the valley", "cell": home.cell,
		"population": home.population, "direction": home.direction, "local": 2.0, "downwind": 0.0}
	var gone := change.duplicate()
	gone.merge({"group": -1, "local": 1.0}, true)
	trace.changes = [change, gone]
	panel._select(trace, int(home.id))
	var rows: Array = panel._rows.get_children()
	_check(rows.size() == 2 and rows[0].tooltip_text.begins_with(home.name + " · the valley")
		and rows[1].tooltip_text.begins_with("The valley") and "−0.0" not in panel._balance.text,
		"weather names the community, keeps an untraced site and reports zero loss without a minus")
	panel.refresh(main.state.society, true)


# The climate and weather preview: it opens, draws every view, holds a climate, tells what a change did and
# closes, in Part 1.
func _weather_preview() -> void:
	main.new_planet(Game.default_config())
	await _wait_for(func(): return main.state.get("has_planet", false) and not main.state.get("busy", true))
	var w: WeatherPreview = main.weather_preview
	main.water_preview.set_on(true)
	w.set_on(true)
	_check(w.on and not main.water_preview.on, "the climate preview opens, and puts the water preview away")
	for view in [WeatherPreview.NOW, WeatherPreview.WINDS, WeatherPreview.TEMPERATURE, WeatherPreview.RAIN, WeatherPreview.SEA,
			WeatherPreview.CYCLONES, WeatherPreview.FRONTS, WeatherPreview.THUNDER]:
		w.show_view(view, WeatherPreview.YEAR)
		var drawn := await _wait_for(func(): return not w.pending() and (view == WeatherPreview.NOW or not w._layer.is_empty()), 60.0)
		_check(drawn and w._panel.visible, "view %d is worked out and drawn" % view)
	_check(main.sim.forecast_words(Vector3(0.6, 0.4, 0.7).normalized(), 2, WeatherPreview.YEAR, false) != "", "and the pointer reads a place")
	# Time runs: the sea drifts and the climate moves on without anyone's hand.
	var key: int = main.sim.forecast_key()
	var sea: float = main.state["params"]["ocean_level_m"]
	_check(await _wait_for(func(): return main.state["params"]["ocean_level_m"] != sea and main.sim.forecast_key() != key, 60.0), "the climate moves on by itself")
	_check(not w._held, "and holds nothing to compare")
	key = main.sim.forecast_key()
	main.set_params({"axial_tilt_deg": 0.0})
	await _wait_for(func(): return w._held and main.sim.forecast_key() != key and not w.pending(), 60.0)
	_check(w._held, "the first change holds the climate from before it")
	w.set_difference(true)
	_check(await _wait_for(func(): return not w.pending() and w._layer.get("difference", false), 60.0), "the difference is drawn")
	w.set_on(false)
	_check(not w.on and not w._panel.visible and float(main.globe._surface_params.get("forecast_on", 0.0)) == 0.0, "and it closes, leaving the globe as it was")


# Sprint 5: the commit and its lock list, the journey through the ages, naming
# the species, the homeland's close-up view, paid rain and the first
# harvest's mana, the history, and the way back to the designed world.
func _age_of_life() -> void:
	_timing_start("Age of Life: setup and start picker")
	DirAccess.remove_absolute(Game.slot_absolute_path(Game.BEFORE_LIFE_SLOT))
	main.new_planet({"seed": 1, "start_mode": "seeded", "presets": {}, "grid_level": 6, "climate_level": 4})
	await _wait_for(func(): return main.state.get("has_planet", false) and not main.state.get("busy", true) and main._era_seen == 0)
	var shell: GameShell = main.ui.shell
	await _wait_for(func(): return shell.showing() == "build", 5.0)
	_check(shell._commit.is_visible_in_tree() and not shell._commit.disabled and not main.ui.part2.visible, "Part 1 offers the way into the age of life")
	# Whole-game UI: worldbuilding is played through the same shell: its controls in the workspace,
	# the maps and layers on demand, time in the bar.
	_check(shell.showing() == "build" and shell._workspace.visible and shell._bar.is_ancestor_of(main.ui.time_row) and shell._layers.is_visible_in_tree(),
		"Part 1 shows its controls, its layers and its time in the shell")
	_check(not main.ui._skip_button.visible and not main.ui._attention_button.visible and not shell._powers.visible and not shell._gen.visible,
		"and none of the age of life's buttons")
	# Headless, the window is 64 px; each section's page is held to what a 1080 px screen shows without scrolling.
	var tallest := 0.0
	for i in main.ui._sections.size():
		main.ui._show_section(i)
		for k in 3:
			await tree.process_frame
		_check(shell.showing() == "build" and int(shell.about()["section"]) == i and main.ui._sections[i].is_visible_in_tree()
			and main.ui._sections.filter(func(c): return shell._workspace.is_ancestor_of(c)).size() == 1, "section %d shows, alone" % i)
		tallest = maxf(tallest, GameShell.BAR + GameShell.EDGE + shell._workspace.get_combined_minimum_size().y - shell._scroll.get_combined_minimum_size().y
			+ shell._body.get_combined_minimum_size().y)
	main.ui._show_section(0)
	print("    Part 1's workspace, tallest section: %d px" % int(tallest))
	_check(tallest <= 1080.0 - GameShell.EDGE, "and fits a 1080 px screen without scrolling, whatever section shows")
	# Keep building: the dialog pauses time, and closing it lets time run again.
	main.set_paused(false)
	await _wait_for(func(): return not main.state.get("paused", true), 5.0)
	main.commit_panel.open()
	await _wait_for(func(): return main.state.get("paused", false), 5.0)
	_check(main.state.get("paused", false), "the commit dialog pauses time")
	main.commit_panel.close()
	await _wait_for(func(): return not main.state.get("paused", true), 5.0)
	_check(not main.state.get("paused", true) and not main.state.get("locked", true), "keep building: time runs again, nothing locked")
	await tree.create_timer(0.4).timeout  # the dialog fades out
	main.commit_panel.open()
	var preview: Dictionary = main.commit_panel.preview
	var ids := []
	for l in preview.get("locks", []):
		ids.append(l["id"])
	_check(preview.get("ready", false) and ids.size() == 8, "the commit lists what will lock")
	_check(["size", "star", "orbit", "day", "tilt", "moon", "water", "air"].all(func(id): return ids.has(id)) and not ids.has("terrain"),
		"the lock list is complete, and the land is not on it")
	var tilt: float = main.state["params"]["axial_tilt_deg"]
	# The start sprint: the way on is the picker, which greys out what fails the floor.
	main.commit_panel._choose_start()
	await _wait_for(func(): return main.start_picker.is_open and not main.start_picker.reading.is_empty(), 60.0)
	_check(main.start_picker.is_open and not main.commit_panel.is_open, "the way on from the lock list is the start picker")
	var suggested: Dictionary = main.start_picker.reading
	_check(suggested["passes"] and suggested["land"], "it begins at a place that passes the floor")
	_check(suggested["begins"].size() >= 5 and not String(suggested["water_text"]).is_empty(), "and says what the people start with")
	_check(suggested["hardships"]["readings"].size() == 9, "and how hard the place is, with its causes")
	_check(main.globe.overlay == Globe.HARDSHIPS, "the globe shows the floor's map")
	# A place that fails cannot be confirmed; the picker offers the nearest that passes.
	var failing := Vector3.ZERO
	for c in range(0, int(main.state["cell_count"]), 53):
		var r: Dictionary = main.sim.start_reading(main.sim.cell_center(c))
		if not r.is_empty() and r["land"] and not r["passes"]:
			failing = main.sim.cell_center(c)
			break
	_check(failing != Vector3.ZERO, "the default world has land that fails the floor")
	main.start_picker.pick(failing)
	_check(not main.start_picker.reading["passes"] and main.start_picker.reading["has_nearest"], "a failing place is refused and the nearest passing one offered")
	main.start_picker._confirm()
	await tree.create_timer(0.3).timeout
	_check(not main.state.get("locked", false) and main.start_picker.is_open, "a place that fails cannot begin the story")
	main.start_picker.pick(main.start_picker.reading["nearest_direction"])
	_check(main.start_picker.reading["passes"], "the nearest place passes")
	main.start_picker.pick(suggested["direction"])
	var chosen_at: Vector3 = main.start_picker.reading["direction"]
	var opening_mana: float = main.start_picker.reading["opening_mana"]
	main.start_picker._confirm()
	_timing_start("Age of Life: journey through the ages")
	await _the_ages(tilt)
	_timing_start("Part 2: locked world and settlement views")
	_check(main.state.get("locked", false) and main.region_view.close, "the journey ends low over the species' homeland")
	_check(not main.ui.build_head.is_visible_in_tree() and shell.showing() != "build" and main.ui.part2.visible, "the planet's controls give way to Part 2's")
	_check(not shell._build.visible and not shell._commit.visible and shell._world.visible and shell._powers.visible and shell._gen.visible and shell._record.visible,
		"Part 2's bar has its own ways in, and none of Part 1's")
	# The core refuses what the interface no longer shows.
	main.sim.set_params({"axial_tilt_deg": tilt + 10.0})
	var cell: int = main.state["species"]["origin_cell"]
	var height: float = main.sim.cell_info(cell)["elevation_m"]
	main.sim.brush(0, main.sim.cell_center(cell), 500.0, 1500.0)
	await tree.create_timer(0.4).timeout
	_check(main.state["params"]["axial_tilt_deg"] == tilt and main.sim.cell_info(cell)["elevation_m"] == height,
		"locked settings and terrain stay as committed")
	_check(main.region_view.mesh_vertex_count > 0, "with close-up terrain over the known land")
	var terrain: RegionView = main.region_view
	await _wait_for(func(): return terrain.is_settled() and main.society_view._river_build_task < 0, 15.0)
	var valid_tiles := not terrain._tiles.is_empty()
	var max_tris := 2 * (terrain.side - 1) * (terrain.side - 1)
	var min_tris := max_tris - 2 * (terrain.side - 1)
	for tile in terrain._tiles:
		var tris: int = tile.mesh.surface_get_array_index_len(0) / 3
		if tris < min_tris or tris > max_tris:
			valid_tiles = false
	_check(terrain._tiles.size() >= 1 and valid_tiles and terrain.mesh_vertex_count == terrain._tiles.size() * terrain.side * terrain.side,
		"streamed quadtree terrain tiles cover the known land with stitched grids")
	_check_terrain_anchors(terrain)
	# Reproduce a synchronous camera snap with tiles ready before the first frame.
	var previous_fade := terrain._tiles_in
	terrain._tiles_in = 0.0
	terrain.sync_now()
	_check(terrain._terrain_vis and terrain._terrain.visible and not terrain._tiles.is_empty(),
		"a zero-time camera sync keeps the incoming terrain visible")
	terrain._tiles_in = previous_fade
	terrain._material.set_shader_parameter("tiles_in", previous_fade)
	var unknown_dir := _unknown_land_dir()
	_check(unknown_dir != Vector3.ZERO and not main.sim.knows_place(unknown_dir) and terrain.detail_at(unknown_dir) == 0.0,
		"unknown land across the globe is not known: no places, routes or tools")
	_check(terrain.terrain_at(unknown_dir), "yet streamed terrain covers it")
	var saved_target: Vector3 = main.rig.target
	var saved_dist: float = main.rig.dist
	main.rig.frame(unknown_dir, 0.002, main.rig.heading)
	terrain.ensure_ready_sync()
	_check(main.rig.dist < 0.01 and not terrain.close and terrain.low and not terrain._tiles.is_empty(),
		"the camera comes down low over unknown land: terrain streams, close detail for places stays off")
	main.rig.frame(saved_target, saved_dist, main.rig.heading)
	terrain.ensure_ready_sync()
	var camera: Camera3D = main.rig.camera
	var planes := camera.get_frustum()
	var cp := camera.global_position
	var viewport_size := camera.get_viewport().get_visible_rect().size
	var front := camera.project_position(viewport_size * 0.5, 0.1)
	var just_offside := camera.project_position(viewport_size * Vector2(1.05, 0.5), 0.1)
	var well_offside := camera.project_position(viewport_size * Vector2(3.0, 0.5), 0.1)
	_check(planes.size() == 6 and CameraCull.includes(planes, cp, front, 0.0) and
		CameraCull.includes(planes, cp, just_offside, 0.0) and
		not CameraCull.includes(planes, cp, well_offside, 0.0) and
		not CameraCull.includes(planes, cp, cp * 2.0 - front, 0.0),
		"the camera keeps a margin at the edge and culls out to the side and behind")
	var center: Vector3 = main.state["species"]["direction"]
	var sel: Dictionary = main.sim.select_terrain_tiles(center * 1.1, 0.1, [], false, 1.0, 0.05)
	var faces: PackedInt32Array = sel.get("faces", PackedInt32Array())
	var levels: PackedInt32Array = sel.get("levels", PackedInt32Array())
	var txs: PackedInt32Array = sel.get("txs", PackedInt32Array())
	var tys: PackedInt32Array = sel.get("tys", PackedInt32Array())
	_check(not faces.is_empty(), "terrain tiles select for the homeland")
	var a: Dictionary = main.sim.build_terrain_tile_arrays(faces[0], levels[0], txs[0], tys[0], 33, RegionView.EXAGGERATION)
	var b: Dictionary = main.sim.build_terrain_tile_arrays(faces[0], levels[0], txs[0], tys[0], 33, RegionView.EXAGGERATION)
	_check(a.get("arrays", [])[Mesh.ARRAY_VERTEX] == b.get("arrays", [])[Mesh.ARRAY_VERTEX] and
		a.get("arrays", [])[Mesh.ARRAY_CUSTOM0] == b.get("arrays", [])[Mesh.ARRAY_CUSTOM0],
		"the close-up terrain is the same on every visit")
	_check(main.name_dialog.is_open and main.ui.visible, "the journey ends with naming the species")
	# Sprint 12 (review F13): open, the naming takes every click, so the HUD behind it can't be used.
	_check(main.name_dialog.mouse_filter == Control.MOUSE_FILTER_STOP, "and the interface behind it waits for the name")
	main.name_dialog._edit.text = "Flowfolk"
	# What the world is like for them is there to be asked for, and so are the ages.
	var film: Dictionary = main.state["eon"]["film"]
	main.name_dialog._inheritance()
	_check(film["dials"].size() == 4 and main.name_dialog._box.get_child_count() >= 1 + 2 * (film["dials"].size() + film["beats"].size()),
		"the dials are there, each with its story, and so is each hardship the simulation found")
	main.name_dialog._who()
	var kept: Array = main.state["eon"]["chapters"].duplicate(true)
	main.name_dialog._look_back()
	_check(main.journey.playing and main.journey.replaying and not main.name_dialog.is_open, "the ages can be seen again before they are named")
	# Going dark and coming back takes about 2 s a chapter, and the dark may wait for its land to be grown.
	var by: int = Time.get_ticks_msec() + main.journey.chapters.size() * (LifeJourney.GROWN_MS + 2500)
	while Time.get_ticks_msec() < by:
		if main.journey.mode == LifeJourney.REST and main.journey._dip == 0:
			main.journey.go_on()
		elif main.journey.playing:
			main.journey.skip()
		if await _wait_for(func(): return main.name_dialog.is_open, 0.4):
			break
	_check(main.name_dialog.is_open and main.name_dialog._edit.text == "Flowfolk" and main.region_view.close, "and lead back to them, their name kept")
	_check(main.state["eon"]["chapters"] == kept and main.state["society"]["peoples"].size() == 1, "with nothing changed by looking")
	# Sandbox and Chronicles: the name waits for a choice of how to go on.
	main.name_dialog._confirm()
	await tree.create_timer(0.3).timeout
	_check(main.name_dialog.is_open and main.state["species"]["name"] == "", "naming waits until Sandbox or Chronicles is chosen")
	_check(not main.name_dialog._naming and main.name_dialog._ok.disabled, "which is the next step, with nothing chosen for the player")
	main.name_dialog._pick_mode(NameDialog.SANDBOX)
	main.name_dialog._confirm()
	await _wait_for(func(): return not main.name_dialog.is_open, 20.0)
	main.weather_preview.set_on(true)
	main.weather_preview.show_view(WeatherPreview.RAIN, WeatherPreview.YEAR)
	_check(await _wait_for(func(): return not main.weather_preview.pending() and not main.weather_preview._layer.is_empty(), 60.0),
		"the climate preview draws in the age of life too")
	main.weather_preview.set_on(false)
	await _wait_for(func(): return main.state["species"]["name"] == "Flowfolk", 5.0)
	_check(main.state["species"]["name"] == "Flowfolk", "the species takes its name")
	await _wait_for(func(): return int(main.state["society"].get("mode", 0)) == NameDialog.SANDBOX, 5.0)
	_check(int(main.state["society"].get("mode", 0)) == NameDialog.SANDBOX, "and the world goes on as Sandbox")
	_check(FileAccess.file_exists(Game.slot_path(Game.EMERGENCE_SLOT)), "the moment before the choice is kept as a save")
	# The commit may move a place that the eons left short of the floor; the record then says so plainly.
	var moved: bool = main.state["species"]["direction"].angle_to(chosen_at) >= 0.03
	var start_text: String = ""
	for c in main.state["species"]["circumstances"]:
		if c["id"] == "start":
			start_text = c["text"]
	_check(main.state["species"]["start_chosen"] and (not moved or start_text.contains("The eons moved")), "the people begin where the player chose, or the record says why not")
	_check(String(main.sim.get_record()[0]["cause"]).begins_with("You chose"), "and the arrival says plainly that the player chose it")
	_check(main.state["species"]["circumstances"].size() >= 4, "and the circumstances the world handed it")
	# Part 2 (sprint 6): a people on the land, the weather tools, the record.
	Game.set_setting("attention", 0)  # the walkthrough runs on; attention is checked below
	var rules: Dictionary = SimCore.society_rules()
	_check(is_equal_approx(main.state["society"]["mana"], opening_mana) or moved, "Part 2 starts with the mana the picker promised (a moved start reads its own)")
	_check(main.state["society"]["mana"] >= rules["start_mana"], "and enough for one rain")
	_check(main.groups().size() >= 1 and main.state["society"]["population"] > 0.0,
		"the people live in bands in their homeland")
	_check(main.groups().all(func(g): return int(g.get("home", 0)) == PlacesView.Home.BAND and not bool(g["hearth"])),
		"the opening starts with portable shelters and no established hearths")
	var full_society: Dictionary = main.sim.get_state().society
	_check(not main.state.society.has("groups") and main.state.society.group_count == full_society.groups.size()
		and main.groups() == full_society.groups, "on-demand groups match the full simulation snapshot")
	_check(main.sim.get_group(full_society.groups[0].id) == full_society.groups[0] and main.sim.get_group(-1).is_empty(),
		"individual settlement lookups use group IDs")
	_check(main.sim.get_land_use() == full_society.land_use, "on-demand land matches the full simulation snapshot")
	# Rebuild without using the placement cache. Neither a streamed tile
	# nor the order of groups should shift a home to another district.
	# (Both times afresh: a river's width drifts with the climate, and a place keeps the site it took before that.)
	main.sim.clear_village_sites()
	var sites: Dictionary = main.sim.sync_land_sites(full_society.land_serial, full_society.river_moves_made)
	main.sim.clear_village_sites()
	var again: Dictionary = main.sim.sync_land_sites(full_society.land_serial, full_society.river_moves_made)
	_check(sites == again and sites.size() == full_society.groups.size(), "land sites reproduce from the same world")
	main.sim.clear_village_sites()
	main.sim.prefetch_land_sites()
	_check(main.sim.commit_land_sites().is_empty(), "surveying ahead leaves current land sites unpublished")
	var surveyed: Dictionary = main.sim.sync_land_sites(full_society.land_serial, full_society.river_moves_made)
	_check(surveyed == sites, "prefetched settlement sites match a fresh survey")
	var farm_texture: ImageTexture = main.sim.sync_farm_layout()
	var records := farm_texture.get_image().get_data().to_float32_array()
	for group in full_society.groups:
		var offset := int(records[group.cell]) * 4
		_check(offset > 0 and Vector3(records[offset + 4], records[offset + 5], records[offset + 6]) == sites[group.id],
			"the terrain lays its fields round the actual settlement")
		var yard := 0.0   # farm_layout.gdshaderinc: the ground kept clear, [direction, km], after the district's own records
		for j in int(records[offset + 19]):
			var o := offset + 24 + 4 * j
			if Vector3(records[o], records[o + 1], records[o + 2]).distance_to(sites[group.id]) < 1e-6:
				yard = maxf(yard, records[o + 3])
		_check(yard >= 0.069, "and leaves a yard there")
		_check(main.sim.place_on_ground(sites[group.id]) == int(group.id), "a click on that ground is the place's")
		_check(main.sim.cell_at(sites[group.id]) == group.cell, "the home stays in its own district")
	_check(is_equal_approx(SceneryAssets.KM_PER_M, 0.001) and
		is_equal_approx(PlacesView.PLAN_PER_M * PlacesView.PLACE_SCALE, SceneryAssets.KM_PER_M),
		"model metres and street spacing share the planet scale")
	var plain: Vector3 = main.state["species"]["plain_direction"]
	main.set_tool(0)
	main.ui.part2.update(main.state, true)
	_check(shell.panel_open("power") and shell._title.text == "Rain", "the armed rain tool opens its own page (%s)" % shell._title.text)
	shell.show_powers(true)
	await tree.process_frame
	_check(main.weather_tool < 0 and shell.panel_open("powers"), "going back to all the powers disarms it")
	main.set_tool(0)
	main.set_tool_target(plain)
	await _wait_for(func(): return main.state.get("preview", {}).get("valid", false) and main.state["preview"]["tool"] == 0, 5.0)
	_check(main.rain_armed and main.tool_preview_text().contains("Here:"), "the rain is previewed before it is paid for")
	main.ui.part2.update(main.state, true)
	await tree.process_frame
	_check(main.ui.part2._preview_box.is_visible_in_tree() and main.ui.part2._preview_box.get_child_count() >= 2,
		"in a few rows in the workspace")
	_check(main.state["preview"]["cost"] == rules["tools"][0]["cost"] and main.state["preview"]["radius_km"] == rules["tools"][0]["radius_km"],
		"the preview gives the cost and the reach")
	main.set_tool(1)
	await _wait_for(func(): return main.state.get("preview", {}).get("tool", -1) == 1, 5.0)
	_check(main.tool_preview_text().begins_with("Clear skies"), "clear skies are previewed too")
	for tool in [6, 7]:
		main.aim_weather(tool, plain)
		await _wait_for(func(): return main.forecast_ready(main.state.preview), 5.0)
		_check(main.state.preview.tool == tool and main.state.preview.cost == rules.tools[tool - 4].cost and
			shell.panel_open("power") and Part2Hud.TOOL_GROUPS[tool] == 3, "climate forecast matches the selected tool")
	main.set_tool(-1)
	main.set_tool_target(Vector3.ZERO)
	var hud: Part2Hud = main.ui.part2
	hud.toggle_promises()
	await tree.process_frame
	_check(hud._promises.is_visible_in_tree() and shell.panel_open("promises"), "promises open beside the map")
	var before_gift: float = main.state.society.mana
	hud._promises._buttons[0].pressed.emit()
	_check(hud._promises._promise_cards[0].visible and main.state.society.promises.current == -1, "a promise shows where it stands before it is made")
	hud._promises._promise_cards[0].get_child(1).pressed.emit()
	await _wait_for(func(): return main.state.society.promises.current == 0, 5.0)
	hud.update(main.state, true)
	_check(main.state.society.mana == before_gift + main.state.society.promises.gift and
		hud._promises._find.visible and hud._promises._buttons[0].disabled, "the promise funds help and locates a group")
	hud.toggle_promises()
	var mana_before_rain: float = main.state["society"]["mana"]
	main.aim_weather(0, plain)
	_act("tool_more")
	await _wait_for(func(): return main.forecast_ready(main.state.get("preview", {})), 5.0)
	_check(main.state.preview.turn == 1 and main.state.preview.cost == rules.tools[0].cost + rules.turn_cost,
		"turning the wind updates a pinned forecast and its price")
	var bent: Vector3 = main.state.preview.downwind
	_act("tool_flip")
	await _wait_for(func(): return main.forecast_ready(main.state.get("preview", {})), 5.0)
	_check(main.state.preview.turn == 0 and main.state.preview.downwind.angle_to(bent) > 0.01 and
		main.state.society.mana == mana_before_rain, "resetting the wind moves the far end without spending mana")
	# Opened for a community, the forecast always says what it does for them.
	var who: Dictionary = main.groups().front()
	main.choose_weather(0, int(who.id))
	main.aim_weather(0, who.direction)
	await _wait_for(func(): return main.forecast_ready(main.state.get("preview", {})), 5.0)
	hud.update(main.state, true)
	_check(hud._forecast_sites.size() > 0 and hud._forecast_sites[0].direction == main.sim.get_group(int(who.id)).direction and main.weather_for == int(who.id),
		"a forecast opened for a community shows that community first")
	var wind = main.society_view._wind_path
	var cast_ms := Time.get_ticks_msec()
	_check(wind._landing.is_empty(), "aiming rain leaves the sky alone")
	main.cast_pinned_weather()
	await _wait_for(func(): return main.state["society"]["events"].size() == 2, 5.0)
	var pair: Array = main.state.society.events
	_check(main.state.paused and pair.size() == 2 and pair[0].clouds > 0.0 and pair[0].wet == 0.0 and
		wind.visible and wind._landing.get("source") == pair[0].direction and wind._landing.get("end") == pair[1].direction,
		"rain answers on both ends while paused, before the ground gets wet (%d ms)" % (wind._landed_ms - cast_ms))
	_check(await _wait_for(func(): return not wind.visible, 3.0) and main.state.paused,
		"the rain sweep clears without advancing time")
	hud.update(main.state, true)
	var first_count: float = main.sim.get_weather_traces()[0].first_count_years
	_check(first_count > float(main.state.era_years) and "not counted yet" in hud._weather._balance.text and not "+0.0" in hud._weather._balance.text,
		"until the first count, the result says when food can change instead of a zero")
	_check(hud._weather.is_visible_in_tree() and main.sim.get_weather_traces().size() == 1 and
		main.weather_target == Vector3.ZERO, "casting opens this weather's history and releases the pin")
	_check(hud._weather._outlook.visible and hud._weather._outlook.text.begins_with("Forecast at casting"),
		"the receipt keeps the pinned outlook separate from food counted later")
	_check_weather_names(hud._weather)
	hud.close_readings()
	# The walkthrough plays Sandbox (chosen at the naming): the same rain, free. Chronicles' prices
	# are checked where they are charged, in the core (sim/tests/sim/modes_test.cpp).
	_check(is_equal_approx(main.state["society"]["mana"], mana_before_rain), "in Sandbox the rain is free: no mana spent")
	_check(shell._mode.text == "Sandbox" and shell._mode.is_visible_in_tree() and shell._free.text == "Everything is free" and not (shell._mana.get_parent() as Control).visible,
		"the bar says Sandbox, and counts no mana")
	_check(main.state["society"]["events"].size() == 2 and not main.state["society"]["events"][1]["player"],
		"and moves moisture downwind")
	var exp_who: Dictionary = main.sim.get_group_exposure(int(who.id))
	_check(exp_who.has("ordinary_food") and exp_who.has("exposed") and not bool(exp_who["exposed"]),
		"exposure reading reports ordinary capacity cleanly without a false alarm")
	# Physical feedback across powers while paused, with the interface hidden and reduced motion enabled.
	var prev_hidden: bool = main.interface_hidden
	var prev_reduced: bool = Game.settings.reduce_motion
	main.interface_hidden = true
	main.ui.visible = false
	main.society_view.apply_view_settings()
	Game.set_setting("reduce_motion", true)
	# Clear skies: light breaking through cleared clouds while paused, UI hidden, reduced motion on.
	main.sim.clear_skies(who.direction, 0)
	await _wait_for(func(): return wind.landing_state().kind == "clear_skies", 5.0)
	var cs_state: Dictionary = wind.landing_state()
	_check(main.state.paused and cs_state.active and cs_state.visible and cs_state.reduced and cs_state.age_s < 1.0,
		"clear skies gives immediate feedback while paused with UI hidden and reduced motion")
	_check(await _wait_for(func(): return not wind.landing_state().active, 3.0),
		"clear skies feedback finishes within a second")
	# Land raise & lower: ground lifting / water retreating, and water entering a lowered basin.
	main.sim.shape_land(who.direction, true, 120.0, 0)
	await _wait_for(func(): return wind.landing_state().kind == "land_raise", 5.0)
	var raise_state: Dictionary = wind.landing_state()
	_check(main.state.paused and raise_state.active and raise_state.visible and raise_state.reduced,
		"raising land shows immediate uplift feedback while paused with UI hidden")
	_check(await _wait_for(func(): return not wind.landing_state().active, 3.0),
		"raising land feedback clears within a second")
	main.sim.shape_land(who.direction, false, 120.0, 0)
	await _wait_for(func(): return wind.landing_state().kind == "land_lower", 5.0)
	var lower_state: Dictionary = wind.landing_state()
	_check(main.state.paused and lower_state.active and lower_state.visible,
		"lowering land shows immediate basin-entry feedback while paused with UI hidden")
	_check(await _wait_for(func(): return not wind.landing_state().active, 3.0),
		"lowering land feedback clears within a second")
	# Great Person birthplace stir: brief stir at birthplace while paused (no unearned teaching signs).
	main.sim.inspire(int(who.id), 0)
	await _wait_for(func(): return wind.landing_state().kind == "great_person", 5.0)
	var gp_state: Dictionary = wind.landing_state()
	_check(main.state.paused and gp_state.active and gp_state.visible,
		"birth of a Great Person stirs at their birthplace while paused with UI hidden")
	_check(await _wait_for(func(): return not wind.landing_state().active, 3.0),
		"birthplace stir clears within a second")
	# Restore UI and motion settings before continuing the walkthrough.
	Game.set_setting("reduce_motion", prev_reduced)
	main.interface_hidden = prev_hidden
	main.ui.visible = not prev_hidden
	main.society_view.apply_view_settings()
	main.set_speed(main.part2_speed(1.0))
	main.set_paused(false)
	await _wait_for(func(): return main.state["society"]["events"].size() >= 1 and main.state["society"]["events"][0]["clouds"] > 0.5, 10.0)
	_check(main.sim.get_texture_f_key() == 0, "the rain shows on the ground while it falls")
	await _wait_for(func(): return main.groups().any(func(g): return bool(g.get("hearth", false))), 20.0)
	_check(main.groups().any(func(g): return bool(g.get("hearth", false))),
		"the bands build a hearth where there is fuel and enough food to spare hands")
	# Enable only early milestones through the same menu the player uses.
	var bell: PopupMenu = main.ui._attention_button.get_popup()
	var stops := (1 << 3) | (1 << 4) | (1 << 5)
	for event in [3, 4, 5]:
		bell.id_pressed.emit(event)
	main.run_to_event()
	await _wait_for(func(): return main.state.get("paused", false) and main.state["society"]["interrupt"]["years"] > 0.0, 30.0)
	_check(main.state.get("paused", false) and main.state["society"]["interrupt"]["years"] > 0.0,
		"fast-forward stops on a selected notification")
	await tree.create_timer(0.3).timeout
	var stop: Dictionary = main.state["society"]["interrupt"]
	_check((stops & (1 << int(stop["kind"]))) != 0 and int(main.state["society"]["run_until"]) == 0,
		"fast-forward uses the bell selection and ends after pausing")
	var stop_place: bool = stop.get("has_place", false) and int(stop["kind"]) not in [0, 1, 9, 10, 11]
	_check(main.ui._stopped_icon.visible and main.ui._stopped_icon.tooltip_text != "",
		"and the time bar says why, on demand")
	var note: TimeNote = main.ui.shell.time_note
	_check(note.is_visible_in_tree() and note._words.text.begins_with("Stopped: ") and note._continue.visible and note._mute.visible,
		"with the reason, Continue and Don't stop for this again beside the play button (%s)" % note._words.text)
	_check(not stop_place or main.society_view._pins.size() > 0, "and a pin marks the place")
	Game.set_setting("attention", 0)
	await _wait_for(func(): return main.sim.get_texture_g_key() != 0, 5.0)
	_check(main.sim.get_texture_g_key() != 0 and main.globe._tex_g != null, "the season shows on the land (texture G)")
	_check(main.society_view._settlements.multimesh.instance_count == main.groups().size(),
		"every group has a settlement on the land")
	# The forecast framed the view on wherever the wind carried the rain: back to the homeland.
	await _wait_for(func(): return not main.rig.flying(), 5.0)
	main.rig.frame(main.region_view.center, main.LAND_DIST, main.rig.heading)
	await _wait_for(func(): return main.region_view.close and not main.society_view.river_mask.is_empty(), 5.0)
	await _wait_for(func(): return not main.rig.flying(), 5.0)  # the view goes to a stop's place by a flight
	_check(main.region_view.close and not main.society_view.river_mask.is_empty(), "the known land's rivers show close up")
	var historic := main.state.duplicate(true) as Dictionary
	var old_site := {"kind": 2, "cell": main.state["species"]["origin_cell"],
		"direction": main.state["species"]["direction"], "years": 0.0, "record": 0}
	historic["society"]["marks"] = [old_site]
	var site_view: SocietyView = main.society_view
	site_view._sync_old_sites(historic)
	_check(site_view._site_points.size() == 1 and SocietyView.old_site_at(historic, old_site["cell"]) == old_site,
		"an old village site keeps its inspection point and record")
	var scenery_items := []
	var probe := PlacesView.new()
	probe._ctx = {"sim": main.sim, "known": site_view._known(), "exag": site_view._exaggeration(), "rivers": site_view.river_mask}
	probe._ruin(old_site, 0, old_site["direction"], scenery_items, PackedByteArray(), 1.0, [])
	probe.free()
	_check(not scenery_items.is_empty() and not site_view.has_node("OldSiteGround") and
		not site_view.has_node("OldSitePaths") and not site_view.has_node("OldSiteFootings"),
		"an old village site draws as a ruin, through one path, with no ground disc or path of its own")
	var tip_mark := {"kind": 1, "cause": 1, "years": 40.0, "age_years": 123.0, "people_name": "the Vaikaitan", "left": "Low mounds where the houses stood",
		"later_years": 90.0, "later_people_name": "the Orsa", "stage": 3, "stage_t": 0.2, "works": 0, "burned": true}
	var tip_lines := SocietyView.ruin_lines(tip_mark)
	_check(SocietyView.ruin_title(tip_mark) == "Village left in war" and tip_lines.size() == 4 and String(tip_lines[0]).contains("Left in year") and
		String(tip_lines[0]).contains("about 125 years ago") and String(tip_lines[2]).begins_with("What is left: ") and
		String(tip_lines[3]).begins_with("Later, the Orsa settled beside it"), "a ruin's tip says how and when it ended, what is left and who came after")
	site_view._sync_old_sites(main.state)
	var rivers: Dictionary = main.sim.get_rivers()
	var inhabited: PackedByteArray = rivers["populated"]
	var reach := inhabited.find(1)
	_check(reach >= 0, "the known rivers include a populated reach")
	_check(not shell.panel_open("river"), "the gauge stays closed until a river is selected")
	if reach >= 0:
		var source: Vector3 = rivers["from"][reach]
		var course: PackedVector3Array = main.society_view._courses[reach]
		var clicked: Vector3 = main.society_view.river_at(course[course.size() / 2])
		_check(clicked == source, "the drawn river resolves to its populated reach")
		main.ui.part2.select_river(clicked)
		_check(shell.panel_open("river") and main.ui.part2._river_text.is_visible_in_tree() and main.ui.part2._river_text.text.contains("usual flow"),
			"selecting the reach opens its seasonal reading")
		main.ui.part2.close_readings()
		_check(not shell.panel_open("river"), "the gauge closes")
	main.ui.part2.toggle_trends()
	_check(shell.panel_open("trends") and main.ui.part2._trend_plot.is_visible_in_tree(), "Trends opens an annual chart")
	_check(main.ui.part2._trend_metric_buttons.size() == 9, "Sprint 7: Charts offers all 9 metrics")
	main.ui.part2._select_trend_metric(3)
	_check(main.ui.part2._trend_lowest_box.visible and main.ui.part2._trend_record_box.visible, "Sprint 7: Food reserves chart names lowest-reserve place")
	main.ui.part2.close_readings()
	# Sprint 7: text_size setting updates ShellTheme scale and saves cleanly.
	Game.set_setting("text_size", 1.15)
	_check(is_equal_approx(ShellTheme.text_scale, 1.15) and ShellTheme.px(ShellTheme.MIN_FONT) >= 17, "Sprint 7: text_size scales UI typography")
	Game.set_setting("text_size", 1.0)
	# Sprint 7: F1 help is searchable and puts Camera basics first.
	main.ui.toggle_help()
	var help_headings: Array = main.ui._help_list.get_children().map(func(c): return (c.get_child(0) as Label).text if c.get_child_count() > 0 and c.get_child(0) is Label else "")
	_check(not help_headings.is_empty() and help_headings[0] == "Camera basics", "Sprint 7: F1 puts Camera basics first")
	main.ui._help_search.text = "ledger"
	main.ui._help_search.text_changed.emit("ledger")
	var filtered_labels: Array = main.ui._help_list.find_children("*", "Label", true, false)
	_check(filtered_labels.any(func(l): return (l as Label).text.to_lower().contains("ledger")), "Sprint 7: F1 search filters shortcuts")
	main.ui._help_search.text = ""
	main.ui._help_search.text_changed.emit("")
	main.ui.toggle_help()
	# Sprint 7: Chronicles groups identical quotes at a place with a count.
	var dup_list := [
		{"text": "Too many mouths.", "years": 20.0, "misleading": false, "resolved": false, "truth": ""},
		{"text": "Too many mouths.", "years": 15.0, "misleading": false, "resolved": false, "truth": ""},
		{"text": "Different voice.", "years": 18.0, "misleading": false, "resolved": false, "truth": ""},
	]
	var grouped_v: Array = ChroniclesPanel._group_voices(dup_list)
	_check(grouped_v.size() == 2 and int(grouped_v[0]["count"]) == 2, "Sprint 7: identical quotes at a place group with a count")
	Game.set_news_override(-1, 0)  # earlier steps cycled some kinds
	main.ui._attention_button.get_popup().id_pressed.emit(5)
	await _wait_for(func(): return Game.news_override(5) == 1 and main.state["society"]["attention"] == Game.ATTENTION_SCALED, 5.0)
	_check(Game.news_override(5) == 1 and Game.news_override(4) == 0
		and main.state["society"]["attention"] == Game.ATTENTION_SCALED,
		"the First harvest entry overrides only that event, on top of the scaled default")
	Game.set_news_override(-1, 0)
	Game.set_setting("attention", 0)
	Game.set_setting("show_labels", false)
	Game.set_setting("show_routes", false)
	_check(not main.society_view._overlay.visible and not main.society_view.trade._lines.visible,
		"View can hide map annotations and route lines")
	Game.set_setting("show_labels", true)
	Game.set_setting("show_routes", true)
	_act("toggle_interface")
	_check(not main.ui.visible and not main.society_view._overlay.visible, "F10 hides the HUD and map labels")
	_act("toggle_interface")
	_check(main.ui.visible and main.society_view._overlay.visible, "F10 brings the interface back")
	_check_landscape_view()
	await _check_far_view()
	main.set_speed(10)
	await _wait_for(func(): return (main.state["speed_index"] == main.max_speed_index()
		and main.ui._speed_label.text == main.state["speed_names"][main.state["speed_index"]]), 5.0)
	_check(main.state["speed_index"] <= rules["last_speed_index"] and main.state["speed_names"].size() == rules["speeds"].size(),
		"Part 2 has its own speeds, a second to 30 years a second")
	_check(main.ui._speed_label.text == main.state["speed_names"][main.state["speed_index"]], "and the time bar names them")
	# Sprint 12 (decision 4): the calendar counts the planet's years; the Earth-years setting shows Earth years.
	_check(main.ui._clock_text(main.state).begins_with("Year %d " % Game.part2_year(float(main.state["era_years"]))),
		"the clock counts the planet's years from the emergence")
	Game.set_setting("earth_years", true)
	_check(main.ui._clock_text(main.state).begins_with("Earth year"), "and Earth years with that setting")
	Game.set_setting("earth_years", false)
	# Dec 7, 2026 (owner): the one Options control also switches the slow speeds (a second to a week a
	# second) between the planet's own day and Earth's, and the Graphics row stays beside it.
	main.set_speed(3)
	await _wait_for(func(): return int(main.state.get("speed_index", -1)) == 3, 3.0)
	await tree.create_timer(0.3).timeout
	var planet_yps: float = float(main.state["speed_years_per_second"])
	var planet_day: float = planet_yps * float(main.state["year_earth_years"]) * 365.25  # Earth days a second
	_check(not bool(main.state.get("earth_units", true)) and absf(planet_day - 1.0) < 0.2 and main.ui._speed_label.text == "1 day/s",
		"the slow speeds count the planet's own day by default (a day a second is %.4f Earth days)" % planet_day)
	Game.set_setting("earth_years", true)
	await _wait_for(func(): return bool(main.state.get("earth_units", false)), 3.0)
	await tree.create_timer(0.3).timeout
	var earth_day: float = float(main.state["speed_years_per_second"]) * float(main.state["year_earth_years"]) * 365.25
	_check(bool(main.state.get("earth_units", false)) and absf(earth_day - 1.0) < 1e-6 and main.ui._speed_label.text == "1 Earth day/s",
		"the Earth-years setting makes them Earth's, labelled so (%.6f Earth days a second)" % earth_day)
	Game.set_setting("earth_years", false)
	await _wait_for(func(): return not bool(main.state.get("earth_units", true)), 3.0)
	var opts := OptionsPanel.new()
	main.add_child(opts)
	await tree.process_frame
	_check(opts._graphics != null and opts._earth_years != null and opts._graphics.item_count == GraphicsQuality.NAMES.size(),
		"Options keeps its Graphics row and its Earth-years row")
	Game.settings_changed.disconnect(opts.refresh)
	opts.free()
	main.set_speed(10)
	await tree.create_timer(0.3).timeout
	# Sprint 12 (review F13): Esc closes an open panel before it opens the menu.
	main.toggle_history()
	_check(shell.panel_open("record") and main.history_panel.is_visible_in_tree(), "the record opens")
	_act("cancel")
	_check(not shell.panel_open("record") and not main.pause_menu.is_open, "Esc closes the record, not opening the menu")
	main.toggle_chronicles()
	_check(shell.panel_open("voices"), "the chronicles open")
	_act("cancel")
	_check(not shell.panel_open("voices") and not main.pause_menu.is_open, "and Esc closes them")
	# The shortcuts reach the people's record and the chronicles, and nothing planetary.
	_act("record")
	_check(shell.panel_open("record") and not main.chronicles_panel.is_visible_in_tree(), "the record key opens the record")
	_check(shell._title.text == "The record" and main.history_panel.get_child_count() > 0, "and it is the people's record")
	_act("chronicles")
	_check(shell.panel_open("voices") and main.chronicles_panel.is_visible_in_tree() and not main.history_panel.is_visible_in_tree(), "the chronicles key opens them in its place")
	_act("chronicles")
	_check(not shell.panel_open("voices") and not main.chronicles_panel.is_visible_in_tree(), "the same key puts them away")
	hud_closed(shell)
	_check(not shell.panel_open() and shell.showing() != "build", "and nothing reopens a planetary panel")
	# A Ledger for a Growing World: the ledger opens on its key with the places listed, Esc closes it,
	# a followed place stands in the outliner (and in the next snapshot), and a society view is drawn.
	_act("ledger")
	_check(UiMotion.is_shown(main.ledger_panel), "the ledger key opens the ledger")
	await _wait_for(func(): return int(main.ledger_book.get("places", {}).get("count", 0)) > 0, 5.0)
	var book_places: Dictionary = main.ledger_book.get("places", {})
	_check(int(book_places.get("count", 0)) == main.groups().size(), "the ledger lists every place")
	main.ledger_panel.show_tab(4)
	_check(main.ledger_panel._table.expandable and main.ledger_panel._summary.text.contains("240"), "Sprint 7: Timeline expands inline and states 240-entry capacity")
	if main.ledger_panel._table.order.size() > 0:
		var r0 := int(main.ledger_panel._table.order[0])
		main.ledger_panel._table.toggle_expand(r0)
		_check(main.ledger_panel._table.expanded.has(r0), "Sprint 7: clicking a Timeline row expands it in place without closing the ledger")
	main.ledger_panel.show_tab(1)
	_act("cancel")
	_check(not UiMotion.is_shown(main.ledger_panel) and not main.pause_menu.is_open, "Esc closes the ledger")
	if int(book_places.get("count", 0)) > 0:
		var followed_id := int(book_places.id[0])
		main.follow(1, followed_id, true)
		await _wait_for(func(): return Array(main.state.get("society", {}).get("follows", PackedInt32Array())) == [1, followed_id], 5.0)
		_check(Array(main.state.get("society", {}).get("follows", PackedInt32Array())) == [1, followed_id], "a followed place reaches the snapshot")
		await tree.process_frame
		_check(main.outliner.visible and main.outliner._rows.get_child_count() == 1, "and the outliner lists it")
		main.follow(1, followed_id, false)
		await _wait_for(func(): return main.followed().is_empty() and main.state.get("society", {}).get("follows", PackedInt32Array()).is_empty(), 5.0)
		_check(main.followed().is_empty(), "unfollowed, it leaves the list")
	_act("society_view_1")
	_check(main.globe.overlay == Globe.SOCIETY, "Alt+1 shows the population view")
	_check(main.globe._surface_params.get("society_map_view") == -1, "the map waits for its own data")
	await _wait_for(func(): return main._society_task < 0 and main._society_tex != null, 10.0)
	_check(main._society_tex != null and main._society_tex.get_width() == main.SOCIETY_MAP_SIZE.x, "and its picture is built off the main thread")
	_check(main.globe._surface_params.get("society_map_view") == 0, "the uploaded picture is for population")
	# Living Resources: the tenth view, on Alt+0, shows where the wild ancestors grow.
	_act("society_view_10")
	_check(main.globe.overlay == Globe.SOCIETY + 9, "Alt+0 shows the crops and herds view")
	_check(main.globe._surface_params.get("society_map_view") == -1, "crops never read the previous population picture")
	var crops: PackedByteArray = main.sim.society_map(9, 64, 32)
	var wild_px := 0
	for i in range(0, crops.size(), 4):
		wild_px += int(crops[i] > 0 and crops[i + 3] == 255)
	_check(wild_px > 0, "and wild ancestors grow somewhere on the planet")
	_act("society_view_1")  # back to the population view, so the same key can put it away
	_act("society_view_1")
	_check(main.globe.overlay == 0, "the same key puts it away")
	# Whole-game UI: a release whose press was a panel's is not a click on the land behind it.
	shell.close()
	_click(MOUSE_BUTTON_LEFT, false, main.get_viewport().get_visible_rect().size * 0.5)
	_check(shell.showing() == "", "a release that began on a panel selects nothing on the land")
	# A game loaded in Part 2: its last stop is history, not news.
	var gauge_before_save: Dictionary = main.state["society"].get("river_gauge", {}).duplicate()
	var saves0: int = main.state.get("saves_done", 0)
	main.save_to_slot("Flow test, Part 2")
	await _wait_for(func(): return main.state.get("saves_done", 0) > saves0, 10.0)
	main.ui.hide_interrupt()
	main.society_view.clear_pins()
	main.ledger_panel.toggle()
	main.load_slot(Game.slot_id("Flow test, Part 2"))
	_check(not UiMotion.is_shown(main.ledger_panel), "loading a world puts the open ledger away")
	await _wait_for(func(): return main._era_seen == 1 and main.state.get("locked", false), 30.0)
	await tree.create_timer(0.5).timeout
	var gauge_after_load: Dictionary = main.state["society"].get("river_gauge", {})
	_check(not gauge_before_save.is_empty() and gauge_after_load.get("direction") == gauge_before_save.get("direction") and
		gauge_after_load.get("improved") == gauge_before_save.get("improved"), "the river gauge survives saving and reopening the world")
	_check(main.state["society"]["interrupt"]["years"] > 0.0 and not main.ui._stopped_icon.visible and main.society_view._pins.is_empty(),
		"a game loaded in Part 2 doesn't show its last stop as news")
	await _wait_for(func(): return shell.showing() == "world", 5.0)
	_check(main.ui.part2.visible and shell.people and shell._world.visible and not shell._build.visible and shell.showing() == "world",
		"and opens on the world at a glance, as entering Part 2 does (%s)" % shell.showing())
	Game.set_setting("attention", 0)
	main.ui.part2.update(main.state, true)
	await tree.process_frame
	var alive: Array = main.state["society"]["peoples"].filter(func(p): return int(p.get("groups", 0)) > 0)
	shell.open("world", {}, "new")
	var listed: Array = GameShell._buttons(shell._page).filter(func(b): return alive.any(func(p): return (b as Button).accessibility_name.begins_with(Part2Hud.people_name(p))))
	_check(listed.size() == mini(alive.size(), 4), "each people is listed on the world's page (%d of %d)" % [listed.size(), alive.size()])
	(listed[0] as Button).pressed.emit()
	await tree.process_frame
	_check(shell.showing() == "people" and shell._page.get_child_count() >= 4, "a click opens a people's page")
	shell.close()
	main.set_paused(true)
	main.history_panel.refresh(true)
	await tree.process_frame
	_check(main.history_panel.get_child_count() > 4, "the record lists the society's years")
	for m in main.state["eon"]["milestones"]:
		_check(not main.history_panel.get_children().any(func(c): return c is Label and (c as Label).text == String(m["title"])),
			"the sidebar holds no planet milestone: " + String(m["title"]))
	_check(not main.history_panel.get_children().any(func(c): return c is Button and (c as Button).text.contains("Replay")),
		"Part 2's sidebar has no eons replay entry")
	var rec: Array = main.sim.get_record()
	_check(not rec.is_empty(), "the society's record has entries")
	main.show_record_chain(int(rec[-1]["id"]))
	await tree.process_frame
	_check(main.history_panel.is_visible_in_tree() and main.history_panel._chain_from == int(rec[-1]["id"])
		and (main.history_panel.get_child(0) as Button).text == "Show the whole record",
		"the history panel opens traced back from a record entry")
	main.history_panel._clear_chain()
	main.toggle_history()
	await _wait_for(func(): return not main.history_panel.is_visible_in_tree(), 2.0)
	# Historical Atlas: open from Chronicles, scrub timeline without altering simulation, browse, and exit cleanly.
	var era_before_atlas := float(main.state.get("era_years", 0.0))
	var pose_before_atlas: Dictionary = main.ui.shell.pose()
	main.set_paused(true)
	await _wait_for(func(): return main.state.get("paused", false), 5.0)
	main.do_action("atlas")
	await tree.process_frame
	await tree.process_frame
	_check(main.ui.shell.showing() == "atlas" and main.society_view.atlas_overlay.is_active(),
		"Historical Atlas opens via action and activates its map overlay")
	var atlas_page = main.ui.shell._page
	_check(atlas_page != null and not atlas_page._dossier.is_empty(),
		"Historical Atlas selects an initial recorded subject")
	if atlas_page != null:
		atlas_page._set_scrub_year(1)
		await tree.process_frame
		_check(atlas_page._scrub_year == 1 and absf(float(main.state.get("era_years", 0.0)) - era_before_atlas) < 1e-6,
			"scrubbing Historical Atlas year does not rewind or alter simulation time")
		atlas_page.select_subject("people", 0, false)
		await tree.process_frame
		await tree.process_frame
		_check(atlas_page._kind == "people" and atlas_page._id == 0,
			"Historical Atlas switches cleanly to a people's lineage")
		# Removed/missing ruin or event must stay explicitly unavailable (never silently replaced).
		atlas_page.select_subject("ruin", "ruin:missing:0000000000000000:0:0:0:0:00000000", false)
		await tree.process_frame
		await tree.process_frame
		_check(atlas_page._unavailable and atlas_page._dossier.is_empty() and atlas_page._kind == "ruin"
			and not main.society_view.atlas_overlay.is_active(),
			"missing ruin shows unavailable state and clears map overlay instead of jumping to another site")
		atlas_page.select_subject("ruin", 0, false)
		await tree.process_frame
		await tree.process_frame
		_check(atlas_page._unavailable and atlas_page._dossier.is_empty() and atlas_page._kind == "ruin",
			"legacy integer ruin index is rejected as unavailable instead of resolving an arbitrary mark")
		atlas_page.select_subject("event", 9999999, false)
		await tree.process_frame
		await tree.process_frame
		_check(atlas_page._unavailable and atlas_page._dossier.is_empty() and atlas_page._kind == "event",
			"missing event id shows unavailable state instead of jumping to another subject")
	main.ui.shell.close()
	await tree.process_frame
	await tree.process_frame
	_check(main.ui.shell.showing() != "atlas" and not main.society_view.atlas_overlay.is_active(),
		"exiting Historical Atlas clears its map overlay and returns to Chronicles play")
	main.ui.shell.restore_pose(pose_before_atlas)
	# Sprint 7: the peoples, renaming, the chronicles, the river tool.
	var so: Dictionary = main.state["society"]
	_check(so["peoples"].size() >= 1 and String(so["peoples"][0]["name"]) == "the Flowfolk", "the first people carry the species' name")
	# Sprint 11 (playtest): places have names, not distances from the homeland.
	var places11: Array = []
	for g in main.groups():
		places11.append(String(g.get("place", "")))
	_check(places11.all(func(p): return not p.contains(" km ")) and places11.all(func(p): return p.contains(" of ")),
		"villages' places are named regions: " + ", ".join(places11.slice(0, 4)))
	main.sim.rename_people(0, "Riverfolk")
	await _wait_for(func(): return String(main.state["society"]["peoples"][0]["name"]) == "the Riverfolk", 5.0)
	_check(String(main.state["society"]["peoples"][0]["name"]) == "the Riverfolk", "a people can be renamed")
	# Towns and Cities: a place and the land's region can be renamed, and the dialog for it opens.
	var g0: Dictionary = main.groups()[0]
	var gid := int(g0["id"])
	main.sim.rename(0, gid, Vector3.UP, "Testford")
	await _wait_for(func(): return String(main.sim.get_group(gid).get("name", "")) == "Testford", 5.0)
	_check(String(main.sim.get_group(gid).get("name", "")) == "Testford", "a place can be renamed")
	var here: Vector3 = main.sim.cell_center(int(g0["cell"]))
	var region: Dictionary = main.sim.region_at(here)
	main.sim.rename(1, -1, here, "Vellmark")
	await _wait_for(func(): return String(main.sim.region_at(here).get("name", "")) == "Vellmark", 5.0)
	_check(not region.is_empty() and String(main.sim.region_at(here).get("name", "")) == "Vellmark",
		"a region can be renamed (it was %s)" % String(region.get("name", "?")))
	main.rename_thing({"kind": 0, "id": gid, "where": Vector3.UP, "name": "Testford", "what": "Testford, a test"})
	_check(main.name_dialog.is_open, "the rename dialog opens")
	var cancel := InputEventAction.new()
	cancel.action = "cancel"
	cancel.pressed = true
	main.name_dialog._input(cancel)
	_check(not main.name_dialog.is_open, "the rename dialog closes on the cancel key")
	_check(main.sim.get_voices().size() > 0, "the people's voices are heard")
	# Sprint 11 (playtest): the time bar keeps its width whatever the date says.
	var clock_text: String = main.ui._clock.text
	main.ui._clock.text = "Year 1"
	var w_short: float = main.ui.time_row.get_combined_minimum_size().x
	main.ui._clock.text = "Year 12345 of the Riverfolk-and-their-long-name   ·   lean season   ·   day shown slowed"
	var w_long: float = main.ui.time_row.get_combined_minimum_size().x
	main.ui._clock.text = clock_text
	_check(absf(w_short - w_long) < 0.5, "the time bar keeps one width as the date's text changes (%.0f, %.0f px)" % [w_short, w_long])
	# Sprint 11 (playtest): slower speeds, down to real time, and the hour on the clock there.
	var names11: PackedStringArray = main.state.get("speed_names", PackedStringArray())
	_check(names11.size() == 10 and names11[0] == "1 second/s" and names11[5] == "1 season/s" and names11[6] == "1 year/s",
		"Part 2's speeds reach down to a second a second: " + ", ".join(names11))
	var speed_was: int = int(main.state["speed_index"])
	main.set_speed(0)
	await _wait_for(func(): return int(main.state.get("speed_index", -1)) == 0, 3.0)
	await tree.process_frame
	await tree.process_frame
	_check(main.ui._speed_label.text == "1 second/s" and main.ui._clock.text.contains(", ") and main.ui._clock.text.contains(":"),
		"at a second a second the clock gives the day and the hour: " + main.ui._clock.text)
	main.set_speed(speed_was)
	await _wait_for(func(): return int(main.state.get("speed_index", -1)) == speed_was, 3.0)
	# Sprint 11: goods, routes and boats.
	var so11: Dictionary = main.state["society"]
	_check((so11.get("goods", PackedStringArray()) as PackedStringArray).size() == 21 and so11.has("routes_key")
		and main.sim.get_trade_routes() is Array, "the state carries the goods and a key to the routes, fetched on demand")
	var g11: Dictionary = main.groups()[0]
	var e11: Dictionary = main.sim.get_economy(int(g11["id"]))
	_check((e11.get("made", PackedFloat64Array()) as PackedFloat64Array).size() == 21, "and what each village makes, uses and trades, on demand")
	_check(main.society_view.trade != null and main.society_view.trade.get_parent() == main.society_view, "trade is drawn with the people")
	var sea_pair := {"a": 1, "b": 2, "open": true, "sea": true, "main_good": 4, "routes": [
		{"from": 1, "to": 2, "good": 4, "open": true, "arrived_last": 1200.0, "delivered": 0.9, "land_days": 0.5, "river_days": 0.0, "sea_days": 2.0},
		{"from": 2, "to": 1, "good": 0, "open": true, "arrived_last": 300.0, "delivered": 0.95, "land_days": 0.5, "river_days": 0.0, "sea_days": 2.0}]}
	var info11 := TradeView.route_info(sea_pair, {1: {"place": "the coast west"}, 2: {"place": "the coast east"}}, so11)
	var text11 := " | ".join(info11.get("lines", []))
	_check(text11.contains("Timber to the coast east: 1,200 a year · 90% arrives") and text11.contains("2 days by sea"),
		"a sea route's pointer says what it carries, how much arrives and how long it takes: " + text11)
	var made11 := PackedFloat64Array([100.0, 0.0, 0.0, 0.0, 900.0, 10.0, 0.0])
	var in11 := PackedFloat64Array([150.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0])
	var out11 := PackedFloat64Array([0.0, 0.0, 0.0, 0.0, 400.0, 0.0, 0.0])
	for ledger in [made11, in11, out11]:
		ledger.resize(15)
	out11[6] = 25.0
	var v11 := TradeView.village_lines({"population": 1000.0, "econ": {"made": made11, "in": in11, "out": out11, "craft": 0.4}}, so11)
	_check(v11.size() >= 3 and String(v11[0]).begins_with("Makes timber, grain") and " | ".join(v11).contains("15% of their food comes by trade"),
		"a village's pointer says what it makes and what it trades: " + " | ".join(v11))
	_check(" | ".join(v11).contains("copper") and not " | ".join(v11).contains("iron"), "only traded ore appears")
	# Living Resources: grain by its kind, what it lives by, how far it is bred, and the sicknesses it came through.
	var k11 := TradeView.village_lines({"population": 1000.0, "crop": 2, "econ": {"made": made11, "in": in11, "out": out11, "grain_in": 1 << 3}}, so11)
	var l11 := TradeView.living_lines({"way": 1, "crop": 2, "herd": 5, "fibre_crop": 8, "ills": (1 << 5) | (1 << 6),
		"ill_ago": PackedInt32Array([0, 0, 65]), "exposed": 1 << 4,
		"bred": PackedFloat32Array([0.0, 0.0, -1.5, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0])})
	var kt11 := " | ".join(k11) + " | " + " | ".join(l11)
	_check(String(k11[0]).begins_with("Makes timber, marsh grain") and kt11.contains("Gets grain (root crop)")
		and kt11.contains("Grows the marsh grain; sows the hot-country fibre for cloth; keeps the great grazer")
		and kt11.contains("Their marsh grain is bred for land 1.5° colder than its wild kind")
		and kt11.contains("The great grazer's sickness goes round among them")
		and kt11.contains("Came through the cold-country herd's sickness 65 years ago: those born since have no defence")
		and kt11.contains("Long among keepers of the hill flock"),
		"a place's pointer names its crop, fibre and herd, its grain by kind, its breeding and its sicknesses: " + kt11)
	main.toggle_chronicles()
	await tree.process_frame
	_check(main.chronicles_panel.is_visible_in_tree() and main.chronicles_panel.find_children("*", "Label", true, false).size() >= 3, "L opens the chronicles, by place")
	main.toggle_chronicles()
	# The river tool: aimed beside a river, previewed before it is paid for.
	var r: Dictionary = main.sim.get_rivers()
	var from: PackedVector3Array = r.get("from", PackedVector3Array())
	var flow: PackedFloat32Array = r.get("flow_km3", PackedFloat32Array())
	var found := false
	var mana_now: float = main.state["society"]["mana"]
	var origin: Vector3 = main.state["species"]["direction"]
	var nearby: Array[int] = []
	for i in from.size():
		if flow[i] >= float(rules["river"]["min_flow_km3"]):
			nearby.append(i)
	# The river list now spans the planet, but this new society can only
	# preview a diversion near home. Try the closest reaches first.
	nearby.sort_custom(func(a: int, b: int) -> bool: return from[a].dot(origin) > from[b].dot(origin))
	main.weather_tool = main.RIVER_TOOL  # armed directly: the mana check comes with the click
	var deadline := Time.get_ticks_msec() + 20000
	for i in nearby:
		if found or Time.get_ticks_msec() >= deadline:
			break
		var p: Vector3 = from[i]
		var east := Vector3.UP.cross(p).normalized()
		for k in 6:
			if Time.get_ticks_msec() >= deadline:
				break
			var side := east.rotated(p, k * TAU / 6.0)
			var target := (p + side * 60.0 / 6371.0).normalized()
			var previous: int = main._preview_version
			main.set_tool_target(target)
			var preview_ready := func() -> bool:
				return main._preview_version != previous and main.state.get("river_preview", {}).get("armed", false)
			var published := await _wait_for(preview_ready, 2.0)
			if published and main.state["river_preview"].get("valid", false):
				found = true
				break
	_check(found, "the river tool finds land beside a river")
	_check(main.tool_preview_text().begins_with("Move a river") and main.state["river_preview"].get("summary", "") != "",
		"moving a river is previewed: the new course, the old bed, the cost")
	if mana_now < float(rules["river"]["cost"]):
		_check(not main.tool_preview_text().contains("Not enough mana"), "and in Sandbox never refused for want of mana")
	main.set_tool_target(Vector3.ZERO)
	main.set_tool(-1)
	# Sprint 10: the land brush and the salt tool, among the powers; previewed, and
	# a refusal costs nothing.
	_check(main.ui.part2._tools.size() == 18 and Part2Hud.GROUPS.size() == 6 and Part2Hud.TOOL_GROUPS.size() == 18,
		"the powers' page holds six original tools, three climate tools, four decades and five powers in six groups")
	var home: Vector3 = main.state["species"]["direction"]
	# Powers That Grow: a power armed at the homeland is previewed by the core, priced by the people, and shown in the workspace.
	main.weather_tool = main.PLAGUE_TOOL
	main.set_tool_target(home)
	var power_ready := func() -> bool:
		var p: Dictionary = main.state.get("power_preview", {})
		return p.get("armed", false) and int(p.get("tool", -1)) == main.PLAGUE_TOOL and (p.get("summary", "") != "" or p.get("reason", "") != "")
	await _wait_for(power_ready, 5.0)
	var pp: Dictionary = main.state.get("power_preview", {})
	_check(pp.get("armed", false) and (not pp.get("valid", false) or float(pp.get("cost", 0.0)) >= float(pp.get("base_cost", 1.0))),
		"a plague is previewed at the homeland, its price at least the base")
	main.ui.part2.update(main.state, true)
	await tree.process_frame
	_check(main.ui.shell.panel_open("power") and main.ui.part2._preview_box.is_visible_in_tree() and main.ui.part2._preview_box.get_child_count() > 0, "and shows it in the workspace")
	main.set_tool_target(Vector3.ZERO)
	main.set_tool(-1)
	# Living Resources: letting a wild herd spread is previewed by the core too, with a plan or a reason.
	main.weather_tool = main.SPREAD_TOOL
	main.set_spread_plant(false)
	main.set_tool_target(home)
	var spread_ready := func() -> bool:
		var p: Dictionary = main.state.get("power_preview", {})
		return p.get("armed", false) and int(p.get("tool", -1)) == main.SPREAD_TOOL and (p.get("summary", "") != "" or p.get("reason", "") != "")
	await _wait_for(spread_ready, 5.0)
	var spread: Dictionary = main.state.get("power_preview", {})
	_check(spread.get("armed", false) and not spread.get("open", true) and (spread.get("valid", false) == (int(spread.get("kind", -1)) >= 4)),
		"a herd's spread is previewed at the homeland: a wild herd, or the reason there is none")
	main.set_spread_plant(true)
	main.set_tool_target(Vector3.ZERO)
	main.set_tool(-1)
	var mana_before: float = float(main.state["society"]["mana"])
	main.weather_tool = main.SHAPE_TOOL  # armed directly: the mana check comes with the click
	main.set_shape(false, 100.0)
	main.set_tool_target(home)
	await _wait_for(func(): return main.state.get("shape_preview", {}).get("armed", false) and main.state["shape_preview"].get("summary", "") != "", 5.0)
	var sp: Dictionary = main.state.get("shape_preview", {})
	_check(sp.get("valid", false) and float(sp.get("cost", 0.0)) > 0.0 and (sp.get("cells", PackedVector3Array()) as PackedVector3Array).size() >= 2,
		"the land brush previews the districts it moves and what it costs")
	main.ui.part2.update(main.state, true)
	await tree.process_frame
	_check(main.ui.shell.panel_open("power") and main.ui.part2._preview_box.is_visible_in_tree() and main.ui.part2._preview_box.get_child_count() > 0, "and shows it in the workspace")
	main.weather_tool = main.REVEAL_TOOL
	main.set_tool_target(home)
	await _wait_for(func(): return main.state.get("reveal_preview", {}).get("armed", false) and main.state["reveal_preview"].get("reason", "") != "", 5.0)
	var vp: Dictionary = main.state.get("reveal_preview", {})
	_check(not vp.get("valid", true) and String(vp.get("reason", "")) != "", "salt is refused where the land holds none, with the reason")
	# Sprint 11 (playtest): the places it would accept are offered with it: none here is refused by the rule.
	_check(vp.has("eligible") and (vp["eligible"] as PackedVector3Array).size() == (vp["eligible_corners"] as Array).size(),
		"the salt tool marks where salt can be laid bare (%d places)" % (vp.get("eligible", PackedVector3Array()) as PackedVector3Array).size())
	var offered_ok := true
	for at in (vp.get("eligible", PackedVector3Array()) as PackedVector3Array).slice(0, 3):
		main.set_tool_target(at)
		await _wait_for(func(): return (main.state.get("reveal_preview", {}).get("direction", Vector3.ZERO) as Vector3).angle_to(at) < 1e-4, 5.0)
		offered_ok = offered_ok and main.state["reveal_preview"].get("valid", false)
	_check(offered_ok, "and each place marked is one the tool accepts")
	# Restless Ground: easing the ground is previewed at the pointer; far from
	# the known land it is refused with a reason.
	main.weather_tool = main.EASE_TOOL
	main.set_tool_target(-home)
	await _wait_for(func(): return main.state.get("ease_preview", {}).get("armed", false) and main.state["ease_preview"].get("reason", "") != "", 5.0)
	var ep: Dictionary = main.state.get("ease_preview", {})
	_check(ep.get("armed", false) and not ep.get("valid", true) and String(ep.get("reason", "")) != "",
		"easing the ground is refused beyond the known land, with the reason")
	main.ui.part2.update(main.state, true)
	await tree.process_frame
	_check(main.ui.shell.panel_open("power") and main.ui.part2._preview_box.is_visible_in_tree() and main.ui.part2._preview_box.get_child_count() > 0, "and its preview shows in the workspace")
	main.weather_tool = main.REVEAL_TOOL
	main.set_tool_target(home)
	_check(absf(float(main.state["society"]["mana"]) - mana_before) < 1e-6, "previews and refusals cost no mana")
	# Sprint 11 (playtest): with a tool armed, a click and drag is the tool's; the camera doesn't turn.
	main.come_down(true, home)
	await tree.process_frame
	await tree.process_frame
	_check(main.region_view.close, "the close-up view, for the camera checks")
	if main.region_view.close:
		var heading0: float = main.rig.heading
		var tilt0: float = main.rig.tilt
		var at: Vector2 = main.get_viewport().get_visible_rect().size * 0.5
		_click(MOUSE_BUTTON_LEFT, true, at)
		var drag := InputEventMouseMotion.new()
		drag.position = at + Vector2(80, 40)
		drag.relative = Vector2(80, 40)
		main._unhandled_input(drag)
		_click(MOUSE_BUTTON_LEFT, false, at + Vector2(80, 40))
		_check(main.rig.heading == heading0 and main.rig.tilt == tilt0, "a drag with a tool armed doesn't turn the camera")
		var before_grab: Vector3 = main.rig.target
		_click(MOUSE_BUTTON_RIGHT, true, at)
		main._unhandled_input(drag)
		_click(MOUSE_BUTTON_RIGHT, false, at)
		_check(main.rig.target.angle_to(before_grab) > 1e-6, "right-drag moves the ground with an act selected")
		var heading1: float = main.rig.heading
		var tilt1: float = main.rig.tilt
		await _hold("camera_rotate_left")
		await _hold("camera_tilt_down")
		_check(main.rig.heading != heading1 and main.rig.tilt != tilt1, "and the turn and tilt keys turn it and tilt it")
		# Standard Controls: the move keys slide the view. Left is reserved for actions.
		var target1: Vector3 = main.rig.target
		await _hold("camera_forward")
		_check(main.rig.target.angle_to(target1) > 1e-5, "the move keys slide the close-up view over the land")
		var tool_before: int = main.weather_tool
		main.weather_tool = -1
		target1 = main.rig.target
		var heading2: float = main.rig.heading
		_click(MOUSE_BUTTON_LEFT, true, at)
		main._unhandled_input(drag)
		_click(MOUSE_BUTTON_LEFT, false, at + Vector2(80, 40))
		_check(main.rig.target == target1 and main.rig.heading == heading2,
			"a left drag without a tool leaves the view alone")
		# A right-click without a drag puts the tool down.
		main.weather_tool = main.REVEAL_TOOL
		_click(MOUSE_BUTTON_RIGHT, true, at)
		_click(MOUSE_BUTTON_RIGHT, false, at)
		_check(main.weather_tool == -1, "a right-click puts the tool down")
		main.weather_tool = tool_before
		# Sprint 11 (playtest): the compass turns with the view.
		main.rig.frame(main.rig.target, main.rig.dist, 0.0, deg_to_rad(50.0))
		await tree.create_timer(1.0).timeout
		var d0: Array = main.ui.compass.directions()
		main.rig.heading = PI
		await tree.create_timer(1.0).timeout
		var d1: Array = main.ui.compass.directions()
		_check(not d0.is_empty() and not d1.is_empty() and (d0[0] as Vector2).y < -0.5 and (d1[0] as Vector2).y > 0.5
			and (d0[1] as Vector2).x > 0.5,
			"the compass points north up the screen looking north, down looking south, with east to the right")
		# Sprint 11 (playtest): the continent map follows the view, and a click on it moves the view.
		await tree.create_timer(0.5).timeout
		var cm: ContinentMap = main.ui.continent_map
		_check(cm.visible and cm._tex != null and cm.to_map(main.rig.target).distance_to(Vector2(ContinentMap.PX, ContinentMap.PX) * 0.5) < 40.0,
			"the continent map shows the land around the view")
		var before_t: Vector3 = main.rig.target
		var want_t := cm.to_dir(Vector2(ContinentMap.PX * 0.5 + 25.0, ContinentMap.PX * 0.5))
		cm.look_at_map(Vector2(ContinentMap.PX * 0.5 + 25.0, ContinentMap.PX * 0.5))
		await _wait_for(func(): return not main.rig.flying(), 5.0)
		_check(main.rig.target.angle_to(before_t) > 1e-4 and main.rig.target.angle_to(want_t) < before_t.angle_to(want_t),
			"a click on the map moves the view toward that place")
		# Review B3: the camera's pivot stands on the ground under its target, not at the homeland's height.
		var pivot_here: Vector3 = main.rig.surface_at(main.rig.target)
		var ground_here: PackedVector3Array = main.sim.surface_points(main.region_view.center, main.region_view.radius_km,
			PackedVector3Array([main.rig.target.normalized()]), main.globe.exaggeration_now, true)
		_check(ground_here.size() == 1 and pivot_here.distance_to(ground_here[0]) < 1e-6,
			"the close-up camera turns around the ground it looks at")
		# Review B9: a drag released over a panel, or lost with the window's focus, lets go.
		_click(MOUSE_BUTTON_RIGHT, true, at)
		_check(main._right_down, "a right drag holds the camera")
		var up_elsewhere := InputEventMouseButton.new()
		up_elsewhere.button_index = MOUSE_BUTTON_RIGHT
		up_elsewhere.pressed = false
		main._input(up_elsewhere)  # the release a panel took: _unhandled_input never sees it
		await tree.process_frame
		_check(not main._right_down, "released over a panel, the drag lets go")
		_click(MOUSE_BUTTON_RIGHT, true, at)
		main._input(up_elsewhere)
		var down_again := up_elsewhere.duplicate() as InputEventMouseButton
		down_again.pressed = true
		down_again.position = at
		main._input(down_again)
		main._unhandled_input(down_again)
		await tree.process_frame
		_check(main._right_down, "a queued release cannot end a new grab")
		_click(MOUSE_BUTTON_MIDDLE, true, at)
		main._notification(Node.NOTIFICATION_APPLICATION_FOCUS_OUT)
		_check(not main._middle_down and not main._left_down and not main._right_down, "losing the window's focus lets go of every drag")
		# Review B1: toggled while paused, villages are placed for the view now shown.
		main.set_paused(true)
		await _wait_for(func(): return main.state.get("paused", false), 5.0)
		# One Continuous Zoom: G flies out, and back down; what stands on the land is placed again
		# for the relief the camera settles at.
		# From home: the held keys and drags above move the view by the frame time, on a slow machine
		# as far as half-known land, where the close-up land does not come back on.
		main.come_down(true, home)
		await tree.process_frame
		await tree.process_frame
		main.toggle_region_view()
		_check(main.rig.flying(), "G flies out from the land")
		await _wait_for(func(): return not main.rig.flying(), 6.0)
		for _i in 3:
			await tree.process_frame
		_check(not main.region_view.close and main.society_view._settle_key.begins_with("false|%.3f|" % Globe.EXAGGERATION),
			"flying out while paused places the villages for the globe")
		var places: PlacesView = main.society_view.places
		_check(places._task < 0 and places._jobs.is_empty() and places._published.is_empty()
			and places._chunks.is_empty() and places._new_ruins.is_empty() and places.ruin_sites.is_empty()
			and places._pending_far_road_buckets.is_empty() and not places.has_far_roads()
			and not main.sim.place_layout_cancelled(),
			"leaving the land discards partial layouts and leaves the next batch runnable")
		main.toggle_region_view()
		await _wait_for(func(): return not main.rig.flying(), 6.0)
		for _i in 3:
			await tree.process_frame
		_check(is_equal_approx(RegionView.EXAGGERATION, SimCore.close_relief()),
			"the land close up is as high as its places, roads and harbours are laid out for")
		_check(main.region_view.close and main.society_view._settle_key.begins_with("true|%.3f|" % RegionView.EXAGGERATION),
			"and flying back down places them on the close-up land (close %s key %s dist %.4f target_over_terrain %s)" % [
				str(main.region_view.close), main.society_view._settle_key, main.rig.dist, str(main.region_view.terrain_at(main.rig.target))])
	# Sprint 11 review: the pulse on a contact's route runs the way the goods go, and not without them.
	_check(is_equal_approx(SocietyView.route_flow({"food_ab": 3.0, "food_ba": 0.0}, 0.5), 0.5)
		and is_equal_approx(SocietyView.route_flow({"food_ab": 0.0, "food_ba": 2.0}, 0.5), -0.5)
		and is_equal_approx(SocietyView.route_flow({"food_ab": 1.0, "food_ba": 1.0}, 0.5), 2.5)
		and SocietyView.route_flow({"food_ab": 3.0}, 0.0) == 0.0,
		"a route's pulse follows the goods' way, both ways stays put, none is still")
	main.set_tool_target(Vector3.ZERO)
	_timing_start("Part 2: modes and society actions")
	await _check_modes(hud)
	# Time still belongs to the player when a generation is in motion.
	hud.close_readings()
	_act("flame")
	_check(hud._flame.is_visible_in_tree() and hud._flame.selected >= 0, "the flame key opens a choice of communities")
	var bearer: int = hud._flame.selected
	hud._flame._action.pressed.emit()
	await _wait_for(func(): return main.state.society.flame.active, 5.0)
	hud.update(main.state, true)
	_check(main.state.society.flame.bearer == bearer and hud.fire_sites().size() == 1,
		"the flame marks its founding home on the map")
	hud._flame._step.pressed.emit()
	await _wait_for(func(): return main.state.society.flame.elapsed > 0 and main.state.paused, 40.0)
	_check(main.state.paused and main.state.society.flame.elapsed == 1, "Next season stops at the season's end")
	hud._flame._run.pressed.emit()
	await _wait_for(func(): return not main.state.paused and int(main.state.society.run_until) == TimeNote.DECISION, 5.0)
	_check(hud._flame._running(), "the flame runs to its next decision")
	hud._flame._run.pressed.emit()
	await _wait_for(func(): return main.state.paused, 5.0)
	_check(main.state.paused, "and the same button pauses it")
	main.sim.run_until(0)
	hud.close_readings()
	_check(hud.fire_sites().is_empty(), "closing the watch restores the unobstructed map")
	_timing_start("Part 2: Chronicles branch and playtest tools")
	await _check_chronicles_branch(hud)
	await _check_playtest_tools()
	_timing_start("Part 2: watching")
	await _check_watching(hud)
	_timing_start("Part 2: cartography and zoom policy")
	await _check_cartography()
	_timing_start("Part 2: beasts and return to worldbuilding")
	await _check_beasts()
	# Back to the designed world, to begin again.
	# Review B9: nothing armed or held carries over to the loaded world.
	main.hand.tool = "raise"
	main.hand._open = true
	main._left_down = true
	main.return_to_worldbuilding()
	await _wait_for(func(): return main.state.get("has_planet", false) and not main.state.get("busy", true) and main._era_seen == 0, 30.0)
	_check(not main.state.get("locked", true) and not main.ui.shell.people, "the world before the commit loads back")
	await _wait_for(func(): return main.ui.shell.showing() == "build", 5.0)
	_check(main.ui.shell.showing() == "build" and main.ui.build_head.is_visible_in_tree() and main.ui.shell._commit.visible and not main.ui.shell._world.visible, "with the interface that goes with it")
	_check(main.hand.tool == "" and not main.hand.working() and main.weather_tool == -1 and not main._left_down,
		"no tool, gesture or held button carries over to the loaded world")


func _click(button: MouseButton, pressed: bool, at: Vector2, shift := false, ctrl := false) -> void:
	var e := InputEventMouseButton.new()
	e.button_index = button
	e.pressed = pressed
	e.position = at
	e.shift_pressed = shift
	e.ctrl_pressed = ctrl
	main._unhandled_input(e)


# Standard Controls: the walkthrough presses actions, as the player's keys do
# whatever they are bound to.
func _act(id: String) -> void:
	var e := InputEventAction.new()
	e.action = id
	e.pressed = true
	main._unhandled_input(e)


# Holds an action's key for a few frames (the camera keys act each frame).
func _hold(id: String, frames := 8) -> void:
	Input.action_press(id)
	for i in frames:
		await tree.process_frame
	Input.action_release(id)
	await tree.process_frame


# A real key event with the default bindings: what Controls.matched makes of it.
func _key_event(code: Key, shift := false, ctrl := false, physical := false) -> InputEventKey:
	var e := InputEventKey.new()
	if physical:
		e.physical_keycode = code
	else:
		e.keycode = code
	e.pressed = true
	e.shift_pressed = shift
	e.ctrl_pressed = ctrl
	return e


func _ground_at(at: Vector2) -> float:
	return main.sim.cell_info(main.sim.cell_at(main.rig.pick(at)))["elevation_m"]


func _brush_mode() -> void:
	var hand: WorldHand = main.hand
	var centre := main.get_viewport().get_visible_rect().size * 0.5
	var guide = main.ui.shell.guide
	guide.replay()
	await tree.process_frame
	guide._pause.pressed.emit()
	main.rig.orbit(Vector2(2, 0))
	_check(Game.settings.guide_world == 0, "turning while the guide is paused leaves the lesson alone")
	guide._pause.pressed.emit()
	await tree.process_frame
	_click(MOUSE_BUTTON_RIGHT, true, centre)
	_move(centre + Vector2(2, 0), Vector2(2, 0))
	_move(centre, Vector2(-2, 0))  # return to the measured district before the stroke
	_click(MOUSE_BUTTON_RIGHT, false, centre)
	_check(Game.settings.guide_world == 1, "a right grab advances the guide")
	await tree.process_frame
	_click(MOUSE_BUTTON_WHEEL_UP, true, centre)
	_click(MOUSE_BUTTON_WHEEL_DOWN, true, centre)
	await tree.process_frame
	_check(Game.settings.guide_world == 2 and guide._action.visible, "zoom reveals just the Raise choice")
	_check(main.rig.pick(centre) != Vector3.ZERO, "the middle of the view is on the globe")
	var undo_base: int = main.state.get("undo_count", 0)
	_act("tool_12")
	_check(main.ui.toolbox.open_page() == "land", "Ctrl+2 opens the land page")
	_act("tool_1")
	_check(hand.tool == "raise", "1 picks the first tool of the open page")
	var ground := _ground_at(centre)
	_check(guide._after.is_empty(), "choosing a brush does not count as editing")
	await _stroke(centre)
	var raised := _ground_at(centre)
	_check(not guide._after.is_empty() and guide._after.elevation_m == raised and guide._before.elevation_m == ground,
		"the lesson reads the same district before and after a real stroke")
	guide._skip.pressed.emit()
	_check(not guide.visible and hand.tool == "", "skip releases the guide brush")
	hand.take("raise")
	_check(raised > ground + 50.0, "left click raises the land")
	_check(String(main.state["shaping"]["undo"]["text"]) == "raising the land", "and the undo step is named for it")
	var count: int = main.state.undo_count
	var start: Vector3 = main.rig.target
	for id in ["raise", "lower", "smooth", "roughen", "flatten", "move", "river", "impact", "raise"]:
		hand.take(id)
		_click(MOUSE_BUTTON_RIGHT, true, centre)
		_click(MOUSE_BUTTON_LEFT, true, centre)
		_move(centre + Vector2(12, 0), Vector2(12, 0))
		_click(MOUSE_BUTTON_LEFT, false, centre)
		_click(MOUSE_BUTTON_RIGHT, false, centre)
		_check(hand.tool == id and not hand.working(), "navigation never starts or changes " + id)
	await tree.process_frame
	_check(main.state.undo_count == count and main.rig.target != start, "right drags move the planet without edits")
	main.rig.frame(start, main.rig.dist, main.rig.heading)
	_act("tool_10")
	_check(hand.tool == "lower", "0 selects Lower without moving the old slots")
	await _stroke(centre)
	var lowered := _ground_at(centre)
	_check(lowered < raised - 50.0, "left click with Lower lowers it")
	_act("tool_flip")
	await _stroke(centre)
	_check(hand.tool == "raise" and _ground_at(centre) > lowered + 50.0, "X selects Raise and left click raises")
	_act("tool_2")
	_act("tool_flip")
	_check(hand.tool == "roughen", "X selects Roughen from Smooth")
	_click(MOUSE_BUTTON_LEFT, true, centre)
	await tree.process_frame
	_move(centre + Vector2(3, 0), Vector2(3, 0))
	_click(MOUSE_BUTTON_LEFT, false, centre + Vector2(3, 0))
	await _wait_for(func(): return main.state.undo_count == undo_base + 4)
	_check(main.state.shaping.undo.text == "roughening the land" and not hand.working(), "a held left drag roughens as one stroke")
	_act("tool_flip")
	_check(hand.tool == "smooth", "X selects Smooth from Roughen")
	await _stroke(centre)
	_check(main.state.shaping.undo.text == "smoothing the land", "left click smooths after switching")
	_act("tool_1")
	var size: float = hand.values["size"]
	_click(MOUSE_BUTTON_WHEEL_UP, true, centre, true)
	_check(hand.values["size"] > size * 1.1, "Shift-scroll sizes the tool")
	var strength: float = hand.values["raise_m"]
	_click(MOUSE_BUTTON_WHEEL_DOWN, true, centre, false, true)
	_check(hand.values["raise_m"] < strength * 0.95, "Ctrl-scroll sets its strength")
	var distance: float = main.rig.target_distance
	_click(MOUSE_BUTTON_WHEEL_UP, true, centre)
	_check(main.rig.target_distance < distance, "plain scroll still zooms")
	var heading: float = main.rig.heading
	_click(MOUSE_BUTTON_MIDDLE, true, centre)
	_move(centre + Vector2(80, 0), Vector2(80, 0))
	_click(MOUSE_BUTTON_MIDDLE, false, centre + Vector2(80, 0))
	_check(absf(main.rig.heading - heading) > 0.01 and not hand.working(), "middle-drag turns the camera, not the land")
	_act("tool_4")
	_click(MOUSE_BUTTON_LEFT, true, centre, true)
	_click(MOUSE_BUTTON_LEFT, false, centre, true)
	_check(hand.tool == "flatten" and not hand.sample_level, "Shift-left samples a height without a stroke")
	hand.set_value("level_m", 1234.0)
	hand.set_value("flatten", 1.0)
	await _stroke(centre)
	_check(absf(_ground_at(centre) - 1234.0 - main.state["params"]["ocean_level_m"]) < 200.0, "and levels the land to a height chosen (%.0f m)" % _ground_at(centre))
	_act("tool_4")
	_check(hand.tool == "", "the same key puts the tool down")
	for i in 6:
		main.undo()
	await _wait_for(func(): return main.state.get("undo_count", 0) <= undo_base)
	_check(main.state.get("undo_count", 0) == undo_base, "the strokes undo")
	await _precise_tools(centre)
	await _whole_shapes(centre)


# Press and let go with a brush: one undo step.
func _stroke(at: Vector2, button := MOUSE_BUTTON_LEFT) -> void:
	var undo0: int = main.state.get("undo_count", 0)
	_click(button, true, at)
	_click(button, false, at)
	await _wait_for(func(): return main.state.get("undo_count", 0) > undo0)
	await tree.process_frame


func _move(to: Vector2, by := Vector2.ZERO) -> void:
	var move := InputEventMouseMotion.new()
	move.position = to
	move.relative = by
	main._unhandled_input(move)


# A World Worth Sculpting: a held brush works on by the clock and stops at release, at rest and on the
# move, at any frame rate; a use that cannot do anything orders nothing; fine sizes reach one lake and valley.
func _precise_tools(centre: Vector2) -> void:
	var hand: WorldHand = main.hand
	var at: Vector3 = main.rig.pick(centre)
	var east := Vector3.UP.cross(at).normalized()
	# The view as it was, for the checks that follow.
	var view := {}
	for k in ["heading", "tilt_bias", "held", "side", "side_goal"]:
		view[k] = main.rig.get(k)
	var looking: Vector3 = main.rig.target
	var distance: float = main.rig.target_distance
	var seen_at: Vector3 = main.rig.pick(centre)
	hand.take("raise")
	hand.set_value("size", WorldHand.DETAIL["size"][1])
	hand.set_value("raise_m", 100.0)
	_check(hand.values["size"] == 40.0 and main.ui.toolbox._sliders["detail1"][0].button_pressed, "Local detail sizes the brush to one valley")
	var undo0: int = main.state.get("undo_count", 0)
	var start: float = main.sim.ground_height_m(at)
	var rose := {}
	var fps_was := Engine.max_fps
	for fps in [20, 90]:
		Engine.max_fps = fps
		main.set_tool_target(at)
		_click(MOUSE_BUTTON_LEFT, true, centre)
		await tree.create_timer(1.5).timeout
		_click(MOUSE_BUTTON_LEFT, false, centre)
		_check(not hand.working(), "the brush stops at release (%d fps)" % fps)
		await _wait_for(func(): return main.state.get("undo_count", 0) == undo0 + 1)
		rose[fps] = main.sim.ground_height_m(at) - start
		await tree.create_timer(0.5).timeout
		_check(is_equal_approx(main.sim.ground_height_m(at) - start, rose[fps]), "and nothing arrives after it (%d fps)" % fps)
		main.undo()
		await _wait_for(func(): return main.state.get("undo_count", 0) == undo0 and absf(main.sim.ground_height_m(at) - start) < 1.0)
	_check(rose[20] > 150.0 and rose[90] > 150.0, "held still, it goes on building (%.0f and %.0f m from 100 m a click)" % [rose[20], rose[90]])
	_check(absf(rose[20] - rose[90]) < 0.2 * rose[90], "as much at 20 frames a second as at 90")
	Engine.max_fps = fps_was
	# On the move: one stroke, ground raised all along the way.
	var way: Array = [at, (at + east * 0.006).normalized(), (at + east * 0.012).normalized()]
	var before: Array = way.map(func(d): return main.sim.ground_height_m(d))
	main.set_tool_target(way[0])
	_click(MOUSE_BUTTON_LEFT, true, centre)
	for i in 24:
		main.set_tool_target((way[0] as Vector3).slerp(way[2], (i + 1) / 24.0))
		await tree.create_timer(0.05).timeout
	_click(MOUSE_BUTTON_LEFT, false, centre)
	await _wait_for(func(): return main.state.get("undo_count", 0) == undo0 + 1)
	await tree.process_frame
	var up: Array = range(3).map(func(i): return main.sim.ground_height_m(way[i]) - before[i])
	_check(up.all(func(h): return h > 15.0), "a held brush on the move raises its whole way (%.0f, %.0f, %.0f m)" % up)
	main.undo()
	await _wait_for(func(): return main.state.get("undo_count", 0) == undo0)
	# Already so: levelling to the height it has orders nothing.
	hand.take("flatten")
	hand.set_value("size", 12.0)
	hand.set_value("flatten", 1.0)
	var plain := _find_plain(at, main.state["params"]["ocean_level_m"])
	var spot: Vector2 = await _aim(plain)
	# A little above the plain's own height, so there is something to do first.
	var goal: float = main.sim.ground_height_m(plain) + 30.0
	hand.sample_level = false
	hand.set_value("level_m", goal - main.state["params"]["ocean_level_m"])
	_click(MOUSE_BUTTON_LEFT, true, spot)
	await tree.create_timer(3.0).timeout
	_click(MOUSE_BUTTON_LEFT, false, spot)
	await _wait_for(func(): return main.state.get("undo_count", 0) == undo0 + 1)
	var level: float = main.sim.ground_height_m(plain)
	await tree.create_timer(0.3).timeout
	var flat: Dictionary = hand.look(plain)
	var undo1: int = main.state.get("undo_count", 0)
	var label := String(main.state["shaping"]["undo"]["text"])
	if flat["state"] == BrushCheck.ALREADY:
		_click(MOUSE_BUTTON_LEFT, true, spot)
		await tree.create_timer(0.6).timeout
		_click(MOUSE_BUTTON_LEFT, false, spot)
		await tree.create_timer(0.5).timeout
	_check(flat["state"] == BrushCheck.ALREADY and main.state.get("undo_count", 0) == undo1 and main.sim.ground_height_m(plain) == level
		and String(main.state["shaping"]["undo"]["text"]) == label, "ground already level is said so, and a hold there changes nothing (%s)" % flat)
	await tree.create_timer(0.3).timeout
	_check(main.ui.toolbox.marks.tip.visible and main.ui.toolbox.marks._tip_no.visible and main.ui.toolbox.marks._tip_verdict.text.begins_with("Already so: "),
		"the pointer says why, with a sign (%s)" % main.ui.toolbox.marks._tip_verdict.text)
	hand.sample_level = true
	main.undo()
	await _wait_for(func(): return main.state.get("undo_count", 0) == undo0)
	# Cannot: there is no land to wear at sea; partly over the water: allowed.
	var sea: float = main.state["params"]["ocean_level_m"]
	var shore := _find_shore(at, sea)
	hand.take("weather")
	hand.set_value("area_km", 24.0)
	var on_screen: Vector2 = await _aim(shore["sea"])
	var wet_height: float = main.sim.ground_height_m(shore["sea"])
	_click(MOUSE_BUTTON_LEFT, true, on_screen)
	_click(MOUSE_BUTTON_LEFT, false, on_screen)
	await tree.create_timer(0.5).timeout
	_check(hand.seen["state"] == BrushCheck.NO and main.state.get("undo_count", 0) == undo0 and main.sim.ground_height_m(shore["sea"]) == wet_height,
		"weathering open sea is refused and nothing changes (%s)" % hand.seen["reason"])
	_check(hand.look(shore["land"])["state"] == BrushCheck.OK, "and on land beside the water it is allowed")
	var marks: HandMarks = main.ui.toolbox.marks
	_check(marks._tip_no.visible and hand.seen.reason in marks._tip_verdict.text and "Click once" not in marks._tip_words.text,
		"a refusal names the obstacle without inviting a click")
	hand.take("move")
	hand.set_value("size", 4000.0)
	_check(hand.rings()[0][0] == WorldHand.MOVE_MAX_KM and WorldHand.say("across", WorldHand.MOVE_MAX_KM) in hand.use_text(),
		"Move reports the same capped width that it draws")
	hand.step(0, false)
	_check(hand.rings()[0][0] < WorldHand.MOVE_MAX_KM, "one wheel step shrinks even an oversized Move brush")
	# A brush across the shore: the dabs that can work do, in one stroke.
	hand.take("raise")
	hand.set_value("size", 40.0)
	var coast_before: float = main.sim.ground_height_m(shore["land"])
	on_screen = await _aim(shore["land"])
	await _stroke_and_settle(on_screen)
	var coast_rose: float = main.sim.ground_height_m(shore["land"]) - coast_before
	_check(coast_rose > 20.0 and main.sim.ground_height_m(shore["sea"]) > wet_height - 1.0,
		"a brush over a water's edge raises the land and never digs the sea floor (%.0f m, sea %.0f to %.0f)" % [coast_rose, wet_height, main.sim.ground_height_m(shore["sea"])])
	main.undo()
	await _wait_for(func(): return main.state.get("undo_count", 0) == undo0)
	# A river's course that cannot be: all sea.
	hand.take("river")
	var course := PackedVector3Array([shore["sea"], (shore["sea"] + (shore["sea"] - shore["land"]).normalized() * 0.006).normalized()])
	_check("rises" in WorldHand.slope_text(20.0) and "falls" in WorldHand.slope_text(-20.0)
		and "level" in WorldHand.slope_text(0.0), "a course describes the existing slope in the direction drawn")
	hand.press(course[0])
	var end := course[0].slerp(course[1], 0.65)
	_check(hand.course(end).size() == 2 and "km drawn" in hand.preview_text(end) and hand.points.size() == 1,
		"a live course includes the release point without adding a dab")
	hand.abort()
	var no_river: Dictionary = BrushCheck.check(hand, "river", course[0], course, 0.0)
	_check(no_river["state"] == BrushCheck.NO and "sea" in no_river["reason"], "a river over open sea is refused (%s)" % no_river["reason"])
	main.set_tool_target(Vector3.ZERO)
	hand.take("")
	main.rig.frame(looking, distance, view["heading"])
	for k in view:
		main.rig.set(k, view[k])
	await tree.create_timer(0.5).timeout
	_check(main.rig.pick(centre).angle_to(seen_at) < 0.01, "and the view is back where it was")


# Turns the view to a place and aims the pointer there; where it is on the screen.
func _aim(dir: Vector3) -> Vector2:
	main.rig.frame(dir, 0.3, 0.0)
	await tree.create_timer(0.3).timeout
	main.set_tool_target(dir)
	await tree.process_frame
	return main.rig.screen_point(main.rig.surface_at(dir))


func _stroke_and_settle(centre: Vector2) -> void:
	var undo0: int = main.state.get("undo_count", 0)
	_click(MOUSE_BUTTON_LEFT, true, centre)
	_click(MOUSE_BUTTON_LEFT, false, centre)
	await _wait_for(func(): return main.state.get("undo_count", 0) > undo0)
	await tree.process_frame


# The nearest flat country inland: everything within 15 km of it at nearly one height.
func _find_plain(from: Vector3, sea: float) -> Vector3:
	var east := Vector3.UP.cross(from).normalized()
	var north := from.cross(east)
	var best := from
	var least := 1.0e9
	for ring in range(1, 120):
		for k in 24:
			var at: Vector3 = (from + (east * cos(TAU * k / 24.0) + north * sin(TAU * k / 24.0)) * ring * 0.006).normalized()
			var h: float = main.sim.ground_height_m(at)
			if h < sea + 30.0:
				continue
			var worst := 0.0
			for d in BrushCheck._disc(at, 15.0 / 6371.0):
				worst = maxf(worst, absf(main.sim.ground_height_m(d) - h))
			if worst < least:
				least = worst
				best = at
			if worst < 30.0:
				return at
	return best


# The nearest water to a place, and land a little inland of it.
func _find_shore(from: Vector3, sea: float) -> Dictionary:
	var east := Vector3.UP.cross(from).normalized()
	var north := from.cross(east)
	for ring in range(1, 400):
		for k in 24:
			var side: Vector3 = east * cos(TAU * k / 24.0) + north * sin(TAU * k / 24.0)
			var out: Vector3 = (from + side * ring * 0.008).normalized()
			if main.sim.ground_height_m(out) < sea - 300.0:
				for back in range(1, 240):
					var land: Vector3 = (out - side * back * 0.002).normalized()
					if main.sim.ground_height_m(land) > sea + 60.0:
						return {"sea": out, "land": land}
	return {"sea": from, "land": from}


# Reimagine Part One: a path, an area, riches, an influence, the planet's water, a
# strike and a volcano, each through its tool, each one step to undo.
func _whole_shapes(centre: Vector2) -> void:
	var hand: WorldHand = main.hand
	var undo0: int = main.state.get("undo_count", 0)
	var at: Vector3 = main.rig.pick(centre)
	var far := centre + Vector2(main.get_viewport().get_visible_rect().size.y * 0.12, 0.0)
	hand.take("ridge")
	_check(main.ui.toolbox.open_page() == "land" and main.ui.toolbox.buttons["ridge"].button_pressed, "a tool taken shows on its page")
	var before: float = main.sim.ground_height_m(at)
	_click(MOUSE_BUTTON_LEFT, true, centre - (far - centre))
	_move(centre)
	_move(far)
	_check(hand.working() and hand.points.size() >= 2, "a path is drawn while the button is held")
	_act("cancel")
	_click(MOUSE_BUTTON_LEFT, false, far)
	_check(hand.tool == "ridge" and main.state.get("undo_count", 0) == undo0, "Esc gives the path up and keeps the tool")
	_click(MOUSE_BUTTON_LEFT, true, centre - (far - centre))
	_move(centre)
	_move(far)
	_click(MOUSE_BUTTON_LEFT, false, far)
	await _wait_for(func(): return main.state.get("undo_count", 0) == undo0 + 1)
	await tree.process_frame
	_check(main.state.get("undo_count", 0) == undo0 + 1 and main.sim.ground_height_m(at) > before + 200.0, "a ridge drawn is one step, and stands")
	hand.take("basin")
	var steps: int = main.state.get("undo_count", 0)
	await _stroke(centre)
	_check(main.state.get("undo_count", 0) == steps + 1 and main.sim.ground_height_m(at) < before + 1500.0, "a basin sinks under it")
	hand.take("wetter")
	_check(main.ui.toolbox.open_page() == "climate", "a tool of another page opens it")
	await _stroke(centre)
	_check(main.state["shaping"]["influences"].size() == 1, "an influence is laid")
	var sea: float = main.state["params"]["ocean_level_m"]
	hand.add_water(50.0)
	await _wait_for(func(): return main.state["params"]["ocean_level_m"] > sea + 20.0)
	_check(main.state["params"]["ocean_level_m"] > sea + 20.0 and main.state["shaping"]["undo"]["rewinds"], "water added raises the sea, and can be rewound")
	hand.take("volcano")
	await _stroke(centre)
	hand.take("impact")
	hand.take_body(0)
	_click(MOUSE_BUTTON_LEFT, true, centre)
	_click(MOUSE_BUTTON_LEFT, false, centre)
	await _wait_for(func(): return int(main.state["shaping"].get("scars", 0)) == 1)
	await _wait_for(func(): return main.craft.get("scars", []).size() == 1, 5.0)
	_check(main.craft.get("scars", []).size() == 1 and main.craft.get("story", []).size() >= 3, "a body strikes, and the world remembers it")
	_act("cancel")
	for i in main.state.get("undo_count", 0) - undo0:
		main.undo()
	await _wait_for(func(): return main.state.get("undo_count", 0) <= undo0)
	await _wait_for(func(): return absf(main.state["params"]["ocean_level_m"] - sea) < 0.5, 5.0)
	_check(main.state["shaping"]["influences"].is_empty() and int(main.state["shaping"]["scars"]) == 0 and absf(main.sim.ground_height_m(at) - before) < 1.0,
		"undone, the ground, the sea and the climate are as they were")


# Restless Ground: a plate tool shows the Plates layer; a plume is one undo
# step; a push without a drag is refused with a reason.
func _plates() -> void:
	var centre := main.get_viewport().get_visible_rect().size * 0.5
	await _wait_for(func(): return not main.plate_info.get("plates", []).is_empty())
	_check(main.plate_info.get("plates", []).size() >= 2, "the planet has plates (%d)" % main.plate_info.get("plates", []).size())
	var plumes: int = main.plate_info.get("hotspots", []).size()
	var undo0: int = main.state.get("undo_count", 0)
	main.hand.take("plume")
	_check(main.globe.overlay == Globe.PLATES, "a plate tool shows the Plates layer")
	_click(MOUSE_BUTTON_LEFT, true, centre)
	_click(MOUSE_BUTTON_LEFT, false, centre)
	await _wait_for(func(): return main.plate_info.get("hotspots", []).size() == plumes + 1)
	_check(main.plate_info.get("hotspots", []).size() == plumes + 1, "a click with the plume tool starts a plume")
	_check(main.state.get("undo_count", 0) == undo0 + 1, "a plate edit is one undo step")
	main.undo()
	await _wait_for(func(): return main.plate_info.get("hotspots", []).size() == plumes)
	_check(main.plate_info.get("hotspots", []).size() == plumes, "Ctrl+Z takes the plume away")
	main.ui.toolbox.buttons["range"].pressed.emit()
	_click(MOUSE_BUTTON_LEFT, true, centre)
	_check(main.hand.tool == "range" and main.hand.working(),
		"Draw a range begins a plate cut on press")
	_act("cancel")
	_click(MOUSE_BUTTON_LEFT, false, centre)
	_check(not main.hand.working() and main.state.undo_count == undo0, "cancelling a range leaves no edit")
	main.hand.take("push")
	_click(MOUSE_BUTTON_LEFT, true, centre)
	_click(MOUSE_BUTTON_LEFT, false, centre)
	_check(main.hand.tool == "push" and not main.hand.working(), "a push without a drag sends nothing and stays armed")
	_act("cancel")
	_check(main.hand.tool == "", "Esc puts the plate tool down")
	main.set_overlay(0)


# Standard Controls: one input map, every action listed in Options and
# rebindable, saved and restored, the help and tool tips reading the bindings.
func _controls() -> void:
	var ids: Array = Controls.ids()
	_check(ids.all(func(id): return InputMap.has_action(id) and not InputMap.action_get_events(id).is_empty()),
		"every action (%d) is in the input map with a key" % ids.size())
	_check(Controls.conflicts(Controls.defaults("strategy")).is_empty() and Controls.conflicts(Controls.defaults("rts")).is_empty(),
		"neither layout gives one key to two actions")
	var cases := [
		[_key_event(KEY_1), "tool_1"], [_key_event(KEY_1, true), "map_view_1"], [_key_event(KEY_Z, false, true), "undo"],
		[_key_event(KEY_EQUAL, true), "speed_up"], [_key_event(KEY_ESCAPE), "cancel"], [_key_event(KEY_F1), "help"],
		[_key_event(KEY_UP), "camera_forward"], [_key_event(KEY_UP, false, true), "camera_tilt_up"],
		[_key_event(KEY_Q, false, false, true), "camera_rotate_left"], [_key_event(KEY_S, true), "toggle_sun"],
	]
	_check(cases.all(func(c): return Controls.matched(c[0]) == c[1]),
		"the keys find their actions (1 a tool, Shift+1 a view, Shift and = faster, Ctrl+Up a tilt)")
	# No script reads key codes for play: they read actions (Options rebinding needs it).
	var readers: Array = []
	for path in _scripts("res://scripts"):
		if path.get_file() != "controls.gd" and RegEx.create_from_string("\\bKEY_[A-Z0-9]").search(FileAccess.get_file_as_string(path)) != null:
			readers.append(path.get_file())
	_check(readers.is_empty(), "no game script checks a key code (%s)" % ", ".join(readers))
	# The move keys turn the globe.
	var yaw: float = main.rig.yaw
	await _hold("camera_left")
	_check(absf(main.rig.yaw - yaw) > 1e-3, "the move keys turn the globe")
	# Rebinding: a key another action had moves, the help and the tips follow, and the file keeps it.
	var bindings: Dictionary = Game.controls().duplicate(true)
	var taken := Controls.bind(bindings, "help", 0, "G")
	_check(taken == ["toggle_close_up"] and not bindings["toggle_close_up"].has("G"), "a key bound twice moves to the new action")
	bindings = Game.controls().duplicate(true)
	Controls.bind(bindings, "help", 0, "F11")
	Game.set_controls(bindings)
	_check(Controls.matched(_key_event(KEY_F11)) == "help" and Controls.matched(_key_event(KEY_F1)) == "", "a rebound key acts at once")
	_check(main.ui._help_box.find_children("*", "Label", true, false).any(func(l): return (l as Label).text.contains("F11")),
		"the help lists the new key")
	var tipped: Array = main.ui.find_children("*", "Button", true, false).filter(func(b): return (b as Button).tooltip_text == "Help (F11)")
	_check(not tipped.is_empty(), "and so does the help button's tip")
	Game.settings.controls = {}
	Game.load_settings()
	Controls.apply(Game.controls())
	_check(Game.controls()["help"][0] == "F11" and Controls.matched(_key_event(KEY_F11)) == "help", "the binding is saved and restored")
	# Options lists every action.
	var opts := OptionsPanel.new()
	main.add_child(opts)
	await tree.process_frame
	opts.show_controls()
	await tree.process_frame
	_check(opts.controls_page != null and opts.controls_page.rows == ids.size(), "Options > Controls lists every action (%d)" % ids.size())
	var page: ControlsPanel = opts.controls_page
	if page != null:
		page._search.text = "zoom"
		page._filter()
		var zoom_rows := page.visible_rows
		page._search.text = "f2"
		page._filter()
		var f2_rows := page.visible_rows
		page._search.text = "no such action"
		page._filter()
		_check(zoom_rows == 2 and f2_rows == 1 and page.visible_rows == 0 and page._empty.visible,
			"its search finds actions by name and by key, and says when nothing matches")
		page._search.text = ""
		page._filter()
		_check(page.visible_rows == ids.size(), "and an empty search shows them all")
	Game.settings_changed.disconnect(opts.refresh)
	opts.free()
	# The RTS layout adds WASD and edge panning; back to the default for the rest of the walk.
	Game.use_controls_preset("rts")
	_check(Controls.matched(_key_event(KEY_W, false, false, true)) == "camera_forward" and Game.settings.edge_pan,
		"the RTS layout moves the view with WASD and the screen's edge")
	Game.use_controls_preset("strategy")
	_check(Controls.matched(_key_event(KEY_F1)) == "help" and not Game.settings.edge_pan, "and the default layout comes back")


func hud_closed(shell: GameShell) -> void:
	main.ui.part2.close_readings()
	if shell.showing() != "":
		shell.close()


func _scripts(dir: String) -> Array:
	var out: Array = []
	for f in DirAccess.get_files_at(dir):
		if f.ends_with(".gd"):
			out.append(dir.path_join(f))
	for d in DirAccess.get_directories_at(dir):
		out.append_array(_scripts(dir.path_join(d)))
	return out


func _view_toggles() -> void:
	var sun: bool = Game.settings.show_sun
	_act("toggle_sun")
	_check(Game.settings.show_sun != sun and main.globe._sun.visible == Game.settings.show_sun, "Shift+S hides or shows the sun")
	_act("toggle_sun")
	var clouds: bool = Game.settings.show_clouds
	_act("toggle_clouds")
	_check(Game.settings.show_clouds != clouds and main.hand.tool == "", "Shift+C hides the clouds, and arms no comet")
	_check(main.globe._clouds.visible and main.globe._cloud_material.get_shader_parameter("cloud_amount") == 0.0,
		"hidden clouds keep the air shell for ash, haze and steam")
	_act("toggle_clouds")
	var moon: bool = Game.settings.show_moon
	_act("toggle_moon")
	_check(Game.settings.show_moon != moon and main.moon_view.show_moon == Game.settings.show_moon and main.hand.tool == "",
		"Shift+M hides the moon, and picks no brush")
	_act("toggle_moon")
	var speed: int = main.state.get("speed_index", 0)
	main.set_speed(5)
	await _wait_for(func(): return main.state.get("speed_index", 0) == 5, 5.0)
	var plus := InputEventKey.new()
	plus.keycode = KEY_EQUAL
	plus.pressed = true
	plus.shift_pressed = true  # + on many keyboards
	main._unhandled_input(plus)
	await _wait_for(func(): return main.state.get("speed_index", 0) != 5, 5.0)
	_check(main.state.get("speed_index", 0) == 6, "Shift and = still speed time up")
	main.set_speed(speed)
	_act("map_view_7")
	_check(main.globe.overlay == Globe.CURRENTS, "map view 7 shows the ocean currents layer")
	_check(main.ui.minimaps._cards.size() == Globe.HARDSHIPS, "with a mini map of its own")
	main.set_overlay(0)


# A volcanic age erupts where it was placed and shows: columns, lava and
# haze; an icy comet lands when its streak does.
func _events_on_the_planet() -> void:
	main.new_planet(Game.default_config())
	await _wait_for(func(): return main.state.get("has_planet", false) and not main.state.get("busy", true) and main._fate_seen >= 0)
	var where := Vector3(0.4, 0.2, 0.9).normalized()
	main.sim.act(2, where)
	main.set_speed(9)
	main.set_paused(false)
	await _wait_for(func(): return main.state.get("events", {}).get("ages", []).size() == 1, 20.0)
	await _wait_for(func(): return main.state.get("sky", {}).get("mean_haze", 0.0) > 0.05, 20.0)
	var ages: Array = main.state.get("events", {}).get("ages", [])
	_check(ages.size() == 1 and ages[0]["erupting"] and (ages[0]["direction"] as Vector3).distance_to(where) < 1e-3,
		"a volcanic age erupts where it was placed")
	_check(main.event_view._columns.multimesh.visible_instance_count > 0, "eruption columns rise from it")
	var lava: PackedVector4Array = main.globe._smooth_material.get_shader_parameter("lava_sites")
	_check(main.globe._smooth_material.get_shader_parameter("lava_count") >= 1 and Vector3(lava[0].x, lava[0].y, lava[0].z).distance_to(where) < 1e-3
		and lava[0].w > 0.0, "its lava glows")
	_check(main.state["sky"]["mean_haze"] > 0.05 and main.state["sky"]["light"].y < 0.97, "haze dims the light")
	main.set_paused(true)
	var comets: int = main.state["fate"]["comets"]
	main.event_view.launch_comet(Vector3(-0.3, 0.5, 0.8).normalized(), func(): main.sim.act(1, Vector3(-0.3, 0.5, 0.8).normalized()))
	_check(main.event_view.comet_in_flight() and main.state["fate"]["comets"] == comets, "a comet streaks in before it strikes")
	await _wait_for(func(): return main.state["fate"]["comets"] == comets + 1, 10.0)
	_check(main.state["fate"]["comets"] == comets + 1, "and the act lands with it")
	await _wait_for(func(): return main.state.get("events", {}).get("strikes", []).size() == 1, 5.0)
	_check(main.state.get("events", {}).get("strikes", []).size() == 1, "the strike is kept where it struck")


# Sandbox and Chronicles: the resource editor at the homeland, then a generation passing and its report.
func _check_modes(hud: Part2Hud) -> void:
	var home: Vector3 = main.state["species"]["direction"]
	var shell: GameShell = main.ui.shell
	hud.open_resources(home)
	await tree.process_frame
	_check(shell.showing() == "land" and shell._page.is_visible_in_tree() and shell._page.get_child_count() > 3,
		"the land's page reads what lies at the homeland")
	var site: Dictionary = main.sim.resource_site(home, 0)
	var plan := {}
	for r in site.get("rows", []):
		if int(r["kind"]) == 0:
			plan = r["add"] if r["add"].get("valid", false) else r["remove"]
	_check(plan.get("valid", false) and float(plan.get("cost", 1.0)) == 0.0, "a forest edit is planned there, free in Sandbox")
	_check(shell.active and main.mode_rules().get("broad_land", false) and GameShell._buttons(shell._page).any(func(b): return b.text == "3 rings"),
		"Sandbox's reach over the land is offered there")
	var edits := int(main.state.society.get("resource_edits", 0))
	shell.open("plan", {"plan": plan, "direction": home, "group": -1, "place": String(site.get("place", "")), "rings": 0})
	shell._page._do()
	shell._page._do()  # pressed twice
	await _wait_for(func(): return int(main.state.society.get("resource_edits", 0)) == edits + 1, 5.0)
	_check(int(main.state.society.get("resource_edits", 0)) == edits + 1, "and made, once")
	await _wait_for(func(): return shell.showing() == "land", 5.0)
	_check(shell.showing() == "land", "with the land's page back for the next one")
	_check(main.state.society.get("watches", []).size() >= 1, "and followed, to see whether it holds")
	hud.close_readings()
	main.set_paused(true)
	await _wait_for(func(): return main.state.get("paused", false), 5.0)
	main.set_speed(9)
	await tree.create_timer(0.25).timeout
	_check(int(main.state["max_speed_index"]) == 6 and int(main.state["speed_index"]) <= 6 and main.state["speed_names"][6] == "1 year/s",
		"Sandbox caps live continuous speed at 1 year/s")
	_check(main.ui._jump_button.visible and not main.ui._jump_button.disabled, "Sandbox shows the Time Jump control in the time bar")
	var j: Dictionary = main.state.society.jump
	_check(j.get("can", false), "Sandbox can let a generation pass at once")
	var from := float(main.state.era_years)
	shell.open("generations", {}, "new")
	var dates := preload("res://scripts/ui/shell/generations_page.gd").judged_when({"began": 1.4, "judged": 3.1})
	_check(dates == "You acted in year %d. Judged in year %d." % [Game.part2_year(1.4), Game.part2_year(3.1)],
		"Generations dates an act and its outcome without rounding the interval down")
	main.take_generation_jump()
	await _wait_for(func(): return main.jumping(), 5.0)
	_check(main.jumping(), "the jump begins")
	_check(main.ui._jump_stop_button.visible and not main.ui._jump_button.visible, "the time bar shows Stop jump while jumping")
	main.set_speed(3)  # refused: the jump keeps the clock
	await _wait_for(func(): return not main.jumping(), 240.0)
	await _wait_for(func(): return main.state.get("paused", false), 5.0)
	_check(not main.jumping() and main.state.get("paused", false) and absf(float(main.state.era_years) - from - 30.0) < 0.01,
		"thirty years pass, and time stops at their end (%.2f years)" % (float(main.state.era_years) - from))
	_check(int(main.state.speed_index) == int(SimCore.society_rules()["default_speed"]), "back at ordinary speed")
	_check(main.ui._jump_button.visible and not main.ui._jump_stop_button.visible, "the Time Jump control returns after the jump")
	hud.update(main.state, true)
	await _wait_for(func(): return shell.showing() == "report", 5.0)
	_check(shell.showing() == "report" and shell._page.is_visible_in_tree(), "the report of what changed is shown")
	hud.close_readings()


# The same emergence played the other way: the save kept at the naming offers the choice again.
func _check_chronicles_branch(hud: Part2Hud) -> void:
	hud.close_readings()
	main.load_slot(Game.EMERGENCE_SLOT)
	await _wait_for(func(): return main.name_dialog.is_open, 20.0)
	_check(main.name_dialog.is_open and String(main.state["species"]["name"]) == "",
		"the emergence save asks for the name and the mode again")
	main.ui.day_night_enabled = false
	main.name_dialog._edit.text = "Chronfolk"
	main.name_dialog._confirm()
	main.name_dialog._pick_mode(NameDialog.CHRONICLES)
	main.name_dialog._confirm()
	await _wait_for(func(): return int(main.state["society"].get("mode", 0)) == NameDialog.CHRONICLES, 5.0)
	_check(int(main.state["society"].get("mode", 0)) == NameDialog.CHRONICLES and main.state["species"]["name"] == "Chronfolk",
		"and the same world goes on as Chronicles")
	_check(main.ui.day_night_enabled and main.globe.day_night_shown > 0.5, "Chronicles starts with shaded terrain")
	main.do_action("toggle_day_night")
	await tree.process_frame
	await tree.process_frame
	_check(not main.ui.day_night_enabled and main.globe.day_night_shown < 0.5, "the player can still turn shading off")
	main.do_action("toggle_day_night")
	main.set_speed(9)
	await _wait_for(func(): return int(main.state.get("max_speed_index", 9)) == 4, 5.0)
	await tree.create_timer(0.3).timeout
	_check(int(main.state["max_speed_index"]) == 4 and int(main.state["speed_index"]) <= 4 and main.state["speed_names"][4] == "1 week/s",
		"Chronicles runs no faster than a week a second")
	hud.update(main.state, true)
	var bar: GameShell = main.ui.shell
	_check((bar._mana.get_parent() as Control).visible and bar._mana.text.ends_with("Mana") and not bar._free.visible and bar._mode.text == "Chronicles", "the bar shows its Mana, and Chronicles")
	var j: Dictionary = main.state["society"]["jump"]
	_check(not j.get("can", true) and String(j.get("qualification", "")) != "", "a jump must be earned first, and the page says how")
	main.take_generation_jump()
	await tree.create_timer(0.5).timeout
	_check(not main.jumping(), "asking for it early changes nothing")
	var g: Dictionary = main.groups()[0]
	var plan: Dictionary = main.sim.plan_resource(5, 0, true, g["direction"], 0, 10.0, int(g["id"]))
	_check(not plan.get("valid", true) and String(plan.get("reason", "")).contains("Chronicles"),
		"Chronicles refuses to edit what a village holds, and says why")
	var forest := {}
	for r in main.sim.resource_site(g["direction"], 0).get("rows", []):
		if int(r["kind"]) == 0:
			forest = r["add"] if r["add"].get("valid", false) else r["remove"]
	_check(forest.get("valid", false) and float(forest.get("cost", 0.0)) > 0.0, "while a forest there has a Mana price")
	await _check_shell(hud, g)


# Simulation First: the same Chronicles world with the management layer off, which is how the game opens.
func _check_watching(hud: Part2Hud) -> void:
	var shell: GameShell = main.ui.shell
	hud.close_readings()
	main.set_paused(true)
	await _wait_for(func(): return main.state.get("paused", false), 5.0)
	var held: float = main.state.society.mana
	Game.set_setting("management", false)
	await _wait_for(func(): return main.state["playtest"]["observing"] and int(main.state["max_speed_index"]) == 9, 5.0)
	_check(main.observing() and int(main.state["max_speed_index"]) == 9, "watched, Chronicles can run at any of the people's speeds")
	hud.update(main.state, true)
	await tree.process_frame
	await tree.process_frame
	_check(not (shell._mana.get_parent() as Control).is_visible_in_tree() and not shell._powers.is_visible_in_tree() and not shell._gen.is_visible_in_tree()
		and shell._scales.is_visible_in_tree() and shell._atlas.is_visible_in_tree(), "the bar has the scales of the world and Atlas where the purses and powers were")
	# What is left of the management layer cannot be opened by a key either.
	_act("flame")
	for panel in ["flame", "acumen", "promises", "powers"]:
		hud.toggle_panel(panel)
		await tree.process_frame
		_check(not shell.panel_open(panel) and main.state["paused"], "%s stays put away" % panel)
	main.set_tool(0)
	_check(main.weather_tool < 0, "no weather can be taken in hand")
	# From orbit to the street and back.
	for to in [0, 1, 2]:
		shell.go_scale(to)
		await _wait_for(func(): return not main.rig.flying(), 10.0)
		await tree.process_frame
		await tree.process_frame
		_check(shell.scale_now() == to and (shell._scales.get_child(to) as Button).button_pressed, "%s takes the view there, and says so" % ["Planet", "Region", "Place"][to])
	# The pages: what happened and where, and nothing to buy or obey.
	shell.open("world", {}, "new")
	await tree.process_frame
	var said := _said(shell._page)
	_check(said.contains("What shaped this world") and said.contains("Places to visit") and not said.contains("Mana") and not said.contains("Acumen") and not said.contains("Next decision"),
		"the World page tells of the world, and asks for nothing")
	var g: Dictionary = main.groups()[0]
	for tab in [0, 1]:
		shell.open("place", {"group": int(g["id"]), "tab": tab}, "new")
		await tree.process_frame
		said = _said(shell._page)
		_check(not said.contains("Mana") and not said.contains("What you can do here") and (tab == 1 or said.contains("What happened here")), "a place's page (%d) tells of the place" % tab)
	shell.open("land", {"group": int(g["id"]), "direction": g["direction"]}, "new")
	await tree.process_frame
	said = _said(shell._page)
	_check(shell.showing() == "land" and not said.contains("Mana") and not said.contains("Plan"), "its land can be read, and not changed")
	main.toggle_history()
	await tree.create_timer(0.3).timeout
	_check(shell.panel_open("record") and not _said(main.history_panel).contains("Mana +"), "the record tells what happened without what it paid")
	# The guide: go somewhere, let years pass, find out what changed.
	shell.close()
	shell.guide.replay()
	await _wait_for(func(): return shell.guide.visible and shell.guide._title.text.begins_with("1 of 3"), 5.0)
	shell.guide._action.pressed.emit()
	await _wait_for(func(): return Game.settings.guide_people == 1, 5.0)
	_check(shell.place_shown() == shell.guide._group and Game.settings.guide_people == 1, "the guide begins with a visit")
	# Ten years at once, unearned.
	var from := float(main.state.era_years)
	_check(main.state.society.jump.get("can", false), "years may be let pass at any time")
	main.take_generation_jump(10.0)
	await _wait_for(func(): return main.jumping(), 5.0)
	await _wait_for(func(): return not main.jumping() and main.state.get("paused", false), 120.0)
	_check(absf(float(main.state.era_years) - from - 10.0) < 0.01, "ten years pass at once (%.2f)" % (float(main.state.era_years) - from))
	await _wait_for(func(): return shell.showing() == "report", 5.0)
	_check(shell.showing() == "report" and _said(shell._page).contains("People in the known world"), "and the page tells what changed")
	await _wait_for(func(): return Game.settings.guide_people == 2, 5.0)
	_check(Game.settings.guide_people == 2, "which is the guide's last step")
	await _wait_for(func(): return shell.guide._secondary.visible, 5.0)
	shell.guide._secondary.pressed.emit()
	await tree.process_frame
	_check(Game.settings.guide_people == -1 and not shell.guide.visible, "and it ends when asked to")
	# A save keeps none of this, and is watched again when it opens.
	var saves: int = main.state.get("saves_done", 0)
	main.save_to_slot("Flow test, watched")
	await _wait_for(func(): return main.state.get("saves_done", 0) > saves, 20.0)
	var planets: int = main._planet_wanted
	main.load_slot("flow_test_watched")
	await _wait_for(func(): return main._planet_wanted != planets and int(main.state.get("planet_serial", -1)) == main._planet_wanted, 30.0)
	await _wait_for(func(): return int(main.state["max_speed_index"]) == 9 and main.state["playtest"]["observing"], 30.0)
	_check(main.observing() and int(main.state["max_speed_index"]) == 9, "a save opens as a world that is watched")
	await _check_chronicle()
	# The management layer comes back whole.
	Game.set_setting("management", true)
	main.set_paused(true)
	await _wait_for(func(): return not main.state["playtest"]["observing"] and int(main.state["max_speed_index"]) == 4, 5.0)
	hud.update(main.state, true)
	await tree.process_frame
	await tree.process_frame
	_check(int(main.state["max_speed_index"]) == 4 and (shell._mana.get_parent() as Control).is_visible_in_tree() and shell._powers.is_visible_in_tree() and not shell._scales.is_visible_in_tree()
		and float(main.state.society.mana) >= held, "with the setting on, the earlier design is back with its Mana")
	hud.close_readings()
	shell.close()


# Time and the chronicle, in the watched world: a pause is still, the slowest speed is a living scene,
# events stop time only when asked to, and the record is read through without turning anything back.
func _check_chronicle() -> void:
	var shell: GameShell = main.ui.shell
	shell.close()
	main.set_paused(true)
	await _wait_for(func(): return main.state.get("paused", false), 5.0)
	# A true pause: nothing of the world moves, and the camera still does.
	var flowed: float = main.flow_time
	var era := float(main.state.era_years)
	var entries: int = main.sim.get_record().size()
	var from_dist: float = main.rig.destination_dist()
	main.rig.fly_to(main.rig.target, from_dist * 1.5)
	await tree.create_timer(0.5).timeout
	_check(not main.motion_running() and main.flow_time == flowed and float(main.state.era_years) == era and main.sim.get_record().size() == entries,
		"a pause holds the world and its history still")
	_check(not is_equal_approx(main.rig.dist, from_dist), "and the camera goes on")
	await _wait_for(func(): return not main.rig.flying(), 10.0)
	# The slowest speed: the scene lives, history barely moves.
	main.set_speed(0)
	main.set_paused(false)
	await _wait_for(func(): return not main.state.get("paused", true) and int(main.state.speed_index) == 0, 5.0)
	flowed = main.flow_time
	await tree.create_timer(1.0).timeout
	var moved := float(main.state.era_years) - era
	_check(main.motion_running() and main.flow_time > flowed, "at a second a second the scene moves")
	_check(moved > 0.0 and moved < 1e-5, "and history advances, by seconds (%.3e years)" % moved)
	main.set_paused(true)
	await _wait_for(func(): return main.state.get("paused", false), 5.0)
	era = float(main.state.era_years)
	# Nothing stops time unless the watcher asks it to.
	_check(Game.settings.watch_stops == 0 and int(main.state.society.attention) == 0, "by default no event stops time")
	main.ui._pick_speed(201)
	await _wait_for(func(): return int(main.state.society.attention) == 1, 5.0)
	_check(Game.settings.watch_stops == 1 and int(main.state.society.attention) == 1, "the watcher can have turning points stop it")
	main.ui._pick_speed(200)
	await _wait_for(func(): return int(main.state.society.attention) == 0, 5.0)
	# The speeds.
	main.ui._fill_speed_menu()
	var pop: PopupMenu = main.ui._speed_label.get_popup()
	_check(pop.item_count == 2 + 10 + 4 and pop.get_item_text(pop.get_item_index(9)).begins_with("30 years/s"), "every speed is listed, stopping, and what may stop time")
	main.ui._pick_speed(0)
	await _wait_for(func(): return int(main.state.speed_index) == 0, 5.0)
	_check(int(main.state.speed_index) == 0 and main.state.paused, "a speed can be chosen while time is stopped")
	# The Chronicle and the record.
	await _wait_for(func(): return main.news_feed.visible, 5.0)
	_check(main.news_feed._title.text == "Chronicle" and main.news_feed._foot.text.contains("Read them"), "the Chronicle says what mattered since time last ran")
	main.news_feed._refresh()   # as when more news comes and nothing that mattered has changed
	await tree.process_frame
	await tree.process_frame
	_check(main.news_feed._rows.get_child_count() > 0, "and its events stay while news comes in")
	main.toggle_history()
	await _wait_for(func(): return shell.panel_open("record"), 5.0)
	main.history_panel._show_filter(1)
	var told: Dictionary = main.sim.get_chronicle({"limit": 5})
	_check(int(told.get("held", 0)) >= entries and not (told.get("moments", []) as Array).is_empty() and _said(main.history_panel).contains("kept, back to"),
		"the record says how far back it goes")
	var m: Dictionary = told.moments[-1]
	var speed := int(main.state.speed_index)
	main.visit_moment(m)
	await _wait_for(func(): return shell.panel_open("record") and not main.rig.flying(), 10.0)
	_check(main.history_panel._chain_from == int(m.id) and _said(main.history_panel).contains(String(m.text)), "an event opens at what it is about, with its context")
	_check(float(main.state.era_years) == era and main.state.paused and int(main.state.speed_index) == speed, "and reading it turns nothing back")
	main.history_panel._clear_chain()
	main.history_panel._show_filter(0)
	shell.close()
	await _check_catching_up()
	await _check_experiments()
	await _check_new_entry()


# A stretch let run can be read by itself, from the Chronicle and from the record.
func _check_catching_up() -> void:
	var shell: GameShell = main.ui.shell
	var from := float(main.state.era_years)
	main.set_speed(6)
	main.set_paused(false)
	await _wait_for(func(): return float(main.state.era_years) > from + 2.0, 30.0)
	main.set_paused(true)
	await _wait_for(func(): return main.state.get("paused", false) and not main.runs.is_empty(), 5.0)
	_check(not main.runs.is_empty() and float(main.runs[-1][1]) >= from + 2.0, "a stretch let run is remembered")
	await tree.create_timer(0.3).timeout
	main.news_feed._foot.pressed.emit()
	await _wait_for(func(): return shell.panel_open("record"), 5.0)
	_check(not main.history_panel._span.is_empty() and main.history_panel.find_child("AllYears", true, false) != null,
		"the Chronicle's line opens those years")
	(main.history_panel.find_child("AllYears", true, false) as Button).pressed.emit()
	await tree.process_frame
	_check(main.history_panel._span.is_empty() and main.history_panel.find_child("Run%d" % (main.runs.size() - 1), true, false) != null,
		"and the whole record offers them again")
	shell.close()


# The environmental tools, in the same world: put away until opened, marked while open, and put away again.
func _check_experiments() -> void:
	var shell: GameShell = main.ui.shell
	_check(not main.can_shape() and not main.experimenting, "a watched world's tools are put away")
	main.set_experimenting(true)
	await _wait_for(func(): return main.free_play() and main.can_shape(), 5.0)
	_check(main.can_shape() and main.observing() and main.play_mode() == NameDialog.CHRONICLES and not main.sandbox_world(),
		"opened, they are free and the world is still Chronicles")
	shell.open("world", {}, "new")
	await tree.process_frame
	await tree.process_frame
	_check(_said(shell._page).contains("Experiments") and shell._mode.text.contains("experimenting"), "and marked as experiments")
	main.set_tool(0)
	_check(main.weather_tool >= 0, "rain can be taken in hand")
	main.set_experimenting(false)
	await _wait_for(func(): return not main.free_play(), 5.0)
	_check(not main.can_shape() and main.weather_tool < 0 and main.observing(), "put away, the hand is empty again")
	shell.close()


# A new world asks only for a name, and goes on as Chronicles.
func _check_new_entry() -> void:
	main.load_slot(Game.EMERGENCE_SLOT)
	await _wait_for(func(): return main.name_dialog.is_open, 20.0)
	main.name_dialog._edit.text = "Watchfolk"
	_check(main.name_dialog._box.find_child("Mode%d" % NameDialog.SANDBOX, true, false) == null, "naming offers no choice of mode")
	main.name_dialog._confirm()
	await _wait_for(func(): return int(main.state["society"].get("mode", 0)) == NameDialog.CHRONICLES, 5.0)
	_check(not main.name_dialog.is_open and int(main.state["society"].get("mode", 0)) == NameDialog.CHRONICLES and not main.experimenting,
		"one step and the world is Chronicles")
	var planets: int = main._planet_wanted
	main.load_slot("flow_test_watched")
	await _wait_for(func(): return main._planet_wanted != planets and int(main.state.get("planet_serial", -1)) == main._planet_wanted, 30.0)
	await _wait_for(func(): return main.state["playtest"]["observing"], 30.0)


# Selecting any of the nine hardship categories updates only the thematic layer:
# no automatic guided-tour flight, no target ring, and stale markers are cleared
# on entry, category change, and switching away (in both 2D and 3D at both scales).
func _check_hardship_layers_stay_put() -> void:
	var rig: CameraRig = main.rig
	var flat: FlatMapView = main.flat_map
	var saved_proj: String = main.thematic_projection()
	var saved_target: Vector3 = rig.target
	var saved_dist: float = rig.target_distance
	var saved_heading: float = rig.heading
	var saved_tilt: float = rig.tilt_bias
	# Pick an anchor away from any hardship reading's direction so a guided flight would clearly move.
	var anchor := Vector3(0.42, 0.31, -0.85).normalized()
	var stale := Vector3(-0.7, 0.5, 0.5).normalized()
	var scales := [["planetary", 2.6], ["regional", maxf(rig.thematic_min_dist, 0.25)]]
	var projs := ["globe", "flat"]
	var all_ok := true
	for proj in projs:
		for sc in scales:
			var dist: float = sc[1]
			var want_flat: bool = proj == "flat"
			main.set_overlay(0)
			main.set_thematic_projection(proj)
			rig.frame(anchor, dist, 0.0)
			flat.frame(anchor, dist)
			# Inject a stale marker before entering Hardships.
			main.globe._set_surface("hardship_focus", stale)
			main.set_overlay(Globe.HARDSHIPS)
			if want_flat:
				await _wait_for(func(): return flat._lookup_cells != null, 15.0)
			for _f in 2:
				await tree.process_frame
			var entry_focus_3d: Vector3 = main.globe._smooth_material.get_shader_parameter("hardship_focus")
			var entry_focus_2d: Vector3 = flat._material.get_shader_parameter("hardship_focus")
			if entry_focus_3d != Vector3.ZERO or entry_focus_2d != Vector3.ZERO:
				all_ok = false
				_check(false, "hardship entry cleared stale marker (%s %s)" % [proj, sc[0]])
			# Measure movement relative to the settled pose in this projection (2D planetary clamps zoom/lat to the full-world frame).
			var start_dir: Vector3 = main.view_target_dir()
			var start_dist: float = main.view_dist()
			var order := [0, 1, 2, 3, 4, 5, 6, 7, 8, 2, 6, 0]
			for idx in order:
				# Inject a stale marker before every category change.
				main.globe._set_surface("hardship_focus", stale)
				main.ui.hardships._cards[idx].pressed.emit()
				for _f in 2:
					await tree.process_frame
				var tex: Texture2D = main.ui.hardships._textures[idx]
				var layer_3d: int = main.globe._smooth_material.get_shader_parameter("hardship_layer")
				var layer_2d: int = flat._material.get_shader_parameter("hardship_layer")
				var map_3d: Texture2D = main.globe._smooth_material.get_shader_parameter("hardship_map")
				var map_2d: Texture2D = flat._material.get_shader_parameter("hardship_map")
				var focus_3d: Vector3 = main.globe._smooth_material.get_shader_parameter("hardship_focus")
				var focus_2d: Vector3 = flat._material.get_shader_parameter("hardship_focus")
				var moved: float = main.view_target_dir().angle_to(start_dir)
				var zoomed: float = absf(main.view_dist() - start_dist)
				var ok: bool = main.globe.overlay == Globe.HARDSHIPS \
					and main.ui.hardships.selected == idx \
					and main.flat_map_active() == want_flat \
					and layer_3d == idx and layer_2d == idx \
					and map_3d == tex and map_2d == tex \
					and focus_3d == Vector3.ZERO and focus_2d == Vector3.ZERO \
					and moved < 0.005 and zoomed < 0.005
				if not ok:
					all_ok = false
					_check(false, "hardship %d %s %s stayed put (moved=%.4f zoomed=%.4f layer=%d/%d focus=%s/%s flat=%s)" % [
						idx, proj, sc[0], moved, zoomed, layer_3d, layer_2d, str(focus_3d), str(focus_2d), str(main.flat_map_active())])
			# Switching away to True colour clears any stale marker.
			main.globe._set_surface("hardship_focus", stale)
			main.set_overlay(0)
			for _f in 2:
				await tree.process_frame
			var exit_focus_3d: Vector3 = main.globe._smooth_material.get_shader_parameter("hardship_focus")
			var exit_focus_2d: Vector3 = flat._material.get_shader_parameter("hardship_focus")
			if exit_focus_3d != Vector3.ZERO or exit_focus_2d != Vector3.ZERO or main.flat_map_active():
				all_ok = false
				_check(false, "leaving hardships to True colour cleared marker (%s %s)" % [proj, sc[0]])
	_check(all_ok, "all nine hardship layers preserve camera, projection, and clear target markers in 2D/3D at planetary and regional scales")
	main.set_thematic_projection(saved_proj)
	rig.frame(saved_target, saved_dist, saved_heading, saved_tilt)


# Cartography, 2D flat thematic projection, thematic zoom policy, picking, Atlas and save/reopen.
func _check_cartography() -> void:
	var shell: GameShell = main.ui.shell
	var rig: CameraRig = main.rig
	var flat: FlatMapView = main.flat_map
	var root_win := main.get_window()
	var old_win_size := root_win.size
	root_win.size = Vector2i(1280, 720)
	var saved_proj := String(Game.settings.get("thematic_projection", "flat"))
	var saved_limit := float(Game.settings.get("thematic_min_dist", CameraRig.THEMATIC_MIN_DIST))
	var saved_mgmt := bool(Game.settings.get("management", false))
	Game.set_setting("management", false)
	main.set_paused(true)
	await _wait_for(func(): return main.state.get("paused", false), 5.0)
	main.set_overlay(0)
	await tree.process_frame
	await tree.process_frame

	# 1. True colour allows full orbit-to-street close zoom.
	var groups: Array = main.groups()
	_check(not groups.is_empty(), "cartography check has settlements")
	var lead: Dictionary = groups[0]
	for g in groups:
		if float(g["population"]) > float(lead["population"]):
			lead = g
	var lead_dir: Vector3 = (lead["direction"] as Vector3).normalized()
	rig.frame(lead_dir, 0.0005, 0.0)
	await tree.process_frame
	await tree.process_frame
	_check(rig.dist < 0.002 and not main.flat_map_active() and main.world_root.visible,
		"True colour permits close-up ground exploration (dist=%.5f)" % rig.dist)

	# 2. Entering a thematic layer from close-up opens 2D Equal Earth map and enforces regional zoom floor.
	main.set_thematic_projection("flat")
	main.set_overlay(Globe.SOCIETY + 1)  # Peoples
	await _wait_for(func(): return flat._lookup_cells != null and main._society_task < 0, 15.0)
	for _i in 3:
		await tree.process_frame
	_check(main.flat_map_active() and not main.world_root.visible and not main.ui.continent_map.visible,
		"entering a thematic layer activates 2D flat map and suspends 3D globe + redundant continent inset")
	_check(main.view_dist() >= rig.thematic_min_dist * 0.98 and flat.zoom_scale <= flat.max_scale() * 1.001,
		"2D thematic map enforces regional zoom floor (dist=%.3f >= %.3f)" % [main.view_dist(), rig.thematic_min_dist])
	var focal_err_2d: float = main.view_target_dir().angle_to(lead_dir)
	_check(focal_err_2d < 0.03, "entering 2D thematic map preserves focal location (err=%.4f rad)" % focal_err_2d)

	# Attempting to scroll past the thematic floor in 2D stays clamped.
	var blocked_2d: bool = not flat.zoom(5.0, main.get_viewport().get_visible_rect().size * 0.5)
	_check(blocked_2d and flat._scale_goal <= flat.max_scale() * 1.001,
		"2D thematic zoom stops cleanly at the regional floor")

	# 3. Seamless 2D <-> 3D globe switching preserves focal location & scale, and enforces 3D thematic floor.
	main.toggle_map_projection()
	for _i in 3:
		await tree.process_frame
	_check(not main.flat_map_active() and main.world_root.visible and main.is_thematic(),
		"C switches smoothly from 2D flat map to 3D thematic globe")
	_check(rig.target.angle_to(lead_dir) < 0.03 and rig.dist >= rig.thematic_min_dist * 0.98,
		"3D thematic globe preserves focal location and enforces regional zoom floor")
	_check(not main.society_view.places.visible and not main.society_view.scenery.visible,
		"3D thematic globe suppresses close-up 3D landscape props")
	rig.zoom(12.0, lead_dir)
	for _i in 6:
		await tree.process_frame
	_check(rig._target_dist >= rig.thematic_min_dist * 0.99 and is_equal_approx(rig._lens_goal, 1.0)
		and rig.tilt >= CameraRig.THEMATIC_MIN_TILT - 0.02,
		"3D thematic globe blocks zooming past floor, disables lens zoom, and holds cartographic tilt")

	# 4. Switch back to 2D flat map: picking alignment, tooltips, seams, poles, Atlas scrub, and resize.
	main.toggle_map_projection()
	for _i in 3:
		await tree.process_frame
	_check(main.flat_map_active() and main.view_target_dir().angle_to(lead_dir) < 0.03,
		"switching back to 2D flat map preserves focal location")

	# Picking alignment & tooltip on the framed settlement in 2D flat map.
	flat.frame(lead_dir, rig.thematic_min_dist)
	await tree.process_frame
	await tree.process_frame
	var sp: Vector2 = flat.project(lead_dir)
	var picked: Vector3 = main.pick(sp)
	_check(picked != Vector3.ZERO and picked.angle_to(lead_dir) < 1e-3,
		"2D flat map screen->sphere picking aligns with projected settlement (err=%.5f rad)" % picked.angle_to(lead_dir))
	var tip: Dictionary = main.society_view.hover_info(sp)
	_check(int(tip.get("group", -1)) == int(lead["id"]),
		"2D flat map hover tooltip resolves the projected settlement")
	main._select_at(sp)
	await tree.process_frame
	await tree.process_frame
	_check(shell.showing() == "place" and shell.place_shown() == int(lead["id"]),
		"clicking a settlement on the 2D flat map opens its Place page")

	# Historical Atlas + timeline scrub directly on the 2D flat map.
	main.toggle_atlas()
	await tree.process_frame
	await tree.process_frame
	var era_before: float = float(main.state.get("era_years", 0.0))
	_check(shell.showing() == "atlas" and main.society_view.atlas_overlay.is_active(),
		"Historical Atlas opens and activates overlay over the 2D flat map")
	if shell._page != null and shell._page.has_method("_set_scrub_year"):
		shell._page._set_scrub_year(1)
		await tree.process_frame
		await tree.process_frame
	_check(is_equal_approx(float(main.state.get("era_years", 0.0)), era_before),
		"scrubbing Historical Atlas over 2D flat map leaves simulation time untouched")
	main.toggle_atlas()
	await tree.process_frame
	await tree.process_frame

	# Antimeridian seam wrap & polar clamping in 2D flat map.
	var seam_dir := MapProjection.lat_lon_to_dir(deg_to_rad(15.0), deg_to_rad(178.0))
	flat.frame(seam_dir, 0.35)
	await tree.process_frame
	flat.drag(Vector2(-120.0, 0.0))
	_check(is_finite(flat.center_lon) and flat.center_lon < 0.0 and flat.center_lon > -PI,
		"2D flat map pans seamlessly across the +-180 deg antimeridian seam (lon=%.1f deg)" % rad_to_deg(flat.center_lon))
	var pole_dir := MapProjection.lat_lon_to_dir(deg_to_rad(88.0), 0.0)
	flat.frame(pole_dir, 0.20)
	flat.drag(Vector2(0.0, 400.0))
	_check(is_finite(flat.view_y) and flat.view_y <= MapProjection.Y_MAX + 1e-6,
		"2D flat map clamps cleanly at the north pole")
	_check(main.pick(Vector2(flat.map_origin_px.x, 2.0)) == Vector3.ZERO,
		"picking outside the Equal Earth polar boundary returns ZERO")

	# Settable thematic zoom limit updates both 3D rig and 2D ceiling in lockstep.
	rig.set_thematic_min_dist(0.08)
	var s_close := flat.max_scale()
	rig.set_thematic_min_dist(0.19)
	var s_broad := flat.max_scale()
	_check(s_close > s_broad and flat.zoom_scale <= s_broad + 1e-4,
		"settable thematic zoom limit updates 2D ceiling cleanly (%.1f -> %.1f)" % [s_close, s_broad])
	rig.set_thematic_min_dist(CameraRig.THEMATIC_MIN_DIST)

	# Viewport resize preserves focal coordinates & picking.
	flat.frame(lead_dir, 0.20)
	await tree.process_frame
	root_win.size = Vector2i(1600, 900)
	await tree.process_frame
	await tree.process_frame
	var sp_resized := flat.project(lead_dir)
	_check(main.pick(sp_resized).angle_to(lead_dir) < 1e-3,
		"2D flat map picking stays aligned after viewport resize")
	root_win.size = Vector2i(1280, 720)
	await tree.process_frame
	await tree.process_frame

	# 5. Layer comparison and returning to True colour restores full zoom range (including via Place button).
	main.set_overlay(Globe.OVERLAYS.find("Temperature"))
	await tree.process_frame
	await tree.process_frame
	_check(main.globe.overlay == 1 and main.flat_map_active(), "climate thematic layers render in 2D flat map")
	shell.go_scale(2)  # Place button explicitly exits thematic mode to True colour
	await tree.process_frame
	await tree.process_frame
	_check(main.globe.overlay == 0 and not main.flat_map_active() and main.world_root.visible
		and main.society_view.places.visible,
		"descending to Place exits thematic mode cleanly to True colour")
	rig.frame(lead_dir, 0.0005, 0.0)
	await tree.process_frame
	await tree.process_frame
	_check(rig.dist < 0.002, "full orbit-to-street close zoom is restored in True colour")

	# 6. Save while in 2D thematic mode & reopen keeps world valid and preserves projection setting.
	main.set_overlay(Globe.SOCIETY + 1)
	await tree.process_frame
	await tree.process_frame
	var carto_slot := "carto_reopen_check"
	main.save_to_slot(carto_slot)
	var saves_before := int(main.state.get("saves_done", 0))
	await _wait_for(func(): return int(main.state.get("saves_done", 0)) > saves_before, 15.0)
	main.load_slot(Game.slot_id(carto_slot), true)
	await _wait_for(func(): return main.planet_shown(), 20.0)
	_check(main.globe.overlay == 0 and not main.flat_map_active() and main.thematic_projection() == "flat",
		"reopening a save written in 2D thematic mode restores True colour and retains projection setting")
	DirAccess.remove_absolute(Game.slot_absolute_path(Game.slot_id(carto_slot)))

	root_win.size = old_win_size
	Game.set_setting("thematic_projection", saved_proj)
	Game.set_setting("thematic_min_dist", saved_limit)
	Game.set_setting("management", saved_mgmt)
	main.set_overlay(0)
	shell.close()


# The playtester's instruments (scripts/playtest), in the Chronicles world the branch check leaves.
func _check_playtest_tools() -> void:
	var kept: Dictionary = Game.settings.duplicate(true)
	main.ui.shell.close()
	main.set_paused(true)
	await _wait_for(func(): return main.state.get("paused", false), 5.0)
	# A view line brings the camera back to the same view.
	var home: Vector3 = main.state["species"]["direction"]
	var at: PackedFloat64Array = main.rig.lat_lon_of(home)
	main.rig.frame_lat_lon(at[0], at[1], 0.004, 0.7, 0.6)
	var line := ViewLine.of(main)
	var asked := ViewLine.parse("Seen here: " + line)
	_check(not asked.has("error") and asked.get("seed") == str(main.state["seed"]) and ViewLine.differs(main, asked) == "", "a view line reads back, with words before it")
	main.rig.frame_lat_lon(at[0] - 3.0, at[1] + 4.0, 0.3, 0.0, 0.9)
	ViewLine.go(main, asked)
	var again := ViewLine.parse(ViewLine.of(main))
	_check(["lat", "lon", "km", "heading", "tilt"].all(func(k: String) -> bool: return absf(float(again[k]) - float(asked[k])) < 2e-3),
		"and going to it frames the same view")
	_check(["", "hello", "societas-view v9 seed=1", line.replace(" lat=", " lost="), line.replace(" km=", " km=x")].all(
		func(t: String) -> bool: return ViewLine.parse(t).has("error")), "what is no view line is refused")
	asked["era"] = float(asked["era"]) + 5.0
	_check(ViewLine.differs(main, asked).begins_with("The view is from year"), "a view of another year says so")
	# Developer mode leaves the picture alone; each of its switches is its own.
	Game.settings.developer_mode = true
	for key in ["dev_raw_cells", "dev_engine_ranges", "dev_no_stops"]:
		Game.settings[key] = false
	Game.settings.dev_uncapped = true
	Game.settings_changed.emit()
	await tree.process_frame
	_check(not main.globe.raw_cells and main.playtest.panel._box.is_visible_in_tree(), "developer mode shows its panel over the ordinary land")
	Game.settings.dev_raw_cells = true
	Game.settings_changed.emit()
	await tree.process_frame
	_check(main.globe.raw_cells, "raw cells are a switch of their own")
	Game.settings.dev_raw_cells = false
	Game.settings_changed.emit()
	# A layer taken away comes back as it was, with what hangs under it. Routes are drawn on chunks under one node,
	# and whether any is built by now depends on when a fetch landed while time ran, so one is stood in for them.
	var lines: MeshInstance3D = main.society_view.trade._lines
	var chunk := MeshInstance3D.new()
	lines.add_child(chunk)
	var was := [lines.layers, chunk.layers]
	main.playtest.layers.set_on("trade_lines", false)
	_check(was[0] != 0 and was[1] != 0 and lines.layers == 0 and chunk.layers == 0, "a layer can be taken out of the picture")
	main.playtest.layers.set_on("trade_lines", true)
	_check([lines.layers, chunk.layers] == was, "and put back")
	chunk.free()
	# Chronicles without its cap, and years run through without a stop for news.
	Game.settings.dev_no_stops = true
	await _wait_for(func():
		main.playtest.sync_core()
		return int(main.state["max_speed_index"]) == 9 and main.state["playtest"]["no_stops"], 5.0)
	_check(int(main.state["max_speed_index"]) == 9, "developer mode lifts the Chronicles speed cap")
	_check(main.playtest.held_text().contains("speed cap off"), "and says so on the screen")
	var to := Game.part2_year(float(main.state["era_years"])) + 3
	_check(main.playtest.run_to_year(to - 3) != "", "a year already begun is refused")
	_check(main.playtest.run_to_year(to) == "", "a later one is run to")
	await _wait_for(func(): return main.state.get("paused", false) and float(main.state["era_years"]) >= Game.planet_years_at(to) - 0.001, 60.0)
	_check(main.state["paused"] and absf(float(main.state["era_years"]) - Game.planet_years_at(to)) < 0.001, "and time stops as it begins")
	_check(main.playtest.trace.text().contains("the year asked for was reached"), "the trace says why it stopped")
	var report := BugBundle._report(main)
	_check(report["world"]["seed"] == str(main.state["seed"]) and report["settings"].size() == BugBundle.KEPT_SETTINGS.size(), "a bug report holds the world and the settings")
	Game.settings = kept
	Game.settings_changed.emit()
	await _wait_for(func():
		main.playtest.sync_core()
		return int(main.state["max_speed_index"]) == 4, 5.0)
	_check(int(main.state["max_speed_index"]) == 4 and not main.playtest.panel._box.is_visible_in_tree(), "with developer mode off the cap is back")


# A legendary beast set down by the developer's tool (game/scripts/legends): found, watched, passed over at
# speed, and still there after a save.
func _check_beasts() -> void:
	var kept: Dictionary = Game.settings.duplicate(true)
	var view: BeastView = main.beast_view
	main.set_paused(true)
	await _wait_for(func(): return main.state.get("paused", false), 5.0)
	# Every habitable world comes with two or three kinds of its own, far from home, and says nothing of them.
	var wild: Array = main.sim.beasts_everywhere()
	var wild_kinds := {}
	for b in wild:
		wild_kinds[b.kind] = true
	_check(wild_kinds.size() in [2, 3], "an ordinary world has two or three kinds (%s)" % ", ".join(wild_kinds.keys()))
	_check(view.standing().is_empty(), "none of them stands round the first people's home")
	var entries: int = main.sim.get_record().size()
	for kind in BeastView.ORDER:
		main.playtest.place_beast(kind)
	await _wait_for(func(): return main.sim.beasts_everywhere().size() > wild.size(), 20.0)
	var alive: Array = main.sim.beasts_everywhere()
	_check(alive.size() >= wild.size() + 3, "a developer can set some down (%d beside %d)" % [alive.size() - wild.size(), wild.size()])
	_check(main.sim.get_record().size() == entries, "and the record says nothing of it")
	_check(main.playtest.next_beast().contains(" m long"), "and go to them")
	await _wait_for(func(): return not main.rig.flying() and not view.standing().is_empty() and view.standing()[0].show >= 1.0, 60.0)
	_check(not view.standing().is_empty(), "one is there to be seen, on a paused planet too")
	if view.standing().is_empty():
		return
	var first: Dictionary = view.standing()[0]
	var away: float = first.node.global_position.distance_to(main.rig.camera.global_position) * main.state.params.radius_km
	if away < BeastView.HEARD_KM and first.sink < BeastView.KINDS[first.kind].unit * 0.25:
		_check(not view.call_near().is_empty(), "a nearby animal can be heard from the camera's floating origin")
	var bounds: Vector3 = first.node.mesh.get_aabb().size
	var length: float = SimCore.beast_kinds()[BeastView.ORDER.find(first.kind)].length_m
	_check(absf(maxf(bounds.x, bounds.z) / length - 1.0) < 0.10, "the model matches its reported adult length or span")
	var gap: float = (first.dir as Vector3).angle_to(main.rig.target.normalized()) * float(main.state.params.radius_km)
	_check(gap < 25.0, "within a walk of where it was looked for (%.0f km)" % gap)
	Game.settings.developer_mode = true
	Game.settings.dev_uncapped = true
	Game.settings.dev_no_stops = true
	Game.settings_changed.emit()
	await _wait_for(func():
		main.playtest.sync_core()
		return int(main.state["max_speed_index"]) == 9, 5.0)
	main.set_speed(9)
	main.set_paused(false)
	await _wait_for(func(): return view.standing().all(func(a): return a.show <= 0.0), 10.0)
	_check(view.standing().all(func(a): return a.show <= 0.0), "seasons that fly by show no animal")
	_check(view.call_near().is_empty(), "nor do they sound")
	main.set_paused(true)
	await _wait_for(func(): return main.state.get("paused", false), 10.0)
	main.playtest.next_beast()      # the years that passed have moved them on: how many depends on the machine
	await _wait_for(func(): return not main.rig.flying() and view.standing().any(func(a): return a.show >= 1.0), 60.0)
	_check(view.standing().any(func(a): return a.show >= 1.0), "a pause does, where they are now")
	var ids := func() -> Array:
		var out: Array = main.sim.beasts_everywhere().map(func(b): return "%s %s %s" % [b.kind, b.id, b.at])
		out.sort()
		return out
	var before: Array = ids.call()
	var saves0: int = main.state.get("saves_done", 0)
	main.save_to_slot("Flow test, beasts")
	await _wait_for(func(): return main.state.get("saves_done", 0) > saves0, 10.0)
	main.load_slot(Game.slot_id("Flow test, beasts"))
	await _wait_for(func(): return main.state.get("locked", false) and not main.state.get("busy", true) and ids.call() == before, 40.0)
	_check(ids.call() == before, "and a save brings back every one of them, where it was")
	Game.settings = kept
	Game.settings_changed.emit()
	await _wait_for(func():
		main.playtest.sync_core()
		return int(main.state["max_speed_index"]) == 4, 5.0)


# Whole-game UI: Chronicles is played through the shell. A place, a paid change to its land, its watch,
# and the way back; the longer tools take their turn on the same trail.
func _check_shell(hud: Part2Hud, g: Dictionary) -> void:
	var shell: GameShell = main.ui.shell
	main.set_paused(true)
	await _wait_for(func(): return main.state.get("paused", false), 5.0)
	hud.close_readings()
	_check(shell.active and shell._bar.is_ancestor_of(main.ui.time_row) and main.ui.time_row.is_visible_in_tree(),
		"Chronicles is played through the shell, with time in its bar")
	await tree.process_frame
	_check(not shell.powers_shown(), "its powers are put away until they are asked for")
	var guide = shell.guide
	guide.replay()
	await tree.process_frame
	var before_preview: float = main.state.society.mana
	guide._action.pressed.emit()
	await tree.process_frame
	_check(shell.place_shown() == guide._group and Game.settings.guide_people == 1, "the guide visits a living community")
	guide._action.pressed.emit()
	await _wait_for(func(): return main.forecast_ready(main.state.get("preview", {})), 5.0)
	_check(main.rain_armed and main.weather_for == guide._group and guide._trace.is_empty(),
		"a forecast for that community is not a cast")
	guide._skip.pressed.emit()
	await tree.process_frame
	_check(not guide.visible and main.weather_tool < 0 and main.state.society.mana == before_preview, "declining the rain costs nothing")
	shell.close()
	main.set_tool(0)
	hud.update(main.state, true)
	_check(shell.panel_open("power"), "a tool taken by its key brings them out")
	main.cancel(false)
	await tree.process_frame
	hud.update(main.state, true)
	_check(main.weather_tool < 0 and not shell.panel_open("power"), "and Esc puts it away")
	shell.select_place(int(g["id"]))
	await tree.process_frame
	_check(shell.showing() == "place" and shell._workspace.visible and shell._title.text == GameShell.name_of(main.sim.get_group(int(g["id"]))),
		"a place chosen on the map opens its page")
	await _check_salt_supply(shell, int(g["id"]))
	var stood: Vector3 = shell.pose()["at"]
	shell.open("land", {"group": int(g["id"]), "direction": g["direction"]})
	var plan := {}
	for r in main.sim.resource_site(g["direction"], 0).get("rows", []):
		if int(r["kind"]) in [0, 6, 7] and plan.is_empty() and r["add"].get("affordable", false):
			plan = r["add"]
	_check(not plan.is_empty(), "a change to its land can be paid for")
	shell.open("plan", {"plan": plan, "direction": g["direction"], "group": int(g["id"])})
	var mana := float(main.state.society.mana)
	var edits := int(main.state.society.get("resource_edits", 0))
	main.cancel(false)
	_check(shell.showing() == "land" and int(main.state.society.get("resource_edits", 0)) == edits, "Esc steps back from a plan and nothing is spent")
	shell.open("plan", {"plan": plan, "direction": g["direction"], "group": int(g["id"])})
	main.set_paused(false)
	await _wait_for(func(): return not main.state["paused"], 5.0)
	var offered: Dictionary = shell._page._plan.duplicate(true)
	var foot := shell._foot_row.get_global_rect().position
	_check(float(offered["cost"]) == float(plan["cost"]) and shell._page.footer()[-1].text == "Spend %s Mana" % Part2Hud.mana_price(float(plan["cost"])),
		"the button names the price the plan gives")
	shell._page._do()
	shell._page._do()  # pressed twice
	var frozen := true
	var steady := true
	var waited := Time.get_ticks_msec()
	while shell.showing() == "plan" and Time.get_ticks_msec() - waited < 6000:
		frozen = frozen and shell._page._plan["before"] == offered["before"] and shell._page._plan["after"] == offered["after"] \
			and shell._page._plan["cost"] == offered["cost"]
		steady = steady and shell._foot_row.get_global_rect().position.is_equal_approx(foot)
		await tree.process_frame
	_check(frozen, "while it is being made, the page keeps what was agreed to")
	_check(steady, "and its buttons stay where they were")
	await _wait_for(func(): return shell.showing() == "generations" and main.state["paused"], 6.0)
	_check(shell.showing() == "generations" and int(main.state.society.get("resource_edits", 0)) == edits + 1
		and absf(mana - float(plan["cost"]) - float(main.state.society.mana)) < 0.01, "confirming twice makes one change, paid once, and shows its watch")
	await _check_receipt(shell, g, offered)
	await _check_run_until(shell)
	main.rig.frame(-stood, 0.5, 0.0)
	main.toggle_history()
	await tree.create_timer(0.3).timeout
	_check(shell._workspace.visible and shell.panel_open("record"), "the Record opens in the workspace")
	main.cancel(false)
	await tree.create_timer(0.4).timeout
	_check(shell._workspace.visible and shell.showing() == "generations", "and Esc goes back to what was there")
	shell.back()
	shell.back()
	await _wait_for(func(): return not main.rig.flying(), 8.0)
	_check(shell.showing() == "place", "Back walks the trail to the place")
	var home: Dictionary = main.sim.get_group(int(g["id"]))
	main.rig.frame(home["direction"], 0.02, 0.0)
	main.travel.closer_to_town(home)
	await _wait_for(func(): return not main.rig.flying(), 8.0)
	var near: float = main.rig.dist
	_check(near < 0.02 and main.rig.target.normalized().angle_to(main.society_view.village_site(home)) < 0.0005,
		"Look closer goes down to the town itself")
	main.travel.closer_to_town(home)
	await _wait_for(func(): return not main.rig.flying(), 8.0)
	_check(main.rig.dist <= near * 1.001, "and never backs away when pressed again")
	for i in 4:
		main.rig.zoom(1.0 if i < 3 else -1.0, home["direction"])
	await tree.create_timer(0.6).timeout
	_check(main.rig.held and main.rig.target.normalized().angle_to(main.society_view.village_site(home).normalized()) < 0.00001,
		"the wheel stays with the town, wherever the pointer is")
	shell.back()
	await _wait_for(func(): return not main.rig.flying(), 8.0)
	_check(shell.showing() == "place" and absf(main.rig.dist - 0.02) < 0.001, "and Back puts the view from before it back, on the same page")
	await load("res://tests/journey_checks.gd").new().run(self, main, home)
	main.rig.frame(home["direction"], 0.02, 0.0)
	var middle: Vector2 = main.get_viewport().get_visible_rect().size * Vector2(0.4, 0.6)
	var spot: Vector3 = main.pick(middle)
	main._focus_at(middle)
	await _wait_for(func(): return not main.rig.flying(), 8.0)
	_check(absf(main.rig.dist - 0.02) < 0.001 and main.rig.target.normalized().angle_to(spot) < 0.00001,
		"a double-click centres the very point clicked, from as far as before")
	main.rig.drag(Vector2(5, 0))
	_check(not main.rig.held, "and a drag lets go")
	await _check_animals(shell, home)
	_check(Part2Hud.mana_held(12.7) == "12" and Part2Hud.mana_held(12.7 - 12.0) == "0", "Mana left after a cost reads as the bar will")
	_check(Part2Hud.count(1, "community", "communities") == "1 community" and Part2Hud.count(2, "season") == "2 seasons",
		"a count and its noun agree")
	if int(main.state.society.get("census_season", -1)) < 0:
		main.ledger_panel.toggle()
		_check(main.ledger_panel._tabs.is_tab_disabled(5) and main.ledger_panel._tabs.get_tab_tooltip(5).contains("Census roll"),
			"a closed Ledger tab says what opens it")
		main.ledger_panel.toggle()
	# Sprint 4: progressive Mana powers disclosure, full catalogue reachability, and legible World decision loop.
	main.ui.part2._powers_user_chose = false
	shell.show_powers(true)
	main.ui.part2.update(main.state, true)
	await tree.process_frame
	_check(not main.ui.part2._powers_show_all and main.ui.part2._powers_ready_box.visible and not main.ui.part2._powers_all_box.visible,
		"Chronicles Powers opens in Ready now mode")
	main.ui.part2.set_powers_show_all(true)
	await tree.process_frame
	_check(main.ui.part2._powers_all_box.visible and main.ui.part2._tools.size() == 18, "and All powers exposes all 18 powers")
	main.ui.part2.set_powers_show_all(false)
	shell.open("world", {}, "new")
	await tree.process_frame
	var world_said := _said(shell._page)
	_check(world_said.contains("Next decision") or world_said.contains("Following your decision") or world_said.contains("Recent decision outcome"),
		"World Overview presents one legible decision or outcome")
	shell.close()
	main.cancel(false)
	_check(main.pause_menu.is_open, "with nothing open, Esc is the menu")
	main.pause_menu.back()

# The local explanation is a normal shell control with the guide on or off.
func _check_salt_supply(shell: GameShell, id: int) -> void:
	for tutorial in [true, false]:
		shell.close()
		Game.apply_tutorial_choice(tutorial, false)
		shell.select_place(id)
		await tree.process_frame
		var salt := main.sim.get_salt_reading(id) as Dictionary
		var fold: Button = null
		for b in GameShell._buttons(shell._page):
			if b.text == "Show salt supply":
				fold = b
				break
		_check(fold != null and not salt.is_empty(), "the selected place offers salt supply with Tutorial %s" % ("on" if tutorial else "off"))
		if fold == null:
			continue
		fold.grab_focus()
		tree.root.push_input(_key_event(KEY_ENTER))
		var release := _key_event(KEY_ENTER)
		release.pressed = false
		tree.root.push_input(release)
		await tree.process_frame
		_check(fold.text == "Hide salt supply" and GameShell._buttons(shell._page).any(func(b):
			return b.text == "Inspect the land for salt" and b.is_visible_in_tree()), "the salt evidence and land action open from the keyboard")



func _said(from: Node) -> String:
	var all := PackedStringArray()
	for l in from.find_children("*", "Label", true, false):
		if not l.is_queued_for_deletion():
			all.append((l as Label).text)
	return "\n".join(all)


# What an act did, cost and left is on view, is the world's own record of it, and outlives a save.
func _check_receipt(shell: GameShell, g: Dictionary, made: Dictionary) -> void:
	await tree.process_frame
	var words := _said(shell._page)
	var paid := "You paid %s Mana." % Part2Hud.mana_price(float(made["cost"]))
	var change := "%s → %s" % [Game.sentence(String(made["before"])), String(made["after"])]
	_check(words.contains(change) and words.contains(paid), "the result says what changed and what was paid")
	_check(words.contains("You have %s Mana now." % Part2Hud.mana_held(float(main.state.society.mana))), "and what is left")
	var again = ClassDB.instantiate("SimCore")
	again.load_bytes(main.sim.save_bytes())
	again.run_ticks_now(1)
	again.fetch_snapshot()
	var kept: Array = again.get_state()["society"]["watches"].filter(func(w): return String(w.get("change", "")) == change and is_equal_approx(float(w["paid"]), float(made["cost"])))
	_check(kept.size() == 1, "and a save keeps it")
	_check(absf(float(again.get_state()["society"]["mana"]) - float(main.state.society.mana)) < 0.01, "with the balance")
	# A price that isn't the one the core asks is refused, with the reason, and nothing is spent.
	var mana := float(main.state.society.mana)
	var edits := int(main.state.society["resource_edits"])
	var asked := int(main.state["edit_reply"]["serial"])
	main.sim.edit_resource(int(made["kind"]), int(made["good"]), bool(made["add"]), g["direction"], 0, 0.0, int(g["id"]), 0.5, edits)
	await _wait_for(func(): return int(main.state["edit_reply"]["serial"]) > asked, 5.0)
	_check(not main.state["edit_reply"]["made"] and String(main.state["edit_reply"]["why"]) != "" and int(main.state.society["resource_edits"]) == edits
		and absf(float(main.state.society.mana) - mana) < 0.01, "a change at another price than its own is refused, and says why")
	# What can't be paid for says so before it is pressed.
	var dear := {}
	for r in main.sim.resource_site(g["direction"], 0).get("rows", []):
		if r["add"].get("valid", false) and not r["add"].get("affordable", true):
			dear = r["add"]
	if dear.is_empty():
		print("(no change here costs more than the player has: the unaffordable plan is not checked)")
	else:
		shell.open("plan", {"plan": dear, "direction": g["direction"], "group": int(g["id"])})
		var last: Button = shell._foot_row.get_child(shell._foot_row.get_child_count() - 1)
		_check(last.disabled and last.text == "Not enough Mana" and _said(shell._page).contains("Still needed"), "a change that can't be paid for says what is missing")
		shell._page._do()
		_check(shell._page._sent < 0, "and can't be sent")
		shell._step_back()   # Back itself first returns the view a visit left
	# The place's own page: its buttons hold still while it changes, and a press doesn't land on what slid under it.
	shell.open("place", {"group": int(g["id"])})
	await tree.create_timer(0.3).timeout
	var foot := shell._foot_row.get_global_rect().position
	var tall := ColorRect.new()
	tall.custom_minimum_size.y = 300.0
	shell._page.add_child(tall)
	shell._place_key = []
	await tree.create_timer(0.2).timeout
	_check(shell._foot_row.get_global_rect().position.is_equal_approx(foot), "a page that grows leaves its buttons in place")
	var follow: Button = shell._foot_row.get_child(0)
	var before: bool = main.follows(1, int(g["id"]))
	shell._guard_until = Time.get_ticks_msec() + 300
	_press(follow.get_global_rect().get_center())
	await tree.process_frame
	_check(main.follows(1, int(g["id"])) == before, "a press meant for what was there before is let go")
	_check(_said(shell._page).contains("in store") and _said(shell._page).contains(paid), "the place says how its food stands and what was changed there")
	shell._step_back()   # Back itself first returns the view a visit left
	main.ui.part2.open_acumen_at(int(g["id"]), -1)
	await tree.process_frame
	var help = main.ui.part2._acumen
	var so: Dictionary = main.state.society
	_check(help._list.visible and _said(help._list).contains("You have %d Acumen." % so.acumen), "helping people opens on what can be done, and what the player has")
	_check(help._list_only_ready and help._list_rows.find_children("Choice*", "Button", true, false).size() <= 12,
		"Chronicles Acumen opens progressively on suggested choices")
	help.set_list_show_all(true)
	await tree.process_frame
	_check(help._list_rows.find_children("Choice*", "Button", true, false).size() == 52, "and the full Acumen catalogue keeps all 52 choices reachable")
	help.select_choice(0)
	_check(help._money.text == "Costs %d Acumen. You have %d." % [so.costs[0], so.acumen] and (int(so.acumen) >= int(so.costs[0]) or (help._spend.disabled and help._spend.text == "Not enough Acumen")),
		"and each choice says its price against that before it can be confirmed")
	shell._step_back()   # Back itself first returns the view a visit left
	await tree.process_frame


func _press(at: Vector2) -> void:
	for down in [true, false]:
		var press := InputEventMouseButton.new()
		press.button_index = MOUSE_BUTTON_LEFT
		press.pressed = down
		press.position = at
		press.global_position = at
		main.get_viewport().push_input(press)


# The planet's animals: their page, the way to a herd, and that being looked at changes nothing.
func _check_animals(shell: GameShell, home: Dictionary) -> void:
	shell.open("animal", {"species": -1})
	await tree.process_frame
	_check(shell.showing() == "animal" and shell._page.get_child_count() >= 2, "a page lists the animals the planet has")
	var kind := -1
	for a: Dictionary in main.sim.wildlife_at(home["direction"]):
		var info: Dictionary = main.sim.wildlife_info(int(a["index"]))
		if kind < 0 and int(info["medium"]) == 0 and float(info["kg"]) > 20.0:
			kind = int(a["index"])
	_check(kind >= 0, "large animals live round the first people")
	if kind < 0:
		shell.back()
		return
	var counted := float(main.sim.wildlife_info(kind)["total"])
	shell.open("animal", {"species": kind, "people": -1, "group": -1, "near": home["direction"]})
	await tree.process_frame
	_check(shell._title.text.to_lower() == String(main.sim.wildlife_info(kind)["plural"]) and shell._page.footer().size() == 1, "each kind has its own, with a way to go and see it")
	_check(main.travel.to_animals(kind, home["direction"], -1, "them"), "and there are some to see")
	await _wait_for(func(): return not main.rig.flying(), 8.0)
	_check(await _wait_for(func(): return main.sim.wildlife_shown().any(func(h: Dictionary) -> bool: return int(h["index"]) == kind and int(h["count"]) > 0), 15.0),
		"a herd of them stands there")
	_check(float(main.sim.wildlife_info(kind)["total"]) == counted, "watching them leaves their number as it was")
	shell.back()   # to the view before the flight,
	await _wait_for(func(): return not main.rig.flying(), 8.0)
	shell.back()   # to the list of animals
	shell.back()
	await _wait_for(func(): return not main.rig.flying(), 8.0)
	_check(shell.showing() == "place", "and Back leaves them for the place")


# Time let run until a change shows: the bar, the page and the line under the play button say one thing.
func _check_run_until(shell: GameShell) -> void:
	var note: TimeNote = shell.time_note
	await tree.process_frame
	_check(note.visible and note._words.text.contains("your change is made"), "time stopped for the change says so")
	main.set_speed(1)
	shell.wait_for_watch()
	await _wait_for(func(): return not main.state["paused"] and int(main.state["society"]["run_until"]) == TimeNote.RESULT, 5.0)
	_check(int(main.state["speed_index"]) == 4, "a run goes at Chronicles' top speed, and no faster")
	var season := int(main.state["society"]["season"])
	await _wait_for(func(): return main.state["paused"] or int(main.state["society"]["season"]) > season, 40.0)
	var left := "%s left" % ShellPage.seasons(int(GameShell.soonest(main.state["society"])["seasons_left"]))
	var on_page: bool = shell._page.find_children("*", "Label", true, false).any(func(l: Label) -> bool: return l.text == left)
	_check(shell.showing() == "generations" and shell._gen.text.ends_with(left) and note._words.text.ends_with(left) and on_page,
		"the bar, the page and the line below them count down together (%s; %s)" % [shell._gen.text, note._words.text])
	main.set_paused(true)
	await _wait_for(func(): return main.state["paused"], 5.0)
	await tree.process_frame
	_check(note._words.text.begins_with("Paused. Runs until") and int(main.state["society"]["run_until"]) == TimeNote.RESULT,
		"the player's pause keeps the run, and Continue goes on with it")
	note._end.pressed.emit()
	await _wait_for(func(): return int(main.state["society"]["run_until"]) == 0, 5.0)
	await tree.process_frame
	_check(int(main.state["society"]["run_until"]) == 0 and not note.visible, "until it is given up")
	# A season takes its time: there is no passing it at once under the speed limit.
	season = int(main.state["society"]["season"])
	main.sim.next_season()
	main.sim.run_until(TimeNote.SEASON)
	await _wait_for(func(): return not main.state["paused"], 5.0)
	await tree.process_frame
	_check(int(main.state["society"]["season"]) == season and note._words.text.ends_with("until this season ends"), "Next season lets the season run")
	await _wait_for(func(): return main.state["paused"], 40.0)
	await tree.process_frame
	_check(int(main.state["society"]["season"]) == season + 1 and note._words.text.begins_with("Stopped: "), "and stops at its end (%s)" % note._words.text)


func _check_landscape_view() -> void:
	var view: SocietyView = main.society_view
	var town: Dictionary = main.groups()[0].duplicate()
	town["problem"] = 701
	town["trouble_stage"] = 1
	var other := town.duplicate()
	other["id"] = int(town["id"]) + 100000
	other["problem"] = 702
	other["trouble_stage"] = 2
	var healthy := town.duplicate()
	healthy["id"] = int(other["id"]) + 1
	healthy["trouble_stage"] = 3
	var forecast := {"id": 701, "kind": 0, "kind_name": "drought", "stage": 1, "cause": "A dry growing season"}
	var crisis := {"id": 702, "kind": 1, "kind_name": "flood", "stage": 2, "cause": "The river rose"}
	var snapshot := {"society": {"groups": [town, other, healthy], "problems": [forecast, crisis]}}
	view._sync_trouble_badges(snapshot)
	view._place_labels()
	var warn: Dictionary = view._trouble_badges.get(town["id"], {})
	var hungry: Dictionary = view._trouble_badges.get(other["id"], {})
	_check(view._trouble_badges.size() == 2 and not warn.is_empty() and not hungry.is_empty(),
		"only towns with current warning or crisis state get a badge")
	if not warn.is_empty() and not hungry.is_empty():
		var button: Button = warn["button"]
		var anchor: Vector3 = warn["anchor"]
		_check(anchor.normalized().angle_to(view.village_site(town)) < 0.0001,
			"the badge anchors above the actual village site")
		_check(button.focus_mode == Control.FOCUS_ALL and "A dry growing season" in button.accessibility_description
			and warn["info"]["icon"] != hungry["info"]["icon"], "the keyboard text and distinct badge icons explain each cause")
		var warn_style := button.get_theme_stylebox("normal") as StyleBoxFlat
		var crisis_btn: Button = hungry["button"]
		var crisis_style := crisis_btn.get_theme_stylebox("normal") as StyleBoxFlat
		_check(button.custom_minimum_size.x <= 24.0 and warn_style != null and crisis_style != null
			and warn_style.corner_radius_top_left != crisis_style.corner_radius_top_left,
			"trouble pips stay compact and distinguish warning from crisis by shape as well as colour")
	var rv: RegionView = main.region_view
	var target: Vector3 = main.rig.target
	var selected: int = main.selected_cell
	var pin_count := view._pins.size()
	for kind in [0, 1]:
		main.ui.on_interrupt({"kind": kind, "paused": true, "has_place": true, "direction": rv.center})
	_check(main.rig.target == target and main.selected_cell == selected and view._pins.size() == pin_count,
		"warning and crisis notifications leave the view, selection and pins alone")
	forecast["quiet"] = 1
	view._sync_trouble_badges(snapshot)
	_check(view._trouble_badges.size() == 1, "a badge clears when its trouble eases")
	view._sync_trouble_badges(main.state)


func _check_far_view() -> void:
	_check(PlacesView.quarter_plan(1, 4, 0) == "" and PlacesView.quarter_plan(2, 7, 0) == "row",
		"small villages keep detached homes before the first shared streets")
	_check(PlacesView.quarter_plan(3, 11, 1) == "arcade" and PlacesView.quarter_plan(3, 11, 2) == "court"
		and PlacesView.quarter_plan(3, 11, 7) == "" and PlacesView.quarter_plan(3, 17, 7) == "arcade",
		"towns gain courtyards and a second arcade as their population grows")
	var small := PlacesView.residential_count({"population": 950, "level": 2, "way": 1})
	var village := PlacesView.residential_count({"population": 3000, "level": 2, "way": 1})
	var town := PlacesView.residential_count({"population": 12000, "level": 2, "way": 1})
	_check(small < village and village < town and town <= 26,
		"larger settlements get more homes even within the same settlement tier")
	var rv: RegionView = main.region_view
	var view: SocietyView = main.society_view
	var old_target: Vector3 = main.rig.target
	var old_dist: float = main.rig.dist
	var old_heading: float = main.rig.heading
	var old_tilt: float = main.rig.tilt
	var prev_gfx := int(Game.settings.get("graphics", GraphicsQuality.DEFAULT))

	main.rig.frame(old_target, 0.085, old_heading, deg_to_rad(18.0))
	for _i in 4:
		await tree.process_frame
	_check(view.scenery._mmi.has("boulders/rounded/CARD") and view.places._far_roads != null
		and view.places._far_road_buckets.size() == PlacesView.FAR_ROAD_BUCKETS,
		"far-view boulder CARD meshes and bucketed FarRoads node are active")
	var mono_roads: Array = main.sim.build_far_road_mesh(float(main.state.params.radius_km))
	var buck_roads: Array = main.sim.build_far_road_buckets(float(main.state.params.radius_km), PlacesView.FAR_ROAD_BUCKETS)
	var mono_verts := (mono_roads[Mesh.ARRAY_VERTEX] as PackedVector3Array).size() if mono_roads.size() == Mesh.ARRAY_MAX else 0
	var buck_verts := 0
	for b in buck_roads:
		var arr: Array = (b as Dictionary).get("arrays", [])
		if arr.size() == Mesh.ARRAY_MAX:
			buck_verts += (arr[Mesh.ARRAY_VERTEX] as PackedVector3Array).size()
	_check(buck_roads.size() == PlacesView.FAR_ROAD_BUCKETS and buck_verts == mono_verts,
		"far-road spatial buckets preserve the exact road vertex count")

	var expected := [0.65, 0.85, 1.0]
	var prev_far := 0.0
	var base_scenery_n := view.scenery._mmi.size()
	var base_places_n := view.places._mmi.size()
	for q in [0, 1, 2]:
		Game.set_setting("graphics", q)
		await tree.process_frame
		await tree.process_frame
		var handoff: Vector2 = rv._material.get_shader_parameter("forest_handoff_km")
		var sky: ShaderMaterial = main.globe._cloud_material
		var tables: Array = main.weather_view.tables()
		_check(is_equal_approx(float(sky.get_shader_parameter("sky_detail")), float(GraphicsQuality.value("cloud_detail")))
			and sky.get_shader_parameter("storm_rows") == tables[0] and sky.get_shader_parameter("storm_index") == tables[1]
			and sky.get_shader_parameter("storm_count") == tables[2],
			"preset %s draws its cloud detail from the live weather tables" % GraphicsQuality.NAMES[q])
		_check(absf(GraphicsQuality.range_scale() - float(expected[q])) < 0.001,
			"preset %s sets scenery_range=%.2f" % [GraphicsQuality.NAMES[q], float(expected[q])])
		_check(handoff.y > prev_far, "preset %s increases forest handoff range (%.1f km)" % [GraphicsQuality.NAMES[q], handoff.y])
		# A Richer Landscape: Low draws the ground as before the sprint, from its own shader build.
		var plain := String(rv._material.shader.resource_path).ends_with("region_plain.gdshader")
		_check(plain == (q == GraphicsQuality.LOW), "preset %s draws the terrain with %s" % [GraphicsQuality.NAMES[q], "region_plain" if plain else "region"])
		_check(view.scenery._mmi.size() == base_scenery_n and view.places._mmi.size() == base_places_n,
			"preset %s keeps every scenery and places family" % GraphicsQuality.NAMES[q])
		if q == 2:
			# The painted ground carries the forest past the trees that stand, with no gap between the two
			# (smoke_test.gd holds the plainer ground to its cards' 300 km).
			var last_trees: float = SceneryView.class_spec(SceneryView.CLASS_TREE, GraphicsQuality.range_scale())["bands"][2]
			_check(handoff.y <= last_trees, "the painted forest is complete (%.1f km) before High's last trees (%.1f km)" % [handoff.y, last_trees])
			var cards: MultiMeshInstance3D = view.scenery._mmi.get("tree_conifer/mature/CARD")
			_check(cards != null and not cards.cast_shadow, "the far tree cards cast no shadows")
			# The ones that stand round the camera are made as they are needed.
			var near_key: String = view.scenery._ensure_fine_mmi("tree_conifer/mature/LOD0", 0)
			view.scenery._apply_bands(true)
			var lod0: MultiMeshInstance3D = view.scenery._fmmi.get(near_key)
			_check(lod0 != null and lod0.cast_shadow == GeometryInstance3D.SHADOW_CASTING_SETTING_ON, "close trees cast sun shadows")
		prev_far = handoff.y

	var slot_name := "Flow test, Far View"
	var slot_id := Game.slot_id(slot_name)
	var saves0: int = main.state.get("saves_done", 0)
	main.save_to_slot(slot_name)
	await _wait_for(func(): return main.state.get("saves_done", 0) > saves0, 10.0)
	main.load_slot(slot_id)
	await _wait_for(func(): return main._era_seen == 1 and main.state.get("locked", false) and not main.state.get("busy", true), 30.0)
	var homeland: Vector3 = main.state["species"]["direction"]  # the camera is not moved to news any more
	main.come_down(true, homeland)
	main.set_paused(true)
	main.rig.frame(homeland, 0.085, old_heading, deg_to_rad(18.0))
	await _wait_for(func(): return main.society_view.places._chunks.size() > 0, 10.0)
	_check(main.society_view._settlements.multimesh.instance_count > 0 and main.society_view.places._chunks.size() > 0,
		"far-zoom save and reopen keeps settlements and places chunks populated")
	# Close up, every model buffer holds small offsets about an anchor exact in float32, never
	# planet-space positions, which float32 rounds to 0.4 m: the land and what stands on it part.
	# Over a village: its site may be some way from the middle of the homeland.
	var sites: Array = []
	for g in main.groups():
		if int(g.get("home", 0)) >= PlacesView.Home.VILLAGE and view.village_sites.has(int(g["id"])):
			sites.append(view.village_sites[int(g["id"])])
	if sites.is_empty():
		sites = view.village_sites.values()
	sites.sort_custom(func(a, b): return homeland.angle_to(a) < homeland.angle_to(b))
	main.rig.frame(sites[0], 0.0008, old_heading, deg_to_rad(30.0))
	var anchored_ok := await _wait_for(func(): return _unanchored(view) == "", 30.0)
	_check(anchored_ok, "close up, places, scenery and terrain draw about anchors near the floating origin (%s)" % _unanchored(view))

	await _check_street(view)

	# The ground kinds depend only on the save: a second load gives the same bytes.
	await _wait_for(func(): return not GroundKind.cells().is_empty(), 30.0)
	var kinds_first := GroundKind.cells()
	var wet_first := GroundKind.wetness()
	var kinds_serial := GroundKind.serial
	main.load_slot(slot_id)
	await _wait_for(func(): return GroundKind.serial > kinds_serial and not GroundKind.cells().is_empty(), 60.0)
	_check(not kinds_first.is_empty() and GroundKind.cells() == kinds_first,
		"the ground kinds come back the same on a second load of the save")
	_check(wet_first.size() == kinds_first.size() and GroundKind.wetness() == wet_first,
		"and so does each cell's wetness for its biome")
	await _wait_for(func(): return main.state.get("locked", false) and not main.state.get("busy", true), 30.0)
	main.come_down(true)
	main.set_paused(true)

	Game.set_setting("graphics", prev_gfx)
	main.rig.frame(old_target, old_dist, old_heading, old_tilt)
	await tree.process_frame
	DirAccess.remove_absolute(Game.slot_absolute_path(slot_id))


# The homes a storm opened: the same ones season after season, each only ever further on, on the spot the whole one had.
func _check_storm_homes(places: PlacesView, gid: int, biome: int) -> void:
	var g: Dictionary = main.sim.get_groups_for_layout(PackedInt32Array([gid]))[0].group
	var plan: Dictionary = main.sim.town_plan(gid, -1)
	var towns: Array = [-1.0, 0.0, 1.0, 2.0, 3.0].map(func(season: float) -> TownDresser:
		var told := g.duplicate()
		told.storm_homes = Vector3(0.4, season, 7.0) if season >= 0.0 else Vector3.ZERO
		var town := TownDresser.new(places, told, plan, -1, biome, 100.0)
		town.chunk_of = func(_x: float, _y: float) -> Dictionary: return {}
		return town)
	var hurt: Array = towns.map(func(t: TownDresser) -> Dictionary: return t.hurt)
	_check(hurt[0].is_empty() and hurt[1].size() >= 2 and hurt[1].values().all(func(n: int) -> bool: return n == 0),
		"a storm opens some of a village's homes (%d of %d)" % [hurt[1].size(), towns[0].lived])
	var forward := true
	var drawn := 0
	for i: int in hurt[1]:
		for season in [2, 3, 4]:
			forward = forward and hurt[season].has(i) and int(hurt[season][i]) >= int(hurt[season - 1][i])
		var was: PlacesView.Item = towns[0].home(i)
		var now: PlacesView.Item = towns[1].home(i)
		forward = forward and was.at == now.at and was.scale == now.scale and SceneryAssets.whole(now.key) == was.key \
			and places._model_bounds[now.key] == places._model_bounds[was.key]
		drawn += int(now.key != was.key)
	_check(forward and hurt[4].size() == hurt[1].size() and hurt[4].values().max() == 2, "and they are put right in their own time, where they stood")
	_check(drawn > 0, "and are drawn torn (%d)" % drawn)


# Close to a village its own people are out, as they are living it (street_life.gd): every condition sets a scene
# of its own, on the land, and it holds still with time.
func _check_street(view: SocietyView) -> void:
	var street: StreetLife = view.town_activity.street
	var near := func(g: Dictionary) -> bool: return view.places.town_layouts.get(int(g["id"]), {}).has("street")
	var towns: Array = main.groups().filter(near)
	if towns.is_empty():
		_check(false, "a village is laid out to look at its streets")
		return
	var gid := int(towns[0]["id"])
	main.rig.frame(view.places.town_layouts[gid].site, 0.1 / float(main.state.params.radius_km), 0.0, deg_to_rad(28.0))
	await _wait_for(func(): return street.focus == gid and street.folk > 0, 20.0)
	_check(street.focus == gid and street.folk > 0, "close to a village its people are out in its streets (%d)" % street.folk)
	if street.focus != gid:
		return
	var told: Dictionary = main.sim.get_street_readings(PackedInt32Array([gid, 987654]))
	_check(told.size() == 1 and int(told[gid].condition) in range(5), "the core reads what they are living through, for a village that is there")
	_check(StreetLife.key_of(street.reading) == StreetLife.key_of(told[gid]), "and that is what is shown")
	var layout: Dictionary = view.places.town_layouts[gid]
	var actual: Dictionary = street.reading
	# Compare the same undamaged plan for all synthetic readings. The live village
	# can have open roofs, which only storm repairs use to choose their destinations.
	var live_town: Dictionary = street._town
	street._town = live_town.duplicate()
	street._town.hurt = {}
	var storm_crew := PackedFloat32Array()
	var scenes := {}
	for c: Array in [[0, 0], [1, 0], [2, 1], [3, 2], [3, 5], [3, 6], [4, 2], [4, 5], [4, 6], [4, 7]]:
		var r: Dictionary = (told[gid] as Dictionary).duplicate()
		r.merge({"condition": c[0], "cause": c[1], "strength": 0.6, "hungry": c[0] == 2, "dry": c[1] == 1, "harvest": false,
			"high_water": 0.6 if c == [3, 2] else 0.0}, true)
		street.reading = r
		street.set_scene(gid, layout, float(main.state.params.radius_km), true)
		var at: PackedVector3Array = main.sim.street_folk_at(street._clock)
		var sound := at.size() >= 6
		for p in at:
			sound = sound and p.is_finite() and Vector2(p.x, p.y).length() < 260.0
		_check(sound, "condition %s sets out %d people about the village" % [c, at.size()])
		_check(at == main.sim.street_folk_at(street._clock), "who stand still while time does")
		if c == [4, 5]:
			storm_crew = street._actors
		elif c == [4, 6]:
			_check(street._actors == storm_crew, "without recorded damage storm and raid crews rebuild alike")
		scenes[str(street._actors)] = true
		_check(StreetLife.words(r) != "" or c[0] == 0, "and can be asked about")
	_check(scenes.size() == 9, "nine distinct scenes with no recorded damage (%d)" % scenes.size())
	# Put the only open roof opposite the door a raid picks by lot.
	var pair := {"doors": [[Vector2.LEFT, 0.0, 0], [Vector2.RIGHT, 0.0, 1]]}
	street.reading = {"cause": StreetLife.Cause.RAID}
	var by_lot: Array = street._wreck(pair, 1, 0.4)
	var open_home := 1 - int(by_lot[0][2])
	street._town.hurt[open_home] = 0
	_check(street._wreck(pair, 1, 0.4) == by_lot, "raid repairs ignore the storm damage record")
	street.reading = {"cause": StreetLife.Cause.STORM}
	_check(street._wreck(pair, 1, 0.4) == [pair.doors[open_home]], "storm repairs go to the recorded open roof")
	street._town = live_town
	_check_storm_homes(view.places, gid, int(layout.biome))
	# A blow at a pace too fast to act out is not acted out, but want still shows.
	var fast := StreetLife.shown_at({"condition": 3, "cause": 2, "short_of_food": true, "high_water": 1.0, "harvest": true}, 10.0)
	_check(int(fast.condition) == StreetLife.Condition.LEAN and float(fast.high_water) == 0.0, "years a second show only the standing states")
	street.reading = actual
	street.set_scene(gid, layout, float(main.state.params.radius_km), true)
	# After a load the land comes in finer under them: they are stood on it again, paused or not.
	var stood := street._stood_on[0]
	street._stood_on[0] = stood + 5.0
	await _wait_for(func(): return absf(street._stood_on[0] - stood) < 1.0, 5.0)
	_check(absf(street._stood_on[0] - stood) < 1.0, "when the land under them moves they are set out on it again")
	main.rig.frame(layout.site, 0.01, 0.0, deg_to_rad(40.0))
	await _wait_for(func(): return street.focus < 0, 5.0)
	_check(street.focus < 0 and street.folk == 0, "from farther off the place goes back to its plain walkers")


# What isn't drawn about an anchor near the floating origin, or "" when everything is (and some
# places and scenery are drawn). Buffers about an anchor hold offsets of at most a few hundred km
# (under 0.1 planet radii); planet-space positions lie about 1 from the centre.
func _unanchored(view: SocietyView) -> String:
	var origin: Vector3 = main.rig.world_origin
	if origin == Vector3.ZERO:
		return "no floating origin yet"
	var drawn := {"places": 0, "scenery": 0}
	var nodes: Array = []
	for k in view.places._mmi:
		nodes.append(["places", k, view.places._mmi[k]])
	for k in view.scenery._mmi:
		nodes.append(["scenery", k, view.scenery._mmi[k]])
	for k in view.scenery._fmmi:
		nodes.append(["scenery", k, view.scenery._fmmi[k]])
	for e in nodes:
		var mmi: MultiMeshInstance3D = e[2]
		if not mmi.visible or mmi.multimesh.instance_count == 0:
			continue
		if mmi.position.distance_to(origin) > SceneryView.REANCHOR * 1.5:
			return "%s %s drawn about a point %.4f from the origin" % [e[0], e[1], mmi.position.distance_to(origin)]
		var local := mmi.multimesh.get_instance_transform(0).origin
		if local.length() > 0.1:
			return "%s %s holds planet-space positions" % [e[0], e[1]]
		drawn[e[0]] += 1
	for tile in main.region_view._tiles:
		if tile.visible and tile.position == Vector3.ZERO:
			return "a terrain tile drawn about the planet's centre"
	if drawn.places == 0 or drawn.scenery == 0:
		return "nothing drawn yet: %s" % drawn
	return ""


# Use the actual streamed vertex/index buffers as an independent reference.
func _check_terrain_anchors(terrain: RegionView) -> void:
	var probes := PackedVector3Array()
	var raw := PackedFloat32Array()
	var shore := PackedFloat32Array()
	for i in terrain._tiles.size():
		var arrays: Array = terrain._tile_entries[i].arrays
		var anchor: Vector3 = terrain._tile_entries[i].anchor
		var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
		var data: PackedFloat32Array = arrays[Mesh.ARRAY_CUSTOM0]
		var lake: PackedFloat32Array = arrays[Mesh.ARRAY_CUSTOM1]
		var indices: PackedInt32Array = terrain._tiles[i].mesh.surface_get_arrays(0)[Mesh.ARRAY_INDEX]
		for j in [0, indices.size() - 3]:
			var a := indices[j]
			var b := indices[j + 1]
			var c := indices[j + 2]
			probes.append(anchor + (verts[a] + verts[b] + verts[c]) / 3.0)
			raw.append((data[4*a+3] + data[4*b+3] + data[4*c+3]) / 3.0)
			shore.append((lake[4*a+3] + lake[4*b+3] + lake[4*c+3]) / 3.0)
	var samples: Array = main.sim.land_samples(terrain.center, terrain.radius_km, probes, RegionView.EXAGGERATION)
	var aligned: bool = not probes.is_empty() and samples[0].size() == probes.size() and samples[1].size() == probes.size()
	var sea: float = float(main.state.params.ocean_level_m)
	var in_lakes := 0
	for i in probes.size():
		# Allow for the probe's own sum in float32 planet space.
		aligned = aligned and probes[i].distance_to(samples[0][i]) < 0.0000005
		# Under a lake (kilometres from the waterline above 0) the ground must read as below the
		# sea's level, which keeps buildings and scenery out of the water; land reads as it is.
		if shore[i] > 0.0:
			in_lakes += 1
			aligned = aligned and samples[1][i] < sea
		else:
			aligned = aligned and absf(raw[i] - samples[1][i]) < 0.25
	_check(aligned, "asset anchors and shoreline elevations follow the streamed triangles (%d of %d in lakes)" % [
		in_lakes, probes.size()])
	# A point on a streamed vertex is on the ground as drawn, and the drawn ground is the model's: tiles
	# hold their vertices about an anchor, so float32 doesn't round them to the 0.4 m of planet space.
	# SimCore.ground_gaps measures both in doubles.
	var xforms := PackedFloat32Array()
	var offsets := PackedInt32Array()
	var anchors := PackedVector3Array()
	var finest := PackedByteArray()
	var at_anchor := not terrain._tiles.is_empty()
	for i in terrain._tiles.size():
		anchors.append(terrain._tile_entries[i].anchor)
		finest.append(int(terrain._tile_entries[i].level == 6))
		at_anchor = at_anchor and terrain._tiles[i].position == terrain._tile_entries[i].anchor
		var verts: PackedVector3Array = terrain._tile_entries[i].arrays[Mesh.ARRAY_VERTEX]
		var indices: PackedInt32Array = terrain._tiles[i].mesh.surface_get_arrays(0)[Mesh.ARRAY_INDEX]
		var v := verts[indices[indices.size() / 2]]
		offsets.append(xforms.size())
		xforms.append_array(PackedFloat32Array([1e-7, 0, 0, v.x, 0, 1e-7, 0, v.y, 0, 0, 1e-7, v.z, 0, 0, 0, 0]))
	var gaps: PackedFloat64Array = main.sim.ground_gaps(xforms, offsets, anchors, PackedVector3Array([Vector3.ZERO]), RegionView.EXAGGERATION)
	var on_ground := not offsets.is_empty() and gaps.size() == offsets.size() * 2
	var worst_drawn := 0.0
	var worst_diff := 0.0
	for j in range(0, gaps.size(), 2):
		# The finest tiles (about 150 km) keep their vertices to millimetres; coarser ones stand far off.
		var close_tile := finest[j / 2] == 1
		var ad := absf(gaps[j + 1])
		var df := absf(gaps[j] - gaps[j + 1])
		if is_nan(ad) or ad > worst_drawn:
			worst_drawn = ad
		if close_tile and (is_nan(df) or df > worst_diff):
			worst_diff = df
		on_ground = on_ground and ad < 0.001 and (not close_tile or df < 0.01)
	if not (at_anchor and on_ground):
		print("    terrain anchor failure: at_anchor=%s tiles=%d settled=%s worst_drawn=%s worst_l6_diff=%s" % [
			at_anchor, terrain._tiles.size(), terrain.is_settled(), worst_drawn, worst_diff])
	_check(at_anchor and on_ground, "each tile is drawn at its anchor; a point on its vertex is on the drawn ground to the millimetre, and on a finest tile on the modelled ground to the centimetre")
	var rig := CameraRig.new()
	main.add_child(rig)
	# Identical drags across the equator and both poles must carry the
	# picture with them, including the frame where geographic north reverses.
	for distance: float in [1.5, 0.35, 0.002]:
		var angle := 0.0
		for sign_y: float in [0.0, 1.0, -1.0]:
			var start := Vector3.BACK if sign_y == 0 else Vector3(0, sign_y, distance * 0.001).normalized()
			rig.frame(start, distance, 0.0)
			var right := rig.camera.global_basis.x
			rig.drag(Vector2(0.0, -10.0 if sign_y < 0 else 10.0))
			rig._apply()
			var moved := start.angle_to(rig.target)
			if sign_y == 0:
				angle = moved
			_check(angle > 0 and absf(moved - angle) < angle * 0.01 and right.dot(rig.camera.global_basis.x) > 0.999,
				"grab speed and screen direction survive a pole crossing at %s" % distance)
			var from := rig.target
			rig.drag(Vector2(10, 0))
			_check((rig.target - from).dot(right) < 0.0, "a rightward grab still moves the land right")
	rig.tilt_bias = -PI
	var d := CameraRig.MIN_DIST
	var t := rig.tilt_at(d)
	var bottom := (d - CameraRig.MIN_NEAR) * sin(t) - CameraRig.MIN_NEAR * cos(t) * tan(deg_to_rad(CameraRig.fov_at(d) * 0.5))
	_check(bottom > 0.0 and is_equal_approx(rig.tilt_at(0.001), CameraRig.MIN_TILT),
		"the closest camera keeps the foreground visible and restores free tilt farther out")
	rig._near_grade = 0.35
	var steep := rig.tilt_at(d)
	var half_height := CameraRig.MIN_NEAR * tan(deg_to_rad(CameraRig.fov_at(d) * 0.5))
	var size: Vector2 = rig.camera.get_viewport().get_visible_rect().size
	var reach := d - CameraRig.MIN_NEAR
	var along := reach * cos(steep) + half_height * sin(steep)
	var clearance := reach * sin(steep) - half_height * cos(steep)
	_check(clearance > 0.35 * Vector2(along, half_height * size.x / size.y).length(),
		"the near plane clears a 35 percent grade even at the lower corners")
	rig.free()


func _check_asset_clearance() -> void:
	var occupied := AssetClearance.new(1.0)
	occupied.add("village", AABB(Vector3(-0.3, 0.1, 0.8), Vector3.ONE))
	var straddling := AABB(Vector3(0.65, 0.9, 1.75), Vector3.ONE)
	var clear := AABB(Vector3(0.71, 0.9, 1.75), Vector3.ONE)
	_check(occupied.overlaps(straddling) and not occupied.overlaps(clear), "placement detects shared volume across spatial cells")
	var published := occupied.snapshot()
	occupied.remove("village")
	_check(not occupied.overlaps(straddling) and published.overlaps(straddling), "relayout frees the site's volume without changing the published frame")

	var mask := RiverMask.new()
	mask.setup(Vector3.UP, 6371.0, 1)
	mask.add_course(PackedVector3Array([mask.dir_of(Vector2(-8, 0)), mask.dir_of(Vector2(8, 0))]), 0.4)
	var shore := PackedVector2Array([Vector2(-1, 0.3), Vector2(1, 0.3), Vector2(1, 1.5), Vector2(-1, 1.5)])
	_check(mask.clearance(Vector2(0, 0.9)) > 0.0 and mask.covers_footprint(shore, 0.02), "a dry building centre cannot hide a footprint crossing the riverbank")
	for i in shore.size():
		shore[i].y += 0.5
	_check(not mask.covers_footprint(shore, 0.02), "the river footprint check leaves clear bank space available")


func _check_river_widths() -> void:
	# Rivers are drawn at their real width: tens of metres for a stream, hundreds for a great river.
	var stream := SocietyView.river_width_km(1.5)
	var middling := SocietyView.river_width_km(20.0)
	var great := SocietyView.river_width_km(490.0)
	_check(stream > 0.02 and stream < 0.045 and great > 0.4 and great < 0.7 and stream < middling and middling < great,
		"river width follows flow: a stream is tens of metres across, the biggest rivers hundreds")


func _check_river_meanders() -> void:
	# (the courses themselves are tested natively: sim/tests/sim/coast_test.cpp)
	var flat := PackedVector2Array()
	for i in 40:
		flat.append(Vector2(i * 1.3, 2.5 * sin(i * 0.45)))
	var mask := RiverMask.new()
	mask.setup(Vector3.UP, 6371.0, 1)
	var dirs := PackedVector3Array()
	for point in flat:
		dirs.append(mask.dir_of(point))
	mask.add_course(dirs, 0.75, 7)
	var aligned := true
	for i in range(1, flat.size() - 1):
		var sample := flat[i].lerp(flat[i + 1], 0.5)
		var hit := mask.nearest(sample)
		aligned = aligned and hit[0] < 0.0 and hit[4] == 7
	_check(aligned, "river picking and clearance follow the bends between samples")


# The journey through the ages (scripts/life): it is the simulation's own chapters, it can be
# paused, sped up and skipped, it runs on by itself once a chapter's words have been read, it can be
# saved and loaded; the first people come at the end of it.
func _the_ages(tilt: float) -> void:
	var j: LifeJourney = main.journey
	await _wait_for(func(): return j.mode == LifeJourney.DOWN, 60.0)
	await _wait_for(func(): return main.state.get("saves_done", 0) > 0 and main.has_before_life_save(), 10.0)
	_check(main.has_before_life_save(), "the world before the commit is saved")
	_check(main.in_ages() and not main.locked() and j.stage_now() == 0 and j.playing and not main.ui.visible, "the age of life begins at the world as it was made, without the instruments")
	var chapters: Array = main.state["eon"]["chapters"]
	var kinds: Array = chapters.map(func(c): return int(c["kind"]))
	_check(kinds.size() >= 6 and kinds[0] == LifePassages.WORLD and kinds[1] == LifePassages.FIRST_LIFE and kinds[-1] == LifePassages.PEOPLE,
		"its chapters are the simulation's: %s" % str(kinds))
	j.toggle_pause()
	var t := j.t
	await tree.create_timer(0.3).timeout
	_check(j.paused and j.t == t, "the flight pauses")
	j.toggle_pause()
	await tree.create_timer(0.3).timeout
	_check(j.t > t, "and continues")
	j.set_fast(true)
	t = j.t
	await tree.create_timer(0.5).timeout
	_check(j.t > t + 0.7, "faster, when asked")
	j.set_fast(false)
	_check(main.globe.film_eon >= main.state["eon"]["commit_years"] / 1e6 - 0.01, "the journey moves the age the globe shows")
	await _to_chapter(1)
	_check(j.at == 1 and j.stage_now() == 1 and float(main.state["time_years"]) == float(chapters[1]["years"]), "skipping ahead comes to rest at the first life, and the simulation stands there too")
	_check(await _wait_for(func(): return j.hud._cause.text == chapters[1]["cause"], 20.0) and j.hud._title.text == chapters[1]["title"], "which has its name and its cause")
	_check(await _wait_for(func(): return j.stage.covers(), 20.0), "it is seen from close by, in a scene that fills the picture")
	_cut_is_clean("in the close view")
	var size: Vector2i = main.get_window().size
	main.get_window().size = size + Vector2i(160, 90)
	await _wait_for(func(): return j.stage._port.size == main.get_window().size, 2.0)
	_check(j.stage._port.size == main.get_window().size and j.stage.covers(), "which goes with the window when that changes")
	main.get_window().size = size
	# Paused, it stays, for as long as the player likes. (Paused before the close views are built: on a
	# slow machine that takes longer than the film waits, and it would have gone on.)
	j.toggle_pause()
	await _close_views()
	# Time stands still in the simulation whatever is asked.
	main.set_paused(false)
	main.set_speed(100)
	main.sim.set_params({"axial_tilt_deg": tilt + 10.0})
	j._looked = LifeJourney.LOOK_S - 0.01
	await tree.create_timer(0.5).timeout
	_check(j.paused and j.mode == LifeJourney.REST and j.at == 1 and j.hud._menu.is_visible_in_tree(), "a paused chapter stays, with the way to the menu")
	_check(float(main.state["time_years"]) == float(chapters[1]["years"]) and main.state["params"]["axial_tilt_deg"] == tilt, "time stands still there, and the planet's settings are locked")
	# A line is not replaced before it has been read.
	var line: String = j.hud._cause.text
	j.hud.hush()
	j.hud.say(line)
	await _wait_for(func(): return j.hud._cause.text == line and j.hud._line_a >= 1.0, 5.0)
	_check(not j.hud.read() and LifeHud.read_time(line) >= LifeHud.LEAST_S, "a new line is not yet read (%.1f s for it)" % LifeHud.read_time(line))
	# Not paused, it goes on by itself once the words have been read and the land looked at.
	j.toggle_pause()
	j.hud._read_s = LifeHud.read_time(line)
	await tree.create_timer(0.3).timeout
	_check(j.hud._aside and j.mode == LifeJourney.REST, "read, the words step aside and the land is left to be seen")
	j._looked = LifeJourney.LOOK_S - 0.1
	_check(await _wait_for(func(): return j.mode == LifeJourney.ROUND or j.at == 2, 5.0), "and then the film goes on by itself")
	_check(not main.ui.visible and j.playing, "without the instruments coming back")
	# (A world saved while an age could still be shaped carries its changes: they are kept, through a load too.)
	var spot := _quiet_land(chapters)
	var cell: int = main.sim.cell_at(spot)
	var before: float = main.sim.cell_info(cell)["elevation_m"]
	await _to_chapter(2)
	j.toggle_pause()
	main.sim.brush(0, spot, 400.0, 900.0)
	_check(await _wait_for(func(): return int(main.state["journey"]["edits"]) > 0, 20.0), "a change from an older save is in the world")
	var raised: float = main.sim.cell_info(cell)["elevation_m"]
	var saves: int = main.state.get("saves_done", 0)
	main.save_to_slot("flow_test")
	await _wait_for(func(): return main.state.get("saves_done", 0) > saves)
	# Skipped from the middle of a close view, which ends before the chapter comes to rest.
	j.go_on()
	await _wait_for(func():
		if j.mode == LifeJourney.ROUND:
			j.t = maxf(j.t, float(j._round["leave"]))
		return j.mode == LifeJourney.DOWN and j.at == 3, 60.0)
	if float(j.passage["close"]) >= 0.0 and not UiMotion.reduced():
		j.t = float(j.passage["close"]) + 3.0
		_check(await _wait_for(func(): return j.stage.covers(), 20.0), "a close view opens on the way down, too")
		_check(await _wait_for(func(): return j.hud._cause.text != "" and j.hud._cause.text == j.stage.caption and j.hud._cause.modulate.a > 0.0, 8.0),
			"with its line on the screen before the chapter's name has come")
		_cut_is_clean("on the way down")
	await _to_chapter(3)
	_cut_is_clean("after a skip")
	_check(main.sim.cell_info(cell)["elevation_m"] > before + 100.0, "and what was changed stays changed")
	main.load_slot("flow_test")
	await _wait_for(func(): return main.state.has("journey") and j.stage_now() == 2 and j.mode == LifeJourney.REST, 60.0)
	_check(j.at == 2 and absf(main.sim.cell_info(cell)["elevation_m"] - raised) < 0.01 and int(main.state["journey"]["edits"]) > 0,
		"a save opens at its chapter, with what was in it")
	await _wait_for(func(): return j.stage.covers() or not j.stage.active(), 20.0)
	j.toggle_pause()
	main.load_slot("flow_test")
	await tree.process_frame
	await _wait_for(func(): return main.state.has("journey") and j.stage_now() == 2 and j.mode == LifeJourney.REST, 60.0)
	_check(not j.paused, "a film loaded from a pause is running")
	_cut_is_clean("when loaded again")
	# Saved changes that left no way on are taken back, and the film goes on.
	j._turned_back()
	_check(await _wait_for(func(): return int(main.state["journey"]["edits"]) == 0 and not main.state.get("busy", false), 30.0)
		and absf(main.sim.cell_info(cell)["elevation_m"] - before) < 0.01 and j.mode == LifeJourney.REST, "changes that leave no way on are put back")
	_check(await _wait_for(func(): return j.hud._cause.text == j._turned, 20.0), "and the line says so")
	j.go_on()
	await _to_chapter(3)
	# A look back asks nothing of the simulation.
	var version: int = main.state["journey"]["stage"]
	j.replay(1)
	_check(j.replaying and j.playing, "a chapter can be seen again")
	await _to_chapter(1)
	_check(j.at == 1 and main.state["journey"]["stage"] == version, "while the world stays where it stands")
	_check(await _wait_for(func(): return j.stage.covers(), 20.0), "with its close view")
	# With less motion too, a close view that is over before the chapter comes to rest is seen: as a still, first.
	var moves: bool = Game.settings.get("reduce_motion", false)
	Game.settings["reduce_motion"] = true
	j.go_on()
	_check(await _wait_for(func(): return j.at == 2 and j.mode == LifeJourney.DOWN and j._dip == 0 and j.stage.covers(), 20.0)
		and j.stage.scene.calm, "with less motion the next one's stands still before the eye")
	j.t = j._still_ends() - LifeJourney.DIP
	await _to_chapter(2)
	_check(not j.stage.covers() and j.stage.shown() == 0.0, "and then the chapter comes to rest")
	Game.settings["reduce_motion"] = moves
	j.go_on()
	await _to_chapter(3)
	j.go_on()
	await _wait_for(func(): return j.mode == LifeJourney.REST and not j.replaying and j._dip == 0, 20.0)
	_check(j.at == 3 and not j.replaying, "and the journey is taken up again")
	for i in range(4, main.state["eon"]["chapters"].size() - 1):
		# The first of them as a reader who asked for less motion goes.
		var calm: bool = Game.settings.get("reduce_motion", false)
		Game.settings["reduce_motion"] = calm or i == 4
		j.go_on()
		await _to_chapter(i)
		_check(j.at == i and j.hud._title.text == j.chapters[i]["title"], "on to %s, by its name" % j.chapters[i]["title"])
		_cut_is_clean("at chapter %d%s" % [i, ", with less motion" if UiMotion.reduced() else ""])
		Game.settings["reduce_motion"] = calm
	_check(int(j.chapter_now()["kind"]) != LifePassages.PEOPLE and not main.locked(), "every chapter has its rest, up to the last before the people")
	# The last: watched to its end, going straight to naming the first people without stopping for pre-play choices.
	j.go_on()
	await _wait_for(func(): return j.mode == LifeJourney.DOWN and j.at == main.state["eon"]["chapters"].size() - 1, 60.0)
	_check(main.locked() and not main.in_ages(), "the first people are there")
	j.t = float(j.passage["seconds"]) - 0.1
	_check(await _wait_for(func(): return j.mode == LifeJourney.REST, 10.0) and j.before_people() == false, "their land is held, with what they have on it")
	j.go_on()
	await _wait_for(func(): return main.name_dialog.is_open and main.region_view.close, 20.0)
	_check(not j.playing and main.name_dialog.is_open, "the end of the first people chapter goes straight to naming them")
	_check(await _wait_for(func(): return not main.state["eon"].has("refuge") and not main.state["eon"].has("herd") and not main.state["eon"].has("glaciation"), 10.0),
		"any open pre-play offers are declined without asking")
	_check(main.state["society"]["peoples"].size() == 1, "once, and one people")
	_check(not j.stage.active() and main.globe._early_air == 0.0, "nothing of the ages lies over the world that is handed over")
	_cut_is_clean("in Part Two")


# The planet is drawn whenever the close view does not cover it, and there is one stage at the most, which
# draws nothing when nobody looks at it.
func _cut_is_clean(when: String) -> void:
	var stage: LifeStage = main.journey.stage
	var ports := main.find_children("LifeStage*", "SubViewport", true, false)
	var pictures := main.find_children("Close*", "TextureRect", true, false).filter(func(p): return p.get_parent() == main.journey.hud)
	var idle: bool = ports.is_empty() or stage.active() or (ports[0].render_target_update_mode == SubViewport.UPDATE_DISABLED and not pictures[0].visible)
	_check(main.get_viewport().disable_3d == stage.covers() and ports.size() <= 1 and pictures.size() <= 1 and idle,
		"the planet is drawn unless a close view covers it: %s" % when)


# The close views (scripts/life/life_casting.gd): chosen from what the world is like at the place, one for each
# kind of place, and built off the main thread, the same each time.
func _close_views() -> void:
	var idle := LifeStage.new()
	idle.show_at(3.0, INF)
	idle.advance(0.1)
	idle.leave(true)
	_check(not idle.active() and not idle.covers() and idle.shown() == 0.0, "a stage nothing was asked of shows nothing")
	var here := {}
	for chapter: Dictionary in main.journey.chapters:
		if int(chapter["kind"]) in [LifePassages.WORLD, LifePassages.ROOTS]:
			continue
		here = LifeSetting.read(main, chapter)
		_check(not LifeCasting.choose(here).is_empty(), "%s has its close view: %s" % [chapter["title"], LifeCasting.choose(here)])
	_check(LifeSetting.read(main, main.journey.chapters[-1]) == here, "a place reads the same each time")
	# A place like no other in anything, changed until it is what each play asks for.
	here.merge({"volcano_km": LifeSetting.NO_WAY, "lava_km": LifeSetting.NO_WAY, "volcanic": 0.0, "coast_km": 60.0, "river_km": 100.0, "top_m": 100.0, "sea_share": 0.4, "temp_c": 22.0, "rain_mm": 1100.0, "rough_m": 1.0,
		"height_m": 200.0, "biome": 8, "dry": 0.0, "open": 0.0, "wooded": 1.0, "detail": 3}, true)
	var known := true
	var reached := true
	var scenes: Array[LifeScene] = []
	SceneryAssets.load_all()
	LifeScene.fetch()
	for family: String in LifeStage.FAMILIES:
		LifeStage.figure(family)
	for kind: int in LifeCasting.PLAYS:
		for play: Dictionary in LifeCasting.PLAYS[kind]:
			var there := here.duplicate()
			there["kind"] = kind
			for reading: String in play["when"]:
				known = known and here.has(reading)
				there[reading] = clampf(float(here.get(reading, 0.0)), float(play["when"][reading][0]), float(play["when"][reading][1]))
			var got := LifeCasting.choose(there)
			if got != {"scene": play["scene"], "make": play.get("make", "")}:
				reached = false
				print("    asked for ", play, ", got ", got)
			scenes.append(LifeCasting.scene(there))
			if scenes.size() == 1:
				scenes.append(LifeCasting.scene(there))
	_check(known and reached, "each of the %d plays is chosen by readings a place has, and there is a place for it" % (scenes.size() - 1))
	var from := Time.get_ticks_msec()
	# What builds them waits for the renderer now and then, which answers from this thread.
	var building := WorkerThreadPool.add_group_task(func(i): scenes[i].make(), scenes.size(), -1, true, "close views")
	await _wait_for(func(): return WorkerThreadPool.is_group_task_completed(building), 60.0)
	WorkerThreadPool.wait_for_group_task_completion(building)
	print("    built in %d ms" % (Time.get_ticks_msec() - from))
	var whole := true
	for s in scenes:
		var fine := not s.shots.is_empty() and float(s.shots[0]["from"]) == 0.0 and not s.words.is_empty() \
			and s.shots.all(func(p): return is_instance_valid(p["set"]) and p["set"].get_child_count() > 0)
		if not fine:
			print("    not whole: ", s.part)
		whole = whole and fine
	_check(whole, "each is built, has a set and a camera from its first second on, and says what is seen")
	_check(_laid_out(scenes[0].root) == _laid_out(scenes[1].root), "and one place is built the same twice")
	for s in scenes:
		s.shots.clear()
		s.root.free()


# Where everything in a scene stands.
func _laid_out(n: Node) -> int:
	var all := [n.get_class(), (n as Node3D).transform if n is Node3D else 0]
	if n is MultiMeshInstance3D:
		all.append((n as MultiMeshInstance3D).multimesh.buffer)
	for c in n.get_children():
		all.append(_laid_out(c))
	return hash(all)


# On through whatever lies between, as the player's key does it, to a chapter's rest.
func _to_chapter(i: int) -> void:
	var j: LifeJourney = main.journey
	await _wait_for(func():
		if j.mode == LifeJourney.REST and j._dip == 0 and j.at == i:
			return true
		j.skip()
		return false, 120.0)
	# The way down to it was laid over the land as it is drawn: the eye never comes near the ground.
	var flight: LifeFlight = j.passage["flight"]
	var low := INF
	for k in range(0, flight.samples(), 3):
		low = minf(low, flight.height_of_eye(main, k))
	low *= float(main.state["params"]["radius_km"]) * 1000.0
	_check(j.at == i and low > 40.0, "the flight to chapter %d keeps clear of the land (%.0f m at the least)" % [i, low])
	if not main.region_view.low or main.rig.dist > 0.002:
		return
	# And that is the land that is drawn there, with the valleys its rivers cut.
	await _wait_for(func(): return main.region_view.is_settled(), 30.0)
	var f := RegionView.frame_at(main.rig.target)
	var dirs := PackedVector3Array()
	for k in 24:
		var away := (f[1] as Vector3).rotated(f[0], TAU * k / 8.0) * (0.0001 * (1 + k / 8))
		dirs.append((main.rig.target + away).normalized())
	var planned := LifeFlight._land(main, dirs)
	var most := 0.0
	for k in dirs.size():
		most = maxf(most, absf((main.rig.surface_at(dirs[k]).length() - 1.0) / main.globe.exaggeration_now - planned[k]))
	most *= float(main.state["params"]["radius_km"]) * 1000.0
	_check(most < 4.0, "and it was laid over the land as it is drawn (within %.1f m)" % most)


# Land well away from every chapter's place, not high and not by the sea.
func _quiet_land(chapters: Array) -> Vector3:
	for c in range(0, int(main.state["cell_count"]), 7):
		var at: Vector3 = main.sim.cell_center(c)
		var high: float = main.sim.ground_height_m(at) - float(main.state["params"]["ocean_level_m"])
		if high > 300.0 and high < 900.0 and chapters.all(func(k): return at.angle_to(k["place"]) > 0.35):
			return at
	return Vector3.ZERO


# Land above the sea that no people know, for the checks of what the player may explore.
func _unknown_land_dir() -> Vector3:
	var best := Vector3.ZERO
	var best_angle := -1.0
	var c := 0
	while true:
		var info: Dictionary = main.sim.cell_info(c)
		if info.is_empty():
			break
		c += 23
		if not bool(info.get("land", false)) or float(info.get("elevation_m", 0.0)) < 100.0:
			continue
		var d: Vector3 = (info["direction"] as Vector3).normalized()
		if main.sim.knows_place(d):
			continue
		var angle := d.angle_to(main.state["species"]["direction"] as Vector3)
		if angle > best_angle:
			best_angle = angle
			best = d
	return best
