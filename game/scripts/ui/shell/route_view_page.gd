# Whole-game UI: a trade route, read from both ends (SimCore.route_story). What
# goes each way and how much is lost, what the way is to each end, and what can
# be done about it, how the way stands and its last load. That load is followed
# by the route follower (Part2Hud._route); this page asks it to and says how it goes.
#   args: a, b (group ids; a is the end the player came from), points (the
#   drawn way, when the map had it)
extends ShellPage

const FLOW_LINES := 3
# Acumen's work on a route: [choice, name, what it does] (sim/society.h Inspire kinds).
const PROJECTS := [[25, "A market truce", "Raids between the two peoples stop for four years"],
	[44, "A keeper of weights", "A common measure: less lost in packing and handling"],
	[49, "Mutual aid at the bridge", "Both ends keep the bridge approaches: less lost overland"],
	[26, "A trade fair", "A gathering where the cargoes meet"]]

var story := {}
var _moving := false     # goods go between them now
var _ride := {}          # the lines about the load being followed, kept as it goes: {title, load, day, bar}


func title() -> String:
	return "%s and %s" % [shell.group_name(int(args["a"])), shell.group_name(int(args["b"]))]


func subtitle() -> String:
	var parts := PackedStringArray()
	for k in [["land_days", "overland"], ["river_days", "by river"], ["sea_days", "by sea"]]:
		var d := float(story.get(k[0], 0.0))
		if d > 0.05:
			parts.append("%s %s" % [TradeView._days(d), k[1]])
	return "Trade route" + (", " + ", ".join(parts) if not parts.is_empty() else "")


func marks() -> Array:
	return [{"group": int(args["a"]), "name": shell.group_name(int(args["a"]))},
		{"group": int(args["b"]), "name": shell.group_name(int(args["b"]))}]


func lit_path() -> PackedVector3Array:
	var points: PackedVector3Array = args.get("points", PackedVector3Array())
	return points if points.size() >= 2 else story.get("path", PackedVector3Array())


func key() -> Array:
	return [society().get("season", 0), main.ui.part2._route.following, main.state.get("paused", false)]


func leave() -> void:
	main.ui.part2._route.stop_follow()


func _end(id: int) -> Dictionary:
	return story["a"] if int(story["a"]["group"]) == id else story["b"]


func build() -> void:
	story = main.sim.route_story(int(args["a"]), int(args["b"]))
	if not story.get("valid", false):
		add_child(para("Nothing is known of this way any more."))
		return
	var near := _end(int(args["a"]))
	var far := _end(int(args["b"]))
	if main.ui.part2._route.following:
		_follow_lines()
	_flows(near, far)
	_side(near)
	_side(far)
	if main.can_shape():
		_actions(near, far)


# The load being followed: what it is, and how far it has come.
func _follow_lines() -> void:
	var box := section("")
	_ride = {"title": ShellTheme.label("", ShellTheme.SECTION, ShellTheme.TEXT, ShellTheme.bold()), "load": para(""), "day": small(""),
		"bar": meter(0.0, ShellTheme.ACCENT)}
	for k in ["title", "load", "bar", "day"]:
		box.add_child(_ride[k])
	_say_ride()


func _say_ride() -> void:
	var w: Dictionary = main.ui.part2._route.words()
	for k in ["title", "load", "day"]:
		if _ride[k].text != w[k]:
			_ride[k].text = w[k]
	(_ride["bar"] as ProgressBar).value = w["share"]


func _process(_delta: float) -> void:
	if not _ride.is_empty() and main.ui.part2._route.following:
		_say_ride()


# How the way stands, and the last load that went along it.
func _standing(box: VBoxContainer) -> void:
	var status := int(story.get("status", 3))
	var words := "%s: %s." % [TradeView.STATUS[status], TradeView.STATUS_WORDS[status]]
	if status == 2:
		words = "Closed since year %d%s." % [Game.part2_year(float(story["closed_years"])),
			": " + String(story["closed_why"]) if String(story["closed_why"]) != "" else ""]
	box.add_child(para(words))
	var last: Dictionary = story.get("load", {})
	if not last.is_empty():
		var lost := roundf(float(last["sent"])) - roundf(float(last["arrived"]))
		box.add_child(small("Last load, year %d: %s %s from %s, %s arrived%s." % [Game.part2_year(float(last["years"])), Part2Hud.num(float(last["sent"])),
			shell.good_name(int(last["good"])), shell.group_name(int(last["from"])), Part2Hud.num(float(last["arrived"])),
			", %s lost" % Part2Hud.num(lost) if lost >= 0.5 else ""]))


