# Whole-game UI: the world at a glance, split cleanly into Overview (what needs
# attention now, active watches, peoples, and stewardship) and Chronicle (one
# unified home for history, voices, charts, ledger, and weather outcomes).
extends ShellPage

const TROUBLES := 4
const PEOPLES := 4

var _live_peoples := {}      # people id -> [meaning_label, end_label]
var _live_watches := {}      # watch record -> end_label
var _live_acumen: Label
var _live_challenge: Label
var _live_flame: Label
var _slot_decision: VBoxContainer
var _slot_help: VBoxContainer
var _slot_motion: VBoxContainer
var _slot_peoples: VBoxContainer
var _slot_take_on: VBoxContainer
var _slot_look_back: VBoxContainer
var _k_decision := []
var _k_help := []
var _k_motion := []
var _k_peoples := []
var _k_take_on := []
var _k_look_back := []
var _decision_watch := -1
var _decision_watch_lbl: Label
var _decision_problem := -1
var _built_tab := -1
var _wildlife_planet := -1
var _wildlife_season := -1
var _has_wildlife := false


func _tab() -> int:
	return int(opened.get("tab", 0))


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
	return "%s people · %s · year %d" % [Part2Hud.num(float(so.get("population", 0.0))), "one people" if alive == 1 else "%d peoples" % alive,
		Game.part2_year(float(main.state.get("era_years", 0.0)))]


func tabs() -> Array[Control]:
	var out: Array[Control] = []
	var labels := ["Overview", "Chronicle"]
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
	var settled_sig := []
	for i in range(watches.size() - 1, -1, -1):
		var w: Dictionary = watches[i]
		if int(w["state"]) != 0:
			settled_sig = [int(w.get("record", -1)), int(w["state"]), roundi(float(w.get("judged", -1.0)) * 4.0)]
			break
	var k_decision := [shell.guide.visible, int(so.get("season", 0)), floori(float(so.get("mana", 0.0))),
		int(so.get("acumen", 0)), int(so.get("voice_key", 0)), int(so.get("resource_edits", 0)),
		main.state.get("paused", false), int(so.get("run_until", 0)), watch_sig, settled_sig, trouble_sig]
	var k_help := [trouble_sig, war_sig, j.get("can", false) and main.mode_rules().get("earned_jump", false), shell.guide.visible]
	var k_motion := [watch_sig, j.get("running", false), shell.guide.visible]
	var k_peoples := [top_ids, plist.size(), so.get("peoples", []).is_empty()]
	var k_take_on := [main.free_play(), not so.get("promises", {}).is_empty() or not so.get("challenges", {}).is_empty(), so.get("mode", 0)]
	var k_look_back := [int(so.get("last_weather", -1)) >= 0, not so.get("bowl", {}).is_empty(),
		_wildlife_ready(so), float(j.get("report_from", -1.0)) >= 0.0]
	return [_tab(), k_help, k_motion, k_peoples, k_take_on, k_look_back, k_decision]


func key() -> Array:
	return _section_keys()


func live() -> void:
	if shell != null and shell._subtitle != null:
		shell._subtitle.text = subtitle()
	var so := society()
	if not _live_watches.is_empty() or _decision_watch >= 0:
		for w in so.get("watches", []):
			if int(w["state"]) == 0:
				var rec := int(w.get("record", -1))
				var left_text := "%s left" % seasons(int(w["seasons_left"]))
				if _live_watches.has(rec):
					var lbl: Label = _live_watches[rec]
					if is_instance_valid(lbl):
						lbl.text = left_text
				if rec == _decision_watch and _decision_watch_lbl != null and is_instance_valid(_decision_watch_lbl):
					_decision_watch_lbl.text = left_text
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
		_live_acumen.text = "" if free else "%d Acumen" % int(so.get("acumen", 0))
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
	s.add_theme_constant_override("separation", 6)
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
	_live_challenge = null
	_live_flame = null
	_decision_watch = -1
	_decision_watch_lbl = null
	_decision_problem = -1
	_slot_decision = null
	_slot_help = null
	_slot_motion = null
	_slot_peoples = null
	_slot_take_on = null
	_slot_look_back = null
	var ks := _section_keys()
	_built_tab = ks[0]
	_k_help = ks[1]
	_k_motion = ks[2]
	_k_peoples = ks[3]
	_k_take_on = ks[4]
	_k_look_back = ks[5]
	_k_decision = ks[6]
	if _built_tab == 1:
		_slot_look_back = _make_slot()
		_chronicle()
		return
	_slot_decision = _make_slot()
	_slot_help = _make_slot()
	_slot_motion = _make_slot()
	_slot_peoples = _make_slot()
	_slot_take_on = _make_slot()
	_next_decision()
	_needs_attention()
	_being_followed()
	_the_peoples()
	_stewardship()


