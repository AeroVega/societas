# The interface's root: it builds the time controls, the planet's controls
# (each group a page of the workspace, shell/build_page.gd), the layers' keys,
# the alarm and the help, and hands every snapshot on. Where things stand is
# the shell's business (shell/game_shell.gd). Everything the player changes
# goes to the simulation as a command through main.gd; every number shown
# comes from the latest snapshot.
extends Control

const FONT_SIZE := UiTheme.FONT_SIZE
const HistoryChart := preload("res://scripts/ui/history_chart.gd")
const HardshipPanel := preload("res://scripts/ui/hardship_panel.gd")

# Slider ranges come from the core: the tuning band around the presets, or
# the engine's full ranges in developer mode. Until the first snapshot:
const DEFAULT_LIMITS := {
	"radius_km": Vector2(6371.0, 6371.0), "zone_distance_au": Vector2(0.95, 1.05),
	"orbit_ratio": Vector2(0.98, 1.02), "eccentricity": Vector2(0.0, 0.037),
	"axial_tilt_deg": Vector2(20.4, 26.4), "day_length_hours": Vector2(20.4, 27.6),
	"ocean_level_m": Vector2(-150.0, 150.0), "tidal_lock_free": false,
}
const MAX_DAY_H := 17532.0  # the day slider stops at two Earth years even in developer mode

const SEASONS := ["northern spring", "northern summer", "northern autumn", "northern winter"]

var main: Node
var day_night_enabled := true

var _sliders := {}        # name -> HSlider
var _value_labels := {}   # name -> Label
var _dragging := {}       # name -> bool
var _slider_tweens := {}  # name -> Tween: a slider gliding to a value the simulation set
var _slider_targets := {}
var _slider_formats := {}  # name -> Callable: slider value to the text shown
var _pending := {}        # params waiting to be sent
var _last_send_ms := 0
var _locked: CheckBox
var _limits: Dictionary = DEFAULT_LIMITS
var _readout: Label
var _history: Control
var _legend_overlay := 0
var _legend_annual := false
var _clock: Label
var _speed_label: MenuButton
var _pace_behind := false  # the label shows the pace kept, not the speed chosen
const PACE_BEHIND_COLOUR := Color(1.0, 0.72, 0.3)
var _history_ms := 0
var _pause_button: Button
var _slower_button: Button
var _faster_button: Button
var _jump_button: MenuButton
var _jump_stop_button: Button
var _jump_menu_earned := false
var _jump_menu_built := false
var _help: PanelContainer
var _help_centre: CenterContainer
var _help_box: VBoxContainer
var _help_search: LineEdit
var _help_list: VBoxContainer
var _help_filter := ""
var _replay_guide: Button
var _busy: PanelContainer
var _busy_label: Label
var _busy_back: Button
var _flash: Label
var _was_limited := false
var _limits_aged := false
var _refusal := ""                # why the last shaping order could not be carried out
var _flash_until := 0
var _state: Dictionary = {}
var minimaps: MinimapPanel       # the layers as small maps, in the layer panel
var layers: LayerPanel           # what the map shows
# The planet's fate and its water.
var _fate_sign: Label
var _ocean_row: Array[Control] = []
var _alarm: PanelContainer
var _alarm_title: Label
var _alarm_text: Label
var _alarm_revert: Button

var hardships: Node
var toolbox: Toolbox             # the pages that shape the planet, and the tools on them

# Part 2 (sprint 5).
var part2: Part2Hud
var shell: GameShell             # the bar, the workspace and where everything stands
var bar_end: Array[Control] = []   # help and the menu, at the bar's end
var shelf: Control               # hidden: the parts no page is showing
var build_head: VBoxContainer    # the world's readings, at the top of every worldbuilding page
var _locked_shown := false
var _skip_button: Button
var _attention_button: MenuButton
var _stopped_icon: UiIcons.IconView
var time_row: HBoxContainer       # the time controls, in the middle of the shell's bar
var compass: Compass              # sprint 11: north, south, east and west on screen
var continent_map: ContinentMap   # sprint 11: the land around the view, in the corner (Part 2)


func setup(main_node: Node) -> void:
	main = main_node
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	theme = Game.theme
	shelf = Control.new()
	shelf.visible = false
	add_child(shelf)
	_build_sections()
	_build_time_bar()
	_build_help()
	_build_busy()
	_flash = Label.new()
	_flash.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	_flash.offset_left = -640
	_flash.offset_right = -20
	_flash.offset_top = -196  # above the overlay bar and the ripple line
	_flash.offset_bottom = -164
	_flash.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_flash.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_flash.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_flash.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_flash.add_theme_stylebox_override("normal", UiTheme._elevated_box(ShellTheme.SURFACE, UiTheme.LINE_STRONG, 5, 10, 6))
	_flash.hide()
	add_child(_flash)
	_build_alarm()
	_build_ripple()
	compass = Compass.new()  # sprint 11 (playtest)
	add_child(compass)
	compass.setup(main)
	continent_map = ContinentMap.new()  # sprint 11 (playtest): Part 2's map, at continent scale
	add_child(continent_map)
	continent_map.setup(main)
	layers = LayerPanel.new()
	add_child(layers)
	layers.setup(main)
	minimaps = layers.maps
	shell = GameShell.new()
	add_child(shell)
	shell.setup(main)
	for c in [_alarm, _busy, _help_centre]:   # over the bar and the workspace while they show
		c.move_to_front()
	main.snapshot_applied.connect(_on_snapshot)
	move_child(toolbox.marks, 0)     # on the map, under everything
	on_overlay_changed(0)


# --- Builders ---------------------------------------------------------------------

func _panel(anchor: int) -> PanelContainer:
	var p := PanelContainer.new()
	add_child(p)
	p.set_anchors_and_offsets_preset(anchor, Control.PRESET_MODE_MINSIZE, 12)
	return p


func _heading(parent: Control, text: String) -> void:
	var l := Label.new()
	l.text = text
	ShellTheme.set_font_size(l, ShellTheme.SECTION)
	l.add_theme_font_override("font", ShellTheme.heading_font())
	l.add_theme_color_override("font_color", ShellTheme.GOLD_SOFT)
	parent.add_child(l)


func _note(parent: Control, text: String) -> Label:
	var l := Label.new()
	l.text = text
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	ShellTheme.set_font_size(l, ShellTheme.SMALL)
	l.add_theme_color_override("font_color", ShellTheme.MUTED)
	parent.add_child(l)
	return l


func _button(parent: Control, text: String, callback: Callable, toggle := false) -> Button:
	var b := Button.new()
	b.text = text
	b.toggle_mode = toggle
	b.focus_mode = Control.FOCUS_NONE
	b.pressed.connect(callback)
	parent.add_child(b)
	return b


# A labelled slider in slider units. on_change gets the slider value;
# formatting maps it to the text shown.
func _slider(parent: Control, key: String, title: String, lo: float, hi: float, step: float,
		format: Callable, on_change: Callable, apply_on_release := false) -> HSlider:
	var row := HBoxContainer.new()
	var name_label := Label.new()
	name_label.text = title
	name_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(name_label)
	var value_label := Label.new()
	value_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	value_label.add_theme_color_override("font_color", UiTheme.VALUE)
	row.add_child(value_label)
	parent.add_child(row)
	var s := HSlider.new()
	s.min_value = lo
	s.max_value = hi
	s.step = step
	s.focus_mode = Control.FOCUS_NONE
	s.custom_minimum_size = Vector2(0, 20)
	parent.add_child(s)
	_sliders[key] = s
	_value_labels[key] = value_label
	_slider_formats[key] = format
	_dragging[key] = false
	s.drag_started.connect(func():
		_dragging[key] = true
		var glide: Tween = _slider_tweens.get(key)
		if glide and glide.is_valid():
			glide.kill())
	s.drag_ended.connect(func(_changed):
		_dragging[key] = false
		if apply_on_release:
			on_change.call(s.value)
		_flush_params())
	s.value_changed.connect(func(v):
		value_label.text = format.call(v)
		if not apply_on_release or not _dragging[key]:
			on_change.call(v))
	value_label.text = format.call(s.value)
	return s


