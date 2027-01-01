# Deliberate one-step-at-a-time onboarding guide beside the globe.
# Saved checkpoints live in user://settings.cfg (separate from .societas saves).
# Cell readings, active traces/watches, and group references belong to the
# current planet only and recover cleanly across detours, pause, and reload.
extends PanelContainer

var shell: GameShell
var main: Node

var _progress := ShellPage.meter(0.0, ShellTheme.ACCENT)
var _title := ShellTheme.label("", ShellTheme.SECTION, ShellTheme.GOLD_TITLE, ShellTheme.display())
var _body := ShellTheme.label("")
var _callout_plate := PanelContainer.new()
var _callout := ShellTheme.label("", ShellTheme.SMALL, ShellTheme.GOLD_SOFT)
var _cue_plate := PanelContainer.new()
var _cue := ShellTheme.label("", ShellTheme.MIN_FONT, ShellTheme.ACCENT, ShellTheme.medium())
var _action := ShellTheme.button("", _act, "PrimaryButton")
var _secondary := ShellTheme.button("", _act_secondary, "QuietButton")
var _pause := ShellTheme.button("Pause guide", _toggle_pause)
var _skip_step := ShellTheme.button("Skip step", _skip_current_step, "QuietButton")
var _skip := ShellTheme.button("Skip", _finish)
var _help_btn := ShellTheme.button("Help", _open_help, "QuietButton")

var _key := ""
var _before := {}
var _cell := -1
var _after := {}
var _practice_undo := -1
var _group := -1
var _site := Vector3.ZERO
var _previous := -1
var _previous_edits := -1
var _trace := {}
var _watch_record := -1
var _season := -1
var _indep_base := {}
var _from_years := -1.0   # the year the watching guide asked for time to pass
var _do: Callable
var _do_secondary: Callable
var _last := []


func setup(owner_shell: GameShell) -> void:
	shell = owner_shell
	main = shell.main
	hide()
	add_theme_stylebox_override("panel", UiTheme._elevated_box(ShellTheme.SURFACE, Color(ShellTheme.ACCENT, 0.44), 5, 14, 8))
	GildedOrnament.decorate(self, "card")
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 8)
	add_child(column)

	_progress.custom_minimum_size = Vector2(0, 4)
	column.add_child(_progress)
	column.add_child(_title)
	column.add_child(_body)

	_callout_plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_callout_plate.add_theme_stylebox_override("panel", ShellTheme._row(ShellTheme.WELL, 9, Color(ShellTheme.ACCENT, 0.22)))
	_callout_plate.add_child(_callout)
	_callout_plate.visible = false
	column.add_child(_callout_plate)

	_cue_plate.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_cue_plate.add_theme_stylebox_override("panel", ShellTheme._row(Color(ShellTheme.ACCENT, 0.08), 8, Color(ShellTheme.ACCENT, 0.26)))
	_cue_plate.add_child(_cue)
	_cue_plate.visible = false
	column.add_child(_cue_plate)

	var actions_row := HBoxContainer.new()
	actions_row.add_theme_constant_override("separation", 8)
	_action.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	actions_row.add_child(_action)
	_secondary.visible = false
	actions_row.add_child(_secondary)
	column.add_child(actions_row)

	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	column.add_child(row)
	_pause.accessibility_name = "Pause guide"
	row.add_child(_pause)
	_skip_step.tooltip_text = "Skip just this step and continue the guide."
	_skip_step.accessibility_name = "Skip this step"
	row.add_child(_skip_step)
	var spacer := Control.new()
	spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(spacer)
	_help_btn.tooltip_text = Controls.text("Open Help & Controls ({help})")
	_help_btn.accessibility_name = "Open Help"
	row.add_child(_help_btn)
	_skip.tooltip_text = "Skip the rest of this guide. Replay it anytime from Help (F1)."
	_skip.accessibility_name = "Skip guide"
	row.add_child(_skip)

	main.rig.turned.connect(func(): _on_camera_motion(0))
	main.rig.zoomed.connect(func(): _on_camera_motion(1))
	main.hand.raising.connect(_sample)
	Game.controls_changed.connect(func(): _last = [])
	minimum_size_changed.connect(reset_size)


