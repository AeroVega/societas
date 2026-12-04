# A small line chart of the atmosphere's history: carbon dioxide (log scale,
# left axis) and global mean temperature (right axis) over the last stretch
# of simulated time. The samples come from the core's history buffer in the
# snapshot; this only draws them.
extends Control

const CO2_COLOR := Color(0.95, 0.72, 0.35)
const TEMP_COLOR := Color(0.55, 0.78, 1.0)
const GRID_COLOR := Color(1, 1, 1, 0.08)
const TEXT_COLOR := Color(0.65, 0.68, 0.74)

var _time := PackedFloat64Array()
var _co2_ppm := PackedFloat64Array()
var _temp := PackedFloat64Array()


func _ready() -> void:
	custom_minimum_size = Vector2(0, 92)
	tooltip_text = "Orange: carbon dioxide (ppm, log scale). Blue: global mean temperature (°C).\nThe span is the last stretch of simulated time."


# history: {time_years, co2_bar, total_bar, temperature_c} as packed arrays.
func show_history(history: Dictionary) -> void:
	_time = history.get("time_years", PackedFloat64Array())
	var co2: PackedFloat64Array = history.get("co2_bar", PackedFloat64Array())
	var total: PackedFloat64Array = history.get("total_bar", PackedFloat64Array())
	_temp = history.get("temperature_c", PackedFloat64Array())
	_co2_ppm = PackedFloat64Array()
	_co2_ppm.resize(co2.size())
	for i in co2.size():
		_co2_ppm[i] = 1e6 * co2[i] / maxf(total[i], 1e-9)
	queue_redraw()


static func format_span(years: float) -> String:
	if years >= 1e6:
		return "%.1f million years" % (years / 1e6)
	if years >= 1e4:
		return "%s years" % _thousands(years)
	if years >= 2.0:
		return "%.0f years" % years
	if years >= 2.0 / 12.0:
		return "%.0f months" % (years * 12.0)
	return "%.0f days" % (years * 365.25)


static func _thousands(v: float) -> String:
	var s := "%d" % int(round(v))
	var out := ""
	while s.length() > 3:
		out = "," + s.substr(s.length() - 3) + out
		s = s.substr(0, s.length() - 3)
	return s + out


func _draw() -> void:
	var font := get_theme_default_font()
	var fs := 11
	var plot := Rect2(34, 4, size.x - 72, size.y - 20)
	draw_rect(plot, Color(0, 0, 0, 0.25))
	for i in 4:
		var y := plot.position.y + plot.size.y * i / 3.0
		draw_line(Vector2(plot.position.x, y), Vector2(plot.end.x, y), GRID_COLOR)
	var n := _time.size()
	if n < 2:
		draw_string(font, Vector2(plot.position.x + 6, plot.position.y + 16), "Collecting history...",
			HORIZONTAL_ALIGNMENT_LEFT, -1, fs, TEXT_COLOR)
		return
	var t0 := _time[0]
	var t1 := _time[n - 1]
	var span := maxf(t1 - t0, 1e-9)
	# CO2 on a log axis, at least a factor of two tall so noise stays flat.
	var lo_c := INF
	var hi_c := -INF
	var lo_t := INF
	var hi_t := -INF
	for i in n:
		lo_c = minf(lo_c, _co2_ppm[i])
		hi_c = maxf(hi_c, _co2_ppm[i])
		lo_t = minf(lo_t, _temp[i])
		hi_t = maxf(hi_t, _temp[i])
	var llo := log(maxf(lo_c, 1e-3))
	var lhi := log(maxf(hi_c, 1e-3))
	var lmid := 0.5 * (llo + lhi)
	var lhalf := maxf(0.5 * (lhi - llo) * 1.1, 0.5 * log(2.0))
	var tmid := 0.5 * (lo_t + hi_t)
	var thalf := maxf(0.5 * (hi_t - lo_t) * 1.1, 2.0)
	var co2_pts := PackedVector2Array()
	var t_pts := PackedVector2Array()
	for i in n:
		var x := plot.position.x + plot.size.x * (_time[i] - t0) / span
		var yc := 0.5 - (log(maxf(_co2_ppm[i], 1e-3)) - lmid) / (2.0 * lhalf)
		var yt := 0.5 - (_temp[i] - tmid) / (2.0 * thalf)
		co2_pts.append(Vector2(x, plot.position.y + plot.size.y * yc))
		t_pts.append(Vector2(x, plot.position.y + plot.size.y * yt))
	draw_polyline(t_pts, TEMP_COLOR, 1.5, true)
	draw_polyline(co2_pts, CO2_COLOR, 1.5, true)
	# Axis labels: CO2 range on the left, temperature range on the right.
	draw_string(font, Vector2(0, plot.position.y + 10), "%.0f" % exp(lmid + lhalf), HORIZONTAL_ALIGNMENT_LEFT, -1, fs, CO2_COLOR)
	draw_string(font, Vector2(0, plot.end.y), "%.0f" % exp(lmid - lhalf), HORIZONTAL_ALIGNMENT_LEFT, -1, fs, CO2_COLOR)
	draw_string(font, Vector2(plot.end.x + 4, plot.position.y + 10), "%.1f°" % (tmid + thalf), HORIZONTAL_ALIGNMENT_LEFT, -1, fs, TEMP_COLOR)
	draw_string(font, Vector2(plot.end.x + 4, plot.end.y), "%.1f°" % (tmid - thalf), HORIZONTAL_ALIGNMENT_LEFT, -1, fs, TEMP_COLOR)
	draw_string(font, Vector2(plot.position.x, size.y - 2), "last " + format_span(span), HORIZONTAL_ALIGNMENT_LEFT, -1, fs, TEXT_COLOR)
	draw_string(font, Vector2(plot.end.x - 150, size.y - 2), "CO₂ ppm   °C", HORIZONTAL_ALIGNMENT_RIGHT, 150, fs, TEXT_COLOR)
