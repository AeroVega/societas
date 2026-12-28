# Whole-game UI: the world at a glance, where every trail in the age of life
# starts. Who needs help now, what the player set in motion, the peoples, what
# can be taken on, and the ways to look back. Everything on it leads somewhere.
extends ShellPage

const TROUBLES := 4
const PEOPLES := 4

var _live_peoples := {}      # people id -> [meaning_label, end_label]
var _live_watches := {}      # watch record -> end_label
var _live_acumen: Label
var _live_mana: Label
var _live_challenge: Label
var _live_flame: Label
var _slot_help: VBoxContainer
var _slot_motion: VBoxContainer
var _slot_peoples: VBoxContainer
var _slot_take_on: VBoxContainer
var _slot_look_back: VBoxContainer
var _k_help := []
var _k_motion := []
var _k_peoples := []
var _k_take_on := []
var _k_look_back := []
var _wildlife_planet := -1
var _wildlife_season := -1
var _has_wildlife := false


func _wildlife_ready(so: Dictionary) -> bool:
	var ps := int(main.state.get("planet_serial", -1))
	var sn := int(so.get("season", -1))
	if ps != _wildlife_planet:
		_wildlife_planet = ps
		_wildlife_season = -1
		_has_wildlife = false
	if not _has_wildlife and sn != _wildlife_season:
		_wildlife_season = sn
		_has_wildlife = main.sim.wildlife_kinds() > 0 and main.sim.wildlife_info(0).has("total")
	return _has_wildlife


func title() -> String:
	return "The world"


func subtitle() -> String:
	var so := society()
	var alive := _peoples().size()
	return "%s people, %s, year %d" % [Part2Hud.num(float(so.get("population", 0.0))), "one people" if alive == 1 else "%d peoples" % alive,
		Game.part2_year(float(main.state.get("era_years", 0.0)))]


func _section_keys() -> Array:
	var so := society()
	var j: Dictionary = so.get("jump", {})
	var watches: Array = so.get("watches", [])
	var watch_sig := []
	for w in watches:
		if int(w["state"]) == 0:
			watch_sig.append([int(w.get("record", -1)), int(w.get("group", -1))])
	var war_sig := []
	for c in so.get("contacts", []):
		if c.get("current", true) and (c.get("war", false) or int(c.get("threat", 0)) > 0):
			war_sig.append([int(c["a"]), int(c["b"]), bool(c.get("war", false))])
	var troubles: Array = so.get("problems", []).filter(func(p): return int(p["stage"]) in [1, 2] and int(p.get("quiet", 0)) == 0)
	troubles.sort_custom(func(a, b): return [int(a["stage"]), float(a["people"])] > [int(b["stage"]), float(b["people"])])
	var trouble_sig := [troubles.size()]
	for p in troubles.slice(0, TROUBLES):
		trouble_sig.append([int(p["id"]), int(p["stage"]), String(p.get("place", "")), String(p.get("cause", ""))])
	var top_ids := []
	var plist := _peoples()
	for p in plist.slice(0, PEOPLES):
		top_ids.append([int(p["id"]), String(p.get("name", ""))])
	var k_help := [trouble_sig, war_sig]
	var k_motion := [watch_sig, j.get("can", false), j.get("running", false), main.mode_rules().get("earned_jump", false)]
	var k_peoples := [top_ids, plist.size(), so.get("peoples", []).is_empty()]
	var k_take_on := [main.free_play(), not so.get("promises", {}).is_empty() or not so.get("challenges", {}).is_empty(), so.get("mode", 0)]
	var k_look_back := [int(so.get("last_weather", -1)) >= 0, not so.get("bowl", {}).is_empty(),
		_wildlife_ready(so)]
	return [k_help, k_motion, k_peoples, k_take_on, k_look_back]


func key() -> Array:
	return _section_keys()


