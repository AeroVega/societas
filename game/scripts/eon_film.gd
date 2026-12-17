# The eon film (sprint 5, the hard world's film): the billions of years between
# the committed world and the first tool users, as a guided film. The times,
# places and causes are the simulation's history (state "eon"); this script only
# directs it: the camera's path and timing, the captions and the timeline are
# authored presentation. Life spreads on screen because the film moves the age
# the globe shows (Globe.set_film_eon) through the history's own arrival times,
# so replaying needs no rebuild.
#
# A kind world gets the Earth-like arc (the world, first life, oxygen, life
# ashore, the first tool users). A hard world adds one beat for each hardship
# the survey found dominant (state eon.film.beats: at most three, each at the
# place and with the cause the survey gave), before the first tool users. The
# film's length follows Time: milestone beats stretch up to 30% as Time runs
# from the shortest world (4.35 billion years) to the cap (5.5), so the film
# is always bounded (MAX_SECONDS) and Skip always works. It ends on the
# Part 1 dials, each with the story behind it.
class_name EonFilm
extends Control

signal finished

const BEAT_S := [8.0, 9.0, 12.0, 14.0, 11.0]  # how long each milestone holds the screen
const HARDSHIP_S := 9.0                       # a hardship beat
const MAX_HARDSHIPS := 3                      # the core never plans more (film::kMaxBeats)
const SPAN_STRETCH := 0.3                     # milestone beats grow this much at the Time cap
const KIND_YEARS := 4.35e9                    # Time's floor and cap (sim/hardships.h)
const HARD_YEARS := 5.5e9
const MAX_SECONDS := 54.0 * (1.0 + SPAN_STRETCH) + MAX_HARDSHIPS * HARDSHIP_S
const GLIDE_S := 3.5                          # the camera's glide to each place
const LABELS := ["The world", "First life", "Oxygen", "Life ashore", "Tool users"]
const HARDSHIP_LABELS := ["Thin land", "Climate", "Isolation", "Soil", "Salt", "Floods", "Droughts", "Volcanoes", "First homes"]
const HARDSHIP_RING := Color(1.0, 0.62, 0.30)
const FIRST_LIFE := 1
const CLIMATE := 1       # the hardships' indices (sim/hardships.h)
const ISOLATION := 2
const VOLCANIC := 7

var main: Node
var playing := false
var paused := false
var done := false
var t := 0.0
var total := 0.0
var beat := -1
var beats: Array = []      # what the film shows, in order (see plan)
var _starts: Array = []
var _eon: Array = []       # [from, to] million years per beat
var _end_years := 0.0
var _commit_myr := 0.0
var _time_years := 0.0
var _from := Vector3.ZERO  # yaw, pitch, distance at the beat's start
var _region_started := false
var _card: PanelContainer
var _age: Label
var _title: Label
var _where: Label
var _cause: Label
var _choice: Label
var _clock: Label
var _summary: PanelContainer
var _summary_box: VBoxContainer
var _timeline: Control
var _pause_button: Button
var _skip_button: Button
var _replay_button: Button
var _meet_button: Button
var _banner: Label
var _refuge: Dictionary
var _refuge_row: HBoxContainer
var _at_refuge := false
var _herd: Dictionary
var _at_herd := false
var _glaciation: Dictionary
var _at_glaciation := false
var _sheltered := ""


