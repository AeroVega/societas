# One focus panel for choosing a founding group, following descendants,
# handing over the flame and reading the outcome of this generation.
extends VBoxContainer

const SUN := Color("ffcc76")
const COOL := Color("8fdace")
const LOSS := Color("ff9377")
const Art := preload("res://scripts/ui/flame_art.gd")
var main: Node
var _art := Art.new()
var _calendar := preload("res://scripts/ui/two_futures.gd").new()
var _guide := UiTheme.note("")
var _list := ScrollContainer.new()
var _rows := VBoxContainer.new()
var _report := UiTheme.note("")
var _action: Button
var _step: Button
var _run: Button
var _rain: Button
var _rain_site := Vector3.ZERO
var _rain_group := -1
var _visit: Button
var _record: Button
var _places := {}
var _kin := {}
var _fire := {}
var _key := []
var _choosing := false
var _map := []
var selected := -1
var _compare: Button
var _trial: Button
var _best := -1
var _prediction := {}
var _forecast_map := []
var _outlook := UiTheme.note("")
var _task := -1
var _result: Array = []
var _revision := 0
var _request := -1


func setup(game: Node) -> void:
	main = game
	add_theme_constant_override("separation", 6)
	add_child(_art)
	add_child(_calendar)
	_calendar.hide()
	_calendar.visit.connect(_visit_forecast)
	_guide.add_theme_color_override("font_color", UiTheme.TEXT)
	add_child(_guide)
	add_child(_list)
	_list.custom_minimum_size.y = 72
	_list.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_rows.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_list.add_child(_rows)
	add_child(_report)
	_compare = UiTheme.button("See two futures", _forecast)
	_compare.tooltip_text = "Compare the next two years if you leave the flame or move it here. Both paths assume no further intervention."
	add_child(_compare)
	_outlook.add_theme_color_override("font_color", COOL)
	add_child(_outlook)
	_outlook.visibility_changed.connect(_compact)
	main.ui.resized.connect(_compact)
	_outlook.hide()
	_trial = UiTheme.button("", _challenge)
	_trial.add_theme_color_override("font_color", COOL)
	add_child(_trial)
	_trial.hide()
	_action = ShellTheme.button("", _act, "PrimaryButton")
	add_child(_action)
	var places := HBoxContainer.new()
	add_child(places)
	_visit = UiTheme.button("Visit", _visit_selected)
	places.add_child(_visit)
	places.add_child(UiTheme.button("All homes", frame))
	_rain = UiTheme.button("Aim rain", func(): main.aim_weather(0, _rain_site, _rain_group))
	places.add_child(_rain)
	_record = UiTheme.button("Record", func(): main.show_record_chain(_fire.origin if _fire.active else _fire.verdict))
	places.add_child(_record)
	_step = UiTheme.button("Next season   ›", func(): main.sim.run_until(TimeNote.SEASON))
	_step.tooltip_text = "Time runs to the end of this season, then stops."
	add_child(_step)
	_run = ShellTheme.button("", _run_on, "PrimaryButton")
	add_child(_run)


# Time runs, at the speed the bar shows, to the next thing there is to decide.
func _run_on() -> void:
	if _running():
		main.set_paused(true)
	else:
		main.sim.run_until(TimeNote.DECISION)


func _running() -> bool:
	return int(main.state.society.get("run_until", 0)) == TimeNote.DECISION and not main.state.get("paused", false)


func _sync_run(f: Dictionary) -> void:
	var met: bool = f.fed >= f.goal
	_run.visible = f.active
	_run.text = "Pause" if _running() else ("Finish the watch   ›" if met else "Run to the next decision   ›")
	_run.tooltip_text = ("Time runs until the 25 years are over." if met
		else "Time runs until a new band leaves, the flame can be passed on, trouble threatens one of these homes, or the watch ends.")


