# Naming the first tool users (sprint 5), shown when the eon film ends: who
# they are, the circumstances the world handed them (the ones that name the
# player's own choices first), and a name for them. The name goes to the core
# (SimCore.name_species) and is saved with the planet.
# Towns and Cities: the same dialog renames what the world named (open_rename):
# a place, a region, a volcano or a fault, a Great Person (SimCore.rename).
# Sandbox and Chronicles: naming them is also where the player chooses how to
# go on (SimCore.choose_mode), once; a game saved before the modes is offered
# the same choice (open_mode_choice).
class_name NameDialog
extends Control

signal named(name: String)

var main: Node
var is_open := false
var _panel: PanelContainer
var _box: VBoxContainer
var _edit: LineEdit
var _on_rename := Callable()   # set while renaming: called with the new name
var _mode := 0                 # the mode picked on the cards (0: none yet)
var _mode_only := false        # choosing a mode for a game saved before the modes
var _ok: Button

const SANDBOX := 1
const CHRONICLES := 2
const CLASSIC := 3
const MODE_TEXT := {
	SANDBOX: "Sandbox\n\nEvery tool is free: no Mana, no Acumen, nothing to earn.\nRaise ranges and sink basins anywhere; add or take away any resource, even what villages hold, sow and keep.\nTime runs at any speed, up to 30 years a second.\nThe people still answer in their own way.",
	CHRONICLES: "Chronicles\n\nFollow peoples across the planet: hear them, trace their trade.\nMana makes small, precise changes to the land; Acumen helps people do things together.\nTime runs paused or up to a year a second.\nAn intervention that makes the difference it was for earns a jump of a generation.",
}


func setup(main_node: Node) -> void:
	main = main_node
	theme = Game.theme
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	visible = false
	var center := CenterContainer.new()
	center.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	center.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(center)
	# Sprint 12 (review F13): open, it takes every click; the interface behind
	# it waits for the name (it let clicks through to the HUD).
	mouse_filter = Control.MOUSE_FILTER_STOP
	_panel = PanelContainer.new()
	center.add_child(_panel)
	_box = VBoxContainer.new()
	_box.custom_minimum_size = Vector2(640, 0)
	_box.add_theme_constant_override("separation", 8)
	_panel.add_child(_box)


func open() -> void:
	_on_rename = Callable()
	var state: Dictionary = main.state
	var sp: Dictionary = state.get("species", {})
	for c in _box.get_children():
		c.queue_free()
	_box.add_child(UiTheme.heading("The first tool users", UiTheme.FONT_SIZE + 10))
	var ms: Array = state.get("eon", {}).get("milestones", [])
	if ms.size() >= 5:
		var where := Label.new()
		where.text = EonFilm._sentence(ms[4]["where"]) + "."
		where.add_theme_color_override("font_color", UiTheme.VALUE)
		_box.add_child(where)
	_box.add_child(UiTheme.heading("How your world shaped them"))
	# The player's own choices first, then the rest, at most five lines.
	var circ: Array = sp.get("circumstances", []).duplicate()
	circ.sort_custom(func(a, b): return int(a.get("your_choice", false)) > int(b.get("your_choice", false)))
	for i in mini(circ.size(), 5):
		var c: Dictionary = circ[i]
		var title := Label.new()
		title.text = ("+  " if c.get("advantage", true) else "–  ") + String(c["title"]) + ("   (your choice)" if c.get("your_choice", false) else "")
		title.add_theme_color_override("font_color", Color(0.62, 0.90, 0.70) if c.get("advantage", true) else UiTheme.WARN)
		_box.add_child(title)
		_box.add_child(UiTheme.note(c["text"]))
	_box.add_child(UiTheme.heading("Name them"))
	_edit = LineEdit.new()
	_edit.max_length = 40
	var current: String = sp.get("name", "")
	_edit.text = current if current != "" else suggest_name(int(state.get("seed", 1)))
	_edit.select_all_on_focus = true
	_edit.text_submitted.connect(func(_t): _confirm())
	_box.add_child(_edit)
	_mode_only = false
	_add_mode_cards("How will you go on?")
	_box.add_child(UiTheme.note("Then time runs as you choose. Watch where the bands pitch their shelters and what they bring back."))
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_END
	_ok = UiTheme.button("Name them", _confirm)
	_ok.custom_minimum_size = Vector2(0, 38)
	_ok.disabled = true
	_ok.tooltip_text = "Choose Sandbox or Chronicles first"
	row.add_child(_ok)
	_box.add_child(row)
	is_open = true
	visible = true
	UiMotion.reveal(_panel)
	_edit.grab_focus.call_deferred()