# Worldbuilding's pages (shell/build_page.gd shows one at a time under the world's
# readings, with a tab for the first seven): [title, what it is for]. Toolbox.PAGE_IDS names them.
const SECTIONS := [["The planet", "Its orbit, its turning and its size"], ["Shape the land", "By hand, or a whole landform at once"],
	["Shape the water", "Where it runs, where it gathers, and how much there is"], ["Shape the climate", "The air, and what warms or wets a region"],
	["Move the rock", "Plates, plumes and the mountains they build"], ["Natural riches", "What people will one day find in the land"],
	["Bodies from the sky", "Each leaves its mark on the ground and in the air"],
	["What will be hard", "Each hardship, how strong it is, and what would change it"], ["What this world remembers", "Its history so far, the latest first"]]
var _sections: Array[VBoxContainer] = []


func _build_sections() -> void:
	# Part 2: its panels' content and what is said over the land.
	part2 = Part2Hud.new()
	add_child(part2)
	part2.setup(main)
	part2.visible = false
	build_head = VBoxContainer.new()
	build_head.add_theme_constant_override("separation", 8)
	shelf.add_child(build_head)
	var summary := VBoxContainer.new()
	build_head.add_child(summary)
	_fate_sign = _note(build_head, "")
	_fate_sign.add_theme_color_override("font_color", UiTheme.WARN)
	_fate_sign.visible = false
	for i in SECTIONS.size():
		var sec := VBoxContainer.new()
		sec.add_theme_constant_override("separation", 8)
		shelf.add_child(sec)
		_sections.append(sec)
	hardships = HardshipPanel.new()
	add_child(hardships)
	hardships.setup(main, summary, _sections[7])
	toolbox = Toolbox.new()
	add_child(toolbox)
	toolbox.setup(main, self)
	toolbox.build_head(build_head)
	var ways := HBoxContainer.new()
	ways.add_theme_constant_override("separation", 22)
	build_head.add_child(ways)
	for way in [["What will be hard, and why", "hardships"], ["What this world remembers", "history"]]:
		var to: String = way[1]
		var b := ShellTheme.button(way[0], func(): toolbox.show_page(to), "QuietButton")
		ShellTheme.set_font_size(b, ShellTheme.SMALL)
		ways.add_child(b)
	var box: VBoxContainer = _sections[0]

	toolbox.by_age(box, [], ["settings"])
	_slider(box, "zone", "Habitable zone", 0.0, 1.0, 0.001,
		func(v): return "%.2f AU" % _zone_from(v),
		func(v): _queue_param("zone_distance_au", _zone_from(v)))
	_slider(box, "ratio", "Orbit within zone", 0.95, 1.68, 0.001,
		func(v): return "%.2f × zone" % v,
		func(v): _queue_param("orbit_ratio", v))
	_slider(box, "ecc", "Eccentricity", 0.0, 1.0 / 3.0, 0.001,
		func(v): return "%.3f" % v,
		func(v): _queue_param("eccentricity", v))
	_slider(box, "tilt", "Axial tilt", 0.0, 180.0, 0.1,
		func(v): return "%.1f°" % v,
		func(v): _queue_param("axial_tilt_deg", v))
	_slider(box, "day", "Day length", 0.0, 1.0, 0.001,
		func(v): return _format_hours(_day_from(v)),
		func(v): _queue_param("day_length_hours", _day_from(v)))
	_locked = CheckBox.new()
	_locked.text = "Tidally locked (one face to the star)"
	_locked.focus_mode = Control.FOCUS_NONE
	_locked.toggled.connect(func(on):
		_queue_param("tidally_locked", on)
		_flush_params())
	box.add_child(_locked)

	_slider(box, "radius", "Radius", 3389.5, 15927.5, 0.5,
		func(v): return "%.0f km (%.2f × Earth)" % [v, v / 6371.0],
		func(v): _queue_param("radius_km", v), true)
	_readout = Label.new()
	_readout.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	ShellTheme.set_font_size(_readout, ShellTheme.SMALL)
	_readout.add_theme_color_override("font_color", ShellTheme.MUTED)
	box.add_child(_readout)
	_history = HistoryChart.new()
	_history.tooltip_text = "Carbon dioxide and temperature over time. At 100,000 years a second or faster, nudge the orbit and watch carbon dioxide answer."
	box.add_child(_history)
	toolbox.build_land(_sections[1])
	toolbox.build_water(_sections[2])
	# The sea is not a setting in play: water, ice and the land move it. Developer mode keeps the slider.
	_slider(_sections[2], "ocean", "Ocean level", -4000.0, 4000.0, 10.0,
		func(v): return "%+.0f m" % v,
		func(v): _queue_param("ocean_level_m", v))
	_ocean_row = [_value_labels["ocean"].get_parent(), _sliders["ocean"]]
	toolbox.build_climate(_sections[3])
	toolbox.build_geology(_sections[4])
	toolbox.build_riches(_sections[5])
	toolbox.build_events(_sections[6])
	toolbox.build_history(_sections[8])


# Opens a group of the planet's controls in the workspace.
func _show_section(i: int) -> void:
	i = clampi(i, 0, _sections.size() - 1)
	_history_ms = 0
	shell.open("build", {"section": i}, "replace" if shell.showing() == "build" else "push")


func on_plates_changed() -> void:
	var note: Label = toolbox._notes["plates"]
	var info: Dictionary = main.plate_info
	var plates: Array = info.get("plates", [])
	if plates.is_empty():
		note.text = ""
		return
	var fastest := 0.0
	for p in plates:
		fastest = maxf(fastest, float(p["speed_mm"]))
	note.text = "%d plates, the fastest %.0f mm a year · %d vents · %d plumes · %d active fault lines" % [
		plates.size(), fastest, info.get("volcanoes", []).size(), info.get("hotspots", []).size(), int(info.get("faults", 0))]


# The moon: designed by the player in the barren-rock era, made by a giant
# impact the core works out; afterwards, what it does for the planet.
func _refresh_moon() -> void:
	if toolbox.open_page() != "events" or main.sim == null:
		return
	var note: Label = toolbox._notes["moon"]
	var f: Dictionary = _state.get("fate", {})
	if f.get("has_moon", false):
		note.text = "A moon %.2f × the Moon's mass at %.0f planet radii. Its tides are %.1f × Earth's, filling tidal pools along the coasts, and it holds the tilt steady." % [
			f["moon_mass"] / 0.0123, f["moon_distance"], f.get("moon_tide", 0.0)]
		return
	var wander := "No moon: the tilt wanders up to ±8° over millions of years (now %+.0f°), and the tides are the sun's alone." % f.get("tilt_wander_deg", 0.0)
	var d: Dictionary = main.sim.design_moon(main.hand.moon_mass(), main.hand.values["moon_far"])
	note.text = wander if main.hand.tool != "moon" else "%s\nThe impact that would make this moon: a body %.2f × this planet's mass at %.1f km/s, %.0f° from straight down. It would leave a %.0f-hour day, a %.0f° tilt and tides %.1f × Earth's." % [
		wander, d["impactor_mass"], d["speed_kms"], d["angle_deg"], d["day_hours"], d["tilt_deg"], d["tide"]]


func _water_text(state: Dictionary) -> String:
	var f: Dictionary = state.get("fate", {})
	var shift: float = f.get("sea_shift_m", 0.0)
	var parts: PackedStringArray = []
	if f.get("water_added_m", 0.0) > 0.05:
		parts.append("+%.0f m from comets and volcanoes" % f["water_added_m"])
	if f.get("water_lost_m", 0.0) > 0.05:
		parts.append("−%.0f m lost to space" % f["water_lost_m"])
	var ice: float = f.get("ice_locked_m", 0.0) - f.get("ice_reference_m", 0.0)
	if absf(ice) > 0.5:
		parts.append(("%.0f m more held in ice" if ice > 0.0 else "%.0f m freed from melting ice") % absf(ice))
	var text := "Sea level %+.0f m since the start" % shift
	if parts.size() > 0:
		text += " (global water: " + ", ".join(parts) + ")"
	if f.get("volcanic_years_left", 0.0) > 0.0:
		text += "\nA volcanic age is under way: %s to go" % Game.format_age(f["volcanic_years_left"])
	return text + "."


func _update_fate(state: Dictionary) -> void:
	var f: Dictionary = state.get("fate", {})
	var sign: String = f.get("sign", "")
	_fate_sign.text = sign
	_fate_sign.visible = sign != ""


# The ripple's line, above the overlay bar (scripts/ui/ripple.gd).
func _build_ripple() -> void:
	var line := Label.new()
	line.name = "RippleLine"
	line.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	line.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	line.add_theme_color_override("font_color", Color(0.92, 0.95, 1.0))
	line.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.85))
	line.add_theme_constant_override("outline_size", 6)
	line.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
	line.offset_left = -440
	line.offset_right = 440
	line.offset_top = -150
	line.offset_bottom = -96
	line.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(line)
	var ripple := preload("res://scripts/ui/ripple.gd").new()
	ripple.name = "Ripple"
	add_child(ripple)
	ripple.setup(main, line)


