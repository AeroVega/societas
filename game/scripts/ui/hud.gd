# Heads-up display: planet controls, time controls, overlays and legends,
# sculpting tools, the cell inspector and the help overlay. Everything the
# player changes goes to the simulation as a command through main.gd; every
# number shown comes from the latest snapshot.
extends Control

const PANEL_WIDTH := 350
const FONT_SIZE := 15
const ZoneBar := preload("res://scripts/ui/zone_bar.gd")
const HistoryChart := preload("res://scripts/ui/history_chart.gd")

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
var _pending := {}        # params waiting to be sent
var _last_send_ms := 0
var _locked: CheckBox
var _limits: Dictionary = DEFAULT_LIMITS
var _band_note: Label
var _radius_note: Label
var _zone_bar: Control
var _readout: Label
var _history: Control
var _legend_overlay := 0
var _legend_annual := false
var _clock: Label
var _speed_label: Label
var _pause_button: Button
var _overlay_buttons: Array[Button] = []
var _brush_buttons: Array[Button] = []
var _brush_size: HSlider
var _brush_size_label: Label
var _brush_strength: HSlider
var _brush_strength_label: Label
var _mode: OptionButton
var _seed: SpinBox
var _lesson: Label
var _legend: VBoxContainer
var _inspector: PanelContainer
var _inspector_body: VBoxContainer
var _help: PanelContainer
var _busy: PanelContainer
var _busy_label: Label
var _flash: Label
var _undo_button: Button
var _redo_button: Button
var _relief_note: Label
var _was_limited := false
var _flash_until := 0
var _state: Dictionary = {}
var _inspector_dirty := false


func setup(main_node: Node) -> void:
	main = main_node
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	theme = _make_theme()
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
	_flash.offset_top = -48
	_flash.offset_bottom = -20
	_flash.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	add_child(_flash)
	main.snapshot_applied.connect(_on_snapshot)
	on_overlay_changed(0)
	on_brush_changed()


func _make_theme() -> Theme:
	var t := Theme.new()
	t.default_font_size = FONT_SIZE
	var panel := StyleBoxFlat.new()
	panel.bg_color = Color(0.07, 0.08, 0.11, 0.86)
	panel.set_corner_radius_all(8)
	panel.set_content_margin_all(12)
	panel.border_color = Color(1, 1, 1, 0.06)
	panel.set_border_width_all(1)
	t.set_stylebox("panel", "PanelContainer", panel)
	t.set_color("font_color", "Label", Color(0.90, 0.91, 0.93))
	return t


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
	_dragging[key] = false
	s.drag_started.connect(func(): _dragging[key] = true)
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