func _compact() -> void:
	var compact: bool = main.ui.size.y < 810
	_guide.visible = not compact or not _outlook.visible
	add_theme_constant_override("separation", 4 if compact else 6)


func begin(id: int) -> void:
	var so: Dictionary = main.state.society
	main.set_paused(true, "Carry the flame is open")
	_compact()
	_choosing = so.flame.origin < 0 or (id >= 0 and not so.flame.active)
	selected = id
	_key = []
	refresh(so)
	frame()


func _visit_selected() -> void:
	var g := _place(selected)
	main.show_problem(main.society_view.village_site(g).normalized() if _places.has(selected) else g.direction)


func _place(id: int) -> Dictionary:
	return _places.get(id, _kin.get(id, {}))


func preview_handoff() -> void:
	if not _fire.active or _fire.wait > 0:
		return
	for id in _kin:
		if id != _fire.bearer and _places.has(id):
			select_branch(id)
			_forecast()
			return


func _forecast() -> void:
	if _task >= 0 or not _compare.visible:
		return
	main.set_paused(true, "two futures are being compared")
	var bytes: PackedByteArray = main.sim.save_bytes()
	var id := selected
	_request = _revision
	_compare.disabled = true
	_compare.text = "Following two paths…"
	_task = WorkerThreadPool.add_task(func(): _result = SimCore.flame_futures(bytes, id), false, "Two futures")


func _exit_tree() -> void:
	if _task >= 0:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1


func _process(_delta: float) -> void:
	if is_visible_in_tree():
		_sync_run(main.state.society.flame)
	if _task < 0 or not WorkerThreadPool.is_task_completed(_task):
		return
	WorkerThreadPool.wait_for_task_completion(_task)
	_task = -1
	_compare.disabled = false
	_compare.text = "See two futures"
	if _revision != _request or not is_visible_in_tree():
		return
	if _result.size() != 2:
		main.ui.flash("The choice has changed. Select a branch again.")
		return
	var lines := PackedStringArray(["Next %d seasons without further help" % _result[0].seasons])
	_map = _map.duplicate()
	for i in 2:
		var v: Dictionary = _result[i]
		var low := "full rations" if v.place.is_empty() else "low %d%% at %s" % [roundi(v.lowest * 100), _name(v)]
		var choice := "Stay" if i == 0 else "Pass"
		lines.append("%s   %d/%d fed   ·   %s" % [choice, v.fed, v.seasons, low])
		if v.has("new_site"):
			var same: bool = i == 1 and _result[0].get("new_site", Vector3.ZERO) == v.new_site
			if same:
				_map.back().name = "New camp either way   ·   " + _short(v.new_place)
			else:
				_map.append({"id": -2 - i, "parent": v.from_group, "direction": v.new_site,
					"name": ("Stay" if i == 0 else "Pass") + "   ·   " + _short(v.new_place) + " in season %d" % v.new_season, "chosen": false,
					"lit": false, "lost": false, "risk": false, "future": true})
	if _fire.forecast < 0 and _result[0].seasons >= _fire.horizon and _result[1].seasons >= _fire.horizon:
		_best = maxi(_result[0].trial_fed, _result[1].trial_fed)
		_prediction = {}
		for path in _result:
			if path.has("new_site") and path.new_season <= _fire.horizon:
				_prediction = path
				break
		if _best < _fire.horizon:
			_trial.text = "Beat both   ·   Feed %d of %d seasons" % [_best + 1, _fire.horizon]
			_trial.tooltip_text = "Take the Third Path once this generation. Keep or pass the fire, change the weather or try another intervention. Time stops for the verdict."
			_trial.show()
	if _map.size() > _kin.size():
		frame()
	_outlook.text = "\n".join(lines)
	if _result[0].seasons > _fire.horizon:
		_outlook.text += "\nThe extended watch assumes no further help. The Third Path uses the first eight seasons."
	_outlook.tooltip_text = "The low is the smallest family ration. Dashed paths show the first new band in each future."
	_art.hide()
	_forecast_map = _map
	_calendar.show_paths(_result)
	_outlook.show()
	_compare.hide()


