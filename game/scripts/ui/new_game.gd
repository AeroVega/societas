# New game, over the same field of rocks as the title: offers the recommended
# ready-made world ("A World to Begin With") for immediate Chronicles play and
# preserves the full custom planet worldbuilder (seed, template, blank slate,
# six astronomical axes, and formation film). A clearly labeled Guided tutorial
# toggle is ON by default for new profiles and applies cleanly to either path.
extends Control

var _tab_curated: Button
var _tab_custom: Button
var _curated_box: VBoxContainer
var _custom_box: VBoxContainer
var _curated_mode := true
var _species_edit: LineEdit
var _tutorial: CheckBox
var _tutorial_note: Label
var _begin_btn: Button
var _create_btn: Button
var _earth_btn: Button
var _curated_spacer: Control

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

	# Top path selector: Recommended ready-made world vs Custom planet worldbuilding.
	var tabs := HBoxContainer.new()
	tabs.add_theme_constant_override("separation", 6)
	outer.add_child(tabs)
	_tab_curated = ShellTheme.button("Recommended world", func(): _set_mode(true), "TabButton")
	_tab_curated.name = "TabRecommended"
	_tab_curated.toggle_mode = true
	_tab_curated.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	tabs.add_child(_tab_curated)
	_tab_custom = ShellTheme.button("Custom planet", func(): _set_mode(false), "TabButton")
	_tab_custom.name = "TabCustom"
	_tab_custom.toggle_mode = true
	_tab_custom.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	tabs.add_child(_tab_custom)

	# --- Recommended ready-made world ---
	_curated_box = VBoxContainer.new()
	_curated_box.add_theme_constant_override("separation", 12)
	outer.add_child(_curated_box)
	var curated_title := ShellTheme.label(CuratedWorld.TITLE, ShellTheme.TITLE - 4, ShellTheme.GOLD_SOFT, ShellTheme.display())
	_curated_box.add_child(curated_title)
	_curated_box.add_child(ShellPage.para(CuratedWorld.DESCRIPTION))

	var facts_plate := PanelContainer.new()
	facts_plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	facts_plate.add_theme_stylebox_override("panel", ShellTheme._row(ShellTheme.WELL, 12, Color(ShellTheme.ACCENT, 0.22)))
	var facts_col := VBoxContainer.new()
	facts_col.add_theme_constant_override("separation", 6)
	facts_plate.add_child(facts_col)
	for pair in CuratedWorld.SUMMARY_FACTS:
		facts_col.add_child(ShellPage.fact(String(pair[0]), String(pair[1]), ShellTheme.GOLD_SOFT))
	_curated_box.add_child(facts_plate)

	var name_row := HBoxContainer.new()
	name_row.add_theme_constant_override("separation", 12)
	var name_lbl := ShellTheme.label("First people's name", ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.medium(), false)
	name_lbl.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	name_row.add_child(name_lbl)
	_species_edit = LineEdit.new()
	_species_edit.name = "SpeciesNameEdit"
	_species_edit.max_length = 40
	_species_edit.text = CuratedWorld.DEFAULT_SPECIES
	_species_edit.placeholder_text = CuratedWorld.DEFAULT_SPECIES
	_species_edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_species_edit.accessibility_name = "First people's name"
	name_row.add_child(_species_edit)
	_curated_box.add_child(name_row)

	var alt_row := HBoxContainer.new()
	var alt_btn := ShellTheme.button("Want to sculpt a planet from scratch? Switch to Custom planet →", func(): _set_mode(false), "QuietButton")
	alt_btn.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	alt_row.add_child(alt_btn)
	_curated_box.add_child(alt_row)

	# --- Custom planet (existing full worldbuilder + cinematic path) ---
	_custom_box = VBoxContainer.new()
	_custom_box.add_theme_constant_override("separation", 10)
	outer.add_child(_custom_box)
	_custom_box.add_child(UiTheme.note("Every combination below makes a planet with liquid water. Harder choices make it harder for life to take hold later. Every new planet starts without a moon — form one with a giant impact under Bodies from the sky."))

	var start := HBoxContainer.new()
	start.add_theme_constant_override("separation", 12)
	_custom_box.add_child(start)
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
	_custom_box.add_child(_lesson)

	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	scroll.follow_focus = true
	_custom_box.add_child(scroll)
	_scroll = scroll
	var axes := VBoxContainer.new()
	axes.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	axes.add_theme_constant_override("separation", 6)
	scroll.add_child(axes)
	for axis in _table:
		_build_axis(axes, axis)

	# --- Clearly labeled Tutorial toggle (shared by both paths) ---
	var tut_plate := PanelContainer.new()
	tut_plate.add_theme_stylebox_override("panel", ShellTheme._row(Color(ShellTheme.ACCENT, 0.06), 10, Color(ShellTheme.ACCENT, 0.24)))
	var tut_col := VBoxContainer.new()
	tut_col.add_theme_constant_override("separation", 3)
	tut_plate.add_child(tut_col)
	_tutorial = CheckBox.new()
	_tutorial.name = "TutorialToggle"
	_tutorial.text = "Guided tutorial"
	_tutorial.accessibility_name = "Guided tutorial"
	_tutorial.button_pressed = Game.new_game_tutorial_default()
	_tutorial.toggled.connect(_on_tutorial_toggled)
	tut_col.add_child(_tutorial)
	_tutorial_note = UiTheme.note("")
	tut_col.add_child(_tutorial_note)
	outer.add_child(tut_plate)

	# --- Footer actions ---
	var bottom := HBoxContainer.new()
	bottom.add_theme_constant_override("separation", 12)
	outer.add_child(bottom)
	bottom.add_child(UiTheme.button("Back", _back))
	_earth_btn = UiTheme.button("Earth-like", _earth_like)
	bottom.add_child(_earth_btn)
	_summary = Label.new()
	_summary.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_summary.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	_summary.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 2)
	bottom.add_child(_summary)
	_curated_spacer = Control.new()
	_curated_spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bottom.add_child(_curated_spacer)

	_begin_btn = UiTheme.button("Begin in this world", _begin_curated)
	_begin_btn.name = "BeginRecommendedButton"
	_begin_btn.theme_type_variation = "PrimaryButton"
	_begin_btn.custom_minimum_size = Vector2(220, 42)
	_begin_btn.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 3)
	bottom.add_child(_begin_btn)

	_create_btn = UiTheme.button("Create planet", _create)
	_create_btn.name = "CreatePlanetButton"
	_create_btn.theme_type_variation = "PrimaryButton"
	_create_btn.custom_minimum_size = Vector2(190, 42)
	_create_btn.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 3)
	bottom.add_child(_create_btn)

	_earth_like()
	_update_start()
	_set_mode(true)
	_update_tutorial_note()
	resized.connect(_lay_out)
	axes.minimum_size_changed.connect(_lay_out)
	outer.minimum_size_changed.connect(_lay_out)
	_lay_out()
	UiMotion.reveal(_sheet)
	_begin_btn.grab_focus()


