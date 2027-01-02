# Options: resolution, fullscreen, vsync, graphics quality, UI scale, autosave
# interval, Part 2's calendar, the controls (a page of their own,
# controls_panel.gd) and developer mode. Each change applies at once and is saved to
# user://settings.cfg by the Game autoload. Settings are Godot's own; none of
# them enters the simulation.
class_name OptionsPanel
extends PanelContainer

signal closed

var _resolution: OptionButton
var _fullscreen: CheckBox
var _vsync: CheckBox
var _scale: HSlider
var _scale_label: Label
var _text_size: OptionButton
var _autosave: OptionButton
var _developer: CheckBox
var _reduce_motion: CheckBox
var _reduce_flashes: CheckBox
var _formation: CheckBox
var _attention: MenuButton
var _stops: OptionButton
var _management: CheckBox
var _graphics: OptionButton
var _earth_years: CheckBox
var _audio_save := Timer.new()
var _box: VBoxContainer
var controls_page: ControlsPanel  # Options > Controls, while it shows


func _ready() -> void:
	theme_type_variation = "DialogPanel"
	GildedOrnament.decorate(self, "dialog")
	custom_minimum_size = Vector2(520, 0)
	var box := VBoxContainer.new()
	_box = box
	box.add_theme_constant_override("separation", 10)
	add_child(box)
	box.add_child(UiTheme.heading("Options", ShellTheme.TITLE))
	box.add_child(GildedOrnament.divider("arc"))
	var scroll := ShellTheme.scroller()
	scroll.follow_focus = true
	var grid := GridContainer.new()
	grid.columns = 2
	grid.add_theme_constant_override("h_separation", 24)
	grid.add_theme_constant_override("v_separation", 10)
	grid.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(grid)
	box.add_child(scroll)
	var fit_scroll := func():
		if is_inside_tree():
			var vp := get_viewport_rect().size
			var room := maxf(180.0, vp.y - 250.0)
			scroll.custom_minimum_size.y = minf(grid.get_combined_minimum_size().y, room)
			scroll.custom_minimum_size.x = minf(grid.get_combined_minimum_size().x + 16.0, maxf(480.0, vp.x - 100.0))
			reset_size.call_deferred()
	grid.minimum_size_changed.connect(fit_scroll)
	visibility_changed.connect(fit_scroll)
	fit_scroll.call_deferred()

	_resolution = OptionButton.new()
	for r in Game.RESOLUTIONS:
		_resolution.add_item("%d × %d" % [r.x, r.y])
	_resolution.item_selected.connect(func(i): Game.set_setting("resolution", Game.RESOLUTIONS[i]))
	_row(grid, "Window size", _resolution)

	_fullscreen = CheckBox.new()
	_fullscreen.text = "Fill the screen"
	_fullscreen.toggled.connect(func(on): Game.set_setting("fullscreen", on))
	_row(grid, "Fullscreen", _fullscreen)

	_vsync = CheckBox.new()
	_vsync.text = "Match the monitor's refresh"
	_vsync.toggled.connect(func(on): Game.set_setting("vsync", on))
	_row(grid, "Vsync", _vsync)

	_graphics = OptionButton.new()
	for n in GraphicsQuality.NAMES:
		_graphics.add_item(n)
	_graphics.item_selected.connect(func(i): Game.set_setting("graphics", i))
	_row(grid, "Graphics", _graphics)

	var scale_row := HBoxContainer.new()
	_scale = HSlider.new()
	_scale.min_value = 0.75
	_scale.max_value = 1.5
	_scale.step = 0.05
	_scale.custom_minimum_size = Vector2(200, 0)
	_scale.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_scale_label = Label.new()
	_scale_label.custom_minimum_size = Vector2(56, 0)
	scale_row.add_child(_scale)
	scale_row.add_child(_scale_label)
	# Applied on release, so the panel doesn't rescale under the cursor.
	_scale.value_changed.connect(func(v): _scale_label.text = "%d%%" % int(round(v * 100.0)))
	_scale.drag_ended.connect(func(_changed): Game.set_setting("ui_scale", _scale.value))
	_row(grid, "Interface scale", scale_row)

	_text_size = OptionButton.new()
	for n in Game.TEXT_SIZE_NAMES:
		_text_size.add_item(n)
	_text_size.tooltip_text = "Makes text larger across panels, legends, tables, charts and help without scaling the whole screen."
	_text_size.item_selected.connect(func(i): Game.set_setting("text_size", Game.TEXT_SIZES[i]))
	_row(grid, "Text size", _text_size)

	_audio_save.one_shot = true
	_audio_save.wait_time = 0.35
	add_child(_audio_save)
	_audio_save.timeout.connect(Game.save_settings)
	_volume(grid, "Music", "music")
	_volume(grid, "World sounds", "ambience")

	_autosave = OptionButton.new()
	for m in Game.AUTOSAVE_MINUTES:
		_autosave.add_item("Off" if m == 0 else "Every %d minutes" % m)
	_autosave.item_selected.connect(func(i): Game.set_setting("autosave_minutes", Game.AUTOSAVE_MINUTES[i]))
	_row(grid, "Autosave", _autosave)

	_attention = MenuButton.new()
	_attention.text = "Pause events"
	_attention.flat = false
	Game.setup_pause_menu(_attention)
	var stops := HBoxContainer.new()
	stops.add_theme_constant_override("separation", 8)
	_stops = OptionButton.new()
	for n in Game.WATCH_STOPS:
		_stops.add_item(n)
	_stops.tooltip_text = "Whether anything that happens stops time. Never: it goes to the Chronicle and the record, and time runs on."
	_stops.item_selected.connect(func(i):
		Game.set_setting("watch_stops", i)
		_show_stops())
	stops.add_child(_stops)
	stops.add_child(_attention)
	_row(grid, "Events stop time", stops)

	_management = CheckBox.new()
	_management.text = "Bring back Mana, Acumen, powers and challenges"
	_management.tooltip_text = "Off: a world is watched, and Sandbox is where it can be changed.\nOn: the earlier design, whole. Chronicles pays for powers with Mana and Acumen and earns its jumps, and challenges and the Flame can be taken on.\nThe people and their history are simulated the same way either way."
	_management.toggled.connect(func(on):
		Game.set_setting("management", on)
		_show_stops())
	_row(grid, "Management layer (retired)", _management)

	_earth_years = CheckBox.new()
	_earth_years.text = "Count Earth years, not the planet's"
	_earth_years.tooltip_text = "Off: the calendar and the slow speeds (a second to a week a second) count the planet's own years and days. On: Earth's."
	_earth_years.toggled.connect(func(on): Game.set_setting("earth_years", on))
	_row(grid, "Calendar and slow speeds (age of life)", _earth_years)

	_reduce_motion = CheckBox.new()
	_reduce_motion.text = "Fades only: panels and buttons don't move or scale"
	_reduce_motion.toggled.connect(func(on): Game.set_setting("reduce_motion", on))
	_row(grid, "Reduce motion", _reduce_motion)

	_reduce_flashes = CheckBox.new()
	_reduce_flashes.text = "Dim impacts, no lightning, steady seasons"
	_reduce_flashes.tooltip_text = "Impacts and collisions glow instead of flashing, storms have no lightning, and the land's seasonal colours hold still when time runs at a season a second or faster."
	_reduce_flashes.toggled.connect(func(on): Game.set_setting("reduce_flashes", on))
	_row(grid, "Reduce flashes", _reduce_flashes)

	_formation = CheckBox.new()
	_formation.text = "Watch a new planet form before shaping it"
	_formation.toggled.connect(func(on): Game.set_setting("formation_film", on))
	_row(grid, "Planet formation", _formation)

	# Standard Controls: every key, rebindable, on a page of its own.
	_row(grid, "Controls", UiTheme.button("Keys and mouse…", show_controls))

	_developer = CheckBox.new()
	_developer.text = "Tools for playtests, on a panel by the map"
	_developer.tooltip_text = "Readouts, a view to copy and layers to take away; every speed in Chronicles; and, each on its own switch, raw cells, full engine ranges and news that never stops time."
	_developer.toggled.connect(func(on): Game.set_setting("developer_mode", on))
	_row(grid, "Developer mode", _developer)

	box.add_child(UiTheme.note("Saved to user://settings.cfg. The autosave keeps the previous one as a backup."))
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_END
	row.add_child(UiTheme.button("Back", func(): closed.emit()))
	box.add_child(row)
	refresh()
	Game.settings_changed.connect(refresh)


