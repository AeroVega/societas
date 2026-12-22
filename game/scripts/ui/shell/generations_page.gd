# Whole-game UI: what the player changed and whether it held, and the jump of
# a generation it earns. The simulation judges and jumps (sim/modes.h); this
# reads `society.watches` and `society.jump`.
#   args: made (true just after a change was made)
extends ShellPage

const AIM_WEATHER := 10    # the one aim judged against the same seasons without the act
const HOLD_SEASONS := 8.0


func title() -> String:
	return "Generations"


func subtitle() -> String:
	return "What you changed, whether it held, and what that earns" if _earned() else "What you changed, whether it held, and 30 years at a time"


# Chronicles: a jump is earned. Anywhere else the years may pass at any time.
func _earned() -> bool:
	return main.mode_rules().get("earned_jump", false)


func key() -> Array:
	var j: Dictionary = society().get("jump", {})
	return [society().get("season", 0), j.get("running", false), j.get("can", false), j.get("jumps", 0), society().get("watches", []).size(),
		main.state.get("paused", false), shell.waiting_for_watch]


func marks() -> Array:
	var out: Array = []
	for w in society().get("watches", []):
		if int(w["state"]) == 0 and int(w["group"]) >= 0:
			out.append({"group": int(w["group"]), "name": String(w["place"])})
	return out


func build() -> void:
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
	var from := float(j.get("from", 0.0))
	var to := float(j.get("to", from + 30.0))
	var gone := clampf(float(main.state.get("era_years", from)) - from, 0.0, to - from)
	var box := section("A generation is passing")
	box.add_child(fact("Year %d of %d" % [mini(int(gone) + 1, int(to - from)), int(to - from)], "Year %d" % Game.part2_year(from + gone)))
	box.add_child(meter(gone / maxf(0.001, to - from), ShellTheme.ACCENT))
	box.add_child(small("The world runs a year at a time, as it always does. Time stops at the end so you can look at what changed."))


func _standing(j: Dictionary) -> void:
	var box := section("")
	if args.get("made", false) and not j.get("can", false):
		box.add_child(ShellTheme.label("Done. The game now follows what comes of it.", ShellTheme.BODY, ShellTheme.GAIN, ShellTheme.bold()))
	if not _earned():
		if j.get("can", false):
			box.add_child(para("Let %d years pass whenever you like. Time stops at the end, and the game shows what is different." % int(j.get("years", 30))))
		else:
			box.add_child(para(String(j.get("why", ""))))
		if society().get("watches", []).is_empty():
			box.add_child(small("Whatever you do at a place is followed here until it shows whether it made the difference it was for."))
		return
	if j.get("can", false):
		box.add_child(ShellTheme.label("You may let %d years pass" % int(j.get("years", 30)), ShellTheme.SECTION, ShellTheme.ACCENT, ShellTheme.bold()))
		box.add_child(para("A change you made held. Take the years now or later. Time stops at the end, and the game shows what is different."))
		return
	var following := false
	for w in society().get("watches", []):
		following = following or int(w["state"]) == 0
	if following:
		box.add_child(para("When a change holds, you may let 30 years pass, once, whenever you choose."))
		if String(j.get("qualification", "")) == "" and String(j.get("why", "")) != "":
			box.add_child(small(String(j["why"])))
	else:
		box.add_child(para(String(j.get("qualification", "")) if String(j.get("qualification", "")) != "" else String(j.get("why", ""))))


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
	var name := "%s, at %s" % [deed(String(w["what"]), String(g.get("place", ""))), String(w["place"])]
	box.add_child(fact(name, "%s left" % seasons(left) if at == 0 else ("Held" if at == 1 else "Did not hold"),
		ShellTheme.TEXT if at == 0 else (ShellTheme.GAIN if at == 1 else ShellTheme.LOSS)))
	if at == 0:
		if left <= HOLD_SEASONS:
			box.add_child(meter(1.0 - left / HOLD_SEASONS, ShellTheme.MUTED))
		box.add_child(small(String(w["question"])))
	else:
		box.add_child(para(String(w["outcome"])))
		box.add_child(small(basis(w)))
	var id := int(w["group"])
	if not g.is_empty():
		var visit := ShellTheme.button("Visit %s" % String(w["place"]), func(): shell.open_place(id, true, true))
		visit.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
		box.add_child(visit)
	return box


# What the judgement was made against, in words: only weather has a world without it to compare.
static func basis(w: Dictionary) -> String:
	if int(w.get("aim", 0)) == AIM_WEATHER:
		return "Compared with the same seasons worked out without your weather."
	return "Compared with the day you acted, not with a world where you did nothing. Other things changed in that time too."


func _waits() -> bool:
	return society().get("watches", []).any(func(w): return int(w["state"]) == 0)


func footer() -> Array[Control]:
	var j: Dictionary = society().get("jump", {})
	var out: Array[Control] = []
	if j.get("running", false):
		out.append(ShellTheme.button("Stop here", func(): main.stop_generation_jump()))
		return out
	if j.get("can", false):
		if not _earned() and _waits():
			out.append(ShellTheme.button("Run until it shows", func(): shell.wait_for_watch()))
		out.append(ShellTheme.button("Let %d years pass" % int(j.get("years", 30)), func(): shell.take_jump(), "PrimaryButton"))
		return out
	for w in society().get("watches", []):
		if int(w["state"]) == 0:
			if shell.waiting_for_watch and not main.state.get("paused", false):
				out.append(ShellTheme.button("Pause", func(): main.set_paused(true)))
			else:
				out.append(ShellTheme.button("Let time run until it shows", func(): shell.wait_for_watch(), "PrimaryButton"))
			break
	return out