# The alarm: a runaway is close (or past the point of no return). The game
# has paused; the panel says what is happening and offers the way back.
func _build_alarm() -> void:
	_alarm = PanelContainer.new()
	add_child(_alarm)
	_alarm.set_anchors_and_offsets_preset(Control.PRESET_CENTER_TOP, Control.PRESET_MODE_MINSIZE, 12)
	_alarm.offset_top = 70
	_alarm.grow_horizontal = Control.GROW_DIRECTION_BOTH
	var style: StyleBoxFlat = Game.theme.get_stylebox("panel", "PanelContainer").duplicate()
	style.border_color = Color(UiTheme.WARN, 0.80)
	_alarm.add_theme_stylebox_override("panel", style)
	GildedOrnament.decorate(_alarm, "dialog")
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 8)
	_alarm.add_child(col)
	_alarm_title = Label.new()
	_alarm_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_alarm_title.add_theme_font_override("font", ShellTheme.display())
	ShellTheme.set_font_size(_alarm_title, 26)
	_alarm_title.add_theme_color_override("font_color", UiTheme.WARN)
	col.add_child(_alarm_title)
	col.add_child(GildedOrnament.divider("rule"))
	_alarm_text = Label.new()
	_alarm_text.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_alarm_text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_alarm_text.custom_minimum_size = Vector2(600, 0)
	col.add_child(_alarm_text)
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	row.add_theme_constant_override("separation", 12)
	_alarm_revert = _button(row, "Revert to last safe point", func():
		UiMotion.conceal(_alarm, Vector2(0.5, 0.0))
		main.revert_to_safe_point())
	_button(row, "Keep going", func(): UiMotion.conceal(_alarm, Vector2(0.5, 0.0)))
	col.add_child(row)
	_alarm.visible = false


# The fate's stage rose (main.gd): say what the sign means at each step.
func on_fate_stage(f: Dictionary, stage: int, first: bool) -> void:
	var sign: String = f.get("sign", "")
	if stage >= 3:
		var lost := stage >= 4
		var hot: bool = f.get("side", 1) == 1
		_alarm_title.text = ("Past the point of no return" if lost else "Alarm: the planet is tipping")
		var what := ("The oceans have boiled away; this world is becoming a Venus." if hot
			else "The planet is locked in ice and its air is thinning; this world is becoming a Mars.") if lost else sign
		var how := "" if lost else (" Cool it: let a volcanic age end, wait for the thermostat, nudge the orbit out." if hot
			else " Warm it: a volcanic age adds carbon dioxide; nudge the orbit in.")
		_alarm_text.text = "%s%s" % [what, how]
		_alarm_revert.disabled = not main.has_safe_point()
		_alarm_revert.tooltip_text = "No safe point was saved before this alarm." if _alarm_revert.disabled else "Load the planet as it was when the first warning sign appeared."
		UiMotion.reveal(_alarm, Vector2(0.5, 0.0))
	elif first:
		flash("Safe point saved")


func _build_time_bar() -> void:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	_pause_button = UiIcons.button("pause", "", func(): main.toggle_pause())
	Controls.tip(_pause_button, "Pause or resume ({pause})")
	row.add_child(_pause_button)
	_slower_button = UiIcons.button("slower", "", func(): main.set_speed(maxi(_state.get("speed_index", 3) - 1, 0)))
	row.add_child(Controls.tip(_slower_button, "Slower ({speed_down})"))
	# The speed chosen, and a list of all of them under it.
	_speed_label = MenuButton.new()
	_speed_label.custom_minimum_size = Vector2(124, 32)
	_speed_label.alignment = HORIZONTAL_ALIGNMENT_CENTER
	_speed_label.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_speed_label.focus_mode = Control.FOCUS_ALL
	_speed_label.accessibility_name = "Speed of time"
	ShellTheme.let_go(_speed_label)
	_speed_label.get_popup().about_to_popup.connect(_fill_speed_menu)
	_speed_label.get_popup().id_pressed.connect(_pick_speed)
	row.add_child(_speed_label)
	_faster_button = UiIcons.button("faster", "", func(): main.set_speed(int(_state.get("speed_index", 3)) + 1))
	row.add_child(Controls.tip(_faster_button, "Faster ({speed_up})"))
	# Part 2: Time Jump is the explicit way to fast-forward decades at full simulation speed.
	_jump_button = MenuButton.new()
	_jump_button.flat = false
	_jump_button.focus_mode = Control.FOCUS_ALL
	ShellTheme.let_go(_jump_button)
	_jump_button.text = "Jump"
	_jump_button.accessibility_name = "Time Jump"
	_jump_button.custom_minimum_size = Vector2(0, 32)
	_jump_button.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_jump_button.tooltip_text = "Jump forward in time: the full simulation runs ahead and pauses with a summary"
	_jump_button.get_popup().id_pressed.connect(func(id: int):
		if id > 0:
			shell.take_jump(float(id))
		else:
			shell.open("generations", {}, "new"))
	row.add_child(_jump_button)
	_jump_stop_button = ShellTheme.button("Stop jump", func(): main.stop_generation_jump(), "PrimaryButton")
	_jump_stop_button.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_jump_stop_button.tooltip_text = "Stop the Time Jump at the current year and see what changed"
	_jump_stop_button.visible = false
	row.add_child(_jump_stop_button)
	# Part 2: fast-forward and choose when time pauses.
	_skip_button = UiIcons.button("skip", "", func(): main.run_to_event())
	Controls.tip(_skip_button, "Fast-forward to the next event allowed by the bell settings ({run_to_event})")
	row.add_child(_skip_button)
	_attention_button = MenuButton.new()
	_attention_button.flat = false
	_attention_button.focus_mode = Control.FOCUS_ALL
	ShellTheme.let_go(_attention_button)
	_attention_button.accessibility_name = "Pause events"
	var bell_box := CenterContainer.new()
	bell_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bell_box.add_child(UiIcons.view("bell", 18))
	_attention_button.add_child(bell_box)
	bell_box.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_attention_button.custom_minimum_size = Vector2(34, 32)
	Game.setup_pause_menu(_attention_button)
	row.add_child(_attention_button)
	# Sprint 11 (playtest): the bar keeps one width, so its buttons stay put
	# as the date's text grows and shrinks: the clock has a fixed width (a
	# longer text is cut short with an ellipsis), and the stopped icon keeps
	# its place when hidden.
	_clock = Label.new()
	_clock.clip_text = true
	_clock.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	_clock.mouse_filter = Control.MOUSE_FILTER_PASS
	_clock.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_clock.tooltip_text = "When the real day or year passes too fast to follow, the globe shows them slowed:\nthe day-night line turns once every 20 seconds and the seasons cycle once a minute."
	row.add_child(_clock)
	# Why time stopped, while it is stopped: its icon; the pointer on it says what.
	_stopped_icon = UiIcons.view("warning", 20, UiTheme.WARN)
	_stopped_icon.mouse_filter = Control.MOUSE_FILTER_PASS
	_stopped_icon.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_stopped_icon.visible = false
	var stopped_slot := CenterContainer.new()
	stopped_slot.custom_minimum_size = Vector2(22, 22)
	stopped_slot.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	stopped_slot.add_child(_stopped_icon)
	row.add_child(stopped_slot)
	for c in [_jump_button, _jump_stop_button, _skip_button, _attention_button]:   # the age of life's
		c.visible = false
	time_row = row
	bar_end = [Controls.tip(UiIcons.button("weather", "", func(): main.weather_preview.toggle()), "Climate and weather ({toggle_weather_preview})"),
		Controls.tip(UiIcons.button("help", "", toggle_help), "Help ({help})"),
		Controls.tip(UiIcons.button("menu", "", func(): main.pause_menu.open()), "Menu ({cancel}): save, load, options")]


