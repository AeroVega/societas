# Heads-up display: planet controls, time controls, overlays and legends,
# sculpting tools, the cell inspector and the help overlay. Everything the
# player changes goes to the simulation as a command through main.gd; every
# number shown comes from the latest snapshot.
extends Control

const PANEL_WIDTH := 350
const FONT_SIZE := 15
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
var _speed_label: Label
var _pace_behind := false  # the label shows the pace kept, not the speed chosen
const PACE_BEHIND_COLOUR := Color(1.0, 0.72, 0.3)
var _history_ms := 0
var _pause_button: Button
var _overlay_buttons: Array[Button] = []
var _view_buttons := {}   # setting key -> CheckBox: show or hide the sun, the moon, the clouds
var _brush_buttons: Array[Button] = []
var _brush_size: HSlider
var _brush_size_label: Label
var _brush_strength: HSlider
var _brush_strength_label: Label
var _legend: VBoxContainer
var _inspector: PanelContainer
var _inspector_body: VBoxContainer
var _help: PanelContainer
var _help_box: VBoxContainer
var _busy: PanelContainer
var _busy_label: Label
var _busy_back: Button
var _flash: Label
var _undo_button: Button
var _redo_button: Button
var _relief_note: Label
var _was_limited := false
var _flash_until := 0
var _state: Dictionary = {}
var _inspector_dirty := false
var minimaps: MinimapPanel
# The planet's fate and its water.
var _fate_sign: Label
var _water_label: Label
var _act_buttons: Array[Button] = []
var _plate_buttons: Array[Button] = []
var _plate_note: Label
var _plate_hint: Label
var _act_note: Label
var _ocean_row: Array[Control] = []
var _alarm: PanelContainer
var _moon_box: VBoxContainer
var _moon_design: VBoxContainer
var _moon_text: Label
var _moon_strike: Button
var _alarm_title: Label
var _alarm_text: Label
var _alarm_revert: Button
var _place_tween: Tween

var hardships: Node

# Part 2 (sprint 5).
var part2: Part2Hud
var shell: GameShell             # whole-game UI: the shell Chronicles is played through
var _time_panel: PanelContainer
var _bar_end: Array[Control] = []  # the time bar's help and menu
var _part1_boxes: Array[VBoxContainer] = []
var _commit_button: Button
var _subtitle: Label
var _locked_shown := false
var _skip_button: Button
var _attention_button: MenuButton
var _hide_hud_button: Button
var _stopped_icon: UiIcons.IconView
const CLOCK_WIDTH := 430          # sprint 11: the date's fixed width in the time bar
var time_row: HBoxContainer       # the time bar's row (its width is checked by the flow test)
var compass: Compass              # sprint 11: north, south, east and west on screen
var continent_map: ContinentMap   # sprint 11: the land around the view, in the corner (Part 2)
var _overlay_panel: PanelContainer


func setup(main_node: Node) -> void:
	main = main_node
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	theme = Game.theme
	_build_left_panel()
	_build_time_bar()
	_build_overlay_bar()
	_build_inspector()
	_build_help()
	_build_busy()
	_flash = Label.new()
	_flash.add_theme_color_override("font_color", Color(1, 0.95, 0.75))
	_flash.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	_flash.offset_left = -640
	_flash.offset_right = -20
	_flash.offset_top = -196  # above the overlay bar and the ripple line
	_flash.offset_bottom = -164
	_flash.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_flash.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	_flash.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_flash.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_flash.add_theme_stylebox_override("normal", UiTheme._box(Color("101925ed"), Color("ffd18b70"), 5))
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
	shell = GameShell.new()
	add_child(shell)
	shell.setup(main)
	minimaps = MinimapPanel.new()
	add_child(minimaps)
	minimaps.setup(main)
	minimaps.layout_changed.connect(_place_inspector.bind(true))
	_place_inspector()
	main.snapshot_applied.connect(_on_snapshot)
	on_overlay_changed(0)
	on_brush_changed()


# --- Builders ---------------------------------------------------------------------

func _panel(anchor: int) -> PanelContainer:
	var p := PanelContainer.new()
	add_child(p)
	p.set_anchors_and_offsets_preset(anchor, Control.PRESET_MODE_MINSIZE, 12)
	return p


func _heading(parent: Control, text: String) -> void:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", FONT_SIZE + 2)
	l.add_theme_color_override("font_color", Color(0.98, 0.85, 0.55))
	parent.add_child(l)


func _note(parent: Control, text: String) -> Label:
	var l := Label.new()
	l.text = text
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	l.add_theme_font_size_override("font_size", FONT_SIZE - 2)
	l.add_theme_color_override("font_color", Color(0.65, 0.68, 0.74))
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
	value_label.add_theme_color_override("font_color", Color(0.75, 0.85, 1.0))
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


# Sprint 9: Part 1's panel no longer scrolls. What a player needs at every
# moment stays on top (the way into the age of life and the hardship readings).
# Controls sit in five sections, one shown at a time,
# each picked by an icon; explanations moved into tooltips. Part 2 hides the
# panel: its own interface is Part2Hud.
const SECTIONS := [["life", "Hardships and their maps"], ["orbit", "Star and orbit"],
	["planet", "The planet: size, water, readings and the air over time"], ["sculpt", "Sculpt the land"],
	["acts", "Acts and the moon"]]
var _left: PanelContainer
var _sections: Array[VBoxContainer] = []
var _section_buttons: Array[Button] = []