func reset() -> void:
	hide()
	_key = ""
	_before = {}
	_after = {}
	_cell = -1
	_practice_undo = -1
	_group = -1
	_site = Vector3.ZERO
	_previous = -1
	_previous_edits = -1
	_trace = {}
	_watch_record = -1
	_season = -1
	_indep_base = {}
	_from_years = -1.0
	_last = []


func available() -> bool:
	return not main.curated_booting and not main.in_ages() and (not main.locked() or main.play_mode() == NameDialog.CHRONICLES)


func _save(step: int) -> void:
	Game.settings[_key] = step
	Game.save_settings()
	_last = []


func replay() -> void:
	_put_away()
	reset()
	if main.ui.layers.is_open:
		main.ui.layers.toggle()
	if main.weather_preview.on:
		main.weather_preview.toggle()
	shell.close()
	Game.settings.guide_paused = false
	Game.settings.guide_cast = ""
	_key = "guide_people" if main.locked() else "guide_world"
	if shell.people:
		var so: Dictionary = main.state.get("society", {})
		_previous = int(so.get("last_weather", -1))
		_previous_edits = int(so.get("resource_edits", 0))
	Game.onboarding.note_replay()
	_save(0)


func _toggle_pause() -> void:
	Game.settings.guide_paused = not Game.settings.guide_paused
	Game.save_settings()
	Game.onboarding.note_pause()
	_last = []


func _open_help() -> void:
	Game.onboarding.note_help()
	main.ui.toggle_help()


func _put_away() -> void:
	if _key == "guide_world" and main.hand.tool == "raise":
		main.hand.take("")
	if _site != Vector3.ZERO and main.rain_armed and main.weather_target == _site:
		main.set_tool(-1)


func _finish(completed := false) -> void:
	_put_away()
	var finished_key := _key
	if not completed and finished_key != "":
		Game.onboarding.note_step_skipped("%s:%d:all" % [finished_key, int(Game.settings.get(finished_key, -1))])
	Game.settings.guide_paused = false
	Game.settings.guide_cast = ""
	_save(-1)
	if finished_key == "guide_people" or (int(Game.settings.guide_world) < 0 and int(Game.settings.guide_people) < 0):
		Game.returning_profile = true
		Game.settings.tutorial_enabled = false
		Game.save_settings()
		Game.onboarding.note_guide_finished()
	hide()
	if completed and main.ui:
		main.ui.flash("Guide complete. Replay anytime from Help (F1).")
	if shell.showing() == "":
		shell.open("world" if shell.people else "build", {})


func _skip_current_step() -> void:
	if _key == "":
		return
	var cur := int(Game.settings.get(_key, -1))
	if cur < 0:
		return
	Game.onboarding.note_step_skipped("%s:%d" % [_key, cur])
	_put_away()
	if _key == "guide_world":
		if cur >= 4:
			_finish(false)
		else:
			if cur == 2:
				_practice_undo = int(main.state.get("undo_count", 0))
			_save(cur + 1)
	else:
		if cur >= _people_last():
			_finish(false)
		else:
			if cur == 2:
				_capture_indep_base()
			_save(cur + 1)


func _on_camera_motion(kind: int) -> void:
	if not visible or Game.settings.guide_paused:
		return
	if _key == "guide_world" and int(Game.settings.guide_world) == kind:
		Game.onboarding.note_step_completed("world:%d" % kind)
		if kind == 1:
			Game.settings.guide_camera_done = true
		_save(kind + 1)
	elif _key == "guide_people" and not Game.settings.guide_camera_done:
		Game.settings.guide_camera_done = true
		Game.save_settings()
		Game.onboarding.note_action()
		_last = []


func _sample(at: Vector3) -> void:
	if visible and _key == "guide_world" and int(Game.settings.guide_world) == 2 and not Game.settings.guide_paused:
		_last = []
		_cell = main.sim.cell_at(at)
		_before = main.sim.cell_info(_cell)
		_after = {}


func _capture_indep_base() -> void:
	var so: Dictionary = main.state.get("society", {})
	_indep_base = {
		"group": _group,
		"edits": int(so.get("resource_edits", 0)),
		"weather": int(so.get("last_weather", -1)),
		"acumen": int(so.get("acumen", 0)),
		"lives": (so.get("lives", []) as Array).size(),
	}


