# Project the weather transfer and immediate physical landing cues onto the
# globe. Both ends stay tied to the world while the player inspects a valley or
# orbits to the other side. Landing cues finish within one second, work while
# paused, stay visible with the interface hidden, and respect reduced motion.
extends Control

const RAIN := Color("8ad9ff")
const DRY := Color("ffc07a")
const SUN := Color("ffe39b")
const EARTH_UP := Color("e2b87e")
const EARTH_DOWN := Color("7bb2c8")
const RIVER_PULSE := Color("59d4ff")
const RIVER_DRY := Color("d69d63")
const BIRTH_STIR := Color("ffe8a6")
const INK := Color("101b29")
const LANDING_S := 0.95
const ARRIVAL := 0.52   # fraction of the sweep before the far end answers

var view: SocietyView
var _path := {}
var _anchors := PackedVector3Array()
var _exaggeration := -1.0
var _close := false
var _planet := -1
var _record := -1
var _landing := {}
var _landed_ms := 0

# Immediate landing cue state (triggered only on live actions, never on load).
var _planet := -1
var _weather_record := -1
var _land_edit_id := -1
var _river_moves_made := -1
var _lives_count := -1
var _landing := {}
var _landing_age := 0.0
var _landed_ms := 0
var _landing_anchors := PackedVector3Array()
var _landing_aux_anchors := PackedVector3Array()
var _landing_key := []


func setup(society: SocietyView) -> void:
	view = society
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	hide()


func _process(delta: float) -> void:
	if _landing.is_empty():
		return
	_landing_age += minf(delta, 0.05)
	if _landing_age >= LANDING_S:
		_clear_landing()
	else:
		queue_redraw()


func _clear_landing() -> void:
	_landing = {}
	_landing_age = 0.0
	_landing_anchors = PackedVector3Array()
	_landing_aux_anchors = PackedVector3Array()
	_landing_key = []


func landing_state() -> Dictionary:
	return {
		"active": not _landing.is_empty(),
		"kind": String(_landing.get("kind", "")),
		"visible": visible and is_visible_in_tree(),
		"age_s": _landing_age,
		"reduced": UiMotion.reduced(),
	}


# Detect newly landed actions on the current planet (never on initial load or
# planet switch). Works immediately while paused and with the interface hidden.
func _follow_actions() -> void:
	var state: Dictionary = view.main.state
	var planet := int(state.get("planet_serial", -1))
	var so: Dictionary = state.get("society", {})
	var weather_record := int(so.get("last_weather", -1))
	var land_edits: Array = so.get("land_edits", [])
	var land_id := int(land_edits.back().get("id", -1)) if not land_edits.is_empty() else -1
	var river_moves_made := int(so.get("river_moves_made", 0))
	var lives: Array = so.get("lives", [])
	var lives_count := lives.size()

	if planet != _planet:
		_clear_landing()
		_planet = planet
		_weather_record = weather_record
		_land_edit_id = land_id
		_river_moves_made = river_moves_made
		_lives_count = lives_count
		return

	if weather_record > _weather_record:
		var traces: Array = view.main.sim.get_weather_traces()
		if not traces.is_empty() and int(traces.back().get("record", -1)) == weather_record:
			var tr: Dictionary = traces.back()
			var tool := int(tr.get("tool", -1))
			if tool == 0:
				_start_landing({"kind": "rain", "source": tr.direction, "end": tr.downwind, "rain": true})
			elif tool == 1:
				_start_landing({"kind": "clear_skies", "source": tr.direction, "end": tr.downwind, "rain": false})
	elif land_id > _land_edit_id and not land_edits.is_empty():
		var ed: Dictionary = land_edits.back()
		var raise: bool = bool(ed.get("raise", true))
		var cells: PackedVector3Array = ed.get("cells", PackedVector3Array())
		var water: PackedVector3Array = ed.get("water_lost" if raise else "water_gained", PackedVector3Array())
		_start_landing({
			"kind": "land_raise" if raise else "land_lower",
			"center": ed.get("direction", Vector3.ZERO),
			"cells": cells,
			"water": water,
		})
	elif river_moves_made > _river_moves_made:
		var moves: Array = so.get("river_moves", [])
		if not moves.is_empty():
			var mv: Dictionary = moves.back()
			var watered: PackedVector3Array = mv.get("watered", PackedVector3Array())
			if watered.size() < 2:
				watered = PackedVector3Array([mv.get("from", Vector3.ZERO), mv.get("target", Vector3.ZERO)])
			_start_landing({
				"kind": "river_move",
				"watered": watered,
				"dried": mv.get("dried", PackedVector3Array()),
			})
	elif lives_count > _lives_count and not lives.is_empty():
		var born: Dictionary = lives.back()
		_start_landing({
			"kind": "great_person",
			"center": born.get("direction", Vector3.ZERO),
		})

	_weather_record = weather_record
	_land_edit_id = land_id
	_river_moves_made = river_moves_made
	_lives_count = lives_count

	if not _landing.is_empty() and _landing.get("kind", "") in ["rain", "clear_skies"] and view.main.weather_tool >= 0:
		_clear_landing()


