# One optional task beside the globe. Saved checkpoints describe what the
# player knows. Cell readings and group references belong to this planet only.
extends PanelContainer

var shell: GameShell
var main: Node
var _title := ShellTheme.label("", ShellTheme.SECTION, ShellTheme.GOLD_TITLE, ShellTheme.display())
var _body := ShellTheme.label("")
var _action := ShellTheme.button("", _act, "PrimaryButton")
var _pause := ShellTheme.button("Pause guide", _toggle_pause)
var _skip := ShellTheme.button("Skip", _finish)
var _key := ""
var _before := {}
var _cell := -1
var _after := {}
var _group := -1
var _site := Vector3.ZERO
var _previous := -1
var _trace := {}
var _season := -1
var _do: Callable
var _last := []


func setup(owner_shell: GameShell) -> void:
	shell = owner_shell
	main = shell.main
	hide()
	add_theme_stylebox_override("panel", UiTheme._box(ShellTheme.SURFACE, ShellTheme.ACCENT, 5, 14))
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 9)
	add_child(column)
	column.add_child(_title)
	column.add_child(_body)
	column.add_child(_action)
	var row := HBoxContainer.new()
	column.add_child(row)
	row.add_child(_pause)
	row.add_child(_skip)
	_skip.tooltip_text = "Skip this guide. Replay it from Controls."
	main.rig.turned.connect(func(): _camera(0))
	main.rig.zoomed.connect(func(): _camera(1))
	main.hand.raising.connect(_sample)
	Game.controls_changed.connect(func(): _last = [])
	minimum_size_changed.connect(reset_size)


func reset() -> void:
	hide()
	_key = ""
	_before = {}
	_after = {}
	_cell = -1
	_group = -1
	_site = Vector3.ZERO
	_trace = {}
	_season = -1
	_last = []


func available() -> bool:
	return not main.in_ages() and (not main.locked() or main.play_mode() == NameDialog.CHRONICLES)


func _save(step: int) -> void:
	Game.settings[_key] = step
	Game.save_settings()
	_last = []


func replay() -> void:
	_put_away()
	reset()
	if main.ui.layers.is_open:
		main.ui.layers.toggle()
	if main.weather_preview.on:
		main.weather_preview.toggle()
	shell.close()
	Game.settings.guide_paused = false
	_key = "guide_people" if main.locked() else "guide_world"
	if shell.people:
		_previous = main.state.society.last_weather
	_save(0)


func _toggle_pause() -> void:
	Game.settings.guide_paused = not Game.settings.guide_paused
	Game.save_settings()
	_last = []


func _put_away() -> void:
	if _key == "guide_world" and main.hand.tool == "raise":
		main.hand.take("")
	if _site != Vector3.ZERO and main.rain_armed and main.weather_target == _site:
		main.set_tool(-1)


func _finish() -> void:
	_put_away()
	Game.settings.guide_paused = false
	_save(-1)
	hide()
	if shell.showing() == "":
		shell.open("world" if shell.people else "build", {})


func _camera(step: int) -> void:
	if visible and _key == "guide_world" and not Game.settings.guide_paused and Game.settings.guide_world == step:
		_save(step + 1)


func _sample(at: Vector3) -> void:
	if visible and _key == "guide_world" and Game.settings.guide_world == 2 and not Game.settings.guide_paused:
		_last = []
		_cell = main.sim.cell_at(at)
		_before = main.sim.cell_info(_cell)
		_after = {}


