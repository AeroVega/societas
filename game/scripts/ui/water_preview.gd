# The water preview (sim/process_preview.h): an optional layer over the globe that shows where the water
# drains, where it parts, the rivers it feeds and the lakes it ends in. While it is on, a path or an area
# tool proposes its change instead of making it: the layer then forecasts what the change would do, and the
# player applies it, draws another or lets it go. The working out runs beside the game on a worker thread,
# only when the view, the land or the proposal has changed, never for each dab of a brush.
class_name WaterPreview
extends Control

# sim/process_preview.h: the kinds of lines and of spots.
enum { STREAM, RIVER, DIVIDE, GAINED, LOST }
enum { MOUTH, OUTLET, CLOSED, CUT }

const COLOURS := [Color(0.62, 0.80, 0.93, 0.62), Color(0.42, 0.84, 1.0, 0.95), Color(0.95, 0.80, 0.50, 0.70),
	Color(0.42, 1.0, 0.66, 1.0), Color(1.0, 0.43, 0.36, 0.95)]
const WIDTHS := [[0.9, 1.1, 1.4, 1.8], [1.6, 2.4, 3.4, 4.8], [1.3, 1.3, 1.3, 1.3], [2.6, 3.4, 4.4, 5.6], [2.0, 2.6, 3.4, 4.2]]
const UNDER := Color(0.02, 0.05, 0.10, 0.55)
const SETTLE_MS := 250   # no more than four workings out a second

var main: Node
var hand: WorldHand
var on := false
var proposal := {}       # what is proposed: {"id", "tool", "request"}; empty for none

var _layer := {}
var _layer_key := []
var _ground := []        # per line of the layer, its points on the drawn ground
var _ground_key := []
var _task := -1
var _box := [{}]
var _task_key := []
var _asked_ms := 0
var _centre := Vector3.ZERO   # where the layer in hand was asked for
var _reach := 0.0
var _serial := 0
var _view := Transform3D()
var _panel: PanelContainer
var _title: Label
var _notes: VBoxContainer
var _new_key: Control
var _buttons: HBoxContainer


func setup(main_node: Node, in_hand: WorldHand) -> void:
	main = main_node
	hand = in_hand
	name = "WaterPreview"
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	hand.changed.connect(_on_hand)
	_build_panel()


func _exit_tree() -> void:
	if _task >= 0:
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1


# How much of the foot of the screen the panel takes, for what else writes there.
func panel_height() -> float:
	return _panel.size.y if _panel.visible else 0.0


func toggle() -> void:
	set_on(not on)


func set_on(value: bool) -> void:
	if value and (main.locked() or not main.state.get("has_planet", false)):
		return
	on = value
	if on and main.weather_preview != null:
		main.weather_preview.set_on(false)
	proposal = {}
	_forget()
	queue_redraw()


# A path or an area order, kept back and forecast instead of made. `request` is what
# SimCore.drainage_preview takes for it.
func propose(tool: String, request: Dictionary) -> void:
	_serial += 1
	proposal = {"id": _serial, "tool": tool, "request": request}


func apply() -> void:
	if proposal.is_empty():
		return
	var request: Dictionary = proposal["request"]
	var made := true
	if request.has("path"):
		made = main.sim.shape_path(request["tool"], request["path"], request["half_km"], request["amount_m"])
	else:
		made = main.sim.shape("area", request["area"])
	proposal = {}
	if made:
		hand._edited()


func discard() -> void:
	proposal = {}


func _on_hand() -> void:
	if proposal.is_empty():
		return
	# A proposal belongs to the tool that drew it, and follows its settings.
	if hand.tool != proposal["tool"]:
		discard()
		return
	var request: Dictionary = (proposal["request"] as Dictionary).duplicate(true)
	var o := WorldHand.options_of(hand.tool)
	if request.has("path"):
		request["half_km"] = hand.values[o[0]]
		request["amount_m"] = hand.values[o[1]]
	else:
		request["area"]["radius_km"] = hand.values[o[0]]
		request["area"]["strength"] = hand.values[o[1]]
		request["area"]["hardness"] = hand.values["area_edge"]
	if request != proposal["request"]:
		propose(hand.tool, request)