func _build_help() -> void:
	_help_centre = CenterContainer.new()
	_help_centre.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_help_centre.offset_top = GameShell.BAR + 12.0
	_help_centre.offset_bottom = -12.0
	_help_centre.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_help_centre.z_index = 40
	add_child(_help_centre)
	_help = PanelContainer.new()
	_help_centre.add_child(_help)
	var parts := ShellTheme.dialog(_help, 920)
	_help_box = parts[0]
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 16)
	_help_box.add_child(head)
	var title := ShellTheme.label("Controls", ShellTheme.TITLE, ShellTheme.GOLD_TITLE, ShellTheme.display(), false)
	head.add_child(title)
	var spacer := Control.new()
	spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(spacer)
	_help_search = LineEdit.new()
	_help_search.placeholder_text = "Search shortcuts (e.g. zoom, rain, ledger, pause…)"
	_help_search.custom_minimum_size.x = roundf(380.0 * ShellTheme.text_scale)
	_help_search.clear_button_enabled = true
	_help_search.text_changed.connect(func(q: String):
		_help_filter = q.strip_edges().to_lower()
		_fill_help())
	head.add_child(_help_search)
	_help_box.add_child(GildedOrnament.divider("arc"))
	_help_list = VBoxContainer.new()
	_help_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_help_list.add_theme_constant_override("separation", 14)
	_help_box.add_child(_help_list)
	var foot: Control = parts[1]
	_replay_guide = ShellTheme.button("Replay guide", func():
		toggle_help()
		shell.guide.replay())
	foot.add_child(_replay_guide)
	foot.add_child(ShellTheme.button("Rebind keys (Options > Controls)", func():
		toggle_help()
		main.pause_menu.open()
		main.pause_menu._show_options()
		for c in main.pause_menu._overlay.get_children():
			if c is OptionsPanel:
				(c as OptionsPanel).show_controls()))
	foot.add_child(ShellTheme.button("Close", toggle_help, "PrimaryButton"))
	_fill_help()
	Game.controls_changed.connect(_fill_help)
	_help.visible = false


func _exit_tree() -> void:
	if Game.controls_changed.is_connected(_fill_help):
		Game.controls_changed.disconnect(_fill_help)


# Standard Controls: larger, searchable F1 reference with camera basics first,
# reading the current bindings (scripts/controls.gd) so it never goes stale.
func _fill_help() -> void:
	for c in _help_list.get_children():
		_help_list.remove_child(c)
		c.queue_free()
	var rows := {}
	for a in Controls.actions():
		var id: String = a[0]
		if id.begins_with("tool_") and id.trim_prefix("tool_").is_valid_int() or id.begins_with("map_view_") and id.trim_prefix("map_view_").is_valid_int() \
				or id.begins_with("society_view_") and id.trim_prefix("society_view_").is_valid_int():
			continue
		var keys := Controls.keys(id)
		if keys == "" or (id == "flame" and not main.managing()):
			continue
		if not rows.has(a[1]):
			rows[a[1]] = []
		rows[a[1]].append([keys, a[2]])
	var views: Array = rows.get("Views and panels", []).duplicate()
	views.push_front([Controls.key("map_view_1") + " … " + Controls.key("map_view_%d" % Globe.OVERLAYS.size()), "Map views: " + ", ".join(Globe.OVERLAYS).to_lower()])
	views.push_front([Controls.key("society_view_1") + " … " + Controls.key("society_view_%d" % Globe.SOCIETY_VIEWS.size()), "Society views (age of life): " + ", ".join(Globe.SOCIETY_VIEWS).to_lower()])

	# Camera basics first: mouse and keys together, right at the top.
	var camera_rows: Array = Controls.MOUSE.duplicate() + rows.get("Camera", [])
	var building: Array = [["%s … %s" % [Controls.key("tool_1"), Controls.key("tool_10")], "The tools of the open page, in order"]]
	for i in main.BUILD_TABS.size():
		var tools: Array = WorldHand.PAGES.get(Toolbox.PAGE_IDS[i], [])
		building.append([Controls.key("tool_%d" % (Controls.TOOL_BANK + i + 1)), main.BUILD_TABS[i] + (": " + ", ".join(tools.map(WorldHand.title)).to_lower() if not tools.is_empty() else ": orbit, turning and size")])
	var slots: Array = []
	for i in Controls.TOOL_BANK:
		var k := Controls.key("tool_%d" % (i + 1))
		if k != "" and main.tool_slot_name(i, true) != "(empty)":
			slots.append([k, main.tool_slot_name(i, true)])
	var bank: Array = []
	for i in range(Controls.TOOL_BANK, Controls.TOOL_SLOTS):
		var k := Controls.key("tool_%d" % (i + 1))
		if k != "" and main.tool_slot_name(i, true) != "(empty)":
			bank.append("%s %s" % [k, main.tool_slot_name(i, true).to_lower()])
	if not bank.is_empty():
		slots.append(["Ctrl+1 …", ", ".join(bank)])

	var in_people: bool = main != null and main.locked()
	var sections := [
		["Camera basics", camera_rows],
		["Time", rows.get("Time", [])],
		["Views and panels", views],
		["Tools and game", rows.get("Tools", []) + rows.get("Game", [])],
		["Powers in the age of life" if in_people else "Shaping the planet", (slots if main.can_shape() else []) if in_people else building],
		["Shaping the planet" if in_people else "Powers in the age of life" if main.managing() else "Changing the world (experimental)", building if in_people else slots],
		["The journey through the ages", [
			[Controls.key("pause"), "Pause or continue"],
			["%s / %s" % [Controls.key("speed_up"), Controls.key("speed_down")], "Faster (3×), or back to 1×"],
			[Controls.key("cancel"), "Skip the sequence (the menu, while paused)"],
		]],
	]
	var shown := 0
	for sec in sections:
		var title: String = sec[0]
		var items: Array = sec[1]
		var kept := []
		for pair in items:
			if _help_filter == "" or title.to_lower().contains(_help_filter) or String(pair[0]).to_lower().contains(_help_filter) or String(pair[1]).to_lower().contains(_help_filter):
				kept.append(pair)
		if kept.is_empty():
			continue
		shown += kept.size()
		_help_grid(_help_list, title, kept)
	if shown == 0:
		_note(_help_list, "No shortcuts match “%s”." % _help_filter)
	else:
		_note(_help_list, Controls.text("Options > Controls rebinds any key. Press {help} or {cancel} to close."))


func _help_grid(parent: Control, title: String, rows: Array) -> void:
	if rows.is_empty():
		return
	var sec := VBoxContainer.new()
	sec.add_theme_constant_override("separation", 6)
	_heading(sec, title)
	var grid := GridContainer.new()
	grid.columns = 2
	grid.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	grid.add_theme_constant_override("h_separation", 20)
	grid.add_theme_constant_override("v_separation", 6)
	var pill := UiTheme._box(Color(ShellTheme.ACCENT, 0.09), Color(ShellTheme.ACCENT, 0.30), 4, 4)
	pill.content_margin_left = 8
	pill.content_margin_right = 8
	for pair in rows:
		var k := Label.new()
		k.text = pair[0]
		k.add_theme_color_override("font_color", ShellTheme.ACCENT)
		k.add_theme_font_override("font", ShellTheme.medium())
		ShellTheme.set_font_size(k, ShellTheme.SMALL)
		k.add_theme_stylebox_override("normal", pill)
		k.custom_minimum_size.x = 180
		k.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
		grid.add_child(k)
		var v := Label.new()
		v.text = pair[1]
		ShellTheme.set_font_size(v, ShellTheme.BODY)
		v.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		v.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		grid.add_child(v)
	sec.add_child(grid)
	parent.add_child(sec)


func _build_busy() -> void:
	_busy = _panel(Control.PRESET_CENTER)
	GildedOrnament.decorate(_busy, "panel")
	_busy.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_busy.grow_vertical = Control.GROW_DIRECTION_BOTH
	var box := VBoxContainer.new()
	_busy.add_child(box)
	_busy_label = Label.new()
	_busy_label.text = "Building the planet: terrain, then a few years of climate..."
	box.add_child(_busy_label)
	# Shown when the start failed (a damaged save, say) and there is no planet.
	_busy_back = _button(box, "Back to title", func(): main.quit_to_title())
	_busy_back.visible = false
	_busy.visible = true


# --- Value mapping ----------------------------------------------------------------

func _lim(key: String) -> Vector2:
	return _limits.get(key, DEFAULT_LIMITS[key])


# Zone distance and day length span orders of magnitude in developer mode,
# so their sliders run 0..1 on a log scale between the current limits.
func _log_from(v: float, l: Vector2) -> float:
	if l.y <= l.x * 1.0001:
		return l.x
	return l.x * pow(l.y / l.x, v)