func setup(main_node: Node) -> void:
	main = main_node
	theme = Game.theme
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	visible = false
	_banner = Label.new()
	_banner.text = "Billions of years pass"
	_banner.add_theme_font_size_override("font_size", 18)
	_banner.add_theme_color_override("font_color", UiTheme.MUTED)
	_banner.set_anchors_and_offsets_preset(Control.PRESET_CENTER_TOP, Control.PRESET_MODE_MINSIZE, 28)
	_banner.grow_horizontal = Control.GROW_DIRECTION_BOTH
	add_child(_banner)
	# How far the eons have run, and how much longer this world took.
	_clock = Label.new()
	_clock.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 1)
	_clock.add_theme_color_override("font_color", UiTheme.ACCENT)
	_clock.add_theme_constant_override("outline_size", 6)
	_clock.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.85))
	_clock.set_anchors_and_offsets_preset(Control.PRESET_CENTER_TOP, Control.PRESET_MODE_MINSIZE, 56)
	_clock.grow_horizontal = Control.GROW_DIRECTION_BOTH
	add_child(_clock)

	_card = PanelContainer.new()
	add_child(_card)
	_card.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT, Control.PRESET_MODE_MINSIZE, 24)
	_card.offset_bottom = -150
	_card.grow_vertical = Control.GROW_DIRECTION_BEGIN
	var col := VBoxContainer.new()
	col.custom_minimum_size = Vector2(600, 0)
	col.add_theme_constant_override("separation", 6)
	_card.add_child(col)
	_age = Label.new()
	_age.add_theme_color_override("font_color", UiTheme.ACCENT)
	_age.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 1)
	col.add_child(_age)
	_title = Label.new()
	_title.add_theme_font_size_override("font_size", 30)
	col.add_child(_title)
	_where = Label.new()
	_where.add_theme_color_override("font_color", UiTheme.VALUE)
	_where.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	col.add_child(_where)
	_cause = Label.new()
	_cause.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_cause.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 1)
	col.add_child(_cause)
	# One result of a choice made in Part 1, on the last beat.
	_choice = Label.new()
	_choice.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_choice.add_theme_color_override("font_color", UiTheme.ACCENT)
	col.add_child(_choice)
	_refuge_row = HBoxContainer.new()
	_refuge_row.visible = false
	col.add_child(_refuge_row)

	# The closing hand-off: the Part 1 dials, each with its story.
	_summary = PanelContainer.new()
	add_child(_summary)
	_summary.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT, Control.PRESET_MODE_MINSIZE, 24)
	_summary.offset_top = 90
	_summary.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	_summary_box = VBoxContainer.new()
	_summary_box.custom_minimum_size = Vector2(440, 0)
	_summary_box.add_theme_constant_override("separation", 6)
	_summary.add_child(_summary_box)
	_summary.visible = false

	var bar := PanelContainer.new()
	add_child(bar)
	bar.set_anchors_and_offsets_preset(Control.PRESET_CENTER_BOTTOM, Control.PRESET_MODE_MINSIZE, 24)
	bar.grow_horizontal = Control.GROW_DIRECTION_BOTH
	bar.grow_vertical = Control.GROW_DIRECTION_BEGIN
	var bar_col := VBoxContainer.new()
	bar.add_child(bar_col)
	_timeline = Control.new()
	_timeline.custom_minimum_size = Vector2(900, 56)
	_timeline.draw.connect(_draw_timeline)
	_timeline.gui_input.connect(_on_timeline_input)
	_timeline.mouse_filter = Control.MOUSE_FILTER_STOP
	_timeline.tooltip_text = "Click a milestone to jump to it."
	bar_col.add_child(_timeline)
	var row := HBoxContainer.new()
	row.alignment = BoxContainer.ALIGNMENT_CENTER
	row.add_theme_constant_override("separation", 10)
	bar_col.add_child(row)
	_pause_button = UiTheme.button(Controls.text("Pause ({pause})"), toggle_pause)
	row.add_child(_pause_button)
	_skip_button = UiTheme.button(Controls.text("Skip to the species ({cancel})"), skip)
	row.add_child(_skip_button)
	_replay_button = UiTheme.button("Replay", replay)
	row.add_child(_replay_button)
	_meet_button = UiTheme.button("Meet them", func(): _finish())
	row.add_child(_meet_button)
	for b in [_pause_button, _skip_button, _replay_button, _meet_button]:
		b.custom_minimum_size = Vector2(0, 34)


# How much a world's Time stretches the film: 0 at the shortest world, 1 at the cap.
static func stretch(time_years: float) -> float:
	return clampf((time_years - KIND_YEARS) / (HARD_YEARS - KIND_YEARS), 0.0, 1.0)


