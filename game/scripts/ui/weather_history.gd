# A cast is anchored to a place. Its consequences follow the groups that
# produced the food, even after they move or split into different peoples.
extends VBoxContainer

const GAIN := Color("87e2ce")
const LOSS := Color("ffa088")
const SUN := Color("ffda98")
const WATER := Color("88c9ec")
const Cause := preload("res://scripts/ui/cause_readout.gd")
var main: Node
var _picker := OptionButton.new()
var _sky := Control.new()
var _balance := UiTheme.note("")
var _outlook := UiTheme.note("")
var _list := ScrollContainer.new()
var _rows := VBoxContainer.new()
var _now := UiTheme.note("")
var _sites := HBoxContainer.new()
var _follow_button: Button
var _find: Button
var _aim: Button
var _run_result: Button
var _memory_note := UiTheme.note("")
var _trace := {}
var _has_rows := false
var _traces: Array = []
var _group := -1
var _gain := 0.0
var _loss := 0.0
var _people := 0.0
var _latest := -1
var _season := -1
var _current := {}
var _then := {}
var _site_name := ""
var _pending_preview := {}
var _outlooks := {}


func setup(game: Node) -> void:
	main = game
	add_theme_constant_override("separation", 6)
	_picker.fit_to_longest_item = false
	_picker.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	_picker.item_selected.connect(func(i): _select(_traces[i], -1))
	add_child(_picker)
	_sky.custom_minimum_size = Vector2(300, 72)
	_sky.draw.connect(_draw_sky)
	add_child(_sky)
	var places := HBoxContainer.new()
	add_child(places)
	for item in [["Source", "direction"], ["Downwind", "downwind"]]:
		var b := UiTheme.button(item[0], func(): main.show_problem(_trace[item[1]]))
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		places.add_child(b)
	places.add_child(UiTheme.button("Record", func(): main.show_record_chain(_trace.record)))
	_balance.add_theme_color_override("font_color", UiTheme.TEXT)
	add_child(_outlook)
	add_child(_balance)
	_list.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_list.custom_minimum_size.y = 104
	add_child(_list)
	_rows.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_list.add_child(_rows)
	add_child(_now)
	_now.add_theme_color_override("font_color", UiTheme.TEXT)
	add_child(_sites)
	_sites.add_child(UiTheme.button("First site", func(): main.show_problem(_then.direction)))
	_find = UiTheme.button("Find now", func(): main.show_problem(_current.direction))
	_sites.add_child(_find)
	_aim = UiTheme.button("Aim rain", func(): main.aim_weather(0, _current.direction, _group))
	_sites.add_child(_aim)
	_aim.tooltip_text = "Preview rain where this group lives today. No mana is spent until you cast."
	_follow_button = UiTheme.button("Carry the flame here", func(): main.ui.part2.toggle_flame(_group))
	add_child(_follow_button)
	_memory_note.add_theme_color_override("font_color", ShellTheme.ACCENT)
	_memory_note.visible = false
	add_child(_memory_note)
	var pace := HBoxContainer.new()
	pace.add_theme_constant_override("separation", 6)
	add_child(pace)
	var step := UiTheme.button("Next season   ›", func(): main.sim.run_until(TimeNote.SEASON))
	step.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	pace.add_child(step)
	_run_result = UiTheme.button("Run until it shows", _toggle_run_result)
	_run_result.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_run_result.tooltip_text = "Pass quiet seasons until this cast settles or a crisis draws attention back."
	pace.add_child(_run_result)


func _toggle_run_result() -> void:
	if int(main.state.society.get("run_until", 0)) == TimeNote.RESULT and not main.state.get("paused", false):
		main.set_paused(true)
	else:
		main.ui.shell.wait_for_watch()


func reset() -> void:
	_outlooks.clear()
	_pending_preview = {}
	_reset_selection()


func _reset_selection() -> void:
	_trace = {}
	_traces.clear()
	_latest = -1
	_season = -1
	_group = -1
	_current = {}
	_then = {}