func _log_to(x: float, l: Vector2) -> float:
	if l.y <= l.x * 1.0001:
		return 0.5
	return clampf(log(x / l.x) / log(l.y / l.x), 0.0, 1.0)


func _zone_from(v: float) -> float:
	return _log_from(v, _lim("zone_distance_au"))


func _zone_to(d: float) -> float:
	return _log_to(d, _lim("zone_distance_au"))


func _day_limits() -> Vector2:
	var l := _lim("day_length_hours")
	return Vector2(l.x, minf(l.y, MAX_DAY_H))


func _day_from(v: float) -> float:
	return _log_from(v, _day_limits())


func _day_to(h: float) -> float:
	return _log_to(h, _day_limits())


# Applies the core's limits to the sliders: their ranges, and which are fixed.
func _apply_limits(developer: bool) -> void:
	for pair in [["ratio", "orbit_ratio"], ["ecc", "eccentricity"], ["tilt", "axial_tilt_deg"],
			["radius", "radius_km"], ["ocean", "ocean_level_m"]]:
		var s: HSlider = _sliders[pair[0]]
		var l := _lim(pair[1])
		# A new range clamps the value and would emit a change: never send
		# that to the simulation. The snapshot sets the value right after.
		s.set_block_signals(true)
		s.min_value = l.x
		s.max_value = maxf(l.y, l.x + s.step)
		s.set_block_signals(false)
		s.editable = l.y > l.x and not main.in_ages()
	_sliders["zone"].editable = _lim("zone_distance_au").y > _lim("zone_distance_au").x and not main.in_ages()
	_locked.disabled = not _limits.get("tidal_lock_free", false) or main.in_ages()
	_locked.tooltip_text = "Locked during the age of life." if main.in_ages() else ("Only editable in Developer mode (Engine ranges) or with a tidally locked day-length preset." if _locked.disabled else "Lock one face of the planet toward its star.")
	for c in _ocean_row:
		c.visible = developer
	_sliders["zone"].tooltip_text = "Moves the zone, keeping your sunlight and changing the year's length. " + (
		"Developer mode opens the full range." if developer else "Fine-tune within a small band around your presets.")
	_sliders["radius"].tooltip_text = (
		"Applies on release and may rebuild the grid. Earth-sized is the tuned size." if developer else "Set by the size preset.")


func _format_hours(h: float) -> String:
	if h < 48.0:
		return "%.1f h" % h
	if h < 24.0 * 400.0:
		return "%.1f days" % (h / 24.0)
	return "%.2f years" % (h / 8766.0)


# --- Commands ---------------------------------------------------------------------

func _queue_param(key: String, value) -> void:
	_pending[key] = value
	# Throttle while dragging: at most ten updates a second.
	if Time.get_ticks_msec() - _last_send_ms > 100:
		_flush_params()


func _flush_params() -> void:
	if _pending.is_empty():
		return
	main.set_params(_pending)
	_pending = {}
	_last_send_ms = Time.get_ticks_msec()


func _process(_delta: float) -> void:
	if not _pending.is_empty() and Time.get_ticks_msec() - _last_send_ms > 100:
		_flush_params()
	if _flash.text != "" and Time.get_ticks_msec() > _flash_until and not _flash.has_meta("fading"):
		# The message fades out, then clears.
		_flash.set_meta("fading", true)
		var tw := _flash.create_tween()
		tw.tween_property(_flash, "modulate:a", 0.0, 0.3)
		tw.tween_callback(func():
			_flash.text = ""
			_flash.hide()
			_flash.modulate.a = 1.0
			_flash.remove_meta("fading"))
		_flash.set_meta("tween", tw)


# --- Snapshot updates ------------------------------------------------------------------

func _on_snapshot(state: Dictionary) -> void:
	_state = state
	_busy.visible = state.get("busy", false) or not state.get("has_planet", false) or main.curated_booting
	var msg: String = state.get("message", "")
	if msg != "":
		flash(msg)
	var failed: bool = not state.get("has_planet", false) and not state.get("busy", false) and not main.curated_booting and msg != ""
	_busy_back.visible = failed
	_busy_label.text = main.boot_status if main.boot_status != "" else (msg if failed else "Building the planet: terrain, then a few years of climate...")
	if not state.get("has_planet", false):
		return
	var p: Dictionary = state["params"]
	var limits: Dictionary = state.get("limits", DEFAULT_LIMITS)
	if limits != _limits or main.in_ages() != _limits_aged:
		_limits = limits
		_limits_aged = main.in_ages()
		_apply_limits(state.get("developer_mode", false))
	_sync_slider("zone", _zone_to(p["zone_distance_au"]), "%.2f AU" % p["zone_distance_au"])
	_sync_slider("ratio", p["orbit_ratio"], "%.2f × zone" % p["orbit_ratio"])
	_sync_slider("ecc", p["eccentricity"], "%.3f" % p["eccentricity"])
	_sync_slider("tilt", p["axial_tilt_deg"], "%.1f°" % p["axial_tilt_deg"])
	_sync_slider("day", _day_to(p["day_length_hours"]), _format_hours(p["day_length_hours"]))
	_sync_slider("radius", p["radius_km"], "%.0f km (%.2f × Earth)" % [p["radius_km"], p["radius_km"] / 6371.0])
	_sync_slider("ocean", p["ocean_level_m"], "%+.0f m" % p["ocean_level_m"])
	_locked.set_pressed_no_signal(p["tidally_locked"])
	_sliders["day"].editable = not p["tidally_locked"] and _day_limits().y > _day_limits().x and not main.in_ages()

	var speed_names: PackedStringArray = state.get("speed_names", SimCore.speed_names())
	var speed_name: String = speed_names[clampi(int(state["speed_index"]), 0, speed_names.size() - 1)]
	# Part 2's slow speeds count the planet's own day unless the Earth setting is on.
	if state.get("locked", false) and int(state["speed_index"]) < 5 and bool(state.get("earth_units", false)):
		speed_name = speed_name.replace("1 ", "1 Earth ")
	_show_pace(speed_name, float(state.get("speed_years_per_second", 0.0)),
		float(state.get("achieved_years_per_second", -1.0)), bool(state.get("paused", false)))
	(_pause_button.get_meta("icon") as UiIcons.IconView).set_kind("play" if state["paused"] else "pause")
	_sync_jump_controls(state)
	_clock.text = _clock_text(state)
	_readout.text = _readout_text(state)
	toolbox.sync(state)
	var refusal := String(state.get("shaping", {}).get("refusal", ""))
	if refusal != _refusal and refusal != "":
		flash(refusal)
	_refusal = refusal
	var limited: bool = state.get("stroke_limited", false)
	if limited and not _was_limited:
		flash("Limited by gravity")
	_was_limited = limited
	var t := Time.get_ticks_usec()
	# The atmosphere's chart: only when it is on screen, and at most twice a second.
	if _history.is_visible_in_tree() and Time.get_ticks_msec() - _history_ms >= 500:
		_history_ms = Time.get_ticks_msec()
		_history.show_history(main.sim.get_history())
	t = main._prof("hud_chart", t)
	if not state.get("busy", false) and int(state.get("planet_serial", -1)) == main._planet_wanted:
		hardships.update_survey(state.get("hardships", {}))
	_update_fate(state)
	_refresh_moon()
	t = main._prof("hud_part1", t)
	if state.get("annual_climate", false) != _legend_annual:
		on_overlay_changed(_legend_overlay)
	_sync_part(state)
	_sync_interrupt_banner(state)
	main._prof("hud_part2", t)


# Before the age of life the workspace holds the planet's controls; after it the
# planet is locked (the core ignores them too) and the people's pages take over.
func _sync_part(state: Dictionary) -> void:
	var is_locked: bool = state.get("locked", false)
	if is_locked != _locked_shown:
		_locked_shown = is_locked
		part2.visible = is_locked
		_skip_button.visible = is_locked
		_attention_button.visible = is_locked
		if not is_locked:
			_jump_button.visible = false
			_jump_stop_button.visible = false
		on_overlay_changed(_legend_overlay)
	shell.sync(state)
	if is_locked:
		part2.update(state)
		main.history_panel.refresh()
		main.chronicles_panel.refresh()


func on_part2_started() -> void:
	_sync_part(_state)


func on_rain_changed() -> void:
	if part2.visible:
		part2.update(_state, true)