func _start_landing(spec: Dictionary) -> void:
	_landing = spec
	_landing_age = 0.0
	_landed_ms = Time.get_ticks_msec()
	_landing_key = []


func _sync_landing_anchors(near: bool, scale_now: float) -> void:
	var key := [_landing.get("kind", ""), near, scale_now, _landing.get("center", Vector3.ZERO),
		_landing.get("source", Vector3.ZERO), _landing.get("end", Vector3.ZERO)]
	if key == _landing_key and not _landing_anchors.is_empty():
		return
	_landing_key = key
	var known := view._known()
	var kind := String(_landing.get("kind", ""))
	var primary := PackedVector3Array()
	var aux := PackedVector3Array()
	if kind in ["rain", "clear_skies"]:
		var src: Vector3 = _landing.source
		var dst: Vector3 = _landing.end
		for i in 17:
			primary.append(src.slerp(dst, i / 16.0))
	elif kind in ["land_raise", "land_lower"]:
		var center: Vector3 = _landing.center
		primary.append(center)
		for d: Vector3 in _landing.cells:
			if d != Vector3.ZERO and d.angle_to(center) > 1e-5:
				primary.append(d)
		for w: Vector3 in _landing.water:
			if w != Vector3.ZERO:
				aux.append(w)
	elif kind == "river_move":
		primary = _subdivide(_landing.watered, 4)
		aux = _subdivide(_landing.dried, 2)
	elif kind == "great_person":
		var c: Vector3 = _landing.center
		if c != Vector3.ZERO:
			primary.append(c)
	_landing_anchors = view.main.sim.surface_points(known[0], known[1], primary, scale_now, near) if not primary.is_empty() else PackedVector3Array()
	_landing_aux_anchors = view.main.sim.surface_points(known[0], known[1], aux, scale_now, near) if not aux.is_empty() else PackedVector3Array()


static func _subdivide(points: PackedVector3Array, segs: int) -> PackedVector3Array:
	if points.size() < 2:
		return points
	var out := PackedVector3Array()
	for i in points.size() - 1:
		var a := points[i]
		var b := points[i + 1]
		for k in segs:
			out.append(a.slerp(b, float(k) / float(segs)))
	out.append(points[points.size() - 1])
	return out


func show_path(data: Dictionary) -> void:
	_follow_actions()
	var near: bool = view.main.region_view.close
	var scale_now := view._exaggeration()
	if not _landing.is_empty():
		_sync_landing_anchors(near, scale_now)
	var show_forecast: bool = not data.is_empty() and not bool(view.main.interface_hidden) and bool(Game.settings.show_labels)
	visible = view.visible and (not _landing.is_empty() or show_forecast)
	if not visible:
		return
	if show_forecast and (data != _path or near != _close or not is_equal_approx(_exaggeration, scale_now)):
		_path = data
		_close = near
		_exaggeration = scale_now
		var steps := PackedVector3Array()
		for i in 17:
			steps.append(data.source.slerp(data.end, i / 16.0))
		for site in data.sites:
			steps.append(site.direction)
		var known := view._known()
		_anchors = view.main.sim.surface_points(known[0], known[1], steps, scale_now, near)
	elif not show_forecast:
		_path = {}
	queue_redraw()


