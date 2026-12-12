# Wire the current homes to their parent branches. Cache terrain samples,
# reproject as the camera moves. Labels are clickable above the land.
extends Control

const Art := preload("res://scripts/ui/flame_art.gd")
const SUN := Color("ffd082")
const INK := Color("121522")
var view: SocietyView
var _sites := []
var _gift := {}
var _terrain := []
var _anchors := PackedVector3Array()
var _hits := {}
var _labels := []


func setup(society: SocietyView) -> void:
	view = society
	mouse_filter = Control.MOUSE_FILTER_STOP
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	hide()


func show_line(sites: Array, gift: Dictionary) -> void:
	visible = not sites.is_empty() or not gift.is_empty()
	if not visible:
		_sites = []
		_gift = {}
		_hits.clear()
		return
	var known := view._known()
	var near: bool = view.main.region_view.active
	var scale_now := view._exaggeration()
	var terrain := [near, scale_now, known[0], known[1]]
	if _sites != sites or _gift != gift or _terrain != terrain:
		_gift = gift
		_sites = sites
		_terrain = terrain
		var points: PackedVector3Array = gift.get("path", PackedVector3Array())
		for p in sites:
			points.append(p.direction)
		_anchors = view.main.sim.surface_points(known[0], known[1], points, scale_now, near)
	queue_redraw()


func _has_point(point: Vector2) -> bool:
	for r in _hits.values():
		if r.has_point(point):
			return true
	return false


func _gui_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
		for id in _hits:
			if _hits[id].has_point(event.position):
				view.main.ui.part2.select_branch(id)
				accept_event()
				return


func reserve_fire(camera: Camera3D, taken: Array[Rect2]) -> void:
	if not is_visible_in_tree() or _anchors.size() != _sites.size():
		return
	for i in _sites.size():
		if _sites[i].lit:
			var at := view._screen_point(camera, _anchors[i])
			taken.append(Rect2(at - Vector2(24, 61), Vector2(48, 76)))
			return


func _draw() -> void:
	_hits.clear()
	_labels.clear()
	var notice: Label = view.main.ui._flash
	if notice.is_visible_in_tree():
		_labels.append(notice.get_global_rect())
	var camera := get_viewport().get_camera_3d()
	if camera and not _gift.is_empty():
		_draw_journey(camera)
		return
	if not camera or _anchors.size() != _sites.size():
		return
	var t := 0.0 if UiMotion.reduced() else Time.get_ticks_msec() / 1000.0
	var points := {}
	for i in _sites.size():
		points[_sites[i].id] = view._screen_point(camera, _anchors[i])
	for p in _sites:
		if not points.has(p.parent):
			continue
		var a: Vector2 = points[p.parent]
		var b: Vector2 = points[p.id]
		if a.x < -1e8 or b.x < -1e8 or a.distance_to(b) > size.x:
			continue
		var arc := PackedVector2Array()
		var curve := a.direction_to(b).orthogonal() * minf(104, a.distance_to(b) * 0.22)
		for j in 25:
			var k := j / 24.0
			arc.append(a.lerp(b, k) + curve * sin(PI * k))
		if p.get("future", false):
			for j in range(0, 24, 2):
				draw_line(arc[j], arc[j + 1], INK, 6, true)
				draw_line(arc[j], arc[j + 1], Color("91fff6"), 3, true)
			continue
		draw_polyline(arc, Color(INK, 0.75), 6, true)
		draw_polyline(arc, Color(SUN, 1.0 if p.chosen else 0.8), 2.8, true)
		for j in [6, 12, 18]:
			draw_circle(arc[j], 2.6, SUN)
	# Give the selected home and bearer priority when a valley gets crowded.
	for priority in [2, 1, 0]:
		for p in _sites:
			if priority != (2 if p.chosen else 1 if p.lit else 0):
				continue
			var at: Vector2 = points[p.id]
			if not Rect2(Vector2.ZERO, size).has_point(at):
				continue
			var tint := SUN if p.lit or (p.chosen and p.get("teaching", false)) else Color("ff9377") if p.risk else UiTheme.TEXT
			if p.get("future", false):
				tint = Color("91fff6")
				draw_circle(at, 16, Color(INK, 0.8), true, -1, true)
				draw_arc(at, 16, 0, TAU, 36, tint, 2.0, true)
				draw_polyline(PackedVector2Array([at + Vector2(-10, 6), at + Vector2(0, -8), at + Vector2(10, 6), at + Vector2(-10, 6)]), tint, 2, true)
				_label(p, at, tint)
				continue
			var ring := 14.0 if p.chosen else 9.0
			draw_circle(at, ring, Color(INK, 0.8), true, -1, true)
			draw_arc(at, ring, 0, TAU, 36, tint, 2, true)
			if p.lit:
				Art.paint_flame(self, at, 1.35, t)
			else:
				draw_circle(at, 4, tint)
			_label(p, at, tint)


