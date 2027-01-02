# Historical Atlas workspace page: lets players explore recorded origins,
# migrations, daughter settlements, cultural branches, abandoned sites, and
# chronological milestones on the living globe without modifying simulation
# state or time. Follows progressive disclosure: one subject at a time,
# concise factual summary, year scrubber, key milestones first, and full
# chronology or lineage on demand.
#   args: kind ("settlement"|"people"|"ruin"|"event"|""), id (int)
extends ShellPage

const MILESTONES_SHOWN := 5
const BROWSE_PAGE_SIZE := 32

const CATEGORY_LABELS := {
	"founding": "Founding",
	"migration": "Migration",
	"divergence": "Divergence",
	"discovery": "Discovery",
	"disaster": "Disaster",
	"conflict": "Conflict",
	"prosperity": "Milestone",
	"myth": "Story",
	"abandonment": "Abandoned",
	"decline": "Decline",
	"intervention": "Intervention",
}

const CATEGORY_COLOURS := {
	"founding": ShellTheme.GOLD_TITLE,
	"migration": Color(0.94, 0.72, 0.42),
	"divergence": Color(0.84, 0.74, 0.96),
	"discovery": ShellTheme.GAIN,
	"disaster": ShellTheme.LOSS,
	"conflict": Color(1.0, 0.44, 0.34),
	"prosperity": ShellTheme.ACCENT,
	"myth": Color(0.86, 0.78, 0.98),
	"abandonment": Color(0.84, 0.75, 0.62),
	"decline": ShellTheme.MUTED,
	"intervention": ShellTheme.MANA,
}

var _index := {}
var _dossier := {}
var _kind := ""
var _id: Variant = -1
var _unavailable := false
var _scrub_year := 1
var _current_year := 1
var _focused_event := {}
var _browse_cat := 0        # 0 settlements, 1 peoples, 2 abandoned, 3 events
var _search_text := ""
var _scrub_slider: HSlider
var _scrub_label: Label
var _scrub_note: Label


func preferred_width() -> float:
	return 456.0


func _tab() -> int:
	return int(opened.get("tab", 0))


func title() -> String:
	if _tab() == 1:
		return "Historical Atlas"
	if _unavailable:
		match _kind:
			"ruin":
				return "Site no longer available"
			"event":
				return "Event no longer available"
			"settlement":
				return "Settlement no longer available"
			"people":
				return "People no longer available"
		return "Record no longer available"
	if _dossier.is_empty():
		return "Historical Atlas"
	return String(_dossier.get("name", "Historical Atlas"))


func subtitle() -> String:
	if _index.is_empty():
		return "Recorded memory of the world"
	if _unavailable and _tab() == 0:
		return "Historical record unavailable"
	if _tab() == 1 or _dossier.is_empty():
		var np: int = (_index.get("peoples", []) as Array).size()
		var ns: int = (_index.get("settlements", []) as Array).size()
		var nr: int = (_index.get("ruins", []) as Array).size()
		var parts := PackedStringArray([
			"%d %s" % [ns, "settlement" if ns == 1 else "settlements"],
			"%d %s" % [np, "people" if np == 1 else "peoples"],
		])
		if nr > 0:
			parts.append("%d abandoned" % nr)
		parts.append("year %d" % _current_year)
		return " · ".join(parts)
	var skind := String(_dossier.get("kind", ""))
	match skind:
		"settlement":
			var yr := int(_dossier.get("year_num", 1))
			return "Settlement of %s · founded year %d" % [String(_dossier.get("people_name", "")), yr]
		"people":
			var status := "extinct" if not bool(_dossier.get("alive", true)) else "%s people" % Part2Hud.num(float(_dossier.get("population", 0.0)))
			return "People · since year %d · %s" % [int(_dossier.get("year_num", 1)), status]
		"ruin":
			return "Abandoned site of %s · year %d" % [String(_dossier.get("people_name", "")), int(_dossier.get("year_num", 1))]
		"event":
			return "Recorded event · year %d" % int(_dossier.get("year_num", 1))
	return "Historical Atlas"


func tabs() -> Array[Control]:
	var out: Array[Control] = []
	var labels := ["Story", "Browse"]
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
	var so := society()
	return [
		_tab(),
		_kind,
		_id,
		_unavailable,
		int(so.get("season", 0)),
		int(so.get("record_key", 0)),
		int(so.get("marks_key", 0)),
		int(opened.get("scrub_year", -1)),
		int(opened.get("browse_cat", 0)),
		String(opened.get("search", "")),
		String(_focused_event.get("source", "")),
		int(_focused_event.get("source_id", -1)),
		String(_focused_event.get("source_key", "")),
	]


func leave() -> void:
	if main != null and main.society_view != null and main.society_view.atlas_overlay != null:
		main.society_view.atlas_overlay.clear()


