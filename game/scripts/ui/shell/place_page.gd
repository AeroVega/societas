# Whole-game UI: a place and its people. What is happening there, what the
# player changed, what they can do about it and at what price; then what the
# place needs, and folded below, how it lives.
#   args: group (id, -1: only the note), note (optional: what the player came
#   to see, {title, text, voice, speaker, before}), direction
extends ShellPage

# Needs the ledger reports a share met for: [key, good's index].
const NEEDS := [["salt_met", 3], ["timber_met", 4], ["fiber_met", 5], ["wool_met", 14]]
const MET := 0.97

var _g := {}
var _note_voice := ""


func title() -> String:
	if _g.is_empty():
		return String(args.get("note", {}).get("title", "This place"))
	return GameShell.name_of(_g)


func subtitle() -> String:
	if _g.is_empty():
		return ""
	var where := String(_g.get("place", ""))
	var line := "%s people" % Part2Hud.num(float(_g["population"]))
	return line if where == "" or String(_g.get("name", "")) == "" else "%s in %s" % [line, where]


func key() -> Array:
	return [main.follows(1, int(args.get("group", -1))), society().get("season", 0), society().get("resource_edits", 0), society().get("watches", []).size(),
		floori(float(society().get("mana", 0.0))), society().get("acumen", 0), main.state.get("paused", false), society().get("run_until", 0)]


func marks() -> Array:
	if _g.is_empty():
		return [{"direction": args["direction"], "name": title()}] if args.has("direction") else []
	return [{"group": int(_g["id"]), "name": title()}]


func build() -> void:
	_g = main.sim.get_group(int(args.get("group", -1)))
	_note_voice = ""
	if args.has("note"):
		_note(args["note"])
	if _g.is_empty():
		if int(args.get("group", -1)) >= 0:
			add_child(para("No one lives here now."))
		return
	_happening()
	_watch()
	_actions()
	_needs()
	_owners()
	folded("ways", "what they know", _ways)
	folded("trade_all", "who they trade with", _trade)
	folded("kept", "the animals they keep", _animals)


# What the report sent the player here to see.
func _note(note: Dictionary) -> void:
	var box := section("What you came to see")
	if not _g.is_empty():
		box.add_child(para(String(note.get("title", "")), ShellTheme.TEXT))
	box.add_child(small(String(note.get("text", "")), ShellTheme.SPOKEN))
	if String(note.get("voice", "")) != "":
		_note_voice = String(note["voice"]).strip_edges()
		box.add_child(voice(_note_voice, String(note.get("speaker", ""))))


func _happening() -> void:
	var box := section("")
	var trouble := {}
	for p in society().get("problems", []):
		if int(p["id"]) == int(_g.get("problem", -1)) and int(p["stage"]) in [1, 2]:
			trouble = p
	if not trouble.is_empty():
		var crisis := int(trouble["stage"]) == 2
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 8)
		var sign := UiIcons.view("hunger" if crisis else "warning", 20, ShellTheme.LOSS)
		sign.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
		row.add_child(sign)
		row.add_child(ShellTheme.label("%s: %s" % ["In trouble" if crisis else "Trouble coming", String(trouble.get("kind_name", "want"))],
			ShellTheme.BODY, ShellTheme.LOSS, ShellTheme.bold()))
		box.add_child(row)
		if String(trouble.get("cause", "")) != "":
			box.add_child(para(sentence(String(trouble["cause"]))))
		if String(trouble.get("advice", "")) != "":
			box.add_child(small(sentence(String(trouble["advice"]))))
	var held := float(_g["stores_years"])
	var ahead := float(_g.get("food_year", 1.0))
	if float(_g.get("hunger", 0.0)) > 0.1:
		box.add_child(para("They are going hungry.", ShellTheme.LOSS))
	# What they hold and what they expect are two measures: said apart, each by its own name.
	var enough := "Their food should last the year" if ahead >= 1.0 else "They are short of food for the year"
	box.add_child(para("%s: %s in store, and with what they expect to %s, enough for %s." % [
		enough, Part2Hud.months(held), "harvest" if _g["farming"] else "find", Part2Hud.months(ahead)]))
	var rx: Dictionary = main.sim.get_group_exposure(int(_g["id"]))
	if rx.get("exposed", false):
		var ord_total := float(rx.get("ordinary_total", 0.0))
		var cushion := float(rx.get("cushion_years", 0.0))
		var cushion_text := "Their stores can cushion about %s of ordinary harvests before rations tighten." % Part2Hud.span(cushion) if cushion >= 0.25 else "Their stores have little cushion left if an ordinary harvest falls short."
		box.add_child(para("Without extra rain, ordinary production and trade feed about %s of their %s people. %s" % [
			Part2Hud.num(ord_total), Part2Hud.num(float(_g["population"])), cushion_text], ShellTheme.ACCENT))
		var dw_name := String(rx.get("downwind_harmed_name", ""))
		var dw_loss := float(rx.get("downwind_loss_months", 0.0))
		if dw_name != "" and dw_loss < -1.0:
			box.add_child(small("Downwind, %s lost about %s person-months of food from the drier air." % [
				Game.sentence(dw_name), Part2Hud.num(-dw_loss)], ShellTheme.LOSS))
	elif float(rx.get("weather_downwind_months", 0.0)) < -1.0:
		box.add_child(small("Drier air downwind of recent rain cost them about %s person-months of food." % [
			Part2Hud.num(-float(rx["weather_downwind_months"]))], ShellTheme.LOSS))
	if _lately() != "":
		box.add_child(small(_lately()))
	var said := shell.newest_voice(int(_g["id"])) as Dictionary
	if not said.is_empty() and String(said["text"]).strip_edges() != _note_voice:
		box.add_child(voice(String(said["text"]), "%s, year %d" % [String(said["speaker"]), Game.part2_year(float(said["years"]))]))


