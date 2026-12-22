# Whole-game UI: everything the land holds at a place, and each change to it
# the core can plan (SimCore.resource_site), given or taken away. A change is
# only read here; the plan page prices it and asks.
#   args: group, direction
extends ShellPage

const DEPOSIT := 1
const WILD := 4

var _site := {}


func title() -> String:
	return "The land at %s" % shell.group_name(int(args["group"]))


func subtitle() -> String:
	return "You change the land. What they do with it is theirs."


func key() -> Array:
	return [society().get("resource_edits", 0), int(float(society().get("mana", 0.0)))]


func marks() -> Array:
	return [{"group": int(args["group"]), "name": shell.group_name(int(args["group"]))}]


func build() -> void:
	_site = main.sim.resource_site(args["direction"], 0)
	if not _site.get("valid", false):
		add_child(para(String(_site.get("reason", "Nothing can be read here."))))
		return
	var land: Array = []
	var ore: Array = []
	var wild: Array = []
	for r in _site.get("rows", []):
		if not r.get("natural", false):
			continue
		match int(r["kind"]):
			DEPOSIT:
				ore.append(r)
			WILD:
				if r["present"] or r["add"].get("valid", false):
					wild.append(r)
			_:
				land.append(r)
	_group("On the land", land)
	_group("Under the ground", ore)
	_group("Wild plants and herds", wild)


func _group(heading: String, rows: Array) -> void:
	if rows.is_empty():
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
			box.add_child(choice(deed(String(plan["name"]), String(_site.get("place", ""))),
				"%s, to %s" % [sentence(String(plan["before"])), String(plan["after"])],
				"%s Mana" % Part2Hud.num(float(plan.get("cost", 0.0))),
				func(): shell.open("plan", {"plan": plan, "direction": _site["direction"], "group": int(args["group"])}),
				ShellTheme.MANA if can else ShellTheme.LOSS))
		if not any:
			closed.append("%s (%s)" % [String(r["label"]), String(r["add"].get("reason", r["state"]))])
	if not closed.is_empty():
		box.add_child(more(heading, "what can't be changed here", func(into: Control):
			for c in closed:
				into.add_child(small(c))))