func sync() -> void:
	var key := "guide_people" if shell.people else "guide_world"
	visible = int(Game.settings[key]) >= 0 and int(main.state.get("planet_serial", -1)) == main._planet_wanted and available() and not (
		Game.forming() or main.journey.playing or main.name_dialog.is_open or main.start_picker.is_open or
		main.commit_panel.is_open or main.ui.layers.is_open or main.weather_preview.on or main.ui.help_shown() or
		UiMotion.is_shown(main.ledger_panel) or main.state.get("busy", false))
	if not visible:
		return
	if _key != key:
		_key = key
		if shell.people and not main.managing():
			pass   # watching: nothing was cast, and no decision is followed
		elif shell.people:
			var so: Dictionary = main.state.get("society", {})
			_previous = int(so.get("last_weather", -1))
			_previous_edits = int(so.get("resource_edits", 0))
			if int(Game.settings.guide_people) == 2:
				_restore_cast()
			elif int(Game.settings.guide_people) == 3:
				_capture_indep_base()
		elif int(Game.settings.guide_world) == 3:
			_practice_undo = int(main.state.get("undo_count", 0))
	var paused: bool = Game.settings.guide_paused
	var undo_now := int(main.state.get("undo_count", 0))
	var signature := [paused, Game.settings[key], Game.settings.guide_camera_done, ShellTheme.text_scale,
		main.hand.tool, main.hand.flipped, main.hand.working(), undo_now,
		main.weather_tool, main.weather_target, shell.showing(), shell.place_shown(),
		main._preview_version, main.wind_turn, shell.panel_open("power"),
		main.state.version if shell.people or not _before.is_empty() else 0]
	if signature == _last:
		return
	_last = signature
	var is_last := (int(Game.settings.guide_people) >= _people_last()) if shell.people else (int(Game.settings.guide_world) >= 4)
	_pause.text = "Resume guide" if paused else "Pause guide"
	_progress.visible = not paused
	_title.visible = not paused
	_body.visible = not paused
	_skip_step.visible = not paused and not is_last
	_skip.visible = not paused
	_help_btn.visible = not paused
	custom_minimum_size.x = 0.0 if paused else roundf(364.0 * ShellTheme.text_scale)
	if paused:
		_callout_plate.visible = false
		_cue_plate.visible = false
		_action.hide()
		_secondary.hide()
	elif shell.people and not main.managing():
		_watching()
	elif shell.people:
		_people()
	else:
		_world()
	reset_size()


func _people_last() -> int:
	return 3 if main.managing() else 2


func _say(title: String, words: String, action := "", callback := Callable(), cue := "", callout := "",
		progress := 0.0, secondary := "", secondary_cb := Callable()) -> void:
	_title.text = title
	_body.text = words
	_progress.value = clampf(progress, 0.0, 1.0)
	_callout.text = callout
	_callout_plate.visible = callout != ""
	_cue.text = cue
	_cue_plate.visible = cue != ""
	_action.text = action
	_action.visible = action != ""
	_do = callback
	_secondary.text = secondary
	_secondary.visible = secondary != ""
	_do_secondary = secondary_cb


# --- Track A: Worldbuilding (Custom planet path) -----------------------------------------

