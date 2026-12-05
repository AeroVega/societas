# The eon film (sprint 5): the billions of years between the committed world
# and the first tool users, as a guided film. The times, places and causes
# are the simulation's history (state "eon"); this script only directs it:
# the camera's path and timing, the captions and the timeline are authored
# presentation. Life spreads on screen because the film moves the age the
# globe shows (Globe.set_film_eon) through the history's own arrival times,
# so replaying needs no rebuild.
class_name EonFilm
extends Control

signal finished

const BEAT_S := [8.0, 9.0, 12.0, 14.0, 11.0]  # how long each milestone holds the screen
const GLIDE_S := 3.5                          # the camera's glide to each place
const LABELS := ["The world", "First life", "Oxygen", "Life ashore", "Tool users"]

var main: Node
var playing := false
var paused := false
var done := false
var t := 0.0
var total := 0.0
var beat := -1
var _ms: Array = []
var _starts: Array = []
var _eon: Array = []       # [from, to] million years per beat
var _end_years := 0.0
var _from := Vector3.ZERO  # yaw, pitch, distance at the beat's start
var _region_started := false
var _card: PanelContainer
var _age: Label
var _title: Label
var _where: Label
var _cause: Label
var _timeline: Control
var _pause_button: Button
var _skip_button: Button
var _replay_button: Button
var _meet_button: Button
var _banner: Label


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
	_pause_button = UiTheme.button("Pause (Space)", toggle_pause)
	row.add_child(_pause_button)
	_skip_button = UiTheme.button("Skip to the species (Esc)", skip)
	row.add_child(_skip_button)
	_replay_button = UiTheme.button("Replay", replay)
	row.add_child(_replay_button)
	_meet_button = UiTheme.button("Meet them", func(): _finish())
	row.add_child(_meet_button)
	for b in [_pause_button, _skip_button, _replay_button, _meet_button]:
		b.custom_minimum_size = Vector2(0, 34)


# Starts the film from the history in `state` (the core's eon milestones).
func play(state: Dictionary) -> void:
	var eon: Dictionary = state.get("eon", {})
	_ms = eon.get("milestones", [])
	if _ms.size() < 5:
		return
	_end_years = _ms[4]["years"]
	var commit_myr: float = eon.get("commit_years", 0.0) / 1e6
	var oxygen: float = _ms[2]["years"] / 1e6
	var ashore: float = _ms[3]["years"] / 1e6
	var green: float = minf(ashore + 380.0, _end_years / 1e6 - 30.0)
	_eon = [[commit_myr, commit_myr], [commit_myr, commit_myr],
		[maxf(commit_myr, oxygen - 230.0), oxygen + 70.0], [ashore - 5.0, green], [green, _end_years / 1e6]]
	_starts = []
	total = 0.0
	for s in BEAT_S:
		_starts.append(total)
		total += s
	t = 0.0
	beat = -1
	done = false
	paused = false
	playing = true
	_region_started = false
	visible = true
	_meet_button.visible = false
	_replay_button.visible = false
	_skip_button.visible = true
	_pause_button.visible = true
	_pause_button.text = "Pause (Space)"
	if main.region_view.active:
		main.region_view.leave()
	main.globe.set_film_eon(commit_myr)
	main.globe.set_life_marker(Vector3.UP, 0.0, 1.0)
	UiMotion.reveal(self, Vector2(0.5, 1.0), false)


func toggle_pause() -> void:
	if not playing:
		return
	paused = not paused
	_pause_button.text = "Continue (Space)" if paused else "Pause (Space)"


# Straight to the species' arrival: the history is all there already.
func skip() -> void:
	if not playing:
		return
	t = total
	_enter_beat(4)
	_update(0.0)
	if not _region_started:
		_region_started = true
		main.region_view.enter(false)
	_end()


func replay() -> void:
	play(main.state)


func _finish() -> void:
	stop()
	finished.emit()