func _draw() -> void:
	var camera := get_viewport().get_camera_3d()
	if camera == null:
		return
	if not _landing.is_empty():
		var t := clampf(_landing_age / LANDING_S, 0.0, 1.0)
		_draw_landing(camera, t)
		return
	if _path.is_empty() or _anchors.size() < 17:
		return
	var points := PackedVector2Array()
	for at in _anchors:
		points.append(view._screen_point(camera, at))
	if not _landing.is_empty():
		_draw_rain(points, float(Time.get_ticks_msec() - _landed_ms) / LANDING_MS)
		return
	var wet: bool = _path.rain
	var reduced := UiMotion.reduced()
	var phase := 0.0 if reduced else fmod(Time.get_ticks_msec() / 2300.0, 1.0)
	var bounds := Rect2(Vector2.ZERO, size).grow(48)
	for i in 16:
		var a := points[i]
		var b := points[i + 1]
		if a.x < -1e8 or b.x < -1e8 or a.distance_to(b) > size.x:
			continue
		var tint := (RAIN if wet else DRY).lerp(DRY if wet else RAIN, i / 15.0)
		draw_line(a, b, Color(INK, 0.55), 4.0, true)
		draw_line(a, b, Color(tint, 0.9), 1.5, true)
		if i % 4 == 2:
			var pos := a.lerp(b, 0.5)
			var dir := a.direction_to(b)
			var head := PackedVector2Array([pos - dir.rotated(0.56) * 9, pos, pos - dir.rotated(-0.56) * 9])
			draw_polyline(head, INK, 5, true)
			draw_polyline(head, tint, 2, true)
		if not reduced and i % 4 == floori(phase * 4):
			draw_circle(a.lerp(b, fmod(phase * 4, 1.0)), 3, Color.WHITE, true, -1, true)
	for i in [0, 16]:
		if not bounds.has_point(points[i]):
			continue
		var here_wet := wet if i == 0 else not wet
		_badge(points[i], "More rain" if here_wet else "Drier air", RAIN if here_wet else DRY)
	var occupied := Rect2()
	for i in _path.sites.size():
		var pos := points[17 + i]
		if not bounds.has_point(pos):
			continue
		var site: Dictionary = _path.sites[i]
		var offset := 1.6 if occupied.has_point(pos) else 1.0
		_badge(pos, site.label, site.tint, offset)
		occupied = Rect2(pos - Vector2(230, 30), Vector2(460, 60))


func _project(camera: Camera3D, arr: PackedVector3Array) -> PackedVector2Array:
	var out := PackedVector2Array()
	for at in arr:
		out.append(view._screen_point(camera, at))
	return out


func _draw_landing(camera: Camera3D, t: float) -> void:
	var kind := String(_landing.get("kind", ""))
	var still := UiMotion.reduced()
	var pts := _project(camera, _landing_anchors)
	var aux := _project(camera, _landing_aux_anchors)
	match kind:
		"rain":
			if pts.size() >= 17:
				_draw_weather_sweep(pts, t, true, still)
		"clear_skies":
			if pts.size() >= 17:
				_draw_clear_skies(pts, t, still)
		"land_raise":
			_draw_land(pts, aux, t, true, still)
		"land_lower":
			_draw_land(pts, aux, t, false, still)
		"river_move":
			_draw_river_pulse(pts, aux, t, still)
		"great_person":
			if not pts.is_empty():
				_draw_birthplace(pts[0], t, still)