func _world() -> void:
	match int(Game.settings.guide_world):
		0:
			var key := Controls.key("camera_right")
			var cue := Controls.GRAB_GESTURE + " sideways" + (" · or hold %s" % key if key != "" else "")
			_say("1 of 6 · Turn the globe",
				"Move the planet to inspect its continents and oceans. Camera drags never edit the land.",
				"", Callable(), cue, "", 1.0 / 6.0)
		1:
			var key := Controls.key("zoom_in")
			var cue := "Scroll the %s over land" % Controls.ZOOM_GESTURE.to_lower() + (" · or hold %s" % key if key != "" else "")
			_say("2 of 6 · Zoom to a coast",
				"Point at a continent and move closer to inspect coastlines, valleys, and elevation.",
				"", Callable(), cue, "", 2.0 / 6.0)
		2:
			if not _before.is_empty() and _after.is_empty() and not main.hand.working():
				var now: Dictionary = main.sim.cell_info(_cell)
				if not now.is_empty() and float(now.elevation_m) > float(_before.elevation_m) + 0.01:
					_after = now
					Game.onboarding.note_step_completed("world:2_sculpt")
					Game.onboarding.note_action(true)
			if not _after.is_empty():
				var reading := "%s\n%s" % [_reading("Before", _before), _reading("After", _after)]
				_say("4 of 6 · Higher ground changes climate",
					"Elevation cools air and steers rain, shaping what can grow here and where people can settle later.",
					"Inspect this site", _inspect,
					"Click any land later to inspect temperature, rain, and drainage.",
					reading, 4.0 / 6.0)
			elif main.hand.tool != "raise":
				_say("3 of 6 · Shape terrain",
					"Choose Raise to lift a patch of land. You can undo any stroke.",
					"Choose Raise", _raise,
					"Left-click once · Hold to keep lifting · Drag to sculpt · %s undoes" % Controls.key("undo"),
					"", 3.0 / 6.0)
			else:
				_say("3 of 6 · Lift the land",
					"Left-click near a coast. Hold to keep lifting, or drag to shape a ridge.",
					"", Callable(),
					Controls.text("Right-drag to turn the globe · {undo} to undo"),
					"", 3.5 / 6.0)
		3:
			var undo_now := int(main.state.get("undo_count", 0))
			if _practice_undo < 0:
				_practice_undo = undo_now
			if undo_now > _practice_undo and not main.hand.working():
				Game.onboarding.note_step_completed("world:3_practice")
				_save(4)
				_world()
				return
			_say("5 of 6 · Try one edit on your own",
				"Try Lower on the Land tab. Choose Fine for a valley or Broad for a continent.",
				"Open Shape the planet", func(): shell.open("build", {"section": 1}),
				"%s swaps Raise and Lower · Shift-scroll changes size" % Controls.key("tool_flip"),
				"Any land or water edit counts.",
				5.0 / 6.0, "I'm ready ›", func():
					Game.onboarding.note_step_completed("world:3_ready")
					_save(4))
		_:
			_say("6 of 6 · Begin when ready",
				"Keep shaping your world as long as you like. When ready, choose Begin the age of life to watch life unfold and meet your first communities.",
				"Begin the age of life…", func(): main.commit_panel.open(),
				"The guide will continue quietly once your first communities emerge in Chronicles.",
				"", 1.0, "Finish world guide", func(): _finish(true))


func _reading(when: String, info: Dictionary) -> String:
	return "%s · %.0f m · %.1f °C · %.0f mm/yr · %s" % [when, float(info.elevation_m), float(info.annual_temperature_c),
		float(info.annual_precipitation_mm), String(info.biome_name) if bool(info.land) else "Sea"]


# --- Watching (Simulation First) -----------------------------------------------------------
# Three steps: go somewhere, let years pass, find out what changed. Nothing is asked of the world.
# Track B below is the guide of the management layer.

func _watching() -> void:
	var step := mini(int(Game.settings.guide_people), 2)
	var groups: Array = main.groups()
	if groups.is_empty():
		_say("No one lives here", "There is no community to visit. Replay this guide from Help in a populated world.", "Finish", func(): _finish(false), "", "", 1.0)
		return
	if step == 0 and shell.place_shown() >= 0:
		Game.onboarding.note_step_completed("people:0_visit")
		_save(1)
		step = 1
	if step == 0:
		if main.sim.get_group(_group).is_empty():
			var largest: Dictionary = groups[0]
			for g in groups:
				if float(g["population"]) > float(largest["population"]):
					largest = g
			_group = int(largest["id"])
		var who := GameShell.name_of(main.sim.get_group(_group))
		_say("1 of 3 · Visit %s" % who,
			"This is their world now, and they will live in it as they see fit. Go down and see how they live.",
			"Visit %s" % who, _visit,
			Controls.GRAB_GESTURE + " to move · Scroll to go from orbit to the street · Click any place", "", 1.0 / 3.0)
		return
	var now := float(main.state.get("era_years", 0.0))
	if step == 1:
		if _from_years < 0.0:
			_from_years = now
		if now >= _from_years + 10.0 and not main.jumping():
			Game.onboarding.note_step_completed("people:1_years")
			_save(2)
			step = 2
	if step == 1:
		_say("2 of 3 · Let years pass",
			"A season shows how they live, a generation where they are going. Let time run, or let 30 years pass at once.",
			"" if main.jumping() else "Let 30 years pass", func(): main.take_generation_jump(30.0),
			Controls.text("{pause} stops and starts time · The speed stands beside it"), "", 2.0 / 3.0)
		return
	_say("3 of 3 · Find out what changed",
		"The World page tells what shaped this world and why, and where something is worth seeing. Every entry leads to the place it happened.",
		"Open World", func(): shell.open("world", {}, "new"),
		Controls.text("{record} opens the whole record · Planet, Region and Place change how far you look"), "", 1.0,
		"Finish guide", func():
			Game.onboarding.note_step_completed("people:2_finish")
			_finish(true))