func _build_left_panel() -> void:
	var panel := _panel(Control.PRESET_TOP_LEFT)
	_left = panel
	panel.offset_left = 12
	panel.offset_top = 12
	panel.custom_minimum_size = Vector2(PANEL_WIDTH, 0)
	var box := VBoxContainer.new()
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.add_theme_constant_override("separation", 8)
	panel.add_child(box)
	_subtitle = Label.new()  # kept for the flow of _sync_part; not shown
	_subtitle.visible = false
	box.add_child(_subtitle)

	# Part 2 (sprint 9): its own interface, over the whole screen.
	part2 = Part2Hud.new()
	add_child(part2)
	part2.setup(main)
	part2.visible = false

	var outer := box
	box = VBoxContainer.new()
	box.add_theme_constant_override("separation", 8)
	outer.add_child(box)
	_part1_boxes.append(box)
	_commit_button = _button(box, "Begin the age of life…", func(): main.commit_panel.open())
	_commit_button.custom_minimum_size = Vector2(0, 40)
	_commit_button.tooltip_text = "Lock the planet, follow life ashore and look for a chance to shelter wildlife before the first tool users appear."

	var summary := VBoxContainer.new()
	box.add_child(summary)
	_fate_sign = _note(box, "")
	_fate_sign.add_theme_color_override("font_color", UiTheme.WARN)
	_fate_sign.visible = false

	# The sections, one at a time.
	var tabs := HBoxContainer.new()
	tabs.add_theme_constant_override("separation", 4)
	box.add_child(tabs)
	var group := ButtonGroup.new()
	for i in SECTIONS.size():
		var b := UiIcons.button(SECTIONS[i][0], SECTIONS[i][1], func(): _show_section(i), "", 20.0)
		b.toggle_mode = true
		b.button_group = group
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		tabs.add_child(b)
		_section_buttons.append(b)
		var sec := VBoxContainer.new()
		sec.add_theme_constant_override("separation", 6)
		box.add_child(sec)
		_sections.append(sec)
	hardships = HardshipPanel.new()
	add_child(hardships)
	hardships.setup(main, summary, _sections[0])
	box = _sections[1]

	# Star and orbit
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

	# Planet
	box = _sections[2]
	_slider(box, "radius", "Radius", 3389.5, 15927.5, 0.5,
		func(v): return "%.0f km (%.2f × Earth)" % [v, v / 6371.0],
		func(v): _queue_param("radius_km", v), true)
	_slider(box, "ocean", "Ocean level", -4000.0, 4000.0, 10.0,
		func(v): return "%+.0f m" % v,
		func(v): _queue_param("ocean_level_m", v))
	# The sea is no longer a setting in play: acts and processes move it.
	# Developer mode keeps the slider.
	_ocean_row = [_value_labels["ocean"].get_parent(), _sliders["ocean"]]
	_build_water_section(box)
	var air := HBoxContainer.new()
	box.add_child(air)
	_button(air, "Weather rock", func(): main.geological_pulse(main.WEATHERING)).tooltip_text = "Bind up to half the airborne carbon dioxide in rock. Run time to cool the climate. Cannot be undone."
	_button(air, "Release gas", func(): main.geological_pulse(main.OUTGAS)).tooltip_text = "Vent carbon dioxide from the mantle, up to twice the current amount. Run time to warm the climate. Cannot be undone."
	_readout = Label.new()
	_readout.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_readout.add_theme_font_size_override("font_size", FONT_SIZE - 2)
	_readout.add_theme_color_override("font_color", UiTheme.MUTED)
	box.add_child(_readout)
	_history = HistoryChart.new()
	_history.tooltip_text = "Carbon dioxide and temperature over time. At 100,000 years a second or faster, nudge the orbit and watch carbon dioxide answer."
	box.add_child(_history)

	# Sculpt
	box = _sections[3]
	var brush_row := HBoxContainer.new()
	var brush_tips := [
		"Sculpt ({tool_1}): left-drag raises, right-drag lowers ({tool_flip} swaps them)",
		"Smooth ({tool_2}): left-drag smooths, right-drag roughens ({tool_flip} swaps them)",
		"Roughen ({tool_3}): left-drag roughens, right-drag smooths ({tool_flip} swaps them)",
		"Drag ({tool_4}): moves the land with the pointer; right-drag spins the globe",
	]
	for item in [["Sculpt", 0], ["Smooth", 1], ["Roughen", 2], ["Drag", 3]]:
		var kind: int = item[1]
		var b := _button(brush_row, item[0], func(): main.set_brush(kind if main.brush_kind != kind else -1), true)
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		Controls.tip(b, brush_tips[kind] + "
Shift-scroll or {tool_less} {tool_more} size the brush, Ctrl-scroll sets its strength; middle-drag moves the camera.")
		_brush_buttons.append(b)
	box.add_child(brush_row)
	_brush_size = _slider(box, "brush_size", "Brush size", 50.0, 3000.0, 10.0,
		func(v): return "%.0f km" % v,
		func(v): main.brush_radius_km = v)
	_brush_strength = _slider(box, "brush_strength", "Strength", 0.0, 1.0, 0.01,
		func(v): return _strength_text(v),
		func(v): _set_strength(v))
	var undo_row := HBoxContainer.new()
	_undo_button = Controls.caption(_button(undo_row, "", func(): main.undo()), "Undo ({undo})")
	_redo_button = Controls.caption(_button(undo_row, "", func(): main.redo()), "Redo ({redo})")
	box.add_child(undo_row)
	_relief_note = _note(box, "")
	_build_plates_section(box)
	var ages := HBoxContainer.new()
	box.add_child(ages)
	_button(ages, "Erode land", func(): main.geological_pulse(main.ERODE)).tooltip_text = "Run one pulse of river and ice erosion. Sediment settles on plains, in lakes and at the coast. Undo reverses the pulse."
	_button(ages, "Drift plates", func(): main.geological_pulse(main.DRIFT)).tooltip_text = "Move the plates and land by five million years of motion. The clock stays put. Undo restores both."

	# Acts and the moon
	_build_acts_section(_sections[4])
	_show_section(int(Game.settings.get("part1_section", 1)))


func _show_section(i: int) -> void:
	i = clampi(i, 0, _sections.size() - 1)
	for k in _sections.size():
		_sections[k].visible = k == i
		_section_buttons[k].set_pressed_no_signal(k == i)
	if _history and _sections[2].visible:
		_history_ms = 0


# Water and the acts that change it: an icy comet brings water, a volcanic
# age brings carbon dioxide and water vapour for millions of years.
func _build_water_section(box: VBoxContainer) -> void:
	_water_label = Label.new()
	_water_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_water_label.add_theme_font_size_override("font_size", FONT_SIZE - 1)
	box.add_child(_water_label)


func _build_acts_section(box: VBoxContainer) -> void:
	var row := HBoxContainer.new()
	for item in [["Icy comet ({tool_5})", 1], ["Volcanic age ({tool_6})", 2]]:
		var kind: int = item[1]
		var b := _button(row, "", func(): main.set_act(kind if main.act_kind != kind else 0), true)
		Controls.caption(b, item[0])
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		_act_buttons.append(b)
	_act_buttons[0].tooltip_text = "Brings about 25 m of water (the whole planet's worth), leaves a crater and a short warm pulse."
	_act_buttons[1].tooltip_text = "For 3 million years: 15 times the volcanoes' carbon dioxide and some water vapour, and a lava province.\nAges that overlap add up."
	box.add_child(row)
	_act_note = _note(box, "")
	_act_note.add_theme_color_override("font_color", UiTheme.ACCENT)
	_act_note.visible = false
	_build_moon_section(box)


# Restless Ground: the plates under the land. Their edges raise ranges, open
# rifts and ocean floor, and set where volcanoes and earthquakes come. While
# time runs the edges rework the land; each edit can be undone.
const PLATE_TIPS := [
	"Push: drag from a plate toward where it should go (its speed below).\nWhere plates close, ranges, trenches and volcano chains rise; where they part, rifts and ocean floor.",
	"Split: drag along the line where a plate should break in two. The new plate drifts apart from the old.",
	"Weld: click a plate to join it to the neighbour it shares the longest edge with.",
	"Plume: click to start a mantle plume (a hotspot) there, or click one to end it. It builds a volcano and a trail of older islands.",
	"Drag across a plate, then run time. The halves push together to raise mountains on land or volcanic arcs at sea.",
	"Drag across a plate to pull the halves apart. Run time to open a rift on land or a spreading ridge at sea.",
]


func _build_plates_section(box: VBoxContainer) -> void:
	_heading(box, "Plates")
	var row := HBoxContainer.new()
	box.add_child(row)
	for i in PLATE_TIPS.size():
		if i == main.PLATE_RANGE:
			row = HBoxContainer.new()
			box.add_child(row)
		var kind: int = main.PLATE_ACT + i
		var b := _button(row, ["Push", "Split", "Weld", "Plume", "Draw a range", "Open a rift"][i], func(): main.set_act(kind if main.act_kind != kind else 0), true)
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var slot: int = main.slot_of_act(kind)
		Controls.tip(b, PLATE_TIPS[i] + ("\nKey: {tool_%d}" % (slot + 1) if slot >= 0 else ""))
		_plate_buttons.append(b)
	var rules: Dictionary = SimCore.plate_rules()
	_slider(box, "plate_rate", "Push speed", float(rules["min_rate_mm"]), float(rules["max_rate_mm"]), 1.0,
		func(v): return "%.0f mm a year" % v,
		func(v): main.plate_rate_mm = v)
	_sliders["plate_rate"].set_value_no_signal(float(rules["default_rate_mm"]))
	_value_labels["plate_rate"].text = "%.0f mm a year" % float(rules["default_rate_mm"])
	_plate_hint = _note(box, "")
	_plate_hint.add_theme_color_override("font_color", UiTheme.ACCENT)
	_plate_hint.visible = false
	_plate_note = _note(box, "")


func on_plates_changed() -> void:
	if _plate_note == null:
		return
	var info: Dictionary = main.plate_info
	var plates: Array = info.get("plates", [])
	if plates.is_empty():
		_plate_note.text = ""
		return
	var fastest := 0.0
	for p in plates:
		fastest = maxf(fastest, float(p["speed_mm"]))
	_plate_note.text = "%d plates, the fastest %.0f mm a year · %d volcanoes · %d plumes · %d active fault lines" % [
		plates.size(), fastest, info.get("volcanoes", []).size(), info.get("hotspots", []).size(), int(info.get("faults", 0))]


# The moon: designed by the player in the barren-rock era, made by a giant
# impact the core works out; afterwards, what it does for the planet.
func _build_moon_section(box: VBoxContainer) -> void:
	_heading(box, "Moon")
	_moon_box = box
	_moon_design = VBoxContainer.new()
	_moon_design.add_theme_constant_override("separation", 6)
	box.add_child(_moon_design)
	_slider(_moon_design, "moon_mass", "Moon size", 0.2, 2.4, 0.05,
		func(v): return "%.2f × the Moon" % v,
		func(v):
			main.moon_mass = v * 0.0123
			_refresh_moon())
	_slider(_moon_design, "moon_distance", "Distance", 20.0, 90.0, 1.0,
		func(v): return "%.0f planet radii" % v,
		func(v):
			main.moon_distance = v
			_refresh_moon())
	_sliders["moon_mass"].set_value_no_signal(1.0)
	_sliders["moon_distance"].set_value_no_signal(60.0)
	_value_labels["moon_mass"].text = "1.00 × the Moon"
	_value_labels["moon_distance"].text = "60 planet radii"
	_moon_strike = _button(_moon_design, "", func(): main.set_act(3 if main.act_kind != 3 else 0), true)
	Controls.caption(_moon_strike, "Strike: make this moon ({tool_7})")
	_moon_strike.tooltip_text = "Once in Part 1. Click the globe where the impactor strikes."
	_act_buttons.append(_moon_strike)
	_moon_text = _note(box, "")


func _refresh_moon() -> void:
	if _moon_text == null or main.sim == null:
		return
	var f: Dictionary = _state.get("fate", {})
	if f.get("has_moon", false):
		_moon_design.visible = false
		_moon_text.text = "A moon %.2f × the Moon's mass at %.0f planet radii. Its tides are %.1f × Earth's, filling tidal pools along the coasts, and it holds the tilt steady." % [
			f["moon_mass"] / 0.0123, f["moon_distance"], f.get("moon_tide", 0.0)]
		return
	_moon_design.visible = true
	var wander := "No moon: the tilt wanders up to ±8° over millions of years (now %+.0f°), and the tides are the sun's alone." % f.get("tilt_wander_deg", 0.0)
	var d: Dictionary = main.sim.design_moon(main.moon_mass, main.moon_distance)
	_moon_text.text = "%s\nThe impact that would make this moon: a body %.2f × this planet's mass at %.1f km/s, %.0f° from straight down. It would leave a %.0f-hour day, a %.0f° tilt and tides %.1f × Earth's." % [
		wander, d["impactor_mass"], d["speed_kms"], d["angle_deg"], d["day_hours"], d["tilt_deg"], d["tide"]]


func on_act_changed() -> void:
	for i in _act_buttons.size():
		_act_buttons[i].set_pressed_no_signal(main.act_kind == i + 1)
	for i in _plate_buttons.size():
		_plate_buttons[i].set_pressed_no_signal(main.act_kind == main.PLATE_ACT + i)
	# Acts can't be undone: said when one is armed, where the player decides.
	var plate: bool = main.act_kind >= main.PLATE_ACT
	_act_note.visible = main.act_kind > 0 and not plate
	if main.act_kind > 0 and not plate:
		_act_note.text = Controls.text("Click the globe · can't be undone · {cancel} or right-click cancels")
	if _plate_hint:
		_plate_hint.visible = plate
		if plate:
			var edit: int = main.act_kind - main.PLATE_ACT
			_plate_hint.text = PLATE_TIPS[edit] if edit >= main.PLATE_RANGE else ("Drag on the globe" if edit < 2 else "Click the globe")
			_plate_hint.text += Controls.text(" · {undo} undoes · {cancel} puts the tool down")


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
	_water_label.text = _water_text(state)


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
	style.border_color = Color(UiTheme.WARN, 0.75)
	_alarm.add_theme_stylebox_override("panel", style)
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 8)
	_alarm.add_child(col)
	_alarm_title = Label.new()
	_alarm_title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_alarm_title.add_theme_font_size_override("font_size", 26)
	_alarm_title.add_theme_color_override("font_color", UiTheme.WARN)
	col.add_child(_alarm_title)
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
		UiMotion.reveal(_alarm, Vector2(0.5, 0.0))
	elif first:
		flash("Safe point saved")