func _set_mode(curated: bool) -> void:
	_curated_mode = curated
	_tab_curated.set_pressed_no_signal(curated)
	_tab_custom.set_pressed_no_signal(not curated)
	_curated_box.visible = curated
	_custom_box.visible = not curated
	_earth_btn.visible = not curated
	_summary.visible = not curated
	_curated_spacer.visible = curated
	_begin_btn.visible = curated
	_create_btn.visible = not curated
	_update_tutorial_note()
	_lay_out()


func _on_tutorial_toggled(_on: bool) -> void:
	_update_tutorial_note()


func _update_tutorial_note() -> void:
	if _tutorial_note == null:
		return
	if _tutorial.button_pressed:
		if _curated_mode:
			_tutorial_note.text = "On · One step at a time: camera controls, meeting a community, reading forecasts and Mana, watching real outcomes, Acumen, and an independent decision. Pause, skip, or replay anytime."
		else:
			_tutorial_note.text = "On · Guides camera, terrain sculpting, climate and habitat readings, an independent edit, and your first Chronicles decisions. Pause, skip, or replay anytime."
	else:
		_tutorial_note.text = "Off · Immediate unrestricted play with no tutorial lessons. You can start the guide anytime from Help (F1)."


# The sheet stands at the left and leaves the place the planet will form in view.
func _lay_out() -> void:
	var edge := clampf(size.y * 0.045, 16.0, 56.0)
	_sheet.size.x = minf(clampf(size.x * 0.54, 760.0, 1080.0), size.x - edge * 2.0)
	if _curated_mode:
		_scroll.custom_minimum_size.y = 0.0
		var need := minf(_sheet.get_combined_minimum_size().y, size.y - edge * 2.0)
		_sheet.size.y = need
		_sheet.position = Vector2(minf(size.x * 0.05, edge * 2.0), maxf((size.y - need) * 0.5, edge))
		return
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


func _begin_curated() -> void:
	if _leaving:
		return
	_leaving = true
	Game.apply_tutorial_choice(_tutorial.button_pressed)
	Game.start_curated(CuratedWorld.config(_species_edit.text))


func _create() -> void:
	if _leaving:
		return
	_leaving = true
	Game.apply_tutorial_choice(_tutorial.button_pressed)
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