func build() -> void:
	_scrub_slider = null
	_scrub_label = null
	_scrub_note = null
	_index = main.sim.get_historical_atlas_index()
	if _index.is_empty() or not _index.get("valid", false):
		add_child(para("The Historical Atlas opens once the first people have arrived."))
		_sync_overlay()
		return

	_current_year = maxi(1, int(_index.get("current_year", 1)))
	_browse_cat = int(opened.get("browse_cat", 0))
	_search_text = String(opened.get("search", ""))

	# Resolve subject from opened override, args, or best default subject.
	var want_kind := String(opened.get("kind", args.get("kind", "")))
	var want_id: Variant = opened.get("id", args.get("id", -1))
	var has_explicit := _valid_subject_ref(want_kind, want_id)
	if not has_explicit:
		if want_kind == "":
			var picked := _pick_default_subject()
			want_kind = String(picked["kind"])
			want_id = picked["id"]
			opened["kind"] = want_kind
			opened["id"] = want_id
		else:
			# Explicit kind with missing/invalid reference (e.g. legacy ephemeral index):
			# stay unavailable instead of silently jumping to another site.
			_kind = want_kind
			_id = want_id
			_dossier = {}
			_unavailable = true
			_sync_overlay()
			if _tab() == 1:
				_build_browse()
			else:
				_build_unavailable()
			return

	if want_kind != _kind or want_id != _id:
		_focused_event = {}
		opened["event_open"] = {}
	_kind = want_kind
	_id = want_id
	_dossier = main.sim.get_historical_atlas_subject(_kind, _id) if _valid_subject_ref(_kind, _id) else {}
	if _dossier.is_empty() or not _dossier.get("valid", false):
		_unavailable = has_explicit
		if not has_explicit:
			var fallback := _pick_default_subject()
			_kind = String(fallback["kind"])
			_id = fallback["id"]
			opened["kind"] = _kind
			opened["id"] = _id
			_dossier = main.sim.get_historical_atlas_subject(_kind, _id) if _valid_subject_ref(_kind, _id) else {}
			_unavailable = false
	else:
		_unavailable = false

	# Keep scrubbed year clamped to [1, _current_year]; default to Present (_current_year).
	var stored_scrub := int(opened.get("scrub_year", -1))
	if stored_scrub < 1 or stored_scrub > _current_year or bool(opened.get("at_present", true)):
		_scrub_year = _current_year
		opened["scrub_year"] = _scrub_year
		opened["at_present"] = true
	else:
		_scrub_year = clampi(stored_scrub, 1, _current_year)

	_sync_overlay()

	if _tab() == 1:
		_build_browse()
		return
	if _unavailable:
		_build_unavailable()
		return
	if _dossier.is_empty():
		add_child(para("No recorded communities exist on this world yet."))
		return
	_build_story()


static func _valid_subject_ref(kind: String, ref: Variant) -> bool:
	if kind == "":
		return false
	if kind == "ruin":
		return (typeof(ref) == TYPE_STRING or typeof(ref) == TYPE_STRING_NAME) and String(ref) != ""
	return typeof(ref) == TYPE_INT and int(ref) >= 0


func select_subject(new_kind: String, new_id: Variant, fly := true) -> void:
	opened["kind"] = new_kind
	opened["id"] = new_id
	opened["tab"] = 0
	opened["at_present"] = true
	opened["scrub_year"] = _current_year
	opened["event_open"] = {}
	_focused_event = {}
	shell.refresh_page()
	shell.refit()
	if fly and _valid_subject_ref(new_kind, new_id):
		var dos: Dictionary = main.sim.get_historical_atlas_subject(new_kind, new_id)
		if not dos.is_empty() and dos.get("valid", false):
			_frame_dossier(dos)


func _build_unavailable() -> void:
	var box := section("Record unavailable")
	var msg := "This historical record is no longer available and will not be replaced with a different site."
	match _kind:
		"ruin":
			msg = "This abandoned site is no longer present in the world's surviving ruin records. Ruins can wear away with time or be pruned past the 384-site limit."
		"event":
			msg = "This chronicle entry is no longer available. The daily record holds the latest 240 entries."
		"settlement":
			msg = "This settlement is no longer living, so its dossier cannot be shown."
		"people":
			msg = "This people record could not be found."
	box.add_child(para(msg, ShellTheme.TEXT))
	var act := HBoxContainer.new()
	act.add_theme_constant_override("separation", 8)
	act.add_child(ShellTheme.button("Browse records", func():
		opened["tab"] = 1
		shell.refresh_page()
		shell.refit()))
	box.add_child(act)


func _pick_default_subject() -> Dictionary:
	var settlements: Array = _index.get("settlements", [])
	if not settlements.is_empty():
		# Prefer an established settlement that has a recorded parent or daughter so the player
		# immediately discovers a multi-location story when one exists.
		var best: Dictionary = settlements[0]
		var best_score := -1.0
		for s in settlements:
			var sc := float(s.get("population", 0.0)) * 0.01
			if int(s.get("parent", -1)) >= 0 and bool(s.get("parent_alive", false)):
				sc += 400.0
			sc += float(int(s.get("daughter_count", 0))) * 150.0
			if bool(s.get("above_flood", false)):
				sc += 120.0
			if sc > best_score:
				best_score = sc
				best = s
		return {"kind": "settlement", "id": int(best["id"])}
	var peoples: Array = _index.get("peoples", [])
	if not peoples.is_empty():
		return {"kind": "people", "id": int(peoples[0]["id"])}
	var ruins: Array = _index.get("ruins", [])
	if not ruins.is_empty():
		return {"kind": "ruin", "id": String(ruins[0].get("key", ""))}
	return {"kind": "", "id": -1}


func _sync_overlay() -> void:
	if main == null or main.society_view == null or main.society_view.atlas_overlay == null:
		return
	if _dossier.is_empty() or not _dossier.get("valid", false):
		main.society_view.atlas_overlay.clear()
		return
	main.society_view.atlas_overlay.set_atlas_state(_dossier, _scrub_year, _focused_event, func(k: String, target_ref: Variant):
		select_subject(k, target_ref, true))


# --- Story Tab -----------------------------------------------------------------------------------

func _build_story() -> void:
	_build_summary_and_strip()
	_build_scrubber()
	_build_map_key()
	_build_milestones()
	_build_relationships()
	_build_limits_disclosure()