# Esc on the Controls page goes back to Options; false if no page was open under parent.
static func close_page(parent: Node) -> bool:
	for c in parent.get_children():
		if c is OptionsPanel and (c as OptionsPanel).controls_page != null:
			(c as OptionsPanel).controls_page.closed.emit()
			return true
	return false


func show_controls() -> void:
	_box.visible = false
	controls_page = ControlsPanel.new()
	controls_page.closed.connect(func():
		controls_page.queue_free()
		controls_page = null
		_box.visible = true)
	add_child(controls_page)


# Sound changes are audible while dragging. Avoid resetting graphics and
# the autosave timer on every notch of a volume slider.
func _volume(grid: GridContainer, title: String, key: String) -> void:
	var row := HBoxContainer.new()
	var level := HSlider.new()
	level.custom_minimum_size = Vector2(200, 0)
	level.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	level.accessibility_name = title
	level.step = 1
	level.value = Game.settings[key]
	var label := Label.new()
	label.custom_minimum_size.x = 56
	label.text = "%d%%" % level.value
	level.value_changed.connect(func(v):
		Game.settings[key] = int(v)
		label.text = "Off" if v == 0 else "%d%%" % v
		_audio_save.start())
	row.add_child(level)
	row.add_child(label)
	_row(grid, title, row)


