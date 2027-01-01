# Progressive disclosure and requirement classification for Chronicles'
# Mana powers (all 18 tools) and Acumen choices (all 52 options).
# Reads live simulation state only; never alters costs, rewards, or rules.
class_name ChronicleCatalogue
extends RefCounted

# Tool indices match Part2Hud / main.gd:
#   0 Rain, 1 Clear skies, 2 Move a river, 3 Shape the land, 4 Lay bare salt,
#   5 Ease the ground, 6 Early thaw, 7 Sea mist, 8 Monsoon,
#   9 Wet decade, 10 Dry decade, 11 Warm decade, 12 Cold decade,
#   13 Raise a spring, 14 A pass, 15 Plague, 16 Blight, 17 Let wild life spread
const EARLY_POWERS := [0, 1, 7, 6, 3]
const GROWING_POWERS := [4, 5, 16, 8, 17, 2]
const GRAND_POWERS := [13, 15, 14, 11, 12, 9, 10]
const DECADE_POWERS := [9, 10, 11, 12]

# Acumen choice tiers (indices match acumen.gd NAMES + PEACE_COUNCIL=51):
# Early survival, cohesion, and first-settlement choices (1-2 Acumen).
const ACUMEN_EARLY := [3, 4, 5, 6, 8, 9, 0, 1, 2, 7]
# Growing-world tools, trade, and craft callings (2-3 Acumen).
const ACUMEN_GROWING := [21, 27, 24, 25, 26, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 22, 23]

const AcumenScript := preload("res://scripts/ui/acumen.gd")


# --- World readiness snapshot for Mana powers ---------------------------------

static func world_flags(main: Node, state: Dictionary) -> Dictionary:
	var so: Dictionary = state.get("society", {})
	var groups: Array = main.groups()
	var has_farming := false
	var has_villages := false
	var has_drought := false
	var has_flood := false
	for g in groups:
		if bool(g.get("farming", false)):
			has_farming = true
		if int(g.get("home", 0)) >= 3:
			has_villages = true
	for p in so.get("problems", []):
		if int(p.get("stage", 0)) in [1, 2] and int(p.get("quiet", 0)) == 0:
			var kind := String(p.get("kind_name", ""))
			if kind == "drought":
				has_drought = true
			elif kind == "flood":
				has_flood = true
	var has_trade: bool = not (so.get("contacts", []) as Array).is_empty() or groups.size() >= 3
	var has_unrest: bool = not (state.get("ground_sights", []) as Array).is_empty()
	var year_num := Game.part2_year(float(state.get("era_years", 0.0)))
	var pop := float(so.get("population", 0.0))
	return {
		"groups": groups.size(),
		"pop": pop,
		"year": year_num,
		"farming": has_farming,
		"villages": has_villages,
		"trade": has_trade,
		"unrest": has_unrest,
		"drought": has_drought,
		"flood": has_flood,
		"mature": groups.size() >= 6 or pop >= 1000.0 or year_num >= 25,
	}


# Lightweight cache key so Part2Hud only refreshes disclosure when state shifts.
static func powers_cache_key(main: Node, state: Dictionary, show_all: bool) -> Array:
	var so: Dictionary = state.get("society", {})
	var f := world_flags(main, state)
	return [
		show_all,
		main.free_play(),
		floori(float(so.get("mana", 0.0)) * 2.0),
		f["groups"],
		f["farming"],
		f["villages"],
		f["trade"],
		f["unrest"],
		f["drought"],
		f["flood"],
		f["mature"],
	]