func _build_summary_and_strip() -> void:
	var box := section("")
	var skind := String(_dossier["kind"])
	var items: Array = []
	if skind == "settlement":
		var rank_s := sentence(String(_dossier.get("rank_name", "village")))
		items = [
			["Founded", "Year %d" % int(_dossier["year_num"]), ShellTheme.GOLD_SOFT],
			["People", Part2Hud.chip_name({"name": String(_dossier.get("people_name", ""))}), ShellTheme.TEXT],
			["Present", "%s · %s" % [rank_s, Part2Hud.short_number(float(_dossier["population"]))], ShellTheme.TEXT],
		]
	elif skind == "people":
		var alive: bool = bool(_dossier.get("alive", true))
		var gcount := int(_dossier.get("groups", 0))
		items = [
			["Origin", "Year %d" % int(_dossier["year_num"]), ShellTheme.GOLD_SOFT],
			["Places", "%d living" % gcount if alive else "Extinct", ShellTheme.TEXT if alive else ShellTheme.LOSS],
			["Branches", "%d" % (_dossier.get("branches", []) as Array).size(), ShellTheme.TEXT],
		]
	elif skind == "ruin":
		items = [
			["Ended", "Year %d" % int(_dossier["year_num"]), ShellTheme.LOSS],
			["Cause", sentence(String(_dossier.get("cause_name", ""))), ShellTheme.GOLD_SOFT],
			["Built of", sentence(String(_dossier.get("material_name", ""))), ShellTheme.TEXT],
		]
	elif skind == "event":
		items = [
			["Year", "Year %d" % int(_dossier["year_num"]), ShellTheme.GOLD_SOFT],
			["Kind", String(CATEGORY_LABELS.get(String(_dossier.get("category", "")), "Record")), ShellTheme.TEXT],
		]
	if not items.is_empty():
		box.add_child(metric_strip(items))

	var summary := String(_dossier.get("summary", ""))
	if summary != "":
		box.add_child(para(summary, ShellTheme.TEXT))


func _build_scrubber() -> void:
	var plate := PanelContainer.new()
	plate.add_theme_stylebox_override("panel", ShellTheme._row(ShellTheme.WELL, 10, Color(ShellTheme.ACCENT, 0.24)))
	add_child(plate)
	var col := VBoxContainer.new()
	col.add_theme_constant_override("separation", 6)
	plate.add_child(col)

	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 8)
	col.add_child(head)
	_scrub_label = ShellTheme.label(_scrub_heading_text(), ShellTheme.BODY, ShellTheme.GOLD_SOFT, ShellTheme.bold())
	head.add_child(_scrub_label)

	var events: Array = _dossier.get("events", [])
	var step_row := HBoxContainer.new()
	step_row.add_theme_constant_override("separation", 4)
	head.add_child(step_row)
	var prev_btn := ShellTheme.button("‹", func(): _step_milestone(-1), "QuietButton")
	prev_btn.accessibility_name = "Previous recorded milestone"
	prev_btn.tooltip_text = "Step to the previous recorded milestone"
	prev_btn.disabled = events.size() <= 1
	step_row.add_child(prev_btn)
	var next_btn := ShellTheme.button("›", func(): _step_milestone(1), "QuietButton")
	next_btn.accessibility_name = "Next recorded milestone"
	next_btn.tooltip_text = "Step to the next recorded milestone"
	next_btn.disabled = events.size() <= 1
	step_row.add_child(next_btn)
	if _scrub_year < _current_year:
		var now_btn := ShellTheme.button("Present", func(): _set_scrub_year(_current_year), "QuietButton")
		now_btn.tooltip_text = "Return the atlas view to the present year (%d)" % _current_year
		step_row.add_child(now_btn)

	_scrub_slider = HSlider.new()
	_scrub_slider.min_value = 1.0
	_scrub_slider.max_value = float(maxi(1, _current_year))
	_scrub_slider.step = 1.0
	_scrub_slider.value = float(_scrub_year)
	_scrub_slider.editable = _current_year > 1
	_scrub_slider.accessibility_name = "Historical year selector"
	_scrub_slider.tooltip_text = "Filter displayed historical records by year without changing simulation time"
	_scrub_slider.value_changed.connect(func(val: float):
		var y := clampi(roundi(val), 1, _current_year)
		if y != _scrub_year:
			_set_scrub_year(y))
	col.add_child(_scrub_slider)

	var note_text := ""
	var note_col := ShellTheme.MUTED
	if _scrub_year < _current_year:
		note_text = "Showing recorded history through Year %d · Terrain and borders show the present world (Year %d)." % [_scrub_year, _current_year]
		note_col = ShellTheme.ACUMEN
		var rec_pop := _recorded_population_at(_scrub_year)
		if not rec_pop.is_empty():
			note_text += " Recorded population (Year %d): %s." % [int(rec_pop["year_num"]), Part2Hud.num(float(rec_pop["population"]))]
	elif _current_year <= 1:
		note_text = "Year 1 · Simulation clock is unchanged while exploring the atlas."
	else:
		note_text = "Move the slider or step ‹ › to trace history through time without altering simulation state."
	_scrub_note = small(note_text, note_col)
	col.add_child(_scrub_note)


func _scrub_heading_text() -> String:
	if _scrub_year >= _current_year:
		return "Timeline · Year %d (Present)" % _current_year
	return "Timeline · Year %d of %d" % [_scrub_year, _current_year]


func _set_scrub_year(y: int) -> void:
	_scrub_year = clampi(y, 1, _current_year)
	opened["scrub_year"] = _scrub_year
	opened["at_present"] = _scrub_year >= _current_year
	if not _focused_event.is_empty() and int(_focused_event.get("year_num", 1)) > _scrub_year:
		_focused_event = {}
	_sync_overlay()
	shell.refresh_page()


func _step_milestone(delta: int) -> void:
	var events: Array = _dossier.get("events", [])
	if events.is_empty():
		return
	# Find current milestone index.
	var cur := -1
	if not _focused_event.is_empty():
		var fkey := _event_key(_focused_event)
		for i in events.size():
			if _event_key(events[i]) == fkey:
				cur = i
				break
	if cur < 0:
		for i in events.size():
			if int(events[i].get("year_num", 1)) <= _scrub_year:
				cur = i
	var nxt := clampi(cur + delta, 0, events.size() - 1)
	var ev: Dictionary = events[nxt]
	_focused_event = ev
	var yr := clampi(int(ev.get("year_num", _current_year)), 1, _current_year)
	_scrub_year = yr
	opened["scrub_year"] = yr
	opened["at_present"] = yr >= _current_year
	var open_map: Dictionary = opened.get("event_open", {})
	open_map[_event_key(ev)] = true
	opened["event_open"] = open_map
	_sync_overlay()
	if bool(ev.get("has_place", false)):
		var dir: Vector3 = ev.get("direction", Vector3.ZERO)
		if dir != Vector3.ZERO:
			main.travel.to_land(dir, String(ev.get("title", "")), 140.0)
	shell.refresh_page()