# Sprint 9: time stopped for something in the people's history. No banner:
# the view glides to the place, a pin marks it (an icon and a word or two;
# the pointer on it says what happened), and the time bar shows why time
# stopped. War's beginning gets its own short notice (Part2Hud).
const INTERRUPT_PINS := [
	["warning", "Trouble coming", Color(1.0, 0.62, 0.2)],
	["hunger", "Hunger", Color(0.95, 0.36, 0.28)],
	["people", "On the move", Color(0.75, 0.85, 1.0)],
	["mana", "Mana", Color(0.72, 0.62, 1.0)],
	["village", "New land", Color(0.75, 0.85, 1.0)],
	["farm", "First harvest", Color(0.62, 0.90, 0.70)],
	["split", "A people apart", Color(0.75, 0.85, 1.0)],
	["met", "Peoples meet", Color(0.92, 0.86, 0.70)],
	["story", "A story", Color(0.85, 0.75, 1.0)],
	["raid", "Raiders may come", Color(1.0, 0.55, 0.35)],
	["raid", "Raid", Color(0.95, 0.36, 0.28)],
	["war", "War", Color(1.0, 0.42, 0.32)],
	["peace", "Peace", Color(0.62, 0.90, 0.70)],
	["belief", "Knowledge travels", Color(0.62, 0.90, 0.66)],
	["volcano", "The ground breaks", Color(1.0, 0.42, 0.25)],
	["volcano", "The ground stirs", Color(1.0, 0.70, 0.35)],
]


func on_interrupt(it: Dictionary) -> void:
	var kind: int = clampi(int(it.get("kind", 0)), 0, INTERRUPT_PINS.size() - 1)
	var pin: Array = INTERRUPT_PINS[kind]
	var text := String(it.get("text", ""))
	_stopped_icon.set_kind(pin[0], pin[2])
	_stopped_icon.tooltip_text = "%s: %s" % [pin[1], text] if text != "" else pin[1]
	_stopped_icon.visible = true
	_interrupt_paused = it.get("paused", false)
	# A stop holds the icon while time waits (and a moment for the pause to
	# land); a slowdown, a few seconds.
	_stopped_until = Time.get_ticks_msec() + (1500 if _interrupt_paused else 6000)
	if it.get("has_place", false) and kind not in [0, 1, 9, 10]:
		var dir: Vector3 = it.get("direction", Vector3.ZERO)
		if kind != 11:  # a war has its own mark on the land
			main.society_view.add_pin(dir, pin[0], pin[1], text, pin[2])
		# News That Scales: never move the camera on its own. Click the feed or
		# map pin to look there.
	if part2.visible:
		part2.on_interrupt(it, pin)


# Time stopped (or slowed) last; the icon goes once time runs again.
var _interrupt_paused := true
var _stopped_until := 0


func _sync_interrupt_banner(state: Dictionary) -> void:
	# Time slowed (not stopped) for it: the icon stays a few seconds.
	if _stopped_icon.visible and not state.get("paused", true) and Time.get_ticks_msec() > _stopped_until:
		_stopped_icon.visible = false


func hide_interrupt() -> void:
	_stopped_icon.visible = false


func _sync_slider(key: String, value: float, text: String) -> void:
	if _dragging.get(key, false) or _pending.size() > 0:
		return
	var s := _sliders[key] as HSlider
	var label := _value_labels[key] as Label
	var old: Tween = _slider_tweens.get(key)
	var target := clampf(value, s.min_value, s.max_value)
	if old and old.is_valid():
		if is_equal_approx(_slider_targets.get(key, NAN), target):
			return
		old.kill()
	var span := s.max_value - s.min_value
	if UiMotion.reduced() or span <= 0.0 or absf(target - s.value) < span * 0.01 or not s.is_visible_in_tree():
		s.set_value_no_signal(value)
		label.text = text
		return
	_slider_targets[key] = target
	# The number travels with the knob: the formatter shows the value
	# passing by, and the simulation's own text lands with the knob.
	var fmt: Callable = _slider_formats.get(key, Callable())
	var tw := s.create_tween().set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	tw.tween_method(func(v: float):
		s.set_value_no_signal(v)
		if fmt.is_valid():
			label.text = fmt.call(v), s.value, target, 0.22)
	tw.tween_callback(func(): label.text = text)
	_slider_tweens[key] = tw


func _clock_text(state: Dictionary) -> String:
	var o: Dictionary = state["orbit"]
	var year_years: float = o["year_days"] / 365.25
	var t: float = state["time_years"]
	if state.get("annual_climate", false) and not state.get("locked", false):
		# Geological speeds: keep the bar concise so it never truncates at 1080p; put detail in the tooltip.
		var slowed := "Day, seasons and eruptions shown slowed." if state.get("events", {}).get("slowed", false) else "Day and seasons shown slowed."
		if _clock != null:
			_clock.tooltip_text = "%s · annual mean.\n%s" % [Game.format_age(t), slowed]
		return "%s  ·  annual mean" % Game.format_age(t)
	var year := int(floor(t / year_years)) + 1
	var day := int(fmod(t, year_years) / year_years * o["year_days"]) + 1
	var ls: float = o["solar_longitude_deg"]
	var season: String = SEASONS[clampi(int(ls / 90.0), 0, 3)]
	if state["params"]["axial_tilt_deg"] < 0.5:
		season = "no tilt"
	var text := "Year %d  ·  day %d  ·  %s" % [year, day, season]
	if state.get("locked", false):
		# Part 2 counts the species' own years; the planet's age is in the history.
		var sp: Dictionary = state.get("species", {})
		# Sprint 12 (decision 4): the era clock, the planet's years since the
		# emergence, exact at any speed; Earth years with that setting.
		var era: float = float(state.get("era_years", 0.0))
		var who: String = ("the " + String(sp["name"])) if String(sp.get("name", "")) != "" else "the first tool users"
		var their: String = Part2Hud.SEASON_NAMES[clampi(int(state.get("society", {}).get("season_of_year", 0)), 0, 3)]
		# Their own season, in their own hemisphere: not the planet's northern one.
		var word := Game.part2_year_word()
		var full_date := "%s %d of %s  ·  %s" % [word.substr(0, 1).to_upper() + word.substr(1), Game.part2_year(era), who, their]
		var tight: bool = (shell.active and shell.size.x < 1820.0) or ShellTheme.text_scale > 1.05
		text = "%s %d  ·  %s" % [word.substr(0, 1).to_upper() + word.substr(1), Game.part2_year(era), their] if tight else full_date
		if _clock != null:
			_clock.tooltip_text = full_date + "\nWhen the real day or year passes too fast to follow, the globe shows them slowed."
		# Sprint 11 (playtest): at a day a second or slower, the day of the year and the hour.
		# (Dec 7: the slow speeds count the planet's own day, so the test is the speed, not Earth time.)
		if int(state.get("speed_index", 99)) <= 3:
			var day_hours: float = maxf(float(state["params"].get("day_length_hours", 24.0)), 0.1)
			# The hour from the emergence's (its age resolves it well enough) plus the era's.
			var hours: float = fposmod(float(sp.get("emerged_years", 0.0)) * 365.25 * 24.0, day_hours) + era * float(o["year_days"]) * 24.0
			var of_day := fposmod(hours / day_hours, 1.0) * day_hours
			var day_of_year := int(fposmod(era, 1.0) * float(o["year_days"])) + 1
			text += "  ·  day %d, %02d:%02d" % [day_of_year, int(of_day), int(fposmod(of_day, 1.0) * 60.0)]
	if main.illustrative_sky and not state.get("locked", false) and (not shell.active or shell.size.x >= 1820.0):
		text += "  ·  slowed sky"
	return text