# Classifies one Mana power (0..17) truthfully against current world state and balance.
static func power_status(main: Node, state: Dictionary, tool: int, flags := {}) -> Dictionary:
	var f: Dictionary = flags if not flags.is_empty() else world_flags(main, state)
	var so: Dictionary = state.get("society", {})
	var mana := float(so.get("mana", 0.0))
	var free: bool = main.free_play()
	var cost: float = main.tool_cost(tool)
	var affordable: bool = free or mana >= cost - 1e-6
	var scaled: bool = main.is_weather(tool) or main.is_power(tool)
	var tier := 0 if tool in EARLY_POWERS else (1 if tool in GROWING_POWERS else 2)
	var applicable := true
	var why_world := ""
	match tool:
		5:  # Ease the ground
			if not f["unrest"]:
				applicable = false
				why_world = "Needs a stirring volcano or fault in known land"
		16:  # Blight
			if not f["farming"]:
				applicable = false
				why_world = "Affects farming fields (none planted yet)"
		14:  # A pass
			if int(f["groups"]) < 2:
				applicable = false
				why_world = "Connects or separates places across high ground"
		15:  # Plague
			if not f["villages"]:
				applicable = false
				why_world = "Spreads across settled villages and trade routes"
		9, 10, 11, 12:  # 10-year climate shifts
			if not affordable and not f["mature"]:
				applicable = false
				why_world = "10-year provincial shift for larger realms"
		13:  # Raise a spring
			if not affordable and not f["mature"]:
				applicable = false
				why_world = "Lasting river source for dry country"
		2:  # Move a river
			if not affordable and not f["mature"]:
				applicable = false
				why_world = "Permanent river course change"
		4:  # Lay bare salt
			if not affordable and not f["villages"]:
				applicable = false
				why_world = "Only in dry closed hollows holding salt"
	var price_word := ("%s+" if scaled else "%s") % Part2Hud.mana_price(cost) if cost > 0.0 else "by reach"
	var requirement := ""
	if free:
		requirement = why_world if not applicable else ""
	elif not applicable and not affordable and cost > 0.0:
		requirement = "%s · Needs %s Mana" % [why_world, price_word]
	elif not applicable:
		requirement = why_world
	elif not affordable:
		requirement = "Needs %s Mana (you have %s)" % [price_word, Part2Hud.mana_held(mana)]
	# Priority order inside Ready Now: answer active drought/flood first, then cheapest early weather, then land/regional.
	var rank := tier * 100.0 + cost
	if tool == 0 and f["drought"]:
		rank = -20.0
	elif tool == 1 and f["flood"]:
		rank = -20.0
	elif tool in [0, 1]:
		rank -= 5.0
	elif tool == 3:
		rank = 15.0  # Shape the land sits just after the four core weather powers
	var ready_now: bool = affordable and applicable
	return {
		"tool": tool,
		"cost": cost,
		"price_word": price_word,
		"affordable": affordable,
		"applicable": applicable,
		"ready_now": ready_now,
		"tier": tier,
		"requirement": requirement,
		"why_world": why_world,
		"rank": rank,
	}


# Returns {ready: [info...], coming_soon: [info...], all: [info...], hidden_count: int}
static func powers_plan(main: Node, state: Dictionary) -> Dictionary:
	var flags := world_flags(main, state)
	var all: Array = []
	var ready: Array = []
	var waiting: Array = []
	for t in range(18):
		var info := power_status(main, state, t, flags)
		all.append(info)
		if info["ready_now"]:
			ready.append(info)
		else:
			waiting.append(info)
	ready.sort_custom(func(a, b): return float(a["rank"]) < float(b["rank"]))
	# Coming soon: prefer applicable powers closest to affordability, then next tier.
	waiting.sort_custom(func(a, b):
		var a_key := [0 if a["applicable"] else 1, int(a["tier"]), float(a["cost"]), int(a["tool"])]
		var b_key := [0 if b["applicable"] else 1, int(b["tier"]), float(b["cost"]), int(b["tool"])]
		return a_key < b_key)
	var coming := waiting.slice(0, 3)
	var hidden := maxi(0, 18 - ready.size())
	return {
		"ready": ready,
		"coming_soon": coming,
		"all": all,
		"hidden_count": hidden,
		"flags": flags,
	}


# --- Acumen progressive disclosure & truthful requirements (0..51) ------------

static func acumen_price(so: Dictionary, i: int) -> int:
	if i == AcumenScript.PEACE_COUNCIL:
		return int(so.get("peace_council_cost", 8))
	var costs: Array = so.get("costs", [])
	return int(costs[i]) if i >= 0 and i < costs.size() else 1


static func acumen_name(i: int) -> String:
	if i == AcumenScript.PEACE_COUNCIL:
		return "Peace council"
	return String(AcumenScript.NAMES[i]) if i >= 0 and i < AcumenScript.NAMES.size() else ""


static func acumen_line(so: Dictionary, i: int) -> String:
	return AcumenScript._line(so, i)


static func earn_acumen_hint(so: Dictionary) -> String:
	var reward := int(so.get("acumen_reward", 2))
	return "Earn Acumen when an intervention meets its goal (+1) or by keeping a challenge or promise (+%d)." % reward


static func _living_great_person_at(so: Dictionary, group_id: int) -> bool:
	for life in so.get("lives", []):
		if int(life.get("group", -1)) == group_id and int(life.get("age", 99)) < 72:
			return true
	return false


