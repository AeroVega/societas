# Sandbox and Chronicles: the generation's jump (sim/play.h). What earns it,
# the interventions the game is following, the jump itself, and afterwards
# what changed, with places to visit. The simulation decides all of it; this
# page reads `society.jump` and `society.watches` and sends the one command.
extends VBoxContainer

var main: Node
var _mode: Label
var _status: Label
var _take: Button
var _stop: Button
var _progress: ProgressBar
var _watch_box: VBoxContainer
var _report_head: Label
var _report_box: VBoxContainer
var _key := []


func setup(main_node: Node) -> void:
	main = main_node
	add_theme_constant_override("separation", 6)
	_mode = UiTheme.note("")
	add_child(_mode)
	_status = Label.new()
	_status.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_status.custom_minimum_size.x = 300
	add_child(_status)
	_progress = ProgressBar.new()
	_progress.show_percentage = false
	_progress.custom_minimum_size = Vector2(0, 8)
	add_child(_progress)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	add_child(row)
	_take = UiTheme.button("Let a generation pass", func(): main.take_generation_jump())
	_take.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(_take)
	_stop = UiTheme.button("Stop here", func(): main.stop_generation_jump())
	row.add_child(_stop)
	add_child(UiTheme.heading("Followed"))
	_watch_box = VBoxContainer.new()
	_watch_box.add_theme_constant_override("separation", 4)
	add_child(_watch_box)
	_report_head = UiTheme.heading("What changed")
	add_child(_report_head)
	_report_box = VBoxContainer.new()
	_report_box.add_theme_constant_override("separation", 6)
	add_child(_report_box)


func refresh(so: Dictionary, force := false) -> void:
	var j: Dictionary = so.get("jump", {})
	var rules: Dictionary = so.get("rules", {})
	var key := [so.get("season", 0), j.get("running", false), j.get("ready", false), j.get("jumps", 0),
		so.get("watches", []).size(), int(so.get("mode", 0))]
	if key == _key and not force and not j.get("running", false):
		return
	_key = key
	var years := float(j.get("years", 30.0))
	var mode := int(so.get("mode", 0))
	if mode == 2:
		_mode.text = "Chronicles: a jump of %d years is earned by an intervention that holds for two years. You choose when to take it; time then runs on at ordinary speed." % int(years)
	elif mode == 1:
		_mode.text = "Sandbox: let %d years pass whenever you like. Nothing is earned or spent." % int(years)
	else:
		_mode.text = "This game keeps its old rules: a generation can pass whenever you like. Choose Sandbox or Chronicles to play by theirs."
	var running: bool = j.get("running", false)
	_progress.visible = running
	_stop.visible = running
	_take.visible = not running
	if running:
		var from := float(j.get("from", 0.0))
		var to := float(j.get("to", from + years))
		var now := float(main.state.get("era_years", from))
		_progress.max_value = maxf(0.001, to - from)
		_progress.value = clampf(now - from, 0.0, to - from)
		_status.text = "A generation passes: year %d of %d. The world runs as it always does, a year at a time; nothing is skipped." % [
			int(now - from) + 1, int(to - from)]
	else:
		_take.disabled = not j.get("can", false)
		var q := String(j.get("qualification", ""))
		var why := String(j.get("why", ""))
		if j.get("can", false):
			_status.text = ("Ready: an intervention held. " if rules.get("earned_jump", false) else "") + \
				"Let %d years pass when you choose. Afterwards time stops so you can look at what changed." % int(years)
			_take.text = "Let %d years pass" % int(years)
		else:
			_status.text = q if q != "" else why
			_take.text = "Let a generation pass"
	_fill_watches(so)
	_fill_report(j)


func _fill_watches(so: Dictionary) -> void:
	for c in _watch_box.get_children():
		c.queue_free()
	var watches: Array = so.get("watches", [])
	if watches.is_empty():
		_watch_box.add_child(UiTheme.note("Nothing yet. Rain, a river moved, a forest planted, a Great Person, a project: whatever you do at a place is followed here until it shows whether it made the difference it was for."))
		return
	for i in range(watches.size() - 1, maxi(-1, watches.size() - 7), -1):
		var w: Dictionary = watches[i]
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 6)
		var state := int(w.get("state", 0))
		var text := Label.new()
		text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		text.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		text.custom_minimum_size.x = 220
		var words := String(w.get("what", ""))
		if state == 0:
			var left := int(w.get("seasons_left", 0))
			text.text = "%s\n%s\n%d %s to go" % [words, String(w.get("question", "")), left, "season" if left == 1 else "seasons"]
		else:
			text.text = "%s\n%s" % [words, String(w.get("outcome", ""))]
			text.add_theme_color_override("font_color", Color(0.62, 0.90, 0.70) if state == 1 else UiTheme.WARN)
		text.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE - 2)
		row.add_child(text)
		var at: Vector3 = w.get("direction", Vector3.ZERO)
		if at != Vector3.ZERO:
			row.add_child(UiTheme.button("Visit", func(): main.show_problem(at)))
		_watch_box.add_child(row)


func _fill_report(j: Dictionary) -> void:
	for c in _report_box.get_children():
		c.queue_free()
	var report: Array = j.get("report", [])
	var from := float(j.get("report_from", -1.0))
	_report_head.visible = from >= 0.0
	if from < 0.0:
		return
	var span := float(j.get("report_years", from)) - from
	_report_head.text = "What changed in %d years  ·  year %d to %d" % [int(round(span)), Game.part2_year(from), Game.part2_year(float(j.get("report_years", from)))]
	var before := float(j.get("people_before", 0.0))
	var after := float(j.get("people_after", 0.0))
	_report_box.add_child(UiTheme.note("%s people then, %s now." % [Part2Hud.num(before), Part2Hud.num(after)]))
	if report.is_empty():
		_report_box.add_child(UiTheme.note("Little that the record can point to changed. The world went on much as it was."))
		return
	for c in report:
		var box := VBoxContainer.new()
		box.add_theme_constant_override("separation", 2)
		var head := HBoxContainer.new()
		var title := Label.new()
		title.text = String(c.get("title", ""))
		title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		title.add_theme_color_override("font_color", UiTheme.ACCENT if c.get("hopeful", true) else UiTheme.WARN)
		head.add_child(title)
		var at: Vector3 = c.get("direction", Vector3.ZERO)
		if c.get("has_place", false) and at != Vector3.ZERO:
			head.add_child(UiTheme.button("Visit", func(): main.show_problem(at)))
		box.add_child(head)
		box.add_child(UiTheme.note(String(c.get("text", ""))))
		var voice := String(c.get("voice", ""))
		if voice != "":
			var v := UiTheme.note("\"%s\"  %s" % [voice, String(c.get("speaker", ""))])
			v.add_theme_color_override("font_color", UiTheme.VALUE)
			box.add_child(v)
		_report_box.add_child(box)
