# Whole-game UI: what the player changed and how it came out, and the jump of
# a generation it earns. The simulation judges and jumps (sim/modes.h); this
# reads `society.watches` and `society.jump`.
#   args: made (true just after a change was made), record (that change's)
extends ShellPage

const AIM_WEATHER := 10    # the one aim judged against the same seasons without the act
const HOLD_SEASONS := 8.0

var _counts: Array[Callable] = []   # what counts down on the page, kept in step with the bar


func title() -> String:
	return "Generations"


func subtitle() -> String:
	return "What you changed, how it came out, and what that earns" if _earned() else "What you changed, how it came out, and Time Jump"


# Chronicles: a jump is earned. Anywhere else the years may pass at any time.
func _earned() -> bool:
	return main.mode_rules().get("earned_jump", false)


func key() -> Array:
	var j: Dictionary = society().get("jump", {})
	return [j.get("running", false), j.get("can", false), j.get("jumps", 0), society().get("watches", []).map(func(w): return [w["record"], w["state"], int(w["seasons_left"]) <= HOLD_SEASONS]),
		main.state.get("paused", false), society().get("run_until", 0), "" if _watching() else String(j.get("qualification", ""))]


func stage() -> Variant:
	return society().get("jump", {}).get("running", false)


func live() -> void:
	for count in _counts:
		count.call()


func marks() -> Array:
	var out: Array = []
	for w in society().get("watches", []):
		if int(w["state"]) == 0 and int(w["group"]) >= 0:
			out.append({"group": int(w["group"]), "name": String(w["place"])})
	return out


func build() -> void:
	_counts.clear()
	var j: Dictionary = society().get("jump", {})
	if j.get("running", false):
		_passing(j)
		return
	_standing(j)
	_followed()
	if float(j.get("report_from", -1.0)) >= 0.0:
		section("The last generation").add_child(choice("What changed, year %d to %d" % [Game.part2_year(float(j["report_from"])), Game.part2_year(float(j["report_years"]))],
			"%s people then, %s after" % [Part2Hud.num(float(j["people_before"])), Part2Hud.num(float(j["people_after"]))], "", func(): shell.open("report", {})))


func _passing(j: Dictionary) -> void:
	var box := section("A generation is passing" if _earned() else "Time is jumping forward")
	var row := fact("", "")
	var bar := meter(0.0, ShellTheme.ACCENT)
	var pace := small("")
	box.add_child(row)
	box.add_child(bar)
	box.add_child(pace)
	_count(func():
		var now: Dictionary = society()["jump"]
		if not now.get("running", false):
			return
		var gone := float(main.state["era_years"]) - float(now["from"])
		(row.get_child(0) as Label).text = GameShell.passing_words(main.state)
		(row.get_child(1) as Label).text = "Year %d" % Game.part2_year(float(main.state["era_years"]))
		bar.value = clampf(gone / maxf(0.001, float(now["to"]) - float(now["from"])), 0.0, 1.0)
		var rate := float(now.get("years_per_second", 0.0))
		var pop := Part2Hud.num(float(society().get("population", 0.0)))
		pace.text = ("%s people  ·  %.1f years/s" % [pop, rate]) if rate > 0.05 else ("%s people" % pop))
	box.add_child(small("The full simulation runs ahead a year at a time without pausing for news. Time stops at the end so you can look at what changed."))
	if _earned():
		box.add_child(small("Earned by %s. The summary will begin with it." % _earner(j)))


# A number that runs on: set now, and again with every snapshot until the page is built anew.
func _count(set_it: Callable) -> void:
	set_it.call()
	_counts.append(set_it)


# The act that earned the years, named as its row below names it.
func _earner(j: Dictionary) -> String:
	for w in society().get("watches", []):
		if int(w["record"]) == int(j.get("by", -1)):
			return "“%s”" % _named(w)
	return "“%s”" % String(j["by_what"]) if String(j.get("by_what", "")) != "" else "a change you made that held"


func _named(w: Dictionary) -> String:
	return act_at(w, String(main.sim.get_group(int(w["group"])).get("place", "")))


func _standing(j: Dictionary) -> void:
	var box := section("")
	if args.get("made", false):
		_done(box)
	if not _earned():
		if j.get("can", false):
			box.add_child(para("Live time runs at up to 1 year a second. Jump forward 10, 30 or 100 years whenever you like: time stops at the end, and the game shows what is different."))
		else:
			box.add_child(para(String(j.get("why", ""))))
		if society().get("watches", []).is_empty():
			box.add_child(small("Whatever you do at a place is followed here until it shows whether it met its goal."))
		return
	if j.get("can", false):
		box.add_child(ShellTheme.label("You may let %d years pass" % int(j.get("years", 30)), ShellTheme.SECTION, ShellTheme.ACCENT, ShellTheme.bold()))
		box.add_child(para("Earned by %s, which met its goal. Take the years now or later. Time stops at the end, and the summary begins with that change." % _earner(j)))
		box.add_child(small("You can hold one skip at a time. Until you take this one, other changes that meet their goals still earn Acumen, but not a second skip."))
		return
	if _watching():
		box.add_child(para("When a change meets its goal, you may let 30 years pass, once, whenever you choose."))
		if String(j.get("qualification", "")) == "" and String(j.get("why", "")) != "":
			box.add_child(small(String(j["why"])))
	else:
		box.add_child(para(String(j.get("qualification", "")) if String(j.get("qualification", "")) != "" else String(j.get("why", ""))))