func _build_left_panel() -> void:
	var panel := _panel(Control.PRESET_LEFT_WIDE)
	panel.offset_left = 12
	panel.offset_top = 12
	panel.offset_bottom = -12
	panel.offset_right = 12 + PANEL_WIDTH
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	panel.add_child(scroll)
	var box := VBoxContainer.new()
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.add_theme_constant_override("separation", 6)
	scroll.add_child(box)

	var title := Label.new()
	title.text = "Societas"
	title.add_theme_font_size_override("font_size", 26)
	box.add_child(title)
	_note(box, "Shape the stage: the star, the orbit, the oceans and the land.")

	# New planet
	_heading(box, "New planet")
	_mode = OptionButton.new()
	_mode.focus_mode = Control.FOCUS_NONE
	_mode.add_item("Seeded world")
	for t in main.templates:
		_mode.add_item("Template: " + String(t.get("name", "?")))
	_mode.add_item("Blank slate")
	_mode.item_selected.connect(func(_i): _update_lesson())
	box.add_child(_mode)
	var seed_row := HBoxContainer.new()
	var seed_label := Label.new()
	seed_label.text = "Seed"
	seed_row.add_child(seed_label)
	_seed = SpinBox.new()
	_seed.min_value = 0
	_seed.max_value = 2147483647
	_seed.value = 1
	_seed.rounded = true
	_seed.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	seed_row.add_child(_seed)
	_button(seed_row, "Random", func(): _seed.value = randi() % 1000000)
	box.add_child(seed_row)
	_lesson = _note(box, "")
	_button(box, "Create planet", _create_planet)

	# Star and orbit
	_heading(box, "Star and orbit")
	_band_note = _note(box, "")
	_slider(box, "zone", "Habitable zone", 0.0, 1.0, 0.001,
		func(v): return "%.2f AU" % _zone_from(v),
		func(v): _queue_param("zone_distance_au", _zone_from(v)))
	_note(box, "Moves the zone, keeping your sunlight: sets the year's length.")
	_slider(box, "ratio", "Orbit within zone", 0.95, 1.68, 0.001,
		func(v): return "%.2f × zone" % v,
		func(v): _queue_param("orbit_ratio", v))
	_zone_bar = ZoneBar.new()
	box.add_child(_zone_bar)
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
	_heading(box, "Planet")
	_slider(box, "radius", "Radius", 3389.5, 15927.5, 0.5,
		func(v): return "%.0f km (%.2f × Earth)" % [v, v / 6371.0],
		func(v): _queue_param("radius_km", v), true)
	_radius_note = _note(box, "")
	_slider(box, "ocean", "Ocean level", -4000.0, 4000.0, 10.0,
		func(v): return "%+.0f m" % v,
		func(v): _queue_param("ocean_level_m", v))

	_heading(box, "Readings")
	_readout = Label.new()
	_readout.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_readout.add_theme_font_size_override("font_size", FONT_SIZE - 1)
	box.add_child(_readout)
	_heading(box, "Atmosphere over time")
	_history = HistoryChart.new()
	box.add_child(_history)
	_note(box, "At 100,000 years per second or faster, nudge the orbit and watch carbon dioxide answer.")

	# Sculpt
	_heading(box, "Sculpt")
	var brush_row := HBoxContainer.new()
	for item in [["Raise (R)", 0], ["Lower (L)", 1], ["Smooth (M)", 2]]:
		var kind: int = item[1]
		var b := _button(brush_row, item[0], func(): main.set_brush(kind if main.brush_kind != kind else -1), true)
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		_brush_buttons.append(b)
	box.add_child(brush_row)
	_brush_size = _slider(box, "brush_size", "Brush size", 50.0, 3000.0, 10.0,
		func(v): return "%.0f km" % v,
		func(v): main.brush_radius_km = v)
	_brush_strength = _slider(box, "brush_strength", "Strength", 0.0, 1.0, 0.01,
		func(v): return _strength_text(v),
		func(v): _set_strength(v))
	var undo_row := HBoxContainer.new()
	_undo_button = _button(undo_row, "Undo (Ctrl+Z)", func(): main.undo())
	_redo_button = _button(undo_row, "Redo (Ctrl+Y)", func(): main.redo())
	box.add_child(undo_row)
	_note(box, "Drag on the globe to sculpt; right-drag spins the globe while a brush is active. Gravity caps how high and deep the land can go.")
	_relief_note = _note(box, "")

	_heading(box, "Save")
	var save_row := HBoxContainer.new()
	_button(save_row, "Save (F5)", func(): flash(main.save_planet()))
	_button(save_row, "Load (F9)", func(): flash(main.load_planet()))
	_button(save_row, "Help (H)", toggle_help)
	box.add_child(save_row)
	_update_lesson()


func _build_time_bar() -> void:
	var panel := _panel(Control.PRESET_CENTER_TOP)
	panel.offset_top = 12
	panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	panel.add_child(row)
	_pause_button = _button(row, "Pause", func(): main.toggle_pause())
	_pause_button.custom_minimum_size = Vector2(80, 0)
	_button(row, "−", func(): main.set_speed(maxi(_state.get("speed_index", 3) - 1, 0)))
	_speed_label = Label.new()
	_speed_label.custom_minimum_size = Vector2(110, 0)
	_speed_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	row.add_child(_speed_label)
	_button(row, "+", func(): main.set_speed(mini(_state.get("speed_index", 3) + 1, SimCore.speed_names().size() - 1)))
	_clock = Label.new()
	_clock.custom_minimum_size = Vector2(380, 0)
	row.add_child(_clock)