func _build_time_bar() -> void:
	var panel := _panel(Control.PRESET_CENTER_TOP)
	panel.offset_top = 12
	panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_time_panel = panel
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	panel.add_child(row)
	_pause_button = UiIcons.button("pause", "", func(): main.toggle_pause())
	Controls.tip(_pause_button, "Pause or resume ({pause})")
	row.add_child(_pause_button)
	row.add_child(Controls.tip(UiIcons.button("slower", "", func(): main.set_speed(maxi(_state.get("speed_index", 3) - 1, 0))), "Slower ({speed_down})"))
	_speed_label = Label.new()
	_speed_label.custom_minimum_size = Vector2(110, 0)
	_speed_label.clip_text = true
	_speed_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	_speed_label.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_speed_label.mouse_filter = Control.MOUSE_FILTER_PASS  # its tip explains a pace that falls behind
	row.add_child(_speed_label)
	row.add_child(Controls.tip(UiIcons.button("faster", "", func(): main.set_speed(int(_state.get("speed_index", 3)) + 1)), "Faster ({speed_up})"))
	# Part 2: fast-forward and choose when time pauses.
	_skip_button = UiIcons.button("skip", "", func(): main.run_to_event())
	Controls.tip(_skip_button, "Fast-forward to the next event allowed by the bell settings ({run_to_event})")
	row.add_child(_skip_button)
	_attention_button = MenuButton.new()
	_attention_button.flat = false
	_attention_button.focus_mode = Control.FOCUS_NONE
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
	_clock.custom_minimum_size = Vector2(CLOCK_WIDTH, 0)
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
	_hide_hud_button = UiIcons.button("layers", "", main.toggle_interface)
	Controls.tip(_hide_hud_button, "Hide interface ({toggle_interface})")
	row.add_child(_hide_hud_button)
	time_row = row
	var gap := Control.new()
	gap.custom_minimum_size = Vector2(6, 0)
	row.add_child(gap)
	_bar_end.append(gap)
	row.add_child(Controls.tip(UiIcons.button("help", "", toggle_help), "Help ({help})"))
	row.add_child(Controls.tip(UiIcons.button("menu", "", func(): main.pause_menu.open()), "Menu ({cancel}): save, load, options"))
	_bar_end.append(row.get_child(-2))
	_bar_end.append(row.get_child(-1))