func _recorded_population_at(year_num: int) -> Dictionary:
	var best := {}
	for pt in _dossier.get("recorded_population", []):
		var y := int(pt.get("year_num", 0))
		if y <= year_num and (best.is_empty() or y > int(best["year_num"])):
			best = pt
	return best


func _build_map_key() -> void:
	var key_bar := AtlasLegendStrip.new()
	key_bar.custom_minimum_size = Vector2(0, 26)
	add_child(key_bar)


func _build_milestones() -> void:
	var all_events: Array = _dossier.get("events", [])
	var visible_events: Array = all_events.filter(func(e): return int(e.get("year_num", 1)) <= _scrub_year)
	var heading := "Recorded timeline" if _scrub_year >= _current_year else "Recorded up to Year %d" % _scrub_year
	var right := "%d %s" % [visible_events.size(), "moment" if visible_events.size() == 1 else "moments"]
	var box := section_headed(heading, right)

	if visible_events.is_empty():
		var msg := "No recorded moments appear by Year %d." % _scrub_year if not all_events.is_empty() \
			else "This world's story has just begun. As centuries pass, migrations, discoveries, branches and ruins will gather here."
		box.add_child(small(msg))
		return

	# Progressive disclosure: pick up to MILESTONES_SHOWN most meaningful milestones in chronological order,
	# and tuck the full chronology behind a clear toggle button when more exist.
	var show_all: bool = bool(opened.get("all_events", false))
	var shown: Array = visible_events
	if not show_all and visible_events.size() > MILESTONES_SHOWN:
		var ranked := []
		for i in visible_events.size():
			var ev: Dictionary = visible_events[i]
			var is_focused := _is_focused_event(ev)
			var score := int(ev.get("importance", 1)) * 10 + (50 if is_focused else 0) + (5 if i == 0 or i == visible_events.size() - 1 else 0)
			ranked.append({"idx": i, "score": score})
		ranked.sort_custom(func(a, b): return int(a["score"]) > int(b["score"]))
		var keep_idx := []
		for item in ranked.slice(0, MILESTONES_SHOWN):
			keep_idx.append(int(item["idx"]))
		keep_idx.sort()
		shown = []
		for idx in keep_idx:
			shown.append(visible_events[idx])

	for ev in shown:
		box.add_child(_event_row(ev))

	if visible_events.size() > MILESTONES_SHOWN:
		var toggle_btn := ShellTheme.button(
			"Show key moments only" if show_all else "Show full chronology (%d recorded moments)" % visible_events.size(),
			func():
				opened["all_events"] = not bool(opened.get("all_events", false))
				shell.refresh_page()
				shell.refit(),
			"QuietButton")
		toggle_btn.alignment = HORIZONTAL_ALIGNMENT_LEFT
		toggle_btn.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
		box.add_child(toggle_btn)


func _event_key(ev: Dictionary) -> String:
	var sk := String(ev.get("source_key", ""))
	if sk != "":
		return "%s:%s:%d" % [String(ev.get("source", "")), sk, int(ev.get("year_num", 0))]
	return "%s:%d:%d" % [String(ev.get("source", "")), int(ev.get("source_id", -1)), int(ev.get("year_num", 0))]


func _is_focused_event(ev: Dictionary) -> bool:
	return not _focused_event.is_empty() and _event_key(ev) == _event_key(_focused_event)


func _event_row(ev: Dictionary) -> Control:
	var ek := _event_key(ev)
	var open_map: Dictionary = opened.get("event_open", {})
	var expanded: bool = bool(open_map.get(ek, false)) or _is_focused_event(ev)
	var cat := String(ev.get("category", "milestone"))
	var cat_label := String(CATEGORY_LABELS.get(cat, "Event"))
	var col: Color = CATEGORY_COLOURS.get(cat, ShellTheme.ACCENT)
	var yr := int(ev.get("year_num", 1))
	var title_s := String(ev.get("title", ""))

	var wrap := VBoxContainer.new()
	wrap.add_theme_constant_override("separation", 4)

	var b := choice(title_s, cat_label, "Yr %d" % yr, func():
		var om: Dictionary = opened.get("event_open", {})
		om[ek] = not bool(om.get(ek, false))
		opened["event_open"] = om
		_focused_event = ev if bool(om[ek]) else {}
		_sync_overlay()
		if bool(om[ek]) and bool(ev.get("has_place", false)):
			var dir: Vector3 = ev.get("direction", Vector3.ZERO)
			if dir != Vector3.ZERO:
				main.travel.to_land(dir, title_s, 160.0)
		shell.refresh_page()
		shell.refit(),
		col, "FocusRow" if _is_focused_event(ev) else "ListRow")
	wrap.add_child(b)

	if expanded:
		var det := VBoxContainer.new()
		det.add_theme_constant_override("separation", 4)
		var inset := MarginContainer.new()
		inset.add_theme_constant_override("margin_left", 10)
		inset.add_theme_constant_override("margin_bottom", 4)
		inset.add_child(det)
		var detail_s := String(ev.get("detail", ""))
		if detail_s != "":
			det.add_child(small(detail_s, ShellTheme.TEXT))
		var cause_s := String(ev.get("recorded_cause", ""))
		if cause_s != "":
			det.add_child(small("Recorded cause: " + cause_s, ShellTheme.GOLD_SOFT))
		var eff_s := String(ev.get("effect", ""))
		if eff_s != "":
			det.add_child(small("Recorded effect: " + eff_s))
		if bool(ev.get("has_before", false)):
			var bf := "Before: %s people" % Part2Hud.num(float(ev.get("before_people", 0.0)))
			if bool(ev.get("has_after", false)):
				bf += " → After: %s people" % Part2Hud.num(float(ev.get("after_people", 0.0)))
			det.add_child(small(bf))
		var act_row := HBoxContainer.new()
		act_row.add_theme_constant_override("separation", 12)
		if bool(ev.get("has_place", false)):
			var dir: Vector3 = ev.get("direction", Vector3.ZERO)
			if dir != Vector3.ZERO:
				act_row.add_child(ShellTheme.button("Jump on map", func(): main.travel.to_land(dir, title_s, 120.0), "QuietButton"))
		var tk := String(ev.get("target_kind", ""))
		var tref: Variant = String(ev.get("target_key", "")) if tk == "ruin" else int(ev.get("target_id", -1))
		if _valid_subject_ref(tk, tref) and not (tk == _kind and tref == _id):
			var open_lbl := "Inspect %s" % ({"settlement": "settlement", "people": "people", "ruin": "site", "event": "record chain"}.get(tk, "subject"))
			act_row.add_child(ShellTheme.button(open_lbl, func(): select_subject(tk, tref, true), "QuietButton"))
		if act_row.get_child_count() > 0:
			det.add_child(act_row)
		wrap.add_child(inset)
	return wrap