func _readout_text(state: Dictionary) -> String:
	var o: Dictionary = state["orbit"]
	var phys: Dictionary = state["physics"]
	var atmo: Dictionary = state["atmosphere"]
	var cl: Dictionary = state["climate"]
	var partial: Dictionary = atmo["partial_bar"]
	var solar: float = o["solar_day_hours"]
	var lines := []
	lines.append("Presets: %s" % state.get("difficulty", ""))
	lines.append("Year %s, solar day %s" % [_format_hours(o["year_days"] * 24.0), "none (tidally locked)" if solar < 0.0 else _format_hours(solar)])
	lines.append("Sunlight %.2f × Earth's (now %.0f W/m²)" % [o["sunlight_relative"], o["flux_now_wm2"]])
	lines.append("Gravity %.1f m/s², escape %.1f km/s" % [phys["gravity_ms2"], phys["escape_velocity_kms"]])
	# CO2 is a trace gas, so it reads as parts per million of the air.
	var co2_ppm: float = 1e6 * partial.get("carbon_dioxide", 0.0) / maxf(atmo["total_bar"], 1e-9)
	lines.append("Air %.2f bar (N₂ %.2f, O₂ %.2f), CO₂ %.0f ppm" % [atmo["total_bar"], partial.get("nitrogen", 0.0),
		partial.get("oxygen", 0.0), co2_ppm])
	lines.append("%.1f °C now, %.1f °C over a year · %.0f%% sea" % [cl["global_mean_temperature_c"],
		cl.get("annual_mean_temperature_c", cl["global_mean_temperature_c"]), cl["ocean_share"] * 100.0])
	if Game.dev("dev_readout"):
		# Developer mode: the grid and the simulation's own timings.
		lines.append("Grid: level %d (%d cells), climate level %d" % [state["grid_level"], state["cell_count"], state["climate_level"]])
		var t: Dictionary = state["timings"]
		lines.append("Sim: tick %.1f ms (climate %.1f, terrain %.1f), snapshot %.1f ms" % [t["tick_ms"],
			t["climate_ms"], t["terrain_ms"], t["publish_ms"]])
		lines.append("Undo: %d steps, redo %d" % [state.get("undo_count", 0), state.get("redo_count", 0)])
	return "\n".join(lines)


# --- Overlays and legends ---------------------------------------------------------------

func on_overlay_changed(index: int) -> void:
	_legend_overlay = index
	_legend_annual = _state.get("annual_climate", false)
	var when := "annual mean" if _legend_annual else "current"
	for c in layers.legend.get_children():
		layers.legend.remove_child(c)
		c.queue_free()
	if Globe.is_society(index):
		SocietyLegend.build(layers.legend, index - Globe.SOCIETY, main)
	match index:
		0:
			pass
		1:
			_gradient_legend(Palette.TEMPERATURE_STOPS, Palette.TEMPERATURE_COLORS, "°C, " + when)
		2:
			_gradient_legend(Palette.RAIN_STOPS, Palette.RAIN_COLORS, "mm per year, " + when + " rate")
		3:
			_biome_legend()
		4:
			_word_legend([["from the east", Color(0.35, 0.80, 0.80)], ["from the west", Color(0.95, 0.60, 0.30)]])
		5:
			_gradient_legend([0.0, 100.0], [Color(0.05, 0.08, 0.12), Color(1, 1, 1)], "% ice or snow")
		6:
			_currents_legend()
		8:
			_word_legend([["ridge", Color(0.35, 0.85, 0.95)], ["rift", Color(0.95, 0.85, 0.35)],
				["diving plate", Color(0.92, 0.28, 0.55)], ["collision", Color(0.78, 0.48, 0.25)],
				["sliding", Color(0.92, 0.92, 0.92)], ["volcano", Color(0.45, 0.03, 0.02)], ["plume", Color(1.0, 0.62, 0.10)]])
		9:
			_knowledge_legend()
	layers.on_overlay(index)
	toolbox.on_overlay(index)


# Capabilities You Can See: the knowledge layer's legend. A choice of what to
# show (each piece of knowledge some place has had), then when and where it
# came first, how far it has gone, and the years its colours and lines stand for.
func _knowledge_legend() -> void:
	var info: Array = main.knowledge_info
	var pick := OptionButton.new()
	ShellTheme.set_font_size(pick, ShellTheme.SMALL)
	var seen_any := false
	for e in info:
		if not e.get("seen", true):
			continue
		seen_any = true
		var places := int(e.get("places", 0))
		var using_now := int(e.get("using_now", 0))
		var shown_count := using_now if int(e["id"]) < info.size() - 2 and using_now > 0 else places
		var tag := "none yet" if shown_count == 0 else ("%d using now" % using_now if int(e["id"]) < info.size() - 2 and using_now > 0 else "%d %s" % [places, "place" if places == 1 else "places"])
		pick.add_item("%s (%s)" % [String(e["name"]), tag], int(e["id"]))
		if int(e["id"]) == main.knowledge_shown:
			pick.select(pick.item_count - 1)
	if not seen_any:
		_legend_note("No one has discovered any capability yet.")
		return
	pick.item_selected.connect(func(i: int): main.show_knowledge(pick.get_item_id(i)))
	layers.legend.add_child(pick)
	var shown: Dictionary = {}
	for e in info:
		if int(e["id"]) == main.knowledge_shown and e.get("seen", true):
			shown = e
	if shown.is_empty() and pick.item_count > 0:
		var first_id := pick.get_item_id(0)
		for e in info:
			if int(e["id"]) == first_id:
				shown = e
	if not shown.has("first_years"):
		_legend_note("No one has this yet.")
		return
	var first := float(shown["first_years"])
	var last := maxf(float(shown.get("latest_years", first)), first + 1.0)
	var y0 := Game.part2_year(first)
	var y1 := Game.part2_year(last)
	_legend_note("First: %s, %s, year %d" % [String(shown.get("first_people", "")), String(shown.get("first_place", "")), y0])
	if int(shown["id"]) < info.size() - 2:  # the capabilities; sailing and bridges are not a village's to use
		var now_n := int(shown["using_now"])
		var ever_n := int(shown.get("places", now_n))
		var extra := " (%d places ever)" % ever_n if ever_n > now_n else ""
		_legend_note("%s it now%s" % [Part2Hud.count(now_n, "village uses", "villages use"), extra])
	var mid := Game.part2_year(0.5 * (first + last))
	_gradient_legend([float(y0), float(mid), float(y1)], [Color(0.16, 0.20, 0.58), Color(0.20, 0.62, 0.62), Color(0.98, 0.80, 0.30)],
			"%s it arrived" % Game.part2_year_word())
	_legend_note("A line at each %d %ss; lighter where a village had it first; grey where it has not reached" % [
			int(Game.part2_years(main.knowledge_step(last - first))), Game.part2_year_word()])


func _word_legend(items: Array) -> void:
	var row := GridContainer.new()
	row.columns = 6 if items.size() > 4 else items.size() * 2
	row.add_theme_constant_override("h_separation", 8)
	for it in items:
		var sw := ColorRect.new()
		sw.color = it[1]
		sw.custom_minimum_size = Vector2(14, 14)
		sw.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		row.add_child(sw)
		var l := Label.new()
		l.text = it[0]
		ShellTheme.set_font_size(l, ShellTheme.SMALL)
		row.add_child(l)
	layers.legend.add_child(row)


func _legend_note(text: String) -> void:
	var l := Label.new()
	l.text = text
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	ShellTheme.set_font_size(l, ShellTheme.SMALL)
	layers.legend.add_child(l)


func _gradient_legend(stops: Array, colors: Array, unit: String) -> void:
	var g := Gradient.new()
	var lo: float = stops[0]
	var hi: float = stops[stops.size() - 1]
	g.offsets = PackedFloat32Array(stops.map(func(s): return (s - lo) / (hi - lo)))
	g.colors = PackedColorArray(colors)
	var tex := GradientTexture1D.new()
	tex.gradient = g
	var rect := TextureRect.new()
	rect.texture = tex
	rect.stretch_mode = TextureRect.STRETCH_SCALE
	rect.custom_minimum_size = Vector2(300, 12)
	layers.legend.add_child(rect)
	var labels := HBoxContainer.new()
	for s in stops:
		var l := Label.new()
		l.text = "%.0f" % s
		ShellTheme.set_font_size(l, ShellTheme.MIN_FONT)
		l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		labels.add_child(l)
	var u := Label.new()
	u.text = unit
	ShellTheme.set_font_size(u, ShellTheme.SMALL)
	labels.add_child(u)
	layers.legend.add_child(labels)


# Ocean currents: the heat a current brings, cold blue to warm red-orange,
# and the streaks that show which way the water flows.
func _currents_legend() -> void:
	var g := Gradient.new()
	g.offsets = PackedFloat32Array([0.0, 0.5, 1.0])
	g.colors = PackedColorArray([Palette.CURRENTS["cold"], Palette.CURRENTS["calm"], Palette.CURRENTS["warm"]])
	var tex := GradientTexture1D.new()
	tex.gradient = g
	var rect := TextureRect.new()
	rect.texture = tex
	rect.stretch_mode = TextureRect.STRETCH_SCALE
	rect.custom_minimum_size = Vector2(300, 12)
	layers.legend.add_child(rect)
	var labels := HBoxContainer.new()
	for word in ["cold current", "drift", "warm current"]:
		var l := Label.new()
		l.text = word
		ShellTheme.set_font_size(l, ShellTheme.MIN_FONT)
		l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER if word == "drift" else (
			HORIZONTAL_ALIGNMENT_RIGHT if word == "warm current" else HORIZONTAL_ALIGNMENT_LEFT)
		labels.add_child(l)
	layers.legend.add_child(labels)


