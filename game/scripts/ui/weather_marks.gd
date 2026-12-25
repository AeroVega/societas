# From high up a cast's weather is not drawn (AirView.WEATHER_KM): a small mark on the map says where one
# is at work, what it is and how long it lasts, and fades in as the weather itself fades out.
extends Control

const INK := Color("101b29")
var view: SocietyView
var _casts := []
var _key := ""
var _anchors := PackedVector3Array()
var _on := 0.0


func setup(society: SocietyView) -> void:
	view = society
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	hide()


# `quiet`: the map shows a weather transfer already, with its own words.
func sync(quiet: bool) -> void:
	_casts = view.main.state.get("society", {}).get("events", []).filter(func(e): return e["player"])
	_on = 0.0 if quiet or _casts.is_empty() else 1.0 - view.main.air.weather_on()
	visible = _on > 0.01
	if not visible:
		return
	var near: bool = view.main.region_view.close
	var key := "%s|%s|%.4f" % [_casts.map(func(e): return e["id"]), near, view._exaggeration()]
	if key != _key:
		_key = key
		var steps := PackedVector3Array()
		for e in _casts:
			steps.append(e["direction"])
		var known := view._known()
		_anchors = view.main.sim.surface_points(known[0], known[1], steps, view._exaggeration(), near)
	queue_redraw()


func _tool(e: Dictionary) -> int:
	return view.main.WEATHER_SLOTS.find(int(e["tool"]))


func words(e: Dictionary, now: float) -> String:
	return "%s · %s left" % [view.main.tool_name(_tool(e)), Part2Hud.span(maxf(float(e["end_years"]) - now, 0.0))]


func _draw() -> void:
	var camera := get_viewport().get_camera_3d()
	if camera == null or _anchors.size() != _casts.size():
		return
	var font := get_theme_default_font()
	var now := float(view.main.state.get("era_years", 0.0))
	for i in _casts.size():
		var at := view._screen_point(camera, _anchors[i])
		if not Rect2(Vector2.ZERO, size).has_point(at):
			continue
		var e: Dictionary = _casts[i]
		var line := words(e, now)
		var w := font.get_string_size(line, HORIZONTAL_ALIGNMENT_LEFT, -1, 13).x + 40.0
		var rect := Rect2(at + Vector2(-w * 0.5, -88.0), Vector2(w, 24.0))
		draw_line(at, Vector2(at.x, rect.end.y), Color(INK, 0.9 * _on), 3.0)
		draw_circle(at, 5.0, Color(INK, 0.9 * _on), true, -1, true)
		draw_circle(at, 3.0, Color(UiTheme.TEXT, _on), true, -1, true)
		draw_rect(rect, Color(INK, 0.9 * _on))
		UiIcons.draw(self, Part2Hud.TOOL_ICONS[_tool(e)], Rect2(rect.position + Vector2(8, 4), Vector2(16, 16)), Color(UiTheme.TEXT, _on))
		draw_string(font, rect.position + Vector2(30, 17), line, HORIZONTAL_ALIGNMENT_LEFT, -1, 13, Color(UiTheme.TEXT, _on))
