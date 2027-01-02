# Genuine 2D flat thematic cartography view (Equal Earth projection).
# Lives on a dedicated CanvasLayer behind Labels and UI, reuses every Globe
# data texture and shader uniform via Globe.add_surface_material(), and builds
# its 1024x512 cell-lookup texture lazily on WorkerThreadPool only when 2D map
# mode is entered (zero cost when staying in 3D True Colour or 3D Globe).
class_name FlatMapView
extends CanvasLayer

const LOOKUP_SIZE := Vector2i(1024, 512)
const FOLLOW_RATE := 12.0
const ZOOM_STEP := 1.26

var main: Node
var active := false
var center_lon := 0.0
var view_y := 0.0
var zoom_scale := 1.0
var ppm := 200.0
var map_origin_px := Vector2(640.0, 388.0)

var _lon_goal := 0.0
var _y_goal := 0.0
var _scale_goal := 1.0
var _rect: ColorRect
var _material: ShaderMaterial
var overlay: FlatMapOverlay

var _lookup_cells: ImageTexture
var _lookup_weights: ImageTexture
var _lookup_gen := -1
var _lookup_task := -1
var _lookup_box: Array = []
var _lookup_req_gen := -1
var _last_limit_flash_ms := -10000


func setup(main_node: Node) -> void:
	main = main_node
	name = "FlatMapLayer"
	layer = -2  # behind SocietyView's Labels (0) and UI (1), above 3D viewport
	visible = false

	_material = ShaderMaterial.new()
	_material.shader = load("res://assets/shaders/flat_map.gdshader")
	_material.set_shader_parameter("lookup_size", Vector2(LOOKUP_SIZE))
	_material.set_shader_parameter("lookup_ready", 0.0)
	_material.set_shader_parameter("graticule_on", 1.0)

	_rect = ColorRect.new()
	_rect.name = "FlatMapCanvas"
	_rect.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	_rect.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_rect.material = _material
	add_child(_rect)

	overlay = FlatMapOverlay.new()
	add_child(overlay)
	overlay.setup(main, self)

	# Register with Globe so all data textures, palettes, ramps, relief_chart,
	# society/plate/knowledge/hardship/forecast maps and uniforms stay in lockstep.
	if main.globe != null:
		main.globe.add_surface_material(_material)


func _exit_tree() -> void:
	_join_lookup(true)


func forget() -> void:
	_join_lookup(true)
	_lookup_gen = -1
	_lookup_req_gen = -1
	if _material != null:
		_material.set_shader_parameter("lookup_ready", 0.0)
	if overlay != null:
		overlay.clear_cache()


func max_scale() -> float:
	if main == null or main.rig == null:
		return 25.0
	return maxf(2.0, MapProjection.dist_to_scale(main.rig.thematic_min_dist))


func set_active(on: bool, sync_pose := true) -> void:
	if on == active:
		return
	if on:
		if sync_pose:
			sync_from_rig()
		active = true
		visible = true
		_ensure_lookup()
		_update_layout()
		_push_uniforms()
		if overlay != null:
			overlay.queue_redraw()
	else:
		if sync_pose:
			sync_to_rig()
		active = false
		visible = false


# Captures the 3D globe camera's current focal (lat, lon) and geographic scale.
func sync_from_rig() -> void:
	if main == null or main.rig == null:
		return
	var rig: CameraRig = main.rig
	var dir := rig.destination().normalized()
	var ll := MapProjection.dir_to_lat_lon(dir)
	center_lon = MapProjection.wrap_lon(ll.y)
	_lon_goal = center_lon
	var d := maxf(rig.destination_dist(), rig.thematic_min_dist)
	zoom_scale = clampf(MapProjection.dist_to_scale(d), 1.0, max_scale())
	_scale_goal = zoom_scale
	# At whole-planet fit, keep the oval vertically centred; zoomed in, centre on focal lat.
	var target_y := MapProjection.lat_to_y(ll.x)
	view_y = target_y * _y_pan_weight(zoom_scale)
	_y_goal = view_y


