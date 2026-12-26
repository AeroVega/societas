# Options > Controls (Standard Controls): every action and its keys, in
# columns of compact rows with a search box. Click a key to rebind it (press
# the new key, Esc included, or a mouse side button; a click elsewhere stops
# listening), right-click it to clear it. A key another action used moves
# here and the page says which; the layout list resets every key to a
# layout. Saved at once to user://settings.cfg by the Game autoload.
class_name ControlsPanel
extends VBoxContainer

signal closed

var _bindings: Dictionary = {}
var _buttons := {}        # action id -> [Button, Button]
var _listening := []      # [action id, index] while waiting for a key
var _preset: OptionButton
var _edge: CheckBox
var _status: Label
var rows := 0             # actions listed (the flow test counts them)


# Standard Controls review: the actions sit in columns (three on a wide
# screen, fewer on a narrow one) of compact rows, so most of the list shows
# without scrolling, and a search box narrows it to the actions whose name,
# group or key matches.
const COLUMNS := {
	3: [["Camera", "Time", "Game"], ["Tools"], ["Views and panels"]],
	2: [["Camera", "Time", "Tools"], ["Views and panels", "Game"]],
	1: [["Camera", "Time", "Tools", "Views and panels", "Game"]],
}
const COLUMN_PX := 500.0
const LABEL_PX := 262.0
const BINDING_BUTTON_PX := Vector2(104, 26)
const SMALL := UiTheme.FONT_SIZE - 1

var _search: LineEdit
var _count: Label
var _empty: Label
var _rows := {}           # action id -> [row, search text]
var _headings := {}       # group -> [heading, [action ids]]
var visible_rows := 0     # actions the search leaves showing (the flow test reads it)


func _ready() -> void:
	add_theme_constant_override("separation", 8)
	var view := get_viewport().get_visible_rect().size
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 16)
	add_child(head)
	var title := UiTheme.heading("Controls", ShellTheme.TITLE)
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(title)
	_caption(head, "Layout")
	_preset = OptionButton.new()
	for n in Controls.PRESET_NAMES:
		_preset.add_item(n)
	_preset.tooltip_text = "Choosing a layout puts every key back to that layout's."
	_preset.item_selected.connect(func(i):
		Game.use_controls_preset(Controls.PRESETS[i])
		_load()
		_say("Every key is back to the %s layout." % Controls.PRESET_NAMES[i].get_slice(" (", 0)))
	head.add_child(_preset)
	_edge = CheckBox.new()
	_edge.text = "Pan at the screen's edge"
	_edge.tooltip_text = "Move the view when the pointer touches the edge of the screen."
	_edge.toggled.connect(func(on): Game.set_setting("edge_pan", on))
	head.add_child(_edge)
	add_child(GildedOrnament.divider("arc"))

	var bar := HBoxContainer.new()
	bar.add_theme_constant_override("separation", 12)
	add_child(bar)
	_search = LineEdit.new()
	_search.placeholder_text = "Search actions or keys (zoom, map, F2, Shift)…"
	_search.clear_button_enabled = true
	_search.custom_minimum_size.x = roundf(360.0 * ShellTheme.text_scale)
	_search.accessibility_name = "Search the controls"
	_search.text_changed.connect(func(_t): _filter())
	_search.gui_input.connect(_on_search_input)
	bar.add_child(_search)
	_count = UiTheme.note("")
	_count.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	bar.add_child(_count)
	var hint := UiTheme.note("Click a key, then press the new one · a click elsewhere stops · right-click clears")
	hint.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	hint.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	hint.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	bar.add_child(hint)
	_status = UiTheme.note("")
	_status.add_theme_color_override("font_color", UiTheme.ACCENT)
	add_child(_status)

	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.custom_minimum_size.y = clampf(view.y - 430.0, 160.0, 800.0)
	add_child(scroll)
	var cols := HBoxContainer.new()
	cols.add_theme_constant_override("separation", 28)
	cols.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scroll.add_child(cols)
	var n := clampi(int((view.x - 80.0) / COLUMN_PX), 1, 3)
	for groups in COLUMNS[n]:
		var col := VBoxContainer.new()
		col.add_theme_constant_override("separation", 2)
		col.custom_minimum_size.x = COLUMN_PX - 28.0
		cols.add_child(col)
		for group in groups:
			_add_group(col, group)
	scroll.custom_minimum_size.x = n * COLUMN_PX
	_empty = UiTheme.note("No action matches. Try a key (F2), or a word like zoom, tool or map.")
	_empty.visible = false
	add_child(_empty)

	_add_mouse()
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_END
	row.add_theme_constant_override("separation", 8)
	row.add_child(UiTheme.button("Reset to defaults", func():
		Game.use_controls_preset(Game.settings.controls_preset)
		_load()
		_say("Every key is back to its default.")))
	row.add_child(UiTheme.button("Back", func(): closed.emit()))
	add_child(row)
	_load()
	_search.call_deferred("grab_focus")