# The beats for a history (state "eon"): the milestones, with a beat for each
# hardship the simulation found dominant inserted before the first tool users.
# Each beat is {label, title, where, cause, direction, seconds, hardship (-1 for
# a milestone), milestone (its index or -1), span: [from, to] million years}.
static func plan(eon: Dictionary) -> Array:
	var ms: Array = eon.get("milestones", [])
	if ms.size() < 5:
		return []
	var film: Dictionary = eon.get("film", {})
	var stretched := 1.0 + SPAN_STRETCH * stretch(float(film.get("time_years", KIND_YEARS)))
	var hard: Array = film.get("beats", []).slice(0, MAX_HARDSHIPS)
	var commit_myr: float = eon.get("commit_years", 0.0) / 1e6
	var end_myr: float = float(ms[4]["years"]) / 1e6
	var oxygen: float = float(ms[2]["years"]) / 1e6
	var ashore: float = float(ms[3]["years"]) / 1e6
	var green := minf(ashore + 380.0, end_myr - 30.0)
	var spans := [[commit_myr, commit_myr], [commit_myr, commit_myr],
		[maxf(commit_myr, oxygen - 230.0), oxygen + 70.0], [ashore - 5.0, green]]
	var out: Array = []
	for i in 4:
		var m: Dictionary = ms[i]
		out.append({"label": LABELS[i], "title": m["title"], "where": m["where"], "cause": m["cause"],
			"direction": m["direction"], "seconds": BEAT_S[i] * stretched, "hardship": -1, "milestone": i,
			"span": spans[i]})
	# The land's last stretch of history is shared by the hardships and the tool users.
	var slices := hard.size() + 1
	for k in hard.size():
		var h: Dictionary = hard[k]
		var from := lerpf(green, end_myr, float(k) / slices)
		out.append({"label": HARDSHIP_LABELS[int(h["hardship"])], "title": h["title"], "where": h["where"],
			"cause": h["cause"], "direction": h["direction"], "seconds": HARDSHIP_S, "hardship": int(h["hardship"]),
			"milestone": -1, "span": [from, lerpf(green, end_myr, float(k + 1) / slices)]})
	var last: Dictionary = ms[4]
	out.append({"label": LABELS[4], "title": last["title"], "where": last["where"], "cause": last["cause"],
		"direction": last["direction"], "seconds": BEAT_S[4] * stretched, "hardship": -1, "milestone": 4,
		"span": [lerpf(green, end_myr, float(hard.size()) / slices), end_myr]})
	return out


# The film's length for a history, in seconds (never more than MAX_SECONDS).
static func length_of(eon: Dictionary) -> float:
	var s := 0.0
	for b in plan(eon):
		s += float(b["seconds"])
	return s


# Starts the film from the history in `state` (the core's eon milestones).
func play(state: Dictionary, first_pass := true) -> void:
	var eon: Dictionary = state.get("eon", {})
	_refuge = eon.get("refuge", {}) if first_pass else {}
	_herd = eon.get("herd", {}) if first_pass else {}
	_glaciation = eon.get("glaciation", {}) if first_pass else {}
	_at_glaciation = false
	_at_herd = false
	_at_refuge = false
	_refuge_row.visible = false
	if first_pass:
		_sheltered = ""
	beats = plan(eon)
	if beats.is_empty():
		return
	_end_years = float(eon["milestones"][4]["years"])
	_commit_myr = eon.get("commit_years", 0.0) / 1e6
	_time_years = float(eon.get("film", {}).get("time_years", _end_years - eon.get("commit_years", 0.0)))
	_starts = []
	_eon = []
	total = 0.0
	for b in beats:
		_starts.append(total)
		_eon.append(b["span"])
		total += float(b["seconds"])
	t = 0.0
	beat = -1
	done = false
	paused = false
	playing = true
	_region_started = false
	visible = true
	_summary.visible = false
	_meet_button.visible = false
	_replay_button.visible = false
	_skip_button.visible = true
	_pause_button.visible = true
	_pause_button.text = Controls.text("Pause ({pause})")
	main.globe.set_film_eon(_commit_myr)
	main.globe.set_life_marker(Vector3.UP, 0.0, 1.0)
	main.region_view.sync_now()  # the land as it is gives way to the planet's past at once
	UiMotion.reveal(self, Vector2(0.5, 1.0), false)


func toggle_pause() -> void:
	if not playing:
		return
	if _at_refuge:
		t = float(_starts[beat + 1])
		_close_refuge()
	if _at_herd:
		_close_herd()
		beat = -1
	if _at_glaciation:
		_close_glaciation()
		beat = -1
	paused = not paused
	_pause_button.text = Controls.text("Continue ({pause})" if paused else "Pause ({pause})")