static func _has_any_trade(main: Node, so: Dictionary) -> bool:
	if not (so.get("contacts", []) as Array).is_empty():
		return true
	return not (main.sim.get_trade_routes(1.0, false) as Array).is_empty()


# Evaluates one Acumen choice (0..51) at `g` (a group dict) with truthful requirement text.
static func acumen_status(main: Node, so: Dictionary, g: Dictionary, i: int, has_trade := false, living_gp := false) -> Dictionary:
	var pays: bool = AcumenScript._pays(so)
	var acumen := int(so.get("acumen", 0))
	var price := acumen_price(so, i)
	var afford: bool = not pays or acumen >= price or (i == AcumenScript.TRADE_LENS and bool(so.get("trade_lens", false)))
	var short: bool = pays and acumen < price and not (i == AcumenScript.TRADE_LENS and bool(so.get("trade_lens", false)))
	var gid := int(g.get("id", -1)) if not g.is_empty() else -1
	var sim_can := false
	var fits := true
	var already := false
	var req := ""
	var tier := 0 if i in ACUMEN_EARLY else (1 if i in ACUMEN_GROWING else 2)

	if g.is_empty():
		fits = false
		req = "Choose a living community first"
	elif i == AcumenScript.PEACE_COUNCIL:
		var has_war := false
		var council_ready := false
		for c in so.get("contacts", []):
			if bool(c.get("war", false)) and int(g.get("people", -1)) in [int(c["a"]), int(c["b"])]:
				has_war = true
				if bool(c.get("council_ready", false)):
					council_ready = true
		sim_can = council_ready and afford
		fits = council_ready
		if not has_war:
			req = "Requires an active war involving this people"
		elif not council_ready:
			req = "Requires years of fighting and heavy losses on both sides"
	elif i == AcumenScript.TRADE_LENS:
		already = bool(so.get("trade_lens", false))
		sim_can = not already and afford
		fits = not already and has_trade
		if already:
			req = "Already acquired"
		elif not has_trade:
			req = "Useful once trade routes open between places"
	elif i == AcumenScript.RESERVE_CHARTER:
		var ch: Dictionary = main.sim.get_reserve_charter(gid)
		var avail := bool(ch.get("available", false))
		sim_can = avail and afford
		fits = avail
		if not avail:
			req = "Needs connected granary settlements with secure food"
	elif i >= AcumenScript.HARVEST_FEAST:
		var plan: Dictionary = main.sim.get_acumen_project(gid, i)
		var avail := bool(plan.get("available", false))
		var ptext := String(plan.get("text", "")).strip_edges()
		if ptext.begins_with("Already"):
			already = true
		sim_can = avail and afford
		fits = avail
		if not avail:
			req = ptext.trim_suffix(".") if ptext != "" else "Requirements not yet met here"
		elif i == AcumenScript.CENSUS_ROLL and main.groups().size() < 2:
			fits = false
			req = "Most useful once several communities exist"
		elif i == AcumenScript.SETTLEMENT_ATLAS and main.groups().size() < 3:
			fits = false
			req = "Most useful once a realm has several places to compare"
	else:
		# Births (0..2, 5..7, 10..19, 22, 23), Rites (3, 4), Envoys (8, 9)
		var mask := int(g.get("inspire", 0))
		sim_can = bool(mask & (1 << i))
		if i in [3, 4]:  # Rites: Lean years, Guest right
			var held := not sim_can and afford
			already = held
			fits = not held
			if held:
				req = "This people already holds this belief"
		elif i in [8, 9]:  # Envoys: Interpreters, Reconciliation
			var has_mission := false
			for c in so.get("contacts", []):
				if int(g.get("people", -1)) in [int(c["a"]), int(c["b"])] and bool(int(c.get("missions", 0)) & (1 << i)):
					has_mission = true
					break
			fits = has_mission
			if not has_mission:
				req = "Requires peaceful contact with another people" if i == 8 else "No peaceful neighbour holds an old grudge"
		else:
			# Great Person birth
			already = AcumenScript._in_use(g, i)
			var place_fits: bool = AcumenScript._fits(g, i)
			if living_gp:
				fits = false
				req = "A Great Person already lives here"
			elif already:
				fits = false
				req = "Already in use here"
			elif not place_fits:
				fits = false
				if i in [0, 2]:
					req = "Needs a settled farming village"
				elif i == 1:
					req = "Needs a settled farming village on a river"
				elif i == 7:
					req = "Needs a village by river, lake or coast"
				elif i == AcumenScript.PILOT:
					req = "Needs a community by navigable water"
				elif i == AcumenScript.BRIDGEWRIGHT:
					req = "Needs a settled village on a river"
				else:
					req = "Needs a settled village"
			elif i == 6 and not bool(g.get("on_river", false)):
				# River oracle can be born anywhere, but is specifically useful on a river
				fits = false
				req = "Best placed at a community on a river"

	var useful_now: bool = sim_can and fits and not already
	var aim_next: bool = not useful_now and not already and fits and short
	# Combine concise status text (non-color cue always paired with semantic color)
	var status_note := ""
	if already:
		status_note = req if req != "" else "Already active"
	elif short and not fits and req != "":
		status_note = "%s · Needs %d Acumen" % [req, price]
	elif short:
		status_note = "Needs %d Acumen (you have %d)" % [price, acumen]
	elif not fits and req != "":
		status_note = req
	elif not sim_can and req != "":
		status_note = req

	# Sort weight: early useful choices first, cheaper first, then local relevance
	var weight := tier * 100.0 + float(price) * 10.0
	if i in [3, 4]:
		weight -= 15.0  # 1-Acumen rites are the cleanest first Acumen step
	elif i == 5 and int(g.get("home", 0)) < 3:
		weight -= 8.0   # Council speaker fits early camps/bands
	elif i in [0, 1, 2] and bool(g.get("farming", false)):
		weight -= 10.0
	elif i == 7 and (bool(g.get("on_river", false)) or bool(g.get("fishing_water", false))):
		weight -= 9.0
	elif i == AcumenScript.PEACE_COUNCIL and fits:
		weight = -50.0  # Ending a weary war rises to the top when ready!
	elif i in [8, 9] and fits:
		weight -= 12.0

	return {
		"choice": i,
		"name": acumen_name(i),
		"line": acumen_line(so, i),
		"price": price,
		"affordable": afford,
		"short": short,
		"sim_can": sim_can,
		"fits": fits,
		"already": already,
		"useful_now": useful_now,
		"aim_next": aim_next,
		"tier": tier,
		"requirement": req,
		"status_note": status_note,
		"weight": weight,
	}


