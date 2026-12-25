# Sprint 7 (Read the World): interactive annual society charts.
# Draws up to nine metrics over the world's history with hover crosshairs,
# click-to-pin inspection, player act markers on the timeline, optional
# comparison against one people or place, and explicit naming of the settlement
# that sets the lowest food reserve.
extends Control

signal point_changed(info: Dictionary)

enum Metric {
	POPULATION = 0,
	BIRTHS_DEATHS = 1,
	FOOD_FLOW = 2,
	RESERVES = 3,
	SETTLEMENTS = 4,
	TRADE = 5,
	PRACTICES = 6,
	LAND_FARMED = 7,
	FOREST_LEFT = 8,
}

const METRIC_NAMES := [
	"Population",
	"Births and deaths",
	"Food made and eaten",
	"Food reserves",
	"Settlements by size",
	"Trade",
	"Practices",
	"Land farmed",
	"Forest left",
]

const METRIC_DESCRIPTIONS := [
	"Total people in the known world over time.",
	"Annual births (green) and deaths from hunger, plague or conflict (orange).",
	"Food produced each year (green) alongside food eaten (blue), in person-years.",
	"Average food reserves across all people (blue) and the lowest settlement reserve (orange), in months. Hover or click any year to see which place had the lowest reserve.",
	"Count of living bands & camps, villages, towns and cities.",
	"Total goods carried along open trade routes each year.",
	"Distinct practices known anywhere in the world (amber) and average per settled place (blue).",
	"Effective farmland districts worked across all farming settlements.",
	"Share of original natural forest remaining across known land.",
]

const COL_A := Color(0.96, 0.76, 0.42)       # amber (primary)
const COL_B := Color(0.55, 0.82, 1.0)        # sky blue (secondary)
const COL_GAIN := Color(0.50, 0.88, 0.62)    # green (births / food made / forest)
const COL_LOSS := Color(0.98, 0.46, 0.34)    # coral/orange (deaths / lowest reserve)
const COL_CITY := Color(0.86, 0.62, 1.0)     # violet (cities)
const COL_COMPARE := Color(0.45, 0.92, 0.95) # cyan (compared people or place)
const COL_ACT := Color(1.0, 0.82, 0.38)      # gold (player act marker)

var _history: Dictionary = {}
var _metric := Metric.POPULATION
var _compare_kind := ""       # "", "people", "place"
var _compare_id := -1
var _compare_name := ""
var _show_acts := true
var _hover_idx := -1
var _pinned_idx := -1
var _plot_rect := Rect2()
var _x_y0 := 0.0
var _x_y1 := 0.0


func _ready() -> void:
	custom_minimum_size = Vector2(0, 320)
	mouse_filter = Control.MOUSE_FILTER_STOP
	mouse_exited.connect(func():
		_hover_idx = -1
		_emit_point()
		queue_redraw())


# Kept compatible with the older two-argument signature as well as the rich API.
func set_history(history: Dictionary, food_or_metric = 0) -> void:
	_history = history
	if food_or_metric is bool:
		_metric = Metric.RESERVES if food_or_metric else Metric.POPULATION
	else:
		_metric = clampi(int(food_or_metric), 0, METRIC_NAMES.size() - 1)
	var n := _years().size()
	if _pinned_idx >= n:
		_pinned_idx = -1
	if _hover_idx >= n:
		_hover_idx = -1
	_emit_point()
	queue_redraw()


func set_metric(metric: int) -> void:
	_metric = clampi(metric, 0, METRIC_NAMES.size() - 1)
	_emit_point()
	queue_redraw()


func set_comparison(kind: String, id: int, label: String) -> void:
	_compare_kind = kind
	_compare_id = id
	_compare_name = label
	_emit_point()
	queue_redraw()


func set_show_acts(show: bool) -> void:
	_show_acts = show
	_emit_point()
	queue_redraw()


func clear_pin() -> void:
	if _pinned_idx != -1:
		_pinned_idx = -1
		_emit_point()
		queue_redraw()


func active_index() -> int:
	var n := _years().size()
	if n == 0:
		return -1
	if _hover_idx >= 0 and _hover_idx < n:
		return _hover_idx
	if _pinned_idx >= 0 and _pinned_idx < n:
		return _pinned_idx
	return n - 1


