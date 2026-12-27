# The climate and weather preview (climate/forecast.h through SimCore.forecast_layer): an optional layer over
# the globe for reading the planet's weather and seeing how a change shifts it. It only reads: nothing here
# decides anything about the world. The summaries are worked out on a worker thread, only while the layer is
# open and only the newest one asked for; closed, the layer costs nothing.
class_name WeatherPreview
extends Control

# What can be shown. NOW is drawn here; the others are climate/forecast.h's views.
const NOW := -1
enum { WINDS, TEMPERATURE, RAIN, SEA, CYCLONES, FRONTS, THUNDER }
const THIS_SEASON := -1
const YEAR := 4

const TABS := [["Now", NOW], ["Winds", WINDS], ["Temperature", TEMPERATURE], ["Rain", RAIN], ["Sea warmth", SEA], ["Storm seasons", CYCLONES]]
const STORMS := [["Cyclones", CYCLONES], ["Fronts", FRONTS], ["Thunder", THUNDER]]

# Ramps read without telling red from green: they climb from dark to light, or part to blue and orange.
const RAMPS := {
	WINDS: ["2a2250", "30508a", "2f8b8d", "73c66a", "f7e85a"],
	TEMPERATURE: ["313a8c", "4f9bc9", "eee8b8", "e58f3c", "8a1f22"],
	RAIN: ["e8d8a8", "b9d29a", "5fae9d", "2c739e", "1d2f78"],
	SEA: ["1d2a6b", "2d6fa6", "49aba0", "e6c867", "d9572b"],
	CYCLONES: ["f5e6a0", "f2b04a", "d8623f", "94316b", "3d1556"],
	FRONTS: ["e6e3d8", "a9c4d8", "6a93c2", "46599e", "2c2466"],
	THUNDER: ["ece6c4", "f0c96a", "d98c40", "99503f", "4b2438"],
}
# A change: less, little, none, little more, more.
const LESS_MORE := ["1f5fa8", "7fb2d9", "a9a39a", "f0b366", "b4531a"]
const MORE_LESS := ["b4531a", "f0b366", "a9a39a", "7fb2d9", "1f5fa8"]   # rain: more is blue

const SETTLE_MS := 250          # no more than four workings out a second
const REST := 3.0               # after a new climate, rest this many times what it took to work out
const STEADY_MS := 4500         # how long the climate must hold still before the notes speak
const SEASON_HOLD_MS := 8000    # how long "this season" holds, however fast the years go by
const UNDER := Color(0.02, 0.04, 0.08, 0.62)
const PAST := Color(1.0, 0.95, 0.82, 0.95)
const AHEAD := Color(1.0, 0.83, 0.42, 1.0)
const MAY_GO := Color(0.13, 0.25, 0.55)   # the cone's own blue: a warm fill over white cloud read as bare land

var main: Node
var on := false
var view := NOW
var storm_view := CYCLONES      # which of the storm seasons' pictures
var period := THIS_SEASON
var difference := false

var _layer := {}
var _layer_asked := []
var _task := -1
var _box := [{}]
var _task_asked := []
var _asked_ms := 0
var _done_ms := -100000         # when a new climate was last worked out, and what it took
var _took_ms := 0.0
var _key_ms := 0                # when the climate last moved
var _seen_key := 0
var _planet := -1
var _edit: Array = []
var _held := false
var _notes_shown := PackedStringArray()
var _season := 0
var _season_ms := -100000
var _storms: Array = []
var _storms_ms := 0
var _view3 := Transform3D()
var _ribbons: MeshInstance3D
var _ribbon_key := ""
var _ribbon_arrays: Array = []   # waiting to be made into the mesh
var _mouse := Vector2.INF
var _words_ms := 0

var _panel: PanelContainer
var _scroll: ScrollContainer
var _box_column: VBoxContainer
var _tabs: Array[Button] = []
var _storm_row: Control
var _storm_tabs: Array[Button] = []
var _season_pick: OptionButton
var _season_row: Control
var _meaning: Label
var _legend: LegendBar
var _legend_ends: Label
var _marks_words: Label
var _empty: Label
var _hold: Button
var _diff: Button
var _settling: Label
var _notes: VBoxContainer
var _pointer: PanelContainer
var _pointer_words: Label