func _visit_forecast(mark: Dictionary) -> void:
	# The selected destination for a handoff must not change just because
	# someone inspects a possible future. Keep this label separate.
	_rain_site = mark.site
	_rain_group = -1   # they are not there yet
	_rain.text = "Rain there"
	_rain.tooltip_text = "Preview rain now at the forecast site, %s. You can turn the wind before you spend mana." % _name(mark)
	_map = _forecast_map.duplicate(true)
	var detail := "%s   ·   %d%% forecast" % [_name(mark), roundi(mark.ration * 100)]
	for p in _map:
		if p.direction.angle_to(mark.site) < 0.00001 and (p.id == mark.group or p.get("future", false)):
			p.name = detail
			p.risk = false
			main.show_problem(mark.site)
			return
	_map.append({"id": -5, "parent": -1, "direction": mark.site, "name": detail,
		"chosen": false, "lit": false, "lost": false, "risk": false, "future": true})
	main.show_problem(mark.site)


func _challenge() -> void:
	if _fire.get("outcome", -1) >= 0:
		main.show_record_chain(_fire.outcome)
	elif _best >= 0 and _fire.forecast < 0 and _request == _revision:
		_trial.disabled = true
		main.sim.third_path(_best, _prediction.get("new_site", Vector3.ZERO), _prediction.get("new_place", ""))
		main.ui.flash("The Third Path begins. Try changing the weather. Press B to follow the score.")


func reset() -> void:
	_revision += 1
	_key = []
	_fire = {}
	_map = []
	_best = -1
	_outlook.hide()
	_trial.hide()


func _act() -> void:
	if not _choosing and not _fire.active:
		_choosing = true
		_key = []
		refresh(main.state.society)
		return
	if selected >= 0:
		main.sim.light_flame(selected, _fire.active)


func _challenge_text(f: Dictionary) -> String:
	return "Beat %d fed seasons in %d for 1 Acumen. Use the fire, rain or clear skies. Each home needs at least 90%% of its ration." % [f.forecast, f.horizon]


func refresh(so: Dictionary) -> void:
	var f: Dictionary = so.flame
	var key := [so.season, f.origin, f.bearer, f.verdict, so.mana, so.last_weather]
	if _key == key:
		# Taking the challenge changes no food, time or weather. Keep the
		# player's chosen season and rain target until something changes.
		if _fire.forecast != f.forecast:
			_fire = f
			_best = -1
			_trial.hide()
			_art.update_fire(f, false)
			_guide.text = _challenge_text(f)
		return
	var resolved: bool = f.get("outcome", -1) >= 0 and _fire.get("outcome", -1) < 0
	var new_watch: bool = _choosing and f.active
	var split: bool = not _key.is_empty() and f.branches > _fire.get("branches", 0)
	if new_watch:
		_choosing = false
	_key = key
	_fire = f
	_places = {}
	for g in main.groups():
		_places[g.id] = g
	_kin = {}
	if _choosing:
		for g in main.groups():
			_kin[g.id] = g
	else:
		for b in main.sim.get_branches():
			_kin[b.id] = b
	if not _kin.has(selected):
		selected = f.bearer if _kin.has(f.bearer) else (-1 if _kin.is_empty() else _kin.keys()[0])
	if split and not new_watch:
		selected = _kin.keys().back()
	if _choosing:
		_guide.text = "Choose a community for 25 years. The flame cuts its food needs by a fifth. When new bands leave, you can pass it to them every four seasons."
	else:
		var left: int = f.duration - f.elapsed
		_guide.text = "%s fed   /   Goal %d\n%d/%d homes held fire for a year. Both goals earn %d mana." % [
			ShellPage.seasons(f.fed), f.goal, f.shared, f.share_goal, f.reward]
		_guide.text += " Feed a generation for %d Acumen." % so.acumen_reward
		if not f.active:
			_guide.text = ("A generation fed." if f.fed >= f.goal and left == 0 else "The watch has ended.") + " " + _guide.text
	if not _choosing and f.active and f.fed >= f.goal:
		_guide.text = "Goal reached: finish the watch, %s left.\n%s" % [ShellPage.seasons(f.duration - f.elapsed), _guide.text]
	if not _choosing and f.forecast >= 0 and f.outcome < 0:
		_guide.text = _challenge_text(f)
	_guide.tooltip_text = "A season counts when every branch eats at least 90% of its needs. Food is measured before anyone leaves to found a new home."
	_art.update_fire(f, _choosing)
	for row in _rows.get_children():
		_rows.remove_child(row)
		row.queue_free()
	_list.custom_minimum_size.y = clampf(_kin.size() * 36, 36, 109)
	for id in _kin:
		_add_row(id)
	_record.visible = not _choosing
	_step.visible = f.active
	select_branch(selected)
	if split or resolved:
		frame()