func update_in_place() -> bool:
	var ks := _section_keys()
	if ks[0] != _built_tab:
		return false
	if _built_tab == 1:
		if _slot_look_back == null:
			return false
		if ks[5] != _k_look_back:
			_k_look_back = ks[5]
			_chronicle()
		live()
		return true
	if _slot_help == null:
		return false
	if ks[6] != _k_decision:
		_k_decision = ks[6]
		_next_decision()
		_k_help = ks[1]
		_needs_attention()
		_k_motion = ks[2]
		_being_followed()
	else:
		if ks[1] != _k_help:
			_k_help = ks[1]
			_needs_attention()
		if ks[2] != _k_motion:
			_k_motion = ks[2]
			_being_followed()
	if ks[3] != _k_peoples:
		_k_peoples = ks[3]
		_the_peoples()
	if ks[4] != _k_take_on:
		_k_take_on = ks[4]
		_stewardship()
	live()
	return true


func _next_decision() -> void:
	_decision_watch = -1
	_decision_watch_lbl = null
	_decision_problem = -1
	if shell.guide.visible:
		_clear_slot(_slot_decision)
		_slot_decision.visible = false
		return
	var info := ChronicleDecision.populate_world_slot(_slot_decision, main, shell)
	_decision_watch = int(info.get("watch_record", -1))
	_decision_watch_lbl = info.get("end_label", null) as Label
	_decision_problem = int(info.get("problem_id", -1))


func _needs_attention() -> void:
	var so := society()
	var j: Dictionary = so.get("jump", {})
	var earned: bool = main.mode_rules().get("earned_jump", false) and j.get("can", false)
	var troubles: Array = so.get("problems", []).filter(func(p):
		return int(p["stage"]) in [1, 2] and int(p.get("quiet", 0)) == 0 and int(p["id"]) != _decision_problem)
	troubles.sort_custom(func(a, b): return [int(a["stage"]), float(a["people"])] > [int(b["stage"]), float(b["people"])])
	var box := _slot_section(_slot_help, "Also needs attention" if _decision_problem >= 0 else "Needs attention")
	if earned:
		box.add_child(focus_choice("%d years are yours to let pass" % int(j.get("years", 30)),
			"A change you made met its goal", "Ready", func(): shell.open("generations", {}), ShellTheme.ACCENT))
	for c in so.get("contacts", []):
		if not c.get("current", true) or not (c.get("war", false) or int(c.get("threat", 0)) > 0):
			continue
		var path: PackedVector3Array = c.get("path", PackedVector3Array())
		var at: Vector3 = c.get("war_place", path[path.size() / 2] if not path.is_empty() else Vector3.ZERO)
		var war: bool = c.get("war", false)
		box.add_child(focus_choice("%s and %s" % [Part2Hud.people_name(main.ui.part2.find_people(int(c["a"]))), Part2Hud.people_name(main.ui.part2.find_people(int(c["b"])))],
			"They are at war" if war else "Hunger beside full stores: raiders may come", "War" if war else "Threat",
			func(): main.travel.to_land(at, "War" if war else "Raiders may come"), ShellTheme.LOSS))
	if troubles.is_empty():
		if box.get_child_count() == 1:
			if _slot_decision != null and _slot_decision.visible:
				_clear_slot(_slot_help)
				_slot_help.visible = false
			else:
				box.add_child(small("No community is in trouble right now. Click any village on the map to visit it."))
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
	return focus_choice("%s at %s" % [sentence(String(p.get("kind_name", "trouble"))), GameShell.name_of(worst) if not worst.is_empty() else String(p.get("place", ""))],
		cause if cause != "" else "%s people" % Part2Hud.num(float(p["people"])), "Now" if now else "Coming",
		func():
			if worst.is_empty():
				main.travel.to(dir)
			else:
				shell.open_place(int(worst["id"]), true),
		ShellTheme.LOSS if now else ShellTheme.ACUMEN)