func on_view_changed() -> void:
	layers.refresh()


func _biome_legend() -> void:
	var names: PackedStringArray = SimCore.biome_names()
	var grid := GridContainer.new()
	grid.columns = 2
	for i in names.size():
		var row := HBoxContainer.new()
		var sw := ColorRect.new()
		sw.color = Palette.BIOME_COLORS[i]
		sw.custom_minimum_size = Vector2(14, 14)
		row.add_child(sw)
		var l := Label.new()
		l.text = names[i]
		ShellTheme.set_font_size(l, ShellTheme.SMALL)
		row.add_child(l)
		grid.add_child(row)
	layers.legend.add_child(grid)


# --- The place looked at --------------------------------------------------------------------

# Worldbuilding (and developer mode): the page of the district selected (shell/cell_page.gd).
func show_inspector(visible_now: bool) -> void:
	main.sim.set_watched_cell(main.selected_cell if visible_now else -1)
	if visible_now:
		shell.open("cell", {"cell": main.selected_cell}, "replace" if shell.showing() == "cell" else "push")
	elif shell.showing() == "cell":
		shell.back()


func toggle_minimaps() -> void:
	layers.toggle()


# --- Misc -------------------------------------------------------------------------------------

func flash(text: String) -> void:
	if _flash.has_meta("tween"):
		var old: Tween = _flash.get_meta("tween")
		if old and old.is_valid():
			old.kill()
		_flash.remove_meta("tween")
	_flash.remove_meta("fading")
	var appearing := _flash.text == "" or _flash.modulate.a < 1.0
	_flash.text = text
	_flash.visible = not text.is_empty()
	_flash_until = Time.get_ticks_msec() + 4000
	if appearing:
		_flash.modulate.a = 0.0
		var tw := _flash.create_tween().set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
		tw.tween_property(_flash, "modulate:a", 1.0, 0.18)
		_flash.set_meta("tween", tw)


func help_shown() -> bool:
	return UiMotion.is_shown(_help)


func toggle_help() -> void:
	var show := not UiMotion.is_shown(_help)
	if show:
		Game.onboarding.note_help()
		_replay_guide.visible = shell.guide.available()
		if _help_search != null:
			_help_search.custom_minimum_size.x = roundf(380.0 * ShellTheme.text_scale)
		_fill_help()
	UiMotion.show_if(_help, show)
	if show and _help_search != null:
		_help_search.grab_focus.call_deferred()
		_help_search.select_all()


func toggle_day_night() -> void:
	day_night_enabled = not day_night_enabled
	flash("Day-night shading " + ("on" if day_night_enabled else "off"))


func on_settings_changed() -> void:
	# Developer mode changes the readouts; the limits follow with the next snapshot.
	if _state.get("has_planet", false):
		_readout.text = _readout_text(_state)


# The time bar's speed: the speed chosen, and beside it, when a large world can't keep up, the pace time
# really keeps (in amber). Hysteresis keeps the label from flickering around the threshold.
func _show_pace(speed_name: String, wanted: float, achieved: float, paused: bool) -> void:
	var behind := not paused and wanted >= 1.0 and achieved >= 0.0
	if behind:
		behind = achieved < (0.9 if _pace_behind else 0.8) * wanted
	_pace_behind = behind
	if not behind:
		_speed_label.text = speed_name
		_speed_label.remove_theme_color_override("font_color")
		_speed_label.tooltip_text = "%s: %s. Click to choose a speed." % ["Chosen, time stopped" if paused else "Chosen and kept", speed_name]
		return
	_speed_label.text = "%s · now %s" % [speed_name.trim_suffix("/s"), _pace_text(achieved)]
	_speed_label.add_theme_color_override("font_color", PACE_BEHIND_COLOUR)
	_speed_label.tooltip_text = "Chosen: %s. The world is too busy to keep that pace: time is running at %s years a second." % [
		speed_name, _pace_text(achieved)]


# What each of the people's speeds is good for, by index (SimCore.society_rules).
const SPEED_USES := ["linger: watch a scene while history barely moves", "a day in a day of play", "a day in a few seconds", "a day a second", "a week a second",
	"watch the seasons turn", "a lifetime in a minute", "generations go by", "a century in ten seconds", "a century in three seconds"]


func _fill_speed_menu() -> void:
	var pop := _speed_label.get_popup()
	pop.clear()
	var names: PackedStringArray = _state.get("speed_names", SimCore.speed_names())
	var locked: bool = _state.get("locked", false)
	var earth := locked and bool(_state.get("earth_units", false))
	pop.add_item("Resume" if _state.get("paused", false) else "Stop time", 100)
	pop.add_separator()
	for i in mini(names.size(), main.max_speed_index() + 1):
		var said: String = names[i].replace("1 ", "1 Earth ") if earth and i < 5 else names[i]
		if locked and i < SPEED_USES.size():
			said += "  ·  " + SPEED_USES[i]
		pop.add_radio_check_item(said, i)
		pop.set_item_checked(pop.get_item_index(i), i == int(_state.get("speed_index", -1)))
	if locked and not main.managing():
		pop.add_separator("Events stop time")
		for i in Game.WATCH_STOPS.size():
			pop.add_radio_check_item(Game.WATCH_STOPS[i], 200 + i)
			pop.set_item_checked(pop.get_item_index(200 + i), i == int(Game.settings.get("watch_stops", 0)))


func _pick_speed(id: int) -> void:
	if id >= 200:
		Game.set_setting("watch_stops", id - 200)
		return
	if id == 100:
		main.toggle_pause()
		return
	main.set_speed(id)


# Lightweight per-frame progress while a Time Jump runs (no heavy snapshot rebuilds).
func on_jump_progress(state: Dictionary) -> void:
	_state = state
	_clock.text = _clock_text(state)
	_sync_jump_controls(state)
	shell.on_jump_progress(state)


func _sync_jump_controls(state: Dictionary) -> void:
	var is_locked: bool = state.get("locked", false)
	var j: Dictionary = state.get("society", {}).get("jump", {})
	var is_jumping: bool = is_locked and bool(j.get("running", false))
	_slower_button.disabled = is_jumping
	_faster_button.disabled = is_jumping
	_skip_button.disabled = is_jumping
	if not is_locked:
		_jump_button.visible = false
		_jump_stop_button.visible = false
		return
	var earned: bool = bool(main.mode_rules().get("earned_jump", false))
	var can: bool = bool(j.get("can", false))
	if is_jumping:
		_jump_button.visible = false
		_jump_stop_button.visible = true
		_speed_label.text = "Time Jump"
		_speed_label.add_theme_color_override("font_color", ShellTheme.ACCENT)
		var rate := float(j.get("years_per_second", 0.0))
		_speed_label.tooltip_text = ("Jumping ahead at %.1f years a second. Click Stop jump or press Space to pause here." % rate) if rate > 0.05 \
			else "Jumping ahead at full simulation speed. Click Stop jump or press Space to pause here."
		return
	_jump_stop_button.visible = false
	if not _jump_menu_built or _jump_menu_earned != earned:
		_jump_menu_built = true
		_jump_menu_earned = earned
		var pop := _jump_button.get_popup()
		pop.clear()
		if earned:
			pop.add_item("Jump 30 years (earned)", 30)
		else:
			pop.add_item("Jump 10 years", 10)
			pop.add_item("Jump 30 years (a generation)", 30)
			pop.add_item("Jump 100 years", 100)
		pop.add_separator()
		pop.add_item("Open Generations…" if main.managing() else "What changed last time…", 0)
	_jump_button.visible = (not earned) or can
	_jump_button.disabled = not can
	_jump_button.text = "Jump 30y" if earned else "Jump"
	_jump_button.tooltip_text = "Jump forward 10, 30 or 100 years at full simulation speed. Time pauses at the end with a summary." if not earned and can \
		else ("Take your earned 30-year jump" if earned and can else String(j.get("why", "Time Jump is unavailable right now")))


static func _pace_text(years: float) -> String:
	if years >= 100.0:
		return String.num_int64(roundi(years))
	if years >= 10.0:
		return "%.0f" % years
	return "%.1f" % years