func _years() -> PackedFloat64Array:
	return _history.get("years", PackedFloat64Array())


func _detailed() -> PackedInt32Array:
	return _history.get("detailed", PackedInt32Array())


func _is_detailed(i: int) -> bool:
	var det := _detailed()
	return i >= 0 and i < det.size() and det[i] != 0


func _metric_needs_detail() -> bool:
	return _metric in [Metric.BIRTHS_DEATHS, Metric.FOOD_FLOW, Metric.SETTLEMENTS, Metric.TRADE, Metric.PRACTICES, Metric.LAND_FARMED, Metric.FOREST_LEFT]


func _series_defs() -> Array:
	match _metric:
		Metric.POPULATION:
			return [{"key": "population", "label": "World population", "colour": COL_A, "scale": 1.0, "unit": "people"}]
		Metric.BIRTHS_DEATHS:
			return [
				{"key": "births", "label": "Births / yr", "colour": COL_GAIN, "scale": 1.0, "unit": "people/yr", "detail": true},
				{"key": "deaths", "label": "Deaths / yr", "colour": COL_LOSS, "scale": 1.0, "unit": "people/yr", "detail": true},
			]
		Metric.FOOD_FLOW:
			return [
				{"key": "food_made", "label": "Food made", "colour": COL_GAIN, "scale": 1.0, "unit": "person-yr", "detail": true},
				{"key": "food_eaten", "label": "Food eaten", "colour": COL_B, "scale": 1.0, "unit": "person-yr", "detail": true},
			]
		Metric.RESERVES:
			return [
				{"key": "reserves_avg", "label": "World average", "colour": COL_B, "scale": 12.0, "unit": "mo", "detail": true},
				{"key": "poorest", "label": "Lowest settlement", "colour": COL_LOSS, "scale": 12.0, "unit": "mo"},
			]
		Metric.SETTLEMENTS:
			return [
				{"key": "villages", "label": "Villages", "colour": COL_A, "scale": 1.0, "unit": "", "detail": true},
				{"key": "bands", "label": "Bands & camps", "colour": COL_B, "scale": 1.0, "unit": "", "detail": true},
				{"key": "towns", "label": "Towns", "colour": COL_GAIN, "scale": 1.0, "unit": "", "detail": true},
				{"key": "cities", "label": "Cities", "colour": COL_CITY, "scale": 1.0, "unit": "", "detail": true},
			]
		Metric.TRADE:
			return [{"key": "trade", "label": "Goods carried / yr", "colour": COL_A, "scale": 1.0, "unit": "goods/yr", "detail": true}]
		Metric.PRACTICES:
			return [
				{"key": "practices_world", "label": "Known in world", "colour": COL_A, "scale": 1.0, "unit": "", "detail": true},
				{"key": "practices_avg", "label": "Avg per settlement", "colour": COL_B, "scale": 1.0, "unit": "", "detail": true},
			]
		Metric.LAND_FARMED:
			return [{"key": "farmed_cells", "label": "Farmed districts", "colour": COL_GAIN, "scale": 1.0, "unit": "districts", "detail": true}]
		Metric.FOREST_LEFT:
			return [{"key": "forest_left", "label": "Forest remaining", "colour": COL_GAIN, "scale": 100.0, "unit": "%", "detail": true}]
	return []


func _compare_field() -> Dictionary:
	if _compare_kind == "" or _compare_id < 0:
		return {}
	var bag: Dictionary = _history.get("compare_peoples" if _compare_kind == "people" else "compare_places", {})
	var data: Dictionary = bag.get(_compare_id, {})
	if data.is_empty():
		return {}
	match _metric:
		Metric.POPULATION:
			return {"data": data, "field": "population", "scale": 1.0, "unit": "people", "same_axis": false}
		Metric.FOOD_FLOW:
			return {"data": data, "field": "food_made", "scale": 1.0, "unit": "person-yr", "same_axis": false}
		Metric.RESERVES:
			return {"data": data, "field": "food_year", "scale": 12.0, "unit": "mo", "same_axis": true}
		Metric.TRADE:
			return {"data": data, "field": "trade", "scale": 1.0, "unit": "goods/yr", "same_axis": false}
		Metric.PRACTICES:
			return {"data": data, "field": "practices", "scale": 1.0, "unit": "", "same_axis": true}
	return {}


