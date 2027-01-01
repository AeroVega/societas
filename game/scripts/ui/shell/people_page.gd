# Whole-game UI: a people. How they live and eat, how they decide, what they
# know and believe, and how they stand with each neighbour.
#   args: people
extends ShellPage

const AnimalPage := preload("res://scripts/ui/shell/animal_page.gd")
const HUNGRY := 0.6
const MET := 0.95

var _p := {}
var _cu := {}


func title() -> String:
	return Part2Hud.people_name(_p) if not _p.is_empty() else "A people now gone"


func subtitle() -> String:
	if _p.is_empty():
		return ""
	var n := int(_p["groups"])
	return "%s people in %d %s" % [Part2Hud.num(float(_p["population"])), n, "place" if n == 1 else "places"]


func key() -> Array:
	return [society().get("season", 0), main.ui.part2.find_people(int(args["people"])).get("name", ""), main.follows(0, int(args["people"]))]


func build() -> void:
	_p = main.ui.part2.find_people(int(args["people"]))
	if _p.is_empty() or int(_p.get("groups", 0)) <= 0:
		_p = {}
		add_child(para("No one of them is left."))
		return
	_cu = main.sim.get_culture(int(_p["id"]))
	_living()
	_neighbours()
	_places()
	_ways()
	_stories()
	_animals()
	var change := ShellTheme.button("Give them another name", _rename, "QuietButton")
	change.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	add_child(change)


func _living() -> void:
	var box := section("")
	box.add_child(para("%s, with %s." % [Part2Hud.WAY_WORDS[clampi(int(_p["way"]), 0, 4)],
		"salt of their own" if _p.get("salt", false) else ("salt by trade" if _p.get("salt_traded", false) else "no salt")]))
	if String(_p.get("food", "")) != "":
		box.add_child(small(sentence(String(_p["food"]))))
	_share(box, "Food at their worst-off place", float(_p["poorest"]), "of what it needs for the year ahead")
	_share(box, "Years they ate their fill", float(_p["happiness"]), "of the last five")
	if int(_p.get("parent", -1)) >= 0:
		box.add_child(small("A people since year %d, set apart: %s." % [Game.part2_year(float(_p["founded_years"])),
			"far from where %s began" % _p.get("origin", "") if String(_p.get("barrier", "distance")) == "distance" else "%s lay between" % _p.get("barrier", "")]))
	if float(_p.get("sail_since", -1.0)) >= 0.0:
		box.add_child(small("They sail out of sight of land."))


func _share(box: Control, what: String, v: float, of: String) -> void:
	var colour := ShellTheme.TEXT if v >= MET else ShellTheme.LOSS
	var row := VBoxContainer.new()
	row.add_theme_constant_override("separation", 3)
	row.add_child(fact(what, "%d%%" % roundi(v * 100.0), colour))
	row.add_child(meter(v, colour if v < MET else ShellTheme.MUTED))
	row.add_child(small(of))
	box.add_child(row)


func _neighbours() -> void:
	var id := int(_p["id"])
	var box: VBoxContainer = null
	for c in society().get("contacts", []):
		if not c.get("current", true) or id not in [int(c["a"]), int(c["b"])]:
			continue
		var other := int(c["b"]) if int(c["a"]) == id else int(c["a"])
		var q: Dictionary = main.ui.part2.find_people(other)
		if q.is_empty():
			continue
		if box == null:
			box = section("Their neighbours")
		box.add_child(_neighbour(q, c, id))