# Pushes the 2D flat map's focal (lat, lon) and geographic scale back to CameraRig.
func sync_to_rig() -> void:
	if main == null or main.rig == null:
		return
	var rig: CameraRig = main.rig
	var lat := MapProjection.y_to_lat(_y_goal)
	var dir := MapProjection.lat_lon_to_dir(lat, _lon_goal)
	var d := clampf(MapProjection.scale_to_dist(_scale_goal), rig.thematic_min_dist, CameraRig.MAX_DIST)
	rig.frame(dir, d, 0.0, CameraRig.MAX_TILT)


# Instantly frames a direction at a 3D-equivalent distance (in planet radii).
func frame(dir: Vector3, dist_radii: float) -> void:
	if dir.length_squared() < 1e-10:
		return
	var ll := MapProjection.dir_to_lat_lon(dir)
	center_lon = MapProjection.wrap_lon(ll.y)
	_lon_goal = center_lon
	var d := maxf(dist_radii, main.rig.thematic_min_dist if main and main.rig else CameraRig.THEMATIC_MIN_DIST)
	zoom_scale = clampf(MapProjection.dist_to_scale(d), 1.0, max_scale())
	_scale_goal = zoom_scale
	view_y = MapProjection.lat_to_y(ll.x) * _y_pan_weight(zoom_scale)
	_y_goal = view_y
	_update_layout()
	_push_uniforms()
	if overlay != null:
		overlay.queue_redraw()


# Smoothly glides to a direction at a 3D-equivalent distance (or cuts with reduced motion).
func fly_to(dir: Vector3, dist_radii: float) -> void:
	if dir.length_squared() < 1e-10:
		return
	if UiMotion.reduced():
		frame(dir, dist_radii)
		return
	var ll := MapProjection.dir_to_lat_lon(dir)
	_lon_goal = MapProjection.wrap_lon(ll.y)
	var d := maxf(dist_radii, main.rig.thematic_min_dist if main and main.rig else CameraRig.THEMATIC_MIN_DIST)
	_scale_goal = clampf(MapProjection.dist_to_scale(d), 1.0, max_scale())
	_y_goal = MapProjection.lat_to_y(ll.x) * _y_pan_weight(_scale_goal)


func target_dir() -> Vector3:
	return MapProjection.lat_lon_to_dir(MapProjection.y_to_lat(view_y), center_lon)


func destination_dir() -> Vector3:
	return MapProjection.lat_lon_to_dir(MapProjection.y_to_lat(_y_goal), _lon_goal)


func current_dist() -> float:
	return MapProjection.scale_to_dist(zoom_scale)


func destination_dist() -> float:
	return MapProjection.scale_to_dist(_scale_goal)


static func _y_pan_weight(s: float) -> float:
	return clampf((s - 1.0) / 0.35, 0.0, 1.0)


# Right-drag / keyboard pan: seamless east-west longitude wrap across +-180 deg,
# clean polar clamp at +-90 deg.
func drag(relative: Vector2) -> void:
	_update_layout()
	var dx_dlon := MapProjection.dx_dlon_at_y(view_y)
	var dlon := -(relative.x / maxf(ppm, 1e-3)) / maxf(dx_dlon, 0.15)
	center_lon = MapProjection.wrap_lon(center_lon + dlon)
	_lon_goal = center_lon
	if zoom_scale > 1.01:
		var max_y := MapProjection.Y_MAX * _y_pan_weight(zoom_scale)
		view_y = clampf(view_y + relative.y / maxf(ppm, 1e-3), -max_y, max_y)
		_y_goal = view_y
	_push_uniforms()