func _build_relationships() -> void:
	var skind := String(_dossier["kind"])
	if skind == "settlement":
		_build_settlement_links()
	elif skind == "people":
		_build_people_links()
	elif skind == "ruin":
		_build_ruin_links()
	elif skind == "event":
		_build_event_links()


func _build_settlement_links() -> void:
	var ancs: Array = _dossier.get("ancestors", [])
	var kids: Array = _dossier.get("daughters", []).filter(func(d): return int(d.get("year_num", 1)) <= _scrub_year)
	var ruins: Array = _dossier.get("related_ruins", []).filter(func(r): return int(r.get("year_num", 1)) <= _scrub_year)
	var origin_missing: bool = bool(_dossier.get("origin_missing", false))

	var box := section("Origins & descendants")
	if ancs.is_empty():
		if origin_missing:
			box.add_child(small("Founded from an earlier settlement that is no longer in the records."))
		else:
			box.add_child(small("One of the original communities — no earlier parent settlement."))
	else:
		var direct: Dictionary = ancs[0]
		var ak := "settlement" if bool(direct.get("alive", true)) else "ruin"
		var aref: Variant = int(direct["id"]) if ak == "settlement" else String(direct.get("ruin_key", ""))
		var dist_s := "%s km" % Part2Hud.num(roundf(float(direct.get("distance_km", 0.0))))
		var sub := "Parent settlement · %s%s" % [dist_s, " across water" if bool(direct.get("across_water", false)) else ""]
		if not bool(direct.get("alive", true)):
			sub = "Former parent site (now abandoned) · " + dist_s
		box.add_child(link_row(String(direct["name"]), sub, "Origin", func(): select_subject(ak, aref, true), ShellTheme.GOLD_TITLE))
		if ancs.size() > 1:
			box.add_child(more("ancestry", "earlier ancestral line (%d more generations)" % (ancs.size() - 1), func(into: Control):
				for a in ancs.slice(1):
					var k2 := "settlement" if bool(a.get("alive", true)) else "ruin"
					var r2: Variant = int(a["id"]) if k2 == "settlement" else String(a.get("ruin_key", ""))
					into.add_child(link_row(String(a["name"]), "Generation -%d · founded year %d" % [int(a["depth"]), int(a["year_num"])],
						"Living" if bool(a.get("alive", true)) else "Ruins", func(): select_subject(k2, r2, true)))))

	if not kids.is_empty():
		var desc_total := int(_dossier.get("descendant_count", kids.size()))
		box.add_child(small("Daughter settlements (%d direct%s):" % [kids.size(), ", %d total descendants" % desc_total if desc_total > kids.size() else ""]))
		for d_item in kids.slice(0, 4):
			box.add_child(_daughter_row(d_item))
		if kids.size() > 4:
			box.add_child(more("daughters", "%d more daughter settlements" % (kids.size() - 4), func(into: Control):
				for d_item in kids.slice(4):
					into.add_child(_daughter_row(d_item))))

	if not ruins.is_empty():
		box.add_child(small("Related abandoned or former sites:"))
		for rm in ruins:
			var rkey := String(rm.get("key", ""))
			box.add_child(link_row(String(rm["name"]), "Ended year %d (%s)" % [int(rm["year_num"]), String(rm["cause_name"])],
				"Site", func(): select_subject("ruin", rkey, true), ShellTheme.LOSS))

	# Direct link to its people's lineage.
	var pid := int(_dossier.get("people", -1))
	if pid >= 0:
		box.add_child(link_row(String(_dossier.get("people_name", "Their people")), "Explore this people's ancestry and cultural branches",
			"People", func(): select_subject("people", pid, true), ShellTheme.ACCENT))


func _daughter_row(d_item: Dictionary) -> Control:
	var cid := int(d_item["id"])
	var sub := "Founded year %d · %s km%s" % [int(d_item["year_num"]),
		Part2Hud.num(roundf(float(d_item.get("distance_km", 0.0)))),
		" across water" if bool(d_item.get("across_water", false)) else ""]
	if int(d_item.get("daughter_count", 0)) > 0:
		sub += " · %d own daughters" % int(d_item["daughter_count"])
	return link_row(String(d_item["name"]), sub, Part2Hud.short_number(float(d_item["population"])),
		func(): select_subject("settlement", cid, true))


