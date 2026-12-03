# Heads-up display. Placeholder until the full control panel lands.
extends Control

var main: Node
var day_night_enabled := true
var _status: Label


func setup(main_node: Node) -> void:
	main = main_node
	set_anchors_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_status = Label.new()
	_status.position = Vector2(16, 16)
	add_child(_status)
	main.snapshot_applied.connect(_on_snapshot)


func _on_snapshot(state: Dictionary) -> void:
	if state.get("busy", false):
		_status.text = "Building planet..."
	else:
		_status.text = "Year %.2f  %s" % [state.get("time_years", 0.0), Globe.OVERLAYS[main.globe.overlay]]


func on_overlay_changed(_i: int) -> void:
	pass


func on_brush_changed() -> void:
	pass


func show_inspector(_v: bool) -> void:
	pass


func refresh_inspector() -> void:
	pass


func flash(text: String) -> void:
	_status.text = text


func toggle_help() -> void:
	pass


func toggle_day_night() -> void:
	day_night_enabled = not day_night_enabled
