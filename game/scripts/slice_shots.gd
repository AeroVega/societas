# Whole-game UI captures (--slice-shots=<dir> --save=<path> --stage=<name> [--window=1920x1080] [--sandbox]).
#   --stage=journey        Chronicles played through the shell with real clicks on
#                          its buttons: a town, its route, the cargo, the partner
#                          and back, a paid change, the jump it earns, the report
#                          and a visit; each step captured and checked
#   --stage=building       worldbuilding played with real clicks: a control moved, the
#                          land read, the lock list, a start chosen, and back
#   --stage=sandbox        with --sandbox: land clicked and changed three rings wide,
#                          a village's stores changed, a people and the way back
#   --stage=worldbuilding  every screen before the age of life (no save is read)
#   --stage=panels         every page of the workspace, one after another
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
	if stage in ["worldbuilding", "building"]:
		await call("_" + stage)
		return
	main.sim.load_bytes(FileAccess.get_file_as_bytes(save))
	main.set_paused(true)
	main._forget_planet()
	if not await _wait_for(func(): return not main.state.get("busy", true) and main.state.get("planet_serial", -1) == main.sim.planet_requested() and main.state.get("locked", false)):
		print("slice shots: cannot read ", save)
		return
	var mode: int = main.MODE_SANDBOX if OS.get_cmdline_user_args().has("--sandbox") else main.MODE_CHRONICLES
	if main.play_mode() != mode:
		main.sim.choose_mode(mode)
	await _wait_for(func(): return main.play_mode() == mode, 10.0)
	if main.name_dialog.is_open:
		main.name_dialog.hide()
		main.name_dialog.is_open = false
	await call("_" + stage)


# Part One, on the default world: no save is read.
func _worldbuilding() -> void:
	main.set_paused(true)
	for i in 5:
		main.ui._show_section(i)
		await _shot("p1_section_%d" % i, 10)
	main._select_at(main.get_viewport().get_visible_rect().size * 0.5)
	await tree.create_timer(1.0).timeout
	await _shot("p1_inspector", 10)
	main.cancel(false)
	main.ui.toggle_minimaps()
	main.set_overlay(1)
	await _shot("p1_layers", 20)
	main.ui.toggle_minimaps()
	await _shot("p1_overlay", 10)
	main.set_overlay(0)
	main.commit_panel.open()
	await tree.create_timer(1.0).timeout
	await _shot("p1_commit", 10)
	main.commit_panel._choose_start()
	await _wait_for(func(): return not main.start_picker._busy, 30.0)
	await tree.create_timer(1.5).timeout
	await _shot("p1_picker", 10)
	main.start_picker.close()
	main.pause_menu.open()
	await tree.create_timer(0.6).timeout
	await _shot("menu_pause", 5)
	main.pause_menu._show_options()
	await tree.create_timer(0.6).timeout
	await _shot("menu_options", 5)
	main.pause_menu._show_save()
	await tree.create_timer(0.6).timeout
	await _shot("menu_save", 5)
	main.pause_menu._show_load()
	await tree.create_timer(0.6).timeout
	await _shot("menu_load", 5)
	main.pause_menu.close()
	await tree.create_timer(0.6).timeout
	main.ui.toggle_help()
	await tree.create_timer(0.6).timeout
	await _shot("menu_help", 5)
	main.ui.toggle_help()


