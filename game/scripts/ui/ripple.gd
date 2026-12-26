# A completed edit leaves a ghost on the survey scales. The short-lived
# colours on the globe show where the strongest local change happened.
extends Node

const SHOW_MS := 7000
const RAIN_SETTLE_MS := 1600

var main: Node
var label: Label
var _edit := -1
var _seen_input := -100000
var _rain_armed := false
var _until := 0
var _delta_map: ImageTexture
var _ripple_on := false


func setup(main_node: Node, line: Label) -> void:
	main = main_node
	label = line
	label.visible = false
	main.snapshot_applied.connect(_on_snapshot)


func reset() -> void:
	_edit = -1
	_seen_input = main.last_edit_ms
	_rain_armed = false
	_until = 0
	label.hide()
	_ripple_on = false
	main.globe.set_hardship_ripple(null)


func _on_snapshot(state: Dictionary) -> void:
	if state.get("busy", false) or int(state.get("planet_serial", -1)) != main._planet_wanted:
		return
	var survey: Dictionary = state.get("hardships", {})
	if survey.is_empty():
		if _edit >= 0:
			reset()
		return
	var edit: int = survey["edit"]
	if edit == _edit:
		return
	_edit = edit
	var before: Array = survey.get("before", {}).get("readings", [])
	if before.is_empty():
		return
	var readings: Array = survey["readings"]
	var changes: Array = []
	for i in readings.size():
		var delta: float = readings[i]["score"] - before[i]["score"]
		if absf(delta) >= 0.0005:
			changes.append([absf(delta), "%s %+.1f" % [readings[i]["short_name"], delta * 100.0]])
	changes.sort_custom(func(a, b): return a[0] > b[0])
	var layer: int = survey.get("change_layer", -1)
	var map_name := ""
	_ripple_on = false
	if layer >= 0:
		var texture: Texture2D
		var mapped_layer := -1
		if main.globe.overlay == Globe.HARDSHIPS:
			mapped_layer = main.ui.hardships.selected
			var bytes: PackedByteArray = main.sim.hardship_change_map(mapped_layer)
			if not bytes.is_empty():
				var map_size: Vector2i = survey["map_size"]
				var image := Image.create_from_data(map_size.x, map_size.y, false, Image.FORMAT_RG8, bytes)
				if _delta_map == null:
					_delta_map = ImageTexture.create_from_image(image)
				else:
					_delta_map.update(image)
				texture = _delta_map
		main.globe.set_hardship_ripple(texture, survey["change_direction"], survey["change_amount"], mapped_layer)
		_ripple_on = true
		map_name = "%s on the globe" % readings[mapped_layer if texture != null else layer]["short_name"]
	else:
		main.globe.set_hardship_ripple(null)
	var notes: PackedStringArray = []
	for entry in changes:
		notes.append(entry[1])
	var score_text := "  ·  ".join(notes) + " points" if not notes.is_empty() else ""
	if not map_name.is_empty():
		label.text = map_name if score_text.is_empty() else map_name + "\n" + score_text
	else:
		label.text = score_text if not score_text.is_empty() else "No measurable hardship shift"
	label.show()
	_until = Time.get_ticks_msec() + SHOW_MS


func _process(_delta: float) -> void:
	if main == null or main.locked() or not main.state.get("has_planet", false):
		return
	# Above the water preview's panel while that is open.
	var tall: float = main.water_preview.panel_height() if main.water_preview != null else 0.0
	var lift := maxf(0.0, tall - 12.0)
	label.offset_top = -150.0 - lift
	label.offset_bottom = -96.0 - lift
	var now := Time.get_ticks_msec()
	var input: int = main.last_edit_ms
	if input != _seen_input:
		_seen_input = input
		if not _rain_armed:
			main.globe.capture_ripple_base()
			_rain_armed = true
	if _rain_armed and now - input > RAIN_SETTLE_MS:
		_rain_armed = false
		if not _ripple_on:
			main.globe.show_ripple()
	if now >= _until:
		label.hide()
		if _ripple_on:
			main.globe.set_hardship_ripple(null)
			_ripple_on = false
	elif _ripple_on and _until - now < 1800 and not UiMotion.reduced():
		main.globe.set_hardship_ripple_amount(float(_until - now) / 1800.0)
