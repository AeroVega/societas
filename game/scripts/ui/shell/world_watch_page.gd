# Simulation First: the world as something to watch. What shaped it and why, places worth going to and what
# makes each one so, its peoples, and the ways into its history. Nothing here asks for anything to be done.
# (world_page.gd is this page under the management layer.)
extends ShellPage

const Watching := preload("res://scripts/ui/watching.gd")
const POINTS := 5
const PLACES := 6
const PEOPLES := 5
const YEARS_A_LOOK := 5.0     # while time runs the lists stand this long, so that they can be read and pressed


func title() -> String:
	return "The world"


func subtitle() -> String:
	var alive := _peoples().size()
	return "%s people · %s · year %d" % [Part2Hud.num(float(society().get("population", 0.0))), "one people" if alive == 1 else "%d peoples" % alive,
		Game.part2_year(float(main.state.get("era_years", 0.0)))]


func key() -> Array:
	var years := float(main.state.get("era_years", 0.0))
	var paused: bool = main.state.get("paused", false)
	return [int(years / YEARS_A_LOOK), int(society().get("season", 0)) if paused else -1, main.can_shape(), main.experimenting,
		_peoples().size(), bool(society().get("flame", {}).get("active", false))]


func live() -> void:
	if shell._subtitle != null:
		shell._subtitle.text = subtitle()


func _peoples() -> Array:
	var out: Array = society().get("peoples", []).filter(func(p): return int(p.get("groups", 0)) > 0)
	out.sort_custom(func(a, b): return float(a["population"]) > float(b["population"]))
	return out


func build() -> void:
	_left_over()
	_shaped()
	_worth_seeing()
	_the_peoples()
	if main.sandbox_world():
		_change()
	_deeper()
	if main.observing():
		_experiments()


# A Flame still carried in a save from before: until it is over no years can be let pass, so it is never out of reach.
func _left_over() -> void:
	if not society().get("flame", {}).get("active", false):
		return
	section("Still under way in this save").add_child(focus_choice("Carry the flame", "%s. No years can be let pass until it is over" % main.ui.part2.flame_line(society()),
		"", func(): main.ui.part2.toggle_flame()))


# What happened, where and why: the record's weightiest entries. Going to one tells its story at the place itself.
func _shaped() -> void:
	var record: Array = main.sim.get_record()
	var box := section("What shaped this world")
	var points := Watching.turning_points(record, float(main.state.get("era_years", 0.0)), POINTS)
	if points.is_empty():
		box.add_child(small("Nothing yet that anyone will remember. Let some years pass."))
	for e in points:
		var why := Watching.cause_of(e)
		box.add_child(link_row(Watching.title_of(e), _first_sentence(why if why != "" else String(e["text"])),
			"Year %d" % Game.part2_year(float(e["years"])), _go_to.bind(e)))
	box.add_child(link_row("The whole record", "Everything that happened, and what each thing grew from", "", main.toggle_history))


func _go_to(e: Dictionary) -> void:
	if not e.get("has_place", false):
		main.show_record_chain(int(e["id"]))
		return
	var g: Dictionary = main.travel.town_at((e["direction"] as Vector3).normalized())
	var why := Watching.cause_of(e)
	shell.visit_change({"group": int(g.get("id", -1)), "direction": e["direction"], "title": Watching.title_of(e),
		"text": "Year %d. %s%s" % [Game.part2_year(float(e["years"])), String(e["text"]), "" if why == "" else "\nWhy: " + why]})


static func _first_sentence(text: String) -> String:
	var end := text.find(". ")
	return text if end < 0 else text.left(end + 1)


# Each place once, with the one thing that sets it apart.
func _worth_seeing() -> void:
	var groups: Array = main.groups()
	if groups.is_empty():
		return
	var home: Vector3 = main.state.get("species", {}).get("direction", Vector3.ZERO)
	var largest: Dictionary = groups[0]
	var newest: Dictionary = groups[0]
	var farthest: Dictionary = groups[0]
	var busiest := {}
	var partners := 1
	var hungry := {}
	for g in groups:
		if float(g["population"]) > float(largest["population"]):
			largest = g
		if float(g["founded_years"]) > float(newest["founded_years"]):
			newest = g
		if (g["direction"] as Vector3).dot(home) < (farthest["direction"] as Vector3).dot(home):
			farthest = g
		var n: int = shell.trade_of(int(g["id"])).size()
		if n > partners:
			partners = n
			busiest = g
		if int(g.get("trouble_stage", 0)) == 2 and (hungry.is_empty() or float(g["population"]) > float(hungry["population"])):
			hungry = g
	var box := section("Places to visit")
	var seen := {}
	var add := func(g: Dictionary, why: String, end := "") -> void:
		if g.is_empty() or seen.has(int(g["id"])) or seen.size() >= PLACES:
			return
		var id := int(g["id"])
		seen[id] = true
		box.add_child(link_row(GameShell.name_of(g), why, end, func(): shell.open_place(id, true)))
	add.call(largest, "The largest place there is", "%s people" % Part2Hud.short_number(float(largest["population"])))
	if partners > 1:
		add.call(busiest, "Where the most trade meets", "%d partners" % partners)
	if not hungry.is_empty():
		add.call(hungry, _why_hungry(hungry), "Hungry")
	if groups.size() > 1:
		if float(newest["founded_years"]) > 0.0:
			add.call(newest, "The newest place", "Year %d" % Game.part2_year(float(newest["founded_years"])))
		if home != Vector3.ZERO:
			add.call(farthest, "Farthest from where the first of them lived", "%s km" % Part2Hud.num(acos(clampf((farthest["direction"] as Vector3).dot(home), -1.0, 1.0))
				* float(main.state.get("params", {}).get("radius_km", 6371.0))))
	for m: Dictionary in main.wonders.maps:   # a legendary country, once someone knows of it
		if seen.size() < PLACES and main.sim.knows_place(m["heart"]):
			var heart: Vector3 = m["heart"]
			var called := sentence(String(m["name"]))
			box.add_child(link_row(called, "Country like no other on this planet", "", func(): main.travel.to_land(heart, called)))
			break