func _build_overlay_bar() -> void:
	var panel := _panel(Control.PRESET_CENTER_BOTTOM)
	panel.offset_bottom = -12
	panel.grow_horizontal = Control.GROW_DIRECTION_BOTH
	panel.grow_vertical = Control.GROW_DIRECTION_BEGIN
	var col := VBoxContainer.new()
	panel.add_child(col)
	var row := HBoxContainer.new()
	for i in Globe.OVERLAYS.size():
		var b := _button(row, "%d  %s" % [i + 1, Globe.OVERLAYS[i]], func(): main.set_overlay(i), true)
		_overlay_buttons.append(b)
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
	var box := VBoxContainer.new()
	_help.add_child(box)
	_heading(box, "Controls")
	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", 24)
	for pair in [
		["Left-drag", "Spin the globe (sculpt when a brush is on)"],
		["Right-drag", "Spin the globe"],
		["Mouse wheel", "Zoom"],
		["Click", "Inspect a cell: values and why"],
		["1 – 6", "Terrain, temperature, rainfall, biomes, winds, ice"],
		["Space", "Pause or resume time"],
		["+ / −  (or . / ,)", "Faster or slower time"],
		["R / L / M", "Raise, lower or smooth brush (again to turn off)"],
		["[ / ]", "Smaller or larger brush"],
		["Esc", "Brush off, clear the inspector"],
		["Ctrl+Z / Ctrl+Y", "Undo or redo a brush drag or a setting"],
		["N", "Day-night shading on or off"],
		["F5 / F9", "Save or load the planet"],
		["H or F1", "This help"],
	]:
		var k := Label.new()
		k.text = pair[0]
		k.add_theme_color_override("font_color", Color(0.98, 0.85, 0.55))
		grid.add_child(k)
		var v := Label.new()
		v.text = pair[1]
		grid.add_child(v)
	box.add_child(grid)
	_note(box, "Press H to close.")
	_help.visible = false


func _build_busy() -> void:
	_busy = _panel(Control.PRESET_CENTER)
	_busy.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_busy.grow_vertical = Control.GROW_DIRECTION_BOTH
	_busy_label = Label.new()
	_busy_label.text = "Building the planet: terrain, then a few years of climate..."
	_busy.add_child(_busy_label)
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
	if developer:
		_band_note.text = "Developer mode: the engine's full ranges are open."
		_radius_note.text = "Applies on release; may rebuild the grid. Earth-sized is the tuned size."
	else:
		_band_note.text = "Fine-tune within a small band around your presets."
		_radius_note.text = "Set by the size preset."


func _format_hours(h: float) -> String:
	if h < 48.0:
		return "%.1f h" % h
	if h < 24.0 * 400.0:
		return "%.1f days" % (h / 24.0)
	return "%.2f years" % (h / 8766.0)


func _strength_text(v: float) -> String:
	if main.brush_kind == 2:
		return "%.0f%%" % (v * 100.0)
	return "%.0f m per stroke" % (v * 1000.0)


func _set_strength(v: float) -> void:
	if main.brush_kind == 2:
		main.brush_strength[2] = v
	else:
		main.brush_strength[0] = v * 1000.0
		main.brush_strength[1] = v * 1000.0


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
	if _flash.text != "" and Time.get_ticks_msec() > _flash_until:
		_flash.text = ""
	if _inspector_dirty and _inspector.visible:
		_inspector_dirty = false
		refresh_inspector()


func _create_planet() -> void:
	var idx := _mode.selected
	# A new terrain with the same presets.
	var cfg := {"seed": int(_seed.value), "presets": _state.get("presets", {})}
	if idx == 0:
		cfg["start_mode"] = "seeded"
	elif idx <= main.templates.size():
		var t: Dictionary = main.templates[idx - 1]
		cfg["start_mode"] = "template"
		cfg["template_name"] = t.get("id", "")
		cfg["template_file"] = t.get("file", "")
	else:
		cfg["start_mode"] = "blank"
	main.new_planet(cfg)