func _draw_journey(camera: Camera3D) -> void:
	if _anchors.is_empty():
		return
	var points := PackedVector2Array()
	for at in _anchors:
		points.append(view._screen_point(camera, at))
	var col := Color("98ffdf")
	var phase := 0.5 if UiMotion.reduced() else fmod(Time.get_ticks_msec() / 3800.0, 1.0)
	for i in range(1, points.size()):
		var a := points[i - 1]
		var b := points[i]
		if a.x < -1e8 or b.x < -1e8 or a.distance_to(b) > size.x:
			continue
		draw_line(a, b, Color(INK, 0.8), 7, true)
		draw_line(a, b, col, 2.5, true)
		var dir := a.direction_to(b)
		var middle := a.lerp(b, 0.5)
		if a.distance_to(b) > 60:
			for sign in [-1, 1]:
				draw_line(middle - dir.rotated(0.55 * sign) * 12, middle, col, 3, true)
		var local := phase * (points.size() - 1) - (i - 1)
		if local >= 0.0 and local < 1.0:
			var cargo := a.lerp(b, local)
			draw_circle(cargo, 10, INK, true, -1, true)
			draw_circle(cargo, 6, SUN, true, -1, true)
	for i in 2:
		var at := points[0 if i == 0 else -1]
		if not Rect2(Vector2.ZERO, size).has_point(at):
			continue
		var tint := SUN if i == 0 else col
		draw_circle(at, 12, INK, true, -1, true)
		draw_arc(at, 12, 0, TAU, 36, tint, 2, true)
		var place := String(_gift.sender if i == 0 else _gift.receiver).rsplit(" of ", true, 1)[-1]
		var text := "%.1f sent" % _gift.sent if i == 0 else "%.1f arrived" % _gift.arrived
		_label({"name": EonFilm._sentence(place) + "   ·   " + text, "lost": false,
			"risk": false, "chosen": true, "future": true}, at, tint)


func _label(p: Dictionary, pos: Vector2, tint: Color) -> void:
	var font := get_theme_default_font()
	var title: String = p.name + ("   ·   Gone" if p.lost else "   ·   Low food" if p.risk else "")
	var w := font.get_string_size(title, HORIZONTAL_ALIGNMENT_LEFT, -1, 15).x + 22
	for y in [42, -75, 79, -112]:
		var box := Rect2(pos + Vector2(-w * 0.5, y - 14), Vector2(w, 28))
		if not Rect2(Vector2.ZERO, size).encloses(box):
			continue
		if _labels.any(func(rect): return box.grow(3).intersects(rect)):
			continue
		_labels.append(box)
		if not p.get("future", false):
			_hits[p.id] = box
		draw_line(pos + Vector2(0, signi(y) * 15), box.get_center(), Color(tint, 0.76), 1.5)
		draw_rect(box, Color(INK, 0.94))
		draw_rect(box, tint, false, 2 if p.chosen else 1)
		draw_string(font, box.position + Vector2(11, 19), title, HORIZONTAL_ALIGNMENT_LEFT, -1, 15, tint)
		break
