# The planet's history (sprints 5 and 6), kept after the film: the eons'
# milestones with their age, place and cause, then the record of the
# society's history since the species appeared. Each crisis and each
# intervention reads as a chain: what happened, why, what it did to the
# people, and what it leads to, with the people before and after. Every
# entry with a place can turn the view to it; the film can be replayed.
class_name HistoryPanel
extends PanelContainer

var main: Node
var _box: VBoxContainer
var _key := ""
var _titles := {}  # record id -> [title, years], for entries that trace back to another
var _chain_from := -1  # sprint 8: an entry shown first with what it traces back to (-1: none)


func setup(main_node: Node) -> void:
	main = main_node
	set_anchors_and_offsets_preset(Control.PRESET_RIGHT_WIDE)
	offset_right = -12
	offset_left = -12 - 420
	offset_top = 64
	offset_bottom = -110
	var bg := StyleBoxFlat.new()
	bg.bg_color = UiTheme.PANEL_SOLID
	bg.set_corner_radius_all(8)
	bg.set_content_margin_all(12)
	add_theme_stylebox_override("panel", bg)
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
		_chain_from = -1
	else:
		refresh(true)
		UiMotion.reveal(self, Vector2(1.0, 0.5))


# Sprint 8: opens the record with an entry first, followed back through what
# it grew from (each entry's "because of"), however old.
func show_chain(record_id: int) -> void:
	_chain_from = record_id
	refresh(true)
	if not UiMotion.is_shown(self):
		UiMotion.reveal(self, Vector2(1.0, 0.5))


const KIND_COLOURS := {2: Color(0.55, 0.78, 1.0), 3: Color(1.0, 0.68, 0.30), 5: Color(0.80, 0.72, 1.0),
	9: Color(0.95, 0.80, 0.45), 10: Color(0.75, 0.85, 0.95), 11: Color(1.0, 0.85, 0.45), 12: Color(0.95, 0.40, 0.32),
	13: Color(0.85, 0.75, 1.0), 14: Color(0.45, 0.75, 1.0), 15: Color(1.0, 0.36, 0.30),
	16: Color(0.98, 0.80, 0.46), 17: Color(0.92, 0.94, 1.0)}  # sprint 10: ground reshaped, salt laid bare


func refresh(force := false) -> void:
	if not visible and not force:
		return
	var state: Dictionary = main.state
	var ms: Array = state.get("eon", {}).get("milestones", [])
	var key := "%d|%d|%s|%d" % [ms.size(), int(state.get("society", {}).get("record_key", 0)), state.get("species", {}).get("name", ""), _chain_from]
	if key == _key and not force:
		return
	_key = key
	for c in _box.get_children():
		c.queue_free()
	_box.add_child(UiTheme.heading("The planet's history", UiTheme.FONT_SIZE + 6))
	if _chain_from >= 0 and not ms.is_empty():
		_add_chain(main.sim.get_record(), float(state.get("species", {}).get("emerged_years", 0.0)))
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
	_box.add_child(UiTheme.note("Newest first. Each crisis and each thing you did, from its cause to what it led to."))
	var emerged: float = state.get("species", {}).get("emerged_years", 0.0)
	var record: Array = main.sim.get_record()
	_titles.clear()
	for e in record:
		_titles[int(e["id"])] = [String(e["title"]), float(e["years"])]
	record.reverse()
	for e in record.slice(0, 40):
		_add_entry(e, emerged)
	if record.size() > 40:
		_box.add_child(UiTheme.note("Older entries are kept in the save; the panel shows the newest 40."))


# Sprint 8: the chosen entry, then each entry it grew from, oldest last.
func _add_chain(record: Array, emerged: float) -> void:
	var by_id := {}
	for e in record:
		by_id[int(e["id"])] = e
		_titles[int(e["id"])] = [String(e["title"]), float(e["years"])]
	_box.add_child(UiTheme.heading("Traced back"))
	_box.add_child(UiTheme.note("From what is there now, back to what began it."))
	var id := _chain_from
	var shown := 0
	while by_id.has(id) and shown < 6:
		var e: Dictionary = by_id[id]
		if shown > 0:
			var arrow := UiTheme.note("which grew from")
			arrow.add_theme_color_override("font_color", UiTheme.ACCENT)
			_box.add_child(arrow)
		_add_entry(e, emerged)
		shown += 1
		id = int(e.get("cause_record", -1))
	if shown == 0:
		_box.add_child(UiTheme.note("The record no longer holds this story; the place itself still says what it knows."))
	var close := UiTheme.button("Back to the whole record", _clear_chain)
	close.focus_mode = Control.FOCUS_NONE
	_box.add_child(close)
	_box.add_child(HSeparator.new())


func _clear_chain() -> void:
	_chain_from = -1
	refresh(true)


func _add_entry(e: Dictionary, emerged: float) -> void:
	var row := HBoxContainer.new()
	var line := Label.new()
	line.text = "Year %d · %s%s" % [int(floor(float(e["years"]) - emerged)) + 1, e["title"], "  (still unfolding)" if e.get("open", false) else ""]
	line.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	line.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	line.add_theme_color_override("font_color", KIND_COLOURS.get(int(e["kind"]), UiTheme.VALUE))
	row.add_child(line)
	if e.get("has_place", false):
		var dir: Vector3 = e["direction"]
		var show := UiTheme.button("Show", func(): main.show_problem(dir))
		show.focus_mode = Control.FOCUS_NONE
		row.add_child(show)
	_box.add_child(row)
	_box.add_child(UiTheme.note(String(e["text"])))
	# Sprint 7: an earlier act this traces back to (a river moved, the act a story grew from).
	var back: int = int(e.get("cause_record", -1))
	if back >= 0 and _titles.has(back):
		var because := UiTheme.note("Because of: %s (year %d)" % [_titles[back][0], int(floor(float(_titles[back][1]) - emerged)) + 1])
		because.add_theme_color_override("font_color", Color(0.55, 0.78, 1.0))
		_box.add_child(because)
	for part in [["Why", "cause"], ["What it did", "effect"], ["What next", "next"]]:
		var text: String = e.get(part[1], "")
		if text != "":
			var n := UiTheme.note("%s: %s" % [part[0], text])
			n.add_theme_color_override("font_color", UiTheme.TEXT)
			_box.add_child(n)
	if e.get("has_before", false):
		var before := "Before: %s people, %s for the year ahead" % [Part2Hud.num(e["before_people"]), Part2Hud.months(float(e["before_food_year"]))]
		if float(e.get("before_harvest", 0.0)) > 0.0:
			before += ", the harvest heading for %d%% of normal" % int(round(float(e["before_harvest"]) * 100.0))
		var after := "After: still unfolding."
		if e.get("has_after", false):
			after = "After: %s people, %s for the year ahead" % [Part2Hud.num(e["after_people"]), Part2Hud.months(float(e["after_food_year"]))]
			if float(e.get("after_harvest", 0.0)) > 0.0:
				after += ", the last harvest at %d%% of normal" % int(round(float(e["after_harvest"]) * 100.0))
		var ba := UiTheme.note(before + ".  " + after + ("" if after.ends_with(".") else "."))
		ba.add_theme_color_override("font_color", UiTheme.ACCENT)
		_box.add_child(ba)