# Whole-game UI: the shell shows the time controls in its own bar while it is
# active (`middle`), with help and the menu at its end (`end`); null gives them back.
func lend_time_bar(middle: Control, end: Control) -> void:
	time_row.reparent(middle if middle else _time_panel, false)
	for c in _bar_end:
		c.reparent(end if end else time_row, false)
	_time_panel.visible = middle == null
	if middle == null:
		_clock.custom_minimum_size.x = CLOCK_WIDTH
		_time_panel.reset_size()


# What each layer shows: on the layer's button, not under the bar.
const OVERLAY_TIPS := [
	"True colour: the planet as it would look from orbit",
	"Temperature",
	"Rainfall: a year's rate",
	"Biomes: what this climate would support",
	"Surface winds. Teal: from the east. Orange: from the west",
	"Sea ice and snow cover",
	"Surface currents: the heat a current brings (warm poleward, cold toward the equator); streaks drift with the water",
	"Hardships: choose what to map in the survey cards",
	"Plates: each plate its own colour, streaks drifting the way it moves; edges by kind; dark red dots volcanoes, orange dots plumes; warm ground shakes",
	"Knowledge: where a capability spread and when, coloured from the first places to the latest, with a line at each front",
]


func _build_overlay_bar() -> void:
	var panel := _panel(Control.PRESET_CENTER_BOTTOM)
	_overlay_panel = panel
	panel.offset_bottom = -12
	panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	panel.grow_vertical = Control.GROW_DIRECTION_BEGIN
	var col := VBoxContainer.new()
	panel.add_child(col)
	var row := HBoxContainer.new()
	for i in Globe.OVERLAYS.size():
		var b := _button(row, Globe.OVERLAYS[i], func(): main.set_overlay(i), true)
		Controls.tip(b, OVERLAY_TIPS[i] + " ({map_view_%d})" % (i + 1))
		_overlay_buttons.append(b)
	# What the view shows besides the planet.
	var gap := Control.new()
	gap.custom_minimum_size = Vector2(14, 0)
	row.add_child(gap)
	for item in [["show_sun", "Sun", "{toggle_sun}: show or hide the sun (its light stays)"],
			["show_moon", "Moon", "{toggle_moon}: show or hide the moon (its tides stay)"],
			["show_clouds", "Clouds", "{toggle_clouds}: show or hide the clouds (ash, haze and steam stay)"]]:
		var key: String = item[0]
		# Check boxes, not tabs: they show or hide, they don't pick a layer.
		var b := CheckBox.new()
		b.text = item[1]
		b.focus_mode = Control.FOCUS_NONE
		Controls.tip(b, item[2])
		b.set_pressed_no_signal(Game.settings[key])
		b.toggled.connect(func(_on): main.toggle_view(key))
		row.add_child(b)
		_view_buttons[key] = b
	col.add_child(row)
	_legend = VBoxContainer.new()
	col.add_child(_legend)


func _build_inspector() -> void:
	_inspector = _panel(Control.PRESET_RIGHT_WIDE)
	_inspector.offset_right = -12
	_inspector.offset_left = -12 - PANEL_WIDTH
	_inspector.offset_top = 12
	_inspector.offset_bottom = -12
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_inspector.add_child(scroll)
	_inspector_body = VBoxContainer.new()
	_inspector_body.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(_inspector_body)
	_inspector.visible = false


func _build_help() -> void:
	_help = _panel(Control.PRESET_CENTER)
	_help.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_help.grow_vertical = Control.GROW_DIRECTION_BOTH
	_help_box = VBoxContainer.new()
	_help.add_child(_help_box)
	_fill_help()
	Game.controls_changed.connect(_fill_help)
	_help.visible = false