func expect_cast(preview: Dictionary) -> void:
	_pending_preview = preview


func accept_cast(record: int) -> void:
	if int(_pending_preview.get("tool", -1)) in [0, 1]:
		for trace in main.sim.get_weather_traces():
			if trace.record != record or trace.tool != _pending_preview.tool or trace.turn != _pending_preview.turn:
				continue
			if (trace.direction as Vector3).angle_to(_pending_preview.direction) > 0.00001:
				continue
			_outlooks[record] = Cause.weather_estimate(_pending_preview.get("effects", []))
			if _outlooks.size() > 6:
				_outlooks.erase(_outlooks.keys()[0])
			break
	_pending_preview = {}
	_reset_selection()


func refresh(so: Dictionary, force := false) -> void:
	if not force and _latest == so.last_weather:
		if _season == so.season:
			_say_balance()
			_sync_pace()
			return
		if not _trace.is_empty() and not _trace.open:
			_season = so.season
			if _has_rows:
				_follow(_then, false)
			return
	var follow_latest: bool = _trace.get("record", -1) == _latest
	_latest = so.last_weather
	_season = so.season
	_traces = main.sim.get_weather_traces()
	_traces.reverse()
	_picker.clear()
	if _traces.is_empty():
		return
	var index := 0
	for i in _traces.size():
		var t: Dictionary = _traces[i]
		_picker.add_item("Y%d   %s" % [Game.part2_year(t.years), t.title])
		if not follow_latest and t.record == _trace.get("record", -1):
			index = i
	_picker.select(index)
	_select(_traces[index], _group if _traces[index].record == _trace.get("record", -1) else -1)


# Food is counted as a season ends, and the fields only in the growing seasons: until the first count a cast
# can change, there is no result to show, only when to look for one.
func _say_balance() -> void:
	if _trace.is_empty():
		return
	if _has_rows or not _trace.open:
		_balance.text = "%s · Food production in person-months\n%.1f gained   /   %.1f lost" % [
			"Observed so far" if _trace.open else "Observed at close", _gain, _loss]
		if _people >= 1.0:   # the preview speaks of each person: the same result in its measure
			_balance.text += "\nAbout %+.2f months of food each for the %s people it changed" % [(_gain - _loss) / _people, Part2Hud.num(_people)]
		return
	var so: Dictionary = main.state.society
	var first: float = _trace.first_count_years
	var wait := first - float(main.state.get("era_years", 0.0))
	if first < 0.0:
		_balance.text = "Food production\nNo one lives under it or downwind, so there is nothing to count."
	elif wait <= 0.0:
		_balance.text = "So far   ·   Food production\nNo measurable change at the first count."
	else:
		# The season that ends at the first count, counted from the one in progress.
		var ahead := roundi((first - float(so.season_start_years)) / maxf(float(so.season_years), 1e-6)) - 1
		var season: String = Part2Hud.SEASON_NAMES[posmod(int(so.season_of_year) + ahead, 4)]
		_balance.text = "Food production: not counted yet\nThe first effect can show when the %s ends, in %s (year %d)." % [
			season if season.ends_with("season") else season + " season", Part2Hud.span(wait), Game.part2_year(first - 1e-6)]


static func _net(c: Dictionary) -> float:
	return float(c.local) + float(c.downwind)


