# Sprint 11 (playtest): the map in the bottom-left corner, at continent scale. Part 2
# only (Part 1 keeps its planet-wide maps). It shows the land 3,000 km across
# around where the player is looking: sea and land by height, each people's
# land in its colour, the villages, and a ring where the view is. A click on
# it moves the view there (close up, within the known land; from orbit,
# anywhere). Drawn from the snapshot and the planet's heights; it follows the
# view, redrawn when the view has moved a sixth of the way across.
#
# Decision (recorded in the sprint report): land and peoples, not land only.
# At this scale the peoples' lands are the thing to find, and the tint is the
# same the map on the land uses; trade routes and weather stay on the land.
class_name ContinentMap
extends PanelContainer

const PX := 200                 # the map's pixels across
const SPAN_KM := 3000.0         # the land across it
const SEA := Color(0.16, 0.36, 0.52)

var main: Node
var _rect: TextureRect
var _overlay: Control
var _tex: ImageTexture
var _center := Vector3.ZERO     # what the map is centred on (unit vector)
var _key := ""
var _land_key := ""
var _ring := Vector2(-1.0, -1.0)  # where the view ring was last drawn
var _tint_ms := 0
var _task := -1
var _task_img: Image = null


func _exit_tree() -> void:
	if _task >= 0:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1


func setup(main_node: Node) -> void:
	main = main_node
	name = "ContinentMap"
	set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	offset_left = 12
	offset_top = -PX - 28
	offset_right = PX + 28
	offset_bottom = -12
	mouse_filter = Control.MOUSE_FILTER_STOP
	GildedOrnament.decorate(self, "panel")
	tooltip_text = "The land around the view, 3,000 km across: each people's land in its colour, the villages, and where you are looking. Click to look there."
	_rect = TextureRect.new()
	_rect.custom_minimum_size = Vector2(PX, PX)
	_rect.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_rect.stretch_mode = TextureRect.STRETCH_SCALE
	add_child(_rect)
	_overlay = Control.new()
	_overlay.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_overlay.draw.connect(_draw_overlay)
	_rect.add_child(_overlay)
	_overlay.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	gui_input.connect(_on_input)
	visible = false


# Where the player is looking: the close-up view's target, or the place under the middle of the screen.
func view_point() -> Vector3:
	if main.region_view.close:
		return main.rig.target
	var at: Vector3 = main.pick(get_viewport().get_visible_rect().size * 0.5)
	return at.normalized() if at != Vector3.ZERO else Vector3.ZERO


func _angle() -> float:
	return SPAN_KM * 0.5 / float(main.state.get("params", {}).get("radius_km", 6371.0))


# Map position (0..PX) to a direction, and back (azimuthal equidistant around the centre).
func to_dir(p: Vector2) -> Vector3:
	var f: Array = RegionView.frame_at(_center)
	var x := (p.x / PX * 2.0 - 1.0) * _angle()
	var y := (1.0 - p.y / PX * 2.0) * _angle()
	var r := sqrt(x * x + y * y)
	if r < 1e-9:
		return _center
	var toward: Vector3 = ((f[2] as Vector3) * x + (f[1] as Vector3) * y) / r
	return (_center * cos(r) + toward * sin(r)).normalized()


func to_map(d: Vector3) -> Vector2:
	var f: Array = RegionView.frame_at(_center)
	var dn := d.normalized()
	var r := _center.angle_to(dn)
	var t := dn - _center * _center.dot(dn)
	if t.length() < 1e-9:
		return Vector2(PX, PX) * 0.5
	t = t.normalized()
	var x := r * t.dot(f[2])
	var y := r * t.dot(f[1])
	return Vector2((x / _angle() + 1.0) * 0.5 * PX, (1.0 - y / _angle()) * 0.5 * PX)


func _process(_delta: float) -> void:
	var t0 := Time.get_ticks_usec()
	_step()
	main._prof("map_frame", t0)