func _forget() -> void:
	_layer = {}
	_layer_key = []
	_ground = []
	_ground_key = []


# --- Asking -----------------------------------------------------------------------------

func _planet_km() -> float:
	return main.state.get("params", {}).get("radius_km", 6371.0)


# How far round the middle of the view the layer reaches: about as far as the screen shows.
func _wanted_reach() -> float:
	return clampf((main.rig.eye().length() - 1.0) * _planet_km() * 1.3, 150.0, 9000.0)


func _key() -> Array:
	var shaping: Dictionary = main.state.get("shaping", {})
	return [main.state.get("planet_serial", 0), main.state.get("grid_generation", 0), main.state.get("terrain_serial", 0),
		shaping.get("craft_serial", 0), shaping.get("river_geometry_key", 0), proposal.get("id", 0)]


# Whether what is drawn is not yet what was asked about.
func pending() -> bool:
	return on and (_layer.is_empty() or _layer_key != _key())


func _ask() -> void:
	if _task >= 0:
		if not WorkerThreadPool.is_task_completed(_task):
			return
		WorkerThreadPool.wait_for_task_completion(_task)
		_task = -1
		var got: Dictionary = _box[0]
		if not got.is_empty() and _task_key.slice(0, 2) == _key().slice(0, 2):
			_layer = got
			_layer_key = _task_key
			_ground_key = []
			_say_layer()
			queue_redraw()
	# Never while a brush works: the stroke is shown when it ends.
	if hand.working() or main.state.get("busy", false) or Time.get_ticks_msec() - _asked_ms < SETTLE_MS:
		return
	var centre: Vector3 = main.rig.target
	var reach := _wanted_reach()
	var moved := _centre.angle_to(centre) * _planet_km() > _reach * 0.3 or reach > _reach * 1.35 or reach < _reach * 0.72
	var key := _key()
	if not moved and key == _layer_key:
		return
	_centre = centre
	_reach = reach
	_asked_ms = Time.get_ticks_msec()
	_task_key = key
	var request: Dictionary = (proposal.get("request", {}) as Dictionary).duplicate()
	request["centre"] = centre
	request["reach_km"] = reach
	var box := [{}]
	_box = box
	var sim: SimCore = main.sim
	_task = WorkerThreadPool.add_task(func(): box[0] = sim.drainage_preview(request), false, "water preview")


func _process(_delta: float) -> void:
	if main == null or main.rig == null or main.region_view == null:
		return
	if on and (main.locked() or not main.state.get("has_planet", false)):
		set_on(false)
	_panel.visible = on and main.ui.visible
	if not on:
		return
	if not _layer_key.is_empty() and _layer_key.slice(0, 2) != _key().slice(0, 2):
		proposal = {}
		_forget()
	_ask()
	_sync_panel()
	var view: Transform3D = main.rig.camera.global_transform.translated(main.rig.world_origin)
	if view != _view:
		_view = view
		queue_redraw()


# --- Drawing ------------------------------------------------------------------------------

func _on_ground() -> void:
	var rv: RegionView = main.region_view
	var key := [_layer_key, _layer.get("lines", []).size(), main.globe.exaggeration_now, rv.center, rv.radius_km]
	if key == _ground_key:
		return
	_ground_key = key
	_ground = []
	for line: Dictionary in _layer.get("lines", []):
		var way: PackedVector3Array = line["points"]
		if line["kind"] != DIVIDE and way.size() > 2:
			way = SocietyView._chaikin(way)
		elif way.size() > 2:
			way = SocietyView._chaikin(SocietyView._chaikin(way))
		_ground.append(main.sim.surface_points(rv.center, rv.radius_km, way, main.globe.exaggeration_now, false))