# The colours of the picture as a bar, with the numbers under it.
class LegendBar extends Control:
	var ramp := PackedColorArray()
	var ticks: Array = []   # [[0..1, words]]
	var sparse := false     # nothing at the low end

	func _init() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func set_scale_of(colours: PackedColorArray, marks: Array, fades: bool) -> void:
		ramp = colours
		ticks = marks
		sparse = fades
		custom_minimum_size.y = 14.0 + ShellTheme.medium().get_height(int((ShellTheme.SMALL - 3) * ShellTheme.text_scale)) + 4.0
		queue_redraw()

	func _colour_at(x: float) -> Color:
		var k := minf(x * (ramp.size() - 1), ramp.size() - 1.001)
		var c := ramp[int(k)].lerp(ramp[int(k) + 1], k - int(k))
		if sparse and x < 0.12:
			c.a = x / 0.12
		return c

	func _draw() -> void:
		if ramp.size() < 2:
			return
		# Quads that share their edges: where it fades, an overlap or a gap would show as teeth.
		var steps := 50
		for i in steps:
			var x0 := float(i) / steps * size.x
			var x1 := float(i + 1) / steps * size.x
			var c0 := _colour_at(float(i) / steps)
			var c1 := _colour_at(float(i + 1) / steps)
			draw_polygon(PackedVector2Array([Vector2(x0, 0), Vector2(x1, 0), Vector2(x1, 12), Vector2(x0, 12)]),
				PackedColorArray([c0, c1, c1, c0]))
		draw_rect(Rect2(0, 0, size.x, 12), ShellTheme.MUTED * Color(1, 1, 1, 0.5), false, 1.0)
		var face := ShellTheme.medium()
		var pt := int((ShellTheme.SMALL - 3) * ShellTheme.text_scale)
		var right := -1.0
		for t: Array in ticks:
			var x: float = t[0] * size.x
			draw_line(Vector2(x, 0), Vector2(x, 15), ShellTheme.TEXT, 1.0)
			var w := face.get_string_size(t[1], HORIZONTAL_ALIGNMENT_LEFT, -1, pt).x
			var at := clampf(x - w * 0.5, 0.0, size.x - w)
			if at > right + 6.0:
				draw_string(face, Vector2(at, 14.0 + face.get_ascent(pt)), t[1], HORIZONTAL_ALIGNMENT_LEFT, -1, pt, ShellTheme.MUTED)
				right = at + w


func setup(main_node: Node) -> void:
	main = main_node
	name = "WeatherPreview"
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_build_panel()
	_ribbons = MeshInstance3D.new()
	_ribbons.name = "PreviewWinds"
	var m := ShaderMaterial.new()
	m.shader = load("res://assets/shaders/flow_line.gdshader")
	m.render_priority = 3
	_ribbons.material_override = m
	_ribbons.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_ribbons.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	_ribbons.visible = false
	main.world_root.add_child(_ribbons)


func _exit_tree() -> void:
	_finish_task()


func _finish_task() -> void:
	if _task >= 0:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1


func toggle() -> void:
	set_on(not on)


func set_on(value: bool) -> void:
	if value == on or (value and not main.state.get("has_planet", false)):
		return
	on = value
	if on:
		if main.water_preview != null:
			main.water_preview.set_on(false)
		main.set_overlay(0)
		_layer_asked = []
		_asked_ms = 0
		_season_ms = -100000
		_key_ms = Time.get_ticks_msec()
	else:
		main.globe.set_forecast(null)
		_ribbons.visible = false
		_ribbons.mesh = null
		_ribbon_key = ""
		_ribbon_arrays = []
		_pointer.visible = false
		_panel.visible = false
		_storms = []
		_layer = {}
	queue_redraw()


# Whether what is drawn is not yet what was asked about (tools and tests). While time runs the climate moves on
# every other second, and a slow computer may take longer than that to work it out: a picture of a moment ago
# is then the answer. Standing still, it must be of this very climate.
func pending() -> bool:
	if not on or view == NOW:
		return false
	if not _ribbon_arrays.is_empty() or _layer.is_empty():
		return true
	var want := _request_key()
	return _layer_asked != want and (main.state.get("paused", false) or not _only_climate_moved(want))


# Whether the picture drawn is the one wanted but for the climate having moved on.
func _only_climate_moved(want: Array) -> bool:
	if _layer_asked.size() != want.size() or _layer_asked[1] == want[1]:
		return false
	var then := _layer_asked.duplicate()
	then[1] = want[1]
	return then == want


func show_view(to: int, at_period := -2) -> void:
	view = to
	if to == CYCLONES or to == FRONTS or to == THUNDER:
		storm_view = to
	if at_period != -2:
		period = at_period
	_apply_picture()
	queue_redraw()


# The next or the last view in the panel's row.
func step_view(by: int) -> void:
	var at := 0
	for i in TABS.size():
		if TABS[i][1] == (CYCLONES if view == FRONTS or view == THUNDER else view):
			at = i
	var to: int = TABS[posmod(at + by, TABS.size())][1]
	show_view(storm_view if to == CYCLONES else to)


func set_difference(value: bool) -> void:
	difference = value and _held
	_apply_picture()


func hold(value: bool) -> void:
	main.sim.forecast_hold(value)
	_held = value
	if not value:
		difference = false
		_notes_shown = PackedStringArray()
	_layer_asked = []   # the notes are against what is held


