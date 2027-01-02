# Sprint 11 (playtest): north, south, east and west on the screen. A small
# dial in the top-right corner that turns with the view: its N points the way
# north runs across the land at the middle of the screen (the planet's spin
# axis is north), close up or from orbit. Over open space it fades out.
class_name Compass
extends Control

const SIZE := 64.0
var main: Node
var _north := Vector2(0.0, -1.0)   # on screen, from the middle of the view
var _east := Vector2(1.0, 0.0)
var _shown := 0.0
var _drawn := Vector3.INF
var _last_eye := Vector3.INF
var _last_target := Vector3.INF
var _last_vp := Vector2.ZERO
var _has_dir := false


func setup(main_node: Node) -> void:
	main = main_node
	name = "Compass"
	mouse_filter = Control.MOUSE_FILTER_PASS
	tooltip_text = "Compass: N points north across the land at the middle of the view"
	set_anchors_preset(Control.PRESET_TOP_RIGHT)
	custom_minimum_size = Vector2(SIZE, SIZE)
	size = Vector2(SIZE, SIZE)
	offset_left = -SIZE - 16.0
	offset_right = -16.0
	offset_top = 60.0
	offset_bottom = 60.0 + SIZE


# The screen directions of north and east at the place under the middle of the view.
func directions() -> Array:
	if main == null:
		return []
	if main.flat_map_active():
		return [Vector2(0.0, -1.0), Vector2(1.0, 0.0)]
	var cam: Camera3D = get_viewport().get_camera_3d()
	if cam == null:
		return []
	var mid := get_viewport().get_visible_rect().size * 0.5
	var at: Vector3 = main.pick(mid)
	if at == Vector3.ZERO:
		return []
	var f: Array = RegionView.frame_at(at)
	var p := at
	var eps := 0.002 * at.length()
	var rig: CameraRig = main.rig
	if rig.behind(p):
		return []
	var s0 := rig.screen_point(p)
	var n := rig.screen_point(p + (f[1] as Vector3) * eps) - s0
	var e := rig.screen_point(p + (f[2] as Vector3) * eps) - s0
	if n.length() < 1e-3 or e.length() < 1e-3:
		return []
	return [n.normalized(), e.normalized()]


func _process(_delta: float) -> void:
	var t0 := Time.get_ticks_usec()
	var rig: CameraRig = main.rig if main != null else null
	var eye := rig.eye() if rig != null else Vector3.ZERO
	var tgt: Vector3 = main.view_target_dir() if main != null else Vector3.ZERO
	var vp := get_viewport().get_visible_rect().size
	if eye != _last_eye or tgt != _last_target or vp != _last_vp:
		_last_eye = eye
		_last_target = tgt
		_last_vp = vp
		var d := directions()
		_has_dir = not d.is_empty()
		if _has_dir:
			_north = d[0]
			_east = d[1]
	var want := 1.0 if _has_dir else 0.0
	var shown := move_toward(_shown, want, 0.1)
	var key := Vector3(snappedf(_north.angle(), 0.01), snappedf(_east.angle(), 0.01), shown)
	if key != _drawn:
		_drawn = key
		queue_redraw()
	_shown = shown
	main._prof("compass_frame", t0)


func _draw() -> void:
	if _shown <= 0.01:
		return
	var c := size * 0.5
	var r := SIZE * 0.5 - 2.0
	var a := _shown
	# Smoked obsidian dial with double concentric burnished-gold astrolabe bezels.
	draw_circle(c, r, Color(0.052, 0.041, 0.033, 0.84 * a))
	draw_arc(c, r, 0.0, TAU, 56, Color(UiTheme.ACCENT, 0.72 * a), 1.6, true)
	draw_arc(c, r - 3.0, 0.0, TAU, 48, Color(UiTheme.GOLD_BRIGHT, 0.28 * a), 1.0, true)
	# Subtle celestial degree ticks around the inner bezel.
	for i in 12:
		var ang := TAU * float(i) / 12.0
		var dir := Vector2(cos(ang), sin(ang))
		var inner_r := r - (5.8 if i % 3 == 0 else 4.5)
		draw_line(c + dir * inner_r, c + dir * (r - 2.6), Color(UiTheme.ACCENT, (0.48 if i % 3 == 0 else 0.25) * a), 1.0, true)
	# Faceted gilded needle: burnished crimson-gold north spear, antique bronze-ivory south tail.
	var tip := c + _north * (r - 13.5)
	var tail := c - _north * (r - 13.5)
	var side := Vector2(-_north.y, _north.x) * 4.2
	draw_colored_polygon(PackedVector2Array([tip, c + side, c]), Color(0.95, 0.44, 0.28, a))
	draw_colored_polygon(PackedVector2Array([tip, c, c - side]), Color(0.76, 0.28, 0.18, a))
	draw_polyline(PackedVector2Array([tip, c + side, tail, c - side, tip]), Color(UiTheme.GOLD_BRIGHT, 0.42 * a), 0.9, true)
	draw_colored_polygon(PackedVector2Array([tail, c + side, c]), Color(0.90, 0.83, 0.68, 0.86 * a))
	draw_colored_polygon(PackedVector2Array([tail, c, c - side]), Color(0.62, 0.54, 0.40, 0.82 * a))
	# Central gilded orb pivot (echoing the emblem's planetary spheres).
	draw_circle(c, 3.0, Color(UiTheme.GOLD_DEEP, a), true, -1.0, true)
	draw_circle(c, 2.2, Color(UiTheme.GOLD_BRIGHT, a), true, -1.0, true)
	draw_circle(c + Vector2(-0.6, -0.6), 0.8, Color(1.0, 0.97, 0.86, a), true, -1.0, true)
	# Classical serif cardinal letters.
	var font := ShellTheme.heading_font()
	var fs := 12
	for item in [["N", _north, Color(1.0, 0.72, 0.42)], ["S", -_north, UiTheme.TEXT], ["E", _east, UiTheme.TEXT],
			["W", -_east, UiTheme.TEXT]]:
		var at: Vector2 = c + (item[1] as Vector2) * (r - 8.0)
		var text: String = item[0]
		var w := font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
		draw_string(font, at + Vector2(-w * 0.5, fs * 0.36), text, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, Color(item[2], a))
