# New game: the start (a seed, a template or a blank slate), one preset on
# each of the six axes with its difficulty, an Earth-like reset, the overall
# difficulty, and Create. The preset tables come from the core.
extends Control

var _start: OptionButton
var _seed: SpinBox
var _seed_row: HBoxContainer
var _lesson: Label
var _table: Array = []
var _chosen := {}        # axis id -> option index
var _buttons := {}       # axis id -> [Button]
var _details := {}       # axis id -> Label
var _summary: Label


func _ready() -> void:
	theme = Game.theme
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	add_child(Starfield.new())
	_table = SimCore.preset_table()

	var margin := MarginContainer.new()
	margin.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	for side in ["left", "right", "top", "bottom"]:
		margin.add_theme_constant_override("margin_" + side, 40)
	add_child(margin)
	var outer := VBoxContainer.new()
	outer.add_theme_constant_override("separation", 16)
	margin.add_child(outer)
	outer.add_child(UiTheme.heading("New game", 34))
	outer.add_child(UiTheme.note("Every combination below makes a planet with liquid water. Harder choices make it harder for life to take hold later."))

	var columns := HBoxContainer.new()
	columns.add_theme_constant_override("separation", 24)
	columns.size_flags_vertical = Control.SIZE_EXPAND_FILL
	outer.add_child(columns)

	# Left: the start.
	var left := PanelContainer.new()
	left.custom_minimum_size = Vector2(360, 0)
	columns.add_child(left)
	var lbox := VBoxContainer.new()
	lbox.add_theme_constant_override("separation", 10)
	left.add_child(lbox)
	lbox.add_child(UiTheme.heading("Start"))
	_start = OptionButton.new()
	_start.add_item("Seeded world")
	for t in Game.templates:
		_start.add_item("Template: " + String(t.get("name", "?")))
	_start.add_item("Blank slate")
	_start.item_selected.connect(func(_i): _update_start())
	lbox.add_child(_start)
	_seed_row = HBoxContainer.new()
	var seed_label := Label.new()
	seed_label.text = "Seed"
	_seed_row.add_child(seed_label)
	_seed = SpinBox.new()
	_seed.min_value = 0
	_seed.max_value = 2147483647
	_seed.value = 1
	_seed.rounded = true
	_seed.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_seed_row.add_child(_seed)
	_seed_row.add_child(UiTheme.button("Random", func(): _seed.value = randi() % 1000000))
	lbox.add_child(_seed_row)
	_lesson = UiTheme.note("")
	lbox.add_child(_lesson)

	# Right: the six axes.
	var right := PanelContainer.new()
	right.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	columns.add_child(right)
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	right.add_child(scroll)
	var rbox := VBoxContainer.new()
	rbox.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	rbox.add_theme_constant_override("separation", 6)
	scroll.add_child(rbox)
	for axis in _table:
		_build_axis(rbox, axis)

	# Bottom: the summary and the actions.
	var bottom := HBoxContainer.new()
	bottom.add_theme_constant_override("separation", 12)
	outer.add_child(bottom)
	bottom.add_child(UiTheme.button("Back", Game.go_to_title))
	bottom.add_child(UiTheme.button("Earth-like", _earth_like))
	_summary = Label.new()
	_summary.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_summary.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_summary.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 2)
	bottom.add_child(_summary)
	var create := UiTheme.button("Create planet", _create)
	create.custom_minimum_size = Vector2(200, 44)
	create.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 3)
	bottom.add_child(create)

	_earth_like()
	_update_start()
	create.grab_focus()


func _build_axis(parent: VBoxContainer, axis: Dictionary) -> void:
	var id: String = axis["id"]
	parent.add_child(UiTheme.heading(String(axis["name"])))
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 8)
	parent.add_child(row)
	var group := ButtonGroup.new()
	var buttons := []
	var options: Array = axis["options"]
	for i in options.size():
		var o: Dictionary = options[i]
		var cell := VBoxContainer.new()
		cell.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		var b := Button.new()
		b.text = String(o["name"])
		b.toggle_mode = true
		b.button_group = group
		b.tooltip_text = String(o["summary"])
		b.custom_minimum_size = Vector2(0, 36)
		b.pressed.connect(func(): _choose(id, i))
		cell.add_child(b)
		var tag := Label.new()
		tag.text = String(o["difficulty"])
		tag.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		tag.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE - 3)
		tag.add_theme_color_override("font_color", UiTheme.DIFFICULTY.get(String(o["difficulty"]), UiTheme.MUTED))
		cell.add_child(tag)
		row.add_child(cell)
		buttons.append(b)
	_buttons[id] = buttons
	var detail := UiTheme.note("")
	parent.add_child(detail)
	_details[id] = detail


func _choose(axis_id: String, index: int) -> void:
	_chosen[axis_id] = index
	# button_pressed (not set_pressed_no_signal) releases the rest of the group;
	# it emits "toggled", not the "pressed" this row listens to.
	(_buttons[axis_id][index] as Button).button_pressed = true
	for axis in _table:
		if axis["id"] == axis_id:
			var o: Dictionary = axis["options"][index]
			(_details[axis_id] as Label).text = "%s: %s" % [o["name"], o["summary"]]
	_update_summary()


func _earth_like() -> void:
	for axis in _table:
		_choose(String(axis["id"]), int(axis["earth_like"]))


func choice() -> Dictionary:
	var out := {}
	for axis in _table:
		var id: String = axis["id"]
		out[id] = axis["options"][_chosen.get(id, int(axis["earth_like"]))]["id"]
	return out


func _update_summary() -> void:
	if _summary == null:
		return
	var s: Dictionary = SimCore.summarize_presets(choice())
	_summary.text = "Difficulty: " + String(s["text"])
	_summary.add_theme_color_override("font_color", UiTheme.DIFFICULTY.get(String(s["harshest"]), UiTheme.TEXT))


func _update_start() -> void:
	var idx := _start.selected
	_seed_row.visible = idx == 0
	if idx == 0:
		_lesson.text = "A random world from the seed. The same seed gives the same planet."
	elif idx <= Game.templates.size():
		_lesson.text = String(Game.templates[idx - 1].get("lesson", ""))
	else:
		_lesson.text = "Uniform bare rock under a shallow sea. Raise the land you want."


func _create() -> void:
	var idx := _start.selected
	var cfg := {"seed": int(_seed.value), "presets": choice(), "developer_mode": Game.settings.developer_mode}
	if idx == 0:
		cfg["start_mode"] = "seeded"
	elif idx <= Game.templates.size():
		var t: Dictionary = Game.templates[idx - 1]
		cfg["start_mode"] = "template"
		cfg["template_name"] = t.get("id", "")
		cfg["template_file"] = t.get("file", "")
	else:
		cfg["start_mode"] = "blank"
	Game.start_new(cfg)


func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventKey and event.pressed and event.keycode == KEY_ESCAPE:
		Game.go_to_title()
		get_viewport().set_input_as_handled()