# Straight to the species' arrival: the history is all there already.
func skip() -> void:
	if not playing:
		return
	_close_refuge()
	_close_glaciation()
	_close_herd()
	t = total
	_enter_beat(beats.size() - 1)
	_update(0.0)
	# Skipped: a cut to the land, not the last beat's flight down.
	_region_started = true
	main.come_down(true, main.region_view.center)
	_end()


func replay() -> void:
	play(main.state, false)


func _finish() -> void:
	stop()
	finished.emit()


# Ends the film's hold on the view: the globe follows the clock again.
func stop() -> void:
	_close_refuge()
	_close_glaciation()
	_close_herd()
	playing = false
	visible = false
	main.globe.set_film_eon(-1.0)
	main.sun_hold = Vector3.ZERO
	main.globe.set_life_marker(Vector3.UP, 0.0, 1.0, Palette.LIFE_RING)
	for milestone in main.state.get("eon", {}).get("milestones", []):
		if milestone.get("kind", -1) == FIRST_LIFE:
			main.globe.set_life_marker(milestone["direction"], 180.0, main.state.get("params", {}).get("radius_km", 6371.0))
			break


func _end() -> void:
	done = true
	paused = true
	_pause_button.visible = false
	_skip_button.visible = false
	_replay_button.visible = true
	_meet_button.visible = true
	_show_summary()
	_meet_button.grab_focus.call_deferred()


# The closing hand-off: the same plain summary the Part 1 dials gave, with the
# film's story behind each (state eon.film.dials, from the survey at the commit).
func _show_summary() -> void:
	for c in _summary_box.get_children():
		c.queue_free()
	var dials: Array = main.state.get("eon", {}).get("film", {}).get("dials", [])
	if dials.is_empty():
		_summary.visible = false
		return
	_summary_box.add_child(UiTheme.heading("The world they inherit", UiTheme.FONT_SIZE + 4))
	for d in dials:
		var line := Label.new()
		line.text = "%s: %s" % [d["name"], dial_value_text(String(d["name"]), float(d["value"]))]
		line.add_theme_color_override("font_color", UiTheme.ACCENT)
		_summary_box.add_child(line)
		_summary_box.add_child(UiTheme.note(String(d["story"])))
	_summary.visible = true
	UiMotion.reveal(_summary, Vector2(1.0, 0.0))


static func dial_value_text(dial: String, value: float) -> String:
	match dial:
		"Time":
			return "%.2f billion years" % (value / 1e9)
		"The start":
			return "%d%% hard" % int(round(value * 100.0))
	return "%d%%" % int(round(value * 100.0))


func _process(delta: float) -> void:
	if not playing:
		return
	if not paused:
		t = minf(total, t + delta)
	_update(delta)
	if not done and t >= total:
		_end()
	_timeline.queue_redraw()


func _beat_at(time: float) -> int:
	var b := 0
	for i in _starts.size():
		if time >= _starts[i]:
			b = i
	return b


func _enter_beat(b: int) -> void:
	beat = b
	_from = Vector3(main.rig.yaw, main.rig.pitch, main.rig.distance)
	var info: Dictionary = beats[b]
	var radius: float = main.state.get("params", {}).get("radius_km", 6371.0)
	if int(info["hardship"]) >= 0:
		# A hardship the world carries: its place, ringed, and what it will ask of the people.
		_age.text = "A hardship of this world"
		_choice.text = ""
		main.globe.set_life_marker(info["direction"], ring_km(int(info["hardship"])), radius, HARDSHIP_RING)
	else:
		_age.text = ago_text(_end_years - float(main.state["eon"]["milestones"][int(info["milestone"])]["years"]))
		_choice.text = ""
		# The cradle glows while first life holds the screen.
		if int(info["milestone"]) == 1:
			main.globe.set_life_marker(info["direction"], 180.0, radius, Palette.LIFE_RING)
		else:
			main.globe.set_life_marker(Vector3.UP, 0.0, 1.0, Palette.LIFE_RING)
		if b == beats.size() - 1:
			var film: Dictionary = main.state.get("eon", {}).get("film", {})
			if String(film.get("choice_title", "")) != "":
				_choice.text = "Your choice: %s. %s" % [film["choice_title"], film["choice_text"]]
	if b == beats.size() - 1 and not _sheltered.is_empty():
		_choice.text += ("\n" if not _choice.text.is_empty() else "") + _sheltered
	_title.text = info["title"]
	_where.text = _sentence(info["where"])
	_cause.text = main.state.eon.milestones[4].cause if b == beats.size() - 1 else info["cause"]
	_banner.visible = b == 0
	_choice.visible = _choice.text != ""
	UiMotion.reveal(_card, Vector2(0.0, 1.0))