func _update_lesson() -> void:
	var idx := _mode.selected
	if idx == 0:
		_lesson.text = "A random world from the seed. The same seed gives the same planet."
	elif idx <= main.templates.size():
		_lesson.text = String(main.templates[idx - 1].get("lesson", ""))
	else:
		_lesson.text = "Uniform bare rock. Raise the ocean for a water world, then sculpt."


# --- Snapshot updates ------------------------------------------------------------------

func _on_snapshot(state: Dictionary) -> void:
	_state = state
	_busy.visible = state.get("busy", false) or not state.get("has_planet", false)
	var msg: String = state.get("message", "")
	if msg != "":
		flash(msg)
	if not state.get("has_planet", false):
		return
	var p: Dictionary = state["params"]
	var o: Dictionary = state["orbit"]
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
	_zone_bar.show_orbit(p["zone_distance_au"], o["zone_inner_au"], o["zone_outer_au"], o["semi_major_axis_au"],
		o["perihelion_au"], o["aphelion_au"])

	var speed_names: PackedStringArray = SimCore.speed_names()
	_speed_label.text = speed_names[state["speed_index"]]
	_pause_button.text = "Resume" if state["paused"] else "Pause"
	_clock.text = _clock_text(state)
	_readout.text = _readout_text(state)
	_undo_button.disabled = state.get("undo_count", 0) == 0
	_redo_button.disabled = state.get("redo_count", 0) == 0
	var relief: Dictionary = state.get("relief", {})
	_relief_note.text = "This planet's gravity allows peaks up to %.1f km and basins down to %.1f km." % [
		relief.get("max_height_m", 9000.0) / 1000.0, relief.get("max_depth_m", 11000.0) / 1000.0]
	var limited: bool = state.get("stroke_limited", false)
	if limited and not _was_limited:
		flash("Limited by gravity: the land can't go past %.1f km up or %.1f km down here." % [
			relief.get("max_height_m", 9000.0) / 1000.0, relief.get("max_depth_m", 11000.0) / 1000.0])
	_was_limited = limited
	_history.show_history(main.sim.get_history())
	if state.get("annual_climate", false) != _legend_annual:
		on_overlay_changed(_legend_overlay)
	if main.selected_cell >= 0:
		_inspector_dirty = true


func _sync_slider(key: String, value: float, text: String) -> void:
	if _dragging.get(key, false) or _pending.size() > 0:
		return
	(_sliders[key] as HSlider).set_value_no_signal(value)
	(_value_labels[key] as Label).text = text


func _clock_text(state: Dictionary) -> String:
	var o: Dictionary = state["orbit"]
	var year_years: float = o["year_days"] / 365.25
	var t: float = state["time_years"]
	if state.get("annual_climate", false):
		# Geological speeds: the age of the planet, and whole-year climate.
		return "%s   annual mean" % format_age(t)
	var year := int(floor(t / year_years)) + 1
	var day := int(fmod(t, year_years) / year_years * o["year_days"]) + 1
	var ls: float = o["solar_longitude_deg"]
	var season: String = SEASONS[clampi(int(ls / 90.0), 0, 3)]
	if state["params"]["axial_tilt_deg"] < 0.5:
		season = "no tilt"
	return "Year %d   day %d of %.0f   %s" % [year, day, o["year_days"], season]


