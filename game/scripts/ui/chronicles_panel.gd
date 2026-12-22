# The living chronicles (sprint 7): the voices of the people, gathered by
# place, newest first. Many voices about one thing mark the real trouble;
# a voice may be wrong, and once its trouble is over the panel says what was
# really going on. The core chooses every voice and its words; this only
# lays them out. The workspace shows it (the "voices" panel).
class_name ChroniclesPanel
extends VBoxContainer

const PLACES_SHOWN := 12
const PER_PLACE := 2

var main: Node
var _key := ""
var _watch_cell := -1
var _watch_role := -1
var _show_recurring := false
var _unfolded := {}   # places with every voice on show


func setup(main_node: Node) -> void:
	main = main_node
	add_theme_constant_override("separation", 20)
	visible = false


func toggle() -> void:
	main.ui.part2.toggle_panel("voices")


func watch_voice(cell: int, role: int) -> void:
	_watch_cell = cell
	_watch_role = role
	if main.ui.shell.panel_open("voices"):
		refresh(true)
	else:
		main.ui.shell.open_panel("voices")


func refresh(force := false) -> void:
	if not visible and not force:
		return
	var key := "%s:%s" % [main.state.get("society", {}).get("voice_key", 0), main.state.get("society", {}).get("record_key", 0)]
	if key == _key and not force:
		return
	_key = key
	for c in get_children():
		remove_child(c)
		c.queue_free()
	var recurring: Array = main.sim.get_recurring_voices(_watch_cell >= 0, _watch_cell, _watch_role)
	if _watch_cell >= 0:
		_one_role(recurring)
		return
	if not recurring.is_empty():
		_roles(recurring)
	var voices: Array = main.sim.get_voices()
	if voices.is_empty():
		add_child(ShellPage.para("Nobody has said anything worth hearing yet."))
		return
	# Places in the order they last spoke.
	var order: Array = []
	var by_place := {}
	for i in range(voices.size() - 1, -1, -1):
		var v: Dictionary = voices[i]
		var where := String(v["where"])
		if not by_place.has(where):
			by_place[where] = []
			order.append(where)
		(by_place[where] as Array).append(v)
	for where in order.slice(0, PLACES_SHOWN):
		_place(where, by_place[where])


func _box(gap := 6) -> VBoxContainer:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", gap)
	add_child(box)
	return box


func _place(where: String, list: Array) -> void:
	var first: Dictionary = list[0]
	# What the place speaks of, counted.
	var topics := {}
	for v in list:
		topics[v["topic_name"]] = int(topics.get(v["topic_name"], 0)) + 1
	var parts := PackedStringArray()
	for t in topics:
		parts.append("%d about %s" % [topics[t], t])
	var box := _box()
	var id := int(first.get("group", -1))
	var g: Dictionary = main.sim.get_group(id) if id >= 0 else {}
	var dir: Vector3 = first["direction"]
	var head := ShellPage.choice(GameShell.name_of(g) if not g.is_empty() else EonFilm._sentence(where),
		"%s. %s" % [EonFilm._sentence(String(first["people_name"])), ", ".join(parts)], "",
		func():
			if g.is_empty():
				main.ui.shell.look_at_place(dir)
			else:
				main.ui.shell.open_place(id, true))
	var sw := ColorRect.new()   # their people's colour on the map
	sw.color = SocietyView.people_colour(int(first["people"]))
	sw.custom_minimum_size.x = 6
	sw.mouse_filter = Control.MOUSE_FILTER_IGNORE
	head.get_child(0).add_child(sw)
	head.get_child(0).move_child(sw, 0)
	box.add_child(head)
	var most: int = 8 if _unfolded.get(where, false) else PER_PLACE
	for v in list.slice(0, most):
		_say(box, v)
	if list.size() > most and most == PER_PLACE:
		var b := ShellTheme.button("%d more here" % (mini(list.size(), 8) - most), func():
			_unfolded[where] = true
			refresh(true), "QuietButton")
		b.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
		box.add_child(b)


func _say(box: Control, v: Dictionary) -> void:
	var speaker := String(v["speaker"])
	if v["role"] not in ["the landing", "the granary"]:
		speaker += ", " + String(v["role"])
	box.add_child(ShellPage.voice(String(v["text"]), "%s, year %d" % [speaker, Game.part2_year(float(v["years"]))]))
	if v.get("misleading", false) and v.get("resolved", false):
		box.add_child(ShellPage.small("Later it was clear they were wrong: " + String(v["truth"]), ShellTheme.LOSS))


# Those who speak again and again: a role at a place, through its earlier words.
func _roles(recurring: Array) -> void:
	var box := _box()
	var find := ShellTheme.button("Hide voices that stay" if _show_recurring else "Find voices that stay (%d)" % recurring.size(), func():
		_show_recurring = not _show_recurring
		refresh(true))
	find.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	box.add_child(find)
	if not _show_recurring:
		return
	box.add_child(ShellPage.small("Follow a role at a place through its earlier words."))
	for voice in recurring:
		var cell := int(voice["cell"])
		var role := int(voice["role"])
		box.add_child(ShellPage.choice(EonFilm._sentence(String(voice["label"])), "" if voice["active"] else "Fallen quiet", "", func(): watch_voice(cell, role)))


func _one_role(recurring: Array) -> void:
	var back := ShellTheme.button("All voices", func():
		_watch_cell = -1
		refresh(true))
	back.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	add_child(back)
	for voice in recurring:
		if int(voice["cell"]) != _watch_cell or int(voice["role"]) != _watch_role:
			continue
		var box := _box()
		box.add_child(ShellTheme.label(EonFilm._sentence(String(voice["label"])), ShellTheme.SECTION, ShellTheme.TEXT, ShellTheme.bold()))
		box.add_child(ShellPage.small("This role is still here." if voice["active"] else "This role has fallen quiet."))
		var direction: Vector3 = voice["direction"]
		var go := ShellTheme.button("Go there", func(): main.ui.shell.look_at_place(direction), "QuietButton")
		go.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
		box.add_child(go)
		var changes: Array = voice["changes"]
		changes.reverse()
		for change in changes:
			box.add_child(ShellPage.small("Year %d: %s" % [Game.part2_year(float(change["years"])), change["text"]]))
		var words: Array = voice["history"]
		words.reverse()
		for word in words:
			box.add_child(ShellPage.voice(String(word["text"]), "Year %d" % Game.part2_year(float(word["years"]))))
			if word["misleading"] and word["resolved"]:
				box.add_child(ShellPage.small("Later it was clear: " + String(word["truth"]), ShellTheme.LOSS))
		return
	add_child(ShellPage.para("This voice is no longer in the record."))