# The season or year being shown: 0 to 3, or 4.
func _period_now() -> int:
	if period != THIS_SEASON:
		return period
	var now := Time.get_ticks_msec()
	if now - _season_ms > SEASON_HOLD_MS:
		var years: float = main.weather_view.frame.get("years", 0.0)
		_season = int(floorf((years - floorf(years)) * 4.0)) % 4
		_season_ms = now
	return _season


func _shown_view() -> int:
	return storm_view if view == CYCLONES or view == FRONTS or view == THUNDER else view


func _request_key() -> Array:
	return [main.state.get("planet_serial", 0), main.sim.forecast_key(), _shown_view() if view != NOW else 0, _period_now(), difference and _held, _held]


func _process(_delta: float) -> void:
	if not on or main == null or main.rig == null or main.sim == null:
		return
	if not main.state.get("has_planet", false) or main.globe.overlay != 0 or (main.water_preview != null and main.water_preview.on):
		set_on(false)
		return
	_follow_world()
	_make_ribbons()
	_ask()
	_follow_picture()
	_panel.visible = main.ui.visible
	_sync_panel()
	_follow_pointer()
	var now := Time.get_ticks_msec()
	if view == NOW and now - _storms_ms > 100:
		_storms_ms = now
		_storms = main.sim.forecast_storms()
		queue_redraw()
	var seen: Transform3D = main.rig.camera.global_transform.translated(main.rig.world_origin)
	if seen != _view3:
		_view3 = seen
		queue_redraw()
	if _ribbons.visible:
		var m: ShaderMaterial = _ribbons.material_override
		m.set_shader_parameter("flow_time", main.flow_time)
		m.set_shader_parameter("drift", 0.0 if Game.settings.reduce_motion else 1.0)


# Another planet forgets what was held; a change made by hand holds the climate before it, once.
func _follow_world() -> void:
	var planet: int = main.state.get("planet_serial", 0)
	# (Not the parameters: the sea's level drifts by itself, as ice and water come and go.)
	var edit: Array = [main.state.get("undo_count", 0), main.state.get("redo_count", 0), main.last_edit_ms]
	if planet != _planet:
		_planet = planet
		_finish_task()
		main.sim.forecast_forget()
		_layer = {}
		_layer_asked = []
		_held = false
		difference = false
		_notes_shown = PackedStringArray()
		_seen_key = 0
		_edit = edit
		return
	if not _edit.is_empty() and edit != _edit and not _held and not _layer.is_empty():
		hold(true)
	_edit = edit


func _ask() -> void:
	if _task >= 0:
		if not WorkerThreadPool.is_task_completed(_task):
			return
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
		var got: Dictionary = _box[0]
		if not got.is_empty() and _task_asked[0] == main.state.get("planet_serial", 0):
			if got["key"] != _seen_key:
				_done_ms = Time.get_ticks_msec()
				_took_ms = got["ms"]
				if _seen_key != 0 and float(got["moved"]) > 1.0:
					_key_ms = Time.get_ticks_msec()
				_seen_key = got["key"]
			_layer = got
			_layer_asked = _task_asked
			_apply_picture()
	var key := _request_key()
	if key == _layer_asked or Time.get_ticks_msec() - _asked_ms < SETTLE_MS or main.state.get("busy", false):
		return
	if key[1] == 0:
		return   # no storms yet
	if _only_climate_moved(key) and Time.get_ticks_msec() - _done_ms < REST * _took_ms:
		return
	_asked_ms = Time.get_ticks_msec()
	_task_asked = key
	var request := {"view": maxi(key[2], 0), "period": key[3], "difference": key[4]}
	var box := [{}]
	_box = box
	var sim: SimCore = main.sim
	_task = WorkerThreadPool.add_task(func(): box[0] = sim.forecast_layer(request), false, "weather preview")


# --- The picture -------------------------------------------------------------------------

func _ramp_of(v: int, changed: bool) -> PackedColorArray:
	var names: Array = (MORE_LESS if v == RAIN else LESS_MORE) if changed else RAMPS[v]
	var out := PackedColorArray()
	for c: String in names:
		out.append(Color(c))
	return out


func _follow_picture() -> void:
	# "This season" turning over asks anew by itself; the view changing does too.
	if view == NOW and (_ribbons.visible or main.globe._surface_params.get("forecast_on", 0.0) > 0.0):
		main.globe.set_forecast(null)
		_ribbons.visible = false