# The ring around a hardship's place, in km: the province for the volcanic belt, wider for the rest.
static func ring_km(hardship: int) -> float:
	return 700.0 if hardship == VOLCANIC else 1000.0


# Near the end of the greening, hold on a place where one more lineage
# could survive. The core supplies the site and filters every candidate.
func _show_refuge() -> void:
	_at_refuge = true
	paused = true
	_pause_button.text = Controls.text("Leave it alone ({pause})")
	_title.text = "A refuge for wildlife"
	_age.text = ago_text(_end_years - float(_eon[beat][1]) * 1e6)
	_where.text = "Near the future first camps"
	_cause.text = "As climates shift, one more lineage could survive here. Shelter one, or leave the land as it is."
	_choice.text = "Only suitable ground within %d km can support it." % int(_refuge.radius_km)
	_choice.visible = true
	for child in _refuge_row.get_children():
		child.queue_free()
	for option in _refuge.options:
		var button := UiTheme.button(_sentence(option.name), _shelter.bind(option))
		button.tooltip_text = _sentence(option.wild) + ". If domesticated, " + option.role + "."
		_refuge_row.add_child(button)
	_refuge_row.visible = true
	var dir: Vector3 = _refuge.direction
	main.globe.set_life_marker(dir, _refuge.radius_km, main.state.params.radius_km, Palette.LIFE_RING)
	main.rig.set_view(atan2(dir.x, dir.z), asin(clampf(dir.y, -1.0, 1.0)), 1.85)
	_light_globe()


func _shelter(option: Dictionary) -> void:
	if not _at_refuge or _refuge.is_empty():
		return
	main.sim.choose_refuge(option.kind)
	_sheltered = "Wild %s survives near the first camps." % option.name
	_title.text = _sentence(option.name)
	_cause.text = _sentence(option.wild) + " survives here. The people will have to discover its uses."
	_refuge_row.visible = false
	_pause_button.text = Controls.text("Continue ({pause})")
	_refuge = {}


func _close_refuge() -> void:
	if not _refuge.is_empty():
		main.sim.choose_refuge(-1)
		_refuge = {}
	_at_refuge = false
	_refuge_row.visible = false


func _show_herd() -> void:
	_at_herd = true
	paused = true
	_pause_button.text = Controls.text("Leave it alone ({pause})")
	_title.text = "The last migration"
	_age.text = "Before the first tool users"
	_where.text = _sentence(_herd.name)
	_cause.text = "The nearest wild herd ranges up to %d km from here. Open a passage to new grazing ground or close one and confine the herd." % roundi(_herd.radius_km)
	_choice.text = "Only suitable ground can sustain them."
	_choice.visible = true
	for child in _refuge_row.get_children():
		child.queue_free()
	for change in [1, -1]:
		var reach := roundi(float(_herd.radius_km) * (1.0 + change * 0.5))
		var action := "Open passage" if change > 0 else "Close passage"
		_refuge_row.add_child(UiTheme.button("%s (%d km)" % [action, reach], _change_herd.bind(change)))
	_refuge_row.visible = true
	var dir: Vector3 = _herd.direction
	main.globe.set_life_marker(dir, _herd.radius_km, main.state.params.radius_km, Palette.LIFE_RING)
	main.rig.set_view(atan2(dir.x, dir.z), asin(clampf(dir.y, -1.0, 1.0)), 2.3)
	_light_globe()


func _show_glaciation() -> void:
	_at_glaciation = true
	paused = true
	_pause_button.text = Controls.text("Leave it alone ({pause})")
	_title.text = "The Great Glaciation"
	_age.text = "Before the first tool users"
	_where.text = _sentence(_glaciation.name)
	_cause.text = "The sea falls as ice gathers. A shelf joins two shores, giving this herd a chance to cross before the sea returns."
	_choice.text = "The ring marks the destination. Only suitable ground can sustain them."
	_choice.visible = true
	for child in _refuge_row.get_children():
		child.queue_free()
	_refuge_row.add_child(UiTheme.button("Help the herd cross", _cross_glaciation))
	_refuge_row.visible = true
	var dir: Vector3 = _glaciation.to
	main.globe.set_life_marker(dir, 380.0, main.state.params.radius_km, Palette.LIFE_RING)
	main.rig.set_view(atan2(dir.x, dir.z), asin(clampf(dir.y, -1.0, 1.0)), 2.3)
	_light_globe()


