# Whole-game UI: the world at a glance, where every trail in the age of life
# starts. Who needs help now, what the player set in motion, the peoples, what
# can be taken on, and the ways to look back. Everything on it leads somewhere.
extends ShellPage

const TROUBLES := 4
const PEOPLES := 4


func title() -> String:
	return "The world"


func subtitle() -> String:
	var so := society()
	var alive := _peoples().size()
	return "%s people, %s, year %d" % [Part2Hud.num(float(so.get("population", 0.0))), "one people" if alive == 1 else "%d peoples" % alive,
		Game.part2_year(float(main.state.get("era_years", 0.0)))]


func key() -> Array:
	var so := society()
	var j: Dictionary = so.get("jump", {})
	return [so.get("season", 0), so.get("watches", []).size(), j.get("can", false), j.get("running", false), so.get("acumen", 0),
		so.get("challenges", {}).get("active", {}).size(), so.get("promises", {}).get("current", -1), so.get("mode", 0)]


func _peoples() -> Array:
	var out: Array = society().get("peoples", []).filter(func(p): return int(p.get("groups", 0)) > 0)
	out.sort_custom(func(a, b): return float(a["population"]) > float(b["population"]))
	return out


func build() -> void:
	_needs_help()
	_set_in_motion()
	_the_peoples()
	_take_on()
	_look_back()


func _needs_help() -> void:
	var troubles: Array = society().get("problems", []).filter(func(p): return int(p["stage"]) in [1, 2] and int(p.get("quiet", 0)) == 0)
	troubles.sort_custom(func(a, b): return [int(a["stage"]), float(a["people"])] > [int(b["stage"]), float(b["people"])])
	var box := section("Who needs help")
	for c in society().get("contacts", []):
		if not c.get("current", true) or not (c.get("war", false) or int(c.get("threat", 0)) > 0):
			continue
		var path: PackedVector3Array = c.get("path", PackedVector3Array())
		var at: Vector3 = c.get("war_place", path[path.size() / 2] if not path.is_empty() else Vector3.ZERO)
		var war: bool = c.get("war", false)
		box.add_child(choice("%s and %s" % [Part2Hud.people_name(main.ui.part2.find_people(int(c["a"]))), Part2Hud.people_name(main.ui.part2.find_people(int(c["b"])))],
			"They are at war" if war else "Hunger beside full stores: raiders may come", "War" if war else "Threat", func(): main.travel.to_land(at, "War" if war else "Raiders may come"), ShellTheme.LOSS))
	if troubles.is_empty():
		if box.get_child_count() == 1:
			box.add_child(para("No one is in trouble that you know of."))
		return
	var worst_by_problem := {}
	for g in main.groups():
		var pid := int(g.get("problem", -1))
		if pid < 0:
			continue
		var cur: Dictionary = worst_by_problem.get(pid, {})
		if cur.is_empty() or float(g["population"]) > float(cur["population"]):
			worst_by_problem[pid] = g
	for p in troubles.slice(0, TROUBLES):
		box.add_child(_trouble(p, worst_by_problem.get(int(p["id"]), {})))
	if troubles.size() > TROUBLES:
		box.add_child(more("troubles", "%d more" % (troubles.size() - TROUBLES), func(into: Control):
			var more_worst := {}
			for g in main.groups():
				var pid := int(g.get("problem", -1))
				if pid >= 0:
					var cur: Dictionary = more_worst.get(pid, {})
					if cur.is_empty() or float(g["population"]) > float(cur["population"]):
						more_worst[pid] = g
			for p in troubles.slice(TROUBLES, 24):
				into.add_child(_trouble(p, more_worst.get(int(p["id"]), {})))))


func _trouble(p: Dictionary, worst := {}) -> Control:
	var now := int(p["stage"]) == 2
	var cause := sentence(String(p.get("cause", "")))
	var dir: Vector3 = p["direction"]
	return choice("%s at %s" % [sentence(String(p.get("kind_name", "trouble"))), GameShell.name_of(worst) if not worst.is_empty() else String(p.get("place", ""))],
		cause if cause != "" else "%s people" % Part2Hud.num(float(p["people"])), "Now" if now else "Coming",
		func():
			if worst.is_empty():
				main.travel.to(dir)
			else:
				shell.open_place(int(worst["id"]), true),
		ShellTheme.LOSS if now else ShellTheme.ACUMEN)


