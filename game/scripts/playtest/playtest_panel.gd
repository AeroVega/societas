# The developer panel: the readout of the camera and the clock, the switches of developer mode, a
# run to a year, the view to copy, the layers to take away, the distance handoffs under way and
# what just happened. It stands beside the map while developer mode is on (F7) and folds down to
# its title; drag the title to move it. A line under the bar says when time is not the player's own.
class_name PlaytestPanel
extends Control

const WIDTH := 420.0
const REFRESH_MS := 200
const SWITCHES := [
	["dev_readout", "Readouts", "The camera and the clock here, and the simulation's own timings with the planet's readings"],
	["dev_uncapped", "Every speed in Chronicles", "Lifts Chronicles' speed cap: up to 30 years a second"],
	["dev_no_stops", "News doesn't stop time", "News is still told; only a choice in Carry the flame stops time"],
	["dev_engine_ranges", "Full engine ranges", "The planet's sliders open to everything the engine can run"],
	["dev_raw_cells", "Raw cells", "The simulation's own cells instead of the drawn land"],
]

var main: Node
var tools: PlaytestTools
var _box: PanelContainer
var _body: VBoxContainer
var _fold: Button
var _held: Label
var _readout: Label
var _handoffs: Label
var _events: Label
var _year: SpinBox
var _run: Button
var _switches := {}
var _layer_boxes := {}
var _folds := []   # [button, content, title]
var _drag := false
var _shown_ms := 0


func setup(main_node: Node, owner_tools: PlaytestTools) -> void:
	main = main_node
	tools = owner_tools
	theme = Game.theme
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_held = ShellTheme.label("", ShellTheme.SMALL, UiTheme.WARN, null, false)
	_held.add_theme_stylebox_override("normal", UiTheme._box(ShellTheme.SURFACE, UiTheme.WARN, 6, 8))
	_held.position = Vector2(384.0, GameShell.BAR + GameShell.EDGE)
	_held.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_held)
	_box = PanelContainer.new()
	_box.custom_minimum_size.x = WIDTH
	_box.position = Vector2(384.0, GameShell.BAR + 52.0)
	add_child(_box)
	var all := VBoxContainer.new()
	all.add_theme_constant_override("separation", 6)
	_box.add_child(all)
	var head := HBoxContainer.new()
	head.mouse_default_cursor_shape = Control.CURSOR_MOVE
	head.gui_input.connect(_drag_head)
	all.add_child(head)
	var title := ShellTheme.label("Developer mode", ShellTheme.SECTION, ShellTheme.TEXT, ShellTheme.bold(), false)
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	title.mouse_filter = Control.MOUSE_FILTER_PASS
	head.add_child(title)
	_fold = UiTheme.button("Hide", func():
		_body.visible = not _body.visible
		_sync())
	_fold.focus_mode = Control.FOCUS_NONE
	head.add_child(_fold)
	_body = VBoxContainer.new()
	_body.add_theme_constant_override("separation", 6)
	all.add_child(_body)
	_readout = _lines(_body, ShellTheme.TEXT)
	for s in SWITCHES:
		var box := CheckBox.new()
		box.text = s[1]
		box.tooltip_text = s[2]
		box.focus_mode = Control.FOCUS_NONE
		box.toggled.connect(func(on: bool): Game.set_setting(s[0], on))
		_body.add_child(box)
		_switches[s[0]] = box
	var run_row := HBoxContainer.new()
	_body.add_child(run_row)
	run_row.add_child(ShellTheme.label("Year", ShellTheme.SMALL, ShellTheme.MUTED, null, false))
	_year = SpinBox.new()
	_year.min_value = 2
	_year.max_value = 100000
	_year.value = 100
	_year.get_line_edit().text_submitted.connect(func(_t: String): _year.get_line_edit().release_focus())
	run_row.add_child(_year)
	_run = UiTheme.button("Run to it", _toggle_run)
	_run.focus_mode = Control.FOCUS_NONE
	run_row.add_child(_run)
	var view_row := HBoxContainer.new()
	_body.add_child(view_row)
	for b in [["Copy view", tools.copy_view, "One line that says exactly what the camera sees"], ["Go to copied view", tools.go_to_copied, "Opens a view line from the clipboard"],
			["Report a problem", tools.report_problem, "The picture, the view, the world and what just happened, in one folder"]]:
		var button := UiTheme.button(b[0], b[1])
		button.tooltip_text = b[2]
		button.focus_mode = Control.FOCUS_NONE
		view_row.add_child(button)
	_fold_out("Layers", _build_layers())
	_fold_out("Legendary beasts", _build_beasts())
	_handoffs = _lines(null, ShellTheme.MUTED)
	_fold_out("Changing with distance here", _handoffs)
	_events = _lines(null, ShellTheme.MUTED)
	_fold_out("What just happened", _events)
	Game.settings_changed.connect(_sync)
	_sync()


func _exit_tree() -> void:
	if Game.settings_changed.is_connected(_sync):
		Game.settings_changed.disconnect(_sync)


