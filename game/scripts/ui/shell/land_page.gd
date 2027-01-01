# Whole-game UI: everything the land holds at a place, and each change to it
# the core can plan (SimCore.resource_site), given or taken away. A change is
# only read here; the plan page prices it and asks. In Sandbox it also reaches
# wider than one district, and what a village holds, sows and keeps can change.
#   args: group (-1: open land, clicked on the map), direction
extends ShellPage

# ResourceKind (sim/modes.h).
const DEPOSIT := 1
const SALT := 2
const WILD := 4
const STOCK := 5
const KEPT := 8
const REACH := ["Here", "1 ring", "2 rings", "3 rings"]

var _site := {}


func title() -> String:
	if int(args["group"]) >= 0:
		return "The land at %s" % shell.group_name(int(args["group"]))
	return sentence(String(_site.get("place", ""))) if String(_site.get("place", "")) != "" else "Open land"


func subtitle() -> String:
	if not main.can_shape():
		return "What the land holds, and what lives on it"
	return "You change the land. What they do with it is theirs." if int(args["group"]) >= 0 else "Click any other land to read it instead."


func key() -> Array:
	return [society().get("resource_edits", 0), int(float(society().get("mana", 0.0))), main.free_play(), opened.get("rings", 0)]


func marks() -> Array:
	if int(args["group"]) >= 0:
		return [{"group": int(args["group"]), "name": shell.group_name(int(args["group"]))}]
	return [{"direction": args["direction"], "name": title()}]


func footer() -> Array[Control]:
	if int(args["group"]) >= 0:
		return []
	var says: Dictionary = main.travel.closer_to_land_says(args["direction"])
	var closer := ShellTheme.button(says["text"], func(): main.travel.closer_to_land(args["direction"], title()))
	closer.disabled = says["off"]
	closer.tooltip_text = says["tip"]
	return [closer]


func build() -> void:
	var wide: bool = main.mode_rules().get("broad_land", false)
	_site = main.sim.resource_site(args["direction"], int(opened.get("rings", 0)) if wide else 0)
	if not _site.get("valid", false):
		add_child(para(String(_site.get("reason", "Nothing can be read here."))))
		return
	if int(args["group"]) < 0:
		_whose()
	if wide:
		_reach()
	var by := {"land": [], "ore": [], "wild": [], "holds": [], "keeps": []}
	for r in _site.get("rows", []):
		var kind := int(r["kind"])
		if kind in [WILD, KEPT] and not r["present"] and not r["add"].get("valid", false):
			continue   # it can't live here and isn't here: nothing to do
		if kind in [STOCK, KEPT]:
			if main.free_play():
				by["holds" if kind == STOCK else "keeps"].append(r)
		elif kind == WILD:
			by["wild"].append(r)
		elif r.get("natural", false):
			by["ore" if kind == DEPOSIT else "land"].append(r)
	_group("On the land", by["land"])
	_group("Under the ground", by["ore"])
	_brief("Wild plants and herds", by["wild"])
	_animals()
	_brief("What the village holds", by["holds"])
	_brief("What the village sows and keeps", by["keeps"])


# What lives here, the most of it first: to be read and gone to see. The land decides who, and no one sets their number.
func _animals() -> void:
	var here: Array = main.sim.wildlife_at(args["direction"])
	if here.is_empty():
		return
	var box := section("What lives here")
	var row := func(into: Control, a: Dictionary) -> void:
		var i := int(a["index"])
		var many := float(a["per_km2"])
		into.add_child(choice(sentence(String(a["name"])), "", ["Few", "Some", "Many"][0 if a["full"] < 0.15 else 1 if a["full"] < 0.45 else 2] if many > 0.0 else "", func():
			shell.open("animal", {"species": i, "people": -1, "group": -1, "near": args["direction"]})))
	for a in here.slice(0, 4):
		row.call(box, a)
	if here.size() > 4:
		box.add_child(more("animals", "%d more" % (here.size() - 4), func(into: Control):
			for a in here.slice(4):
				row.call(into, a)))


# Who lives on this land, or whose land it is.
func _whose() -> void:
	var id := int(_site.get("group", -1))
	if id >= 0:
		add_child(choice(shell.group_name(id), "They live here", "%s people" % Part2Hud.num(float(main.sim.get_group(id).get("population", 0.0))), func(): shell.open_place(id, false)))
		return
	var owner: int = main.sim.land_people_at(args["direction"])
	if owner >= 0 and not main.ui.part2.find_people(owner).is_empty():
		add_child(choice(Part2Hud.people_name(main.ui.part2.find_people(owner)), "Their land", "", func(): shell.open_people(owner)))
	else:
		add_child(small("No one's land."))