func _set_in_motion() -> void:
	var j: Dictionary = society().get("jump", {})
	var open_ones: Array = society().get("watches", []).filter(func(w): return int(w["state"]) == 0)
	var earned: bool = main.mode_rules().get("earned_jump", false) and j.get("can", false)
	if open_ones.is_empty() and not earned:
		return
	var box := section("What you set in motion")
	if earned:
		box.add_child(choice("%d years are yours to let pass" % int(j.get("years", 30)), "A change you made met its goal", "Ready", func(): shell.open("generations", {}), ShellTheme.ACCENT))
	for w in open_ones.slice(-3):
		box.add_child(choice("%s, at %s" % [deed(String(w["what"]), String(main.sim.get_group(int(w["group"])).get("place", ""))), String(w["place"])],
			String(w["goal"]), "%s left" % seasons(int(w["seasons_left"])), func(): shell.open("generations", {})))


func _the_peoples() -> void:
	var list := _peoples()
	if list.is_empty():
		section("The peoples").add_child(para("No one is left."))
		return
	var box := section("The peoples" if list.size() > 1 else "The people")
	for p in list.slice(0, PEOPLES):
		box.add_child(_people(p))
	if list.size() > PEOPLES:
		box.add_child(more("peoples", "%d more" % (list.size() - PEOPLES), func(into: Control):
			for p in list.slice(PEOPLES):
				into.add_child(_people(p))))


func _people(p: Dictionary) -> Control:
	var id := int(p["id"])
	var n := int(p["groups"])
	var b := choice(Part2Hud.people_name(p), "%s in %d %s" % [Part2Hud.WAY_WORDS[clampi(int(p["way"]), 0, 4)], n, "place" if n == 1 else "places"],
		Part2Hud.short_number(float(p["population"])), func(): shell.open_people(id))
	var sw := ColorRect.new()   # their colour on the map
	sw.color = SocietyView.people_colour(id)
	sw.custom_minimum_size = Vector2(6, 0)
	sw.mouse_filter = Control.MOUSE_FILTER_IGNORE
	var row: Control = b.get_child(0)
	row.add_child(sw)
	row.move_child(sw, 0)
	return b


func _take_on() -> void:
	var part2: Part2Hud = main.ui.part2
	var so := society()
	var free: bool = main.free_play()
	var box := section("What you can take on")
	box.add_child(choice("Help a people", "A Great Person, a rite or a project", "" if free else "%d Acumen" % int(so.get("acumen", 0)), part2.toggle_acumen, ShellTheme.ACUMEN))
	box.add_child(choice("Use a power", "Rain, rivers, land and climate", "" if free else "%s Mana" % Part2Hud.mana_held(float(so.get("mana", 0.0))),
		func(): shell.open_panel("powers"), ShellTheme.MANA))
	if free:
		box.add_child(choice("Change what the land holds", "Forest, ore, fish, wild kinds and what villages keep. Or click any land", "",
			func(): shell.open("land", {"group": -1, "direction": main.rig.target})))
	if not so.get("promises", {}).is_empty() or not so.get("challenges", {}).is_empty():
		box.add_child(choice("Challenges", part2.challenge_line(so), "", part2.toggle_promises))
	box.add_child(choice("Carry the flame", part2.flame_line(so), "", func(): part2.toggle_flame()))


func _look_back() -> void:
	var part2: Part2Hud = main.ui.part2
	var box := section("Look back")
	box.add_child(choice("The record", "What happened, and why", "", main.toggle_history))
	box.add_child(choice("What people say", "Voices, place by place", "", main.toggle_chronicles))
	box.add_child(choice("The ledger", "Every people, place and route in figures", "", main.toggle_ledger))
	box.add_child(choice("Charts", "Population, births, food, reserves, trade, practices and land", "", part2.toggle_trends))
	if int(society().get("last_weather", -1)) >= 0:
		box.add_child(choice("What the weather did", "Who gained food by your weather, and who lost", "", part2.toggle_weather))
	if not society().get("bowl", {}).is_empty():
		box.add_child(choice("The spare bowl", "Where the first gift of food travelled", "", part2.toggle_bowl))