func _draw() -> void:
	if not on or _layer.is_empty() or main.locked():
		return
	_on_ground()
	var eye: Vector3 = main.rig.eye()
	var lines: Array = _layer["lines"]
	var forecast: bool = _layer.get("forecast", false)
	var frame := Rect2(Vector2.ZERO, size).grow(60.0)
	for i in lines.size():
		var kind: int = lines[i]["kind"]
		var width: float = WIDTHS[kind][lines[i]["width"]]
		var colour: Color = COLOURS[kind]
		if forecast and kind < GAINED:
			colour.a *= 0.6   # what stays as it is steps back behind what would change
		var run := PackedVector2Array()
		for p: Vector3 in _ground[i]:
			var at := Vector2.INF
			if (eye - p).dot(p) > 0.0 and not main.rig.behind(p):
				at = main.rig.screen_point(p)
			if at != Vector2.INF and frame.has_point(at):
				run.append(at)
				continue
			_stroke(run, kind, colour, width)
			run = PackedVector2Array()
		_stroke(run, kind, colour, width)
	_draw_spots(eye)
	if not proposal.is_empty() and proposal["request"].has("path"):
		_draw_proposed(proposal["request"]["path"])


func _stroke(run: PackedVector2Array, kind: int, colour: Color, width: float) -> void:
	if run.size() < 2:
		return
	if kind == DIVIDE or kind == LOST:
		for i in run.size() - 1:
			draw_dashed_line(run[i], run[i + 1], colour, width, 6.0 if kind == DIVIDE else 9.0, true, true)
		return
	draw_polyline(run, Color(UNDER, UNDER.a * colour.a), width + 2.2, true)
	draw_polyline(run, colour, width, true)
	if kind != STREAM or width > 1.0:
		_arrow(run, colour, 3.0 + width)


# Which way the water goes: a head half way along a line long enough to carry one.
func _arrow(run: PackedVector2Array, colour: Color, long: float) -> void:
	var length := 0.0
	for i in run.size() - 1:
		length += run[i].distance_to(run[i + 1])
	if length < 46.0:
		return
	var passed := 0.0
	for i in run.size() - 1:
		var step := run[i].distance_to(run[i + 1])
		if passed + step >= length * 0.5 and step > 0.01:
			var at := run[i].lerp(run[i + 1], (length * 0.5 - passed) / step)
			var d := (run[i + 1] - run[i]) / step
			var s := d.orthogonal()
			draw_colored_polygon(PackedVector2Array([at + d * long, at - d * long * 0.6 + s * long * 0.7,
				at - d * long * 0.6 - s * long * 0.7]), colour)
			return
		passed += step


func _draw_spots(eye: Vector3) -> void:
	var face := ShellTheme.medium()
	for spot: Dictionary in _layer.get("spots", []):
		var p: Vector3 = main.rig.surface_at(spot["at"])
		if (eye - p).dot(p) <= 0.0 or main.rig.behind(p):
			continue
		var q: Vector2 = main.rig.screen_point(p)
		var words := ""
		match int(spot["kind"]):
			MOUTH:
				draw_circle(q, 5.0, UNDER)
				draw_circle(q, 3.4, COLOURS[RIVER])
			OUTLET:
				draw_arc(q, 6.0, 0.0, TAU, 20, UNDER, 4.0, true)
				draw_arc(q, 6.0, 0.0, TAU, 20, COLOURS[RIVER], 2.0, true)
				words = "Lake spills here"
			CLOSED:
				draw_arc(q, 8.0, 0.0, TAU, 24, UNDER, 4.5, true)
				draw_arc(q, 8.0, 0.0, TAU, 24, COLOURS[DIVIDE], 2.2, true)
				words = "No way out"
			CUT:
				draw_arc(q, 8.0, 0.0, TAU, 24, UNDER, 4.5, true)
				draw_arc(q, 8.0, 0.0, TAU, 24, ShellTheme.ACCENT, 2.4, true)
				words = "Deepest cut, %s m" % Part2Hud.num(spot["value"])
		if words != "":
			var w := face.get_string_size(words, HORIZONTAL_ALIGNMENT_LEFT, -1, ShellTheme.SMALL - 1).x
			var at := q + Vector2(-w * 0.5, -12.0)
			draw_string_outline(face, at, words, HORIZONTAL_ALIGNMENT_LEFT, -1, ShellTheme.SMALL - 1, 5, Color(0, 0, 0, 0.75))
			draw_string(face, at, words, HORIZONTAL_ALIGNMENT_LEFT, -1, ShellTheme.SMALL - 1, ShellTheme.TEXT)