func sync() -> void:
	var key := "guide_people" if shell.people else "guide_world"
	visible = Game.settings[key] >= 0 and main.state.get("planet_serial", -1) == main._planet_wanted and available() and not (
		Game.forming() or main.journey.playing or main.name_dialog.is_open or main.start_picker.is_open or
		main.commit_panel.is_open or main.ui.layers.is_open or main.weather_preview.on or main.ui.help_shown() or
		UiMotion.is_shown(main.ledger_panel) or main.state.get("busy", false))
	if not visible:
		return
	if _key != key:
		_key = key
		if shell.people:
			_previous = main.state.society.last_weather
			if Game.settings.guide_people == 2:
				_restore_cast()
	var paused: bool = Game.settings.guide_paused
	var signature := [paused, Game.settings[key], ShellTheme.text_scale, main.hand.tool, main.hand.flipped,
		main.hand.working(), main.weather_tool, main.weather_target, shell.showing(), shell.place_shown(),
		main._preview_version, main.wind_turn, shell.panel_open("power"),
		main.state.version if shell.people or not _before.is_empty() else 0]
	if signature == _last:
		return
	_last = signature
	_pause.text = "Resume guide" if paused else "Pause guide"
	_title.visible = not paused
	_body.visible = not paused
	_skip.visible = not paused
	custom_minimum_size.x = 0.0 if paused else roundf(354.0 * ShellTheme.text_scale)
	if paused:
		_action.hide()
	elif shell.people:
		_people()
	else:
		_world()
	reset_size()


func _say(title: String, words: String, action := "", callback := Callable()) -> void:
	_title.text = title
	_body.text = words
	_action.text = action
	_action.visible = action != ""
	_do = callback


func _world() -> void:
	match Game.settings.guide_world:
		0:
			var key := Controls.key("camera_right")
			_say("1 of 5   ·   Turn the globe", Controls.GRAB_GESTURE + " sideways over the globe." + (" Or hold %s to turn." % key if key != "" else ""))
		1:
			var key := Controls.key("zoom_in")
			_say("2 of 5   ·   Find a coast", "Point at a continent and scroll the %s to change your distance." % Controls.ZOOM_GESTURE.to_lower() + (" Hold %s to zoom in." % key if key != "" else ""))
		2:
			if not _before.is_empty() and _after.is_empty() and not main.hand.working():
				var now: Dictionary = main.sim.cell_info(_cell)
				if not now.is_empty() and now.elevation_m > _before.elevation_m + 0.01:
					_after = now
			if not _after.is_empty():
				_say("5 of 5   ·   Higher ground", "%s\n%s\nHeight can cool the air and redirect rain. These conditions shape what can grow here and where people can settle. Inspect the site, then choose Begin the age of life when ready." % [_reading("Before", _before), _reading("After", _after)], "Inspect this site", _inspect)
			elif main.hand.tool != "raise":
				_say("3 of 5   ·   Shape a continent", "Choose Raise below to lift a patch of ground. You can undo the stroke.", "Choose Raise", _raise)
			else:
				_say("4 of 5   ·   Lift the land", "Left-click once on land near the coast, then release. Try another spot if the ground is already at its limit.")


func _reading(when: String, info: Dictionary) -> String:
	return "%s   %.0f m · %.1f °C · %.0f mm/yr\n%s" % [when, info.elevation_m, info.annual_temperature_c,
		info.annual_precipitation_mm, info.biome_name if info.land else "Sea"]


# A different save may have the same record number. Match the world, site
# and time too, and never submit a second order to restore a lesson.
func _cast_key(t: Dictionary) -> String:
	return "%s/%s/%s/%s" % [main.state.seed, t.record, t.direction, t.years]


func _restore_cast() -> void:
	for t in main.sim.get_weather_traces():
		if t.tool == 0 and Game.settings.guide_cast.begins_with(_cast_key(t) + "/"):
			_group = int(Game.settings.guide_cast.get_slice("/", 4))
			_trace = t
			return
	_save(0)