func _apply_picture() -> void:
	if not on:
		return
	var v := _shown_view()
	if view == NOW or _layer.is_empty() or _layer_asked.size() < 3 or _layer_asked[2] != v:
		if view == NOW or _layer.is_empty():
			main.globe.set_forecast(null)
			_ribbons.visible = false
		return
	var changed: bool = _layer.get("difference", false)
	var image := Image.create_from_data(_layer["width"], _layer["height"], false, Image.FORMAT_RGF, _layer["data"])
	var texture := ImageTexture.create_from_image(image)
	var style := 2 if changed else (1 if v == CYCLONES or v == FRONTS or v == THUNDER or v == WINDS else 0)
	var steps := 8.0 if changed else (5.0 if v == CYCLONES else (6.0 if v != TEMPERATURE else 13.0))
	main.globe.set_forecast(texture, _ramp_of(v, changed), style, steps, v == SEA)
	var arrays: Array = _layer.get("ribbons", [])
	var mesh_key := "%d %d %d" % [_layer["key"], v, _layer["period"]]
	if arrays.is_empty() or changed:
		_ribbons.visible = false
		_ribbon_key = ""
		_ribbon_arrays = []
	elif mesh_key != _ribbon_key:
		_ribbon_key = mesh_key
		_ribbon_arrays = arrays


# The wind's lines, a frame after their picture, so that no frame carries both.
func _make_ribbons() -> void:
	if _ribbon_arrays.is_empty():
		return
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, _ribbon_arrays)
	_ribbon_arrays = []
	_ribbons.mesh = mesh
	_ribbons.visible = view != NOW
	var m: ShaderMaterial = _ribbons.material_override
	m.set_shader_parameter("shown", 1.0 if _shown_view() == WINDS else 0.8)
	m.set_shader_parameter("sea", false)


# --- Now: the storms in the sky ----------------------------------------------------------

static func storm_name(kind: String, wind_ms: float) -> String:
	match kind:
		"cyclone":
			return "Great cyclone" if wind_ms >= 50.0 else ("Tropical cyclone" if wind_ms >= 33.0 else "Tropical storm")
		"front":
			return "Strong front" if wind_ms >= 20.0 else ("Storm front" if wind_ms >= 12.0 else "Front")
		"thunder":
			return "Thunderstorms"
		"monsoon":
			return "Monsoon rains"
		"dust":
			return "Dust storm"
	return "Storm"


# The compass word for a way over the ground at a place.
static func compass(at: Vector3, way: Vector3) -> String:
	var east := Vector3.UP.cross(at)
	east = east.normalized() if east.length() > 1e-6 else Vector3.RIGHT
	var north := at.cross(east).normalized()
	var names := ["east", "northeast", "north", "northwest", "west", "southwest", "south", "southeast"]
	return names[posmod(int(roundf(atan2(way.dot(north), way.dot(east)) / (PI / 4.0))), 8)]


func _on_screen(direction: Vector3) -> Vector2:
	# A little above sea level: asking the ground's height at every point of every cone costs milliseconds.
	var p := direction * 1.002
	var eye: Vector3 = main.rig.eye()
	if (eye - p).dot(p) <= 0.0 or main.rig.behind(p):
		return Vector2.INF
	return main.rig.screen_point(p)


func _runs(directions: PackedVector3Array) -> Array:
	var out: Array = []
	var run := PackedVector2Array()
	for d in directions:
		var q := _on_screen(d)
		if q != Vector2.INF:
			run.append(q)
		elif run.size() > 0:
			out.append(run)
			run = PackedVector2Array()
	if run.size() > 0:
		out.append(run)
	return out


# The cone's two edges, then filled between neighbouring steps.
func _draw_cone(storm: Dictionary) -> void:
	var mid: PackedVector3Array = storm["ahead"]
	var half: PackedFloat32Array = storm["half_km"]
	var radius: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var left := PackedVector3Array()
	var right := PackedVector3Array()
	for i in mid.size():
		var forward: Vector3 = (mid[mini(i + 1, mid.size() - 1)] - mid[maxi(i - 1, 0)]).normalized()
		var side := mid[i].cross(forward).normalized()
		var wide: float = half[i] / radius if i > 0 else 0.0   # (from the storm itself)
		var a := (mid[i] + side * wide).normalized()
		var b := (mid[i] - side * wide).normalized()
		# Where the way bends sharply the inner edge would run backward and fold: it waits instead.
		if i > 0 and (a - left[i - 1]).dot(forward) < 0.0:
			a = left[i - 1]
		if i > 0 and (b - right[i - 1]).dot(forward) < 0.0:
			b = right[i - 1]
		left.append(a)
		right.append(b)
	for i in mid.size() - 1:
		var quad := [_on_screen(left[i]), _on_screen(left[i + 1]), _on_screen(right[i + 1]), _on_screen(right[i])]
		if quad.has(Vector2.INF):
			continue
		var fill := Color(MAY_GO, lerpf(0.42, 0.16, float(i) / maxf(mid.size() - 1, 1)))
		for tri: PackedVector2Array in [PackedVector2Array([quad[0], quad[1], quad[2]]), PackedVector2Array([quad[0], quad[2], quad[3]])]:
			draw_primitive(tri, PackedColorArray([fill, fill, fill]), PackedVector2Array())
	# The edges dashed, all of them in one call: a call a dash costs milliseconds with a sky full of storms.
	var dashes := PackedVector2Array()
	for edge: PackedVector3Array in [left, right]:
		for run: PackedVector2Array in _runs(edge):
			for i in run.size() - 1:
				var long := run[i].distance_to(run[i + 1])
				var at := 0.0
				while at < long:
					dashes.append(run[i].lerp(run[i + 1], at / long))
					dashes.append(run[i].lerp(run[i + 1], minf(at + 5.0, long) / long))
					at += 9.0
	if not dashes.is_empty():
		draw_multiline(dashes, UNDER, 3.4, true)
		draw_multiline(dashes, AHEAD, 1.5, true)
	var end := _runs(PackedVector3Array([left[left.size() - 1], mid[mid.size() - 1], right[right.size() - 1]]))
	for run: PackedVector2Array in end:
		if run.size() > 1:
			draw_polyline(run, UNDER, 3.4, true)
			draw_polyline(run, AHEAD, 1.5, true)