func _build_people_links() -> void:
	var ancs: Array = _dossier.get("ancestors", [])
	var branches: Array = _dossier.get("branches", []).filter(func(b): return int(b.get("year_num", 1)) <= _scrub_year)
	var siblings: Array = _dossier.get("siblings", []).filter(func(sb): return int(sb.get("year_num", 1)) <= _scrub_year)
	var full_lin: Array = _dossier.get("full_lineage", []).filter(func(ln): return int(ln.get("year_num", 1)) <= _scrub_year)

	var box := section("Lineage & divergence")
	if ancs.is_empty():
		box.add_child(small("Founding lineage — all later peoples of this world trace back here."))
	else:
		var parent_p: Dictionary = ancs[0]
		var pid := int(parent_p["id"])
		var bar := String(_dossier.get("barrier", ""))
		var sub := "Parent people · parted year %d" % int(_dossier["year_num"])
		if bar != "" and bar != "distance":
			sub += " (%s)" % bar
		box.add_child(link_row(String(parent_p["name"]), sub,
			"Living" if bool(parent_p.get("alive", true)) else "Extinct",
			func(): select_subject("people", pid, true), ShellTheme.GOLD_TITLE))

	if not branches.is_empty():
		box.add_child(small("Direct cultural branches:"))
		for br in branches.slice(0, 4):
			box.add_child(_branch_row(br))
		if branches.size() > 4:
			box.add_child(more("branches", "%d more branches" % (branches.size() - 4), func(into: Control):
				for br in branches.slice(4):
					into.add_child(_branch_row(br))))
	elif not ancs.is_empty():
		box.add_child(small("No later peoples have branched off from them yet."))

	if not siblings.is_empty():
		box.add_child(more("siblings", "%d related sibling %s" % [siblings.size(), "people" if siblings.size() == 1 else "peoples"], func(into: Control):
			for sb in siblings:
				var sid := int(sb["id"])
				var u := float(sb.get("understanding", 1.0))
				var speech_s := "Shared speech" if u >= 0.8 else ("Partially intelligible" if u >= 0.45 else "Separate languages")
				into.add_child(link_row(String(sb["name"]), "Parted year %d · %s" % [int(sb["year_num"]), speech_s],
					"Living" if bool(sb.get("alive", true)) else "Extinct",
					func(): select_subject("people", sid, true)))))

	if full_lin.size() > branches.size():
		box.add_child(more("full_lineage", "full descendant tree (%d peoples)" % full_lin.size(), func(into: Control):
			for ln in full_lin:
				var lid := int(ln["id"])
				var pad := "  ".repeat(maxi(0, int(ln["depth"]) - 1)) + "↳ "
				into.add_child(link_row(pad + String(ln["name"]), "Parted year %d" % int(ln["year_num"]),
					"Living" if bool(ln.get("alive", true)) else "Extinct",
					func(): select_subject("people", lid, true)))))

	# Notable settlements & abandoned sites.
	var places: Array = _dossier.get("notable_places", []).filter(func(pl): return int(pl.get("year_num", 1)) <= _scrub_year)
	if not places.is_empty():
		var pbox := section("Key settlements")
		for pl in places.slice(0, 4):
			var gid := int(pl["id"])
			pbox.add_child(link_row(String(pl["name"]), "Founded year %d" % int(pl["year_num"]),
				Part2Hud.short_number(float(pl["population"])), func(): select_subject("settlement", gid, true)))
		if places.size() > 4:
			pbox.add_child(more("more_places", "%d more places" % (places.size() - 4), func(into: Control):
				for pl in places.slice(4):
					var gid := int(pl["id"])
					into.add_child(link_row(String(pl["name"]), "Founded year %d" % int(pl["year_num"]),
						Part2Hud.short_number(float(pl["population"])), func(): select_subject("settlement", gid, true)))))

	var contacts: Array = _dossier.get("contacts", []).filter(func(c): return int(c.get("year_num", 1)) <= _scrub_year)
	if not contacts.is_empty():
		var cbox := section("Contacts & recorded routes")
		for c in contacts.slice(0, 4):
			var oid := int(c["other_id"])
			var mode_s := "Recorded sea route" if bool(c.get("has_recorded_path", false)) and bool(c.get("sea", false)) \
				else ("Recorded overland route" if bool(c.get("has_recorded_path", false)) else "Met year %d" % int(c["year_num"]))
			var tag: String = "War" if bool(c.get("war", false)) else String(["Met", "Trade", "Raids"][clampi(int(c.get("state", 0)), 0, 2)])
			cbox.add_child(link_row(String(c["other_name"]), mode_s, tag, func(): select_subject("people", oid, true),
				ShellTheme.LOSS if bool(c.get("war", false)) else ShellTheme.GAIN))

	var ruins: Array = _dossier.get("ruins", []).filter(func(r): return int(r.get("year_num", 1)) <= _scrub_year)
	if not ruins.is_empty():
		var rbox := section("Abandoned sites")
		for rm in ruins.slice(0, 4):
			var rkey := String(rm.get("key", ""))
			rbox.add_child(link_row(String(rm["name"]), "Year %d · %s" % [int(rm["year_num"]), String(rm["cause_name"])],
				"Site", func(): select_subject("ruin", rkey, true), ShellTheme.LOSS))
		if ruins.size() > 4:
			rbox.add_child(more("more_ruins", "%d more abandoned sites" % (ruins.size() - 4), func(into: Control):
				for rm in ruins.slice(4):
					var rkey := String(rm.get("key", ""))
					into.add_child(link_row(String(rm["name"]), "Year %d · %s" % [int(rm["year_num"]), String(rm["cause_name"])],
						"Site", func(): select_subject("ruin", rkey, true), ShellTheme.LOSS))))


func _branch_row(br: Dictionary) -> Control:
	var bid := int(br["id"])
	var u := float(br.get("understanding", 1.0))
	var speech := "same speech" if u >= 0.8 else ("partial speech" if u >= 0.45 else "distinct language")
	var sub := "Parted year %d · %s" % [int(br["year_num"]), speech]
	var end := Part2Hud.short_number(float(br["population"])) if bool(br.get("alive", true)) else "Extinct"
	return link_row(String(br["name"]), sub, end, func(): select_subject("people", bid, true),
		ShellTheme.TEXT if bool(br.get("alive", true)) else ShellTheme.LOSS)