# Sandbox or Chronicles: every page in turn.
func _panels() -> void:
	var hud: Part2Hud = main.ui.part2
	var shell: GameShell = main.ui.shell
	var g: Dictionary = main.sim.get_group(town)
	main.rig.frame(g.direction, 0.03, main.rig.heading)
	await tree.create_timer(3.0).timeout
	shell.open("world", {})
	await _shot("s_world", 20)
	shell._scroll.scroll_vertical = 100000
	await _shot("s_world_foot", 10)
	shell.open_people(int(g.people))
	await _shot("s_people", 20)
	shell._scroll.scroll_vertical = 100000
	await _shot("s_people_foot", 10)
	for item in [["promises", hud.toggle_promises], ["flame", hud.toggle_flame], ["acumen", hud.toggle_acumen], ["trends", hud.toggle_trends],
			["powers", func(): shell.show_powers(true)], ["record", main.toggle_history], ["voices", main.toggle_chronicles]]:
		item[1].call()
		await tree.create_timer(0.8).timeout
		await _shot("s_" + item[0], 5)
		if item[0] == "acumen":
			hud._acumen._show_list(true)
			await _shot("s_acumen_list", 5)
			hud._acumen._show_list(false)
		hud.close_readings()
	shell.open("generations", {}, "new")
	await _shot("s_generations", 10)
	shell.select_land((g.direction as Vector3).rotated(Vector3.UP, 0.004))
	await _shot("s_land", 20)
	shell.open("land", {"group": town, "direction": g.direction}, "new")
	await _shot("s_land_town", 20)
	shell._scroll.scroll_vertical = 100000
	await _shot("s_land_town_foot", 10)
	shell.open("place", {"group": town}, "new")
	await _shot("s_place", 20)
	main.set_tool(0)
	main.set_tool_target(g.direction)
	await tree.create_timer(1.5).timeout
	await _shot("s_rain", 5)
	main.aim_weather(0, g.direction)
	await tree.create_timer(2.5).timeout
	await _shot("s_rain_held", 5)
	main.set_tool(main.SHAPE_TOOL)
	main.set_tool_target(g.direction)
	await tree.create_timer(1.0).timeout
	await _shot("s_shape", 5)
	main.set_tool(-1)
	main.ui.layers.toggle()
	main.set_overlay(Globe.SOCIETY)
	await _shot("s_layers", 40)
	main.ui.layers.toggle()
	await _shot("s_layer_key", 20)
	main.set_overlay(0)
	main.toggle_ledger()
	await tree.create_timer(1.5).timeout
	await _shot("s_ledger", 5)
	main.toggle_ledger()
	main.name_dialog.open()
	await tree.create_timer(0.6).timeout
	await _shot("s_naming", 5)
	main.name_dialog._confirm()
	await _shot("s_mode", 5)
	main.name_dialog._pick_mode(main.MODE_CHRONICLES)
	await _shot("s_mode_chosen", 5)
	main.name_dialog._close()


func _check(ok: bool, what: String) -> void:
	print("  ok    " if ok else "  FAIL  ", what)
	if not ok:
		_failed += 1
		await _shot("failed_%d" % _failed, 2)
		print("slice journey: stopped at the first failure")
		tree.quit(1)
		await tree.create_timer(60.0).timeout


# A real press and release on the button whose words start with `words`, in the workspace unless told otherwise.
func _press(words: String, from: Node = null) -> bool:
	for b in GameShell._buttons(from if from else main.ui.shell._workspace):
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
	await _wait_for(func(): return shell.showing() == "world", 5.0)
	await _check(shell.active and shell.showing() == "world", "Chronicles opens on the world at a glance")
	await _shot("00_world", 20)
	shell.close()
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
	# A longer tool takes its turn on the same trail.
	await _check(await _press("Record", shell._bar), "the bar opens the Record")
	await tree.create_timer(0.5).timeout
	await _check(shell.panel_open("record"), "in the workspace")
	await _shot("14_record", 10)
	await _key("cancel")
	await tree.create_timer(0.5).timeout
	await _check(shell.showing() == "report", "and Esc goes back to the report")
	await _check(await _press("Powers", shell._bar), "the bar opens the powers")
	await _shot("15_powers", 20)
	mana = float(main.state.society.mana)
	await _check(await _press("Rain"), "a power can be chosen")
	await _still()
	await _click(main.rig.screen_point(shell.site_of(main.sim.get_group(town))) if main.rig.screen_point(shell.site_of(main.sim.get_group(town))).x < shell.size.x - 460 else shell.size * Vector2(0.35, 0.5))
	await _still()
	await _shot("16_rain", 10)
	await _check(shell.panel_open("power") and main.ui.part2._preview_box.get_child_count() > 0, "a click on the map shows what the rain would do")
	await _check(float(main.state.society.mana) == mana, "and spends nothing yet")
	for i in 3:   # the held place, the power, then the list of them
		if main.weather_tool >= 0:
			await _key("cancel")
	await tree.create_timer(0.5).timeout
	await _check(main.weather_tool < 0 and not main.pause_menu.is_open, "Esc puts the power away")
	main.profile = {}
	main.profiling = true
	for i in 300:
		await tree.process_frame
	main.profiling = false
	for k in ["shell_frame", "hud_part2"]:
		if main.profile.has(k):
			print("  %s: %.2f ms a frame, %.2f at most" % [k, main.profile[k][0] / 300.0, main.profile[k][1]])
	print("slice journey: %d failed" % _failed)