func _glyph(at: Vector2, kind: String, r: float) -> void:
	draw_circle(at, r + 3.0, UNDER)
	match kind:
		"cyclone":
			draw_arc(at, r, -PI * 0.2, PI * 0.9, 14, PAST, 2.2, true)
			draw_arc(at, r, PI * 0.8, PI * 1.9, 14, PAST, 2.2, true)
			draw_circle(at, r * 0.35, PAST)
		"front":
			draw_line(at + Vector2(-r, 0), at + Vector2(r, 0), PAST, 2.0, true)
			for dx in [-r * 0.5, r * 0.5]:
				draw_colored_polygon(PackedVector2Array([at + Vector2(dx - 3, 0), at + Vector2(dx + 3, 0), at + Vector2(dx, -5)]), PAST)
		"thunder":
			draw_polyline(PackedVector2Array([at + Vector2(1, -r), at + Vector2(-3, 1), at + Vector2(1, 0), at + Vector2(-1, r)]), PAST, 2.0, true)
		"monsoon":
			for dx in [-4.0, 0.0, 4.0]:
				draw_line(at + Vector2(dx + 2, -r * 0.7), at + Vector2(dx - 2, r * 0.7), PAST, 1.6, true)
		"dust":
			for dy in [-3.5, 0.0, 3.5]:
				draw_line(at + Vector2(-r, dy), at + Vector2(r, dy), PAST, 1.4, true)


# Which storms carry a way ahead and their name: the great ones, so that the picture stays readable.
static func _leading(storm: Dictionary) -> bool:
	return storm["kind"] == "cyclone" or storm["wind_ms"] >= 22.0


func _draw() -> void:
	if not on or view != NOW:
		return
	var face := ShellTheme.medium()
	var pt := int((ShellTheme.SMALL - 2) * ShellTheme.text_scale)
	var names: Array = []
	var ordered := _storms.duplicate()
	ordered.sort_custom(func(a, b): return a["wind_ms"] * a["strength"] > b["wind_ms"] * b["strength"])
	for storm: Dictionary in ordered:
		var lead := _leading(storm)
		if lead:
			_draw_cone(storm)
			for run: PackedVector2Array in _runs(storm["past"]):
				if run.size() > 1:
					draw_polyline(run, UNDER, 4.6, true)
					draw_polyline(run, PAST, 2.0, true)
	for storm: Dictionary in ordered:
		var at := _on_screen(storm["at"])
		if at == Vector2.INF:
			continue
		var at3: Vector3 = storm["at"]
		var ahead := _on_screen((at3 + Vector3(storm["heading"]) * 0.03).normalized())
		if ahead != Vector2.INF and ahead.distance_to(at) > 1.0:
			var d := (ahead - at).normalized()
			var tip := at + d * 24.0
			draw_line(at + d * 10.0, tip, UNDER, 5.0, true)
			draw_line(at + d * 10.0, tip, PAST, 2.0, true)
			draw_colored_polygon(PackedVector2Array([tip + d * 6.0, tip + d.orthogonal() * 4.0, tip - d.orthogonal() * 4.0]), PAST)
		_glyph(at, storm["kind"], 8.0 if _leading(storm) else 6.0)
		if _leading(storm) and names.size() < 10:
			var words := "%s, %d m/s" % [storm_name(storm["kind"], storm["wind_ms"]), roundi(storm["wind_ms"])]
			var w := face.get_string_size(words, HORIZONTAL_ALIGNMENT_LEFT, -1, pt).x
			var box := Rect2(at + Vector2(-w * 0.5, 14.0), Vector2(w, pt + 4.0))
			if names.any(func(r: Rect2): return r.intersects(box)):
				continue
			names.append(box)
			var base := box.position + Vector2(0, pt)
			draw_string_outline(face, base, words, HORIZONTAL_ALIGNMENT_LEFT, -1, pt, 6, Color(0, 0, 0, 0.8))
			draw_string(face, base, words, HORIZONTAL_ALIGNMENT_LEFT, -1, pt, ShellTheme.TEXT)