func _select(t: Dictionary, keep: int) -> void:
	_trace = t
	_picker.tooltip_text = t.title
	_sky.accessibility_name = "More rain at the source, drier downwind" if t.rain else (
		"Less rain at the source, wetter downwind" if int(t.tool) == 1 else "")
	_outlook.visible = _outlooks.has(t.record)
	if _outlook.visible:
		var estimate: Vector2 = _outlooks[t.record]
		_outlook.text = "Forecast at casting · Year ahead\n%.1f gained   /   %.1f lost person-months" % [estimate.x, estimate.y]
		_outlook.tooltip_text = "The outlook compares the year ahead with and without this cast."
	_sky.queue_redraw()
	for row in _rows.get_children():
		_rows.remove_child(row)
		row.queue_free()
	var gain := 0.0
	var loss := 0.0
	_people = 0.0
	var selected := {}
	var changes: Array = t.changes
	# Neighbours can share a valley. Keep the site of the cast even if they moved.
	var names := {}
	if not changes.is_empty():
		for g in main.groups():
			names[g.id] = g.name
	changes.sort_custom(func(a, b): return absf(_net(a)) > absf(_net(b)))
	for c in changes:
		var net := _net(c)
		gain += maxf(0.0, net)
		loss += maxf(0.0, -net)
		_people += float(c.population)
		if selected.is_empty() or c.group == keep:
			selected = c
		var b := UiTheme.button("", func(): _follow(c, true), true)
		b.set_meta("group", c.group)
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.custom_minimum_size.y = 30
		var community := String(names.get(c.group, ""))
		var site := Game.sentence(c.place) if community.is_empty() else "%s · %s" % [community, c.place]
		b.tooltip_text = "%s\nSource %+.2f   ·   Downwind %+.2f person-months" % [site, c.local, c.downwind]
		var line := HBoxContainer.new()
		line.mouse_filter = Control.MOUSE_FILTER_IGNORE
		b.add_child(line)
		line.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 6)
		var name_label := Label.new()
		name_label.text = site
		name_label.clip_text = true
		name_label.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
		name_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		ShellTheme.set_font_size(name_label, ShellTheme.SMALL)
		line.add_child(name_label)
		var number := UiTheme.heading("%+.1f" % net, ShellTheme.SMALL)
		number.add_theme_color_override("font_color", GAIN if net > 0 else LOSS)
		line.add_child(number)
		_rows.add_child(b)
	_gain = gain
	_loss = loss
	_has_rows = not changes.is_empty()
	_say_balance()
	_sync_pace()
	_list.visible = _has_rows
	_sites.visible = _list.visible
	_follow_button.visible = _has_rows and not main.state.society.flame.active
	if selected.is_empty():
		_now.text = "" if t.open else "No measurable change in food production."
		_now.visible = _now.text != ""
		return
	_now.visible = true
	if keep == -1:
		_list.scroll_vertical = 0
	_follow(selected, false)


func _follow(c: Dictionary, jump: bool) -> void:
	_group = c.group
	_then = c
	var place := String(c.place).rsplit(" of ", true, 1)[-1]
	_site_name = "%s  %+.1f" % [Game.sentence(place), _net(c)]
	for b in _rows.get_children():
		b.set_pressed_no_signal(b.get_meta("group") == _group)
	_current = main.sim.get_group(_group)
	_find.disabled = _current.is_empty()
	_find.tooltip_text = "This group can no longer be traced." if _find.disabled else "Fly to where this group lives now."
	_follow_button.disabled = _current.is_empty()
	_follow_button.tooltip_text = "This group can no longer be traced." if _follow_button.disabled else "Carry the flame with this group."
	var need_rain: float = main.tool_cost(0)
	_aim.disabled = _current.is_empty() or main.state.society.mana < need_rain
	_aim.tooltip_text = ("This group can no longer be traced." if _current.is_empty() else ("Needs at least %s Mana to aim rain." % Part2Hud.mana_price(need_rain) if main.state.society.mana < need_rain else "Aim rain at this group."))
	var words := "Person-months here · %+.1f from the source, %+.1f from downwind" % [float(c.local), float(c.downwind)]
	words += "\n%s people when the weather changed" % Part2Hud.num(c.population)
	if not _current.is_empty():
		var where := "Still here" if _current.cell == c.cell else "Now at %s" % _current.place
		words += "\n%s   ·   %s people   ·   %s in store" % [where, Part2Hud.num(_current.population), Part2Hud.months(_current.stores_years)]
		var rx: Dictionary = main.sim.get_group_exposure(_group)
		if rx.get("exposed", false):
			words += "\nWithout extra rain, ordinary yields and trade feed about %s of them." % Part2Hud.num(float(rx.get("ordinary_total", 0.0)))
	else:
		words += " This group can no longer be traced."
	_now.text = words
	if jump:
		main.show_problem(c.direction)