func _val(key: String, i: int) -> float:
	var arr = _history.get(key)
	if arr == null or i < 0 or i >= arr.size():
		return 0.0
	return float(arr[i])


func _gui_input(event: InputEvent) -> void:
	var yrs := _years()
	if yrs.is_empty():
		return
	if event is InputEventMouseMotion:
		var idx := _index_at_x(event.position.x)
		if idx != _hover_idx:
			_hover_idx = idx
			_emit_point()
			queue_redraw()
	elif event is InputEventMouseButton and event.pressed:
		if event.button_index == MOUSE_BUTTON_LEFT and _plot_rect.has_point(event.position):
			var idx := _index_at_x(event.position.x)
			_pinned_idx = -1 if idx == _pinned_idx else idx
			_emit_point()
			queue_redraw()
			accept_event()
		elif event.button_index == MOUSE_BUTTON_RIGHT and _pinned_idx >= 0:
			_pinned_idx = -1
			_emit_point()
			queue_redraw()
			accept_event()


func _index_at_x(x: float) -> int:
	var yrs := _years()
	if yrs.is_empty() or _plot_rect.size.x <= 1.0:
		return -1
	if yrs.size() == 1:
		return 0
	var y0 := _x_y0 if _x_y1 > _x_y0 else yrs[0]
	var y1 := _x_y1 if _x_y1 > _x_y0 else yrs[-1]
	var t := clampf((x - _plot_rect.position.x) / _plot_rect.size.x, 0.0, 1.0)
	var target := lerpf(y0, y1, t)
	var best := 0
	var best_d := absf(yrs[0] - target)
	for i in range(1, yrs.size()):
		var d := absf(yrs[i] - target)
		if d < best_d:
			best_d = d
			best = i
	return best


func _nice_ceil(v: float) -> float:
	if v <= 0.0:
		return 1.0
	if _metric == Metric.FOREST_LEFT:
		return 100.0
	if _metric == Metric.PRACTICES:
		return maxf(ceilf(v / 2.0) * 2.0, 4.0)
	if _metric == Metric.RESERVES:
		return maxf(ceilf(v / 6.0) * 6.0, 18.0)
	var mag := pow(10.0, floorf(log(v) / log(10.0)))
	var norm := v / mag
	var step := 1.0 if norm <= 1.0 else (2.0 if norm <= 2.0 else (2.5 if norm <= 2.5 else (5.0 if norm <= 5.0 else 10.0)))
	return step * mag


func _format_val(v: float, unit: String) -> String:
	match unit:
		"mo":
			return "%.1f mo" % v
		"%":
			return "%.0f%%" % v
		"districts":
			return "%.1f" % v if v < 20.0 else Part2Hud.short_number(v)
		"people", "people/yr", "goods/yr", "person-yr":
			return Part2Hud.short_number(v)
	return str(roundi(v)) if absf(v - roundf(v)) < 0.05 else "%.1f" % v