func live() -> void:
	if shell != null and shell._subtitle != null:
		shell._subtitle.text = subtitle()
	var so := society()
	if not _live_watches.is_empty():
		for w in so.get("watches", []):
			if int(w["state"]) == 0:
				var rec := int(w.get("record", -1))
				if _live_watches.has(rec):
					var lbl: Label = _live_watches[rec]
					if is_instance_valid(lbl):
						lbl.text = "%s left" % seasons(int(w["seasons_left"]))
	if not _live_peoples.is_empty():
		for p in so.get("peoples", []):
			var pid := int(p["id"])
			if _live_peoples.has(pid):
				var pair: Array = _live_peoples[pid]
				var n := int(p.get("groups", 0))
				var mean_lbl: Label = pair[0]
				var end_lbl: Label = pair[1]
				if is_instance_valid(mean_lbl):
					mean_lbl.text = "%s in %d %s" % [Part2Hud.WAY_WORDS[clampi(int(p["way"]), 0, 4)], n, "place" if n == 1 else "places"]
				if is_instance_valid(end_lbl):
					end_lbl.text = Part2Hud.short_number(float(p["population"]))
	var part2: Part2Hud = main.ui.part2
	var free: bool = main.free_play()
	if _live_acumen != null and is_instance_valid(_live_acumen):
		_live_acumen.text = "" if free else "You have %d" % int(so.get("acumen", 0))
	if _live_mana != null and is_instance_valid(_live_mana):
		_live_mana.text = "" if free else "You have %s" % Part2Hud.mana_held(float(so.get("mana", 0.0)))
	if _live_challenge != null and is_instance_valid(_live_challenge):
		_live_challenge.text = part2.challenge_line(so)
	if _live_flame != null and is_instance_valid(_live_flame):
		_live_flame.text = part2.flame_line(so)


func _peoples() -> Array:
	var out: Array = society().get("peoples", []).filter(func(p): return int(p.get("groups", 0)) > 0)
	out.sort_custom(func(a, b): return float(a["population"]) > float(b["population"]))
	return out


func _make_slot() -> VBoxContainer:
	var s := VBoxContainer.new()
	s.add_theme_constant_override("separation", 8)
	s.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	add_child(s)
	return s


static func _clear_slot(slot: VBoxContainer) -> void:
	for c in slot.get_children():
		slot.remove_child(c)
		c.queue_free()


func _slot_section(slot: VBoxContainer, heading: String) -> VBoxContainer:
	_clear_slot(slot)
	slot.visible = true
	if heading != "":
		slot.add_child(ShellTheme.label(heading, ShellTheme.SECTION, ShellTheme.GOLD_SOFT, ShellTheme.heading_font()))
	return slot


func build() -> void:
	_live_peoples.clear()
	_live_watches.clear()
	_live_acumen = null
	_live_mana = null
	_live_challenge = null
	_live_flame = null
	_slot_help = _make_slot()
	_slot_motion = _make_slot()
	_slot_peoples = _make_slot()
	_slot_take_on = _make_slot()
	_slot_look_back = _make_slot()
	var ks := _section_keys()
	_k_help = ks[0]
	_k_motion = ks[1]
	_k_peoples = ks[2]
	_k_take_on = ks[3]
	_k_look_back = ks[4]
	_needs_help()
	_set_in_motion()
	_the_peoples()
	_take_on()
	_look_back()


func update_in_place() -> bool:
	if _slot_help == null:
		return false
	var ks := _section_keys()
	if ks[0] != _k_help:
		_k_help = ks[0]
		_needs_help()
	if ks[1] != _k_motion:
		_k_motion = ks[1]
		_set_in_motion()
	if ks[2] != _k_peoples:
		_k_peoples = ks[2]
		_the_peoples()
	if ks[3] != _k_take_on:
		_k_take_on = ks[3]
		_take_on()
	if ks[4] != _k_look_back:
		_k_look_back = ks[4]
		_look_back()
	live()
	return true


func _needs_help() -> void:
	var troubles: Array = society().get("problems", []).filter(func(p): return int(p["stage"]) in [1, 2] and int(p.get("quiet", 0)) == 0)
	troubles.sort_custom(func(a, b): return [int(a["stage"]), float(a["people"])] > [int(b["stage"]), float(b["people"])])
	var box := _slot_section(_slot_help, "Who needs help")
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
	for g in main.sim.get_trouble_groups():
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
			for g in main.sim.get_trouble_groups():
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
	_live_watches.clear()
	var j: Dictionary = society().get("jump", {})
	var open_ones: Array = society().get("watches", []).filter(func(w): return int(w["state"]) == 0)
	var earned: bool = main.mode_rules().get("earned_jump", false) and j.get("can", false)
	if open_ones.is_empty() and not earned:
		_clear_slot(_slot_motion)
		_slot_motion.visible = false
		return
	var box := _slot_section(_slot_motion, "What you set in motion")
	if earned:
		box.add_child(choice("%d years are yours to let pass" % int(j.get("years", 30)), "A change you made met its goal", "Ready", func(): shell.open("generations", {}), ShellTheme.ACCENT))
	for w in open_ones.slice(-3):
		var b := choice(act_at(w, String(main.sim.get_group(int(w["group"])).get("place", ""))),
			String(w["goal"]), "%s left" % seasons(int(w["seasons_left"])), func(): shell.open("generations", {}))
		var row: Control = b.get_child(0)
		if row.get_child_count() > 1:
			_live_watches[int(w.get("record", -1))] = row.get_child(1) as Label
		box.add_child(b)