# Ends the film's hold on the view: the globe follows the clock again.
func stop() -> void:
	playing = false
	visible = false
	main.globe.set_film_eon(-1.0)
	if not main.region_view.active:
		main.sun_hold = Vector3.ZERO
	var life: Dictionary = main.state.get("life", {})
	if life.get("present", false) and int(life.get("first_life_cell", -1)) >= 0:
		main.globe.set_life_marker(main.sim.cell_center(life["first_life_cell"]), 180.0,
			main.state.get("params", {}).get("radius_km", 6371.0))


func _end() -> void:
	done = true
	paused = true
	_pause_button.visible = false
	_skip_button.visible = false
	_replay_button.visible = true
	_meet_button.visible = true
	_meet_button.grab_focus.call_deferred()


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
	var m: Dictionary = _ms[b]
	_age.text = ago_text(_end_years - float(m["years"]))
	_title.text = m["title"]
	_where.text = _sentence(m["where"])
	_cause.text = m["cause"]
	_banner.visible = b == 0
	UiMotion.reveal(_card, Vector2(0.0, 1.0))
	# The cradle glows while first life holds the screen.
	if b == 1:
		main.globe.set_life_marker(m["direction"], 180.0, main.state.get("params", {}).get("radius_km", 6371.0))
	elif b == 2:
		main.globe.set_life_marker(Vector3.UP, 0.0, 1.0)


func _update(delta: float) -> void:
	var b := _beat_at(t)
	if b != beat:
		_enter_beat(b)
	var local := t - float(_starts[b])
	var length: float = BEAT_S[b]
	# The age shown runs through the beat's stretch of history.
	var span: Array = _eon[b]
	var k := smoothstep(0.12, 0.92, local / length)
	main.globe.set_film_eon(lerpf(span[0], span[1], k))
	# The camera glides to the beat's place, then drifts.
	var dir: Vector3 = _ms[b]["direction"]
	var view := _view_for(b, dir, local / length)
	var g := smoothstep(0.0, 1.0, minf(1.0, local / GLIDE_S))
	var yaw := lerp_angle(_from.x, view.x, g) + _drift(b) * maxf(0.0, local - GLIDE_S)
	main.rig.set_view(yaw, lerpf(_from.y, view.y, g), lerpf(_from.z, view.z, g))
	# The last beat comes down to the homeland from orbit.
	if b == 4 and not _region_started and local >= length - RegionView.BLEND_S:
		_region_started = true
		main.region_view.enter(true)
	# Light from the side, as from orbit at dawn: the day side faces the
	# camera with the terminator in view.
	if not main.region_view.active:
		var cam: Transform3D = main.rig.camera.global_transform
		var to_cam: Vector3 = cam.origin.normalized()
		main.sun_hold = (to_cam.rotated(Vector3.UP, deg_to_rad(58.0)) + Vector3.UP * 0.35).normalized()


# Yaw, pitch and distance for a beat at its place.
func _view_for(b: int, dir: Vector3, progress: float) -> Vector3:
	var d := dir.normalized()
	var yaw := atan2(d.x, d.z)
	var pitch := asin(clampf(d.y, -1.0, 1.0))
	match b:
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
	return [0.05, 0.012, 0.07, 0.02, 0.0][b]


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
	if done:
		done = false
		paused = false
		_meet_button.visible = false
		_replay_button.visible = false
		_pause_button.visible = true
		_skip_button.visible = true
		if main.region_view.active:
			main.region_view.leave()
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
		_timeline.draw_circle(Vector2(x, y), 6.0 if i == beat else 4.5, UiTheme.ACCENT if reached else UiTheme.MUTED)
		var label: String = LABELS[i]
		var size := font.get_string_size(label, HORIZONTAL_ALIGNMENT_LEFT, -1, UiTheme.FONT_SIZE - 2)
		_timeline.draw_string(font, Vector2(clampf(x - size.x / 2.0, 0.0, _timeline.size.x - size.x), y + 26.0), label,
			HORIZONTAL_ALIGNMENT_LEFT, -1, UiTheme.FONT_SIZE - 2, UiTheme.TEXT if i == beat else UiTheme.MUTED)
	_timeline.draw_circle(Vector2(20.0 + w * t / total, y), 3.0, Color.WHITE)