func _cross_glaciation() -> void:
	if _glaciation.is_empty():
		return
	main.sim.glaciation(true)
	_cause.text = "The herd crossed. After the sea rose again, it remained on the far shore."
	_refuge_row.visible = false
	_pause_button.text = Controls.text("Continue ({pause})")
	_glaciation = {}


func _close_glaciation() -> void:
	if not _glaciation.is_empty():
		main.sim.glaciation(false)
		_glaciation = {}
	_at_glaciation = false
	_refuge_row.visible = false


func _change_herd(change: int) -> void:
	if _herd.is_empty():
		return
	main.sim.herd_passage(change)
	var reach := float(_herd.radius_km) * (1.0 + change * 0.5)
	main.globe.set_life_marker(_herd.direction, reach, main.state.params.radius_km, Palette.LIFE_RING)
	_cause.text = "The herd can now range up to %d km from here." % roundi(reach)
	_refuge_row.visible = false
	_pause_button.text = Controls.text("Continue ({pause})")
	_herd = {}


func _close_herd() -> void:
	if not _herd.is_empty():
		main.sim.herd_passage(0)
		_herd = {}
	_at_herd = false
	_refuge_row.visible = false


func _update(delta: float) -> void:
	if _at_refuge or _at_herd or _at_glaciation:
		return
	var b := _beat_at(t)
	if b != beat:
		_enter_beat(b)
	var local := t - float(_starts[b])
	var length: float = beats[b]["seconds"]
	# The age shown runs through the beat's stretch of history.
	var span: Array = _eon[b]
	var k := smoothstep(0.12, 0.92, local / length)
	var shown := lerpf(span[0], span[1], k)
	main.globe.set_film_eon(shown)
	_update_clock(shown)
	if not _refuge.is_empty() and beats[b].milestone == 3 and local >= length * 0.92:
		_show_refuge()
		return
	if not _glaciation.is_empty() and b == beats.size() - 1 and not done:
		_show_glaciation()
		return
	if not _herd.is_empty() and b == beats.size() - 1 and not done:
		_show_herd()
		return
	# The camera glides to the beat's place, then drifts.
	var dir: Vector3 = beats[b]["direction"]
	var view := _view_for(b, dir, local / length)
	var g := smoothstep(0.0, 1.0, minf(1.0, local / GLIDE_S))
	var yaw := lerp_angle(_from.x, view.x, g) + _drift(b) * maxf(0.0, local - GLIDE_S)
	if not _region_started:
		main.rig.set_view(yaw, lerpf(_from.y, view.y, g), lerpf(_from.z, view.z, g))
	# The last beat comes down to the homeland from orbit: one flight, the
	# land's light coming in as the camera comes down.
	if b == beats.size() - 1 and not _region_started and local >= length - RegionView.BLEND_S:
		_region_started = true
		main.sun_hold = Vector3.ZERO
		if main.region_view.build(main.state):
			main.rig.fly_to(main.region_view.center, main.LAND_DIST, RegionView.BLEND_S)
	# Light from the side, as from orbit at dawn: the day side faces the
	# camera with the terminator in view.
	if not _region_started:
		_light_globe()


func _light_globe() -> void:
	var cam: Transform3D = main.rig.camera.global_transform
	var to_cam: Vector3 = cam.origin.normalized()
	main.sun_hold = (to_cam.rotated(Vector3.UP, deg_to_rad(58.0)) + Vector3.UP * 0.35).normalized()


# How far the eons have run, and how much longer than the shortest world this
# one took: the span of the world's Time (the hardship curve), always on screen.
func _update_clock(shown_myr: float) -> void:
	var elapsed := clampf((shown_myr - _commit_myr) * 1e6, 0.0, _time_years)
	var more := maxf(0.0, _time_years - KIND_YEARS)
	_clock.text = "%.2f of %.2f billion years" % [elapsed / 1e9, _time_years / 1e9]
	if more >= 0.005e9:
		_clock.text += "  ·  %.2f longer than the shortest world" % (more / 1e9)