# Both ends side by side, and the goods between them.
func _flows(near: Dictionary, far: Dictionary) -> void:
	var box := section("")
	var pair := {}
	for p in shell.trade_of(int(near["group"])):
		if int(p["other"]) == int(far["group"]):
			pair = p
	_moving = not pair.is_empty()
	if not main.ui.part2._route.following:   # the load followed says it already
		_standing(box)
	if not _moving:
		return
	var flows: Array = []
	for f in pair["in"]:
		flows.append([f, false])
	for f in pair["out"]:
		flows.append([f, true])
	flows.sort_custom(func(x, y): return float(x[0]["amount"]) > float(y[0]["amount"]))
	var diagram := RouteDiagram.new()
	diagram.near = String(near["place"])
	diagram.far = String(far["place"])
	for f in flows.slice(0, FLOW_LINES):
		diagram.flows.append({"text": "%s %s a year" % [Part2Hud.num(float(f[0]["amount"])), shell.good_name(int(f[0]["good"]))],
			"lost": 1.0 - float(f[0]["delivered"]), "outward": f[1], "amount": float(f[0]["amount"]),
			"colour": TradeView.GOOD_COLOURS[clampi(int(f[0]["good"]), 0, TradeView.GOOD_COLOURS.size() - 1)]})
	box.add_child(diagram)


# What the way is to one end: their trader's words (or the line that matters), and the figures on demand.
func _side(e: Dictionary) -> void:
	var id := int(e["group"])
	var box := section("For %s" % String(e["place"]))
	var lines: Array = e.get("lines", [])
	if e.has("trader"):
		box.add_child(voice(String(e["trader"]["text"]), String(e["trader"]["speaker"])))
	elif not lines.is_empty():
		box.add_child(para(String(lines[0])))
	var said: Array = e.get("said", [])
	if not lines.is_empty() or not said.is_empty():
		box.add_child(more("side%d" % id, "what it is to %s in figures" % String(e["place"]), func(into: Control):
			for l in lines:
				into.add_child(small(String(l)))
			for v in said:
				var where := "" if bool(v.get("own", true)) else " at " + String(v.get("where", ""))
				into.add_child(voice(String(v["text"]), "%s%s, year %d" % [String(v["speaker"]), where, Game.part2_year(float(v["years"]))]))))


func _actions(near: Dictionary, far: Dictionary) -> void:
	var box := section("What you can do about it")
	# The land the main good comes from first: it is what the whole way rests on.
	var from := int(story.get("from", -1))
	for e in ([far, near] if from == int(far["group"]) else [near, far]):
		var dir: Vector3 = e["direction"]
		var id := int(e["group"])
		box.add_child(choice("Change the land at %s" % String(e["place"]), "What they grow, cut, dig or fish, and so what they can send", "" if main.free_play() else "Mana",
			func(): shell.open("land", {"group": id, "direction": dir}), ShellTheme.MANA))
	var taker := int(story.get("to", -1))
	if taker < 0:
		taker = int(far["group"])
	if not main.managing():
		return
	box.add_child(more("projects", "projects the two can share", func(into: Control):
		var costs: Array = society().get("costs", [])
		for p in PROJECTS:
			var plan: Dictionary = main.sim.get_acumen_project(taker, int(p[0]))
			var can: bool = plan.get("available", false)
			var b := choice(p[1], p[2] if can else "%s. %s" % [p[2], String(plan.get("text", ""))],
				"%d Acumen" % int(costs[p[0]]) if int(p[0]) < costs.size() and not main.free_play() else "", func(): main.ui.part2.open_acumen_at(taker, int(p[0])), ShellTheme.ACUMEN)
			b.disabled = not can
			if not can:
				b.tooltip_text = String(plan.get("text", "Requirements not yet met."))
			into.add_child(b)))