# --- Track B: Chronicles (Curated ready-made world & post-emergence) ---------------------

# Match world seed, record number, and kind so reloading another save never
# resumes the wrong lesson or submits a second order.
func _cast_key(t: Dictionary) -> String:
	return "%s/%s/%s/%s" % [main.state.seed, t.record, t.direction, t.years]


func _watch_key(w: Dictionary) -> String:
	return "watch/%s/%s/%s" % [main.state.seed, int(w.record), int(w.group)]


func _restore_cast() -> void:
	var saved := String(Game.settings.guide_cast)
	if saved.begins_with("watch/"):
		var so: Dictionary = main.state.get("society", {})
		for w in so.get("watches", []):
			if saved == _watch_key(w):
				_watch_record = int(w.record)
				_group = int(w.group)
				return
		_save(0)
		return
	for t in main.sim.get_weather_traces():
		if int(t.tool) == 0 and saved.begins_with(_cast_key(t) + "/"):
			_group = int(saved.get_slice("/", 4))
			_trace = t
			return
	_save(0)


func _pick_teaching_group() -> Dictionary:
	var groups: Array = main.groups()
	if groups.is_empty():
		return {}
	# Prefer a community with active trouble or where rain/land action gives a clear forecast contrast.
	var best: Dictionary = groups[0]
	var best_score := 9999.0
	for other in groups:
		var score := float(other.get("food_year", 2.0)) - (1.5 if int(other.get("trouble_stage", 0)) > 0 else 0.0)
		var adv: Dictionary = main.sim.food_advice(int(other["id"]))
		if bool(adv.get("rain_helps", false)):
			score -= 0.4
		if score < best_score:
			best = other
			best_score = score
	return best