# Wheel / key zoom toward a screen point (or center if negative).
# Enforces the thematic regional floor cleanly and returns false when blocked by the floor.
func zoom(steps: float, toward_screen := Vector2(-1.0, -1.0)) -> bool:
	_update_layout()
	var ceiling := max_scale()
	var prev_goal := _scale_goal
	if steps > 0.0 and prev_goal >= ceiling * 0.999:
		_notify_zoom_limit()
		return false
	var anchor := {}
	if toward_screen.x >= 0.0:
		anchor = pick_detail(toward_screen)
	var next_scale := clampf(prev_goal * pow(ZOOM_STEP, steps), 1.0, ceiling)
	_scale_goal = next_scale
	if steps > 0.0 and next_scale >= ceiling * 0.999 and prev_goal < ceiling * 0.999:
		_notify_zoom_limit()
	if bool(anchor.get("valid", false)) and absf(next_scale - prev_goal) > 1e-5:
		# Keep the geographic point under the pointer stationary while zooming in,
		# and gently re-centre toward the equator when zooming all the way out.
		var share := 1.0 - prev_goal / next_scale
		if share < 0.0:
			share *= clampf((next_scale - 1.0) / 1.5, 0.0, 1.0)
		var dlon := MapProjection.wrap_lon(float(anchor["lon"]) - _lon_goal)
		_lon_goal = MapProjection.wrap_lon(_lon_goal + dlon * share)
		var ay := MapProjection.lat_to_y(float(anchor["lat"]))
		_y_goal = clampf(_y_goal + (ay - _y_goal) * share, -MapProjection.Y_MAX, MapProjection.Y_MAX)
	# Clamp vertical pan toward 0 when zoomed all the way out to whole-planet fit.
	var max_y := MapProjection.Y_MAX * _y_pan_weight(_scale_goal)
	_y_goal = clampf(_y_goal, -max_y, max_y)
	return true


func _notify_zoom_limit() -> void:
	if overlay != null:
		overlay.pulse_zoom_limit()
	var now := Time.get_ticks_msec()
	if now - _last_limit_flash_ms >= 3500 and main != null and main.ui != null:
		_last_limit_flash_ms = now
		var km := roundi(main.rig.thematic_min_dist * float(main.state.get("params", {}).get("radius_km", 6371.0)))
		main.ui.flash(Controls.text("Thematic maps stop at regional scale (~%s km) · {map_view_1} returns to True colour for ground view" % Part2Hud.num(km)))


# --- Coordinate transforms ------------------------------------------------------------------

func _update_layout() -> void:
	var vp := get_viewport().get_visible_rect().size
	if vp.x < 1.0 or vp.y < 1.0:
		return
	var top := GameShell.BAR
	var usable_w := maxf(vp.x - 48.0, 120.0)
	var usable_h := maxf(vp.y - top - 56.0, 120.0)
	var base_ppm := minf(usable_w / (2.0 * MapProjection.X_MAX), usable_h / (2.0 * MapProjection.Y_MAX))
	ppm = base_ppm * zoom_scale
	# Shift subtly left of an open workspace panel when zoomed into a region, matching CameraRig.side.
	var side_px := 0.0
	if main != null and main.ui != null and main.ui.shell != null and zoom_scale > 1.05:
		var cov: float = main.ui.shell.covered()
		var left_cov := 0.0
		if main.ui.layers != null and main.ui.layers.visible:
			left_cov = main.ui.layers.size.x + GameShell.EDGE
		side_px = (left_cov - cov) * 0.5 * clampf((zoom_scale - 1.05) / 1.5, 0.0, 1.0)
	map_origin_px = Vector2(vp.x * 0.5 + side_px, top + (vp.y - top) * 0.5)


func screen_to_map(screen_pos: Vector2) -> Vector2:
	_update_layout()
	return Vector2((screen_pos.x - map_origin_px.x) / maxf(ppm, 1e-4), (map_origin_px.y - screen_pos.y) / maxf(ppm, 1e-4) + view_y)


func map_to_screen(xy: Vector2) -> Vector2:
	return Vector2(map_origin_px.x + xy.x * ppm, map_origin_px.y - (xy.y - view_y) * ppm)


func project(dir: Vector3) -> Vector2:
	if dir.length_squared() < 1e-12:
		return Vector2(-1e9, -1e9)
	return map_to_screen(MapProjection.forward_dir(dir, center_lon))


func pick_detail(screen_pos: Vector2) -> Dictionary:
	return MapProjection.inverse_xy(screen_to_map(screen_pos), center_lon)


func pick(screen_pos: Vector2) -> Vector3:
	var res := pick_detail(screen_pos)
	return res["dir"] if bool(res["valid"]) else Vector3.ZERO


# --- Per-frame & lazy worker lookup ---------------------------------------------------------