# Standard Controls: the help reads the current bindings (scripts/controls.gd),
# so it lists what the keys do now. Two columns: the keys, then the mouse,
# the tool slots and the film.
func _fill_help() -> void:
	for c in _help_box.get_children():
		c.queue_free()
	_heading(_help_box, "Controls")
	var columns := HBoxContainer.new()
	columns.add_theme_constant_override("separation", 36)
	_help_box.add_child(columns)
	var left := VBoxContainer.new()
	var right := VBoxContainer.new()
	columns.add_child(left)
	columns.add_child(right)
	var rows := {}
	for a in Controls.actions():
		var id: String = a[0]
		if id.begins_with("tool_") and id.trim_prefix("tool_").is_valid_int() or id.begins_with("map_view_") and id.trim_prefix("map_view_").is_valid_int():
			continue
		var keys := Controls.keys(id)
		if keys == "":
			continue
		if not rows.has(a[1]):
			rows[a[1]] = []
		rows[a[1]].append([keys, a[2]])
	rows["Views and panels"].push_front([Controls.key("map_view_1") + " … " + Controls.key("map_view_%d" % Globe.OVERLAYS.size()), "Map views: " + ", ".join(Globe.OVERLAYS).to_lower()])
	for group in ["Camera", "Time", "Views and panels"]:
		_help_grid(left, group, rows.get(group, []))
	var slots: Array = []
	for i in Controls.TOOL_BANK:
		var k := Controls.key("tool_%d" % (i + 1))
		if k != "":
			slots.append([k, main.tool_slot_name(i, false) + "   ·   " + main.tool_slot_name(i, true)])
	# Powers That Grow: the second bank holds only the age of life's larger powers, listed on one line.
	var bank: Array = []
	for i in range(Controls.TOOL_BANK, Controls.TOOL_SLOTS):
		var k := Controls.key("tool_%d" % (i + 1))
		if k != "" and main.tool_slot_name(i, true) != "(empty)":
			bank.append("%s %s" % [k, main.tool_slot_name(i, true).to_lower()])
	if not bank.is_empty():
		slots.append(["", "After: " + ", ".join(bank)])
	_help_grid(right, "Tool slots: before the age of life · after", slots)
	_help_grid(right, "Tools", rows.get("Tools", []) + rows.get("Game", []))
	_help_grid(right, "Mouse", Controls.MOUSE)
	_help_grid(right, "The eon film", [[Controls.key("pause"), "Pause or continue"], [Controls.key("cancel"), "Skip to the species"]])
	_note(_help_box, Controls.text("Options > Controls rebinds any key. Press {help} to close."))


func _help_grid(parent: Control, title: String, rows: Array) -> void:
	if rows.is_empty():
		return
	_heading(parent, title)
	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", 18)
	grid.add_theme_constant_override("v_separation", 1)
	for pair in rows:
		var k := Label.new()
		k.text = pair[0]
		k.add_theme_color_override("font_color", Color(0.98, 0.85, 0.55))
		k.add_theme_font_size_override("font_size", FONT_SIZE - 1)
		grid.add_child(k)
		var v := Label.new()
		v.text = pair[1]
		v.add_theme_font_size_override("font_size", FONT_SIZE - 1)
		v.custom_minimum_size.x = 300
		v.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		grid.add_child(v)
	parent.add_child(grid)


func _build_busy() -> void:
	_busy = _panel(Control.PRESET_CENTER)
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
		s.editable = l.y > l.x
	_sliders["zone"].editable = _lim("zone_distance_au").y > _lim("zone_distance_au").x
	_locked.disabled = not _limits.get("tidal_lock_free", false)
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


func _strength_text(v: float) -> String:
	if main.brush_kind == main.DRAG:
		return "moves with the pointer"
	if main.brush_kind == main.SMOOTH:
		return "%.0f%%" % (v * 100.0)
	if main.brush_kind == main.ROUGHEN:
		return "%.0f m of relief per stroke" % (v * main.ROUGHEN_M * main.era_scale())
	if main.brush_kind < 0:
		return "pick a brush"
	return "%.0f m per stroke" % (v * main.SCULPT_M * main.era_scale())


func _set_strength(v: float) -> void:
	main.set_brush_strength(v)


# Tools sized for the era: at geological speeds the brush reaches twice as
# far and each stroke moves three times as much rock (main.era_scale()).
func _sync_era(state: Dictionary) -> void:
	var geological: bool = state.get("speed_index", 0) >= 6 and not state.get("locked", false)
	var size_max := 6000.0 if geological else 3000.0
	if _brush_size.max_value != size_max:
		_brush_size.max_value = size_max
		if main.brush_radius_km > size_max:
			main.set_brush_radius(size_max)
		on_brush_changed()
		if geological:
			flash("Geological time: continent-sized brushes")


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


# Show the great-circle stroke while aiming a cut. The simulation
# extends it to the edges of the starting plate on release.
func _draw() -> void:
	if main == null or main._plate_from == Vector3.ZERO or main.act_kind - main.PLATE_ACT not in [main.PLATE_SPLIT, main.PLATE_RANGE, main.PLATE_RIFT]:
		return
	var start: Vector3 = main._plate_from
	var end: Vector3 = main.pick(get_viewport().get_mouse_position())
	if end == Vector3.ZERO or start.angle_to(end) < 0.001:
		return
	var points := PackedVector2Array()
	var local := get_global_transform_with_canvas().affine_inverse()
	for i in 33:
		points.append(local * main.rig.screen_point(start.slerp(end, i / 32.0)))
	draw_polyline(points, Color(0, 0, 0, 0.7), 5.0, true)
	draw_polyline(points, UiTheme.ACCENT, 2.5, true)


func _process(_delta: float) -> void:
	if main._plate_from != Vector3.ZERO:
		queue_redraw()
	# The panel follows its content down as well as up (a section or a
	# line that goes away): a container keeps its size otherwise.
	if _left.visible and _left.size.y > _left.get_combined_minimum_size().y + 0.5:
		_left.reset_size()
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
	if _inspector_dirty and _inspector.visible:
		_inspector_dirty = false
		refresh_inspector()


# --- Snapshot updates ------------------------------------------------------------------