func _people() -> void:
	var so: Dictionary = main.state.society
	# Detect a newly committed weather cast OR local land intervention during step 1.
	if int(Game.settings.guide_people) == 1:
		var cur_weather := int(so.get("last_weather", -1))
		if _site != Vector3.ZERO and cur_weather > _previous and _trace.is_empty():
			for t in main.sim.get_weather_traces():
				if int(t.record) > _previous and int(t.tool) == 0 and _site.angle_to(t.direction) < 0.0001:
					_trace = t
					_watch_record = -1
					Game.settings.guide_cast = _cast_key(t) + "/" + str(_group)
					Game.onboarding.note_step_completed("people:1_cast_rain")
					Game.onboarding.note_action(true)
					_save(2)
					break
			_previous = cur_weather
		var cur_edits := int(so.get("resource_edits", 0))
		if int(Game.settings.guide_people) == 1 and _previous_edits >= 0 and cur_edits > _previous_edits:
			_previous_edits = cur_edits
			var latest_w := {}
			for w in so.get("watches", []):
				if int(w.get("state", 0)) == 0:
					latest_w = w
			if not latest_w.is_empty():
				_watch_record = int(latest_w.record)
				_group = int(latest_w.group)
				_trace = {}
				Game.settings.guide_cast = _watch_key(latest_w)
				Game.onboarding.note_step_completed("people:1_land_edit")
				Game.onboarding.note_action(true)
				_save(2)

	var step := int(Game.settings.guide_people)
	if step == 2:
		_result(so)
		return
	if step >= 3:
		_independent_step(so)
		return

	var g: Dictionary = main.sim.get_group(_group) if _group >= 0 else {}
	if g.is_empty():
		g = _pick_teaching_group()
		if g.is_empty():
			_say("No community in view",
				"There is no community to visit yet. Replay this guide from Help (F1) in a populated world.",
				"Finish", func(): _finish(false), "", "", 1.0)
			return
		_group = int(g["id"])
		_site = Vector3.ZERO
	var who := GameShell.name_of(g)

	if shell.place_shown() == _group and step == 0:
		Game.onboarding.note_step_completed("people:0_visit")
		_save(1)
		step = 1

	if step == 0:
		var ci: Dictionary = main.sim.cell_info(int(g.get("cell", -1)))
		var habitat := ""
		if not ci.is_empty():
			habitat = "%s · %.1f °C · %.0f mm rain/yr · %.0f m" % [
				String(ci.get("biome_name", "Land")), float(ci.get("annual_temperature_c", 0.0)),
				float(ci.get("annual_precipitation_mm", 0.0)), float(ci.get("elevation_m", 0.0))]
		var cam_cue := (Controls.GRAB_GESTURE + " to pan · Scroll wheel to zoom · Click a community to inspect") \
			if not Game.settings.guide_camera_done else "Camera ready · Click %s on the map or press Visit below" % who
		_say("1 of 4 · Meet %s" % who,
			"Start by visiting %s (%s people). Their climate and terrain shape what the land can feed and what they need." % [who, Part2Hud.num(float(g["population"]))],
			"Visit community", _visit, cam_cue, habitat, 0.25)
		return

	# Step 1: Weigh need, forecast, and Mana cost (supports BOTH weather rain and local land plans!).
	var mana := float(so.get("mana", 0.0))
	var cost: float = main.tool_cost(0) if main.rain_armed else float(main.weather_rule(0).cost)
	var mana_note := "Mana (%s held) pays for weather and land actions. Checking any forecast is always free." % Part2Hud.mana_held(mana)

	# Resilient to detour: if the player opened a local land Plan page (e.g. Bring game / Bring fish), guide that choice directly!
	if shell.showing() == "plan":
		_say("2 of 4 · Weigh forecast & cost",
			"Compare the Before → After shift, expected food gain, and Mana cost on the right. Spend Mana if the gain is worth it — or Cancel to keep your Mana.",
			"", Callable(),
			"Click Spend Mana on the right to apply, or Cancel to compare another option.",
			mana_note, 0.55)
		return

	if mana < cost:
		# Rain isn't affordable right now, but a cheaper local land action (e.g. Bring game, 6 Mana) may be!
		var land_hint := _cheapest_helpful_land(g, mana)
		if not land_hint.is_empty():
			_say("2 of 4 · Weigh an affordable option",
				"%s have %s in store and expect %s ahead. Rain needs %s Mana, but you can preview a local land change within your %s Mana." % [
					who, Part2Hud.months(float(g.stores_years)), Part2Hud.months(float(g.food_year)),
					Part2Hud.mana_price(cost), Part2Hud.mana_held(mana)],
				"Preview: " + String(land_hint["title"]), func():
					shell.open("plan", {"plan": land_hint["plan"], "direction": g["direction"], "group": _group, "place": String(g.get("place", ""))}),
				"Free preview · Compare before/after and goal before spending",
				mana_note, 0.5)
			return
		_say("Keep your Mana",
			"Rain needs %s Mana and you have %s. Saving Mana for a lean season is often the right decision." % [
				Part2Hud.mana_price(cost), Part2Hud.mana_held(mana)],
			"Next season ›", _advance,
			"Advance time to earn Mana, or continue to the next step.",
			mana_note, 0.5, "Continue ›", func():
				_capture_indep_base()
				_save(3))
		return

	if main.weather_tool != 0 or _site == Vector3.ZERO or main.weather_target != _site or not shell.panel_open("power"):
		_say("2 of 4 · Read the need & forecast",
			"%s hold %s of food and expect %s ahead. Check a free Rain forecast to see whether extra water helps — or compare local land options on their page." % [
				who, Part2Hud.months(float(g.stores_years)), Part2Hud.months(float(g.food_year))],
			"Preview rain", _preview,
			"Free forecast · Shows local gain and any dry shadow downwind",
			mana_note, 0.5)
		return

	var pv: Dictionary = main.state.get("preview", {})
	if not main.forecast_ready(pv):
		_say("Checking the forecast",
			String(pv.get("reason", "")) + " Aim at known land or try another spot — invalid targets cost nothing.",
			"Preview rain", _preview,
			"Click known land to aim · Right-click cancels",
			mana_note, 0.5)
		return

	var forecast := "The rain will miss this community."
	for fx in pv.effects:
		if int(fx.group) == _group:
			var change := float(fx.food_after) - float(fx.food_before)
			if absf(change) < Part2Hud.FOOD_CHANGE_YEARS:
				forecast = "Little food change expected at %s. Saving Mana — or choosing a local land action like Bring game — may help more." % who
			else:
				forecast = "%s could %s %.1f months of food per person." % [who, "gain" if change > 0 else "lose", absf(change) * 12.0]
			break
	_say("2 of 4 · Weigh cost & trade-off",
		forecast + " Rain here dries the air downwind. Cast rain on the right to spend %s Mana, or skip to save it." % Part2Hud.mana_price(cost),
		"", Callable(),
		"Click Cast rain on the right · or Skip step to keep your Mana",
		mana_note, 0.6)