func _caption(parent: Control, text: String) -> void:
	var l := Label.new()
	l.text = text
	l.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	parent.add_child(l)


func _add_group(col: VBoxContainer, group: String) -> void:
	var heading := UiTheme.heading(group)
	col.add_child(heading)
	var ids: Array = []
	for a in Controls.actions():
		if a[1] != group:
			continue
		var line := HBoxContainer.new()
		line.add_theme_constant_override("separation", 6)
		var name := Label.new()
		name.text = _label_for(a[0], a[2])
		name.custom_minimum_size.x = LABEL_PX
		name.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		name.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		name.add_theme_font_size_override("font_size", SMALL)
		name.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		line.add_child(name)
		var pair: Array = []
		for i in Controls.MAX_BINDINGS:
			var b := Button.new()
			b.custom_minimum_size = BINDING_BUTTON_PX
			b.focus_mode = Control.FOCUS_NONE
			b.clip_text = true
			b.add_theme_font_size_override("font_size", SMALL)
			b.size_flags_vertical = Control.SIZE_SHRINK_CENTER
			b.pressed.connect(_listen.bind(a[0], i))
			b.gui_input.connect(_on_key_button_input.bind(a[0], i))
			line.add_child(b)
			pair.append(b)
		col.add_child(line)
		_buttons[a[0]] = pair
		_rows[a[0]] = [line, (name.text + " " + group).to_lower()]
		ids.append(a[0])
		rows += 1
	_headings[group] = [heading, ids]


# The mouse, which isn't rebound: a compact strip under the columns.
func _add_mouse() -> void:
	var strip := HBoxContainer.new()
	strip.add_theme_constant_override("separation", 24)
	var third := ceili(Controls.MOUSE.size() / 3.0)
	for c in 3:
		var grid := GridContainer.new()
		grid.columns = 2
		grid.add_theme_constant_override("h_separation", 8)
		grid.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		for pair in Controls.MOUSE.slice(c * third, (c + 1) * third):
			var k := Label.new()
			k.text = pair[0]
			k.add_theme_color_override("font_color", UiTheme.ACCENT)
			k.add_theme_font_size_override("font_size", SMALL - 1)
			grid.add_child(k)
			var v := Label.new()
			v.text = pair[1]
			v.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			v.custom_minimum_size.x = 260
			v.add_theme_font_size_override("font_size", SMALL - 1)
			v.add_theme_color_override("font_color", UiTheme.MUTED)
			grid.add_child(v)
		strip.add_child(grid)
	var box := VBoxContainer.new()
	box.add_child(UiTheme.heading("Mouse (not rebound)"))
	box.add_child(strip)
	add_child(box)


# Esc in the search clears it first; with nothing typed it goes on to close the page.
func _on_search_input(event: InputEvent) -> void:
	if not Controls.pressed(event, "cancel"):
		return
	if _search.text != "":
		_search.clear()
		_filter()
		_search.accept_event()
	else:
		_search.release_focus()