func _people() -> void:
	var so: Dictionary = main.state.society
	if _site != Vector3.ZERO and so.last_weather > _previous and _trace.is_empty():
		for t in main.sim.get_weather_traces():
			if t.record > _previous and t.tool == 0 and _site.angle_to(t.direction) < 0.0001:
				_trace = t
				Game.settings.guide_cast = _cast_key(t) + "/" + str(_group)
				_save(2)
				break
		_previous = so.last_weather
	if Game.settings.guide_people == 2:
		_result(so)
		return
	var g: Dictionary = main.sim.get_group(_group) if _group >= 0 else {}
	if g.is_empty():
		if main.groups().is_empty():
			_say("No community in view", "There is no community to visit. Replay this guide from Controls in a populated world.", "Finish", _finish)
			return
		g = main.groups()[0]
		for other in main.groups():
			if other.food_year < g.food_year:
				g = other
		_group = g.id
		_site = Vector3.ZERO
	var who := GameShell.name_of(g)
	if shell.place_shown() == _group and Game.settings.guide_people == 0:
		_save(1)
	if Game.settings.guide_people == 0:
		_say("1 of 4   ·   Meet your neighbours", "Visit %s. Right-drag moves the land. Find out how long their food will last." % who, "Visit community", _visit)
		return
	var cost: float = main.tool_cost(0) if main.rain_armed else main.weather_rule(0).cost
	if so.mana < cost:
		_say("Keep your Mana", "Rain needs %s Mana. You have %s. You can finish here and replay from Controls later." % [Part2Hud.mana_price(cost), Part2Hud.mana_held(so.mana)], "Finish", _finish)
		return
	if main.weather_tool != 0 or _site == Vector3.ZERO or main.weather_target != _site or not shell.panel_open("power"):
		_say("2 of 4   ·   A year of food", "%s have %s in store. They expect %s of food over the next year. See whether extra rain would help. The forecast is free." % [who, Part2Hud.months(g.stores_years), Part2Hud.months(g.food_year)], "Preview rain", _preview)
		return
	var pv: Dictionary = main.state.get("preview", {})
	if not main.forecast_ready(pv):
		_say("Checking the forecast", String(pv.get("reason", "")) + " You can aim again or skip.", "Preview rain", _preview)
		return
	var forecast := "The rain will miss this community."
	for fx in pv.effects:
		if fx.group == _group:
			var change := float(fx.food_after) - float(fx.food_before)
			if absf(change) < Part2Hud.FOOD_CHANGE_YEARS:
				forecast = "Little food change expected at %s. Consider saving Mana for a dry season." % who
			else:
				forecast = "%s could %s %.1f months of food per person." % [who, "gain" if change > 0 else "lose", absf(change) * 12.0]
			break
	_say("3 of 4   ·   Weigh the cost", forecast + " Rain here can dry the land downwind. Click Cast rain on the right to spend %s Mana, or Skip to keep it." % Part2Hud.mana_price(cost))


func _result(so: Dictionary) -> void:
	if not _trace.is_empty() and _season != so.season:
		_season = so.season
		var record: int = _trace.record
		_trace = {}
		for t in main.sim.get_weather_traces():
			if t.record == record:
				_trace = t
				break
	if _trace.is_empty():
		_say("The record has passed", "Look in Record for earlier interventions.", "Finish", _finish)
	elif _trace.open and _trace.changes.is_empty() and _trace.first_count_years > main.state.era_years:
		_say("4 of 4   ·   Follow the rain", "The rain has landed. Advance one season at a time until food is counted. People may need a growing season to feel the difference.", "Next season", _advance)
	else:
		var local := 0.0
		var gain := 0.0
		var loss := 0.0
		for c in _trace.changes:
			var net := float(c.local) + float(c.downwind)
			if c.group == _group:
				local = net
			gain += maxf(net, 0.0)
			loss -= minf(net, 0.0)
		var when := "so far" if _trace.open else "in total"
		var g: Dictionary = main.sim.get_group(_group)
		var who := GameShell.name_of(g) if not g.is_empty() else "The original community"
		var result := "%s %s %.2f person-months of food %s. One person-month feeds one person for a month." % [who, "gained" if local > 0 else "lost", absf(local), when]
		if absf(local) < 0.005:
			result = "No measurable food change for this community %s. Rain alone cannot always increase production." % when
		_say("4 of 4   ·   The food count", result + "\nAll communities together gained %.2f and lost %.2f person-months." % [gain, loss], "Finish", _finish)


func _act() -> void:
	if _do.is_valid():
		_do.call()


func _raise() -> void:
	main.hand.take("raise")


func _inspect() -> void:
	shell.open("cell", {"cell": _cell}, "new")
	_finish()


func _visit() -> void:
	shell.open_place(_group, true, false)


func _preview() -> void:
	var g: Dictionary = main.sim.get_group(_group)
	if not g.is_empty():
		main.aim_weather(0, g.direction, _group)
		_site = main.weather_target
		_last = []


func _advance() -> void:
	main.sim.run_until(TimeNote.SEASON)