# Yaw, pitch and distance for a beat at its place.
func _view_for(b: int, dir: Vector3, progress: float) -> Vector3:
	var d := dir.normalized()
	var yaw := atan2(d.x, d.z)
	var pitch := asin(clampf(d.y, -1.0, 1.0))
	var info: Dictionary = beats[b]
	var h := int(info["hardship"])
	if h >= 0:
		# Wide enough to show the barrier, the cold or the belt around the place.
		var far := 3.3 if h == CLIMATE else 2.8 if h == ISOLATION else 2.0 if h == VOLCANIC else 2.4
		return Vector3(yaw, clampf(pitch + 0.15, -1.3, 1.3), far)
	match int(info["milestone"]):
		0:
			return Vector3(yaw, clampf(pitch + 0.2, -1.3, 1.3), 3.3)
		1:
			return Vector3(yaw, pitch, 1.75)
		2:
			return Vector3(yaw, clampf(pitch + 0.3, -1.3, 1.3), 3.7)
		3:
			return Vector3(yaw, pitch, lerpf(2.0, 2.9, smoothstep(0.3, 1.0, progress)))
	return Vector3(yaw, pitch, 1.9)


# Slow yaw drift after the glide, radians a second: wide beats turn the planet.
func _drift(b: int) -> float:
	var info: Dictionary = beats[b]
	if int(info["hardship"]) >= 0:
		return 0.02
	return [0.05, 0.012, 0.07, 0.02, 0.0][int(info["milestone"])]


static func ago_text(years: float) -> String:
	if years >= 1e9:
		return "%.1f billion years ago" % (years / 1e9)
	if years >= 1e6:
		return "%d million years ago" % int(round(years / 1e6))
	return "Today"


static func _sentence(text: String) -> String:
	return text.substr(0, 1).to_upper() + text.substr(1) if text != "" else text


func _on_timeline_input(event: InputEvent) -> void:
	if not (event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT):
		return
	var x: float = (event as InputEventMouseButton).position.x
	var w := _timeline.size.x - 40.0
	var best := 0
	for i in _starts.size():
		if absf(20.0 + w * float(_starts[i]) / total - x) < absf(20.0 + w * float(_starts[best]) / total - x):
			best = i
	if _at_glaciation or _at_herd or best == beats.size() - 1:
		_close_glaciation()
		_close_herd()
		paused = false
		_pause_button.text = Controls.text("Pause ({pause})")
	if _at_refuge or best > 3:
		_close_refuge()
		paused = false
		_pause_button.text = Controls.text("Pause ({pause})")
	if done:
		done = false
		paused = false
		_summary.visible = false
		_meet_button.visible = false
		_replay_button.visible = false
		_pause_button.visible = true
		_skip_button.visible = true
		_region_started = false
	t = float(_starts[best])
	beat = -1


func _draw_timeline() -> void:
	if total <= 0.0:
		return
	var w := _timeline.size.x - 40.0
	var y := 18.0
	var font := _timeline.get_theme_default_font()
	_timeline.draw_line(Vector2(20, y), Vector2(20 + w, y), UiTheme.LINE * Color(1, 1, 1, 4.0), 2.0)
	_timeline.draw_line(Vector2(20, y), Vector2(20 + w * t / total, y), UiTheme.ACCENT, 3.0)
	for i in _starts.size():
		var x := 20.0 + w * float(_starts[i]) / total
		var reached := t >= float(_starts[i])
		var hard: bool = int(beats[i]["hardship"]) >= 0
		var colour := HARDSHIP_RING if hard else UiTheme.ACCENT
		_timeline.draw_circle(Vector2(x, y), 6.0 if i == beat else 4.5, colour if reached else UiTheme.MUTED)
		var label: String = beats[i]["label"]
		var size := font.get_string_size(label, HORIZONTAL_ALIGNMENT_LEFT, -1, UiTheme.FONT_SIZE - 2)
		_timeline.draw_string(font, Vector2(clampf(x - size.x / 2.0, 0.0, _timeline.size.x - size.x), y + 26.0), label,
			HORIZONTAL_ALIGNMENT_LEFT, -1, UiTheme.FONT_SIZE - 2, UiTheme.TEXT if i == beat else UiTheme.MUTED)
	_timeline.draw_circle(Vector2(20.0 + w * t / total, y), 3.0, Color.WHITE)