# Before the age of life, by clicks alone.
func _building() -> void:
	var shell: GameShell = main.ui.shell
	main.set_paused(true)
	await _wait_for(func(): return shell.showing() == "build", 20.0)
	await _check(shell.showing() == "build", "a new planet opens on shaping it")
	await tree.create_timer(1.0).timeout
	for i in main.ui.SECTIONS.size():
		await _check(await _press(main.ui.SECTIONS[i][1], shell._tabs) and shell.about()["section"] == i, "the %s tab opens its controls" % main.ui.SECTIONS[i][1])
	await _click(shell.size * Vector2(0.35, 0.5))
	await tree.create_timer(0.8).timeout
	await _check(shell.showing() in ["cell", "build"], "a click on the globe is taken (%s)" % shell.showing())
	main.set_tool(-1)
	await _press(main.ui.SECTIONS[0][1], shell._tabs)
	await tree.create_timer(0.5).timeout
	await _click(shell.size * Vector2(0.35, 0.5))
	await tree.create_timer(0.8).timeout
	await _check(shell.showing() == "cell", "with no tool in hand it reads the land there")
	await _check(await _press("Shape the planet"), "and Back names where it goes")
	await _check(shell.showing() == "build", "back to shaping")
	await _check(await _press("Begin the age of life", shell._bar), "the bar's main button opens the lock list")
	await tree.create_timer(1.0).timeout
	await _check(main.commit_panel.visible and not shell._workspace.visible, "which stands alone")
	if main.commit_panel._begin.disabled:
		print("  (this world is not ready to begin: %s)" % main.commit_panel.preview.get("reason", ""))
		await _check(await _press("Keep building", main.commit_panel), "Keep building closes it")
	else:
		await _check(await _press("Choose where they begin", main.commit_panel), "and leads to choosing a start")
		await _wait_for(func(): return not main.start_picker._busy, 30.0)
		await tree.create_timer(1.0).timeout
		await _check(main.start_picker.visible and not main.start_picker.reading.is_empty(), "with one read already")
		await _check(await _press("Back", main.start_picker), "Back is offered")
		await tree.create_timer(0.8).timeout
		if main.commit_panel.is_visible_in_tree():
			await _press("Keep building", main.commit_panel)
	await tree.create_timer(0.8).timeout
	await _check(shell._workspace.visible and shell.showing() == "build" and not main.state.locked, "and the planet is there to shape, nothing locked")
	print("slice journey: %d failed" % _failed)


# Sandbox, by clicks alone.
func _sandbox() -> void:
	var shell: GameShell = main.ui.shell
	var g: Dictionary = main.sim.get_group(town)
	await _wait_for(func(): return shell.showing() == "world", 8.0)
	await _check(shell.showing() == "world" and main.free_play(), "Sandbox opens on the world at a glance")
	await _check(shell._mode.is_visible_in_tree() and shell._mode.text == "Sandbox" and not (shell._mana.get_parent() as Control).visible, "the bar says Sandbox, and counts no Mana")
	main.rig.frame(g.direction, 0.03, main.rig.heading)
	await tree.create_timer(3.0).timeout
	# Open land: the first spot clear of towns and routes.
	var opened := false
	for i in 20:
		await _click(shell.size * Vector2(0.2 + 0.06 * (i % 5), 0.35 + 0.1 * (i / 5)))
		await tree.create_timer(0.3).timeout
		if shell.showing() == "land":
			opened = true
			break
	await _check(opened, "a click on open land reads it")
	await _check(await _press("3 rings"), "a change can reach three rings")
	await tree.create_timer(1.2).timeout
	await _shot("b1_land", 10)
	var edits := int(main.state.society.resource_edits)
	var done := false
	for words in ["Plant", "Grow", "Raise", "Enrich", "Clear", "Add"]:
		if await _press(words):
			done = true
			break
	await _check(done and shell.showing() == "plan", "a change opens its plan")
	await _shot("b2_plan", 20)
	var feet: Array = shell._foot_row.get_children().filter(func(b): return b.theme_type_variation == "PrimaryButton")
	await _check(feet.size() == 1 and not feet[0].text.contains("Mana"), "one button makes it, with no price (%s)" % (feet[0].text if feet.size() else ""))
	await _press(feet[0].text)
	await _wait_for(func(): return int(main.state.society.resource_edits) > edits, 5.0)
	await _check(int(main.state.society.resource_edits) > edits, "the land is changed")
	await tree.create_timer(1.2).timeout
	await _check(shell.showing() == "land", "and its page is there for the next change")
	await _shot("b3_changed", 10)
	await _click(main.rig.screen_point(shell.site_of(g)))
	await _check(shell.showing() == "place", "a click on the town opens it")
	await _shot("b4_town", 10)
	await _check(await _press("The world"), "Back names the world")
	await _check(shell.showing() == "world", "and leads home")
	await _key("cancel")
	await tree.create_timer(0.6).timeout
	await _check(main.pause_menu.is_open, "from there Esc is the menu")
	print("slice journey: %d failed" % _failed)