# What the last seasons brought them.
func _lately() -> String:
	var parts := PackedStringArray()
	var hungry := int(_g.get("hungry_seasons", 0))
	if hungry > 0:
		parts.append("They have eaten less than they need for %s." % seasons(hungry))
	elif int(society().get("season", 0)) > 0 and float(_g.get("food", 1.0)) >= 0.97:
		parts.append("They ate all they needed last season.")
	if _g["farming"] and not _g.get("first_crop", false) and float(_g.get("last_harvest_ratio", 0.0)) > 0.0:
		parts.append("Their last harvest was %d%% of normal." % roundi(float(_g["last_harvest_ratio"]) * 100.0))
	var rain := float(_g.get("season_rain", 1.0))
	if rain < 0.8 or rain > 1.25:
		parts.append("This season's rain is %d%% of normal." % roundi(rain * 100.0))
	return " ".join(parts)


# Whose place it is.
func _owners() -> void:
	var id := int(_g.get("people", -1))
	var p: Dictionary = main.ui.part2.find_people(id)
	if p.is_empty():
		return
	add_child(choice(Part2Hud.people_name(p), "Their people: how they live, and their neighbours", "", func(): shell.open_people(id)))


func footer() -> Array[Control]:
	if _g.is_empty():
		return []
	var id := int(_g["id"])
	var on: bool = main.follows(1, id)
	var says: Dictionary = main.travel.closer_to_town_says(_g)
	var closer := ShellTheme.button(says["text"], func(): main.travel.closer_to_town(_g))
	closer.disabled = says["off"]
	closer.tooltip_text = says["tip"]
	var out: Array[Control] = [ShellTheme.button("Stop following" if on else "Follow this place", func():
			main.follow(1, id, not on)
			shell.refresh_page()),
		closer]
	return out


# Something the player did here that the game still follows, or has judged.
func _watch() -> void:
	var latest := {}
	for w in society().get("watches", []):
		if int(w["group"]) == int(_g["id"]):
			latest = w
	if latest.is_empty():
		return
	var at := int(latest["state"])
	var end := "%s left" % seasons(int(latest["seasons_left"])) if at == 0 else ""
	var said := String(latest["goal"]) if at == 0 else "%s. %s" % [verdict(latest), latest["outcome"]]
	if receipt(latest) != "":
		said = receipt(latest) + " " + said
	var box := section("What you changed here")
	box.add_child(choice(deed(String(latest["what"]), String(_g.get("place", ""))),
		said, end, func(): shell.open("generations", {})))
	if at == 0:
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 6)
		var running: bool = int(society().get("run_until", 0)) == TimeNote.RESULT and not main.state.get("paused", false)
		row.add_child(ShellTheme.button("Next season   ›", func(): main.sim.run_until(TimeNote.SEASON)))
		var run_btn := ShellTheme.button("Pause" if running else "Run until it shows", func():
			if running:
				main.set_paused(true)
			else:
				shell.wait_for_watch())
		run_btn.tooltip_text = "Pass quiet seasons until this change is judged or a crisis draws attention back."
		row.add_child(run_btn)
		box.add_child(row)