# The planet's age at geological speeds: "123,400 years", "4.56 million years".
static func format_age(years: float) -> String:
	if years >= 1e9:
		return "%.3f billion years" % (years / 1e9)
	if years >= 1e6:
		return "%.2f million years" % (years / 1e6)
	return "%s years" % HistoryChart._thousands(years)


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
	lines.append("Grid: level %d (%d cells), climate level %d" % [state["grid_level"], state["cell_count"], state["climate_level"]])
	var t: Dictionary = state["timings"]
	lines.append("Sim: tick %.1f ms, snapshot %.1f ms" % [t["tick_ms"], t["publish_ms"]])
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
	match index:
		0:
			_legend_note("Physical map of a lifeless world: sea by depth, bare rock by height (darker where wet), snow and ice.")
		1:
			_gradient_legend([-45.0, -25.0, -10.0, 0.0, 10.0, 20.0, 30.0, 42.0], [Color(0.20, 0.10, 0.42),
				Color(0.17, 0.33, 0.72), Color(0.45, 0.68, 0.88), Color(0.93, 0.95, 0.95), Color(0.98, 0.86, 0.48),
				Color(0.95, 0.58, 0.22), Color(0.80, 0.22, 0.13), Color(0.45, 0.05, 0.10)], "°C, " + when)
		2:
			_gradient_legend([0.0, 150.0, 400.0, 800.0, 1400.0, 2200.0, 3500.0, 6000.0], [Color(0.78, 0.62, 0.42),
				Color(0.88, 0.80, 0.56), Color(0.80, 0.86, 0.55), Color(0.55, 0.76, 0.45), Color(0.27, 0.62, 0.42),
				Color(0.14, 0.50, 0.58), Color(0.12, 0.32, 0.62), Color(0.16, 0.14, 0.50)], "mm per year, " + when + " rate")
		3:
			_biome_legend()
		4:
			_legend_note("Surface winds. Teal: blowing from the east. Orange: from the west. Arrows show direction and speed.")
		5:
			_legend_note("Sea ice and snow cover, from none (dark) to full (white).")


func _legend_note(text: String) -> void:
	var l := Label.new()
	l.text = text
	l.add_theme_font_size_override("font_size", FONT_SIZE - 2)
	_legend.add_child(l)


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
	_legend.add_child(rect)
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
	_legend.add_child(labels)


const BIOME_COLORS := [Color(0.16, 0.32, 0.55), Color(0.84, 0.91, 0.96), Color(0.96, 0.97, 1.00),
	Color(0.62, 0.66, 0.58), Color(0.24, 0.42, 0.34), Color(0.66, 0.62, 0.55), Color(0.82, 0.74, 0.55),
	Color(0.72, 0.77, 0.43), Color(0.31, 0.56, 0.29), Color(0.15, 0.45, 0.33), Color(0.93, 0.80, 0.52),
	Color(0.76, 0.68, 0.40), Color(0.78, 0.73, 0.33), Color(0.42, 0.62, 0.22), Color(0.10, 0.42, 0.16)]


func _biome_legend() -> void:
	var names: PackedStringArray = SimCore.biome_names()
	var grid := GridContainer.new()
	grid.columns = 5
	for i in names.size():
		var row := HBoxContainer.new()
		var sw := ColorRect.new()
		sw.color = BIOME_COLORS[i]
		sw.custom_minimum_size = Vector2(14, 14)
		row.add_child(sw)
		var l := Label.new()
		l.text = names[i]
		l.add_theme_font_size_override("font_size", FONT_SIZE - 3)
		row.add_child(l)
		grid.add_child(row)
	_legend.add_child(grid)
	_legend_note("Potential biomes: what this climate would support. No life exists yet.")


# --- Brushes ----------------------------------------------------------------------------

func on_brush_changed() -> void:
	for i in _brush_buttons.size():
		_brush_buttons[i].set_pressed_no_signal(main.brush_kind == i)
	_brush_size.set_value_no_signal(main.brush_radius_km)
	_value_labels["brush_size"].text = "%.0f km" % main.brush_radius_km
	var v: float = main.brush_strength[2] if main.brush_kind == 2 else main.brush_strength[0] / 1000.0
	_brush_strength.set_value_no_signal(v)
	_value_labels["brush_strength"].text = _strength_text(v)


# --- Inspector ------------------------------------------------------------------------------

func show_inspector(visible_now: bool) -> void:
	_inspector.visible = visible_now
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
	_flash.text = text
	_flash_until = Time.get_ticks_msec() + 4000


func toggle_help() -> void:
	_help.visible = not _help.visible


func toggle_day_night() -> void:
	day_night_enabled = not day_night_enabled
	flash("Day-night shading " + ("on" if day_night_enabled else "off"))