func _being_followed() -> void:
	_live_watches.clear()
	var open_ones: Array = society().get("watches", []).filter(func(w): return int(w["state"]) == 0 and int(w.get("record", -1)) != _decision_watch)
	if open_ones.is_empty():
		_clear_slot(_slot_motion)
		_slot_motion.visible = false
		return
	var box := _slot_section(_slot_motion, "Also being followed" if _decision_watch >= 0 else "Being followed")
	for w in open_ones.slice(-3):
		var b := link_row(act_at(w, String(main.sim.get_group(int(w["group"])).get("place", ""))),
			String(w["goal"]), "%s left" % seasons(int(w["seasons_left"])), func(): shell.open("generations", {}), ShellTheme.ACCENT)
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
	var b := link_row(Part2Hud.people_name(p), "%s in %d %s" % [Part2Hud.WAY_WORDS[clampi(int(p["way"]), 0, 4)], n, "place" if n == 1 else "places"],
		Part2Hud.short_number(float(p["population"])), func(): shell.open_people(id), ShellTheme.TEXT)
	var row: Control = b.get_child(0)
	var words: Control = row.get_child(0)
	var mean_lbl: Label = words.get_child(1) if words.get_child_count() > 1 else null
	var end_lbl: Label = row.get_child(1) if row.get_child_count() > 1 else null
	_live_peoples[id] = [mean_lbl, end_lbl]
	var sw := ColorRect.new()   # their colour on the map
	sw.color = SocietyView.people_colour(id)
	sw.custom_minimum_size = Vector2(5, 0)
	sw.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(sw)
	row.move_child(sw, 0)
	return b


# Distinct stewardship paths (Powers and Record live in the top bar; no duplicate clutter here).
func _stewardship() -> void:
	_live_acumen = null
	_live_challenge = null
	_live_flame = null
	var part2: Part2Hud = main.ui.part2
	var so := society()
	var free: bool = main.free_play()
	var box := _slot_section(_slot_take_on, "Stewardship")
	var b_ac := link_row("Help a people", "A Great Person, a rite or a project", "" if free else "%d Acumen" % int(so.get("acumen", 0)), part2.toggle_acumen, ShellTheme.ACUMEN)
	var ac_row: Control = b_ac.get_child(0)
	_live_acumen = ac_row.get_child(1) as Label if ac_row.get_child_count() > 1 else null
	box.add_child(b_ac)
	if free:
		box.add_child(link_row("Change what the land holds", "Forest, ore, fish, wild kinds and village stores", "",
			func(): shell.open("land", {"group": -1, "direction": main.rig.target})))
	if not so.get("promises", {}).is_empty() or not so.get("challenges", {}).is_empty():
		var b_ch := link_row("Challenges", part2.challenge_line(so), "", part2.toggle_promises)
		var ch_words: Control = b_ch.get_child(0).get_child(0)
		_live_challenge = ch_words.get_child(1) as Label if ch_words.get_child_count() > 1 else null
		box.add_child(b_ch)
	var b_fl := link_row("Carry the flame", part2.flame_line(so), "", func(): part2.toggle_flame())
	var fl_words: Control = b_fl.get_child(0).get_child(0)
	_live_flame = fl_words.get_child(1) as Label if fl_words.get_child_count() > 1 else null
	box.add_child(b_fl)


# Unified archival hub: every historical and analytical surface in one place.
func _chronicle() -> void:
	var part2: Part2Hud = main.ui.part2
	var so := society()
	var box := _slot_section(_slot_look_back, "History & figures")
	box.add_child(link_row("Historical Atlas", "Explore origins, migrations, cultural branches and timeline on the map", "Atlas", func(): main.toggle_atlas(), ShellTheme.GOLD_SOFT))
	box.add_child(link_row("Generations & outcomes", "What you changed, how it held, and Time Jump", "", func(): shell.open("generations", {})))
	var j: Dictionary = so.get("jump", {})
	if float(j.get("report_from", -1.0)) >= 0.0:
		box.add_child(link_row("Last generation report", "Year %d to %d" % [Game.part2_year(float(j["report_from"])), Game.part2_year(float(j["report_years"]))], "",
			func(): shell.open("report", {})))
	box.add_child(link_row("The record", "Chronological events and causes", "", main.toggle_history))
	box.add_child(link_row("What people say", "Voices, place by place", "", main.toggle_chronicles))
	box.add_child(link_row("The ledger", "Every people, settlement and route in figures", "", main.toggle_ledger))
	box.add_child(link_row("Charts", "Population, food, reserves, trade and practices", "", part2.toggle_trends))
	if int(so.get("last_weather", -1)) >= 0:
		box.add_child(link_row("What the weather did", "Who gained food by your weather, and who lost", "", part2.toggle_weather))
	if _wildlife_ready(so):
		box.add_child(link_row("The animals", "What lives on this planet beside its people", "", func(): shell.open("animal", {"species": -1})))
	if not so.get("bowl", {}).is_empty():
		box.add_child(link_row("The spare bowl", "Where the first gift of food travelled", "", part2.toggle_bowl))