func _build_ruin_links() -> void:
	var box := section("Connections")
	var pid := int(_dossier.get("people", -1))
	if pid >= 0:
		box.add_child(link_row(String(_dossier.get("people_name", "")),
			"People who lived here",
			"Living" if bool(_dossier.get("people_alive", false)) else "Extinct",
			func(): select_subject("people", pid, true),
			ShellTheme.TEXT if bool(_dossier.get("people_alive", false)) else ShellTheme.LOSS))
	if bool(_dossier.get("group_alive", false)):
		var gid := int(_dossier.get("group", -1))
		box.add_child(link_row(String(_dossier.get("group_name", "")), "Relocated settlement still standing",
			"Settlement", func(): select_subject("settlement", gid, true), ShellTheme.GAIN))
	var clue := String(_dossier.get("clue", ""))
	if clue != "":
		box.add_child(small("Site record: " + clue))


func _build_event_links() -> void:
	var box := section("Related on the map")
	var pid := int(_dossier.get("people", -1))
	if pid >= 0:
		box.add_child(link_row(String(_dossier.get("people_name", "")), "Explore this people's history",
			"People", func(): select_subject("people", pid, true)))
	var gid := int(_dossier.get("nearest_group", -1))
	if gid >= 0:
		box.add_child(link_row(String(_dossier.get("nearest_group_name", "")), "Nearest living settlement to this event",
			"Settlement", func(): select_subject("settlement", gid, true)))


func _build_limits_disclosure() -> void:
	var limits: PackedStringArray = _dossier.get("limits", PackedStringArray())
	if limits.is_empty():
		return
	add_child(more("limits", "what this record can and cannot show", func(into: Control):
		for line in limits:
			into.add_child(small("• " + String(line)))))


# --- Browse Tab ----------------------------------------------------------------------------------

func _build_browse() -> void:
	var search := LineEdit.new()
	search.placeholder_text = "Filter by name, people, or event…"
	search.text = _search_text
	search.clear_button_enabled = true
	search.accessibility_name = "Filter historical atlas subjects"
	search.text_changed.connect(func(t: String):
		opened["search"] = t
		_search_text = t
		shell.refresh_page())
	add_child(search)

	var settlements: Array = _index.get("settlements", [])
	var peoples: Array = _index.get("peoples", [])
	var ruins: Array = _index.get("ruins", [])
	var events: Array = _index.get("events", [])
	var extinct := int(_index.get("extinct_peoples", 0))

	var cat_row := HBoxContainer.new()
	cat_row.add_theme_constant_override("separation", 4)
	add_child(cat_row)
	var cats := [
		["Places (%d)" % settlements.size(), 0],
		["Peoples (%d)" % peoples.size(), 1],
		["Ruins (%d)" % ruins.size(), 2],
		["Events (%d)" % events.size(), 3],
	]
	for c in cats:
		var idx: int = c[1]
		var b := ShellTheme.button(String(c[0]), func():
			opened["browse_cat"] = idx
			opened["browse_more"] = false
			shell.refresh_page()
			shell.refit(), "TabButton")
		b.toggle_mode = true
		b.set_pressed_no_signal(_browse_cat == idx)
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		cat_row.add_child(b)

	var q := _search_text.strip_edges().to_lower()
	var box := section("")
	var show_more := bool(opened.get("browse_more", false))
	var cap := 120 if show_more else BROWSE_PAGE_SIZE

	if _browse_cat == 0:
		var list := settlements.filter(func(s): return q == "" or String(s["name"]).to_lower().contains(q) or String(s["people_name"]).to_lower().contains(q))
		list.sort_custom(func(a, b): return float(a["population"]) > float(b["population"]))
		if list.is_empty():
			box.add_child(small("No matching settlements."))
		for s in list.slice(0, cap):
			var sid := int(s["id"])
			var sub := "%s · founded year %d" % [String(s["people_name"]), int(s["year_num"])]
			if int(s.get("daughter_count", 0)) > 0:
				sub += " · %d %s" % [int(s["daughter_count"]), "daughter" if int(s["daughter_count"]) == 1 else "daughters"]
			box.add_child(link_row(String(s["name"]), sub, Part2Hud.short_number(float(s["population"])),
				func(): select_subject("settlement", sid, true)))
		if not show_more and list.size() > cap:
			box.add_child(_show_more_btn(list.size() - cap))

	elif _browse_cat == 1:
		if extinct > 0:
			box.add_child(small("Includes %d extinct %s preserved in historical memory." % [extinct, "people" if extinct == 1 else "peoples"]))
		var list := peoples.filter(func(p): return q == "" or String(p["name"]).to_lower().contains(q))
		list.sort_custom(func(a, b): return [bool(a["alive"]), float(a["population"])] > [bool(b["alive"]), float(b["population"])])
		if list.is_empty():
			box.add_child(small("No matching peoples."))
		for p in list.slice(0, cap):
			var pid := int(p["id"])
			var alive: bool = bool(p["alive"])
			var sub := "Since year %d · %s" % [int(p["year_num"]), String(p["way_name"])]
			if int(p.get("branch_count", 0)) > 0:
				sub += " · %d %s" % [int(p["branch_count"]), "branch" if int(p["branch_count"]) == 1 else "branches"]
			var end := Part2Hud.short_number(float(p["population"])) if alive else "Extinct"
			box.add_child(link_row(String(p["name"]), sub, end, func(): select_subject("people", pid, true),
				ShellTheme.TEXT if alive else ShellTheme.LOSS))
		if not show_more and list.size() > cap:
			box.add_child(_show_more_btn(list.size() - cap))

	elif _browse_cat == 2:
		var list := ruins.filter(func(r): return q == "" or String(r["name"]).to_lower().contains(q) or String(r["people_name"]).to_lower().contains(q) or String(r["cause_name"]).to_lower().contains(q))
		list.sort_custom(func(a, b): return float(a["years"]) > float(b["years"]))
		if list.is_empty():
			box.add_child(small("No abandoned settlements or ruins have been recorded in this world yet." if ruins.is_empty() else "No matching abandoned sites."))
		for r in list.slice(0, cap):
			var rkey := String(r.get("key", ""))
			var sub := "%s · %s · %s" % [String(r["people_name"]), sentence(String(r["cause_name"])), String(r["left"])]
			box.add_child(link_row(String(r["name"]), sub, "Yr %d" % int(r["year_num"]),
				func(): select_subject("ruin", rkey, true), ShellTheme.LOSS))
		if not show_more and list.size() > cap:
			box.add_child(_show_more_btn(list.size() - cap))

	elif _browse_cat == 3:
		var list := events.filter(func(e): return q == "" or String(e["title"]).to_lower().contains(q) or String(e["text"]).to_lower().contains(q))
		list.reverse()
		if list.is_empty():
			box.add_child(small("No matching recorded events."))
		for e in list.slice(0, cap):
			var eid := int(e["id"])
			var cat := String(e.get("category", "milestone"))
			box.add_child(link_row(String(e["title"]), String(CATEGORY_LABELS.get(cat, "Record")), "Yr %d" % int(e["year_num"]),
				func(): select_subject("event", eid, true), CATEGORY_COLOURS.get(cat, ShellTheme.ACCENT)))
		if not show_more and list.size() > cap:
			box.add_child(_show_more_btn(list.size() - cap))