func _cheapest_helpful_land(g: Dictionary, mana: float) -> Dictionary:
	var gid := int(g["id"])
	var site: Dictionary = main.sim.resource_site(g["direction"], 0)
	var best := {}
	var best_gain := 0.0
	for r in site.get("rows", []):
		var add: Dictionary = r.get("add", {})
		if bool(add.get("valid", false)) and bool(add.get("affordable", false)) and float(add.get("cost", 999.0)) <= mana + 0.01:
			var gain := (float(add.get("food_after", 0.0)) - float(add.get("food_before", 0.0))) * 12.0
			if gain > best_gain:
				best_gain = gain
				best = {"plan": add, "title": ShellPage.deed(String(add.get("name", "Land change")), String(site.get("place", "")))}
	return best


func _result(so: Dictionary) -> void:
	# Case 1: Tracking a local land intervention watch (e.g. Bring game / Bring fish / Enrich soil).
	if _watch_record >= 0:
		var watch := {}
		for w in so.get("watches", []):
			if int(w.get("record", -1)) == _watch_record:
				watch = w
				break
		if watch.is_empty():
			_say("3 of 4 · Outcome recorded",
				"Your intervention is recorded in The Record (F2). Let's look at Acumen and your next independent decision.",
				"Continue", func():
					_capture_indep_base()
					_save(3),
				"", "", 0.75)
			return
		var open := int(watch.get("state", 0)) == 0
		if open:
			_say("3 of 4 · Follow the response",
				"Your change is underway (%s left). Advance time to watch how the community responds and whether the goal holds." % ShellPage.seasons(int(watch.get("seasons_left", 1))),
				"Next season ›", _advance,
				"%s pauses/resumes · Generations tracks active goals" % Controls.key("pause"),
				"Goal: " + String(watch.get("goal", "")), 0.72,
				"Continue ›", func():
					_capture_indep_base()
					_save(3))
			return
		var outcome_text := String(watch.get("outcome", "Your change has been judged."))
		var lasting := String(watch.get("lasting", ""))
		var detail := outcome_text + ("\nWhat lasts: " + lasting if lasting != "" else "")
		Game.onboarding.note_step_completed("people:2_outcome")
		_say("3 of 4 · Actual consequence",
			"Seeing what actually happened closes the loop. Open The Record (%s) anytime to trace causes and long-term consequences." % Controls.key("record"),
			"Next: Acumen & your turn", func():
				_capture_indep_base()
				_save(3),
			"Meeting a goal earns +1 Acumen and a 30-year Time Jump.",
			detail, 0.8)
		return

	# Case 2: Tracking a weather cast (Rain).
	if not _trace.is_empty() and _season != int(so.season):
		_season = int(so.season)
		var record: int = _trace.record
		_trace = {}
		for t in main.sim.get_weather_traces():
			if int(t.record) == record:
				_trace = t
				break
	if _trace.is_empty():
		_say("The record has passed",
			"Open The Record (%s) to review earlier interventions and their outcomes." % Controls.key("record"),
			"Next: Acumen & your turn", func():
				_capture_indep_base()
				_save(3),
			"", "", 0.75)
	elif bool(_trace.open) and (_trace.changes as Array).is_empty() and float(_trace.first_count_years) > float(main.state.era_years):
		_say("3 of 4 · Follow the response",
			"The rain has landed. Advance one season at a time until food is counted — communities need a growing season to feel the shift.",
			"Next season ›", _advance,
			"%s pauses/resumes · Watch how both local and downwind lands respond" % Controls.key("pause"),
			"", 0.72)
	else:
		var local := 0.0
		var gain := 0.0
		var loss := 0.0
		for c in _trace.changes:
			var net := float(c.local) + float(c.downwind)
			if int(c.group) == _group:
				local = net
			gain += maxf(net, 0.0)
			loss -= minf(net, 0.0)
		var when := "so far" if bool(_trace.open) else "in total"
		var g: Dictionary = main.sim.get_group(_group)
		var who := GameShell.name_of(g) if not g.is_empty() else "The original community"
		var result := "%s %s %.2f person-months of food %s." % [who, "gained" if local > 0 else "lost", absf(local), when]
		if absf(local) < 0.005:
			result = "No measurable food change for %s %s. Rain alone cannot always raise yields." % [who, when]
		var summary := result + "\nAll communities together: +%.2f gained, −%.2f lost · See The Record (%s) for the full chain." % [gain, loss, Controls.key("record")]
		Game.onboarding.note_step_completed("people:2_outcome")
		_say("3 of 4 · Actual consequence",
			"Compare what happened with the forecast. Every weather change has both local and downwind consequences.",
			"Next: Acumen & your turn", func():
				_capture_indep_base()
				_save(3),
			"Open The Record (%s) or Generations to follow long-term effects." % Controls.key("record"),
			summary, 0.8)