# Shows the actions whose name, group or key holds every word typed.
func _filter() -> void:
	var words := _search.text.to_lower().split(" ", false)
	var shown := 0
	for id in _rows:
		var keys := " ".join((_bindings.get(id, []) as Array).map(func(s): return Controls.describe(str(s)))).to_lower()
		var hay: String = _rows[id][1] + " " + keys
		var ok := true
		for w in words:
			if not hay.contains(w):
				ok = false
				break
		(_rows[id][0] as Control).visible = ok
		shown += int(ok)
	for group in _headings:
		(_headings[group][0] as Control).visible = (_headings[group][1] as Array).any(func(i): return (_rows[i][0] as Control).visible)
	_empty.visible = shown == 0
	_count.text = "" if words.is_empty() else "%d of %d" % [shown, _rows.size()]
	visible_rows = shown


# The tool slots say what each holds, before the age of life and after.
func _label_for(id: String, text: String) -> String:
	if id.begins_with("tool_") and id.trim_prefix("tool_").is_valid_int():
		var slot := int(id.trim_prefix("tool_")) - 1
		return "%s: %s · %s" % [text, preload("res://scripts/main.gd").tool_slot_name(slot, false),
			preload("res://scripts/main.gd").tool_slot_name(slot, true)]
	return text


func _load() -> void:
	_bindings = Game.controls().duplicate(true)
	_preset.select(maxi(0, Controls.PRESETS.find(Game.settings.controls_preset)))
	_edge.set_pressed_no_signal(bool(Game.settings.get("edge_pan", false)))
	_refresh()


func _refresh() -> void:
	for id in _buttons:
		var list: Array = _bindings.get(id, [])
		for i in Controls.MAX_BINDINGS:
			var b: Button = _buttons[id][i]
			if _listening == [id, i]:
				b.text = "Press a key…"
			else:
				b.text = Controls.describe(str(list[i])) if i < list.size() else "—"
			b.tooltip_text = "%s: click to change, right-click to clear" % b.text
	var clash := Controls.conflicts(_bindings)
	if not clash.is_empty():
		_say("%s is on both %s and %s." % [Controls.describe(clash[0][0]), Controls.label(clash[0][1]), Controls.label(clash[0][2])])
	if _search:
		_filter()


func _say(text: String) -> void:
	_status.text = text
	_status.visible = text != ""


func _listen(id: String, index: int) -> void:
	_listening = [id, index]
	_say("Press the key for “%s”, or click elsewhere to stop." % Controls.label(id))
	_refresh()


func _on_key_button_input(event: InputEvent, id: String, index: int) -> void:
	if event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_RIGHT:
		var list: Array = _bindings.get(id, [])
		if index < list.size():
			list.remove_at(index)
			_bindings[id] = list
			_save()
			_say("“%s” has %s." % [Controls.label(id), "no key now" if list.is_empty() else "one key now"])


# While listening, the next key (or mouse side button) is the new binding;
# nothing else in the game sees it.
func _input(event: InputEvent) -> void:
	if _listening.is_empty() or not event.is_pressed() or event.is_echo():
		return
	if not (event is InputEventKey or event is InputEventMouseButton):
		return
	if event is InputEventMouseButton and not (event as InputEventMouseButton).button_index in [MOUSE_BUTTON_XBUTTON1, MOUSE_BUTTON_XBUTTON2]:
		# A click elsewhere stops listening (and still clicks what it was on).
		_listening = []
		_say("")
		_refresh()
		return
	get_viewport().set_input_as_handled()
	var s := Controls.spell(event)
	if s == "":
		return  # a modifier on its own: wait for the key it modifies
	var id: String = _listening[0]
	var index: int = _listening[1]
	_listening = []
	var taken := Controls.bind(_bindings, id, index, s)
	_save()
	if taken.is_empty():
		_say("“%s” is %s." % [Controls.label(id), Controls.keys(id)])
	else:
		_say("%s moved here from “%s”, which %s." % [Controls.describe(s), Controls.label(taken[0]),
			"has no key now" if (_bindings.get(taken[0], []) as Array).is_empty() else "keeps its other key"])


func _save() -> void:
	Game.set_controls(_bindings)
	_bindings = Game.controls().duplicate(true)
	_refresh()


func _exit_tree() -> void:
	_listening = []
