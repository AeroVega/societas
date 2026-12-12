# Integration check for the two generation openings produced by first_rains.gd.
# Launch with --headless --quit-after 1800 --script res://tests/generation_test.gd
# followed by -- --check-audio --open=<path to Fire.soc> --look-cell=19378 --flame
extends SceneTree

var main: Node
var failed := false


func _initialize() -> void:
	call_deferred("_run")


func _check(ok: bool, note: String) -> void:
	print("ok  " if ok else "FAIL  ", note)
	failed = failed or not ok


func _run() -> void:
	var game := root.get_node("Game")
	var path := ""
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--open="):
			path = arg.trim_prefix("--open=")
	if not path.ends_with("Fire.soc") or not game.soundscape or not FileAccess.file_exists(path):
		print("Provide --check-audio --open=<path to Fire.soc> --look-cell=19378 --flame")
		quit(1)
		return
	game.start_new(game.default_config())
	await scene_changed
	main = current_scene
	var panel = main.ui.part2._flame
	var until := Time.get_ticks_msec() + 15000
	while not panel._outlook.is_visible_in_tree() and Time.get_ticks_msec() < until:
		await process_frame
	_check(panel._outlook.is_visible_in_tree(), "the opening shows two futures")
	if panel._result.size() == 2:
		var old: PackedByteArray = main.sim.save_bytes()
		# Live saves include a frame tick that increments even while paused.
		# Check byte stability on a stopped runner and the actual watch on the live one.
		var isolated: RefCounted = ClassDB.instantiate("SimCore")
		isolated.load_bytes(old)
		isolated.run_ticks_now(0)
		var snapshot: PackedByteArray = isolated.save_bytes()
		var watch: Dictionary = main.state.society.flame.duplicate()
		var mana: float = main.state.society.mana
		var paths := SimCore.flame_futures(snapshot, panel.selected)
		_check(paths == panel._result, "worker and synchronous forecasts agree")
		_check(snapshot == isolated.save_bytes(), "forecast leaves the stopped world byte-identical")
		await process_frame
		_check(watch == main.state.society.flame and mana == main.state.society.mana,
			"live watch and mana are unchanged")
		_check(paths[0].fed == paths[1].fed and paths[0].place != paths[1].place,
			"the same number of fed seasons hides a different cost")
		_check(paths[0].has("new_site") and not paths[1].has("new_site"), "a possible new home depends on the choice")
		_check(panel._trial.is_visible_in_tree() and panel._best == 6, "a seven-season goal beats either path")
		for row in paths:
			_check(row.timeline.filter(func(mark): return mark.fed).size() == row.fed,
				"timeline matches the seasonal count")
		var lean: int = paths[0].timeline.find_custom(func(mark): return not mark.fed)
		_check(lean >= 0 and panel._calendar._buttons.size() == 16, "both timelines are available")
		var destination: int = panel.selected
		panel._calendar._buttons[lean].pressed.emit()
		await process_frame
		_check(main.region_view.target.angle_to(paths[0].timeline[lean].site) < 0.00001
			and main.state.society.flame == watch and main.state.society.mana == mana,
			"visiting a lean season changes only the camera")
		_check(panel.selected == destination and panel.map_points().any(func(p): return p.name.contains("% forecast")),
			"the map shows the predicted ration without changing the handoff")
		_check(paths[0].timeline[paths[0].new_season - 1].camp, "the coastal marker and calendar agree")
		panel._trial.pressed.emit()
		await create_timer(0.4).timeout
		_check(main.state.society.flame.forecast == 6 and panel._fire.progress == 0, "the challenge leaves time paused for a choice")
		var bearer: int = panel.selected
		panel._action.pressed.emit()
		await create_timer(0.6).timeout
		_check(main.state.society.flame.bearer == bearer and main.state.society.flame.wait == 4, "the new home holds the fire")
		_check(game.soundscape._last.bearer == bearer, "the mix follows the handoff")
		for i in 8:
			main.sim.next_season()
		await create_timer(0.6).timeout
		_check(main.state.society.flame.fed == 11 + paths[1].fed and main.state.society.flame.branches == paths[1].branches,
			"the simulated future agrees with eight actual seasons")
		_check(panel._fire.score == 6 and panel._fire.outcome >= 0, "matching a forecast leaves a record")
		for i in 8:
			_check(bool(panel._fire.meals & (1 << i)) == paths[1].timeline[i].fed, "season %d matches its prediction" % (i + 1))
		# Return to the fork. This time use the other forecast to target
		# rain, keeping the fire at home instead of passing it.
		main.sim.load_bytes(old)
		main._forget_planet()
		await create_timer(0.7).timeout
		main.ui.part2.preview_handoff()
		until = Time.get_ticks_msec() + 8000
		while not panel._outlook.is_visible_in_tree() and Time.get_ticks_msec() < until:
			await process_frame
		var hungry: int = paths[1].timeline.find_custom(func(mark): return not mark.fed)
		panel._calendar._buttons[8 + hungry].pressed.emit()
		panel._trial.pressed.emit()
		await create_timer(0.4).timeout
		_check(panel._calendar.is_visible_in_tree() and not panel._trial.visible
			and panel._rain_site.is_equal_approx(paths[1].timeline[hungry].site),
			"accepting the challenge keeps the chosen place and both forecasts")
		panel._rain.pressed.emit()
		until = Time.get_ticks_msec() + 4000
		while not main.forecast_ready(main.state.preview) and Time.get_ticks_msec() < until:
			await process_frame
		_check(main.weather_target.angle_to(paths[1].timeline[hungry].site) < 0.00001
			and main.state.society.mana == mana, "aim over the forecast home without paying")
		main.cast_pinned_weather()
		await create_timer(0.45).timeout
		_check(main.state.society.mana < mana and main.ui.part2._weather.is_visible_in_tree(),
			"the live cast opens its history")
		for i in 7:
			main.sim.next_season()
		await create_timer(0.6).timeout
		main.sim.load_bytes(main.sim.save_bytes())
		main._forget_planet()
		await create_timer(0.65).timeout
		_check(main.state.society.flame.progress == 7, "the last choice survives a save")
		main.sim.flame_year()
		await create_timer(0.7).timeout
		_check(panel.is_visible_in_tree() and panel._fire.score == 8 and panel._fire.progress == 8
			and panel._fire.expected_camp and not panel._fire.camp and panel._fire.outcome >= 0,
			"rain beats both futures and the verdict remembers the missing camp")
		_check(panel.map_points().back().direction.is_equal_approx(paths[0].new_site)
			and panel.map_points().back().name.contains("Lilada"), "the lost coast stays on the map")
	main.sim.load_bytes(FileAccess.get_file_as_bytes(path.get_base_dir().path_join("Bowl.soc")))
	main._forget_planet()
	until = Time.get_ticks_msec() + 8000
	while main.state.get("society", {}).get("bowl", {}).is_empty() and Time.get_ticks_msec() < until:
		await process_frame
	main.ui.part2.toggle_bowl()
	var bowl = main.ui.part2._bowl
	_check(bowl.is_visible_in_tree() and not bowl._gift.is_empty(), "recall the first journey after loading")
	if not bowl._gift.is_empty():
		bowl.select_home(bowl._legacy.from)
		bowl._follow.pressed.emit()
		panel._action.pressed.emit()
		await create_timer(0.6).timeout
		_check(main.state.society.flame.bearer == 3 and main.state.society.bowl.gifts == 1,
			"a new generation can start at the sender without erasing the first delivery")
	if failed:
		game.soundscape.stop_all()
		await create_timer(0.2).timeout
		quit(1)
	else:
		print("PASS")
		game.quit_game()