func _reach() -> void:
	var box := section("How much land at once")
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	box.add_child(row)
	for i in REACH.size():
		var b := ShellTheme.button(REACH[i], func():
			opened["rings"] = i
			shell.refresh_page())
		b.toggle_mode = true
		b.set_pressed_no_signal(i == int(opened.get("rings", 0)))
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		row.add_child(b)


func _open(plan: Dictionary) -> void:
	shell.open("plan", {"plan": plan, "direction": _site["direction"], "group": int(args["group"]), "place": String(_site.get("place", "")),
		"rings": int(opened.get("rings", 0)) if main.mode_rules().get("broad_land", false) else 0})


func _group(heading: String, rows: Array) -> void:
	if rows.is_empty():
		return
	if not main.can_shape():   # only what there is
		_read(heading, rows)
		return
	var box := section(heading)
	var closed := PackedStringArray()
	for r in rows:
		var any := false
		for which in ["add", "remove"]:
			var plan: Dictionary = r[which]
			if not plan.get("valid", false) or (int(r["kind"]) == DEPOSIT and which == "remove" and not r["present"]):
				continue
			any = true
			var can: bool = plan.get("affordable", false)
			var meaning := "%s, to %s" % [sentence(String(plan["before"])), String(plan["after"])]
			if int(r["kind"]) == SALT:
				meaning = "Create a local source to work" if plan["add"] else "Remove the source · stores stay"
			box.add_child(choice(deed(String(plan["name"]), String(_site.get("place", ""))),
				meaning,
				"" if main.free_play() else "%s Mana" % Part2Hud.mana_price(float(plan.get("cost", 0.0))), func(): _open(plan),
				ShellTheme.MANA if can else ShellTheme.LOSS))
		if not any:
			closed.append("%s (%s)" % [String(r["label"]), String(r["add"].get("reason", r["state"]))])
	if not closed.is_empty():
		box.add_child(more(heading, "what can't be changed here", func(into: Control):
			for c in closed:
				into.add_child(small(c))))


# What there is, to be read: nothing is offered.
func _read(heading: String, rows: Array) -> void:
	var box := section(heading)
	for r in rows:
		if r["present"]:
			box.add_child(para(sentence(String(r["label"]))))
			box.add_child(small(sentence(String(r["state"]))))
	if box.get_child_count() == 1:
		box.add_child(small("Nothing of note."))


# Many of a kind: a line each, what is there now, and less or more of it. What is here comes first.
func _brief(heading: String, rows: Array) -> void:
	if rows.is_empty():
		return
	var here: Array = rows.filter(func(r): return r["present"])
	var not_here: Array = rows.filter(func(r): return not r["present"])
	if not main.can_shape():
		_read(heading, rows)
		return
	var box := section(heading)
	if here.is_empty():
		box.add_child(small("None here now."))
	for r in here:
		box.add_child(_line(r))
	if not not_here.is_empty():
		box.add_child(more(heading, "what could be added", func(into: Control):
			for r in not_here:
				into.add_child(_line(r))))


func _line(r: Dictionary) -> Control:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	var words := VBoxContainer.new()
	words.add_theme_constant_override("separation", 0)
	words.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	words.add_child(para(sentence(String(r["label"]).trim_prefix("Kept ").trim_suffix(" held"))))   # the heading says which
	words.add_child(small(sentence(String(r["state"]))))
	row.add_child(words)
	for which in ["remove", "add"]:
		var plan: Dictionary = r[which]
		if (which == "remove" and not r["present"]) or (int(r["kind"]) == KEPT and which == "add" and r["present"]):
			continue
		var b := ShellTheme.button("Less" if which == "remove" else ("More" if r["present"] else "Add"), func(): _open(plan))
		if int(r["kind"]) in [WILD, KEPT] and which == "remove":
			b.text = "Remove"
		b.disabled = not plan.get("valid", false)
		b.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		b.tooltip_text = String(plan.get("name", "")) if plan.get("valid", false) else String(plan.get("reason", ""))
		b.accessibility_name = "%s %s" % [b.text, r["label"]]
		row.add_child(b)
	return row
