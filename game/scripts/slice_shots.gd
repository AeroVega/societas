# Whole-game UI captures (--slice-shots=<dir> --save=<path> --stage=<name> [--window=1920x1080]).
#   --stage=before   the old Chronicles interface over the slice's town and route
#   --stage=journey  the stage 1 journey played through the shell with real
#                    clicks on its buttons: a town, its route, the cargo, the
#                    partner and back, a paid change, the jump it earns, the
#                    report and a visit; each step captured and checked
extends "res://scripts/land_shots.gd"

var town := 88
var partner := 96
var _failed := 0


func run_slice(main_node: Node, out: String, save: String, stage: String) -> void:
	main = main_node
	tree = main.get_tree()
	dir = out
	DirAccess.make_dir_recursive_absolute(dir)
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--window="):   # a window of this size, whatever the player's settings say
			var wh := a.trim_prefix("--window=").split("x")
			DisplayServer.window_set_mode(DisplayServer.WINDOW_MODE_WINDOWED)
			DisplayServer.window_set_size(Vector2i(int(wh[0]), int(wh[1])))
	main.sim.load_bytes(FileAccess.get_file_as_bytes(save))
	main.set_paused(true)
	main._forget_planet()
	if not await _wait_for(func(): return not main.state.get("busy", true) and main.state.get("planet_serial", -1) == main.sim.planet_requested() and main.state.get("locked", false)):
		print("slice shots: cannot read ", save)
		return
	if main.play_mode() != main.MODE_CHRONICLES:
		main.sim.choose_mode(main.MODE_CHRONICLES)
	await _wait_for(func(): return main.play_mode() == main.MODE_CHRONICLES, 10.0)
	if main.name_dialog.is_open:
		main.name_dialog.hide()
		main.name_dialog.is_open = false
	await call("_" + stage)


func _before() -> void:
	var g: Dictionary = main.sim.get_group(town)
	main.rig.frame(g.direction, 0.03, main.rig.heading)
	await tree.create_timer(4.0).timeout
	main.ui.part2.pin_people(int(g.people))
	await _shot("before_town", 30)
	main.ui.part2.pin_people(-1)
	main.ui.part2.pin_route(Vector2(900, 500), {"pair_a": town, "pair_b": partner})
	await _shot("before_route", 30)
	main.ui.part2.open_resources(g.direction)
	await _shot("before_resources", 30)


func _check(ok: bool, what: String) -> void:
	print("  ok    " if ok else "  FAIL  ", what)
	if not ok:
		_failed += 1
		await _shot("failed_%d" % _failed, 2)
		print("slice journey: stopped at the first failure")
		tree.quit(1)
		await tree.create_timer(60.0).timeout


# A real press and release on the button of the workspace whose words start with `words`.
func _press(words: String) -> bool:
	for b in GameShell._buttons(main.ui.shell._workspace):
		var said: String = b.text if b.text != "" else b.accessibility_name
		if said.trim_prefix("‹  ").begins_with(words) and b.is_visible_in_tree():
			if b.disabled:
				print("  (disabled: %s)" % said)
				return false
			if main.ui.shell._scroll.is_ancestor_of(b):
				main.ui.shell._scroll.ensure_control_visible(b)
			await tree.process_frame
			await tree.process_frame
			await _click(b.get_global_rect().get_center())
			return true
	print("  (no button: %s)" % words)
	return false


func _click(at: Vector2) -> void:
	at = main.get_viewport().get_final_transform() * at
	var move := InputEventMouseMotion.new()
	move.position = at
	move.global_position = at
	Input.parse_input_event(move)
	for down in [true, false]:
		var e := InputEventMouseButton.new()
		e.button_index = MOUSE_BUTTON_LEFT
		e.pressed = down
		e.position = at
		e.global_position = at
		Input.parse_input_event(e)
		await tree.process_frame
		await tree.process_frame


# Presses whatever key the action is bound to.
func _key(action: String) -> void:
	for down in [true, false]:
		var e: InputEventKey = InputMap.action_get_events(action)[0].duplicate()
		e.pressed = down
		Input.parse_input_event(e)
		await tree.process_frame


func _still() -> void:
	await _wait_for(func(): return not main.rig.flying(), 6.0)
	await tree.create_timer(1.2).timeout