func _draw_weather_sweep(points: PackedVector2Array, t: float, rain: bool, still: bool) -> void:
	var front := 16.0 if still else t * 16.0 / ARRIVAL
	var start_col := RAIN if rain else SUN
	var end_col := DRY if rain else RAIN
	for i in 16:
		var a := points[i]
		var b := points[i + 1]
		if a.x < -1e8 or b.x < -1e8 or a.distance_to(b) > size.x:
			continue
		var alpha := 1.0 - smoothstep(0.5, 1.0, t) if still else 1.0 - smoothstep(0.0, 7.0, front - i)
		if front <= i or alpha <= 0.0:
			continue
		var tip := a.lerp(b, minf(front - i, 1.0))
		var tint := start_col.lerp(end_col, i / 15.0)
		draw_line(a, tip, Color(INK, alpha), 8.0, true)
		draw_line(a, tip, Color(tint, alpha), 4.0, true)
		if not still and front <= i + 1:
			draw_circle(tip, 8.0, INK, true, -1, true)
			draw_circle(tip, 5.5, tint, true, -1, true)
	_ripple(points[0], "rain" if rain else "sun", start_col, t if still else t / 0.78, still)
	_ripple(points[16], "sun" if rain else "rain", end_col, t if still else (t - ARRIVAL) / (1.0 - ARRIVAL), still)


# Light breaking through cleared clouds at the target, with held-back moisture
# shifting downwind.
func _draw_clear_skies(points: PackedVector2Array, t: float, still: bool) -> void:
	var at := points[0]
	var bounds := Rect2(Vector2.ZERO, size).grow(64)
	if bounds.has_point(at):
		var alpha := 1.0 - smoothstep(0.45, 1.0, t)
		var open_r := 32.0 if still else lerpf(14.0, 56.0, 1.0 - (1.0 - t) ** 2)
		# Golden light breaking outward through parting cloud rim.
		draw_circle(at, open_r * 0.72, Color(SUN, 0.24 * alpha), true, -1, true)
		draw_arc(at, open_r, 0.0, TAU, 32, Color(Color.WHITE, 0.55 * alpha), 4.0, true)
		draw_arc(at, open_r * 0.78, 0.0, TAU, 28, Color(SUN, 0.9 * alpha), 2.5, true)
		var rays := 8
		for k in rays:
			var ang := TAU * float(k) / float(rays) + (0.0 if still else t * 0.22)
			var r0 := open_r * 0.35
			var r1 := open_r * 1.18
			var dir := Vector2(cos(ang), sin(ang))
			draw_line(at + dir * r0, at + dir * r1, Color(INK, 0.65 * alpha), 4.0, true)
			draw_line(at + dir * r0, at + dir * r1, Color(SUN, 0.95 * alpha), 2.0, true)
	_draw_weather_sweep(points, t, false, still)