func _on_snapshot(state: Dictionary) -> void:
	_state = state
	_busy.visible = state.get("busy", false) or not state.get("has_planet", false)
	var msg: String = state.get("message", "")
	if msg != "":
		flash(msg)
	var failed: bool = not state.get("has_planet", false) and not state.get("busy", false) and msg != ""
	_busy_back.visible = failed
	_busy_label.text = msg if failed else "Building the planet: terrain, then a few years of climate..."
	if not state.get("has_planet", false):
		return
	var p: Dictionary = state["params"]
	var limits: Dictionary = state.get("limits", DEFAULT_LIMITS)
	if limits != _limits:
		_limits = limits
		_apply_limits(state.get("developer_mode", false))
	_sync_slider("zone", _zone_to(p["zone_distance_au"]), "%.2f AU" % p["zone_distance_au"])
	_sync_slider("ratio", p["orbit_ratio"], "%.2f × zone" % p["orbit_ratio"])
	_sync_slider("ecc", p["eccentricity"], "%.3f" % p["eccentricity"])
	_sync_slider("tilt", p["axial_tilt_deg"], "%.1f°" % p["axial_tilt_deg"])
	_sync_slider("day", _day_to(p["day_length_hours"]), _format_hours(p["day_length_hours"]))
	_sync_slider("radius", p["radius_km"], "%.0f km (%.2f × Earth)" % [p["radius_km"], p["radius_km"] / 6371.0])
	_sync_slider("ocean", p["ocean_level_m"], "%+.0f m" % p["ocean_level_m"])
	_locked.set_pressed_no_signal(p["tidally_locked"])
	_sliders["day"].editable = not p["tidally_locked"] and _day_limits().y > _day_limits().x

	var speed_names: PackedStringArray = state.get("speed_names", SimCore.speed_names())
	var speed_name: String = speed_names[clampi(int(state["speed_index"]), 0, speed_names.size() - 1)]
	# Part 2's slow speeds count the planet's own day unless the Earth setting is on.
	if state.get("locked", false) and int(state["speed_index"]) < 5 and bool(state.get("earth_units", false)):
		speed_name = speed_name.replace("1 ", "1 Earth ")
	_show_pace(speed_name, float(state.get("speed_years_per_second", 0.0)),
		float(state.get("achieved_years_per_second", -1.0)), bool(state.get("paused", false)))
	(_pause_button.get_meta("icon") as UiIcons.IconView).set_kind("play" if state["paused"] else "pause")
	_clock.text = _clock_text(state)
	_readout.text = _readout_text(state)
	_undo_button.disabled = state.get("undo_count", 0) == 0
	_redo_button.disabled = state.get("redo_count", 0) == 0
	var relief: Dictionary = state.get("relief", {})
	_relief_note.text = "Gravity's limits: peaks %.1f km, basins %.1f km" % [
		relief.get("max_height_m", 9000.0) / 1000.0, relief.get("max_depth_m", 11000.0) / 1000.0]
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
	_sync_era(state)
	_refresh_moon()
	t = main._prof("hud_part1", t)
	if state.get("annual_climate", false) != _legend_annual:
		on_overlay_changed(_legend_overlay)
	if main.selected_cell >= 0:
		_inspector_dirty = true
	_sync_part(state)
	_sync_interrupt_banner(state)
	main._prof("hud_part2", t)


# Part 1 shows the planet's controls and the way into the age of life; Part
# 2 hides them (the planet is locked, and the core ignores them too) and
# shows the species, mana and the rain.
func _sync_part(state: Dictionary) -> void:
	var is_locked: bool = state.get("locked", false)
	if is_locked != _locked_shown:
		_locked_shown = is_locked
		for b in _part1_boxes:
			b.visible = not is_locked
		_left.visible = not is_locked
		part2.visible = is_locked
		_overlay_panel.visible = not is_locked
		minimaps.set_part_allowed(not is_locked)
		_skip_button.visible = is_locked
		_attention_button.visible = is_locked
		_hide_hud_button.visible = not is_locked
		_inspector.offset_top = 184.0 if is_locked else 12.0
		compass.offset_top = 110.0 if is_locked else 60.0
		compass.offset_bottom = compass.offset_top + Compass.SIZE
		_place_inspector()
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
		# Geological speeds: the age of the planet, and whole-year climate.
		var slowed := "day, seasons and eruptions shown slowed" if state.get("events", {}).get("slowed", false) 			else "day and seasons shown slowed"
		return "%s   annual mean   ·   %s" % [Game.format_age(t), slowed]
	var year := int(floor(t / year_years)) + 1
	var day := int(fmod(t, year_years) / year_years * o["year_days"]) + 1
	var ls: float = o["solar_longitude_deg"]
	var season: String = SEASONS[clampi(int(ls / 90.0), 0, 3)]
	if state["params"]["axial_tilt_deg"] < 0.5:
		season = "no tilt"
	var text := "Year %d   day %d of %.0f   %s" % [year, day, o["year_days"], season]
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
		text = "%s %d of %s   ·   %s" % [word.substr(0, 1).to_upper() + word.substr(1), Game.part2_year(era), who, their]
		if shell.active and shell.size.x < GameShell.COMPACT:   # a narrow bar: when, before who
			text = "%s %d   ·   %s" % [word.substr(0, 1).to_upper() + word.substr(1), Game.part2_year(era), their]
		# Sprint 11 (playtest): at a day a second or slower, the day of the year and the hour.
		# (Dec 7: the slow speeds count the planet's own day, so the test is the speed, not Earth time.)
		if int(state.get("speed_index", 99)) <= 3:
			var day_hours: float = maxf(float(state["params"].get("day_length_hours", 24.0)), 0.1)
			# The hour from the emergence's (its age resolves it well enough) plus the era's.
			var hours: float = fposmod(float(sp.get("emerged_years", 0.0)) * 365.25 * 24.0, day_hours) + era * float(o["year_days"]) * 24.0
			var of_day := fposmod(hours / day_hours, 1.0) * day_hours
			var day_of_year := int(fposmod(era, 1.0) * float(o["year_days"])) + 1
			text += "   ·   day %d, %02d:%02d" % [day_of_year, int(of_day), int(fposmod(of_day, 1.0) * 60.0)]
	if main.illustrative_sky:
		text += "   ·   day shown slowed"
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
	lines.append("Year: %s" % _format_hours(o["year_days"] * 24.0))
	lines.append("Solar day: %s" % ("none (tidally locked)" if solar < 0.0 else _format_hours(solar)))
	lines.append("Sunlight: %.2f × Earth (now %.0f W/m²)" % [o["sunlight_relative"], o["flux_now_wm2"]])
	lines.append("Gravity: %.1f m/s², escape %.1f km/s" % [phys["gravity_ms2"], phys["escape_velocity_kms"]])
	# CO2 is a trace gas, so it reads as parts per million of the air.
	var co2_ppm: float = 1e6 * partial.get("carbon_dioxide", 0.0) / maxf(atmo["total_bar"], 1e-9)
	lines.append("Air: %.2f bar (N₂ %.2f, O₂ %.2f)" % [atmo["total_bar"], partial.get("nitrogen", 0.0),
		partial.get("oxygen", 0.0)])
	lines.append("Greenhouse: %+.1f W/m² vs. Earth, CO₂ %.0f ppm" % [atmo["greenhouse_wm2"], co2_ppm])
	lines.append("Mean temperature: %.1f °C now, %.1f °C annual mean" % [cl["global_mean_temperature_c"],
		cl.get("annual_mean_temperature_c", cl["global_mean_temperature_c"])])
	lines.append("Ocean: %.0f%% of surface, %.0f%% of it liquid" % [cl["ocean_share"] * 100.0, cl["liquid_ocean_share"] * 100.0])
	if Game.settings.developer_mode:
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
	for i in _overlay_buttons.size():
		_overlay_buttons[i].set_pressed_no_signal(i == index)
	for c in _legend.get_children():
		c.queue_free()
	if part2:
		for c in part2.layer_legend.get_children():
			c.queue_free()
		part2.on_overlay_changed(index)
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


