# Sandbox and Chronicles: a trade route between two villages, from both ends
# (SimCore.route_story, read from their ledgers). Follow its cargo along the
# way it travels, see what it is to each end and what they said, and what can
# be done there: Acumen for what people do together, Mana for the land.
extends VBoxContainer

const MARKET_TRUCE := 25
const TRADE_FAIR := 26
const KEEPER_OF_WEIGHTS := 44
const MUTUAL_AID := 49

var main: Node
var story := {}
var following := false
var _points := PackedVector3Array()   # the drawn route's own points, when the pin had them
var _title: Label
var _way: Label
var _follow: Button
var _ends: VBoxContainer
var _choices: VBoxContainer
var _follow_i := 0
var _follow_next_ms := 0


func setup(main_node: Node) -> void:
	main = main_node
	add_theme_constant_override("separation", 6)
	_title = UiTheme.heading("")
	add_child(_title)
	_way = UiTheme.note("")
	add_child(_way)
	_follow = UiTheme.button("Follow the cargo", toggle_follow)
	add_child(_follow)
	_ends = VBoxContainer.new()
	_ends.add_theme_constant_override("separation", 8)
	add_child(_ends)
	add_child(UiTheme.heading("What you can do", UiTheme.FONT_SIZE))
	_choices = VBoxContainer.new()
	_choices.add_theme_constant_override("separation", 4)
	add_child(_choices)


func open(a: int, b: int, points: PackedVector3Array) -> bool:
	story = main.sim.route_story(a, b)
	if not story.get("valid", false):
		return false
	_points = points if points.size() >= 2 else story.get("path", PackedVector3Array())
	stop_follow()
	_fill()
	return true


func _fill() -> void:
	_title.text = String(story.get("title", ""))
	var parts := PackedStringArray()
	for k in [["land_days", "overland"], ["river_days", "by river"], ["sea_days", "by sea"]]:
		var d := float(story.get(k[0], 0.0))
		if d > 0.05:
			parts.append("%s %s" % [_days(d), k[1]])
	var cargo := String(story.get("cargo", ""))
	var way := ", ".join(parts)
	if cargo != "":
		way = "%s: %s a year arrive%s. %s" % [EonFilm._sentence(cargo), Part2Hud.num(float(story.get("amount", 0.0))),
			"" if float(story.get("delivered", 1.0)) > 0.97 else " (%d%% of what is sent)" % int(round(float(story.get("delivered", 1.0)) * 100.0)), way]
		var last := float(story.get("cargo_years", -1.0))
		if last >= 0.0:
			way += "\nThe last load came in year %d." % Game.part2_year(last)
	else:
		way = "No goods move between them now. " + way
	_way.text = way
	_follow.disabled = _points.size() < 2
	for c in _ends.get_children():
		c.queue_free()
	for side in ["a", "b"]:
		_ends.add_child(_end_box(story[side]))
	for c in _choices.get_children():
		c.queue_free()
	var to := int(story.get("to", -1))
	var from := int(story.get("from", -1))
	var taker: Dictionary = story["b"] if int(story["b"]["group"]) == to else story["a"]
	var giver: Dictionary = story["a"] if taker == story["b"] else story["b"]
	if to < 0:
		taker = story["b"]
		giver = story["a"]
	var free: bool = main.free_play()
	var so: Dictionary = main.state.get("society", {})
	for p in [[MARKET_TRUCE, "A market truce", "pause raids between the two peoples for four years"],
			[KEEPER_OF_WEIGHTS, "A keeper of weights", "a common measure: less lost in packing and handling"],
			[MUTUAL_AID, "Mutual aid at the bridge", "both ends keep the bridge approaches; less lost overland"],
			[TRADE_FAIR, "A trade fair", "a gathering where the cargoes meet"]]:
		var plan: Dictionary = main.sim.get_acumen_project(int(taker["group"]), int(p[0]))
		var cost := int(so.get("costs", [])[p[0]]) if p[0] < so.get("costs", []).size() else 0
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 6)
		var l := UiTheme.note("%s: %s." % [p[1], p[2]] + ("" if plan.get("available", false) else " " + String(plan.get("text", ""))))
		l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		l.custom_minimum_size.x = 220
		row.add_child(l)
		var b := UiTheme.button("free" if free else "%d Acumen" % cost, func(): main.ui.part2.open_acumen_at(int(taker["group"]), int(p[0])))
		b.disabled = not plan.get("available", false)
		row.add_child(b)
		_choices.add_child(row)
	for end in [giver, taker]:
		var row := HBoxContainer.new()
		var l := UiTheme.note("The land at %s: a forest, a bed of ore, salt, fish (%s)." % [String(end["place"]), "free" if free else "Mana"])
		l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		l.custom_minimum_size.x = 220
		row.add_child(l)
		var dir: Vector3 = end["direction"]
		row.add_child(UiTheme.button("Resources", func(): main.ui.part2.open_resources(dir)))
		_choices.add_child(row)
	if from < 0:
		_choices.add_child(UiTheme.note("What the route carries, and whether it opens again, is up to them."))


