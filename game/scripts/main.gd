# Entry point: owns the simulation handle, the globe view, the camera and the
# UI, and moves data between them. Simulation logic lives in the C++ core;
# this script only sends commands and displays snapshots.
extends Node3D

const SAVE_PATH := "user://planet.societas"
const TEMPLATE_DIR := "res://assets/templates/"

signal snapshot_applied(state: Dictionary)

var sim: RefCounted
var globe: Globe
var rig: CameraRig
var ui: Control
var state: Dictionary = {}
var templates: Array = []

var brush_kind := -1  # -1 none, 0 raise, 1 lower, 2 smooth
var brush_radius_km := 400.0
var brush_strength := {0: 250.0, 1: 250.0, 2: 0.5}
var selected_cell := -1

var _version := -1
var _left_down := false
var _stroke_open := false
var _right_down := false
var _drag_moved := 0.0
var _last_brush_ms := 0
var _sun_base := Vector3.RIGHT
var _sun_time := 0.0
var _sun_rate := 0.0  # radians per simulated year, about the spin axis
var _automation: Node = null


func _ready() -> void:
	if not ClassDB.class_exists("SimCore"):
		push_error("SimCore missing: build the extension with scons (see README).")
		var label := Label.new()
		label.text = "The simulation extension is missing. Build it with scons, then restart."
		add_child(label)
		return
	_setup_environment()
	globe = Globe.new()
	globe.name = "Globe"
	add_child(globe)
	rig = CameraRig.new()
	rig.name = "CameraRig"
	add_child(rig)
	_load_template_index()

	sim = ClassDB.instantiate("SimCore")
	sim.start()
	new_planet({"seed": 1, "start_mode": "seeded", "presets": {}})  # Earth-like on every axis

	var ui_layer := CanvasLayer.new()
	ui_layer.name = "UI"
	add_child(ui_layer)
	ui = load("res://scripts/ui/hud.gd").new()
	ui.name = "Hud"
	ui_layer.add_child(ui)
	ui.setup(self)
	globe.set_overlay(0)

	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_automation = load("res://scripts/automation.gd").new()
		_automation.name = "Automation"
		add_child(_automation)
		_automation.setup(self, args)


func _exit_tree() -> void:
	if sim:
		sim.stop()


func _setup_environment() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.015, 0.02, 0.035)
	env.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	var world := WorldEnvironment.new()
	world.environment = env
	add_child(world)
	_add_starfield()


# A few thousand faint stars on a far sphere, generated (no texture asset).
func _add_starfield() -> void:
	var rng := RandomNumberGenerator.new()
	rng.seed = 20261203
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	var quad := QuadMesh.new()
	quad.size = Vector2(0.12, 0.12)
	mm.mesh = quad
	mm.instance_count = 2500
	for i in mm.instance_count:
		var d := Vector3(rng.randf_range(-1, 1), rng.randf_range(-1, 1), rng.randf_range(-1, 1)).normalized() * 60.0
		var t := Transform3D(Basis.looking_at(-d), d)
		mm.set_instance_transform(i, t)
		var b := pow(rng.randf(), 3.0) * 0.8 + 0.1
		mm.set_instance_color(i, Color(b, b, b * 1.1))
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.vertex_color_use_as_albedo = true
	mat.billboard_mode = BaseMaterial3D.BILLBOARD_ENABLED
	var stars := MultiMeshInstance3D.new()
	stars.multimesh = mm
	stars.material_override = mat
	stars.name = "Stars"
	add_child(stars)


func _load_template_index() -> void:
	var text := FileAccess.get_file_as_string(TEMPLATE_DIR + "templates.json")
	var data = JSON.parse_string(text)
	if data is Dictionary:
		templates = data.get("templates", [])


# --- Commands to the simulation ------------------------------------------------

func new_planet(config: Dictionary) -> void:
	var cfg := config.duplicate()
	if cfg.get("start_mode", "") == "template":
		var path := TEMPLATE_DIR + String(cfg.get("template_file", ""))
		cfg["template_bytes"] = FileAccess.get_file_as_bytes(path)
	sim.new_planet(cfg)
	selected_cell = -1
	globe.set_selected(-1)


func set_params(params: Dictionary) -> void:
	sim.set_params(params)


func set_speed(index: int) -> void:
	sim.set_speed(index)


func set_paused(paused: bool) -> void:
	sim.set_paused(paused)