# Builds the progressive Acumen plan for one community:
#   ready: up to 6 genuinely useful & affordable choices here now
#   aim_for: up to 4 early/next-in-reach choices (especially when Acumen is 0 or low)
#   later: up to 3 later-tier choices showing requirements as the world matures
#   all: all 52 choices evaluated
static func acumen_plan(main: Node, so: Dictionary, g: Dictionary) -> Dictionary:
	var gid := int(g.get("id", -1)) if not g.is_empty() else -1
	var has_trade := _has_any_trade(main, so)
	var living_gp := _living_great_person_at(so, gid) if gid >= 0 else false
	var all := {}
	var ready: Array = []
	var aim_for: Array = []
	var later: Array = []
	var total_ready := 0

	for kind in AcumenScript.KINDS:
		for i in kind[1]:
			var st := acumen_status(main, so, g, int(i), has_trade, living_gp)
			all[int(i)] = st
			if st["sim_can"]:
				total_ready += 1
			if st["useful_now"]:
				ready.append(st)
			elif st["aim_next"]:
				aim_for.append(st)
			elif not st["already"]:
				later.append(st)

	ready.sort_custom(func(a, b): return [float(a["weight"]), int(a["choice"])] < [float(b["weight"]), int(b["choice"])])
	aim_for.sort_custom(func(a, b): return [int(a["price"]), float(a["weight"]), int(a["choice"])] < [int(b["price"]), float(b["weight"]), int(b["choice"])])
	later.sort_custom(func(a, b): return [int(a["tier"]), int(a["price"]), int(a["choice"])] < [int(b["tier"]), int(b["price"]), int(b["choice"])])

	return {
		"ready": ready,
		"suggested_ready": ready.slice(0, 6),
		"aim_for": aim_for.slice(0, 4),
		"later": later.slice(0, 3),
		"all": all,
		"total_ready": total_ready,
		"total_all": all.size(),
	}


# Picks a fitting default Acumen choice when opening the panel at a community
# (so an early foraging band never opens on "Keeper of grain / Needs fields").
static func pick_default_choice(main: Node, so: Dictionary, g: Dictionary) -> int:
	var plan: Dictionary = acumen_plan(main, so, g)
	if not (plan["ready"] as Array).is_empty():
		return int(plan["ready"][0]["choice"])
	if not (plan["aim_for"] as Array).is_empty():
		return int(plan["aim_for"][0]["choice"])
	return 3  # Lean years (1 Acumen rite) — universally clear early choice
