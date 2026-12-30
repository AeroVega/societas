# Legible Chronicles decision loop:
# One community -> Need & Purpose -> Forecast -> Intervention ->
# Residents' response -> Historical outcome.
# Built from real simulation data only; never invents needs or forces actions.
class_name ChronicleDecision
extends RefCounted

const PlacePageScript := preload("res://scripts/ui/shell/place_page.gd")
const GenerationsScript := preload("res://scripts/ui/shell/generations_page.gd")


# Finds the most recent real resident voice and any remembered story (myth)
# associated with a community since `since_years` (or for `record_id`).
static func resident_response(main: Node, group_id: int, since_years := -1.0, record_id := -1) -> Dictionary:
	var so: Dictionary = main.state.get("society", {})
	var best_voice := {}
	if group_id >= 0:
		for v in main.sim.get_voices():
			if int(v.get("group", -1)) != group_id:
				continue
			var vy := float(v.get("years", 0.0))
			if since_years >= 0.0 and vy < since_years - 0.05:
				continue
			if best_voice.is_empty() or vy > float(best_voice.get("years", -1.0)):
				best_voice = v
	var myth := ""
	if record_id >= 0:
		for m in so.get("myths", []):
			if int(m.get("act_record", -1)) == record_id:
				myth = String(m.get("title", ""))
				break
	return {"voice": best_voice, "myth": myth}


# Appends real residents' response (voice + remembered story) and a direct link
# to the causal Record entry into `parent`. Used on World, Place, and Generations.
static func add_outcome_links(parent: Control, main: Node, group_id: int, since_years: float, record_id: int, is_open := false) -> void:
	var resp := resident_response(main, group_id, since_years, record_id)
	var v: Dictionary = resp["voice"]
	if not v.is_empty():
		var who := "%s, year %d" % [String(v.get("speaker", "A resident")), Game.part2_year(float(v.get("years", 0.0)))]
		parent.add_child(ShellPage.voice(String(v.get("text", "")), who))
		if bool(v.get("misleading", false)) and bool(v.get("resolved", false)) and String(v.get("truth", "")) != "":
			parent.add_child(ShellPage.small("What really happened: " + String(v["truth"]), ShellTheme.LOSS))
	elif is_open:
		parent.add_child(ShellPage.small("Residents' response: none recorded yet. Let a season pass to hear how they react."))
	var myth := String(resp["myth"])
	if myth != "":
		parent.add_child(ShellPage.small("Remembered by the people: “%s”" % myth, ShellTheme.ACCENT))
	if record_id >= 0:
		var link := ShellTheme.button("See historical outcome in The Record", func(): main.show_record_chain(record_id), "QuietButton")
		link.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
		link.accessibility_name = "See historical outcome in The Record"
		parent.add_child(link)


# Chooses ONE focus for Chronicles right now from real simulation state:
#   kind == "active_watch": an unfolding intervention being followed
#   kind == "settled_watch": a recently judged intervention (within 2 years)
#   kind == "decision": one community with a legible need, purpose, and forecast
static func current_focus(main: Node) -> Dictionary:
	var so: Dictionary = main.state.get("society", {})
	var now_years := float(main.state.get("era_years", 0.0))
	var watches: Array = so.get("watches", [])
	# 1. Active intervention being followed — finish the loop first.
	for i in range(watches.size() - 1, -1, -1):
		var w: Dictionary = watches[i]
		if int(w.get("state", 0)) == 0:
			return {"kind": "active_watch", "watch": w, "group": main.sim.get_group(int(w.get("group", -1)))}
	# 2. Recently judged intervention (within 2 years) — show residents' response & outcome.
	for i in range(watches.size() - 1, -1, -1):
		var w: Dictionary = watches[i]
		var judged := float(w.get("judged", -1.0))
		if int(w.get("state", 0)) != 0 and judged >= 0.0 and now_years - judged <= 2.0:
			return {"kind": "settled_watch", "watch": w, "group": main.sim.get_group(int(w.get("group", -1)))}
	# 3. Otherwise pick ONE living community that offers the clearest decision right now.
	var groups: Array = main.groups()
	if groups.is_empty():
		return {}
	var chosen := _pick_community(main, so, groups)
	if chosen.is_empty():
		return {}
	return _build_decision(main, so, chosen)


