# Whole-game UI: a kind of animal, and what people make of it. Where the player came from, it is
# called what the people there call it; "Go and see them" takes the view to the nearest herd.
#   args: species (its place in the core's table; -1: all the planet's animals), and, where the
#   player came from: people (id, or -1), group (id of a place that keeps them, or -1), near (direction)
extends ShellPage

var _a := {}
var _word := ""


func title() -> String:
	if int(args["species"]) < 0:
		return "The animals"
	return sentence(_word if _word != "" else String(_a.get("plural", "Animals")))


func subtitle() -> String:
	if int(args["species"]) < 0:
		return "What lives on this planet beside its people"
	return sentence(String(_a["plural"])) if _word != "" else ""


func key() -> Array:
	return [int(society().get("year", 0)) / 5 if int(args["species"]) < 0 else society().get("season", 0)]


func build() -> void:
	if int(args["species"]) < 0:
		_all()
		return
	var i := int(args["species"])
	_a = main.sim.wildlife_info(i)
	_word = ""
	if int(args.get("people", -1)) >= 0:
		for l in main.sim.wildlife_lore(int(args["people"])):
			if int(l["index"]) == i and l["named"]:
				_word = String(l["word"])
	_themselves()
	_kept()
	_peoples()


func _themselves() -> void:
	var box := section("")
	box.add_child(para(sentence(String(_a["about"])) + "."))
	var n := float(_a.get("total", 0.0))
	if n >= 1.0:
		box.add_child(fact("In the wild", "about " + round_number(n)))
	elif float(_a.get("lost", -INF)) > -1e8:
		var year := float(_a["lost"])
		box.add_child(para("There are none left in the wild. %s" % ("The last were seen in year %d." % Game.part2_year(year) if year >= 0.0 else "They died out before there were people."), ShellTheme.LOSS))
		box.add_child(small(String(_a["lost_why"])))
	else:
		box.add_child(small("None live wild on this planet."))
	if int(args.get("group", -1)) < 0 and String(_a["life"]) != "":
		box.add_child(small(String(_a["life"])))


# The lines people have bred of them, apart from the wild ones.
func _kept() -> void:
	var lines: Array = _a.get("lines", [])
	if lines.is_empty():
		if _a["can_be_kept"] and float(_a.get("total", 0.0)) >= 1.0:
			section("In people's care").add_child(small("No one has bred them. Where they live beside settled people for generations, someone may."))
		elif not _a["can_be_kept"]:
			section("In people's care").add_child(small("One may be tamed now and then, but they do not breed in people's care." if _a["tameable"] else "They do not bear being kept."))
		return
	var box := section("In people's care")
	box.add_child(small("Kept for %s." % _and(_a["gives"])))
	var now: Array = lines.filter(func(l): return float(l["ended"]) < 0.0)
	var gone: Array = lines.filter(func(l): return float(l["ended"]) >= 0.0)
	now.sort_custom(func(a, b): return int(a["places"]) > int(b["places"]))
	for l in now.slice(0, 4):
		box.add_child(_line(l))
	if now.size() > 4 or not gone.is_empty():
		box.add_child(more("lines", "other lines, and those no one keeps now", func(into: Control):
			for l in now.slice(4, 24) + gone.slice(0, 12):
				into.add_child(_line(l))))


func _line(l: Dictionary) -> Control:
	var of := Part2Hud.people_name(main.ui.part2.find_people(int(l["people"]))) if not main.ui.part2.find_people(int(l["people"])).is_empty() else "a people now gone"
	var from := "from the wild" if String(l["parent"]) == "" else "from the " + String(l["parent"])
	var words := "Bred by %s %s, since year %d" % ["the " + of.substr(4) if of.begins_with("The ") else of, from, Game.part2_year(float(l["since"]))]
	if float(l["ended"]) >= 0.0:
		words += ". No one has kept them since year %d" % Game.part2_year(float(l["ended"]))
	var places := int(l["places"])
	var at := int(l["group"])
	return choice(sentence(String(l["name"])), words, Part2Hud.count(places, "place") if places > 0 else "",
		func(): if not main.sim.get_group(at).is_empty(): shell.open_place(at, true))


func _peoples() -> void:
	var rows := []
	for p in society().get("peoples", []):
		if int(p.get("groups", 0)) <= 0:
			continue
		for l in main.sim.wildlife_lore(int(p["id"])):
			if int(l["index"]) == int(args["species"]) and l["named"]:
				rows.append([p, l])
	if rows.is_empty():
		return
	rows.sort_custom(func(a, b): return float(a[0]["population"]) > float(b[0]["population"]))
	var box := section("What people call them")
	for r in rows.slice(0, 5):
		box.add_child(_said(r[0], r[1]))
	if rows.size() > 5:
		box.add_child(more("words", "%d more" % (rows.size() - 5), func(into: Control):
			for r in rows.slice(5, 40):
				into.add_child(_said(r[0], r[1]))))


func _said(p: Dictionary, l: Dictionary) -> Control:
	var id := int(p["id"])
	return choice(sentence(String(l["word"])), "%s: %s" % [Part2Hud.people_name(p), standing(l)], "", func(): shell.open_people(id))


static func _and(words: PackedStringArray) -> String:
	return ", ".join(words) if words.size() < 2 else "%s and %s" % [", ".join(words.slice(0, -1)), words[-1]]


# How a people stands with a kind of animal, in a few words.
static func standing(l: Dictionary) -> String:
	if l["gone"]:
		return "none left in their land, only the word"
	return String(l["regard_words"])


# "38,214" is more than anyone counts: 38,000.
static func round_number(n: float) -> String:
	var step := pow(10.0, maxf(0.0, floorf(log(maxf(n, 1.0)) / log(10.0)) - 1.0))
	n = roundf(n / step) * step
	return "%s million" % String.num(n / 1e6, 1 if n < 1e7 else 0).trim_suffix(".0") if n >= 1e6 else Part2Hud.num(n)


func footer() -> Array[Control]:
	if int(args["species"]) < 0 or (float(_a.get("total", 0.0)) < 1.0 and int(args.get("group", -1)) < 0):
		return []
	return [ShellTheme.button("Go and see them", func():
		if not main.travel.to_animals(int(args["species"]), args.get("near", main.rig.target), int(args.get("group", -1)), title()):
			main.ui.flash("None live in the lands anyone knows."))]


# Every kind the planet has, the land's first.
func _all() -> void:
	var by := {"On the land": [], "By rivers and lakes": [], "In the sea and on its shores": [], "Gone": []}
	for i in main.sim.wildlife_kinds():
		var a: Dictionary = main.sim.wildlife_info(i)
		if float(a.get("total", 0.0)) >= 1.0:
			by[by.keys()[int(a["medium"])]].append(a)
		elif float(a.get("lost", -INF)) > -1e8:
			by["Gone"].append(a)
	for heading: String in by:
		if by[heading].is_empty():
			continue
		var box := section(heading)
		for a in by[heading]:
			var i := int(a["index"])
			box.add_child(choice(sentence(String(a["plural"])), sentence(String(a["about"])), round_number(float(a["total"])) if heading != "Gone" else "",
				func(): shell.open("animal", {"species": i, "people": -1, "group": -1})))
