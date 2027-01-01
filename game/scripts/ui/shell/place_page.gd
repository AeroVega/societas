# Whole-game UI: a settlement dossier split cleanly into Overview (situation,
# food stores vs. expected harvest, active change receipt, and affordable
# interventions above the fold) and Details (needs, people, knowledge, trade,
# and animals). Preserves steady footer and truthful simulation forecasts.
#   args: group (id, -1: only the note), note (optional: what the player came
#   to see, {title, text, voice, speaker, before}), direction
extends ShellPage

# Needs the ledger reports a share met for: [key, good's index].
const NEEDS := [["salt_met", 3], ["timber_met", 4], ["fiber_met", 5], ["wool_met", 14]]
const MET := 0.97
const Cause := preload("res://scripts/ui/cause_readout.gd")
const Watching := preload("res://scripts/ui/watching.gd")
const TOLD := 4          # entries of the record shown about a place that is watched

var _g := {}
var _note_voice := ""


func _tab() -> int:
	return int(opened.get("tab", 0))


func title() -> String:
	if _g.is_empty():
		return String(args.get("note", {}).get("title", "This place"))
	return GameShell.name_of(_g)


func subtitle() -> String:
	if _g.is_empty():
		return ""
	var where := String(_g.get("place", ""))
	var line := "%s people" % Part2Hud.num(float(_g["population"]))
	return line if where == "" or String(_g.get("name", "")) == "" else "%s · %s" % [line, where]


func tabs() -> Array[Control]:
	if _g.is_empty():
		return []
	var out: Array[Control] = []
	var labels := ["Overview", "Details"]
	for i in labels.size():
		var idx := i
		var b := ShellTheme.button(labels[i], func():
			if _tab() != idx:
				opened["tab"] = idx
				shell.refresh_page()
				shell.refit(), "TabButton")
		b.toggle_mode = true
		b.set_pressed_no_signal(_tab() == i)
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		out.append(b)
	return out