static func _pick_community(main: Node, so: Dictionary, groups: Array) -> Dictionary:
	# Priority A: worst active problem (crisis > warning, larger population first).
	var troubles: Array = so.get("problems", []).filter(func(p): return int(p["stage"]) in [1, 2] and int(p.get("quiet", 0)) == 0)
	if not troubles.is_empty():
		troubles.sort_custom(func(a, b): return [int(a["stage"]), float(a["people"])] > [int(b["stage"]), float(b["people"])])
		var pid := int(troubles[0]["id"])
		var best := {}
		for g in main.sim.get_trouble_groups():
			if int(g.get("problem", -1)) == pid and (best.is_empty() or float(g["population"]) > float(best["population"])):
				best = g
		if not best.is_empty():
			return best
	# Priority B: community with lowest food outlook / stores (or unmet local need).
	var best: Dictionary = groups[0]
	var best_score := _community_priority(best)
	for g in groups:
		var sc := _community_priority(g)
		if sc < best_score:
			best = g
			best_score = sc
	return best


static func _community_priority(g: Dictionary) -> float:
	var hunger := float(g.get("hunger", 0.0))
	var ahead := float(g.get("food_year", 1.0))
	var stores := float(g.get("stores_years", 0.0))
	return ahead * 2.0 + stores - hunger * 4.0


static func _build_decision(main: Node, so: Dictionary, g: Dictionary) -> Dictionary:
	var gid := int(g["id"])
	var who := GameShell.name_of(g)
	var stores := float(g.get("stores_years", 0.0))
	var ahead := float(g.get("food_year", 1.0))
	var hungry_now := float(g.get("hunger", 0.0)) > 0.1
	var trouble := {}
	for p in so.get("problems", []):
		if int(p["id"]) == int(g.get("problem", -1)) and int(p["stage"]) in [1, 2]:
			trouble = p
			break
	var ec: Dictionary = main.sim.get_economy(gid)
	var unmet_label := ""
	var unmet_share := 1.0
	for n in PlacePageScript.NEEDS:
		var share := float(ec.get(n[0], 1.0))
		if share < PlacePageScript.MET and share < unmet_share:
			unmet_share = share
			unmet_label = main.ui.shell.good_name(int(n[1]))

	# Need & Purpose in plain words from real readings.
	var need := ""
	var purpose := ""
	if not trouble.is_empty():
		var kind_name := Game.sentence(String(trouble.get("kind_name", "trouble")))
		var cause := String(trouble.get("cause", "")).strip_edges()
		need = "%s (%s)" % [kind_name, cause] if cause != "" else kind_name
		purpose = "Check a free forecast before spending Mana so you know whether acting helps %s or harms downwind neighbours." % who
	elif hungry_now or ahead < 1.0:
		need = "Food is tight (%s in store, %s expected ahead)." % [Part2Hud.months(stores), Part2Hud.months(ahead)]
		purpose = "Compare a weather or land forecast against its Mana cost to shore up food before hunger deepens."
	elif stores < 0.25:
		need = "Thin food cushion (%s in store, %s expected ahead)." % [Part2Hud.months(stores), Part2Hud.months(ahead)]
		purpose = "A lean season could squeeze them quickly. Check whether a nearby food or resource change adds meaningful yield."
	elif unmet_label != "":
		need = "Food is steady (%s ahead), but they have %d%% of the %s they need." % [
			Part2Hud.months(ahead), roundi(unmet_share * 100.0), unmet_label]
		purpose = "Strengthening local %s or opening trade can ease the shortage without rushing a weather cast." % unmet_label
	else:
		need = "Steady for now (%s in store, %s expected ahead)." % [Part2Hud.months(stores), Part2Hud.months(ahead)]
		purpose = "You do not have to spend every season. Compare a forecast or let time run to save Mana for a harder year."

	# Real simulation forecast via food_advice + site suggestions + ready Acumen.
	var advice: Dictionary = main.sim.food_advice(gid)
	var site: Dictionary = main.sim.resource_site(g["direction"], 0)
	if int(site.get("group", -1)) != gid:
		for r in site.get("rows", []):
			if r["add"].get("has_food", false):
				r["add"] = main.sim.plan_resource(int(r["kind"]), int(r["good"]), true, g["direction"], 0, 0.0, gid)
	var picks: Array = PlacePageScript.suggestions(site, ec, not trouble.is_empty())
	var best_land := {}
	for pick in picks:
		var plan: Dictionary = pick["plan"]
		if bool(plan.get("affordable", false)):
			var food_gain := (float(plan.get("food_after", 0.0)) - float(plan.get("food_before", 0.0))) * 12.0
			if food_gain >= 0.25 or String(pick.get("why", "")).contains("% of the"):
				best_land = pick
				break

	var ac_plan := ChronicleCatalogue.acumen_plan(main, so, g)
	var best_acumen := {}
	if not (ac_plan["ready"] as Array).is_empty():
		best_acumen = ac_plan["ready"][0]

	var forecast_text := String(advice.get("say", "")).strip_edges()
	var rain_helps: bool = bool(advice.get("valid", false)) and bool(advice.get("rain_helps", false))
	var rain_can: bool = rain_helps and (bool(advice.get("rain_affordable", false)) or main.free_play())
	var action := {}
	if rain_can:
		action = {
			"kind": "rain",
			"title": "Preview rain at %s" % who,
			"detail": "Free forecast before casting · shows downwind effect too",
			"cost": "" if main.free_play() else "%s+ Mana" % Part2Hud.mana_price(float(advice.get("rain_cost", 10.0))),
			"affordable": true,
		}
	elif not best_land.is_empty():
		var lp: Dictionary = best_land["plan"]
		var deed_name := ShellPage.deed(String(lp["name"]), String(site.get("place", "")))
		var why_line := String(best_land.get("why", ""))
		if why_line != "":
			forecast_text = why_line
		action = {
			"kind": "land",
			"title": "Preview: %s" % deed_name,
			"detail": "Inspect exact before/after, goal and cost before spending",
			"cost": "" if main.free_play() else "%s Mana" % Part2Hud.mana_price(float(lp.get("cost", 0.0))),
			"affordable": bool(lp.get("affordable", false)) or main.free_play(),
			"plan": lp,
			"site": site,
		}
	elif not best_acumen.is_empty():
		action = {
			"kind": "acumen",
			"title": "Consider %s" % String(best_acumen["name"]),
			"detail": String(best_acumen["line"]),
			"cost": "" if main.free_play() else "%d Acumen" % int(best_acumen["price"]),
			"affordable": true,
			"choice": int(best_acumen["choice"]),
		}
	elif rain_helps:
		action = {
			"kind": "rain",
			"title": "Preview rain at %s" % who,
			"detail": "Needs %s Mana to cast (you have %s)" % [Part2Hud.mana_price(float(advice.get("rain_cost", 10.0))), Part2Hud.mana_held(float(so.get("mana", 0.0)))],
			"cost": "" if main.free_play() else "%s+ Mana" % Part2Hud.mana_price(float(advice.get("rain_cost", 10.0))),
			"affordable": false,
		}
	elif advice.get("valid", false) and advice.has("other"):
		var op: Dictionary = advice["other"]
		var deed_name := ShellPage.deed(String(op["name"]), String(g.get("place", "")))
		action = {
			"kind": "land",
			"title": "Preview: %s" % deed_name,
			"detail": PlacePageScript.expected(op),
			"cost": "" if main.free_play() else "%s Mana" % Part2Hud.mana_price(float(op.get("cost", 0.0))),
			"affordable": bool(op.get("affordable", false)) or main.free_play(),
			"plan": op,
			"site": {"direction": g["direction"], "place": String(g.get("place", ""))},
		}
	else:
		if forecast_text == "":
			forecast_text = "No single intervention adds urgent food right now. Saving Mana or advancing a season is a sound choice."
		action = {
			"kind": "visit",
			"title": "Visit %s" % who,
			"detail": "Inspect their stores, needs, and land options up close",
			"cost": "Free",
			"affordable": true,
		}

	var latest_voice := main.ui.shell.newest_voice(gid) as Dictionary
	return {
		"kind": "decision",
		"group": g,
		"who": who,
		"problem_id": int(trouble.get("id", -1)),
		"need": need,
		"purpose": purpose,
		"forecast": forecast_text,
		"action": action,
		"voice": latest_voice,
	}