# What they know: what they use, what they leave be and why, and what their trouble drives them to try.
func _ways() -> void:
	var gid := int(_g["id"])
	var w: Dictionary = main.sim.get_place_ways(gid)
	if w.is_empty():
		return
	var used: Array = w.get("used", [])
	var idle: Array = w.get("idle", [])
	var hearing: Array = w.get("hearing", [])
	var box := section("What they know")
	if used.is_empty() and idle.is_empty() and hearing.is_empty() and not w.has("trying_for"):
		box.add_child(para("What every village knows, and no more yet."))
		return
	for e in used.slice(0, 4):
		box.add_child(_way_row(gid, e, true))
	if used.size() > 4:
		box.add_child(more("used_ways", "%d more in use" % (used.size() - 4), func(into: Control):
			for e in used.slice(4):
				into.add_child(_way_row(gid, e, true))))
	if w.has("trying_for"):
		box.add_child(para("They are close to %s." % w["trying"] if w.has("trying") else "They are trying something new."))
		box.add_child(small("What drives them: %s." % w["trying_for"]))
	for h in hearing.slice(0, 2):
		var fp := String(h.get("from_place", ""))
		box.add_child(small("Hearing of %s%s." % [String(h["name"]), " from %s" % fp if fp != "" else ""]))
	for e in idle.slice(0, 3):
		box.add_child(_way_row(gid, e, false))
	if idle.size() > 3:
		box.add_child(more("idle_ways", "%d more known, not used" % (idle.size() - 3), func(into: Control):
			for e in idle.slice(3):
				into.add_child(_way_row(gid, e, false))))


func _way_row(gid: int, e: Dictionary, in_use: bool) -> Control:
	var p := int(e["practice"])
	var aid := int(e.get("annal", -1))
	var yw := Game.part2_year_word()
	var sub := ""
	if in_use:
		var how := String(e.get("how", ""))
		if String(e.get("kind", "")) == "worked_out" and not bool(e.get("here", true)) and String(e.get("place", "")) != "":
			how = "Worked out nearby at %s" % String(e["place"])
		var yr := float(e.get("years", -1.0))
		sub = "%s, %s %d" % [how, yw, Game.part2_year(yr)] if how != "" and yr >= 0.0 else how
	else:
		sub = String(e.get("why", ""))
		var iy := roundi(Game.part2_years(float(e.get("idle_years", 0.0))))
		if iy >= 10:
			sub += " Unused for %s." % Part2Hud.count(iy, yw, yw + "s")
	return choice(sentence(String(e["name"])), sub, "In use" if in_use else "Not used",
		func(): shell.open_way(gid, p, aid), ShellTheme.GAIN if in_use else ShellTheme.MUTED)


func _needs() -> void:
	var ec: Dictionary = main.sim.get_economy(int(_g["id"]))
	if ec.is_empty():
		return
	var pairs: Array = shell.trade_of(int(_g["id"]))
	var short_of: Array = []
	var met: Array = []
	for n in NEEDS:
		var share := float(ec.get(n[0], 1.0))
		(met if share >= MET else short_of).append([n, share])
	short_of.sort_custom(func(x, y): return x[1] < y[1])
	var box := section("What they need")
	for e in short_of:
		var row := VBoxContainer.new()
		row.add_theme_constant_override("separation", 3)
		var share: float = e[1]
		var colour := ShellTheme.LOSS if share < 0.5 else ShellTheme.TEXT
		row.add_child(fact(sentence(shell.good_name(int(e[0][1]))), "none of it met" if share < 0.005 else "%d%% met" % int(round(share * 100.0)), colour))
		row.add_child(meter(share, colour))
		var from := _sellers(pairs, int(e[0][1]))
		row.add_child(small("Bought from %s" % from if from != "" else "No one sells it to them"))
		box.add_child(row)
	var words := PackedStringArray()
	for e in met:
		var from := _sellers(pairs, int(e[0][1]))
		words.append(shell.good_name(int(e[0][1])) + (" (from %s)" % from if from != "" else ""))
	if not words.is_empty():
		box.add_child(small("%s: %s" % ["Met" if not short_of.is_empty() else "All met", ", ".join(words)]))