# A game saved before Sandbox and Chronicles keeps its old rules until the player chooses.
func open_mode_choice() -> void:
	_on_rename = Callable()
	for c in _box.get_children():
		c.queue_free()
	_mode_only = true
	_box.add_child(UiTheme.heading("Choose how to go on", UiTheme.FONT_SIZE + 6))
	_box.add_child(UiTheme.note("This game was saved before Sandbox and Chronicles. Until you choose, it keeps the rules it was made under: every speed, with Mana and Acumen spent as before. Its history, Mana and Acumen stay as they are whichever you pick."))
	_add_mode_cards("")
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_END
	row.add_theme_constant_override("separation", 8)
	var asked: bool = main.state.get("society", {}).get("classic_kept", false)
	if asked:
		row.add_child(UiTheme.button("Not now", _close))
	else:
		# Kept with the game: loading it again doesn't ask. The corner badge still offers the choice.
		var keep := UiTheme.button("Keep the old rules", func():
			main.sim.choose_mode(CLASSIC)
			_close())
		keep.tooltip_text = "This game won't ask again when you load it. Click Classic in the corner to choose later."
		row.add_child(keep)
	_ok = UiTheme.button("Play this way", _confirm)
	_ok.custom_minimum_size = Vector2(0, 38)
	_ok.disabled = true
	row.add_child(_ok)
	_box.add_child(row)
	is_open = true
	visible = true
	UiMotion.reveal(_panel)


func _add_mode_cards(title: String) -> void:
	_mode = 0
	if title != "":
		_box.add_child(UiTheme.heading(title))
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	var group := ButtonGroup.new()
	for m in [SANDBOX, CHRONICLES]:
		var b := Button.new()
		b.name = "Mode%d" % m
		b.toggle_mode = true
		b.button_group = group
		b.text = MODE_TEXT[m]
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.custom_minimum_size = Vector2(0, 176)
		b.toggled.connect(func(on: bool):
			if on:
				_pick_mode(m))
		row.add_child(b)
	_box.add_child(row)
	_box.add_child(UiTheme.note("You choose once. Both go on from this world as it stands. The save \"The first tool users\" keeps this moment, so you can come back and play it the other way."))


func _pick_mode(m: int) -> void:
	_mode = m
	if _ok:
		_ok.disabled = false
		_ok.tooltip_text = ""
		if not _mode_only:
			_ok.text = "Name them and play " + ("Sandbox" if m == SANDBOX else "Chronicles")


# Renames one thing: `what` says what it is ("Veikim, a city at a confluence"), `current` is its
# name now, and `done` takes the new one.
func open_rename(what: String, current: String, done: Callable) -> void:
	for c in _box.get_children():
		c.queue_free()
	_on_rename = done
	_mode_only = false
	_box.add_child(UiTheme.heading("Rename", UiTheme.FONT_SIZE + 6))
	_box.add_child(UiTheme.note(what))
	_edit = LineEdit.new()
	_edit.max_length = 40
	_edit.text = current
	_edit.select_all_on_focus = true
	_edit.text_submitted.connect(func(_t): _confirm())
	_box.add_child(_edit)
	_box.add_child(UiTheme.note("The new name is used from now on; the record keeps what was written before."))
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_END
	row.add_theme_constant_override("separation", 8)
	row.add_child(UiTheme.button("Cancel", _close))
	var ok := UiTheme.button("Rename", _confirm)
	ok.custom_minimum_size = Vector2(0, 38)
	row.add_child(ok)
	_box.add_child(row)
	is_open = true
	visible = true
	UiMotion.reveal(_panel)
	_edit.grab_focus.call_deferred()


func _confirm() -> void:
	var text := _edit.text.strip_edges() if _edit and is_instance_valid(_edit) and not _mode_only else "-"
	if text == "":
		return
	if _on_rename.is_valid():
		var done := _on_rename
		_close()
		done.call(text)
		return
	if _mode == 0:
		return
	if _mode_only:
		main.sim.choose_mode(_mode)
		_close()
		return
	# The moment before the choice, kept so the world can be played the other way too.
	main.save_emergence()
	main.sim.name_species(text)
	main.sim.choose_mode(_mode)
	is_open = false
	UiMotion.conceal(_panel, Vector2(0.5, 0.5), true, func(): visible = false)
	named.emit(text)


func _close() -> void:
	_on_rename = Callable()
	_mode_only = false
	is_open = false
	UiMotion.conceal(_panel, Vector2(0.5, 0.5), true, func(): visible = false)


# The cancel key closes a rename (the species must be named), before the name field takes it.
func _input(event: InputEvent) -> void:
	if is_open and (_on_rename.is_valid() or _mode_only) and Controls.pressed(event, "cancel"):
		_close()
		get_viewport().set_input_as_handled()


# A name to start from, the same for the same planet.
static func suggest_name(seed: int) -> String:
	var first := ["Ka", "Tu", "Me", "Sa", "Ilo", "Va", "Ren", "Oru", "Za", "Ny"]
	var middle := ["ra", "lo", "ve", "mi", "tha", "nu", "ske", "di", "ya", "re"]
	var last := ["n", "ri", "th", "sh", "ki", "l", "vi", "m", "dra", "s"]
	var rng := RandomNumberGenerator.new()
	rng.seed = seed * 7919 + 17
	return first[rng.randi() % first.size()] + middle[rng.randi() % middle.size()] + last[rng.randi() % last.size()]
