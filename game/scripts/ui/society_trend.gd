# Draws the simulation's saved annual society samples.
extends Control

var _years := PackedFloat64Array()
var _values := PackedFloat64Array()
var _food := false


func _ready() -> void:
	custom_minimum_size.y = 146
	mouse_filter = Control.MOUSE_FILTER_IGNORE


func set_history(history: Dictionary, food: bool) -> void:
	_years = history["years"]
	_values = history["poorest" if food else "population"]
	_food = food
	queue_redraw()


func _draw() -> void:
	var plot := Rect2(54, 12, size.x - 62, size.y - 34)
	var font := get_theme_default_font()
	draw_rect(plot, Color(0, 0, 0, 0.22))
	if _years.size() < 2:
		draw_string(font, Vector2(12, 40), "Waiting for the first annual sample.",
			HORIZONTAL_ALIGNMENT_LEFT, -1, 13, UiTheme.MUTED)
		return
	var high := 18.0 if _food else 1.0
	var scale_y := 12.0 if _food else 1.0
	if not _food:
		for value in _values:
			high = maxf(high, value)
		var step := pow(10.0, floorf(log(high) / log(10.0))) * 0.25
		high = ceilf(high / step) * step
	for i in 4:
		var t := float(i) / 3.0
		var y := lerpf(plot.end.y, plot.position.y, t)
		draw_line(Vector2(plot.position.x, y), Vector2(plot.end.x, y), UiTheme.LINE)
		var label := "%d mo" % roundi(t * high) if _food else Part2Hud.short_number(t * high)
		draw_string(font, Vector2(0, y + 4), label, HORIZONTAL_ALIGNMENT_LEFT, -1, 11, UiTheme.MUTED)
	var span := maxf(_years[-1] - _years[0], 0.001)
	var path := PackedVector2Array()
	for i in _years.size():
		path.append(Vector2(lerpf(plot.position.x, plot.end.x, (_years[i] - _years[0]) / span),
			lerpf(plot.end.y, plot.position.y, clampf(_values[i] * scale_y / high, 0.0, 1.0))))
	draw_polyline(path, UiTheme.VALUE if _food else UiTheme.ACCENT, 2.0, true)
	draw_string(font, Vector2(plot.position.x, size.y - 3),
		"Year %d to %d" % [Game.part2_year(_years[0]), Game.part2_year(_years[-1])],
		HORIZONTAL_ALIGNMENT_LEFT, -1, 11, UiTheme.MUTED)