# --- The pointer ---------------------------------------------------------------------------

func _input(event: InputEvent) -> void:
	if on and event is InputEventMouseMotion:
		_mouse = event.position


# The values where the pointer rests, in words.
func words_at(direction: Vector3) -> String:
	if view != NOW:
		return main.sim.forecast_words(direction, _shown_view(), _period_now(), difference and _held)
	var near := {}
	var best := 1.0
	for storm: Dictionary in _storms:
		var far: float = (storm["at"] as Vector3).angle_to(direction) * main.state.get("params", {}).get("radius_km", 6371.0)
		var share: float = far / maxf(storm["radius_km"], 1.0)
		if share < best:
			best = share
			near = storm
	var sky: Dictionary = main.weather_view.at(direction)
	var rain: float = sky.get("rain_mm_h", 0.0)
	var weather := "No storm over this place."
	if not near.is_empty():
		weather = "%s, wind up to %d m/s (%d km/h), heading %s." % [storm_name(near["kind"], near["wind_ms"]), roundi(near["wind_ms"]),
			roundi(near["wind_ms"] * 3.6), compass(near["at"], near["heading"])]
	if rain >= 0.5:
		weather += " Raining here, %.0f mm an hour." % rain
	return weather


func _follow_pointer() -> void:
	var now := Time.get_ticks_msec()
	if now - _words_ms < 120:
		return
	_words_ms = now
	var mouse := _mouse
	var over_ui := get_viewport().gui_get_hovered_control() != null
	var direction: Vector3 = Vector3.ZERO if mouse == Vector2.INF or over_ui or not main.ui.visible else main.pick(mouse)
	if direction == Vector3.ZERO:
		_pointer.visible = false
		return
	var words := words_at(direction.normalized())
	if words == "":
		_pointer.visible = false
		return
	if _pointer_words.text != words:
		_pointer_words.text = words
		_pointer.reset_size()
	_pointer.visible = true
	var at := mouse + Vector2(18, 20)
	var right: float = size.x - main.ui.shell.covered() - 8.0   # not under the workspace
	if at.x + _pointer.size.x > right:
		at.x = mouse.x - _pointer.size.x - 14.0
	if at.y + _pointer.size.y > size.y - 8.0:
		at.y = mouse.y - _pointer.size.y - 14.0
	_pointer.position = at


# --- The panel ------------------------------------------------------------------------------

func _small_button(text: String, callback: Callable) -> Button:
	var b := ShellTheme.button(text, callback)
	b.focus_mode = Control.FOCUS_NONE
	b.toggle_mode = false
	ShellTheme.set_font_size(b, ShellTheme.SMALL - 1)
	return b


func _build_panel() -> void:
	_panel = PanelContainer.new()
	_panel.name = "WeatherPreviewPanel"
	_panel.mouse_filter = Control.MOUSE_FILTER_STOP
	_panel.visible = false
	add_child(_panel)
	# On a short window the panel stops above the small map and its own rows scroll.
	_scroll = ScrollContainer.new()
	_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_panel.add_child(_scroll)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 6)
	box.custom_minimum_size.x = 340.0 * ShellTheme.text_scale
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_scroll.add_child(box)
	_box_column = box

	var head := HBoxContainer.new()
	box.add_child(head)
	var title := ShellTheme.label("Climate and weather", ShellTheme.SMALL + 2, ShellTheme.TEXT, ShellTheme.heading_font(), false)
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(title)
	head.add_child(_small_button("Close", func(): set_on(false)))

	var tabs := HFlowContainer.new()
	box.add_child(tabs)
	for t: Array in TABS:
		var b := _small_button(t[0], func(): show_view(storm_view if t[1] == CYCLONES else t[1]))
		b.toggle_mode = true
		b.set_meta("view", t[1])
		tabs.add_child(b)
		_tabs.append(b)
	_storm_row = HBoxContainer.new()
	box.add_child(_storm_row)
	for t: Array in STORMS:
		var b := _small_button(t[0], func(): show_view(t[1]))
		b.toggle_mode = true
		b.set_meta("view", t[1])
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		_storm_row.add_child(b)
		_storm_tabs.append(b)

	_season_row = HBoxContainer.new()
	box.add_child(_season_row)
	_season_row.add_child(ShellTheme.label("When", ShellTheme.SMALL - 1, ShellTheme.MUTED, null, false))
	_season_pick = OptionButton.new()
	_season_pick.focus_mode = Control.FOCUS_NONE
	_season_pick.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	ShellTheme.set_font_size(_season_pick, ShellTheme.SMALL - 1)
	for i in 6:
		_season_pick.add_item("")
	_season_pick.item_selected.connect(func(i: int):
		period = THIS_SEASON if i == 0 else (YEAR if i == 1 else i - 2)
		_season_ms = -100000)
	_season_row.add_child(_season_pick)

	_meaning = ShellTheme.label("", ShellTheme.SMALL - 1, ShellTheme.ACCENT)
	box.add_child(_meaning)
	_legend = LegendBar.new()
	box.add_child(_legend)
	_legend_ends = ShellTheme.label("", ShellTheme.SMALL - 3, ShellTheme.MUTED)
	box.add_child(_legend_ends)
	_marks_words = ShellTheme.label("", ShellTheme.SMALL - 2, ShellTheme.MUTED)
	box.add_child(_marks_words)
	_empty = ShellTheme.label("", ShellTheme.SMALL - 1, ShellTheme.TEXT)
	box.add_child(_empty)

	box.add_child(HSeparator.new())
	var compare := HFlowContainer.new()
	box.add_child(compare)
	_hold = _small_button("", func(): hold(not _held))
	compare.add_child(_hold)
	_diff = _small_button("Show the difference", func(): set_difference(not difference))
	_diff.toggle_mode = true
	compare.add_child(_diff)
	_settling = ShellTheme.label("", ShellTheme.SMALL - 2, ShellTheme.ACCENT)
	box.add_child(_settling)
	_notes = VBoxContainer.new()
	_notes.add_theme_constant_override("separation", 4)
	box.add_child(_notes)

	_pointer = PanelContainer.new()
	_pointer.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_pointer.visible = false
	add_child(_pointer)
	_pointer_words = ShellTheme.label("", ShellTheme.SMALL - 1, ShellTheme.TEXT)
	_pointer_words.custom_minimum_size.x = 300.0 * ShellTheme.text_scale
	_pointer_words.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_pointer.add_child(_pointer_words)