# The line the player drew, kept in sight while it waits to be applied.
func _draw_proposed(path: PackedVector3Array) -> void:
	var rv: RegionView = main.region_view
	var on_ground: PackedVector3Array = main.sim.surface_points(rv.center, rv.radius_km, path, main.globe.exaggeration_now, false)
	var run := PackedVector2Array()
	for p in on_ground:
		if not main.rig.behind(p) and (main.rig.eye() - p).dot(p) > 0.0:
			run.append(main.rig.screen_point(p))
	for i in run.size() - 1:
		draw_dashed_line(run[i], run[i + 1], ShellTheme.ACCENT, 1.8, 8.0, true, true)


# --- The words --------------------------------------------------------------------------

func _build_panel() -> void:
	_panel = PanelContainer.new()
	_panel.name = "WaterPreviewPanel"
	_panel.mouse_filter = Control.MOUSE_FILTER_STOP
	_panel.visible = false
	add_child(_panel)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 5)
	box.custom_minimum_size.x = 400
	_panel.add_child(box)
	_title = ShellTheme.label("", ShellTheme.SMALL + 1, ShellTheme.TEXT, null, false)
	box.add_child(_title)
	var keys := HFlowContainer.new()
	keys.add_theme_constant_override("h_separation", 12)
	box.add_child(keys)
	for entry in [["River", RIVER], ["Drainage", STREAM], ["Divide", DIVIDE], ["New flow", GAINED], ["Lost flow", LOST]]:
		var item := HBoxContainer.new()
		var mark := ColorRect.new()
		mark.color = Color(COLOURS[entry[1]], 1.0)
		mark.custom_minimum_size = Vector2(16, 3)
		mark.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		item.add_child(mark)
		item.add_child(ShellTheme.label(entry[0], ShellTheme.SMALL - 2, ShellTheme.MUTED, null, false))
		keys.add_child(item)
		if entry[1] == GAINED:
			_new_key = item
		elif entry[1] == LOST:
			item.set_meta("forecast_only", true)
	_notes = VBoxContainer.new()
	box.add_child(_notes)
	_buttons = HBoxContainer.new()
	box.add_child(_buttons)
	var yes := ShellTheme.button("Apply (Enter)", apply)
	var no := ShellTheme.button("Discard (Esc)", discard)
	for b: Button in [yes, no]:
		b.focus_mode = Control.FOCUS_NONE
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		b.add_theme_font_size_override("font_size", ShellTheme.SMALL)
		_buttons.add_child(b)


func _say_layer() -> void:
	for c in _notes.get_children():
		c.queue_free()
	var forecast: bool = _layer.get("forecast", false)
	for note: String in _layer.get("notes", []):
		var l := ShellTheme.label(note, ShellTheme.SMALL, ShellTheme.MUTED)
		l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		l.custom_minimum_size.x = 400
		_notes.add_child(l)
	for item in _new_key.get_parent().get_children():
		if item == _new_key or item.has_meta("forecast_only"):
			item.visible = forecast


func _sync_panel() -> void:
	var waiting := pending()
	var text := "Current drainage · arrows show flow"
	if not proposal.is_empty():
		text = "Working out your change…" if waiting else "%s forecast · not applied" % WorldHand.title(proposal["tool"])
	elif waiting:
		text = "Working out the water…"
	if _title.text != text:
		_title.text = text
	_buttons.visible = not proposal.is_empty()
	_panel.reset_size()
	_panel.position = Vector2(roundf((size.x - _panel.size.x) * 0.5), size.y - _panel.size.y - 76.0)