# Ground lifting and water retreating when land rises; basin settling and water
# entering when land lowers.
func _draw_land(pts: PackedVector2Array, water_pts: PackedVector2Array, t: float, raise: bool, still: bool) -> void:
	if pts.is_empty():
		return
	var bounds := Rect2(Vector2.ZERO, size).grow(64)
	var center := pts[0]
	var alpha := 1.0 - smoothstep(0.45, 1.0, t)
	var earth := EARTH_UP if raise else EARTH_DOWN
	var ease_t := 0.65 if still else (1.0 - (1.0 - t) ** 2)
	if bounds.has_point(center):
		# Concentric terrace contours rising (lift) or settling inward (basin).
		var lift := 0.0 if still else (lerpf(0.0, -14.0, ease_t) if raise else lerpf(-8.0, 8.0, ease_t))
		for ring in 3:
			var frac := float(ring + 1) / 3.0
			var r := lerpf(16.0, 48.0, frac) if still else (lerpf(12.0, 52.0, frac * (0.55 + 0.45 * ease_t)) if raise else lerpf(54.0, 14.0, frac * (0.4 + 0.6 * ease_t)))
			var pos := center + Vector2(0.0, lift * (1.0 - 0.25 * ring))
			draw_arc(pos, r, 0.0, TAU, 28, Color(INK, 0.7 * alpha), 4.5, true)
			draw_arc(pos, r, 0.0, TAU, 28, Color(earth, 0.9 * alpha), 2.2, true)
		# Crisp vertical rise chevrons or downward basin chevrons.
		var sgn := -1.0 if raise else 1.0
		for k in [-1, 0, 1]:
			var base := center + Vector2(k * 16.0, lift * 0.8)
			var tip := base + Vector2(0.0, sgn * 12.0)
			var chev := PackedVector2Array([base + Vector2(-6.0, -sgn * 2.0), tip, base + Vector2(6.0, -sgn * 2.0)])
			draw_polyline(chev, Color(INK, 0.8 * alpha), 4.5, true)
			draw_polyline(chev, Color(earth, 0.95 * alpha), 2.2, true)
	# Water retreating outward (land rise) or flowing inward into lowered basin.
	var targets := water_pts if not water_pts.is_empty() else pts.slice(1)
	if not targets.is_empty() and bounds.has_point(center):
		for wp in targets:
			if wp.x < -1e8 or not bounds.has_point(wp):
				continue
			var dir := center.direction_to(wp)
			var dist := clampf(center.distance_to(wp), 24.0, 110.0)
			var p0 := center + dir * (lerpf(18.0, dist * 0.45, ease_t) if raise else lerpf(dist, dist * 0.45, ease_t))
			var p1 := center + dir * (lerpf(dist * 0.55, dist, ease_t) if raise else lerpf(dist * 0.55, 16.0, ease_t))
			draw_line(p0, p1, Color(INK, 0.65 * alpha), 5.0, true)
			draw_line(p0, p1, Color(RIVER_PULSE, 0.9 * alpha), 2.4, true)
			var flow := dir if raise else -dir
			var head := PackedVector2Array([p1 - flow.rotated(0.52) * 8.0, p1, p1 - flow.rotated(-0.52) * 8.0])
			draw_polyline(head, Color(INK, 0.7 * alpha), 4.5, true)
			draw_polyline(head, Color(RIVER_PULSE, 0.95 * alpha), 2.0, true)
	elif bounds.has_point(center):
		# Even on dry land without adjacent water cells, show subtle radial retreat / inflow arcs.
		for k in 6:
			var ang := TAU * float(k) / 6.0
			var dir := Vector2(cos(ang), sin(ang))
			var r0 := 34.0 if still else (lerpf(22.0, 44.0, ease_t) if raise else lerpf(56.0, 32.0, ease_t))
			var r1 := 52.0 if still else (lerpf(36.0, 62.0, ease_t) if raise else lerpf(38.0, 18.0, ease_t))
			draw_line(center + dir * r0, center + dir * r1, Color(RIVER_PULSE, 0.55 * alpha), 2.0, true)


# A luminous pulse following a redirected river's new course while its old bed fades.
func _draw_river_pulse(watered: PackedVector2Array, dried: PackedVector2Array, t: float, still: bool) -> void:
	var alpha := 1.0 - smoothstep(0.5, 1.0, t)
	# Fading amber trace on the dried old channel.
	if dried.size() >= 2:
		for i in dried.size() - 1:
			var a := dried[i]
			var b := dried[i + 1]
			if a.x < -1e8 or b.x < -1e8 or a.distance_to(b) > size.x:
				continue
			if i % 2 == 0:
				draw_line(a, b, Color(INK, 0.55 * alpha), 5.0, true)
				draw_line(a, b, Color(RIVER_DRY, 0.8 * alpha), 2.2, true)
	if watered.size() < 2:
		return
	var segs := watered.size() - 1
	var front := float(segs) if still else t * float(segs) * 1.25
	for i in segs:
		var a := watered[i]
		var b := watered[i + 1]
		if a.x < -1e8 or b.x < -1e8 or a.distance_to(b) > size.x:
			continue
		var seg_alpha := alpha if still else (1.0 - smoothstep(0.0, maxf(4.0, float(segs) * 0.45), front - float(i))) * (1.0 - smoothstep(0.75, 1.0, t))
		if front <= float(i) or seg_alpha <= 0.0:
			continue
		var tip := a.lerp(b, minf(front - float(i), 1.0))
		draw_line(a, tip, Color(INK, 0.8 * seg_alpha), 8.5, true)
		draw_line(a, tip, Color(RIVER_PULSE, 0.95 * seg_alpha), 4.2, true)
		if not still and front <= float(i + 1):
			draw_circle(tip, 9.0, Color(INK, 0.9), true, -1, true)
			draw_circle(tip, 6.0, Color.WHITE, true, -1, true)
			draw_circle(tip, 4.0, RIVER_PULSE, true, -1, true)