func _end_box(e: Dictionary) -> Control:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 2)
	var head := HBoxContainer.new()
	var t := Label.new()
	t.text = "%s  ·  %s people" % [String(e["place"]), Part2Hud.num(float(e["people"]))]
	t.add_theme_color_override("font_color", UiTheme.ACCENT)
	t.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(t)
	var dir: Vector3 = e["direction"]
	head.add_child(UiTheme.button("Visit", func(): main.show_problem(dir)))
	box.add_child(head)
	for line in e.get("lines", []):
		box.add_child(UiTheme.note(String(line)))
	if e.has("trader"):
		var trader: Dictionary = e["trader"]
		var said_now: Label = UiTheme.note("\"%s\"  %s, of this way now" % [String(trader["text"]), String(trader["speaker"])])
		said_now.add_theme_color_override("font_color", UiTheme.ACCENT)
		box.add_child(said_now)
	var said: Array = e.get("said", [])
	if not said.is_empty() and not bool(said[0].get("own", true)):
		box.add_child(UiTheme.note("No one here has spoken of late. Their own people nearby:"))
	for v in said:
		var who := String(v["speaker"]) + ("" if bool(v.get("own", true)) else " at " + String(v.get("where", "")))
		var l := UiTheme.note("\"%s\"  %s, year %d" % [String(v["text"]), who, Game.part2_year(float(v["years"]))])
		l.add_theme_color_override("font_color", UiTheme.VALUE)
		box.add_child(l)
	if said.is_empty():
		box.add_child(UiTheme.note("No one here, or of their people nearby, has spoken of late."))
	return box


func toggle_follow() -> void:
	if following:
		stop_follow()
		return
	if _points.size() < 2:
		return
	following = true
	_follow.text = "Stop following"
	_follow_i = 0
	_follow_next_ms = 0
	main.society_view.set_focus({"path": _points, "colour": Color(1.0, 0.86, 0.55, 0.95), "width_km": 2.4})


func stop_follow() -> void:
	following = false
	if _follow:
		_follow.text = "Follow the cargo"


# The camera goes along the way the goods travel, a stretch at a time, and
# rests over the far end.
func step_follow() -> void:
	if not following or _points.size() < 2:
		return
	var now := Time.get_ticks_msec()
	if now < _follow_next_ms or (main.rig and main.rig.flying()):
		return
	var stops := clampi(int(_points.size() / 6), 3, 10)
	if _follow_i > stops:
		stop_follow()
		var end: Dictionary = story["b"] if int(story.get("to", int(story["b"]["group"]))) == int(story["b"]["group"]) else story["a"]
		main.ui.flash("At %s: %s" % [String(end["place"]), ". ".join(end.get("lines", []))])
		return
	# The pin's points run from one end to the other; follow them from the goods' source.
	var forward: bool = int(story.get("from", int(story["a"]["group"]))) == int(story["a"]["group"])
	var t := float(_follow_i) / float(stops)
	var i := clampi(int(round(t * (_points.size() - 1))), 0, _points.size() - 1)
	if not forward:
		i = _points.size() - 1 - i
	main.rig.fly_to(_points[i].normalized(), clampf(main.rig._target_dist, 0.012, 0.03), 1.1)
	main.society_view.set_focus({"path": _points, "colour": Color(1.0, 0.86, 0.55, 0.95), "width_km": 2.4})
	_follow_i += 1
	_follow_next_ms = now + 1200


static func _days(d: float) -> String:
	var n := maxi(1, int(round(d)))
	return "%d %s" % [n, "day" if n == 1 else "days"]