# Where a layer's legend goes: under the layer bar in Part 1, in the layer
# badge in Part 2 (which hides the bar).
func _legend_box() -> VBoxContainer:
	return part2.layer_legend if part2 and _state.get("locked", false) else _legend


# Capabilities You Can See: the knowledge layer's legend. A choice of what to
# show (each piece of knowledge some place has had), then when and where it
# came first, how far it has gone, and the years its colours and lines stand for.
func _knowledge_legend() -> void:
	var info: Array = main.knowledge_info
	var pick := OptionButton.new()
	pick.add_theme_font_size_override("font_size", FONT_SIZE - 2)
	for e in info:
		var places := int(e.get("places", 0))
		pick.add_item("%s (%s)" % [String(e["name"]), "none yet" if places == 0 else "%d %s" % [places, "place" if places == 1 else "places"]], int(e["id"]))
		if int(e["id"]) == main.knowledge_shown:
			pick.select(pick.item_count - 1)
	pick.item_selected.connect(func(i: int): main.show_knowledge(pick.get_item_id(i)))
	_legend_box().add_child(pick)
	var shown: Dictionary = {}
	for e in info:
		if int(e["id"]) == main.knowledge_shown:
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
		_legend_note("%d villages use it now" % int(shown["using_now"]))
	var mid := Game.part2_year(0.5 * (first + last))
	_gradient_legend([float(y0), float(mid), float(y1)], [Color(0.16, 0.20, 0.58), Color(0.20, 0.62, 0.62), Color(0.98, 0.80, 0.30)],
			"%s it arrived" % Game.part2_year_word())
	_legend_note("A line at each %d %ss; lighter where a village had it first; grey where it has not reached" % [
			int(Game.part2_years(main.knowledge_step(last - first))), Game.part2_year_word()])


func _word_legend(items: Array) -> void:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 14)
	for it in items:
		var sw := ColorRect.new()
		sw.color = it[1]
		sw.custom_minimum_size = Vector2(14, 14)
		sw.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		row.add_child(sw)
		var l := Label.new()
		l.text = it[0]
		l.add_theme_font_size_override("font_size", FONT_SIZE - 3)
		row.add_child(l)
	_legend_box().add_child(row)


func _legend_note(text: String) -> void:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", FONT_SIZE - 2)
	_legend_box().add_child(l)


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
	rect.custom_minimum_size = Vector2(560, 12)
	_legend_box().add_child(rect)
	var labels := HBoxContainer.new()
	for s in stops:
		var l := Label.new()
		l.text = "%.0f" % s
		l.add_theme_font_size_override("font_size", FONT_SIZE - 3)
		l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		labels.add_child(l)
	var u := Label.new()
	u.text = unit
	u.add_theme_font_size_override("font_size", FONT_SIZE - 3)
	labels.add_child(u)
	_legend_box().add_child(labels)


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
	rect.custom_minimum_size = Vector2(560, 12)
	_legend_box().add_child(rect)
	var labels := HBoxContainer.new()
	for word in ["cold current", "drift", "warm current"]:
		var l := Label.new()
		l.text = word
		l.add_theme_font_size_override("font_size", FONT_SIZE - 3)
		l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER if word == "drift" else (
			HORIZONTAL_ALIGNMENT_RIGHT if word == "warm current" else HORIZONTAL_ALIGNMENT_LEFT)
		labels.add_child(l)
	_legend_box().add_child(labels)


func on_view_changed() -> void:
	for key in _view_buttons:
		_view_buttons[key].set_pressed_no_signal(Game.settings[key])


func _biome_legend() -> void:
	var names: PackedStringArray = SimCore.biome_names()
	var grid := GridContainer.new()
	grid.columns = 5
	for i in names.size():
		var row := HBoxContainer.new()
		var sw := ColorRect.new()
		sw.color = Palette.BIOME_COLORS[i]
		sw.custom_minimum_size = Vector2(14, 14)
		row.add_child(sw)
		var l := Label.new()
		l.text = names[i]
		l.add_theme_font_size_override("font_size", FONT_SIZE - 3)
		row.add_child(l)
		grid.add_child(row)
	_legend_box().add_child(grid)


# --- Brushes ----------------------------------------------------------------------------

func on_brush_changed() -> void:
	for i in _brush_buttons.size():
		_brush_buttons[i].set_pressed_no_signal(main.brush_kind == i)
	_brush_size.set_value_no_signal(main.brush_radius_km)
	_value_labels["brush_size"].text = "%.0f km" % main.brush_radius_km
	var v: float = main.brush_strength[main.brush_kind] if main.brush_kind >= 0 else 0.0
	_brush_strength.set_value_no_signal(v)
	_brush_strength.editable = main.brush_kind >= 0 and main.brush_kind != main.DRAG
	_value_labels["brush_strength"].text = _strength_text(v)


# --- Inspector ------------------------------------------------------------------------------

# The inspector sits left of the mini-map column when the column shows.
# It glides there when the column comes or goes (cubic ease-out, 260 ms).
func _place_inspector(animate := false) -> void:
	var right := -12.0 - (minimaps.shown_width() if minimaps else 0.0)
	var targets := [[_inspector, right, right - PANEL_WIDTH]]
	if _locked_shown:
		_flash.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
		_flash.offset_top = -151
		_flash.offset_bottom = -117
		targets.append([_flash, 245.0, -245.0])
	else:
		_flash.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
		_flash.offset_top = -196
		_flash.offset_bottom = -164
		targets.append([_flash, right - 8.0, right - 8.0 - 560.0])
	if _place_tween and _place_tween.is_valid():
		_place_tween.kill()
	if not animate or UiMotion.reduced():
		for t in targets:
			t[0].offset_right = t[1]
			t[0].offset_left = t[2]
		return
	_place_tween = create_tween().set_parallel().set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	for t in targets:
		_place_tween.tween_property(t[0], "offset_right", t[1], 0.26)
		_place_tween.tween_property(t[0], "offset_left", t[2], 0.26)


func toggle_minimaps() -> void:
	minimaps.toggle()
	if not _state.get("locked", false):
		flash("Maps shown" if minimaps.shown else Controls.text("Maps hidden ({toggle_minimaps})"))


func show_inspector(visible_now: bool) -> void:
	UiMotion.show_if(_inspector, visible_now, Vector2(1.0, 0.5))
	main.sim.set_watched_cell(main.selected_cell if visible_now else -1)