func footer() -> Array[Control]:
	var out: Array[Control] = []
	if not story.get("valid", false):
		return out
	var follower = main.ui.part2._route
	if follower.following:
		return [ShellTheme.button("Stop following", _stop, "PrimaryButton")]
	if story.has("load"):
		if main.state.get("paused", false) and int(story["status"]) in [0, 1]:
			var on := ShellTheme.button("Run time and follow", _follow.bind(true))
			on.tooltip_text = "Lets time run and goes with the next load there is"
			out.append(on)
		var again := ShellTheme.button("Replay the last load", _follow.bind(false), "PrimaryButton")
		again.tooltip_text = "Goes with the load of year %d again, from where it set out to where it came in" % Game.part2_year(float(story["load"]["years"]))
		out.append(again)
		return out
	for id in [int(args["a"]), int(args["b"])]:
		out.append(ShellTheme.button("Visit %s" % shell.group_name(id), func(): shell.open_place(id, true, true)))
	return out


func _stop() -> void:
	main.ui.part2._route.stop_follow()
	shell.refresh_page()


func _follow(next: bool) -> void:
	shell.keep_view()
	main.ui.part2._route.start(int(args["a"]), int(args["b"]), next)
	shell.refresh_page()


# Two places and the goods that go between them, each an arrow the way it
# travels, thicker for more, with what is lost on the way under it.
class RouteDiagram extends Control:
	var near := ""
	var far := ""
	var flows: Array = []   # {text, lost, outward, amount, colour}
	const HEAD := 30.0
	const ROW := 50.0

	func _init() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE
		size_flags_horizontal = Control.SIZE_EXPAND_FILL

	func _get_minimum_size() -> Vector2:
		return Vector2(260, HEAD + ROW * flows.size())

	func _ready() -> void:
		update_minimum_size()
		var words := PackedStringArray()
		for f in flows:
			words.append("%s from %s to %s, %d%% lost on the way" % [f["text"], near if f["outward"] else far, far if f["outward"] else near,
				int(round(float(f["lost"]) * 100.0))])
		accessibility_name = ". ".join(words)

	func _draw() -> void:
		var bold := ShellTheme.heading_font()
		var face := ShellTheme.medium()
		var plain := ShellTheme.regular()
		draw_string(bold, Vector2(0, 18), near, HORIZONTAL_ALIGNMENT_LEFT, size.x * 0.5, ShellTheme.BODY, ShellTheme.GOLD_SOFT)
		draw_string(bold, Vector2(size.x * 0.5, 18), far, HORIZONTAL_ALIGNMENT_RIGHT, size.x * 0.5, ShellTheme.BODY, ShellTheme.GOLD_SOFT)
		var most := 1.0
		for f in flows:
			most = maxf(most, float(f["amount"]))
		for i in flows.size():
			var f: Dictionary = flows[i]
			var y := HEAD + ROW * i + 24.0
			var thick := lerpf(2.0, 7.0, sqrt(clampf(float(f["amount"]) / most, 0.0, 1.0)))
			var colour: Color = f["colour"]
			var a := Vector2(4, y)
			var b := Vector2(size.x - 4, y)
			if not f["outward"]:
				var t := a
				a = b
				b = t
			var along := (b - a).normalized()
			draw_line(a, b - along * 9.0, colour, thick, true)
			var wide := maxf(6.0, thick)
			draw_colored_polygon(PackedVector2Array([b, b - along * 12.0 + Vector2(0, wide), b - along * 12.0 - Vector2(0, wide)]), colour)
			draw_string(face, Vector2(0, y - 8.0), f["text"], HORIZONTAL_ALIGNMENT_CENTER, size.x, ShellTheme.BODY, ShellTheme.TEXT)
			var lost := int(round(float(f["lost"]) * 100.0))
			if lost >= 3:
				draw_string(plain, Vector2(0, y + 18.0), "%d%% lost on the way" % lost, HORIZONTAL_ALIGNMENT_CENTER, size.x, ShellTheme.SMALL,
					ShellTheme.LOSS if lost >= 25 else ShellTheme.MUTED)