func _sellers(pairs: Array, good: int) -> String:
	var names := PackedStringArray()
	for p in pairs:
		for f in p["in"]:
			if int(f["good"]) == good and float(f["amount"]) >= 1.0:
				names.append(shell.group_name(int(p["other"])))
	return ", ".join(names.slice(0, 2)) + (" and others" if names.size() > 2 else "")


func _trade() -> void:
	var pairs: Array = shell.trade_of(int(_g["id"]))
	var box := section("Who they trade with")
	if pairs.is_empty():
		box.add_child(small("No open route reaches them."))
		return
	for p in pairs.slice(0, 3):
		box.add_child(_partner(p))
	if pairs.size() > 3:
		box.add_child(more("trade", "%d more" % (pairs.size() - 3), func(into: Control):
			for p in pairs.slice(3):
				into.add_child(_partner(p))))


func _partner(p: Dictionary) -> Control:
	var other := int(p["other"])
	var parts := PackedStringArray()
	if not p["in"].is_empty():
		parts.append("Sends them " + shell.flow_words(p["in"], 2))
	if not p["out"].is_empty():
		parts.append(("takes " if not parts.is_empty() else "Takes ") + shell.flow_words(p["out"], 2))
	return choice(shell.group_name(other), "; ".join(parts), "Route",
		func(): shell.open_route(int(_g["id"]), other, PackedVector3Array(), true))


# The animals they keep, and those they are only beginning to.
func _animals() -> void:
	var kept: Array = main.sim.wildlife_kept(int(_g["id"])).filter(func(k): return k["tame"])
	if kept.is_empty():
		return
	kept.sort_custom(func(a, b): return [not a["bred"], -float(a["stock"])] < [not b["bred"], -float(b["stock"])])
	var box := section("Animals they keep")
	for k in kept.slice(0, 5):
		var words := "For " + ", ".join(k["gives"]) if k["bred"] else "Taken young from the wild, and tame. None are born here"
		if k["bred"] and float(k["lean"]) > 3.0:
			words = "Failing: this land hardly feeds them"
		var i := int(k["index"])
		box.add_child(choice(sentence(String(k["plain"])), words, String(k["line"]) if k["bred"] else "", func():
			shell.open("animal", {"species": i, "people": int(_g.get("people", -1)), "group": int(_g["id"]) if k["bred"] else -1, "near": _g["direction"]})))


func _actions() -> void:
	var box := section("What you can do here")
	var dir: Vector3 = _g["direction"]
	var site: Dictionary = main.sim.resource_site(dir, 0)
	var ec: Dictionary = main.sim.get_economy(int(_g["id"]))
	var weather := 0
	# Weather answers a drought or a flood sooner than any change to the land.
	for p in society().get("problems", []):
		if int(p["id"]) == int(_g.get("problem", -1)) and int(p["stage"]) in [1, 2] and String(p["kind_name"]) in ["drought", "flood"]:
			var tool := 0 if String(p["kind_name"]) == "drought" else 1
			weather += 1
			box.add_child(choice("Send rain" if tool == 0 else "Clear the skies", "Choose where on the map" if main.free_play() else "Choose where on the map. Its price grows with the people it touches", "" if main.free_play() else "%s+ Mana" % Part2Hud.mana_price(main.tool_cost(tool)),
				func(): main.choose_weather(tool, int(_g["id"])), ShellTheme.MANA))
	# A camp beside a larger one has its own forecast, not its neighbour's.
	if int(site.get("group", -1)) != int(_g["id"]):
		for r in site.get("rows", []):
			if r["add"].get("has_food", false):
				r["add"] = main.sim.plan_resource(int(r["kind"]), int(r["good"]), true, dir, 0, 0.0, int(_g["id"]))
	if not main.free_play():
		box.add_child(small("You have %s Mana and %d Acumen." % [Part2Hud.mana_held(float(society().get("mana", 0.0))), int(society().get("acumen", 0))]))
	var picks := suggestions(site, ec, int(_g.get("problem", -1)) >= 0)
	picks = picks.slice(0, 3 if weather == 0 else 2)
	# What can be done now comes before what must wait.
	for can in [true, false]:
		for pick in picks.filter(func(p): return bool(p["plan"].get("affordable", false)) == can):
			box.add_child(plan_choice(pick["plan"], pick["why"], site))
	box.add_child(choice("Any other change to this land", "Forest, ore, salt, fish, soil and wild kinds, given or taken away", "",
		func(): shell.open("land", {"group": int(_g["id"]), "direction": dir})))
	box.add_child(choice("Help its people", "A Great Person born here, a rite or a project. " + ("Choose one to see what it does" if main.free_play() else "Each has its own price"),
		"" if main.free_play() else acumen_from(society()),
		func(): main.ui.part2.open_acumen_at(int(_g["id"]), -1), ShellTheme.ACUMEN if int(society().get("acumen", 0)) >= cheapest(society()) else ShellTheme.LOSS))


