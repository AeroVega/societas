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
const SEA_DEEP := Color(0.10, 0.24, 0.40)

var main: Node
var _rect: TextureRect
var _overlay: Control
var _tex: ImageTexture
var _center := Vector3.ZERO     # what the map is centred on (unit vector)
var _key := ""
var _land_key := ""
var _villages: Array = []        # [[map position, colour]]
var _cells := PackedInt32Array() # each pixel's district
var _base := PackedColorArray()  # each pixel's land or sea colour
var _tint_ms := 0


func setup(main_node: Node) -> void:
	main = main_node
	name = "ContinentMap"
	set_anchors_preset(Control.PRESET_BOTTOM_LEFT)
	offset_left = 12
	offset_top = -PX - 28
	offset_right = PX + 28
	offset_bottom = -12
	mouse_filter = Control.MOUSE_FILTER_STOP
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
	if main.region_view.active:
		return main.region_view.target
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
	var on: bool = main.state.get("locked", false) and not (main.film and main.film.playing) and main.ui.visible
	visible = on
	if not on:
		return
	var at := view_point()
	if at == Vector3.ZERO:
		_overlay.queue_redraw()
		return
	if _center == Vector3.ZERO or _center.angle_to(at) > _angle() / 3.0:
		_center = at
		_key = ""
	_rebuild()
	_overlay.queue_redraw()


func _rebuild() -> void:
	var so: Dictionary = main.state.get("society", {})
	var lu: Dictionary = so.get("land_use", {})
	# The land: sampled again only when the map is centred elsewhere or the ground is reshaped.
	var key := "%s|%d" % [str(_center), int(so.get("land_serial", 0))]
	if key != _key:
		_key = key
		_land_key = ""
		var dirs := PackedVector3Array()
		dirs.resize(PX * PX)
		for j in PX:
			for i in PX:
				dirs[j * PX + i] = to_dir(Vector2(i + 0.5, j + 0.5))
		var samples: Dictionary = main.sim.map_samples(dirs)
		_cells = samples.get("cells", PackedInt32Array())
		var height: PackedFloat32Array = samples.get("height_m", PackedFloat32Array())
		if _cells.size() != PX * PX:
			return
		_base = PackedColorArray()
		_base.resize(PX * PX)
		for k in PX * PX:
			var h := height[k]
			if h <= 0.0:
				_base[k] = SEA.lerp(SEA_DEEP, clampf(-h / 3000.0, 0.0, 1.0))
			else:
				_base[k] = Color(0.42, 0.56, 0.32).lerp(Color(0.62, 0.55, 0.40), clampf(h / 1500.0, 0.0, 1.0)).lerp(
					Color(0.92, 0.92, 0.9), clampf((h - 2500.0) / 2000.0, 0.0, 1.0))
	# The peoples' lands and the villages: at most every three seconds while they change.
	var people_key := "%d|%d" % [int(lu.get("key", 0)), (so.get("groups", []) as Array).size()]
	if people_key == _land_key or (_land_key != "" and Time.get_ticks_msec() - _tint_ms < 3000):
		return
	_land_key = people_key
	_tint_ms = Time.get_ticks_msec()
	if _cells.size() != PX * PX:
		return
	var owner := {}
	var lu_cells: PackedInt32Array = lu.get("cells", PackedInt32Array())
	var lu_people: PackedInt32Array = lu.get("people", PackedInt32Array())
	for k in mini(lu_cells.size(), lu_people.size()):
		owner[lu_cells[k]] = lu_people[k]
	var img := Image.create(PX, PX, false, Image.FORMAT_RGBA8)
	for k in PX * PX:
		var c: Color = _base[k]
		if owner.has(_cells[k]):
			c = c.lerp(SocietyView.people_colour(int(owner[_cells[k]])), 0.45)
		img.set_pixel(k % PX, k / PX, c)
	if _tex == null:
		_tex = ImageTexture.create_from_image(img)
		_rect.texture = _tex
	else:
		_tex.update(img)
	_villages.clear()
	for g in so.get("groups", []):
		var p := to_map(g["direction"])
		if Rect2(Vector2.ZERO, Vector2(PX, PX)).has_point(p):
			_villages.append([p, SocietyView.people_colour(int(g.get("people", 0)))])


func _draw_overlay() -> void:
	var s := _overlay.size.x / float(PX)
	for v in _villages:
		_overlay.draw_circle((v[0] as Vector2) * s, 1.8, Color(0.08, 0.06, 0.05))
		_overlay.draw_circle((v[0] as Vector2) * s, 1.2, (v[1] as Color).lightened(0.3))
	var at := view_point()
	if at != Vector3.ZERO and _center != Vector3.ZERO:
		var p := to_map(at) * s
		_overlay.draw_arc(p, 7.0, 0.0, TAU, 24, Color(1, 1, 1, 0.9), 1.6, true)
	# North is up on this map.
	var font := get_theme_default_font()
	_overlay.draw_string(font, Vector2(_overlay.size.x * 0.5 - 4.0, 13.0), "N", HORIZONTAL_ALIGNMENT_LEFT, -1, 11, Color(1, 0.6, 0.5))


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
	if main.region_view.active:
		main.region_view.look_at_place(d)
	else:
		main.rig.focus_on(d, main.rig.target_distance, 0.8)