func refresh_inspector() -> void:
	for c in _inspector_body.get_children():
		c.queue_free()
	var cell: int = main.selected_cell
	if cell < 0:
		return
	var info: Dictionary = main.sim.cell_info(cell)
	var x: Dictionary = main.sim.get_watched_explanation()
	if info.is_empty():
		return
	# Sprint 8, Ruins That Remain: a ruin says what it knows about itself first (how it ended, when, what is left).
	var site: Dictionary = SocietyView.ruin_on(_state, cell)
	if not site.is_empty():
		_heading(_inspector_body, SocietyView.ruin_title(site))
		_add_line(String(site.get("clue", "")))
		for line in SocietyView.ruin_lines(site):
			_add_line(String(line))
		if int(site.get("kind", 0)) == 2:
			var who := String(site.get("people_name", "its people"))
			_note(_inspector_body, "%s%s keep their village above the flood line, on the valley side." % [who.left(1).to_upper(), who.substr(1)])
		var record_id: int = int(site.get("record", -1))
		if record_id >= 0:
			_button(_inspector_body, "Trace it in the record", func(): main.show_record_chain(record_id))
	_heading(_inspector_body, "Cell %d" % cell)
	var lat: float = info["latitude_deg"]
	var lon: float = info["longitude_deg"]
	_add_line("%.1f° %s, %.1f° %s" % [absf(lat), "N" if lat >= 0 else "S", absf(lon), "E" if lon >= 0 else "W"])
	_add_line("%s, %+.0f m (%.0f km²)" % ["Land" if info["land"] else "Sea", info["elevation_m"], info["area_km2"]])
	var relief: Dictionary = _state.get("relief", {})
	var top: float = relief.get("max_height_m", 1e9)
	var bottom: float = relief.get("max_depth_m", 1e9)
	if info["elevation_m"] >= top - 1.0:
		_add_line("Limited by gravity: %.1f km is as high as rock stands here." % (top / 1000.0))
	elif info["elevation_m"] <= -bottom + 1.0:
		_add_line("Limited by gravity: %.1f km is as deep as a basin goes here." % (bottom / 1000.0))
	_add_line("Temperature: %.1f °C now, %.1f °C yearly mean" % [info["temperature_c"], info["annual_temperature_c"]])
	_add_line("Rain: %.0f mm/yr now, %.0f mm/yr yearly" % [info["precipitation_mm_yr"], info["annual_precipitation_mm"]])
	_add_line("Ice or snow: %.0f%%" % (info["ice"] * 100.0))
	_add_line("Wind: %.1f m/s %s" % [Vector2(info["wind_east_ms"], info["wind_north_ms"]).length(),
		_compass(info["wind_east_ms"], info["wind_north_ms"])])
	_add_line("Potential biome: %s" % info["biome_name"])
	# Restless Ground: the plate under the place and the nearest edge.
	var ground: Dictionary = main.sim.ground_at(info["direction"])
	if not ground.is_empty() and String(ground.get("text", "")) != "":
		_add_line("Ground: %s" % ground["text"])
	if x.get("cell", -1) != cell:
		_note(_inspector_body, "Working out why...")
		return
	_heading(_inspector_body, "Why this temperature?")
	_parts(x["temperature_parts"], "%+.1f °C", x["temperature_c"], "%.1f °C")
	_heading(_inspector_body, "Why this much rain?")
	_parts(x["precipitation_parts"], "%+.0f mm", x["precipitation_mm_yr"], "%.0f mm/yr")
	_note(_inspector_body, "Air here carries %.0f mm of water, %.0f%% of what it could hold." % [x["moisture_mm"],
		x["moisture_vs_saturation"] * 100.0])


func _compass(u: float, v: float) -> String:
	if Vector2(u, v).length() < 0.2:
		return "(calm)"
	var dirs := ["east", "north-east", "north", "north-west", "west", "south-west", "south", "south-east"]
	var a := fposmod(atan2(v, u), TAU)
	return "toward the " + dirs[int(round(a / (TAU / 8.0))) % 8]


func _add_line(text: String) -> void:
	var l := Label.new()
	l.text = text
	l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_inspector_body.add_child(l)


func _parts(parts: Array, fmt: String, total: float, total_fmt: String) -> void:
	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", 12)
	var biggest := 0.001
	for p in parts:
		biggest = maxf(biggest, absf(p["value"]))
	for p in parts:
		var v: float = p["value"]
		var name_box := VBoxContainer.new()
		name_box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var n := Label.new()
		n.text = p["name"]
		n.add_theme_font_size_override("font_size", FONT_SIZE - 2)
		name_box.add_child(n)
		var bar := ColorRect.new()
		bar.color = Color(0.90, 0.50, 0.30) if v >= 0 else Color(0.35, 0.60, 0.95)
		bar.custom_minimum_size = Vector2(maxf(2.0, absf(v) / biggest * 200.0), 4)
		name_box.add_child(bar)
		grid.add_child(name_box)
		var val := Label.new()
		val.text = fmt % v
		val.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
		grid.add_child(val)
	var tl := Label.new()
	tl.text = "Total"
	grid.add_child(tl)
	var tv := Label.new()
	tv.text = total_fmt % total
	tv.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	grid.add_child(tv)
	_inspector_body.add_child(grid)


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
	UiMotion.show_if(_help, not UiMotion.is_shown(_help))


func toggle_day_night() -> void:
	day_night_enabled = not day_night_enabled
	flash("Day-night shading " + ("on" if day_night_enabled else "off"))


func on_settings_changed() -> void:
	# Developer mode changes the readouts; the limits follow with the next snapshot.
	if _state.get("has_planet", false):
		_readout.text = _readout_text(_state)


# The time bar's speed: the speed chosen, or, when a large world can't keep up
# with it, the pace time really keeps (in amber, the chosen speed in the tip).
# Hysteresis keeps the label from flickering around the threshold.
func _show_pace(speed_name: String, wanted: float, achieved: float, paused: bool) -> void:
	var behind := not paused and wanted >= 1.0 and achieved >= 0.0
	if behind:
		behind = achieved < (0.9 if _pace_behind else 0.8) * wanted
	_pace_behind = behind
	if not behind:
		_speed_label.text = speed_name
		_speed_label.remove_theme_color_override("font_color")
		_speed_label.tooltip_text = ""
		return
	_speed_label.text = "%s years/s" % _pace_text(achieved)
	_speed_label.add_theme_color_override("font_color", PACE_BEHIND_COLOUR)
	_speed_label.tooltip_text = "Set to %s. The world is too busy to keep that pace: time is running at %s years a second." % [
		speed_name, _pace_text(achieved)]


static func _pace_text(years: float) -> String:
	if years >= 100.0:
		return String.num_int64(roundi(years))
	if years >= 10.0:
		return "%.0f" % years
	return "%.1f" % years
