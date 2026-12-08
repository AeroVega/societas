# Naming the first tool users (sprint 5), shown when the eon film ends: who
# they are, the circumstances the world handed them (the ones that name the
# player's own choices first), and a name for them. The name goes to the core
# (SimCore.name_species) and is saved with the planet.
class_name NameDialog
extends Control

signal named(name: String)

var main: Node
var is_open := false
var _panel: PanelContainer
var _box: VBoxContainer
var _edit: LineEdit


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
	_box.add_child(UiTheme.note("Then time runs as you choose. Watch where the bands pitch their shelters and what they bring back. Rain and clear skies change what the land offers them."))
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_END
	var ok := UiTheme.button("Name them", _confirm)
	ok.custom_minimum_size = Vector2(0, 38)
	row.add_child(ok)
	_box.add_child(row)
	is_open = true
	visible = true
	UiMotion.reveal(_panel)
	_edit.grab_focus.call_deferred()


func _confirm() -> void:
	var text := _edit.text.strip_edges()
	if text == "":
		return
	main.sim.name_species(text)
	is_open = false
	UiMotion.conceal(_panel, Vector2(0.5, 0.5), true, func(): visible = false)
	named.emit(text)


# A name to start from, the same for the same planet.
static func suggest_name(seed: int) -> String:
	var first := ["Ka", "Tu", "Me", "Sa", "Ilo", "Va", "Ren", "Oru", "Za", "Ny"]
	var middle := ["ra", "lo", "ve", "mi", "tha", "nu", "ske", "di", "ya", "re"]
	var last := ["n", "ri", "th", "sh", "ki", "l", "vi", "m", "dra", "s"]
	var rng := RandomNumberGenerator.new()
	rng.seed = seed * 7919 + 17
	return first[rng.randi() % first.size()] + middle[rng.randi() % middle.size()] + last[rng.randi() % last.size()]