func _ticks(v: int, changed: bool) -> Array:
	var low: float = _layer.get("low", 0.0)
	var high: float = _layer.get("high", 1.0)
	var root: bool = _layer.get("root", false)
	var out: Array = []
	var values: Array = []
	if changed:
		values = [low, low * 0.5, 0.0, high * 0.5, high]
	elif v == CYCLONES:
		values = [0.05, 0.2, 0.5, 1.0]
	elif v == RAIN:
		values = [0.0, high / 12.0, high / 3.0, high * 2.0 / 3.0, high]
	elif v == TEMPERATURE:
		values = [-30.0, -10.0, 10.0, 25.0, 35.0]
	elif v == SEA:
		values = [0.0, 10.0, 20.0, 26.5, 32.0]
	else:
		values = [low, low + (high - low) * 0.25, low + (high - low) * 0.5, low + (high - low) * 0.75, high]
	for value: float in values:
		var x := clampf((value - low) / (high - low), 0.0, 1.0)
		if root:
			x = sqrt(x)
		var words := ""
		if v == CYCLONES:
			if changed:
				words = "%+d%%" % roundi(value * 100.0) if value != 0.0 else "0"
			else:
				words = "every year" if value >= 1.0 else "1 in %d" % roundi(1.0 / value)
		elif changed:
			words = "0" if value == 0.0 else "%+d" % roundi(value)
		else:
			words = Part2Hud.num(roundf(value)) if v != SEA or value != 26.5 else "26.5"
		out.append([x, words])
	return out


static func unit_of(v: int, changed: bool, when: String) -> String:
	match v:
		WINDS:
			return "Wind speed, m/s"
		TEMPERATURE, SEA:
			return "Change, °C" if changed else "Degrees Celsius"
		RAIN:
			return "%s, mm %s" % ["Change in rain" if changed else "Rain", when]
		CYCLONES:
			return "Change in the chance" if changed else "Chance %s that cyclone gales reach a place" % when
		FRONTS:
			return "Change in days %s under a front" % when if changed else "Days %s under a front's cloud" % when
		THUNDER:
			return "Change in days %s with thunderstorms" % when if changed else "Days %s with organized thunderstorms" % when
	return ""