func _step() -> void:
	var on: bool = main.state.get("locked", false) and not (main.journey and main.journey.playing) and main.ui.visible and not main.flat_map_active()
	visible = on
	if not on:
		return
	var at := view_point()
	if at == Vector3.ZERO:
		return
	if _center == Vector3.ZERO or _center.angle_to(at) > _angle() / 3.0:
		_center = at
		_key = ""
	_rebuild()
	var ring := to_map(at).round()
	if ring != _ring:
		_ring = ring
		_overlay.queue_redraw()


func _rebuild() -> void:
	if _task >= 0:
		if not WorkerThreadPool.is_task_completed(_task):
			return
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
		var img := _task_img
		_task_img = null
		if img != null:
			if _tex == null or _tex.get_width() != img.get_width():
				_tex = ImageTexture.create_from_image(img)
				_rect.texture = _tex
			else:
				_tex.update(img)
	var so: Dictionary = main.state.get("society", {})
	# The picture: when the map is centred elsewhere or the ground reshaped at once (the view
	# moved), when the peoples' lands change at most every three seconds; drawn by the binding.
	var key := "%d|%s|%d" % [int(main.state.get("planet_serial", 0)), str(_center), int(so.get("land_serial", 0))]
	var people_key := "%d|%d" % [int(so.get("land_use_key", 0)), int(so.get("group_count", 0))]
	var moved := key != _key
	if not moved and (people_key == _land_key or Time.get_ticks_msec() - _tint_ms < 3000):
		return
	if moved and Time.get_ticks_msec() - _tint_ms < 500:
		return  # at most twice a second while the view moves
	_key = key
	_land_key = people_key
	_tint_ms = Time.get_ticks_msec()
	var colours := PackedColorArray()
	for i in SocietyView.PEOPLE_COLOURS.size():
		colours.append(SocietyView.people_colour(i))
	var radius_km: float = float(main.state.get("params", {}).get("radius_km", 6371.0))
	var sim_ref: RefCounted = main.sim
	var center_copy := _center
	var half_span_km := _angle() * radius_km
	_task_img = null
	_task = WorkerThreadPool.add_task(func():
		_task_img = sim_ref.continent_map_image_with_villages(center_copy, half_span_km, PX, colours, 0.45),
		false, "continent map")


func _draw_overlay() -> void:
	var s := _overlay.size.x / float(PX)
	var at := view_point()
	if at != Vector3.ZERO and _center != Vector3.ZERO:
		var p := to_map(at) * s
		_overlay.draw_arc(p, 7.5, 0.0, TAU, 28, Color(UiTheme.GOLD_BRIGHT, 0.92), 1.6, true)
		_overlay.draw_arc(p, 4.5, 0.0, TAU, 20, Color(UiTheme.ACCENT, 0.55), 1.0, true)
		for dir in [Vector2.UP, Vector2.DOWN, Vector2.LEFT, Vector2.RIGHT]:
			_overlay.draw_line(p + dir * 7.5, p + dir * 10.5, Color(UiTheme.GOLD_BRIGHT, 0.85), 1.1, true)
	# North is up on this map: serif N in burnished gold.
	var font := ShellTheme.heading_font()
	_overlay.draw_string(font, Vector2(_overlay.size.x * 0.5 - 4.0, 14.0), "N", HORIZONTAL_ALIGNMENT_LEFT, -1, 12, UiTheme.GOLD_BRIGHT)


func _on_input(event: InputEvent) -> void:
	if not (event is InputEventMouseButton) or not event.pressed or event.button_index != MOUSE_BUTTON_LEFT:
		return
	var p: Vector2 = (event as InputEventMouseButton).position - _rect.position
	p *= float(PX) / maxf(_rect.size.x, 1.0)
	look_at_map(p)
	accept_event()


# Moves the view to the place at a map position.
func look_at_map(p: Vector2) -> void:
	var d := to_dir(p)
	if main.region_view.close or (main.locked() and main.sim.knows_place(d)):
		main.travel.over(d)
	else:
		main.rig.focus_on(d, main.rig.target_distance, 0.8)
