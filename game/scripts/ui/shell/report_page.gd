# Whole-game UI: a generation later. Three kinds of thing, kept apart: what the
# game judged of the player's change (and against what), what is different at
# that place (measured, not explained), and what else happened in the world,
# which nothing links to the change. Visit goes to each and Back returns here.
extends ShellPage

const SITE := 0       # JumpChange kinds, sim/modes.h
const MEMORY := 6


func title() -> String:
	var j: Dictionary = society().get("jump", {})
	return "%d years later" % int(round(float(j.get("report_years", 0.0)) - float(j.get("report_from", 0.0))))


func subtitle() -> String:
	var j: Dictionary = society().get("jump", {})
	return "Year %d to year %d" % [Game.part2_year(float(j.get("report_from", 0.0))), Game.part2_year(float(j.get("report_years", 0.0)))]


func key() -> Array:
	return [society().get("jump", {}).get("jumps", 0)]


func build() -> void:
	var j: Dictionary = society().get("jump", {})
	var site := {}
	var rest: Array = []
	var told: Array = []
	for c in j.get("report", []):
		match int(c["kind"]):
			SITE:
				site = c
			MEMORY:
				told.append(c)
			_:
				rest.append(c)
	_covers(j, site)
	if not site.is_empty():
		_judged(site)
		_measured(site)
	if not told.is_empty():
		var box := section("What they say of you")
		for c in told:
			box.add_child(_change(c))
	var box := section("What else happened")
	box.add_child(small("Seen in the world, not judged. Nothing here shows that your change was the cause."))
	box.add_child(fact("People in the known world", "%s, from %s" % [Part2Hud.num(float(j.get("people_after", 0.0))), Part2Hud.num(float(j.get("people_before", 0.0)))]))
	if rest.is_empty():
		box.add_child(para("Little else that the record can point to."))
	for c in rest:
		box.add_child(_change(c))


# Which of the player's changes these years were about, and what became of the others meanwhile.
func _covers(j: Dictionary, site: Dictionary) -> void:
	var others := {}   # words -> how many times
	var first := ""
	for w in society().get("watches", []):
		var name := "“%s” at %s" % [deed(String(w["what"]), String(main.sim.get_group(int(w["group"])).get("place", ""))), String(w["place"])]
		var judged := float(w["judged"])
		if int(w["record"]) == int(site.get("record", -1)):
			first = name
		elif int(w["state"]) != 0 and judged > float(j.get("report_from", 0.0)) and judged <= float(j.get("report_years", 0.0)):
			var line := "%s %s" % [name, "held" if int(w["state"]) == 1 else "did not hold"]
			others[line] = int(others.get(line, 0)) + 1
	if first == "" and others.is_empty():
		return
	var box := section("Your changes in these years")
	if first != "":
		box.add_child(para("This summary begins with %s%s." % [first, ", which earned the years" if main.mode_rules().get("earned_jump", false) else ", your latest change then"]))
	for line in others:
		box.add_child(small("Also judged: %s%s." % [line, "" if others[line] == 1 else ", %d times" % others[line]]))


# The change the years were about (in Chronicles, the one that earned them), as it was judged before they passed.
func _judged(site: Dictionary) -> void:
	for w in society().get("watches", []):
		if int(w["record"]) != int(site.get("record", -1)):
			continue
		var g: Dictionary = main.sim.get_group(int(w["group"]))
		var box := section("What your change did")
		box.add_child(fact("%s, at %s" % [deed(String(w["what"]), String(g.get("place", ""))), String(w["place"])],
			"Held" if int(w["state"]) == 1 else "Did not hold", ShellTheme.GAIN if int(w["state"]) == 1 else ShellTheme.LOSS))
		box.add_child(para(String(w["outcome"])))
		box.add_child(small("Judged two years after you acted. " + preload("res://scripts/ui/shell/generations_page.gd").basis(w)
			if int(w["aim"]) != 3 and int(w["aim"]) != 4 else preload("res://scripts/ui/shell/generations_page.gd").basis(w)))
		return


# The place then and now, in numbers the shell read when the years began.
func _measured(site: Dictionary) -> void:
	var id := int(site.get("group", -1))
	var name: String = shell.group_name(id)
	var box := section("%s then and now" % name)
	var then: Dictionary = shell.before_jump.get(id, {})
	var now: Dictionary = shell.measure(id)
	if then.is_empty() or now.is_empty():
		box.add_child(para(String(site.get("text", ""))))
	else:
		var grid := GridContainer.new()
		grid.columns = 3
		grid.add_theme_constant_override("h_separation", 18)
		grid.add_theme_constant_override("v_separation", 5)
		var j: Dictionary = society().get("jump", {})
		for h in ["", "Year %d" % Game.part2_year(float(j["report_from"])), "Year %d" % Game.part2_year(float(j["report_years"]))]:
			var l := small(h)
			l.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT if h == "" else HORIZONTAL_ALIGNMENT_RIGHT
			l.size_flags_horizontal = Control.SIZE_EXPAND_FILL if h == "" else Control.SIZE_FILL
			l.autowrap_mode = TextServer.AUTOWRAP_OFF
			grid.add_child(l)
		# Each thing measured at either time: what ended shows as plainly as what began.
		var things := PackedStringArray()
		var at := [{}, {}]
		for i in 2:
			for row in [then, now][i]["rows"]:
				at[i][row[0]] = row[1]
				if not things.has(row[0]):
					things.append(row[0])
		things.erase("Trade partners")
		things.append("Trade partners")
		for thing in things:
			grid.add_child(ShellTheme.label(thing))
			for i in 2:
				var l := ShellTheme.label(String(at[i].get(thing, "none")), ShellTheme.BODY, ShellTheme.MUTED if i == 0 else ShellTheme.TEXT, ShellTheme.medium(), false)
				l.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
				grid.add_child(l)
		box.add_child(grid)
	box.add_child(small("Measured, not explained: your change is one of many things at work here over the years."))
	if String(site.get("voice", "")) != "":
		box.add_child(voice(String(site["voice"]), String(site.get("speaker", ""))))
	box.add_child(_visit(site, name))


func _change(c: Dictionary) -> Control:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 3)
	box.add_child(ShellTheme.label(String(c["title"]), ShellTheme.BODY, ShellTheme.TEXT if c.get("hopeful", true) else ShellTheme.LOSS, ShellTheme.bold()))
	box.add_child(small(String(c["text"])))
	if c.get("has_place", false) and c.get("direction", Vector3.ZERO) != Vector3.ZERO:
		var id := int(c.get("group", -1))
		box.add_child(_visit(c, shell.group_name(id) if id >= 0 else "the place"))
	return box


func _visit(c: Dictionary, name: String) -> Button:
	var b := ShellTheme.button("Visit %s" % name, func(): shell.visit_change(c))
	b.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	return b