func key() -> Array:
	return [_tab(), main.follows(1, int(args.get("group", -1))), society().get("season", 0), society().get("resource_edits", 0), society().get("watches", []).size(),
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
	var watched: bool = not main.can_shape()
	if _tab() == 1:
		_needs()
		_town()
		_industry()
		if not watched:
			_owners()
		_ways()
		if not watched:
			_trade()
		_animals()
		return
	_happening()
	if watched:   # how it came to be and whom it is tied to, where the changes that could be made here would stand
		_told()
		_trade()
		_owners()
		add_child(more("salt_supply", "salt supply", _salt_supply))
		return
	add_child(more("salt_supply", "salt supply", _salt_supply))
	var active_watch := _has_active_watch()
	if active_watch:
		_watch()
	_actions()
	if not active_watch:
		_watch()


func _salt_supply(box: Control) -> void:
	var salt: Dictionary = main.sim.get_salt_reading(int(_g["id"]))
	if salt.is_empty():
		return
	var access := "No source in reach"
	if salt["basin"]:
		access = "Salt basin in reach"
	elif salt["here"]:
		access = "Source here"
	elif int(salt["source"]) >= 0:
		access = "Source next door"
	var local: bool = salt["basin"] or int(salt["source"]) >= 0
	var supply := "%s made\n%s received" % [Cause.salt_units(salt["made"]), Cause.salt_units(salt["received"])]
	if salt["regional"]:
		supply = "Regional estimate"
	box.add_child(Cause.chain([
		["Access now", access, ShellTheme.TEXT if local else ShellTheme.LOSS],
		["Last season", supply, ShellTheme.TEXT],
		["In store now", "%s units" % Cause.salt_units(salt["stock"]), ShellTheme.GOLD_SOFT],
	], false))
	if salt["regional"]:
		box.add_child(small("This community’s supply is estimated from local and regional sources."))
	else:
		box.add_child(small("Last season · %s units used · %s sent" % [
			Cause.salt_units(salt["used"]), Cause.salt_units(salt["sent"])]))
		if salt["buys"]:
			box.add_child(small("They rely on an established supply by trade."))
		elif String(salt["closed_why"]) != "":
			box.add_child(small("Last closed supply route · " + sentence(String(salt["closed_why"])), ShellTheme.LOSS))
		elif local and float(salt["made"]) == 0.0:
			box.add_child(small("A local source can sit idle. Hands, demand and existing supplies determine how much gets made."))
		if salt["basin"]:
			box.add_child(small("Seasonal flooding reduces what they can work from this basin."))
	box.add_child(small("Salt helps preserve food · %d%% of need met last year." % roundi(float(salt["need_met"]) * 100.0)))
	box.add_child(ShellTheme.button("Inspect the land for salt", func():
		shell.open("land", {"group": int(_g["id"]), "direction": _g["direction"]}), "QuietButton"))


# What the record tells of this place, the newest first: each entry opens on its causes.
func _told() -> void:
	var here: Vector3 = _g["direction"]
	var told: Array = main.sim.get_record().filter(func(e):
		return e.get("has_place", false) and (e["direction"] as Vector3).distance_squared_to(here) < 1e-11 and Watching.tells(e))
	var box := section("What happened here")
	if told.is_empty():
		box.add_child(small("Founded in year %d. The record has kept nothing else of it." % Game.part2_year(float(_g.get("founded_years", 0.0)))))
		return
	told.reverse()
	var row := func(into: Control, e: Dictionary) -> void:
		var why := Watching.cause_of(e)
		into.add_child(link_row(Watching.title_of(e), why if why != "" else String(e["text"]), "Year %d" % Game.part2_year(float(e["years"])),
			func(): main.show_record_chain(int(e["id"]))))
	for e in told.slice(0, TOLD):
		row.call(box, e)
	if told.size() > TOLD:
		box.add_child(more("told", "%d older" % (told.size() - TOLD), func(into: Control):
			for e in told.slice(TOLD):
				row.call(into, e)))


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
		var head := "%s: %s" % ["In trouble" if crisis else "Trouble coming", String(trouble.get("kind_name", "want"))]
		var body_parts := PackedStringArray()
		if String(trouble.get("cause", "")) != "":
			body_parts.append(sentence(String(trouble["cause"])))
		if String(trouble.get("advice", "")) != "" and main.can_shape():
			body_parts.append(sentence(String(trouble["advice"])))
		box.add_child(status_banner("hunger" if crisis else "warning", head, "\n".join(body_parts), ShellTheme.LOSS))
	var held := float(_g["stores_years"])
	var ahead := float(_g.get("food_year", 1.0))
	var hungry_now: bool = float(_g.get("hunger", 0.0)) > 0.1
	var ahead_colour := ShellTheme.LOSS if hungry_now or ahead < 1.0 else ShellTheme.TEXT
	var items := [
		["Food in store", Part2Hud.months(held), ShellTheme.LOSS if held < 0.25 else ShellTheme.TEXT],
		["Year ahead", Part2Hud.months(ahead), ahead_colour],
	]
	if _g["farming"] and not _g.get("first_crop", false) and float(_g.get("last_harvest_ratio", 0.0)) > 0.0:
		var hr := roundi(float(_g["last_harvest_ratio"]) * 100.0)
		items.append(["Last harvest", "%d%%" % hr, ShellTheme.LOSS if hr < 80 else ShellTheme.TEXT])
	box.add_child(metric_strip(items))
	var summary := _situation_line(hungry_now, ahead)
	if summary != "":
		box.add_child(small(summary, ShellTheme.LOSS if hungry_now else ShellTheme.MUTED))
	var crafts := float(main.sim.get_economy(int(_g["id"])).get("crafts", 0.0))
	if crafts >= 0.05:
		box.add_child(small("%d in 100 of them live by crafts and trade%s." % [roundi(crafts * 100.0),
			", the rest by their fields" if _g["farming"] else ""]))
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
	var said := shell.newest_voice(int(_g["id"])) as Dictionary
	if not said.is_empty() and String(said["text"]).strip_edges() != _note_voice:
		box.add_child(voice(String(said["text"]), "%s, year %d" % [String(said["speaker"]), Game.part2_year(float(said["years"]))]))


# Concise single-line recent status complementing the food metric strip.
func _situation_line(hungry_now: bool, ahead: float) -> String:
	var parts := PackedStringArray()
	if hungry_now:
		parts.append("Going hungry now.")
	elif ahead < 1.0:
		parts.append("Short of food for the year ahead.")
	var hungry := int(_g.get("hungry_seasons", 0))
	if hungry > 0:
		parts.append("Short rations for %s." % seasons(hungry))
	elif int(society().get("season", 0)) > 0 and float(_g.get("food", 1.0)) >= 0.97:
		parts.append("Ate well last season.")
	var rain := float(_g.get("season_rain", 1.0))
	if rain < 0.8 or rain > 1.25:
		parts.append("Rain this season: %d%% of normal." % roundi(rain * 100.0))
	return " ".join(parts)


# Whose place it is.
func _owners() -> void:
	var id := int(_g.get("people", -1))
	var p: Dictionary = main.ui.part2.find_people(id)
	var box := section("History & people")
	var gid := int(_g["id"])
	box.add_child(link_row("Explore history in Atlas", "Origins, daughter settlements and recorded timeline", "Atlas",
		func(): shell.open_atlas("settlement", gid), ShellTheme.GOLD_SOFT))
	if not p.is_empty():
		box.add_child(link_row(Part2Hud.people_name(p), "How they live, and their neighbours", "", func(): shell.open_people(id)))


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


func _has_active_watch() -> bool:
	for w in society().get("watches", []):
		if int(w["group"]) == int(_g["id"]) and int(w["state"]) == 0:
			return true
	return false


# Something the player did here that the game still follows, or has judged.
func _watch() -> void:
	var latest := {}
	for w in society().get("watches", []):
		if int(w["group"]) == int(_g["id"]):
			latest = w
	if latest.is_empty():
		return
	var at := int(latest["state"])
	var end := "%s left" % seasons(int(latest["seasons_left"])) if at == 0 else verdict(latest)
	var said := String(latest["goal"]) if at == 0 else String(latest["outcome"])
	if receipt(latest) != "":
		said = receipt(latest) + " " + said
	var box := section("Your change here")
	if at == 0:
		box.add_child(focus_choice(deed(String(latest["what"]), String(_g.get("place", ""))),
			said, end, func(): shell.open("generations", {}), ShellTheme.ACCENT))
		ChronicleDecision.add_outcome_links(box, main, int(_g["id"]), float(latest.get("began", -1.0)), int(latest.get("record", -1)), true)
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
	else:
		box.add_child(link_row(deed(String(latest["what"]), String(_g.get("place", ""))),
			said, end, func(): shell.open("generations", {}), verdict_colour(latest)))
		ChronicleDecision.add_outcome_links(box, main, int(_g["id"]), float(latest.get("began", -1.0)), int(latest.get("record", -1)), false)


# Water, sickness and power (the technology web's seventh phase): only what there is to say. A village
# with water enough, no works, no sickness in memory and nothing that turns has no section.
func _town() -> void:
	var t: Dictionary = main.sim.get_place_ways(int(_g["id"])).get("town", {})
	if t.is_empty():
		return
	var lines: Array[String] = []
	var supply := float(t["supply"])
	var clean := float(t["clean"])
	if supply < 0.9:
		lines.append("Short of water: about %d in every 10 of what they need comes to hand." % clampi(roundi(supply * 10.0), 0, 9))
	if clean < 0.8:
		lines.append("Their water is foul: there are too many people for their drains to carry everything off." if t.has("drains_for")
			else "Their water is foul: the waste of so many people gets into it.")
	elif supply >= 0.9 and (t.has("wells_for") or t.has("drains_for")):
		lines.append("Water enough, and clean.")
	if t.has("wells_for"):
		var falling := ", and are falling in for want of timber or hands" if float(t["wells"]) < 0.7 else ""
		lines.append("Their wells water about %s%s." % [Part2Hud.count(int(t["wells_for"]), "person", "people"), falling])
	if t.has("drains_for"):
		var choked := ", and are choking up for want of hands" if float(t["drains"]) < 0.7 else ""
		lines.append("Guarded springs and drains serve about %s%s." % [Part2Hud.count(int(t["drains_for"]), "person", "people"), choked])
	for e in t["sickness"]:
		var ago := float(e["years_ago"])
		var sick := String(e["name"])
		var when := "%s took hold here this past year" % sick if ago < 1.5 else "%s struck here %d years ago, and they remember it" % [sick, roundi(ago)]
		var from := String(e.get("from_place", ""))
		if from != "":
			when += ". It rose among them" if bool(e.get("rose_here", false)) else ". It began at %s" % from
		lines.append(when.left(1).to_upper() + when.substr(1) + ".")
	if bool(t["shut"]):
		lines.append("Their gates are shut against sickness: no one comes to trade until it passes.")
	var drive := String(t["drive"])
	if drive != "":
		var mill := "water mill" if drive == "water" else "windmill"
		if float(t["power"]) >= 0.15:
			lines.append("A %s turns here and grinds for them, so hands are free for other work." % mill)
		elif String(t["mill_idle"]) != "":
			lines.append("Their %s stands idle: %s." % [mill, t["mill_idle"]])
	if t.has("furnace"):
		if bool(t["furnace"]):
			lines.append("Their kilns and furnaces are lit.")
		elif String(t["furnace_idle"]) != "":
			lines.append("Their furnaces are cold: %s." % t["furnace_idle"])
	if float(t["lift"]) >= 0.15:
		lines.append("Wheels lift river water to their fields.")
	if float(t["pump"]) >= 0.15:
		lines.append("Pumps keep the water out of their mine workings.")
	if lines.is_empty():
		return
	var box := section("Water, health and power")
	for line in lines:
		box.add_child(small(line))


# Workshops, engines, lines and ships (the technology web's eighth phase): what goes in, what comes of
# it and where it goes, as one chain; then what stops it, and what has happened to it.
func _industry() -> void:
	var t: Dictionary = main.sim.get_place_ways(int(_g["id"])).get("industry", {})
	if t.is_empty():
		return
	var lines: Array[String] = []
	var makes := String(t["makes"])
	if bool(t["open"]):
		var comes: Array[String] = []
		for n in t["needs"]:
			var from: PackedStringArray = n["from"]
			comes.append("%s (%s)" % [n["good"], "from " + ", ".join(from) if not from.is_empty() else "their own"])
		var buyers: PackedStringArray = t["buyers"]
		var chain := " + ".join(comes) if not comes.is_empty() else "what they have"
		chain += "  →  workshops, driven by %s  →  %s" % [t["drive"], makes]
		if not buyers.is_empty():
			chain += "  →  " + ", ".join(buyers)
		lines.append(chain)
		if int(t["hands"]) > 0:
			lines.append("%s at the benches. In a year they make what %s use." % [
				Part2Hud.count(int(t["hands"]), "person works", "people work"),
				Part2Hud.count(roundi(float(t["made"]) / 0.5), "person", "people")])
		if String(t["why"]) != "":
			lines.append("Idle or short of work: %s." % t["why"])
	elif not (t["history"] as Array).is_empty():
		lines.append("Their workshops are gone.")
	for n in t["needs"]:
		for cut in n["cut"]:
			lines.append("No more %s from %s." % [n["good"], cut])
	if int(t["engines"]) > 0:
		lines.append("Their engines burn fuel and run." if float(t["steam"]) > 0.1
			else "Their engines stand cold: without fuel, water, iron to mend them and work to do, they do nothing.")
	for l in t["lines"]:
		if bool(l["running"]):
			lines.append("A line runs to %s: trains carried %s last year." % [l["to"], Part2Hud.count(roundi(float(l["carried"])), "load")])
		else:
			lines.append("The line to %s lies idle: %s." % [l["to"], l["why"]])
	if bool(t["sailing"]):
		lines.append("Steamers put out from here, whatever the wind.")
	elif float(t["fleet"]) > 0.0:
		lines.append("Their steamers are laid up: %s." % t["fleet_why"])
	for h in t["history"]:
		var ago := roundi(float(h["years_ago"]))
		lines.append("%s: %s." % ["This year" if ago < 1 else "%d years ago" % ago, h["text"]])
	if lines.is_empty():
		return
	var box := section("Workshops and works")
	for line in lines:
		box.add_child(small(line))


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
	var loans: Array = w.get("loans", [])
	if used.is_empty() and idle.is_empty() and hearing.is_empty() and loans.is_empty() and not w.has("trying_for") and not w.has("forgotten"):
		box.add_child(small("What every village knows, and no more yet."))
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
	if w.has("keepers"):
		box.add_child(small("%s here are fed to remember and teach, and grow no food." % Part2Hud.count(int(w["keepers"]), "person", "people")))
	for l in loans.slice(0, 3):
		var fed := Part2Hud.count(int(l["people_fed"]), "person", "people")
		var other: String = shell.group_name(int(l["other"]))
		box.add_child(small("Owes %s food for %s for a season, to be given back after a harvest." % [other, fed] if bool(l["owes"])
			else "%s owes them food for %s for a season." % [other, fed]))
	if w.has("forgotten"):
		box.add_child(small("Once known here and forgotten: %s." % ", ".join(w["forgotten"])))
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
	return link_row(sentence(String(e["name"])), sub, "In use" if in_use else "Not used",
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
	return link_row(shell.group_name(other), "; ".join(parts), "Route",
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
		box.add_child(link_row(sentence(String(k["plain"])), words, String(k["line"]) if k["bred"] else "", func():
			shell.open("animal", {"species": i, "people": int(_g.get("people", -1)), "group": int(_g["id"]) if k["bred"] else -1, "near": _g["direction"]})))


func _actions() -> void:
	var bal := "" if main.free_play() else "%s Mana · %d Acumen" % [Part2Hud.mana_held(float(society().get("mana", 0.0))), int(society().get("acumen", 0))]
	var box := section_headed("What you can do here", bal, ShellTheme.ACCENT)
	var dir: Vector3 = _g["direction"]
	var site: Dictionary = main.sim.resource_site(dir, 0)
	var ec: Dictionary = main.sim.get_economy(int(_g["id"]))
	var weather := 0
	# Weather answers a drought or a flood sooner than any change to the land.
	for p in society().get("problems", []):
		if int(p["id"]) == int(_g.get("problem", -1)) and int(p["stage"]) in [1, 2] and String(p["kind_name"]) in ["drought", "flood"]:
			var tool := 0 if String(p["kind_name"]) == "drought" else 1
			weather += 1
			box.add_child(focus_choice("Send rain" if tool == 0 else "Clear the skies",
				"Choose where on the map" if main.free_play() else "Choose where on the map · price grows with people touched",
				"" if main.free_play() else "%s+ Mana" % Part2Hud.mana_price(main.tool_cost(tool)),
				func(): main.choose_weather(tool, int(_g["id"])), ShellTheme.MANA))
	# A camp beside a larger one has its own forecast, not its neighbour's.
	if int(site.get("group", -1)) != int(_g["id"]):
		for r in site.get("rows", []):
			if r["add"].get("has_food", false):
				r["add"] = main.sim.plan_resource(int(r["kind"]), int(r["good"]), true, dir, 0, 0.0, int(_g["id"]))
	var picks := suggestions(site, ec, int(_g.get("problem", -1)) >= 0)
	picks = picks.slice(0, 3 if weather == 0 else 2)
	# What can be done now comes before what must wait.
	for can in [true, false]:
		for pick in picks.filter(func(p): return bool(p["plan"].get("affordable", false)) == can):
			box.add_child(plan_choice(pick["plan"], pick["why"], site))
	box.add_child(link_row("More land changes", "Forest, ore, salt, fish, soil and wild kinds", "",
		func(): shell.open("land", {"group": int(_g["id"]), "direction": dir})))
	if not main.managing():
		return
	var ac_plan := ChronicleCatalogue.acumen_plan(main, society(), _g)
	var ac_ready := (ac_plan["ready"] as Array).size()
	var ac_sub := "%d fitting choices ready here · Great People, rites and projects" % ac_ready if ac_ready > 0 else (
		"Early rites and Great People · %s" % ChronicleCatalogue.earn_acumen_hint(society()) if not main.free_play() and int(society().get("acumen", 0)) == 0 else "Great People, rites and projects")
	box.add_child(link_row("Help its people", ac_sub,
		"" if main.free_play() else acumen_from(society()),
		func(): main.ui.part2.open_acumen_at(int(_g["id"]), -1),
		ShellTheme.ACUMEN if int(society().get("acumen", 0)) >= cheapest(society()) else ShellTheme.LOSS))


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
	return choice(deed(String(plan["name"]), String(site.get("place", ""))),
		why if can else why.trim_suffix(".") + " · Not enough Mana yet",
		"" if main.free_play() else "%s Mana" % Part2Hud.mana_price(cost),
		func(): shell.open("plan", {"plan": plan, "direction": site["direction"], "group": int(args.get("group", -1)), "place": String(site.get("place", ""))}),
		ShellTheme.MANA if can else ShellTheme.LOSS)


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
