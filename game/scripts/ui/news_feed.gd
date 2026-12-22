# News That Scales: the live news feed. Lists headlines (events that crossed
# the world's bar, or touched a followed or recently acted-on place) alongside
# decade and regional summaries of smaller events. A click flies to the place;
# the game never moves the camera on its own.
class_name NewsFeed
extends PanelContainer

const WIDTH := 360
const MAX_VISIBLE := 12

var main: Node
var _box: VBoxContainer
var _scroll: ScrollContainer
var _rows: VBoxContainer
var _toggle: Button
var _collapsed := false
var crowded := false      # whole-game UI: the left edge is full, so the news waits
var _bottom := -96.0
var _last_key := -1
var _headline_followed := {}  # "kind:id" -> years of latest headline


func setup(main_node: Node) -> void:
	main = main_node
	set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT)
	offset_left = 12
	offset_right = 12 + WIDTH
	offset_bottom = -96
	offset_top = -96 - 230
	grow_vertical = Control.GROW_DIRECTION_BEGIN
	var bg := StyleBoxFlat.new()
	bg.bg_color = Color(UiTheme.PANEL_SOLID.r, UiTheme.PANEL_SOLID.g, UiTheme.PANEL_SOLID.b, 0.88)
	bg.set_corner_radius_all(8)
	bg.set_content_margin_all(8)
	add_theme_stylebox_override("panel", bg)

	_box = VBoxContainer.new()
	_box.add_theme_constant_override("separation", 4)
	add_child(_box)

	var head := HBoxContainer.new()
	_box.add_child(head)
	head.add_child(UiIcons.view("bell", 15, UiTheme.ACCENT))
	var title := Label.new()
	title.text = "News"
	title.add_theme_color_override("font_color", UiTheme.ACCENT)
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(title)
	var record_btn := UiTheme.button("Record", func():
		if main.history_panel:
			main.history_panel.toggle())
	record_btn.focus_mode = Control.FOCUS_NONE
	record_btn.tooltip_text = "Open the full record (everything is kept there)."
	head.add_child(record_btn)
	_toggle = UiTheme.button("Hide", func():
		_collapsed = not _collapsed
		_toggle.text = "Show" if _collapsed else "Hide"
		_scroll.visible = not _collapsed
		place(offset_left, _bottom))
	_toggle.focus_mode = Control.FOCUS_NONE
	head.add_child(_toggle)

	_scroll = ScrollContainer.new()
	_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_scroll.custom_minimum_size = Vector2(0, 170)
	_box.add_child(_scroll)

	_rows = VBoxContainer.new()
	_rows.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_rows.add_theme_constant_override("separation", 2)
	_scroll.add_child(_rows)
	visible = false


# Where it stands: its left edge, and its foot from the bottom of the window.
func place(left: float, bottom: float) -> void:
	_bottom = bottom
	offset_left = left
	offset_right = left + WIDTH
	offset_bottom = bottom
	offset_top = bottom - (40.0 if _collapsed else 230.0)


func reset() -> void:
	_last_key = -1
	_headline_followed.clear()
	for c in _rows.get_children():
		c.queue_free()
	visible = false


func has_recent_news(follow_kind: int, id: int, now_years: float) -> bool:
	var k := "%d:%d" % [follow_kind, id]
	return _headline_followed.has(k) and now_years - float(_headline_followed[k]) <= 12.0


func _process(_delta: float) -> void:
	if main == null or main.sim == null:
		return
	var so: Dictionary = main.state.get("society", {})
	var news_key := int(so.get("news_key", 0))
	var blocked: bool = not main.locked() or main.interface_hidden \
		or UiMotion.is_shown(main.history_panel) \
		or UiMotion.is_shown(main.chronicles_panel) \
		or UiMotion.is_shown(main.ledger_panel) \
		or (main.ui and main.ui.part2.readings_open())
	if news_key != _last_key and main.locked():
		_last_key = news_key
		_refresh()
	var show: bool = not blocked and not (crowded and main.ui.shell.active) and _rows.get_child_count() > 0
	if show != visible:
		visible = show


func _refresh() -> void:
	for c in _rows.get_children():
		c.queue_free()
	_headline_followed.clear()
	var items: Array = main.sim.get_news_feed()
	for it in items:
		if int(it.get("tier", 1)) == 2 and bool(it.get("followed", false)):
			var yr := float(it.get("years", 0.0))
			var gid := int(it.get("group_id", -1))
			var pid := int(it.get("people_id", -1))
			if gid >= 0:
				var gk := "1:%d" % gid
				_headline_followed[gk] = maxf(yr, float(_headline_followed.get(gk, -1e9)))
			if pid >= 0:
				var pk := "0:%d" % pid
				_headline_followed[pk] = maxf(yr, float(_headline_followed.get(pk, -1e9)))
	for it in items.slice(0, MAX_VISIBLE):
		_rows.add_child(_make_row(it))


func _make_row(it: Dictionary) -> Control:
	var pins: Array = main.ui.INTERRUPT_PINS if main and main.ui else []
	var kind := clampi(int(it.get("kind", 0)), 0, maxi(0, pins.size() - 1))
	var pin: Array = pins[kind] if not pins.is_empty() else ["bell", "News", UiTheme.ACCENT]
	var tier := int(it.get("tier", 1))
	var is_headline := tier == 2
	var is_summary := bool(it.get("summary", false))
	var is_followed := bool(it.get("followed", false))
	var is_acted := bool(it.get("acted", false))

	var btn := Button.new()
	btn.flat = true
	btn.focus_mode = Control.FOCUS_NONE
	btn.alignment = HORIZONTAL_ALIGNMENT_LEFT
	btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	btn.clip_text = true
	btn.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE - (1 if is_headline else 2))

	var yr := int(floor(float(it.get("years", 0.0)))) + 1
	var prefix := "★ " if is_followed else ("● " if is_headline else ("▪ " if is_summary else "· "))
	btn.text = "%sy%d  %s" % [prefix, yr, String(it.get("title", ""))]

	var tint: Color = pin[2] if is_headline else (UiTheme.TEXT if is_summary else UiTheme.MUTED)
	btn.add_theme_color_override("font_color", tint)
	btn.add_theme_color_override("font_hover_color", UiTheme.TEXT)

	var tip_parts: Array = [String(it.get("title", ""))]
	var meta: Array = []
	if is_headline:
		meta.append("Headline" + (" (paused)" if bool(it.get("paused", false)) else " (slowed)"))
	elif is_summary:
		meta.append("Summary of %d events" % int(it.get("count", 1)))
	else:
		meta.append("Feed")
	if is_followed:
		meta.append("Followed")
	if is_acted:
		meta.append("Near your act")
	if float(it.get("people", 0.0)) >= 1.0:
		meta.append("%s people" % Part2Hud.short_number(float(it.get("people", 0.0))))
	tip_parts.append(" · ".join(meta))
	if bool(it.get("has_place", false)):
		tip_parts.append("Click to look there.")
		var dir: Vector3 = it.get("direction", Vector3.ZERO)
		btn.pressed.connect(func():
			if dir != Vector3.ZERO:
				main.show_problem(dir))
	btn.tooltip_text = "\n".join(tip_parts)
	return btn
