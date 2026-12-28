# Run with --headless --script res://tests/story_test.gd -- --story-test
# after tools/export-playtest.ps1. Always use a test directory for saves.
extends SceneTree

var game: Node
var failed := false


func _initialize() -> void:
	call_deferred("_run")


func _check(ok: bool, note: String) -> void:
	print("ok  " if ok else "FAIL  ", note)
	failed = failed or not ok


func _run() -> void:
	game = root.get_node("Game")
	game.automated = false
	var base := "user://test_saves/story_%d/" % Time.get_ticks_usec()
	game.save_dir = base
	game.settings.autosave_minutes = 0
	game.go_to_title()
	await scene_changed
	if current_scene._first.text != "Stories of the Aru":
		print("FAIL  Story files missing. Run tools/export-playtest.ps1 first.")
		quit(1)
		return
	# Reopen First Rains from the same start for the two different promises.
	var checked_bread := false
	for i in [0, 0, 1, 2, 3]:
		current_scene._first.pressed.emit()
		await process_frame
		var book = current_scene._overlay.get_child(-1)
		book._choices[i].pressed.emit()
		await scene_changed
		var main := current_scene
		var until := Time.get_ticks_msec() + 8000
		while main.get("_opening") and Time.get_ticks_msec() < until:
			await process_frame
		await create_timer(0.7).timeout
		if current_scene != main or not main.has_method("present_story") or not main.locked():
			print("FAIL  Could not load story ", i)
			quit(1)
			return
		var hud = main.ui.part2
		_check(main.state.paused and game.save_dir == base + "stories/", "paused with separate slots")
		match i:
			0:
				_check(hud._promises.is_visible_in_tree(), "choose a five-year promise")
				var bread := not checked_bread
				hud._promises._promise_cards[0 if bread else 2].get_child(1).pressed.emit()
				until = Time.get_ticks_msec() + 8000
				while main.state.society.promises.current == -1 and Time.get_ticks_msec() < until:
					await process_frame
				for season in 20:
					main.sim.next_season()
					while main.state.society.promises.elapsed <= season and Time.get_ticks_msec() < until:
						await process_frame
				if bread:
					checked_bread = true
					hud._promises.refresh(main.state.society, true)
					_check(main.state.society.promises.choices[0].kept and main.state.society.acumen == 0 and
						"No Acumen" in hud._promises._intro.text, "Bread kept without a rescue earns no Acumen")
					main.quit_to_title()
					await scene_changed
					continue
				_check(main.state.society.acumen == 2, "keeping Many fires earns a birth")
				hud.toggle_acumen()
				await process_frame
				var panel = hud._acumen
				_check(panel.is_visible_in_tree() and panel.pick(main.groups().back().direction), "pick a birthplace on the map")
				panel._show_list(true)
				var listed: Array = panel._list.get_children().filter(func(c): return c is Button and not c.is_queued_for_deletion())
				_check(listed.size() == panel.NAMES.size() + 1, "all Acumen actions are available to inspect")
				for action in range(5, 10):
					panel.select_choice(action)
					panel._find.pressed.emit()
					_check(not panel.map_points.is_empty() and main.state.society.acumen == 2, "browse %s without spending" % panel.NAMES[action])
				panel.select_choice(1)
				_check(panel.map_points.size() > 1 and panel.map_points.front().chosen, "teaching routes start at the selected community")
				_check(not panel._spend.disabled, "can afford a river engineer")
				panel._spend.pressed.emit()
				until = Time.get_ticks_msec() + 3000
				while main.state.society.lives.is_empty() and Time.get_ticks_msec() < until:
					await process_frame
				_check(main.state.society.acumen == 0 and main.state.society.lives.size() == 1 and
					main.state.society.lives[0].calling == 1, "a single birth spends the reward")
				var before: float = main.state.society.mana
				var last: int = main.state.society.last_weather
				main.aim_weather(7, main.groups().front().direction)
				until = Time.get_ticks_msec() + 3000
				while not main.forecast_ready(main.state.preview) and Time.get_ticks_msec() < until:
					await process_frame
				_check(main.forecast_ready(main.state.preview), "pin a sea mist forecast")
				var price := float(main.state.preview.get("cost", 0.0))   # its base is 6; it grows with the people it touches
				main.cast_pinned_weather()
				until = Time.get_ticks_msec() + 3000
				while main.state.society.last_weather == last and Time.get_ticks_msec() < until:
					await process_frame
				var traces: Array = main.sim.get_weather_traces()
				_check(not traces.is_empty() and traces.back().tool == 3 and price >= 6.0 and is_equal_approx(main.state.society.mana, before - price), "the cast debits Mana and enters weather history")
				main.save_to_slot("Night")
				until = Time.get_ticks_msec() + 3000
				while main.state.saves_done == 0 and Time.get_ticks_msec() < until:
					await process_frame
				_check(game.list_slots().size() == 1, "saved within the story")
			1: _check(hud._flame._outlook.is_visible_in_tree(), "compare both futures")
			2: _check(hud._bowl.is_visible_in_tree() and not hud._bowl._gift.is_empty(), "follow the gift")
			3: _check(main.forecast_ready(main.state.preview), "turn the wind over Lilada")
		main.quit_to_title()
		await scene_changed
		_check(game.save_dir == base and game.list_slots().is_empty(), "story saves stay out of the sandbox")
	current_scene._first.pressed.emit()
	current_scene._overlay.get_child(-1).resume.emit()
	await process_frame
	var load_panel = current_scene._overlay.get_child(-1)
	_check(game.list_slots().size() == 1 and game.list_slots().front().slot == "night", "find a story after returning")
	load_panel.slot_chosen.emit("night")
	await scene_changed
	await create_timer(1).timeout
	_check(current_scene.locked() and current_scene.slot_name == "Night", "resume the story from its own slot")
	_check(current_scene.state.society.lives.size() == 1, "the story remembers the child")
	current_scene.quit_to_title()
	await scene_changed
	game.start_story("promise", PackedByteArray([1, 2, 3]))
	await scene_changed
	await scene_changed
	_check(game.save_dir == base and current_scene._overlay.visible, "failed loads return to the book safely")
	if not failed:
		print("PASS")
	quit(1 if failed else 0)
