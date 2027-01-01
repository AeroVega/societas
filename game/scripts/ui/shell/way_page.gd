# Whole-game UI: one practice at one place (technology web, phase 2).
# Answers why here, why not here, how it got here (with a lit trail on the map),
# and what followed from it.
#   args: group (id, or -1 for a historical annal), practice (int), annal (optional id)
extends ShellPage

var _w := {}


func title() -> String:
	if _w.is_empty():
		return "What they know"
	return sentence(String(_w.get("name", "")))


func subtitle() -> String:
	if _w.is_empty():
		return ""
	var parts := PackedStringArray()
	var where := String(_w.get("place", ""))
	if where != "":
		parts.append("At " + where)
	var st := String(_w.get("status", ""))
	match st:
		"using":
			parts.append("in use")
		"taking_up":
			parts.append("taking it up")
		"refused":
			parts.append("known, not used")
		"lapsed":
			parts.append("lapsed")
		"lost":
			parts.append("forgotten")
	var word := String(_w.get("word", ""))
	if word != "":
		parts.append("called “%s”" % word)
	return " · ".join(parts)


func key() -> Array:
	return [society().get("season", 0), int(args.get("group", -1)), int(args.get("practice", -1)), int(args.get("annal", -1))]


func marks() -> Array:
	if _w.is_empty():
		return []
	var out: Array = []
	var chain: Array = _w.get("chain", [])
	for hop in chain:
		var yr := float(hop.get("years", -1.0))
		var label := String(hop.get("place", ""))
		if yr >= 0.0:
			label = "%s (%d)" % [label, Game.part2_year(yr)]
		var gid := int(hop.get("group", -1))
		if gid >= 0:
			out.append({"group": gid, "name": label})
		else:
			var dir: Vector3 = hop.get("direction", Vector3.ZERO)
			if dir != Vector3.ZERO:
				out.append({"direction": dir, "name": label})
	if out.is_empty():
		var gid := int(_w.get("group", -1))
		if gid >= 0:
			out.append({"group": gid, "name": String(_w.get("place", ""))})
		else:
			var dir: Vector3 = _w.get("direction", Vector3.ZERO)
			if dir != Vector3.ZERO:
				out.append({"direction": dir, "name": String(_w.get("place", ""))})
	return out


func lit_path() -> PackedVector3Array:
	return _w.get("path", PackedVector3Array())


func build() -> void:
	_w = main.sim.get_way_story(int(args.get("group", -1)), int(args.get("practice", -1)), int(args.get("annal", -1)))
	if not _w.get("valid", false):
		add_child(para("Nothing is recorded of this here yet."))
		return
	_about()
	_why_not()
	_why_here()
	_how_it_got_here()
	_what_followed()


func _about() -> void:
	var box := section("")
	box.add_child(para(String(_w.get("does", ""))))
	var word := String(_w.get("word", ""))
	if word != "":
		var wf := String(_w.get("word_from", ""))
		var who := String(_w.get("people_name", "Their people"))
		box.add_child(small("%s call it “%s”%s." % [sentence(who), word, ", %s's word" % wf if wf != "" else ""]))


func _why_not() -> void:
	var st := String(_w.get("status", ""))
	var why := String(_w.get("why_not", ""))
	if st == "using" or (why == "" and st != "refused" and st != "lapsed" and st != "lost"):
		return
	var box := section("Why not here")
	if why != "":
		box.add_child(para(why, ShellTheme.TEXT if st == "taking_up" else ShellTheme.SPOKEN))
	var idle_years := float(_w.get("idle_years", 0.0))
	var idle_since := float(_w.get("idle_since", -1.0))
	if idle_years >= 1.0 and idle_since >= 0.0:
		var yw := Game.part2_year_word()
		box.add_child(small("Known here without use for %s (since %s %d)." % [
			Part2Hud.count(roundi(Game.part2_years(idle_years)), yw, yw + "s"), yw, Game.part2_year(idle_since)]))
	if bool(_w.get("refusal_recorded", false)):
		box.add_child(small("Remembered in the annals: a century of knowing it without taking it up."))
	var lapsed_y := float(_w.get("lapsed_years", -1.0))
	if lapsed_y >= 0.0:
		var lwhy := String(_w.get("lapsed_why", ""))
		box.add_child(small("Last fell out of use among %s in %s %d%s" % [
			String(_w.get("people_name", "them")), Game.part2_year_word(), Game.part2_year(lapsed_y),
			": " + lwhy if lwhy != "" else "."]))