# The least any choice costs: what the way in may say as a price (the player's balance is not one).
static func cheapest(so: Dictionary) -> int:
	var least := int(so.get("peace_council_cost", 1))
	for c in so.get("costs", []):
		least = mini(least, int(c))
	return least


static func acumen_from(so: Dictionary) -> String:
	return "From %d Acumen" % cheapest(so)


func plan_choice(plan: Dictionary, why: String, site: Dictionary) -> Control:
	var cost := float(plan.get("cost", 0.0))
	var can: bool = plan.get("affordable", false)
	var b := choice(deed(String(plan["name"]), String(site.get("place", ""))), why if can else why.trim_suffix(".") + ". Not enough Mana yet",
		"" if main.free_play() else "%s Mana" % Part2Hud.mana_price(cost), func(): shell.open("plan", {"plan": plan, "direction": site["direction"], "group": int(args.get("group", -1)), "place": String(site.get("place", ""))}),
		ShellTheme.MANA if can else ShellTheme.LOSS)
	return b


# The changes to the land that bear on what this place lacks, the most telling first:
# [{plan, why}]. The core planned each one; this only chooses which to show first.
static func suggestions(site: Dictionary, ec: Dictionary, troubled: bool) -> Array:
	var out: Array = []
	for r in site.get("rows", []):
		var plan: Dictionary = r["add"]
		if not plan.get("valid", false) or not r.get("natural", false):
			continue
		var weight := 0.0
		var need := ""
		match int(r["kind"]):
			0:
				weight = 0.4 + 3.0 * (1.0 - float(ec.get("timber_met", 1.0)))
				need = _lack(ec, "timber_met", "timber")
			2:
				weight = 3.0 * (1.0 - float(ec.get("salt_met", 1.0)))
				need = _lack(ec, "salt_met", "salt")
			3:
				weight = 0.8 + (0.6 if troubled else 0.0)
			6:
				weight = 1.2 + (2.0 if troubled else 0.0)
			7:
				weight = 0.5
			_:
				continue
		var touched: Array = plan.get("affected", [])
		var why := sentence(String(touched[0]["how"])) if not touched.is_empty() else ""
		if plan.get("has_food", false):   # the forecast knows better than the kind of change does
			why = expected(plan)
			weight += 4.0 * (float(plan["food_after"]) - float(plan["food_before"]))
			if plan.get("hands", false):
				weight *= 0.5
			elif float(plan["food_after"]) - float(plan["food_before"]) < 0.01:
				weight *= 0.1   # it would do nothing for them: anything else says more
		if need != "":
			why = need if why == "" else "%s. %s" % [need, why]
		out.append({"plan": plan, "why": why, "weight": weight})
	out.sort_custom(func(x, y): return x["weight"] > y["weight"])
	return out


# A change's effect on their food, in a line: how much, when, or why not yet.
static func expected(plan: Dictionary) -> String:
	var months := (float(plan["food_after"]) - float(plan["food_before"])) * 12.0
	if months >= 0.25:
		return "About %.1f months more food each, %s" % [months, String(plan["when"])]
	if plan.get("hands", false):
		return "Room to grow: the land would feed %s people, not %s. No more food soon" % [Part2Hud.num(plan["feeds_after"]), Part2Hud.num(plan["feeds_before"])]
	return "Little change to their food"


static func _lack(ec: Dictionary, k: String, good: String) -> String:
	var share := float(ec.get(k, 1.0))
	return "" if share >= MET else "They have %d%% of the %s they need" % [int(round(share * 100.0)), good]