func _exit_tree() -> void:
	if Game.settings_changed.is_connected(refresh):
		Game.settings_changed.disconnect(refresh)
	if not _audio_save.is_stopped():
		Game.save_settings()


func _row(grid: GridContainer, label: String, control: Control) -> void:
	var l := Label.new()
	l.text = label
	grid.add_child(l)
	grid.add_child(control)


# The watcher's choice, and under it the kinds; under the management layer, its own list of kinds alone.
func _show_stops() -> void:
	var managed := bool(Game.settings.get("management", false))
	_stops.visible = not managed
	_attention.visible = managed or int(Game.settings.get("watch_stops", 0)) > 0


func refresh() -> void:
	var s: Dictionary = Game.settings
	_resolution.select(maxi(0, Game.RESOLUTIONS.find(s.resolution)))
	_fullscreen.set_pressed_no_signal(s.fullscreen)
	_vsync.set_pressed_no_signal(s.vsync)
	_scale.set_value_no_signal(s.ui_scale)
	_scale_label.text = "%d%%" % int(round(s.ui_scale * 100.0))
	var ts_val := float(s.get("text_size", 1.0))
	var ts_idx := 0
	for i in Game.TEXT_SIZES.size():
		if absf(Game.TEXT_SIZES[i] - ts_val) < absf(Game.TEXT_SIZES[ts_idx] - ts_val):
			ts_idx = i
	_text_size.select(ts_idx)
	_autosave.select(maxi(0, Game.AUTOSAVE_MINUTES.find(s.autosave_minutes)))
	_developer.set_pressed_no_signal(s.developer_mode)
	_stops.select(clampi(int(s.get("watch_stops", 0)), 0, Game.WATCH_STOPS.size() - 1))
	_show_stops()
	_reduce_motion.set_pressed_no_signal(s.get("reduce_motion", false))
	_reduce_flashes.set_pressed_no_signal(s.get("reduce_flashes", false))
	_formation.set_pressed_no_signal(s.get("formation_film", true))
	_graphics.select(clampi(int(s.get("graphics", GraphicsQuality.DEFAULT)), 0, GraphicsQuality.NAMES.size() - 1))
	_management.set_pressed_no_signal(bool(s.get("management", false)))
	_earth_years.set_pressed_no_signal(bool(s.get("earth_years", false)))