func _why_here() -> void:
	var kind := String(_w.get("here_kind", ""))
	var how := String(_w.get("here_how", ""))
	var route_by := String(_w.get("route_by", ""))
	var causes: PackedStringArray = _w.get("causes", PackedStringArray())
	var rests: Array = _w.get("rests", [])
	if how == "" and route_by == "" and causes.is_empty() and rests.is_empty():
		return
	var box := section("Why here")
	var hy := float(_w.get("here_years", -1.0))
	var yw := Game.part2_year_word()
	if kind == "worked_out" or kind == "stimulus":
		if how != "":
			var head := how
			if kind == "worked_out" and not bool(_w.get("here_at_place", true)) and String(_w.get("origin_place", "")) != "":
				head = "Worked out nearby at %s" % String(_w["origin_place"])
			box.add_child(para("%s%s." % [head, ", %s %d" % [yw, Game.part2_year(hy)] if hy >= 0.0 else ""]))
		if route_by != "":
			box.add_child(para(route_by, ShellTheme.SPOKEN))
		if not causes.is_empty():
			box.add_child(small("Driven by: %s." % ", ".join(causes)))
	else:
		if how != "":
			box.add_child(para("%s%s." % [how, ", %s %d" % [yw, Game.part2_year(hy)] if hy >= 0.0 else ""]))
		var fits := String(_w.get("fits", ""))
		if String(_w.get("status", "")) == "using" and fits != "":
			box.add_child(small("Why it suits this place: %s." % fits))
		var orig := String(_w.get("origin_place", ""))
		var oy := float(_w.get("origin_years", -1.0))
		if route_by != "":
			var head := "First worked out at %s (%s %d): " % [orig, yw, Game.part2_year(oy)] if orig != "" and oy >= 0.0 else "How it first arose: "
			box.add_child(small(head + route_by))
	for r in rests:
		var before := roundi(Game.part2_years(float(r.get("years_before", 0.0))))
		var sub := "At %s since %s %d" % [String(r["place"]), yw, Game.part2_year(float(r["years"]))]
		if before >= 1:
			sub += " (%s earlier)" % Part2Hud.count(before, yw, yw + "s")
		var rg := int(r["group"])
		var rp := int(r["practice"])
		var ra := int(r["annal"])
		box.add_child(choice("Rested on %s" % String(r["name"]), sub, "Trace", func(): shell.open_way(rg, rp, ra)))


func _how_it_got_here() -> void:
	var chain: Array = _w.get("chain", [])
	if chain.size() < 2 and bool(_w.get("here_at_place", true)):
		return
	if chain.is_empty():
		return
	var box := section("How it got here")
	var yw := Game.part2_year_word()
	var my_group := int(_w.get("group", -1))
	for i in chain.size():
		var hop: Dictionary = chain[i]
		var yr := float(hop.get("years", -1.0))
		var end := "%s %d" % [yw.capitalize(), Game.part2_year(yr)] if yr >= 0.0 else "Here"
		var who := String(hop.get("people", ""))
		var lbl := String(hop.get("label", ""))
		var sub := "%s · %s" % [lbl, who] if who != "" and lbl != "" else (lbl if lbl != "" else who)
		var hg := int(hop.get("group", -1))
		var hdir: Vector3 = hop.get("direction", Vector3.ZERO)
		var hplace := String(hop.get("place", ""))
		box.add_child(choice(hplace, sub, end, func():
			if hg >= 0 and hg != my_group:
				shell.open_place(hg, true)
			elif hdir != Vector3.ZERO:
				main.travel.to_land(hdir, hplace, 450.0)))