func _sync_panel() -> void:
	for b: Button in _tabs:
		b.set_pressed_no_signal(b.get_meta("view") == (CYCLONES if view == FRONTS or view == THUNDER else view))
	_storm_row.visible = view == CYCLONES or view == FRONTS or view == THUNDER
	for b: Button in _storm_tabs:
		b.set_pressed_no_signal(b.get_meta("view") == storm_view)
	_season_row.visible = view != NOW
	var names: PackedStringArray = _layer.get("season_names", PackedStringArray())
	if names.size() == 5:
		var words := PackedStringArray(["This season (%s)" % names[_season], "The whole year", names[0], names[1], names[2], names[3]])
		for i in 6:
			if _season_pick.get_item_text(i) != words[i]:
				_season_pick.set_item_text(i, words[i])
		var at := 0 if period == THIS_SEASON else (1 if period == YEAR else period + 2)
		if _season_pick.selected != at:
			_season_pick.select(at)

	var v := _shown_view()
	var ready: bool = view != NOW and not _layer.is_empty() and _layer_asked.size() > 2 and _layer_asked[2] == v
	var changed: bool = ready and _layer.get("difference", false)
	var live: bool = main.weather_view.frame.get("live", true)
	var meaning := ""
	if view == NOW:
		meaning = "Happening now" if live else "Time runs fast: storms typical of this season"
		meaning += ". Solid: where a storm has been. Cone: where one like it may go."
	elif changed:
		meaning = "What changed, against the climate held"
	elif v == CYCLONES:
		meaning = "How likely, in a normal year of this climate"
	else:
		meaning = "Normal for this climate, not the weather today"
	if not ready and view != NOW:
		meaning = "Working out the climate…"
	if _meaning.text != meaning:
		_meaning.text = meaning

	_legend.visible = ready
	_legend_ends.visible = ready
	if ready:
		var when := "a year" if _layer["period"] == YEAR else "in the season"
		var unit := unit_of(v, changed, when)
		if changed:
			unit += "  (%s)" % ("orange less, blue more" if v == RAIN else "blue less, orange more")
		if _legend_ends.text != unit:
			_legend_ends.text = unit
		var ramp := _ramp_of(v, changed)
		var ticks := _ticks(v, changed)
		if _legend.ramp != ramp or _legend.ticks != ticks:
			_legend.set_scale_of(ramp, ticks, not changed and (v == CYCLONES or v == FRONTS or v == THUNDER or v == WINDS))
	var marks := ""
	if ready and not changed and v == RAIN:
		marks = "Stripes: dry land behind high ground (a rain shadow). Lines: the way the wind carries the moisture."
	elif ready and not changed and v == CYCLONES:
		marks = "Stripes: exposed coasts. Dots: where cyclones are born."
	elif ready and v == WINDS and not changed:
		marks = "Lines run with the wind, faster where it is stronger."
	_marks_words.visible = marks != ""
	_marks_words.text = marks
	var empty := ""
	if ready and _layer.get("empty", false) and not changed:
		empty = "None counted on this planet for %s." % ["cyclones", "fronts", "thunderstorms"][v - CYCLONES]
	if ready and v == CYCLONES:
		var why: String = _layer.get("why_none", "")
		if why != "":
			empty = why
		elif not changed:
			empty += " Cyclones a year: %d." % roundi(_layer.get("cyclones_year", 0.0))
	_empty.visible = empty != ""
	_empty.text = empty.strip_edges()

	_hold.text = "Let go of the held climate" if _held else "Hold this climate to compare"
	_hold.disabled = _layer.is_empty()
	_diff.visible = _held and view != NOW
	_diff.set_pressed_no_signal(difference)
	_sync_notes()


# The notes speak only when the climate has stopped moving, and keep what they said until it has again.
func _sync_notes() -> void:
	var steady: bool = Time.get_ticks_msec() - _key_ms >= STEADY_MS and not main.state.get("busy", false)
	var settling := ""
	if _held and not steady:
		settling = "The climate is still settling…"
	elif _held and main.state.get("paused", false):
		settling = "Temperatures and rain settle further as time runs." if not _notes_shown.is_empty() else "No telling change yet. The climate settles as time runs."
	elif _held and _notes_shown.is_empty():
		settling = "No telling change."
	elif not _held:
		settling = "Change the planet to see what follows."
	_settling.visible = settling != ""
	_settling.text = settling
	var fresh: PackedStringArray = _layer.get("notes", PackedStringArray()) if _held else PackedStringArray()
	if (steady or not _held) and fresh != _notes_shown:
		_notes_shown = fresh
		for c in _notes.get_children():
			c.queue_free()
		for note: String in _notes_shown:
			var l := ShellTheme.label(note, ShellTheme.SMALL - 1, ShellTheme.TEXT)
			l.custom_minimum_size.x = 330.0 * ShellTheme.text_scale
			_notes.add_child(l)
	_notes.modulate.a = 1.0 if steady else 0.55
	_place_panel()


# At the left edge, under the top bar and above the small map; beside the list of layers when that is open.
func _place_panel() -> void:
	var top := GameShell.BAR + 12.0
	var foot := 12.0
	if main.ui.continent_map.visible:
		foot = -main.ui.continent_map.offset_top + 8.0
	var frame := _panel.get_theme_stylebox("panel").get_minimum_size().y
	var room := maxf(120.0, size.y - top - foot - frame)
	var need := _box_column.get_combined_minimum_size().y
	_scroll.custom_minimum_size = Vector2(_box_column.custom_minimum_size.x + (12.0 if need > room else 0.0), minf(need, room))
	_panel.reset_size()
	var layers: Control = main.ui.layers
	_panel.position = Vector2(12.0 + (layers.size.x + 8.0 if layers.visible else 0.0), top)


# Where the panel ends, for the news to know whether there is room under it.
func foot_of_panel() -> float:
	return _panel.position.y + _panel.size.y if on and _panel.visible else 0.0