func _why_hungry(g: Dictionary) -> String:
	for p in society().get("problems", []):
		if int(p["id"]) == int(g.get("problem", -1)) and String(p.get("cause", "")) != "":
			return _first_sentence(sentence(String(p["cause"])))
	return "Going hungry now"


func _the_peoples() -> void:
	var list := _peoples()
	if list.is_empty():
		section("The peoples").add_child(para("No one is left."))
		return
	var box := section("Its peoples" if list.size() > 1 else "Its people")
	for p in list.slice(0, PEOPLES):
		box.add_child(_people(p))
	if list.size() > PEOPLES:
		box.add_child(more("peoples", "%d more" % (list.size() - PEOPLES), func(into: Control):
			for p in list.slice(PEOPLES):
				into.add_child(_people(p))))


func _people(p: Dictionary) -> Control:
	var id := int(p["id"])
	var n := int(p["groups"])
	var b := link_row(Part2Hud.people_name(p), "%s in %d %s" % [Part2Hud.WAY_WORDS[clampi(int(p["way"]), 0, 4)], n, "place" if n == 1 else "places"],
		Part2Hud.short_number(float(p["population"])), func(): shell.open_people(id), ShellTheme.TEXT)
	var row: Control = b.get_child(0)
	var sw := ColorRect.new()   # their colour on the map
	sw.color = SocietyView.people_colour(id)
	sw.custom_minimum_size = Vector2(5, 0)
	sw.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(sw)
	row.move_child(sw, 0)
	return b


# Apart from watching, and last: the tools that change the world, until it is decided how they belong.
func _experiments() -> void:
	if not main.experimenting:
		var shut := section("Experiments")
		shut.add_child(small("Tools that change rain, rivers, land and what it holds. They are not part of watching, and how they belong is undecided."))
		shut.add_child(link_row("Open the experimental tools", "Free. What you do becomes part of this world's history", "", _experiment.bind(true)))
		return
	var box := _change("Experiments")
	box.add_child(small("Open. What you have changed stays changed, and is written in the record."))
	box.add_child(link_row("Put the tools away", "Back to watching only", "", _experiment.bind(false)))


func _experiment(on: bool) -> void:
	main.set_experimenting(on)


# Conditions can be changed, and what follows watched: a Sandbox world, or an open experiment.
func _change(heading := "Change its conditions") -> VBoxContainer:
	var box := section(heading)
	box.add_child(link_row("Weather, water and land", "Rain or drought, a river moved, ranges raised", "", func(): shell.show_powers(true)))
	box.add_child(link_row("What the land holds", "Forest, ore, fish, wild kinds and village stores", "",
		func(): shell.open("land", {"group": -1, "direction": main.rig.target})))
	return box


func _deeper() -> void:
	var part2: Part2Hud = main.ui.part2
	var box := section("Look deeper")
	var j: Dictionary = society().get("jump", {})
	if float(j.get("report_from", -1.0)) >= 0.0:
		box.add_child(link_row("The last years let pass", "What changed from year %d to %d" % [Game.part2_year(float(j["report_from"])), Game.part2_year(float(j["report_years"]))], "",
			func(): shell.open("report", {})))
	box.add_child(link_row("What people say", "Voices, place by place", "", main.toggle_chronicles))
	box.add_child(link_row("Charts", "People, food, trade and knowledge over the years", "", part2.toggle_trends))
	box.add_child(link_row("The ledger", "Every people, settlement and route in figures", "", main.toggle_ledger))
	if main.sim.wildlife_kinds() > 0 and main.sim.wildlife_info(0).has("total"):
		box.add_child(link_row("The animals", "What lives on this planet beside its people", "", func(): shell.open("animal", {"species": -1})))