func _show_more_btn(remaining: int) -> Button:
	var b := ShellTheme.button("Show %d more" % remaining, func():
		opened["browse_more"] = true
		shell.refresh_page()
		shell.refit(), "QuietButton")
	b.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	return b


# --- Camera framing & Footer --------------------------------------------------------------------

func _frame_dossier(dos: Dictionary) -> void:
	if dos.is_empty() or not dos.get("valid", false):
		return
	var anchor: Vector3 = (dos.get("direction", Vector3.ZERO) as Vector3).normalized()
	if anchor == Vector3.ZERO:
		return
	# Compute angular span across subject and its primary active endpoints.
	var span := 0.0
	var pts: Array[Vector3] = [anchor]
	for lk in dos.get("links", []):
		if int(lk.get("year_num", 1)) > _scrub_year:
			continue
		if not bool(lk.get("primary", false)):
			continue
		var f: Vector3 = (lk.get("from", Vector3.ZERO) as Vector3).normalized()
		var t: Vector3 = (lk.get("to", Vector3.ZERO) as Vector3).normalized()
		if f != Vector3.ZERO:
			pts.append(f)
		if t != Vector3.ZERO:
			pts.append(t)
	var mid := Vector3.ZERO
	for pt in pts:
		mid += pt
	mid = mid.normalized() if mid.length_squared() > 1e-8 else anchor
	for pt in pts:
		span = maxf(span, mid.angle_to(pt))
	if span < 0.005:
		if String(dos.get("kind", "")) == "settlement":
			var g: Dictionary = main.sim.get_group(int(dos["id"]))
			if not g.is_empty():
				main.travel.to_town(g, false)
				return
		main.travel.to_land(anchor, String(dos.get("name", "")), 90.0)
	else:
		var clear := clampf((shell.size.x - preferred_width() - GameShell.EDGE) / maxf(shell.size.y, 1.0), 0.7, 1.4)
		main.travel.over(mid, clampf(span * 2.5 / clear, 0.03, 0.85))


func footer() -> Array[Control]:
	var out: Array[Control] = []
	if not _dossier.is_empty() and _dossier.get("valid", false):
		out.append(ShellTheme.button("Frame on map", func(): _frame_dossier(_dossier)))
		if _kind == "settlement" and bool(_dossier.get("alive", true)):
			var gid := int(_id)
			out.append(ShellTheme.button("Inspect place", func(): shell.open_place(gid, false, false)))
		elif _kind == "people" and bool(_dossier.get("alive", true)):
			var pid := int(_id)
			out.append(ShellTheme.button("Inspect people", func(): shell.open("people", {"people": pid}, "new")))
	out.append(ShellTheme.button("Exit Atlas", func(): shell.close(), "QuietButton"))
	return out


# Inline cartographic legend distinguishing recorded routes from known endpoint arcs.
class AtlasLegendStrip extends Control:
	func _init() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _draw() -> void:
		var font := ShellTheme.regular()
		var fs := mini(ShellTheme.px(ShellTheme.MIN_FONT - 1), 17)
		var y := size.y * 0.5
		var x := 2.0
		var ty := y + (font.get_ascent(fs) - font.get_descent(fs)) * 0.5
		var compact := size.x < 430.0 or ShellTheme.text_scale > 1.15

		# 1. Dashed arc swatch: known endpoints (route unrecorded)
		draw_line(Vector2(x, y), Vector2(x + 7.0, y), AtlasOverlay.GOLD, 2.2, true)
		draw_line(Vector2(x + 11.0, y), Vector2(x + 18.0, y), AtlasOverlay.GOLD, 2.2, true)
		x += 23.0
		var t1 := "Endpoints" if compact else "Endpoints (unrecorded route)"
		draw_string(font, Vector2(x, ty), t1, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, ShellTheme.MUTED)
		x += font.get_string_size(t1, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x + 14.0

		# 2. Solid line swatch: recorded route
		draw_line(Vector2(x, y), Vector2(x + 16.0, y), AtlasOverlay.ROUTE_SEA, 2.4, true)
		x += 21.0
		var t2 := "Recorded" if compact else "Recorded route"
		draw_string(font, Vector2(x, ty), t2, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, ShellTheme.MUTED)
		x += font.get_string_size(t2, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x + 14.0

		# 3. Diamond swatch: abandoned site
		if x + 52.0 <= size.x:
			var c := Vector2(x + 5.0, y)
			var r := 4.5
			draw_polyline(PackedVector2Array([c + Vector2(0, -r), c + Vector2(r, 0), c + Vector2(0, r), c + Vector2(-r, 0), c + Vector2(0, -r)]), AtlasOverlay.RUIN, 1.8, true)
			draw_string(font, Vector2(x + 14.0, ty), "Ruin", HORIZONTAL_ALIGNMENT_LEFT, -1, fs, ShellTheme.MUTED)