func _independent_step(so: Dictionary) -> void:
	if _indep_base.is_empty():
		_capture_indep_base()
	# Detect genuine independent decision: another intervention, spending Acumen, or visiting another community & opening a plan/power.
	var did_edit := int(so.get("resource_edits", 0)) > int(_indep_base.get("edits", 0))
	var did_weather := int(so.get("last_weather", -1)) > int(_indep_base.get("weather", -1))
	var did_acumen := (so.get("lives", []) as Array).size() > int(_indep_base.get("lives", 0)) \
		or (int(_indep_base.get("acumen", 0)) > 0 and int(so.get("acumen", 0)) < int(_indep_base.get("acumen", 0)))
	var visited_other := shell.place_shown() >= 0 and shell.place_shown() != int(_indep_base.get("group", -1))
	if did_edit or did_weather or did_acumen:
		Game.onboarding.note_step_completed("people:3_independent")
		Game.onboarding.note_action(true, true)
		_finish(true)
		return
	var ac := int(so.get("acumen", 0))
	var ac_note := ("You have %d Acumen. Spend it under Help their people (Great People, rites, and shared works) to strengthen a civilization directly." % ac) \
		if ac > 0 else "Acumen (0 held): earned when an intervention meets its goal (+1) or by keeping Challenges. Use it for Great People, rites, and shared works."
	var prompt := "Try one decision on your own: visit another community, compare a local land edit (like Bring game or Bring fish) or a power, or let a season pass to save Mana."
	if visited_other:
		prompt = "You're inspecting another community on your own. Preview an option here, check Powers, or finish the guide whenever you're ready."
	_say("4 of 4 · Your turn (light guidance)",
		prompt,
		"Open Help their people" if ac > 0 else "Open World Overview",
		func():
			if ac > 0:
				main.ui.part2.toggle_acumen()
			else:
				shell.open("world", {}, "new"),
		"The guide fades out after your next independent decision — or click Finish anytime.",
		ac_note, 0.95,
		"Finish guide", func():
			Game.onboarding.note_step_completed("people:3_finish")
			_finish(true))


func _act() -> void:
	Game.onboarding.note_action()
	if _do.is_valid():
		_do.call()


func _act_secondary() -> void:
	Game.onboarding.note_action()
	if _do_secondary.is_valid():
		_do_secondary.call()


func _raise() -> void:
	main.hand.take("raise")


func _inspect() -> void:
	shell.open("cell", {"cell": _cell}, "new")
	_practice_undo = int(main.state.get("undo_count", 0))
	Game.onboarding.note_step_completed("world:2_inspect")
	_save(3)


func _visit() -> void:
	shell.open_place(_group, true, false)


func _preview() -> void:
	var g: Dictionary = main.sim.get_group(_group)
	if not g.is_empty():
		main.aim_weather(0, g.direction, _group)
		_site = main.weather_target
		_last = []


func _advance() -> void:
	main.sim.run_until(TimeNote.SEASON)


# Map beacon for the community the guide invites the player to visit first.
func target_mark() -> Dictionary:
	if not visible or Game.settings.guide_paused or _key != "guide_people" or int(Game.settings.guide_people) != 0 or _group < 0:
		return {}
	var g: Dictionary = main.sim.get_group(_group)
	if g.is_empty():
		return {}
	return {"group": _group, "name": GameShell.name_of(g)}