func _what_followed() -> void:
	var regions := int(_w.get("spread_regions", 0))
	var peoples := int(_w.get("spread_peoples", 0))
	var span := float(_w.get("spread_span", 0.0))
	var children: Array = _w.get("children", [])
	var enabled: Array = _w.get("enabled", [])
	var lapses: Array = _w.get("lapses", [])
	if regions == 0 and children.is_empty() and enabled.is_empty() and lapses.is_empty():
		return
	var box := section("What followed")
	var yw := Game.part2_year_word()
	if regions > 0:
		var line := "Spread from here to %s" % Part2Hud.count(regions, "other region", "other regions")
		if peoples > 0:
			line += " (and %s)" % Part2Hud.count(peoples, "other people", "other peoples")
		var sy := roundi(Game.part2_years(span))
		if sy >= 1:
			line += " over %s" % Part2Hud.count(sy, yw, yw + "s")
		box.add_child(para(line + "."))
	for en in enabled:
		var eg := int(en["group"])
		var ep := int(en["practice"])
		var ea := int(en["annal"])
		box.add_child(choice("Made possible: %s" % String(en["name"]),
			"At %s (%s)" % [String(en["place"]), String(en["people"])],
			"%s %d" % [yw.capitalize(), Game.part2_year(float(en["years"]))],
			func(): shell.open_way(eg, ep, ea), ShellTheme.GAIN))
	if not children.is_empty():
		var show_children := func(into: Control, items: Array):
			for ch in items:
				var cg := int(ch["group"])
				var ca := int(ch["annal"])
				var cp := int(_w["practice"])
				into.add_child(choice(String(ch["place"]), String(ch["label"]),
					"%s %d" % [yw.capitalize(), Game.part2_year(float(ch["years"]))],
					func(): shell.open_way(cg, cp, ca)))
		show_children.call(box, children.slice(0, 3))
		if children.size() > 3:
			box.add_child(more("spread", "%d more places reached directly" % (children.size() - 3),
				func(into: Control): show_children.call(into, children.slice(3))))
	if not lapses.is_empty():
		var show_lapses := func(into: Control, items: Array):
			for lp in items:
				var kind_s: String = {"lapsed": "Fell out of use", "lost": "Forgotten"}.get(String(lp["kind"]), "Refused for a century")
				into.add_child(small("%s at %s (%s %d): %s" % [
					kind_s, String(lp["place"]), yw, Game.part2_year(float(lp["years"])), String(lp["why"])]))
		show_lapses.call(box, lapses.slice(0, 2))
		if lapses.size() > 2:
			box.add_child(more("lapses", "%d more lapses or refusals" % (lapses.size() - 2),
				func(into: Control): show_lapses.call(into, lapses.slice(2))))


func footer() -> Array[Control]:
	if not _w.get("valid", false):
		return []
	var out: Array[Control] = []
	var path: PackedVector3Array = _w.get("path", PackedVector3Array())
	if path.size() >= 2:
		out.append(ShellTheme.button("Frame the trail", _frame_trail))
	var p := int(_w.get("practice", -1))
	if p >= 0:
		out.append(ShellTheme.button("Knowledge map", func():
			main.knowledge_shown = p
			main.set_overlay(Globe.KNOWLEDGE)
			if path.size() >= 2:
				_frame_trail()))
	return out


func _frame_trail() -> void:
	var path: PackedVector3Array = _w.get("path", PackedVector3Array())
	if path.size() < 2:
		return
	var a := path[0].normalized()
	var b := path[path.size() - 1].normalized()
	var mid := a.slerp(b, 0.5).normalized()
	var span := a.angle_to(b)
	for pt in path:
		span = maxf(span, mid.angle_to(pt.normalized()) * 2.0)
	main.travel.over(mid, clampf(span * 1.4, 0.04, 0.55))