func _the_peoples() -> void:
	_live_peoples.clear()
	var list := _peoples()
	if list.is_empty():
		var empty_text := "No people have arrived yet." if society().get("peoples", []).is_empty() else "No one is left."
		_slot_section(_slot_peoples, "The peoples").add_child(para(empty_text))
		return
	var box := _slot_section(_slot_peoples, "The peoples" if list.size() > 1 else "The people")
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
	var row: Control = b.get_child(0)
	var words: Control = row.get_child(0)
	var mean_lbl: Label = words.get_child(1) if words.get_child_count() > 1 else null
	var end_lbl: Label = row.get_child(1) if row.get_child_count() > 1 else null
	_live_peoples[id] = [mean_lbl, end_lbl]
	var sw := ColorRect.new()   # their colour on the map
	sw.color = SocietyView.people_colour(id)
	sw.custom_minimum_size = Vector2(6, 0)
	sw.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(sw)
	row.move_child(sw, 0)
	return b


func _take_on() -> void:
	_live_acumen = null
	_live_mana = null
	_live_challenge = null
	_live_flame = null
	var part2: Part2Hud = main.ui.part2
	var so := society()
	var free: bool = main.free_play()
	var box := _slot_section(_slot_take_on, "What you can take on")
	var b_ac := choice("Help a people", "A Great Person, a rite or a project", "" if free else "You have %d" % int(so.get("acumen", 0)), part2.toggle_acumen, ShellTheme.ACUMEN)
	var ac_row: Control = b_ac.get_child(0)
	_live_acumen = ac_row.get_child(1) as Label if ac_row.get_child_count() > 1 else null
	box.add_child(b_ac)
	var b_mn := choice("Use a power", "Rain, rivers, land and climate", "" if free else "You have %s" % Part2Hud.mana_held(float(so.get("mana", 0.0))),
		func(): shell.open_panel("powers"), ShellTheme.MANA)
	var mn_row: Control = b_mn.get_child(0)
	_live_mana = mn_row.get_child(1) as Label if mn_row.get_child_count() > 1 else null
	box.add_child(b_mn)
	if free:
		box.add_child(choice("Change what the land holds", "Forest, ore, fish, wild kinds and what villages keep. Or click any land", "",
			func(): shell.open("land", {"group": -1, "direction": main.rig.target})))
	if not so.get("promises", {}).is_empty() or not so.get("challenges", {}).is_empty():
		var b_ch := choice("Challenges", part2.challenge_line(so), "", part2.toggle_promises)
		var ch_words: Control = b_ch.get_child(0).get_child(0)
		_live_challenge = ch_words.get_child(1) as Label if ch_words.get_child_count() > 1 else null
		box.add_child(b_ch)
	var b_fl := choice("Carry the flame", part2.flame_line(so), "", func(): part2.toggle_flame())
	var fl_words: Control = b_fl.get_child(0).get_child(0)
	_live_flame = fl_words.get_child(1) as Label if fl_words.get_child_count() > 1 else null
	box.add_child(b_fl)


func _look_back() -> void:
	var part2: Part2Hud = main.ui.part2
	var box := _slot_section(_slot_look_back, "Look back")
	box.add_child(choice("The record", "What happened, and why", "", main.toggle_history))
	box.add_child(choice("What people say", "Voices, place by place", "", main.toggle_chronicles))
	if _wildlife_ready(society()):
		box.add_child(choice("The animals", "What lives on this planet beside its people", "", func(): shell.open("animal", {"species": -1})))
	box.add_child(choice("The ledger", "Every people, place and route in figures", "", main.toggle_ledger))
	box.add_child(choice("Charts", "Population, births, food, reserves, trade, practices and land", "", part2.toggle_trends))
	if int(society().get("last_weather", -1)) >= 0:
		box.add_child(choice("What the weather did", "Who gained food by your weather, and who lost", "", part2.toggle_weather))
	if not society().get("bowl", {}).is_empty():
		box.add_child(choice("The spare bowl", "Where the first gift of food travelled", "", part2.toggle_bowl))
