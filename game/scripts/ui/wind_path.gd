# Project the weather transfer along the globe. Both ends stay tied to the
# world while the player inspects a valley or orbits to the other side.
extends Control

const RAIN := Color("8ad9ff")
const DRY := Color("ffc07a")
const INK := Color("101b29")
var view: SocietyView
var _path := {}
var _anchors := PackedVector3Array()
var _exaggeration := -1.0
var _close := false


func setup(society: SocietyView) -> void:
	view = society
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	hide()


func show_path(data: Dictionary) -> void:
	visible = not data.is_empty()
	if not visible:
		return
	var near: bool = view.main.region_view.close
	var scale_now := view._exaggeration()
	if data != _path or near != _close or not is_equal_approx(_exaggeration, scale_now):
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
	queue_redraw()


func _draw() -> void:
	var camera := get_viewport().get_camera_3d()
	if camera == null or _anchors.size() < 17:
		return
	var points := PackedVector2Array()
	for at in _anchors:
		points.append(view._screen_point(camera, at))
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
