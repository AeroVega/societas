# The people's record (sprints 5 and 6): the society's history since the species
# appeared. Each crisis and each intervention reads as a chain: what happened,
# why, what it did to the people, and what it leads to, with the people before
# and after. An entry shows what happened; the rest unfolds under it, and what
# it grew from is a press away. The planet's own timeline (the eons) and its
# replay belong to the journey through the ages (scripts/life). The workspace shows it (the
# "record" panel).
class_name HistoryPanel
extends VBoxContainer

const SHOWN := 40
const Watching := preload("res://scripts/ui/watching.gd")

var main: Node
var _key := ""
var _titles := {}  # record id -> [title, years], for entries that trace back to another
var _chain_from := -1  # sprint 8: an entry shown first with what it traces back to (-1: none)
var _unfolded := {}    # record ids whose detail is on show


func setup(main_node: Node) -> void:
	main = main_node
	add_theme_constant_override("separation", 18)
	visible = false


func toggle() -> void:
	main.ui.part2.toggle_panel("record")


# Sprint 8: opens the record with an entry first, followed back through what
# it grew from (each entry's "because of"), however old.
func show_chain(record_id: int) -> void:
	_chain_from = record_id
	_unfolded[record_id] = true
	if main.ui.shell.panel_open("record"):
		refresh(true)
	else:
		main.ui.shell.open_panel("record")


# Put away: the next look starts from the whole record.
func end_chain() -> void:
	_chain_from = -1


const KIND_COLOURS := {2: Color(0.55, 0.78, 1.0), 3: Color(1.0, 0.68, 0.30), 5: Color(0.80, 0.72, 1.0),
	9: Color(0.95, 0.80, 0.45), 10: Color(0.75, 0.85, 0.95), 11: Color(1.0, 0.85, 0.45), 12: Color(0.95, 0.40, 0.32),
	13: Color(0.85, 0.75, 1.0), 14: Color(0.45, 0.75, 1.0), 15: Color(1.0, 0.36, 0.30),
	16: Color(0.98, 0.80, 0.46), 17: Color(0.92, 0.94, 1.0),  # sprint 10: ground reshaped, salt laid bare
	19: Color(0.62, 0.90, 0.66),  # knowledge travels: what a people took up, believes and how it decides
	20: Color(1.0, 0.55, 0.30),  # Restless Ground: a volcano stirs or erupts, the ground shakes
	22: Color(0.60, 0.82, 0.78),  # something out there: stories of it, sightings, losses, bones
	23: Color(0.56, 0.72, 0.92),  # great storms: what they did, what was learned of them, good rains
	21: Color(0.86, 0.74, 0.50)}  # Towns and Cities: a place grows, ranks up or shrinks


func refresh(force := false) -> void:
	if not visible and not force:
		return
	var state: Dictionary = main.state
	var committed: bool = not state.get("eon", {}).get("milestones", []).is_empty()
	var key := "%s|%d|%s|%d" % [committed, int(state.get("society", {}).get("record_key", 0)), state.get("species", {}).get("name", ""), _chain_from]
	if key == _key and not force:
		return
	_key = key
	for c in get_children():
		remove_child(c)
		c.queue_free()
	if not committed:
		add_child(ShellPage.para("The record begins when the first people appear."))
		return
	var record: Array = main.sim.get_record()
	_titles.clear()
	for e in record:
		_titles[int(e["id"])] = [String(e["title"]), float(e["years"])]
	if _chain_from >= 0:
		_add_chain(record)
		return
	record.reverse()
	if not main.managing():
		record = record.filter(Watching.tells)
	if record.is_empty():
		add_child(ShellPage.para("Nothing has happened yet that anyone will remember."))
	for e in record.slice(0, SHOWN):
		_add_entry(e)
	if record.size() > SHOWN:
		add_child(ShellPage.small("The newest %d. Older entries are kept in the save." % SHOWN))


