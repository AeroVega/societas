# New game, over the same field of rocks as the title: the start (a seed, a template or a blank slate), one preset on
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
var _sheet: MarginContainer
var _scroll: ScrollContainer
var _leaving := false    # confirmed or gone back: nothing more to press


func _ready() -> void:
	theme = OpeningLook.theme()
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_table = SimCore.preset_table()
	# The same place as the title, a step nearer to where the planet will gather.
	var stage := Primordial.ensure()
	stage.move_to(Primordial.setup_pose(), 2.6)
	stage.exposure = 1.0
	add_child(OpeningLook.shade(0.80, 0.86))
	add_child(Backstage.new())

	_sheet = MarginContainer.new()
	add_child(_sheet)
	var panel := PanelContainer.new()
	panel.theme_type_variation = "DialogPanel"
	GildedOrnament.decorate(panel, "dialog")
	_sheet.add_child(panel)
	var outer := VBoxContainer.new()
	outer.add_theme_constant_override("separation", 12)
	panel.add_child(outer)
	var title := Label.new()
	title.text = "New Game"
	title.add_theme_font_override("font", OpeningLook.serif(34, 0.04, 560))
	title.add_theme_font_size_override("font_size", 34)
	title.add_theme_color_override("font_color", ShellTheme.GOLD_TITLE)
	outer.add_child(title)
	outer.add_child(GildedOrnament.divider("arc"))
	outer.add_child(UiTheme.note("Every combination below makes a planet with liquid water. Harder choices make it harder for life to take hold later. Every new planet starts without a moon — form one with a giant impact under Bodies from the sky."))

	# The start.
	var start := HBoxContainer.new()
	start.add_theme_constant_override("separation", 12)
	outer.add_child(start)
	_start = OptionButton.new()
	_start.add_item("Seeded world")
	for t in Game.templates:
		_start.add_item("Template: " + String(t.get("name", "?")))
	_start.add_item("Blank slate")
	_start.item_selected.connect(func(_i): _update_start())
	start.add_child(_start)
	_seed_row = HBoxContainer.new()
	_seed_row.add_theme_constant_override("separation", 8)
	var seed_label := Label.new()
	seed_label.text = "Seed"
	_seed_row.add_child(seed_label)
	_seed = SpinBox.new()
	_seed.min_value = 0
	_seed.max_value = 2147483647
	_seed.value = 1
	_seed.rounded = true
	_seed.custom_minimum_size = Vector2(150, 0)
	_seed_row.add_child(_seed)
	_seed_row.add_child(UiTheme.button("Random", func(): _seed.value = randi() % 1000000))
	start.add_child(_seed_row)
	_lesson = UiTheme.note("")
	outer.add_child(_lesson)

	# The six axes.
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.follow_focus = true
	outer.add_child(scroll)
	_scroll = scroll
	var axes := VBoxContainer.new()
	axes.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	axes.add_theme_constant_override("separation", 6)
	scroll.add_child(axes)
	for axis in _table:
		_build_axis(axes, axis)

	# The summary and the actions.
	var bottom := HBoxContainer.new()
	bottom.add_theme_constant_override("separation", 12)
	outer.add_child(bottom)
	bottom.add_child(UiTheme.button("Back", _back))
	bottom.add_child(UiTheme.button("Earth-like", _earth_like))
	_summary = Label.new()
	_summary.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_summary.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_summary.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 2)
	bottom.add_child(_summary)
	var create := UiTheme.button("Create planet", _create)
	create.theme_type_variation = "PrimaryButton"
	create.custom_minimum_size = Vector2(190, 42)
	create.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 3)
	bottom.add_child(create)

	_earth_like()
	_update_start()
	resized.connect(_lay_out)
	axes.minimum_size_changed.connect(_lay_out)
	outer.minimum_size_changed.connect(_lay_out)
	_lay_out()
	UiMotion.reveal(_sheet)
	create.grab_focus()


# The sheet stands at the left and leaves the place the planet will form in view.
func _lay_out() -> void:
	var edge := clampf(size.y * 0.045, 16.0, 56.0)
	_sheet.size.x = minf(clampf(size.x * 0.54, 760.0, 1080.0), size.x - edge * 2.0)
	# As tall as its rows, or as the window lets it be; then the rows scroll. A note's height is
	# known only once it has its width, so this runs again whenever a height changes.
	var rest := _sheet.get_combined_minimum_size().y - _scroll.get_combined_minimum_size().y
	var rows: float = _scroll.get_child(0).get_combined_minimum_size().y
	var tall := maxf(minf(rows, size.y - edge * 2.0 - rest), 80.0)
	if not is_equal_approx(_scroll.custom_minimum_size.y, tall):
		_scroll.custom_minimum_size.y = tall
	_sheet.size.y = rest + tall
	_sheet.position = Vector2(minf(size.x * 0.05, edge * 2.0), maxf((size.y - rest - tall) * 0.5, edge))


func _back() -> void:
	if not _leaving:
		_leaving = true
		Game.go_to_title()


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
		ShellTheme.set_font_size(tag, ShellTheme.MIN_FONT)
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
	if _leaving:
		return
	_leaving = true
	var idx := _start.selected
	var cfg := {"seed": int(_seed.value), "presets": choice(), "developer_mode": Game.dev("dev_engine_ranges")}
	if idx == 0:
		cfg["start_mode"] = "seeded"
	elif idx <= Game.templates.size():
		var t: Dictionary = Game.templates[idx - 1]
		cfg["start_mode"] = "template"
		cfg["template_name"] = t.get("id", "")
		cfg["template_file"] = t.get("file", "")
	else:
		cfg["start_mode"] = "blank"
	Game.form_planet(cfg, _sheet)


func _unhandled_input(event: InputEvent) -> void:
	if Controls.pressed(event, "cancel"):
		get_viewport().set_input_as_handled()   # first: going back takes this page out of the tree
		_back()