func _lines(parent: Control, colour: Color) -> Label:
	var l := ShellTheme.label("", ShellTheme.SMALL, colour)
	l.custom_minimum_size.x = WIDTH - 24.0
	if parent:
		parent.add_child(l)
	return l


func _fold_out(title: String, content: Control) -> void:
	content.visible = false
	var b := Button.new()
	b.text = "Show: " + title
	b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	b.focus_mode = Control.FOCUS_NONE
	_folds.append([b, content, title])
	b.pressed.connect(func():
		var open := not content.visible
		for f in _folds:   # one at a time: together they stand taller than a small window
			f[1].visible = open and f[1] == content
			f[0].text = ("Hide: " if f[1].visible else "Show: ") + String(f[2])
		_shown_ms = 0
		_box.reset_size())
	_body.add_child(b)
	_body.add_child(content)


func _build_layers() -> Control:
	var grid := GridContainer.new()
	grid.columns = 2
	for l in LayerSwitches.LAYERS:
		var box := CheckBox.new()
		box.text = l[1]
		box.tooltip_text = l[2]
		box.button_pressed = true
		box.focus_mode = Control.FOCUS_NONE
		box.add_theme_font_size_override("font_size", ShellTheme.SMALL)
		box.toggled.connect(func(on: bool): tools.layers.set_on(l[0], on))
		grid.add_child(box)
		_layer_boxes[l[0]] = box
	var back := UiTheme.button("Show them all", func():
		tools.layers.all_on()
		_shown_ms = 0)
	back.focus_mode = Control.FOCUS_NONE
	grid.add_child(back)
	return grid


# Sets one of the legendary beasts down where it could live, near the place looked at, whatever the odds, and
# goes to those the world holds. Nothing here changes how rarely a world makes its own.
func _build_beasts() -> Control:
	var box := VBoxContainer.new()
	var row := HBoxContainer.new()
	box.add_child(row)
	var pick := OptionButton.new()
	pick.focus_mode = Control.FOCUS_NONE
	var kinds: Array = SimCore.beast_kinds()
	for k: Dictionary in kinds:
		pick.add_item(k.name)
	row.add_child(pick)
	for b in [["Put a few near here", func(): main.ui.flash(tools.place_beast(kinds[pick.selected].id)), "In the nearest country that suits it. The world keeps them, and saves them"],
			["Go to the next", func(): main.ui.flash(tools.next_beast()), "To each of those alive now, one after another"]]:
		var button := UiTheme.button(b[0], b[1])
		button.tooltip_text = b[2]
		button.focus_mode = Control.FOCUS_NONE
		row.add_child(button)
	return box


func _drag_head(event: InputEvent) -> void:
	if event is InputEventMouseButton and (event as InputEventMouseButton).button_index == MOUSE_BUTTON_LEFT:
		_drag = event.pressed
	elif event is InputEventMouseMotion and _drag:
		var most := size - Vector2(80.0, 40.0)
		_box.position = (_box.position + (event as InputEventMouseMotion).relative).clamp(Vector2(-WIDTH + 80.0, GameShell.BAR), most)


func _toggle_run() -> void:
	if tools.running_to() > 0:
		tools.stop_run()
		return
	var why := tools.run_to_year(int(_year.value))
	if why != "":
		main.ui.flash(why)


func _sync() -> void:
	_box.visible = Game.settings.developer_mode
	_readout.visible = Game.settings.dev_readout
	_fold.text = "Hide" if _body.visible else "Show"
	_box.reset_size()
	for key in _switches:
		(_switches[key] as CheckBox).set_pressed_no_signal(Game.settings[key])


func _process(_delta: float) -> void:
	visible = main.state.get("has_planet", false) and not main.interface_hidden
	if not visible or Time.get_ticks_msec() - _shown_ms < REFRESH_MS:
		return
	_shown_ms = Time.get_ticks_msec()
	var held := tools.held_text()
	_held.text = "Playtest: " + held
	_held.visible = held != ""
	var note: TimeNote = main.ui.shell.time_note
	_held.position.y = GameShell.BAR + GameShell.EDGE + (note.size.y + 2.0 if note.visible else 0.0)
	if not (_box.visible and _body.visible):
		return
	_readout.text = "\n".join(tools.readout())
	_run.text = "Stop" if tools.running_to() > 0 else "Run to it"
	_run.disabled = not main.locked()
	for id in _layer_boxes:
		(_layer_boxes[id] as CheckBox).set_pressed_no_signal(not tools.layers.off.has(id))
	if _handoffs.visible:
		var under_way := Handoffs.active(main).map(Handoffs.line)
		_handoffs.text = "\n".join(under_way) if not under_way.is_empty() else "Nothing changes at this distance."
	if _events.visible:
		_events.text = "\n".join(tools.trace.entries.slice(-8).map(func(e: Dictionary) -> String: return "%s  %s" % [e["at"], e["text"]]))
