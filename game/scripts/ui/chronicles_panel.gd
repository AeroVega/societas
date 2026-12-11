# The living chronicles (sprint 7): the voices of the people, gathered by
# place, newest first. Many voices about one thing mark the real trouble;
# a voice may be wrong, and once its trouble is over the panel says what was
# really going on. The core chooses every voice and its words; this only
# lays them out.
class_name ChroniclesPanel
extends PanelContainer

const PLACES_SHOWN := 12
const PER_PLACE := 4

var main: Node
var _box: VBoxContainer
var _key := ""
var _watch_cell := -1
var _watch_role := -1
var _show_recurring := false


func setup(main_node: Node) -> void:
	main = main_node
	set_anchors_and_offsets_preset(Control.PRESET_RIGHT_WIDE)
	offset_right = -12
	offset_left = -12 - 440
	offset_top = 184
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
	else:
		refresh(true)
		UiMotion.reveal(self, Vector2(1.0, 0.5))


func watch_voice(cell: int, role: int) -> void:
	_watch_cell = cell
	_watch_role = role
	refresh(true)
	if not UiMotion.is_shown(self):
		UiMotion.reveal(self, Vector2(1.0, 0.5))


func refresh(force := false) -> void:
	if not visible and not force:
		return
	var key := "%s:%s" % [main.state.get("society", {}).get("voice_key", 0), main.state.get("society", {}).get("record_key", 0)]
	if key == _key and not force:
		return
	_key = key
	for c in _box.get_children():
		c.queue_free()
	_box.add_child(UiTheme.heading("The chronicles", UiTheme.FONT_SIZE + 6))
	_box.add_child(UiTheme.note("What people say, to nobody in particular, place by place, newest first. Many voices about one thing mark the real trouble; one voice may be wrong."))
	var recurring: Array = main.sim.get_recurring_voices(_watch_cell >= 0, _watch_cell, _watch_role)
	if _watch_cell >= 0:
		_box.add_child(UiTheme.button("All voices", func():
			_watch_cell = -1
			refresh(true)))
		for voice in recurring:
			if int(voice["cell"]) != _watch_cell or int(voice["role"]) != _watch_role:
				continue
			_box.add_child(UiTheme.heading(String(voice["label"]), UiTheme.FONT_SIZE + 2))
			_box.add_child(UiTheme.note("This role is still here." if voice["active"] else "This role has fallen quiet."))
			var changes: Array = voice["changes"]
			changes.reverse()
			for change in changes:
				_box.add_child(UiTheme.note("Year %d: %s" % [Game.part2_year(float(change["years"])), change["text"]]))
			var words: Array = voice["history"]
			words.reverse()
			for word in words:
				_box.add_child(UiTheme.note("Year %d: %s" % [Game.part2_year(float(word["years"])), word["text"]]))
				if word["misleading"] and word["resolved"]:
					_box.add_child(UiTheme.note("Later it was clear: " + String(word["truth"])))
			return
		_box.add_child(UiTheme.note("This voice is no longer in the record."))
		return
	if not recurring.is_empty():
		var find_label := "Hide voices that stay" if _show_recurring else "Find voices that stay (%d)" % recurring.size()
		_box.add_child(UiTheme.button(find_label, func():
			_show_recurring = not _show_recurring
			refresh(true)))
		if _show_recurring:
			_box.add_child(UiTheme.note("Follow a role at a place through its earlier words."))
			for voice in recurring:
				var cell := int(voice["cell"])
				var role := int(voice["role"])
				var row := HBoxContainer.new()
				var follow := UiTheme.button(String(voice["label"]) + ("" if voice["active"] else " (quiet)"), func(): watch_voice(cell, role))
				follow.size_flags_horizontal = Control.SIZE_EXPAND_FILL
				row.add_child(follow)
				var direction: Vector3 = voice["direction"]
				row.add_child(UiTheme.button("Show", func(): main.show_problem(direction)))
				_box.add_child(row)
	var voices: Array = main.sim.get_voices()
	if voices.is_empty():
		_box.add_child(UiTheme.note("Nobody has said anything worth hearing yet."))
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
		var list: Array = by_place[where]
		var first: Dictionary = list[0]
		# What the place speaks of, counted.
		var topics := {}
		for v in list:
			topics[v["topic_name"]] = int(topics.get(v["topic_name"], 0)) + 1
		var parts: Array = []
		for t in topics:
			parts.append("%d about %s" % [topics[t], t] if int(topics[t]) != 1 else "one about %s" % t)
		var row := HBoxContainer.new()
		var head := Label.new()
		head.text = "%s · %s" % [EonFilm._sentence(where), first["people_name"]]
		head.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		head.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		head.add_theme_color_override("font_color", SocietyView.people_colour(int(first["people"])).lightened(0.3))
		row.add_child(head)
		var dir: Vector3 = first["direction"]
		var show := UiTheme.button("Show", func(): main.show_problem(dir))
		show.focus_mode = Control.FOCUS_NONE
		row.add_child(show)
		_box.add_child(row)
		_box.add_child(UiTheme.note("Voices here: " + ", ".join(parts) + "."))
		for v in list.slice(0, PER_PLACE):
			var quote := Label.new()
			quote.text = "“%s”" % v["text"]
			quote.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			quote.add_theme_color_override("font_color", UiTheme.TEXT)
			_box.add_child(quote)
			var speaker := String(v["speaker"])
			if v["role"] not in ["the landing", "the granary"]:
				speaker += ", " + String(v["role"])
			_box.add_child(UiTheme.note("%s, year %d" % [speaker, Game.part2_year(float(v["years"]))]))
			if v.get("misleading", false) and v.get("resolved", false):
				var later := UiTheme.note("Later it was clear they were wrong: " + String(v["truth"]))
				later.add_theme_color_override("font_color", UiTheme.WARN)
				_box.add_child(later)