# What was just done, in one place: the change, what it cost and what is left.
func _done(box: Control) -> void:
	for w in society().get("watches", []):
		if int(w["record"]) != int(args.get("record", -1)) or receipt(w) == "":
			continue
		box.add_child(ShellTheme.label("Done: %s." % _named(w), ShellTheme.BODY, ShellTheme.GAIN, ShellTheme.bold()))
		var said := para("")
		box.add_child(said)
		_count(func(): said.text = receipt(w) + ("" if main.free_play() else " You have %s Mana now." % Part2Hud.mana_held(float(society().get("mana", 0.0)))))
		return
	box.add_child(ShellTheme.label("Done. The game now follows what comes of it.", ShellTheme.BODY, ShellTheme.GAIN, ShellTheme.bold()))


func _followed() -> void:
	var watches: Array = society().get("watches", [])
	var open_ones: Array = []
	var settled: Array = []
	for i in range(watches.size() - 1, -1, -1):
		(open_ones if int(watches[i]["state"]) == 0 else settled).append(watches[i])
	if not open_ones.is_empty():
		var box := section("Being followed")
		for w in open_ones:
			box.add_child(_watch(w))
	if not settled.is_empty():
		var box := section("Settled")
		for w in settled.slice(0, 2):
			box.add_child(_watch(w))
		if settled.size() > 2:
			box.add_child(more("settled", "%d older" % (settled.size() - 2), func(into: Control):
				for w in settled.slice(2):
					into.add_child(_watch(w))))


func _watch(w: Dictionary) -> Control:
	var at := int(w["state"])
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 5)
	var left := int(w["seasons_left"])
	var g: Dictionary = main.sim.get_group(int(w["group"]))
	var row := fact(_named(w), "")
	box.add_child(row)
	if receipt(w) != "":
		box.add_child(small(receipt(w), ShellTheme.TEXT))
	if at == 0:
		var bar := meter(0.0, ShellTheme.MUTED) if left <= HOLD_SEASONS and int(w.aim) != AIM_WEATHER else null
		if bar != null:
			box.add_child(bar)
		var record := int(w["record"])
		_count(func():
			for now in society().get("watches", []):
				if int(now["record"]) == record and int(now["state"]) == 0:
					(row.get_child(1) as Label).text = "%s left" % seasons(int(now["seasons_left"]))
					if bar != null:
						bar.value = 1.0 - int(now["seasons_left"]) / HOLD_SEASONS)
		box.add_child(small("The goal: " + String(w["goal"])))
		if String(w["caveat"]) != "":
			box.add_child(small(String(w["caveat"]), ShellTheme.ACUMEN))
	else:
		result(w, box)
	var id := int(w["group"])
	if not g.is_empty():
		var visit := ShellTheme.button("Visit %s" % String(w["place"]), func(): shell.open_place(id, true, true))
		visit.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
		box.add_child(visit)
	return box


# How it came out: the verdict, the numbers it rests on, what lasts whatever the verdict, and when it was judged.
static func result(w: Dictionary, box: Control) -> void:
	box.add_child(ShellTheme.label(verdict(w), ShellTheme.BODY, verdict_colour(w), ShellTheme.bold()))
	box.add_child(para(String(w["outcome"])))
	if String(w["lasting"]) != "":
		box.add_child(small("What lasts: " + String(w["lasting"]), ShellTheme.TEXT))
	box.add_child(small("%s %s" % [judged_when(w), basis(w)]))


# "Judged in year 54, 16 years after you acted in year 38."
static func judged_when(w: Dictionary) -> String:
	if float(w["judged"]) < 0.0:
		return ""
	var acted := Game.part2_year(float(w["began"]))
	var judged := Game.part2_year(float(w["judged"]))
	var after := floori(float(w["judged"]) - float(w["began"]) + 0.000001)
	return "Judged in year %d, %s after you acted in year %d." % [judged, "less than a year" if after < 1 else ("1 year" if after == 1 else "%d years" % after), acted]


# What the judgement was made against, in words: only weather has a world without it to compare.
static func basis(w: Dictionary) -> String:
	if int(w.get("aim", 0)) == AIM_WEATHER:
		return "Compared with the same seasons worked out without your weather."
	return "Compared with the day you acted, not with a world where you did nothing. Other things changed in that time too."


func _watching() -> bool:
	return society().get("watches", []).any(func(w): return int(w["state"]) == 0)


func footer() -> Array[Control]:
	var j: Dictionary = society().get("jump", {})
	var out: Array[Control] = []
	if j.get("running", false):
		out.append(ShellTheme.button("Stop here", func(): main.stop_generation_jump()))
		return out
	if j.get("can", false):
		if _earned():
			if _watching():
				out.append(_run_button("Run until it shows", ""))
			out.append(ShellTheme.button("Let %d years pass" % int(j.get("years", 30)), func(): shell.take_jump(), "PrimaryButton"))
		else:
			out.append(ShellTheme.button("10 years", func(): shell.take_jump(10.0)))
			out.append(ShellTheme.button("30 years", func(): shell.take_jump(30.0), "PrimaryButton"))
			out.append(ShellTheme.button("100 years", func(): shell.take_jump(100.0)))
		return out
	if _watching():
		out.append(_run_button("Let time run until it shows", "PrimaryButton"))
	return out


func _run_button(words: String, kind: String) -> Button:
	if int(society().get("run_until", 0)) == TimeNote.RESULT and not main.state.get("paused", false):
		return ShellTheme.button("Pause", func(): main.set_paused(true))
	var b := ShellTheme.button(words, func(): shell.wait_for_watch(), kind)
	b.tooltip_text = "Only the next result or a crisis stops time. Milestones wait in the news."
	return b
