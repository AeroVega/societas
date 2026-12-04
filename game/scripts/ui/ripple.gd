# The ripple (design notes, sprint 3: "show the ripple"): after each change
# the player makes (a brush drag, an act, a setting, an undo), once the
# planet has had a moment to answer, a short line says what the change
# caused (the odds of life, the mean temperature, the cradle coast, the sea
# level), and the places where the rain shifted glow on the globe: teal
# wetter, amber drier, so a new rain shadow shows where it fell.
#
# It compares two snapshots the core published; it computes no simulation
# value of its own.
extends Node

const SETTLE_MS := 1600     # how long after the last edit the ripple reads the planet
const SHOW_MS := 7000

var main: Node
var label: Label
var _base := {}
var _armed := false
var _seen_edit := -100000
var _hide_at := 0


func setup(main_node: Node, line: Label) -> void:
	main = main_node
	label = line
	label.visible = false


func _metrics(state: Dictionary) -> Dictionary:
	var life: Dictionary = state.get("life", {})
	return {
		"pace": float(life.get("pace", 0.0)),
		"present": bool(life.get("present", false)),
		"temp": float(state.get("climate", {}).get("annual_mean_temperature_c", 0.0)),
		"coast": float(life.get("shore_km", 0.0)),
		"sea": float(state.get("params", {}).get("ocean_level_m", 0.0)),
	}


func _process(_delta: float) -> void:
	if main == null or not main.state.get("has_planet", false):
		return
	var now := Time.get_ticks_msec()
	var edit: int = main.last_edit_ms
	if edit != _seen_edit:
		if not _armed:
			# The snapshot in hand is still the planet before this burst of edits.
			_base = _metrics(main.state)
			main.globe.capture_ripple_base()
			_armed = true
		_seen_edit = edit
	if _armed and now - edit > SETTLE_MS:
		_armed = false
		_show(_metrics(main.state))
	if label.visible and now > _hide_at and not label.has_meta("fading"):
		label.set_meta("fading", true)
		var tw := label.create_tween()
		tw.tween_property(label, "modulate:a", 0.0, 0.4)
		tw.tween_callback(func():
			label.visible = false
			label.modulate.a = 1.0
			label.remove_meta("fading"))


func _show(after: Dictionary) -> void:
	var parts: PackedStringArray = []
	if not after["present"] and _base["pace"] > 0.0:
		var ratio: float = after["pace"] / _base["pace"]
		if absf(ratio - 1.0) >= 0.01:
			parts.append("odds of life ×%.2f" % ratio)
	var dt: float = after["temp"] - _base["temp"]
	if absf(dt) >= 0.05:
		parts.append("mean temperature %+.1f °C" % dt)
	var dc: float = after["coast"] - _base["coast"]
	if absf(dc) >= 50.0:
		parts.append("cradle coast %+.0f km" % dc)
	var ds: float = after["sea"] - _base["sea"]
	if absf(ds) >= 0.5:
		parts.append("sea level %+.0f m" % ds)
	var rain: bool = main.globe.show_ripple()
	if parts.is_empty() and not rain:
		return
	var text := "Ripple: " + (" · ".join(parts) if parts.size() > 0 else "little changed yet")
	if rain:
		text += ". Land that got wetter glows teal, drier amber."
	label.text = text
	label.remove_meta("fading")
	label.modulate.a = 1.0
	if not label.visible:
		UiMotion.reveal(label, Vector2(0.5, 1.0))
	_hide_at = Time.get_ticks_msec() + SHOW_MS