func _neighbour(q: Dictionary, c: Dictionary, me: int) -> Control:
	var war: bool = c.get("war", false)
	var at := clampi(int(c["state"]), 0, 2)
	var mine := int(c["a"]) == me
	var goods := PackedStringArray()
	if c.get("salt_ab", false):
		goods.append("salt to " + ("them" if mine else "us"))
	if c.get("salt_ba", false):
		goods.append("salt to " + ("us" if mine else "them"))
	if float(c.get("food_ab" if mine else "food_ba", 0.0)) >= 1.0:
		goods.append("food to them")
	if float(c.get("food_ba" if mine else "food_ab", 0.0)) >= 1.0:
		goods.append("food to us")
	var days := maxi(1, roundi(float(c["cost"])))
	var words := "%d %s away" % [days, "day" if days == 1 else "days"]
	if c.get("sea", false):
		words = "%d %s under sail" % [days, "day" if days == 1 else "days"]
	if int(c.get("reunions", 0)) > 0:
		words += "; found again after long apart"
	if not goods.is_empty():
		words += "; " + ", ".join(goods)
	if int(c.get("threat", 0)) > 0:
		words += ". Hunger beside full stores: raiders may come"
	for sd in _cu.get("speech", []):
		if int(sd["people"]) == int(q["id"]):
			var u := float(sd["understanding"])
			words += ". " + ("They understand each other" if u >= 0.85 else ("They understand each other in part" if u >= 0.5 else "They need go-betweens to talk"))
	var other := int(q["id"])
	return choice(Part2Hud.people_name(q), words, "At war" if war else ["Have met", "Trade", "Raids"][at], func(): shell.open_people(other),
		ShellTheme.LOSS if war or at == 2 else (ShellTheme.GAIN if at == 1 else ShellTheme.MUTED))


func _places() -> void:
	var mine: Array = main.groups().filter(func(g): return int(g["people"]) == int(_p["id"]))
	mine.sort_custom(func(a, b): return float(a["population"]) > float(b["population"]))
	if mine.is_empty():
		return
	var box := section("Their largest places")
	for g in mine.slice(0, 3):
		var id := int(g["id"])
		var where := String(g.get("place", ""))
		box.add_child(choice(GameShell.name_of(g), sentence(where) if String(g.get("name", "")) != "" else "", Part2Hud.num(float(g["population"])), func(): shell.open_place(id, true)))


func _ways() -> void:
	if _cu.is_empty():
		return
	var box := section("How they do things")
	var polity := clampi(int(_cu.get("polity", 0)), 0, 3)
	var seat := String(_cu.get("seat_place", ""))
	box.add_child(para(["Each band decides for itself.", "The elders decide together.", "A chief rules%s." % (" from " + seat if seat != "" else ""), "Their councils are bound in a league; no one rules the rest."][polity]))
	var why := String(_cu.get("polity_why", ""))
	if why != "":
		box.add_child(small(("Since year %d: %s" % [Game.part2_year(float(_cu["polity_since"])), why]) if float(_cu.get("polity_since", -1.0)) > 0.0 else sentence(why)))
	var law := String(_cu.get("law", ""))
	if law != "" and polity > 0:
		box.add_child(small("Their law is written down." if law == "written" else "What is owed is fixed by custom, and their keepers remember it."))
	var rightful := float(_cu.get("legitimacy", 0.6))
	if polity >= 2 and (rightful < 0.45 or rightful > 0.75):
		box.add_child(small("Few hold this rule rightful now." if rightful < 0.45 else "Most hold this rule rightful."))
	for b in _cu.get("beliefs", []):
		if b["held"]:
			box.add_child(para("They believe: %s." % String(b["name"]).trim_suffix(".")))
			box.add_child(small(String(b["does"])))
	var practices: Array = _cu.get("practices", [])
	if practices.is_empty():
		return
	for pr in practices:
		var used := int(pr["villages"])
		var sg := int(pr.get("sample_group", -1))
		var p_idx := int(pr["practice"])
		var aid := int(pr.get("annal", -1))
		var sub := ""
		if used == 0 and String(pr.get("why_not", "")) != "":
			sub = String(pr["why_not"])
		elif String(pr.get("learned_from", "")) != "":
			sub = "Learned from %s" % pr["learned_from"]
		elif pr["own"]:
			sub = "Worked out themselves"
		if float(pr["since"]) >= 0.0 and used > 0:
			sub += (", since %s %d" if sub != "" else "Since %s %d") % [Game.part2_year_word(), Game.part2_year(float(pr["since"]))]
		box.add_child(choice(sentence(String(pr["name"])), sub,
			"%d %s" % [used, "village" if used == 1 else "villages"] if used > 0 else "not used",
			func(): shell.open_way(sg, p_idx, aid),
			ShellTheme.TEXT if used > 0 else ShellTheme.MUTED))
	box.add_child(more("practices", "what each does and where it came from", func(into: Control):
		for pr in practices:
			var t := "%s: %s" % [sentence(String(pr["name"])), String(pr["does"])]
			if String(pr.get("word", "")) != "":
				t += " They call it “%s”%s." % [pr["word"], ", a word of %s" % pr["word_from"] if String(pr.get("word_from", "")) != "" else ""]
			if String(pr.get("learned_from", "")) != "":
				t += " Learned from %s." % pr["learned_from"]
			elif pr["own"]:
				t += " They worked it out themselves."
			if float(pr["since"]) >= 0.0:
				t += " In use since year %d." % Game.part2_year(float(pr["since"]))
			var idle := int(pr["knowing"]) - int(pr["villages"])
			if int(pr["villages"]) > 0 and idle > 0 and String(pr.get("why_not", "")) != "":
				t += " %s. %s" % ["One village knows it and doesn't use it" if idle == 1 else "%d villages know it and don't use it" % idle, pr["why_not"]]
			into.add_child(small(t))))


