# The planet's history (sprint 5), kept after the film: the eons' milestones
# with their age, place and cause, then the society's own history since the
# species appeared. Each milestone can turn the view to its place, and the
# film can be replayed from here.
class_name HistoryPanel
extends PanelContainer

var main: Node
var _box: VBoxContainer
var _key := ""


func setup(main_node: Node) -> void:
	main = main_node
	set_anchors_and_offsets_preset(Control.PRESET_RIGHT_WIDE)
	offset_right = -12
	offset_left = -12 - 420
	offset_top = 64
	offset_bottom = -110
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	add_child(scroll)
	_box = VBoxContainer.new()
	_box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_box.add_theme_constant_override("separation", 6)
	scroll.add_child(_box)
	visible = false


func toggle() -> void:
	if UiMotion.is_shown(self):
		UiMotion.conceal(self, Vector2(1.0, 0.5))
	else:
		refresh(true)
		UiMotion.reveal(self, Vector2(1.0, 0.5))


func refresh(force := false) -> void:
	var state: Dictionary = main.state
	var ms: Array = state.get("eon", {}).get("milestones", [])
	var chron: Array = state.get("society", {}).get("chronicle", [])
	var key := "%d|%d|%s" % [ms.size(), chron.size(), state.get("species", {}).get("name", "")]
	if key == _key and not force:
		return
	_key = key
	for c in _box.get_children():
		c.queue_free()
	_box.add_child(UiTheme.heading("The planet's history", UiTheme.FONT_SIZE + 6))
	if ms.is_empty():
		_box.add_child(UiTheme.note("The history begins when you begin the age of life."))
		return
	var end_years: float = ms[-1]["years"]
	for m in ms:
		var age := Label.new()
		age.text = EonFilm.ago_text(end_years - float(m["years"]))
		age.add_theme_color_override("font_color", UiTheme.ACCENT)
		_box.add_child(age)
		var row := HBoxContainer.new()
		var title := Label.new()
		title.text = m["title"]
		title.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 2)
		title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		row.add_child(title)
		var dir: Vector3 = m["direction"]
		var planet: bool = m.get("planet_scale", false)
		var show := UiTheme.button("Show", func(): main.show_place(dir, 3.2 if planet else 1.8))
		show.focus_mode = Control.FOCUS_NONE
		row.add_child(show)
		_box.add_child(row)
		_box.add_child(UiTheme.note(EonFilm._sentence(m["where"]) + ". " + String(m["cause"])))
	var replay := UiTheme.button("Replay the eons", func(): main.replay_film())
	replay.focus_mode = Control.FOCUS_NONE
	_box.add_child(replay)
	_box.add_child(UiTheme.heading("Since they appeared"))
	var emerged: float = state.get("species", {}).get("emerged_years", 0.0)
	for c in chron:
		var line := Label.new()
		line.text = "Year %d · %s" % [int(floor(float(c["years"]) - emerged)), c["title"]]
		line.add_theme_color_override("font_color", UiTheme.VALUE)
		_box.add_child(line)
		_box.add_child(UiTheme.note(c["text"]))