func toggle_pause() -> void:
	set_paused(not state.get("paused", false))


func set_overlay(index: int) -> void:
	globe.set_overlay(index)
	if ui:
		ui.on_overlay_changed(index)


func save_planet() -> String:
	var bytes: PackedByteArray = sim.save_bytes()
	if bytes.is_empty():
		return "Nothing to save yet."
	var f := FileAccess.open(SAVE_PATH, FileAccess.WRITE)
	if f == null:
		return "Could not write %s" % SAVE_PATH
	f.store_buffer(bytes)
	f.close()
	return "Saved to %s" % ProjectSettings.globalize_path(SAVE_PATH)


func load_planet() -> String:
	if not FileAccess.file_exists(SAVE_PATH):
		return "No save at %s" % ProjectSettings.globalize_path(SAVE_PATH)
	sim.load_bytes(FileAccess.get_file_as_bytes(SAVE_PATH))
	return "Loading..."


# --- Per-frame -------------------------------------------------------------------

func _process(_delta: float) -> void:
	if sim == null:
		return
	if sim.latest_version() != _version:
		_version = sim.fetch_snapshot()
		state = sim.get_state()
		if state.get("has_planet", false):
			var rebuilt := globe.sync_grid(sim, state)
			globe.update_data(sim, state)
			_update_sun_from_state()
			if rebuilt:
				selected_cell = -1
				globe.set_selected(-1)
		snapshot_applied.emit(state)
	_update_sun()
	_update_cursor()


func _update_sun_from_state() -> void:
	var orbit: Dictionary = state.get("orbit", {})
	var params: Dictionary = state.get("params", {})
	_sun_base = orbit.get("sun_direction", Vector3.RIGHT)
	_sun_time = Time.get_ticks_usec() / 1e6
	# View-side smoothing between snapshots: the star drifts west in the body
	# frame at the solar rate (derived from the published parameters).
	if params.get("tidally_locked", false) or state.get("paused", false):
		_sun_rate = 0.0
	else:
		var sidereal_years: float = params.get("day_length_hours", 24.0) / 8766.0
		var year_years: float = orbit.get("year_days", 365.25) / 365.25
		var tilt := deg_to_rad(params.get("axial_tilt_deg", 0.0))
		_sun_rate = -TAU * (1.0 / sidereal_years - cos(tilt) / year_years)


func speed_years_per_second() -> float:
	var speeds: PackedFloat64Array = SimCore.speed_values()
	return speeds[clampi(state.get("speed_index", 3), 0, speeds.size() - 1)]


func _update_sun() -> void:
	if not state.get("has_planet", false):
		return
	var elapsed := Time.get_ticks_usec() / 1e6 - _sun_time
	var angle := _sun_rate * speed_years_per_second() * minf(elapsed, 0.5)
	var sun := _sun_base.rotated(Vector3.UP, angle)
	# Fade the terminator out when the day spins too fast to follow.
	var turns_per_second := absf(_sun_rate) / TAU * speed_years_per_second()
	var day_night := 1.0 - smoothstep(0.3, 1.5, turns_per_second)
	if state.get("paused", false) or state.get("params", {}).get("tidally_locked", false):
		day_night = 1.0
	if ui and not ui.day_night_enabled:
		day_night = 0.0
	globe.set_sun(sun, day_night)
	# Map light for relief shading follows the camera (upper left of the view).
	var cam_basis := rig.global_transform.basis
	globe.set_map_light((cam_basis.z * 0.8 + cam_basis.y * 0.6 - cam_basis.x * 0.4).normalized())


func _update_cursor() -> void:
	if brush_kind < 0 or not state.get("has_planet", false):
		globe.set_cursor(Vector3.UP, 0.0, 0.0)
		return
	var dir := rig.pick(get_viewport().get_mouse_position())
	if dir == Vector3.ZERO:
		globe.set_cursor(Vector3.UP, 0.0, 0.0)
		return
	var radius_km: float = state.get("params", {}).get("radius_km", 6371.0)
	var width := 0.0025 * clampf(rig.distance - 1.0, 0.3, 3.0)
	globe.set_cursor(dir, brush_radius_km / radius_km, width)
	# The ring turns amber while a stroke presses against gravity's limit.
	globe.set_cursor_limited(_left_down and state.get("stroke_limited", false))


# --- Input -------------------------------------------------------------------------