func _add_row(id: int) -> void:
	var g := _place(id)
	var b: Dictionary = _kin[id]
	var row := UiTheme.button("", func(): select_branch(id), true)
	row.set_meta("id", id)
	row.custom_minimum_size.y = 32
	row.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var alive := _places.has(id)
	var lit: bool = _fire.active and _fire.bearer == id
	var risk: bool = alive and g.ration_ahead < 0.90
	row.tooltip_text = "%s\n%s" % [_name_and_region(g), "Estimated ration next season" if alive else "No surviving group"]
	var line := HBoxContainer.new()
	line.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(line)
	line.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 6)
	var name_label := Label.new()
	name_label.text = ("Fire   " if lit else "") + _name(g)
	name_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	name_label.clip_text = true
	name_label.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	ShellTheme.set_font_size(name_label, ShellTheme.SMALL)
	name_label.add_theme_color_override("font_color", SUN if lit else UiTheme.TEXT)
	line.add_child(name_label)
	if String(g.get("name", "")) != "":   # two homes in one valley share its name: their own comes first
		var region := Label.new()
		region.text = _short(g.place)
		ShellTheme.set_font_size(region, ShellTheme.MIN_FONT)
		region.add_theme_color_override("font_color", UiTheme.MUTED)
		line.add_child(region)
	var status := "Gone"
	if alive:
		status = "%s   ·   %d%% ration" % [Part2Hud.num(g.population), roundi(g.ration_ahead * 100)]
	if not _choosing and b.carried >= _fire.year:
		status += "   ◆"
	var amount := UiTheme.heading(status, ShellTheme.MIN_FONT)
	amount.add_theme_color_override("font_color", LOSS if risk else COOL)
	line.add_child(amount)
	_rows.add_child(row)


# What a home is called: its own name, or its region's where it has none (a band, a home now gone).
static func _name(g: Dictionary) -> String:
	var own := String(g.get("name", ""))
	return own if own != "" else _short(String(g.get("place", "")))


static func _name_and_region(g: Dictionary) -> String:
	var own := String(g.get("name", ""))
	return "%s, %s" % [own, String(g.place)] if own != "" else Game.sentence(String(g.place))


static func _short(place: String) -> String:
	return Game.sentence(place.rsplit(" of ", true, 1)[-1])