func _journey() -> void:
	var shell: GameShell = main.ui.shell
	var g: Dictionary = main.sim.get_group(town)
	await _wait_for(func(): return shell.active, 5.0)
	await _check(shell.active and shell.showing() == "", "Chronicles opens on the map, with the shell's bar and no panel")
	main.rig.frame(g.direction, 0.03, main.rig.heading)
	await tree.create_timer(4.0).timeout
	await _shot("01_map", 10)
	# Routes picked straight from the map: a click opens the one the tip names.
	var named := 0
	var opened := 0
	for i in 60:
		var spot := Vector2(300 + (i % 12) * 80, 380 + (i / 12) * 70) * main.get_viewport().get_visible_rect().size / Vector2(1920, 1080)
		var tip: Dictionary = main.society_view.hover_info(spot)
		if not tip.has("pair_a"):
			continue
		named += 1
		await _click(spot)
		opened += int(shell.showing() == "route" and shell._title.text == tip["title"])
		await _shot("00_route_%d" % named, 2)
		shell.close()
		main.rig.frame(g.direction, 0.03, main.rig.heading)
		await _still()
		if named == 4:
			break
	await _check(named > 0 and opened == named, "a click on a route opens the one its tip names (%d of %d)" % [opened, named])
	# 1. The town, clicked on the map.
	var at: Vector2 = main.rig.screen_point(shell.site_of(g))
	await _click(at)
	await _check(shell.showing() == "place" and shell._title.text == "Hilim", "a click on the town opens its page (%s)" % shell._title.text)
	await _shot("02_town", 30)
	shell._scroll.scroll_vertical = 100000
	await _shot("03_town_actions", 10)
	# 2. Its route, the cargo, the partner.
	var home := shell.pose()
	await _check(await _press("Hadi"), "its page lists Hadi, who sells it timber")
	await _still()
	await _check(shell.showing() == "route", "and leads to the route")
	await _shot("04_route", 10)
	var over := shell.pose()
	await _check(await _press("Follow the cargo"), "the cargo can be followed")
	await _wait_for(func(): return main.ui.part2._route._follow_i >= 3, 10.0)
	await _shot("05_follow", 4)
	await _wait_for(func(): return not main.ui.part2._route.following, 30.0)
	await tree.create_timer(0.4).timeout
	await _check(await _press("Return to your view"), "at the far end the player can go back to where they were looking")
	await _still()
	await _check((shell.pose().at as Vector3).angle_to(over.at) < 1e-4, "and the view is put back")
	await _check(await _press("Visit Hadi"), "the partner can be visited")
	await _still()
	await _check(shell.showing() == "place" and shell._title.text == "Hadi", "which opens its page")
	await _shot("06_partner", 10)
	await _check(await _press("Hilim and Hadi"), "Back names the route it goes to")
	await _still()
	await _check(shell.showing() == "route" and (shell.pose().at as Vector3).angle_to(over.at) < 1e-4, "and returns to it and to its view")
	await _key("cancel")
	await _still()
	await _check(shell.showing() == "place" and (shell.pose().at as Vector3).angle_to(home.at) < 1e-4 and not main.pause_menu.is_open,
		"Esc steps back to the town, not to the menu")
	# 3. A change, priced, then made.
	var mana := float(main.state.society.mana)
	await _check(await _press("Enrich the soil"), "its page offers richer soil")
	await _shot("07_plan", 30)
	await _check(float(main.state.society.mana) == mana and int(main.state.society.resource_edits) == 0, "reading the plan spends nothing")
	await _check(await _press("Spend 10 Mana"), "the button says what it costs")
	await _wait_for(func(): return shell.showing() == "generations", 6.0)
	await _check(shell.showing() == "generations" and absf(mana - 10.0 - float(main.state.society.mana)) < 0.01, "10 Mana spent, and its watch is shown")
	await _shot("08_watch", 30)
	await _check(shell._back.text.ends_with("Hilim"), "Back goes to the town, not to the spent plan")
	await _check(await _press("Let time run"), "time can run until it shows")
	for i in 40:
		await _wait_for(func(): return main.state.get("paused", false), 10.0)
		if int(main.state.society.watches[0].state) != 0:
			break
		await tree.create_timer(0.3).timeout
		await _press("Let time run")
	await tree.create_timer(0.8).timeout
	await _check(int(main.state.society.watches[0].state) == 1 and main.state.paused, "it holds, and time stops there: %s" % main.state.society.watches[0].outcome)
	await _shot("09_held", 20)
	# 4. The generation, and what came of it.
	await _check(await _press("Let 30 years pass"), "the jump is offered where the player already is")
	await _wait_for(func(): return main.jumping(), 5.0)
	await _shot("10_passing", 2)
	await _wait_for(func(): return shell.showing() == "report", 60.0)
	await tree.create_timer(0.8).timeout
	await _check(shell.showing() == "report" and main.state.paused, "the report opens when the years have passed")
	await _shot("11_report", 20)
	shell._scroll.scroll_vertical = 100000
	await _shot("12_report_rest", 10)
	var last := ""
	for b in GameShell._buttons(shell._page):
		if b.text.begins_with("Visit"):
			last = b.text
	await _check(last != "" and await _press(last), "a consequence can be visited (%s)" % last)
	await _still()
	await _check(shell.showing() == "place", "which opens the place")
	await _shot("13_consequence", 20)
	await _check(await _press("What changed"), "Back returns to the report")
	await _still()
	await _check(shell.showing() == "report", "still there")
	# The older panels, and leaving.
	main.toggle_history()
	await tree.create_timer(0.5).timeout
	await _check(not shell._workspace.visible, "the Record takes the workspace's place")
	await _shot("14_record", 10)
	await _key("cancel")
	await tree.create_timer(0.5).timeout
	await _check(shell._workspace.visible and shell.showing() == "report", "and gives it back")
	shell.show_powers(true)
	await _shot("15_powers", 20)
	shell.show_powers(false)
	main.profile = {}
	main.profiling = true
	for i in 300:
		await tree.process_frame
	main.profiling = false
	for k in ["shell_frame", "hud_part2"]:
		if main.profile.has(k):
			print("  %s: %.2f ms a frame, %.2f at most" % [k, main.profile[k][0] / 300.0, main.profile[k][1]])
	print("slice journey: %d failed" % _failed)