# A brief, quiet stir at the birthplace of a Great Person (no premature signs
# of teaching or future success before the simulation produces them).
func _draw_birthplace(at: Vector2, t: float, still: bool) -> void:
	if at.x < -1e8 or not Rect2(Vector2.ZERO, size).grow(64).has_point(at):
		return
	var alpha := 1.0 - smoothstep(0.4, 1.0, t)
	var ease_t := 0.55 if still else (1.0 - (1.0 - t) ** 2)
	var r_outer := 28.0 if still else lerpf(14.0, 46.0, ease_t)
	var r_inner := 16.0 if still else lerpf(8.0, 26.0, ease_t)
	draw_circle(at, r_inner, Color(BIRTH_STIR, 0.22 * alpha), true, -1, true)
	draw_arc(at, r_outer, 0.0, TAU, 28, Color(INK, 0.75 * alpha), 4.5, true)
	draw_arc(at, r_outer, 0.0, TAU, 28, Color(BIRTH_STIR, 0.9 * alpha), 2.2, true)
	draw_arc(at, r_inner, 0.0, TAU, 24, Color(Color.WHITE, 0.7 * alpha), 1.8, true)
	for k in 6:
		var ang := TAU * float(k) / 6.0 + (0.0 if still else t * 0.35)
		var d := Vector2(cos(ang), sin(ang))
		var p := at + d * (r_outer * 0.85)
		draw_circle(p, 3.2, Color(INK, 0.7 * alpha), true, -1, true)
		draw_circle(p, 2.0, Color(BIRTH_STIR, 0.95 * alpha), true, -1, true)


func _ripple(at: Vector2, icon: String, tint: Color, age: float, still: bool) -> void:
	if age < 0.0 or age >= 1.0 or not Rect2(Vector2.ZERO, size).grow(50).has_point(at):
		return
	var radius := 24.0 if still else lerpf(19.0, 48.0, 1.0 - (1.0 - age) ** 2)
	var alpha := 1.0 - smoothstep(0.35, 1.0, age)
	draw_circle(at, radius, Color(tint, 0.18 * alpha), true, -1, true)
	draw_circle(at, radius, Color(INK, alpha), false, 5, true)
	draw_circle(at, radius, Color(tint, alpha), false, 2.5, true)
	draw_circle(at, 18.0, Color(INK, alpha), true, -1, true)
	UiIcons.draw(self, icon, Rect2(at - Vector2(12, 12), Vector2(24, 24)), Color(tint, alpha))


func _badge(pos: Vector2, word: String, tint: Color, side := -1.0) -> void:
	var font := get_theme_default_font()
	var fs := ShellTheme.px(ShellTheme.MIN_FONT)
	var h := maxf(26.0, fs + 10.0)
	var w := font.get_string_size(word, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x + 20.0
	var center := pos + Vector2(0, side * 61)
	draw_line(pos, center, INK, 3)
	draw_circle(pos, 7, INK, true, -1, true)
	draw_circle(pos, 4, tint, true, -1, true)
	var rect := Rect2(center - Vector2(w * 0.5, h * 0.5), Vector2(w, h))
	draw_rect(rect, Color(INK, 0.95))
	draw_rect(rect, Color(tint, 0.78), false, 1.5)
	var ty := rect.position.y + h * 0.5 + (font.get_ascent(fs) - font.get_descent(fs)) * 0.5
	draw_string(font, Vector2(rect.position.x + 10.0, ty), word, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, tint)