func _stories() -> void:
	var mine: Array = society().get("myths", []).filter(func(m): return int(m["people"]) == int(_p["id"]))
	if mine.is_empty():
		return
	var box := section("Stories they tell")
	for m in mine:
		box.add_child(para(String(m["title"])))
		box.add_child(small(String(m["effect"])))


# The animals they have words for: those that matter to them, and the rest unfolded.
func _animals() -> void:
	var named: Array = main.sim.wildlife_lore(int(_p["id"])).filter(func(l): return l["named"])
	if named.is_empty():
		return
	named.sort_custom(func(a, b): return [_weight(a), String(a["word"])] < [_weight(b), String(b["word"])])
	var box := section("Animals they know")
	for l in named.slice(0, 4):
		box.add_child(_animal(l))
	if named.size() > 4:
		box.add_child(more("animals", "%d more" % (named.size() - 4), func(into: Control):
			for l in named.slice(4):
				into.add_child(_animal(l))))


# Kept, sacred and feared come before game and pests; then what is only a memory, and what is only known.
static func _weight(l: Dictionary) -> int:
	return 5 if l["gone"] else [6, 3, 2, 4, 1, 0, 0][clampi(int(l["regard"]), 0, 6)]


func _animal(l: Dictionary) -> Control:
	var words := "%s: %s" % [sentence(String(l["plain"])), AnimalPage.standing(l)]
	var from := int(l["from"])
	if from >= 0 and not main.ui.part2.find_people(from).is_empty():
		words += ". A word of %s" % Part2Hud.people_name(main.ui.part2.find_people(from))
	var i := int(l["index"])
	return choice(sentence(String(l["word"])), words, "", func():
		shell.open("animal", {"species": i, "people": int(_p["id"]), "group": -1, "near": _p.get("heart", _p["direction"])}))


func _rename() -> void:
	if int(_p.get("parent", -1)) < 0 and String(main.state.get("species", {}).get("name", "")) == "":
		main.open_naming()
		return
	var id := int(_p["id"])
	main.name_dialog.open_rename("a people", Part2Hud.people_name(_p).trim_prefix("The "), func(text: String): main.sim.rename_people(id, text))


func footer() -> Array[Control]:
	if _p.is_empty():
		return []
	var id := int(_p["id"])
	var on: bool = main.follows(0, id)
	return [ShellTheme.button("Stop following" if on else "Follow them", func():
			main.follow(0, id, not on)
			shell.refresh_page()),
		ShellTheme.button("Atlas lineage", func(): shell.open_atlas("people", id)),
		ShellTheme.button("Look at them", func(): main.travel.to_land(_p.get("heart", _p["direction"]), title(), 400.0))]