func _unhandled_input(event: InputEvent) -> void:
	if sim == null:
		return
	if event is InputEventMouseButton:
		var mb := event as InputEventMouseButton
		if mb.button_index == MOUSE_BUTTON_WHEEL_UP and mb.pressed:
			rig.zoom(1.0)
		elif mb.button_index == MOUSE_BUTTON_WHEEL_DOWN and mb.pressed:
			rig.zoom(-1.0)
		elif mb.button_index == MOUSE_BUTTON_LEFT:
			_left_down = mb.pressed
			if mb.pressed:
				_drag_moved = 0.0
				if brush_kind >= 0:
					# One drag, mouse down to mouse up, is one undo step.
					sim.begin_stroke()
					_stroke_open = true
					_apply_brush(mb.position, true)
				else:
					rig.dragging = true
			else:
				_end_stroke()
				rig.dragging = false
				rig.end_drag()
				if brush_kind < 0 and _drag_moved < 4.0:
					_select_at(mb.position)
		elif mb.button_index == MOUSE_BUTTON_RIGHT:
			_right_down = mb.pressed
			rig.dragging = mb.pressed
			if not mb.pressed:
				rig.end_drag()
	elif event is InputEventMouseMotion:
		var mm := event as InputEventMouseMotion
		if _left_down and brush_kind >= 0:
			_apply_brush(mm.position, false)
		elif _left_down or _right_down:
			_drag_moved += mm.relative.length()
			rig.drag(mm.relative)
	elif event is InputEventKey and event.pressed and not event.echo:
		_handle_key(event as InputEventKey)


func _end_stroke() -> void:
	if _stroke_open:
		sim.end_stroke()
		_stroke_open = false


func undo() -> void:
	_end_stroke()
	sim.undo()


func redo() -> void:
	_end_stroke()
	sim.redo()


func _handle_key(key: InputEventKey) -> void:
	if key.ctrl_pressed:
		if key.keycode == KEY_Z and key.shift_pressed or key.keycode == KEY_Y:
			redo()
		elif key.keycode == KEY_Z:
			undo()
		return
	match key.keycode:
		KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6:
			set_overlay(key.keycode - KEY_1)
		KEY_SPACE:
			toggle_pause()
		KEY_EQUAL, KEY_KP_ADD, KEY_PERIOD:
			set_speed(mini(state.get("speed_index", 3) + 1, SimCore.speed_names().size() - 1))
		KEY_MINUS, KEY_KP_SUBTRACT, KEY_COMMA:
			set_speed(maxi(state.get("speed_index", 3) - 1, 0))
		KEY_R:
			set_brush(0 if brush_kind != 0 else -1)
		KEY_L:
			set_brush(1 if brush_kind != 1 else -1)
		KEY_M:
			set_brush(2 if brush_kind != 2 else -1)
		KEY_ESCAPE:
			set_brush(-1)
			selected_cell = -1
			globe.set_selected(-1)
			if ui:
				ui.show_inspector(false)
		KEY_BRACKETLEFT:
			set_brush_radius(brush_radius_km / 1.25)
		KEY_BRACKETRIGHT:
			set_brush_radius(brush_radius_km * 1.25)
		KEY_F5:
			if ui:
				ui.flash(save_planet())
		KEY_F9:
			if ui:
				ui.flash(load_planet())
		KEY_H, KEY_F1:
			if ui:
				ui.toggle_help()
		KEY_N:
			if ui:
				ui.toggle_day_night()


func set_brush(kind: int) -> void:
	_end_stroke()
	brush_kind = kind
	if ui:
		ui.on_brush_changed()


func set_brush_radius(km: float) -> void:
	brush_radius_km = clampf(km, 50.0, 3000.0)
	if ui:
		ui.on_brush_changed()


func _apply_brush(screen_pos: Vector2, first: bool) -> void:
	# Strokes go out at most 20 times a second while dragging.
	var now := Time.get_ticks_msec()
	if not first and now - _last_brush_ms < 50:
		return
	var dir := rig.pick(screen_pos)
	if dir == Vector3.ZERO:
		return
	_last_brush_ms = now
	sim.brush(brush_kind, dir, brush_radius_km, brush_strength[brush_kind])


func _select_at(screen_pos: Vector2) -> void:
	var dir := rig.pick(screen_pos)
	if dir == Vector3.ZERO:
		return
	selected_cell = sim.cell_at(dir)
	globe.set_selected(selected_cell)
	if ui:
		ui.show_inspector(true)
		ui.refresh_inspector()