func _process(delta: float) -> void:
	_finish_lookup()
	if not active:
		return
	_ensure_lookup()
	var k := 1.0 if UiMotion.reduced() else (1.0 - exp(-FOLLOW_RATE * delta))
	zoom_scale = exp(lerpf(log(maxf(zoom_scale, 1.0)), log(maxf(_scale_goal, 1.0)), k))
	if absf(zoom_scale - _scale_goal) < 1e-4:
		zoom_scale = _scale_goal
	var dlon := MapProjection.wrap_lon(_lon_goal - center_lon)
	center_lon = MapProjection.wrap_lon(center_lon + dlon * k)
	if absf(dlon) < 1e-5:
		center_lon = _lon_goal
	view_y = lerpf(view_y, _y_goal, k)
	if absf(view_y - _y_goal) < 1e-5:
		view_y = _y_goal
	_update_layout()
	_push_uniforms()


func _push_uniforms() -> void:
	if _material == null:
		return
	var vp := get_viewport().get_visible_rect().size
	_material.set_shader_parameter("vp_size", vp)
	_material.set_shader_parameter("map_origin_px", map_origin_px)
	_material.set_shader_parameter("ppm", ppm)
	_material.set_shader_parameter("center_lon", center_lon)
	_material.set_shader_parameter("view_y", view_y)
	_material.set_shader_parameter("zoom_scale", zoom_scale)


func _ensure_lookup() -> void:
	if main == null or main.sim == null or not main.state.get("has_planet", false) or main.state.get("busy", false):
		return
	var gen := int(main.state.get("grid_generation", -1))
	if gen < 0 or gen == _lookup_gen or gen == _lookup_req_gen or _lookup_task >= 0:
		return
	_lookup_req_gen = gen
	var sim_ref: RefCounted = main.sim
	var box := [{}]
	_lookup_box = box
	_lookup_task = WorkerThreadPool.add_task(func():
		var lu: Dictionary = sim_ref.get_map_lookup(LOOKUP_SIZE.x, LOOKUP_SIZE.y)
		if lu.is_empty():
			return
		var cells: PackedFloat32Array = lu["cells"]
		var weights: PackedFloat32Array = lu["weights"]
		var img_c := Image.create_from_data(LOOKUP_SIZE.x, LOOKUP_SIZE.y, false, Image.FORMAT_RGBF, cells.to_byte_array())
		# Pack barycentric weights (0..1) into RGB8 (1.5 MB vs 6 MB for RGBF) for lean GPU memory.
		var wbytes := PackedByteArray()
		wbytes.resize(weights.size())
		for i in weights.size():
			wbytes[i] = clampi(int(round(weights[i] * 255.0)), 0, 255)
		var img_w := Image.create_from_data(LOOKUP_SIZE.x, LOOKUP_SIZE.y, false, Image.FORMAT_RGB8, wbytes)
		box[0] = {"gen": gen, "cells": img_c, "weights": img_w}
	, false, "flat map lookup")


func _finish_lookup() -> void:
	if _lookup_task < 0 or not WorkerThreadPool.is_task_completed(_lookup_task):
		return
	_join_lookup(false)


func _join_lookup(discard: bool) -> void:
	if _lookup_task < 0:
		return
	WorkerThreadPool.wait_for_task_completion(_lookup_task)
	_lookup_task = -1
	var done: Dictionary = _lookup_box[0] if not _lookup_box.is_empty() else {}
	_lookup_box = []
	if discard or done.is_empty():
		return
	var gen := int(done.get("gen", -1))
	if main == null or gen != int(main.state.get("grid_generation", -2)):
		return
	_lookup_gen = gen
	var img_c: Image = done["cells"]
	var img_w: Image = done["weights"]
	if _lookup_cells == null or _lookup_cells.get_size() != Vector2(img_c.get_size()):
		_lookup_cells = ImageTexture.create_from_image(img_c)
		_lookup_weights = ImageTexture.create_from_image(img_w)
	else:
		_lookup_cells.update(img_c)
		_lookup_weights.update(img_w)
	_material.set_shader_parameter("lookup_cells", _lookup_cells)
	_material.set_shader_parameter("lookup_weights", _lookup_weights)
	_material.set_shader_parameter("lookup_ready", 1.0)