func _draw() -> void:
	var font := get_theme_default_font()
	var bold := ShellTheme.bold()
	var fs := ShellTheme.px(ShellTheme.MIN_FONT)
	var defs := _series_defs()
	var cmp := _compare_field()
	var right_pad := 66.0 if (not cmp.is_empty() and not cmp.same_axis) else 18.0
	var left_pad := 66.0
	var top_pad := 34.0
	var bottom_pad := 34.0
	_plot_rect = Rect2(left_pad, top_pad, maxf(size.x - left_pad - right_pad, 60.0), maxf(size.y - top_pad - bottom_pad, 80.0))
	draw_rect(_plot_rect, Color(0.028, 0.022, 0.017, 0.54))
	draw_rect(_plot_rect, Color(UiTheme.ACCENT, 0.26), false, 1.0)

	# Legend bar at top.
	var lx := left_pad
	for s in defs:
		draw_line(Vector2(lx, 15), Vector2(lx + 16, 15), s.colour, 3.0, true)
		var w := font.get_string_size(s.label, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
		draw_string(font, Vector2(lx + 22, 15 + font.get_ascent(fs) * 0.35), s.label, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, ShellTheme.TEXT)
		lx += 22.0 + w + 18.0
	if not cmp.is_empty():
		draw_line(Vector2(lx, 15), Vector2(lx + 16, 15), COL_COMPARE, 2.5, true)
		var clabel := _compare_name
		draw_string(font, Vector2(lx + 22, 15 + font.get_ascent(fs) * 0.35), clabel, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, COL_COMPARE)

	var yrs := _years()
	if yrs.is_empty():
		draw_string(font, _plot_rect.position + Vector2(14, 34), "Waiting for the first annual sample.", HORIZONTAL_ALIGNMENT_LEFT, -1, fs, ShellTheme.MUTED)
		return

	# Check how many distinct years have valid points for this metric.
	var valid_years := 0
	var first_valid_i := -1
	var high := 0.0
	for i in yrs.size():
		var year_has := false
		for s in defs:
			if s.get("detail", false) and not _is_detailed(i):
				continue
			year_has = true
			high = maxf(high, _val(s.key, i) * float(s.scale))
		if year_has:
			if first_valid_i < 0:
				first_valid_i = i
			valid_years += 1
	if not cmp.is_empty() and cmp.same_axis:
		var cvals: PackedFloat64Array = cmp.data[cmp.field]
		for v in cvals:
			high = maxf(high, v * float(cmp.scale))
	high = _nice_ceil(high)

	var y0 := yrs[first_valid_i] if (_metric_needs_detail() and first_valid_i > 0 and valid_years >= 2) else yrs[0]
	var y1 := yrs[-1]
	_x_y0 = y0
	_x_y1 = y1
	var span := maxf(y1 - y0, 1.0)
	var x_of := func(yr: float) -> float:
		if yrs.size() == 1 or (y1 - y0) <= 1e-6:
			return _plot_rect.position.x + _plot_rect.size.x * 0.5
		return lerpf(_plot_rect.position.x, _plot_rect.end.x, clampf((yr - y0) / span, 0.0, 1.0))
	var y_of := func(val: float, max_v: float) -> float:
		return lerpf(_plot_rect.end.y, _plot_rect.position.y, clampf(val / maxf(max_v, 1e-6), 0.0, 1.0))

	# Horizontal grid lines and left Y axis labels.
	var unit0 := String(defs[0].unit) if not defs.is_empty() else ""
	for i in 5:
		var t := float(i) / 4.0
		var y := lerpf(_plot_rect.end.y, _plot_rect.position.y, t)
		draw_line(Vector2(_plot_rect.position.x, y), Vector2(_plot_rect.end.x, y), Color(UiTheme.ACCENT, 0.11 if i > 0 else 0.22))
		var lbl := _format_val(t * high, unit0)
		var tw := font.get_string_size(lbl, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
		draw_string(font, Vector2(_plot_rect.position.x - tw - 8.0, y + font.get_ascent(fs) * 0.35), lbl, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, ShellTheme.MUTED)

	# Vertical year grid ticks.
	var x_ticks := 5 if _plot_rect.size.x > 460.0 else 3
	for i in x_ticks:
		var t := float(i) / float(maxi(x_ticks - 1, 1))
		var yr := lerpf(y0, y1, t)
		var x := lerpf(_plot_rect.position.x, _plot_rect.end.x, t)
		if i > 0 and i < x_ticks - 1:
			draw_line(Vector2(x, _plot_rect.position.y), Vector2(x, _plot_rect.end.y), Color(UiTheme.ACCENT, 0.07))
		var lbl := "Yr %d" % Game.part2_year(yr)
		var tw := font.get_string_size(lbl, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
		var lx_pos := clampf(x - tw * 0.5, _plot_rect.position.x, _plot_rect.end.x - tw)
		draw_string(font, Vector2(lx_pos, _plot_rect.end.y + fs + 6.0), lbl, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, ShellTheme.MUTED)

	# Player act markers on the timeline.
	if _show_acts:
		for act in _history.get("acts", []):
			var ay := float(act.get("years", -1e9))
			if ay < y0 - 0.5 or ay > y1 + 0.5:
				continue
			var ax: float = x_of.call(ay)
			draw_dashed_line(Vector2(ax, _plot_rect.position.y + 4.0), Vector2(ax, _plot_rect.end.y), Color(COL_ACT, 0.35), 1.2, 4.0)
			var top := Vector2(ax, _plot_rect.position.y + 2.0)
			var diamond := PackedVector2Array([top + Vector2(0, -4), top + Vector2(4, 0), top + Vector2(0, 4), top + Vector2(-4, 0)])
			draw_colored_polygon(diamond, COL_ACT)

	# World series curves.
	for s in defs:
		var req_det: bool = s.get("detail", false)
		var pts := PackedVector2Array()
		for i in yrs.size():
			if req_det and not _is_detailed(i):
				continue
			var p := Vector2(x_of.call(yrs[i]), y_of.call(_val(s.key, i) * float(s.scale), high))
			pts.append(p)
		if pts.size() >= 2:
			draw_polyline(pts, s.colour, 2.4, true)
		elif pts.size() == 1:
			draw_circle(pts[0], 4.5, s.colour)

	# Comparison series curve (people or place).
	var cmp_high := high
	if not cmp.is_empty():
		var cyrs: PackedFloat64Array = cmp.data["years"]
		var cvals: PackedFloat64Array = cmp.data[cmp.field]
		if not cmp.same_axis:
			var ch := 0.0
			for v in cvals:
				ch = maxf(ch, v * float(cmp.scale))
			cmp_high = _nice_ceil(ch)
			# Right Y-axis labels in comparison colour.
			for i in 5:
				var t := float(i) / 4.0
				var y := lerpf(_plot_rect.end.y, _plot_rect.position.y, t)
				var lbl := _format_val(t * cmp_high, String(cmp.unit))
				draw_string(font, Vector2(_plot_rect.end.x + 8.0, y + font.get_ascent(fs) * 0.35), lbl, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, COL_COMPARE)
		var cpts := PackedVector2Array()
		for i in mini(cyrs.size(), cvals.size()):
			if cyrs[i] < y0 - 0.5 or cyrs[i] > y1 + 0.5:
				continue
			cpts.append(Vector2(x_of.call(cyrs[i]), y_of.call(cvals[i] * float(cmp.scale), cmp_high)))
		if cpts.size() >= 2:
			for i in cpts.size() - 1:
				draw_dashed_line(cpts[i], cpts[i + 1], COL_COMPARE, 2.2, 6.0)
		elif cpts.size() == 1:
			draw_circle(cpts[0], 4.5, COL_COMPARE)

	# Hover or pinned crosshair + highlighted data dots.
	var ai := active_index()
	if ai >= 0 and ai < yrs.size():
		var ax: float = x_of.call(yrs[ai])
		var pinned := _pinned_idx == ai and _hover_idx < 0
		draw_line(Vector2(ax, _plot_rect.position.y), Vector2(ax, _plot_rect.end.y),
			Color(COL_A if pinned else Color.WHITE, 0.55 if pinned else 0.38), 1.5)
		for s in defs:
			if s.get("detail", false) and not _is_detailed(ai):
				continue
			var pt := Vector2(ax, y_of.call(_val(s.key, ai) * float(s.scale), high))
			draw_circle(pt, 5.5, Color(0.052, 0.041, 0.033, 0.95))
			draw_circle(pt, 4.0, s.colour)
		if not cmp.is_empty():
			var cv := _compare_value_near(cmp, yrs[ai])
			if cv.has("value"):
				var cpt := Vector2(ax, y_of.call(float(cv.value) * float(cmp.scale), cmp_high))
				draw_circle(cpt, 5.5, Color(0.052, 0.041, 0.033, 0.95))
				draw_circle(cpt, 4.0, COL_COMPARE)
		# Small year pill at top of crosshair when hovering or pinned.
		if _hover_idx >= 0 or _pinned_idx >= 0:
			var tag := "Year %d%s" % [Game.part2_year(yrs[ai]), " (pinned)" if _pinned_idx == ai else ""]
			var tw := bold.get_string_size(tag, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x + 14.0
			var tx := ax - tw * 0.5
			if ax + tw * 0.5 > _plot_rect.end.x - 4.0:
				tx = ax - tw - 12.0
			elif ax - tw * 0.5 < _plot_rect.position.x + 4.0:
				tx = ax + 12.0
			tx = clampf(tx, _plot_rect.position.x + 2.0, _plot_rect.end.x - tw - 2.0)
			var pill := Rect2(tx, _plot_rect.position.y + 6.0, tw, fs + 8.0)
			draw_rect(pill, Color(0.056, 0.046, 0.037, 0.95))
			draw_rect(pill, Color(UiTheme.ACCENT, 0.70), false, 1.0)
			draw_string(bold, Vector2(pill.position.x + 7.0, pill.position.y + fs + 1.0), tag, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, ShellTheme.TEXT)

	if valid_years <= 1 and _metric_needs_detail():
		var msg := ("Detailed history begins in year %d on this older save — let time pass to see the curve." % Game.part2_year(yrs[first_valid_i])) if first_valid_i > 0 else "Let time pass to build a multi-year curve (current value shown)."
		var mw := font.get_string_size(msg, HORIZONTAL_ALIGNMENT_LEFT, -1, fs).x
		if mw <= _plot_rect.size.x - 20.0:
			draw_string(font, Vector2(_plot_rect.position.x + 12.0, _plot_rect.end.y - 12.0), msg, HORIZONTAL_ALIGNMENT_LEFT, -1, fs, ShellTheme.MUTED)
		else:
			draw_string(font, Vector2(_plot_rect.position.x + 12.0, _plot_rect.end.y - 12.0), "Detailed history begins in year %d on this save." % Game.part2_year(yrs[maxi(first_valid_i, 0)]), HORIZONTAL_ALIGNMENT_LEFT, -1, fs, ShellTheme.MUTED)


func _compare_value_near(cmp: Dictionary, target_yr: float) -> Dictionary:
	var cyrs: PackedFloat64Array = cmp.data["years"]
	var cvals: PackedFloat64Array = cmp.data[cmp.field]
	var best := -1
	var best_d := 1.5
	for i in mini(cyrs.size(), cvals.size()):
		var d := absf(cyrs[i] - target_yr)
		if d <= best_d:
			best_d = d
			best = i
	return {"value": cvals[best], "years": cyrs[best]} if best >= 0 else {}


func _emit_point() -> void:
	var yrs := _years()
	var ai := active_index()
	if ai < 0 or ai >= yrs.size():
		point_changed.emit({})
		return
	var yr := yrs[ai]
	var defs := _series_defs()
	var values := []
	for s in defs:
		if s.get("detail", false) and not _is_detailed(ai):
			continue
		var v := _val(s.key, ai) * float(s.scale)
		values.append({"label": s.label, "text": _format_val(v, String(s.unit)), "colour": s.colour})
	var cmp := _compare_field()
	var cmp_text := ""
	if not cmp.is_empty():
		var cv := _compare_value_near(cmp, yr)
		if cv.has("value"):
			cmp_text = "%s: %s" % [_compare_name, _format_val(float(cv.value) * float(cmp.scale), String(cmp.unit))]
	var pnames: PackedStringArray = _history.get("poorest_name", PackedStringArray())
	var pgroups: PackedInt32Array = _history.get("poorest_group", PackedInt32Array())
	var pname := String(pnames[ai]) if ai < pnames.size() else ""
	var pgroup := int(pgroups[ai]) if ai < pgroups.size() else -1
	var near_acts := []
	if _show_acts:
		for act in _history.get("acts", []):
			if absf(float(act.get("years", -1e9)) - yr) <= 2.5:
				near_acts.append(act)
	point_changed.emit({
		"index": ai,
		"pinned": _pinned_idx == ai,
		"hovering": _hover_idx == ai,
		"years": yr,
		"year_num": Game.part2_year(yr),
		"values": values,
		"compare": cmp_text,
		"poorest_months": _val("poorest", ai) * 12.0,
		"poorest_name": pname,
		"poorest_group": pgroup,
		"acts": near_acts,
	})