func _sync_pace() -> void:
	if _trace.is_empty():
		_run_result.visible = false
		_memory_note.visible = false
		return
	var so: Dictionary = main.state.get("society", {})
	var watching := false
	for w in so.get("watches", []):
		if int(w.get("state", 1)) == 0:
			watching = true
			break
	var running: bool = int(so.get("run_until", 0)) == TimeNote.RESULT and not main.state.get("paused", false)
	_run_result.visible = watching or running
	_run_result.text = "Pause" if running else "Run until it shows"
	var story := ""
	for m in so.get("myths", []):
		if int(m.get("act_record", -1)) == int(_trace.get("record", -2)):
			story = "Remembered: “%s”" % String(m.get("title", ""))
			break
	_memory_note.text = story
	_memory_note.visible = story != ""


func map_trace() -> Dictionary:
	if not is_visible_in_tree() or _trace.is_empty():
		return {}
	var sites := []
	if _sites.visible:
		sites.append({"direction": _then.direction, "label": _site_name, "tint": GAIN if _net(_then) >= 0 else LOSS})
		if not _current.is_empty() and _current.cell != _then.cell:
			sites.append({"direction": _current.direction, "label": "Now", "tint": UiTheme.TEXT})
	return {"source": _trace.direction, "end": _trace.downwind, "rain": _trace.rain, "sites": sites}


# The two skies are opposite ends of one transfer. Rain here dries the far
# side. Clearing the sky reverses the transfer. The arc bends with the cast.
func _draw_sky() -> void:
	if _trace.is_empty():
		return
	var w := _sky.size.x
	var font := get_theme_default_font()
	var rain: bool = _trace.rain
	for side in 2:
		var wet := (side == 0) == rain
		var x := w * (0.18 + 0.64 * side)
		_sky.draw_rect(Rect2(w * 0.5 * side, 0, w * 0.5, 72), Color("1f4354") if wet else Color("65483b"))
		if wet:
			for j in 7:
				var drop := Vector2(x - 21 + 7 * j, 31 + (j % 2) * 6)
				_sky.draw_line(drop, drop + Vector2(-4, 11), WATER, 1.5, true)
			for p in [Vector3(-13, 24, 8), Vector3(-2, 19, 12), Vector3(12, 23, 9)]:
				_sky.draw_circle(Vector2(x + p.x, p.y), p.z, Color("c7e5eb"), true, -1, true)
		else:
			_sky.draw_circle(Vector2(x, 27), 16, Color("ed9a60"))
			_sky.draw_circle(Vector2(x, 27), 12, SUN)
	for layer in 2:
		var points := PackedVector2Array([Vector2(0, 72)])
		for i in 65:
			var t := i / 64.0
			points.append(Vector2(t * w, 51 + layer * 9 + sin(t * 16 + layer * 3) * 6 + sin(t * 38) * 2))
		points.append(Vector2(w, 72))
		_sky.draw_colored_polygon(points, [Color("34505a"), Color("162632")][layer])
	var path := PackedVector2Array()
	for i in 31:
		var t := i / 30.0
		path.append(Vector2(w * (0.31 + 0.38 * t), 22 + _trace.turn * sin(t * PI) * 10))
	_sky.draw_polyline(path, UiTheme.TEXT, 1.5, true)
	var head := path[-1]
	var dir := (head - path[-2]).normalized()
	_sky.draw_polyline(PackedVector2Array([head - dir.rotated(0.52) * 8, head, head - dir.rotated(-0.52) * 8]), UiTheme.TEXT, 2, true)
	_sky.draw_string(font, Vector2(0, 67), ["Turned left", "Prevailing wind", "Turned right"][_trace.turn + 1],
		HORIZONTAL_ALIGNMENT_CENTER, w, ShellTheme.px(ShellTheme.MIN_FONT), UiTheme.TEXT)