func select_branch(id: int) -> void:
	selected = id
	_revision += 1
	_calendar.hide()
	_art.show()
	_outlook.hide()
	_best = -1
	_trial.disabled = false
	_trial.visible = not _choosing and _fire.get("outcome", -1) >= 0
	if _trial.visible:
		_trial.text = "Third Path   ·   %d fed vs %d predicted   ›" % [_fire.score, _fire.forecast]
		_trial.tooltip_text = "Read the result in the Record."
	_forecast_map = []
	_compare.visible = _fire.active and _fire.wait == 0 and id != _fire.bearer and _places.has(id)
	_map = []
	for row in _rows.get_children():
		var i: int = row.get_meta("id")
		row.set_pressed_no_signal(i == id)
		if i == id:
			_list.ensure_control_visible.call_deferred(row)
		if _choosing and i != id:
			continue
		var g := _place(i)
		_map.append({"id": i, "parent": -1 if _choosing else _kin[i].parent,
			"direction": g.direction, "name": _name(g), "chosen": i == id,
			"lit": _fire.active and i == _fire.bearer, "lost": not _places.has(i),
			"risk": _places.has(i) and g.ration_ahead < 0.9})
	if not _choosing and _fire.get("expected_camp", false) and not _fire.camp and _fire.outcome >= 0:
		_map.append({"id": -4, "parent": -1, "direction": _fire.site, "name": "Unbuilt in those years   ·   " + _short(_fire.place),
			"chosen": false, "lit": false, "lost": false, "risk": false, "future": true})
	_visit.disabled = id < 0
	_visit.tooltip_text = "Select a community above to visit it." if _visit.disabled else "Fly to the selected community."
	_rain_site = _places[id].direction if _places.has(id) else Vector3.ZERO
	_rain_group = id if _places.has(id) else -1
	_rain.text = "Aim rain"
	var need_rain: float = main.tool_cost(0)
	_rain.disabled = not _places.has(id) or main.state.society.mana < need_rain
	_rain.tooltip_text = ("This community is no longer there." if not _places.has(id) else ("Needs at least %s Mana to cast rain." % Part2Hud.mana_price(need_rain) if main.state.society.mana < need_rain else "Preview rain where the selected community lives now."))
	_action.disabled = id < 0
	_action.tooltip_text = "Select a surviving community first." if id < 0 else ""
	if id < 0:
		_report.text = "No community remains."
		_action.text = "Light the flame"
		return
	var g := _place(id)
	var f := _fire
	var desc := "%s   ·   %s" % [_name_and_region(g), Part2Hud.count(g.population, "person", "people")]
	if _choosing:
		desc += "\n%s in store. Next season's ration is an estimate." % Part2Hud.months(g.stores_years)
		_action.text = "Light the flame here"
	else:
		var b: Dictionary = _kin[id]
		var born := "First home" if b.parent < 0 else "From " + _name(_kin[b.parent])
		desc += "\n%s   ·   %s   ·   %d lit" % [born, Part2Hud.count(b.hungry, "hungry season"), b.carried]
		if not f.active:
			_action.text = "Choose the next generation   ›"
		elif not _places.has(id):
			_action.text = "This branch is gone"
			_action.disabled = true
			_action.tooltip_text = "Choose a surviving branch above to pass the flame."
		elif id == f.bearer:
			_action.text = "Holds the flame   ·   20% less food needed"
			_action.disabled = true
			_action.tooltip_text = "Select another branch above to pass the flame to it."
		elif f.wait > 0:
			_action.text = "Can pass in %s" % ShellPage.seasons(f.wait)
			_action.disabled = true
			_action.tooltip_text = "Wait %s before passing the flame again." % ShellPage.seasons(f.wait)
		else:
			var after := mini(100, roundi(g.ration_ahead / f.need * 100))
			_action.text = "Pass the flame   ·   ~%d%% ration" % after
			desc += "\n%s loses the fire for at least 4 seasons." % _name(_place(f.bearer))
	_report.text = desc
	_report.tooltip_text = desc


func map_points() -> Array:
	return _map if is_visible_in_tree() else []


func frame() -> void:
	if _map.is_empty():
		return
	var middle := Vector3.ZERO
	for p in _map:
		middle += p.direction
	middle = middle.normalized()
	main.show_problem(middle)
	if main.region_view.close or (main.locked() and main.sim.knows_place(middle)):
		var radius := 0.0
		for p in _map:
			radius = maxf(radius, middle.angle_to(p.direction))
		main.frame_family(middle, radius)