# Renders the single legible decision section into `slot` (on World Overview).
static func populate_world_slot(slot: VBoxContainer, main: Node, shell: GameShell) -> Dictionary:
	for c in slot.get_children():
		slot.remove_child(c)
		c.queue_free()
	var focus := current_focus(main)
	if focus.is_empty():
		slot.visible = false
		return {}
	slot.visible = true
	var kind := String(focus["kind"])
	if kind == "active_watch" or kind == "settled_watch":
		var w: Dictionary = focus["watch"]
		var g: Dictionary = focus["group"]
		var gid := int(w.get("group", -1))
		var rec := int(w.get("record", -1))
		var open := kind == "active_watch"
		var heading := "Following your decision" if open else "Recent decision outcome"
		slot.add_child(ShellTheme.label(heading, ShellTheme.SECTION, ShellTheme.GOLD_SOFT, ShellTheme.heading_font()))
		var plate := PanelContainer.new()
		plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var tint := ShellTheme.ACCENT if open else ShellPage.verdict_colour(w)
		plate.add_theme_stylebox_override("panel", ShellTheme._row(Color(tint, 0.08), 11, Color(tint, 0.34)))
		var col := VBoxContainer.new()
		col.add_theme_constant_override("separation", 6)
		plate.add_child(col)
		var place_word := String(g.get("place", "")) if not g.is_empty() else ""
		var end_text := "%s left" % ShellPage.seasons(int(w["seasons_left"])) if open else ShellPage.verdict(w)
		var head := ShellPage.fact(ShellPage.act_at(w, place_word), end_text, tint)
		col.add_child(head)
		var rec_text := ShellPage.receipt(w)
		if rec_text != "":
			col.add_child(ShellPage.small(rec_text, ShellTheme.TEXT))
		if open:
			col.add_child(ShellPage.small("Purpose: " + String(w.get("goal", ""))))
		else:
			col.add_child(ShellPage.para(String(w.get("outcome", ""))))
			if String(w.get("lasting", "")) != "":
				col.add_child(ShellPage.small("What lasts: " + String(w["lasting"]), ShellTheme.TEXT))
		add_outcome_links(col, main, gid, float(w.get("began", -1.0)), rec, open)
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 6)
		if open:
			row.add_child(ShellTheme.button("Next season   ›", func(): main.sim.run_until(TimeNote.SEASON)))
			var running: bool = int(main.state.get("society", {}).get("run_until", 0)) == TimeNote.RESULT and not main.state.get("paused", false)
			var run_btn := ShellTheme.button("Pause" if running else "Run until it shows", func():
				if running:
					main.set_paused(true)
				else:
					shell.wait_for_watch(), "PrimaryButton" if not running else "")
			run_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			row.add_child(run_btn)
		else:
			if not g.is_empty():
				row.add_child(ShellTheme.button("Visit %s" % GameShell.name_of(g), func(): shell.open_place(gid, true)))
			row.add_child(ShellTheme.button("Generations", func(): shell.open("generations", {})))
		col.add_child(row)
		slot.add_child(plate)
		return {"watch_record": rec, "end_label": head.get_child(1) if open and head.get_child_count() > 1 else null}

	# kind == "decision"
	var g: Dictionary = focus["group"]
	var gid := int(g["id"])
	var who := String(focus["who"])
	var act: Dictionary = focus["action"]
	slot.add_child(ShellTheme.label("Next decision", ShellTheme.SECTION, ShellTheme.GOLD_SOFT, ShellTheme.heading_font()))
	var plate := PanelContainer.new()
	plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	plate.add_theme_stylebox_override("panel", ShellTheme._row(ShellTheme.WELL, 11, Color(ShellTheme.ACCENT, 0.28)))
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 7)
	plate.add_child(col)
	col.add_child(ShellPage.fact(who, "%s people" % Part2Hud.num(float(g["population"])), ShellTheme.GOLD_SOFT))
	col.add_child(ShellPage.para(String(focus["need"])))
	col.add_child(ShellPage.small(String(focus["purpose"])))
	if String(focus["forecast"]) != "":
		col.add_child(ShellPage.small("Forecast: " + String(focus["forecast"]), ShellTheme.TEXT))
	var v: Dictionary = focus.get("voice", {})
	if not v.is_empty():
		col.add_child(ShellPage.voice(String(v["text"]), "%s, year %d" % [String(v["speaker"]), Game.part2_year(float(v["years"]))]))
	var cost_text := String(act.get("cost", ""))
	var cost_col := ShellTheme.ACCENT
	match String(act.get("kind", "")):
		"rain", "land":
			cost_col = ShellTheme.MANA if bool(act.get("affordable", true)) else ShellTheme.LOSS
		"acumen":
			cost_col = ShellTheme.ACUMEN
		_:
			cost_col = ShellTheme.MUTED
	var on_act := func():
		match String(act.get("kind", "")):
			"rain":
				main.aim_weather(0, g["direction"], gid)
			"land":
				var st: Dictionary = act["site"]
				shell.open("plan", {"plan": act["plan"], "direction": st["direction"], "group": gid, "place": String(st.get("place", ""))})
			"acumen":
				main.ui.part2.open_acumen_at(gid, int(act["choice"]))
			_:
				shell.open_place(gid, true)
	col.add_child(ShellPage.focus_choice(String(act["title"]), String(act["detail"]), cost_text, on_act, cost_col))
	var links := HBoxContainer.new()
	links.add_theme_constant_override("separation", 12)
	if String(act.get("kind", "")) != "visit":
		var visit := ShellTheme.button("Visit %s" % who, func(): shell.open_place(gid, true), "QuietButton")
		links.add_child(visit)
	var step := ShellTheme.button("Next season   ›", func(): main.sim.run_until(TimeNote.SEASON), "QuietButton")
	step.tooltip_text = "Pass one season to see how conditions shift and save Mana."
	links.add_child(step)
	col.add_child(links)
	slot.add_child(plate)
	return {"decision_group": gid, "problem_id": int(focus.get("problem_id", -1))}