# Sprint 8: the chosen entry, then each entry it grew from, oldest last.
func _add_chain(record: Array) -> void:
	var by_id := {}
	for e in record:
		by_id[int(e["id"])] = e
	var back := ShellTheme.button("Show the whole record", _clear_chain)
	back.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	add_child(back)
	var id := _chain_from
	var shown := 0
	while by_id.has(id) and shown < 6:
		var e: Dictionary = by_id[id]
		if shown > 0:
			add_child(ShellPage.small("which grew from"))
		_add_entry(e)
		shown += 1
		id = int(e.get("cause_record", -1))
	if shown == 0:
		add_child(ShellPage.para("The record no longer holds this story. The place itself still says what it knows."))


func _clear_chain() -> void:
	_chain_from = -1
	refresh(true)


func _add_entry(e: Dictionary) -> void:
	var id := int(e["id"])
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 3)
	add_child(box)
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 8)
	var mark := ColorRect.new()   # its kind, as everywhere the record is coloured
	mark.color = KIND_COLOURS.get(int(e["kind"]), UiTheme.VALUE)
	mark.custom_minimum_size = Vector2(8, 8)
	mark.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	mark.mouse_filter = Control.MOUSE_FILTER_IGNORE
	head.add_child(mark)
	head.add_child(ShellPage.small("Year %d%s" % [Game.part2_year(float(e["years"])), ", still unfolding" if e.get("open", false) else ""]))
	box.add_child(head)
	box.add_child(ShellTheme.label(String(e["title"]) if main.managing() else Watching.title_of(e), ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.bold()))
	box.add_child(ShellPage.small(String(e["text"])))
	var detail := _detail(e)
	var actions := HBoxContainer.new()
	actions.add_theme_constant_override("separation", 18)
	if detail != null:
		var b := ShellTheme.button("", func(): pass, "QuietButton")
		var show_it := func():
			detail.visible = _unfolded.get(id, false)
			b.text = "Less" if detail.visible else "Why, and what followed"
		b.pressed.connect(func():
			_unfolded[id] = not _unfolded.get(id, false)
			show_it.call())
		show_it.call()
		actions.add_child(b)
		box.add_child(detail)
	if e.get("has_place", false):
		actions.add_child(ShellTheme.button("See the bridge" if e.has("bridge") else "Go there", func(): main.travel.to_record(e), "QuietButton"))
	if actions.get_child_count() > 0:
		box.add_child(actions)


# Why it happened, what it did, what may come, and the people before and after. Null when there is no more to say.
func _detail(e: Dictionary) -> Control:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 4)
	for part in [["Why", "cause"], ["What it did", "effect"], ["What next", "next"]]:
		var text := Watching.cause_of(e) if part[1] == "cause" and not main.managing() else String(e.get(part[1], ""))
		if text != "":
			box.add_child(ShellPage.para("%s: %s" % [part[0], text]))
	if e.get("has_before", false):
		box.add_child(ShellPage.small(_people_then("Before", e, "before")))
		box.add_child(ShellPage.small(_people_then("After", e, "after") if e.get("has_after", false) else "After: still unfolding."))
	# Sprint 7: an earlier act this traces back to (a river moved, the act a story grew from).
	var back := int(e.get("cause_record", -1))
	if back >= 0 and _chain_from < 0 and _titles.has(back):
		box.add_child(ShellPage.choice("Because of: %s" % _titles[back][0], "Year %d" % Game.part2_year(float(_titles[back][1])), "", func(): main.show_record_chain(int(e["id"]))))
	if box.get_child_count() == 0:
		box.free()
		return null
	return box


static func _people_then(when: String, e: Dictionary, key: String) -> String:
	var text := "%s: %s people" % [when, Part2Hud.num(e[key + "_people"])]
	# Entries for changes to the land kept no food before December 27, 2026: an exact nothing there is unknown, not hunger.
	if float(e[key + "_food_year"]) != 0.0:
		text += ", expecting food to last %s" % Part2Hud.months(float(e[key + "_food_year"]))
	if float(e.get(key + "_harvest", 0.0)) > 0.0:
		text += ", the harvest at %d%% of normal" % roundi(float(e[key + "_harvest"]) * 100.0)
	return text + "."
