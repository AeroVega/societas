# In a watched world this is the Chronicle: the few moments of the record that mattered since time was
# last set going, gathered and ranked by the core (sim/digest.h). It changes at most every few seconds,
# however fast the years go; the record keeps all of it. Under management it is the news feed below.
#
# News That Scales: the live news feed. Lists headlines (events that crossed
# the world's bar, or touched a followed or recently acted-on place) alongside
# decade and regional summaries of smaller events. A click flies to the place;
# the game never moves the camera on its own.
class_name NewsFeed
extends PanelContainer

const WIDTH := 360
const MAX_VISIBLE := 12
const MOMENTS := 4           # the Chronicle's rows
const HOLD_MS := 4000        # and the least time between two changes of them while years pass
const LOOK_BACK := 30.0      # years told of a world just opened
const LEAST_BACK := 10.0     # and never fewer than this, so a short run still says something
const Watching := preload("res://scripts/ui/watching.gd")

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
var _title: Label
var _foot: Button
var _planet := -1
var _since := -1.0           # the year time was last set going
var _from := 0.0             # the year the rows tell from
var _was_paused := true
var _shown := []             # what the rows were last made from
var _next_ms := 0
var changes := 0             # how often the Chronicle's rows have changed (checks read it)


func setup(main_node: Node) -> void:
	main = main_node
	set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT)
	offset_left = 12
	offset_right = 12 + WIDTH
	offset_bottom = -96
	offset_top = -96 - 230
	grow_vertical = Control.GROW_DIRECTION_BEGIN
	GildedOrnament.decorate(self, "panel")
	_box = VBoxContainer.new()
	_box.add_theme_constant_override("separation", 4)
	add_child(_box)

	var head := HBoxContainer.new()
	_box.add_child(head)
	var title := Label.new()
	_title = title
	title.text = "News"
	title.add_theme_font_override("font", ShellTheme.heading_font())
	title.add_theme_color_override("font_color", ShellTheme.GOLD_TITLE)
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(title)
	_toggle = UiTheme.button("Hide", func():
		_collapsed = not _collapsed
		_toggle.text = "Show" if _collapsed else "Hide"
		_scroll.visible = not _collapsed
		_foot.visible = not _collapsed and main.observing()
		place(offset_left, _bottom))
	_toggle.focus_mode = Control.FOCUS_ALL
	head.add_child(_toggle)

	_scroll = ShellTheme.scroller()
	_scroll.size_flags_vertical = Control.SIZE_EXPAND_FILL
	_scroll.custom_minimum_size = Vector2(0, 170)
	_box.add_child(_scroll)

	_rows = VBoxContainer.new()
	_rows.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_rows.add_theme_constant_override("separation", 2)
	_scroll.add_child(_rows)

	_foot = UiTheme.button("", func(): main.history_panel.show_span(_from))
	_foot.flat = true
	_foot.focus_mode = Control.FOCUS_ALL
	_foot.clip_text = true
	_foot.alignment = HORIZONTAL_ALIGNMENT_LEFT
	ShellTheme.set_font_size(_foot, ShellTheme.SMALL)
	_foot.visible = false
	_box.add_child(_foot)
	visible = false


# Where it stands: its left edge, and its foot from the bottom of the window.
func place(left: float, bottom: float) -> void:
	_bottom = bottom
	var wide := roundf(WIDTH * clampf(ShellTheme.text_scale, 1.0, 1.18))
	offset_left = left
	offset_right = left + wide
	offset_bottom = bottom
	offset_top = bottom - (40.0 if _collapsed else roundf(230.0 * clampf(ShellTheme.text_scale, 1.0, 1.12)))


func reset() -> void:
	_last_key = -1
	_headline_followed.clear()
	_since = -1.0
	_shown = []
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
	var blocked: bool = not main.locked() or main.interface_hidden or UiMotion.is_shown(main.ledger_panel)
	var watched: bool = main.observing()
	if watched != (_title.text == "Chronicle"):
		_title.text = "Chronicle" if watched else "News"
		_foot.visible = watched and not _collapsed
		_last_key = -1
		_shown = []
		for c in _rows.get_children():
			c.queue_free()
	if news_key != _last_key and main.locked():
		_last_key = news_key
		_refresh()
	if watched and main.locked() and not main.jumping():
		_sync_chronicle(so)
	var show: bool = not blocked and not crowded and _rows.get_child_count() > 0
	if show != visible:
		visible = show


func _refresh() -> void:
	# The watched world's rows are _sync_chronicle's, which leaves them be while they are unchanged.
	if not main.observing():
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
	if main.observing():
		return
	for it in items.slice(0, MAX_VISIBLE):
		_rows.add_child(_make_row(it))


# The span told of starts when time is set going and reaches back at least LEAST_BACK years.
func _sync_chronicle(so: Dictionary) -> void:
	var now := float(main.state.get("era_years", 0.0))
	var paused: bool = main.state.get("paused", false)
	var planet := int(main.state.get("planet_serial", -1))
	var fresh := planet != _planet or _since < 0.0 or now < _since
	if fresh:
		_planet = planet
		_since = maxf(0.0, now - LOOK_BACK)
	elif _was_paused and not paused:
		_since = now
	var stopped := paused != _was_paused
	_was_paused = paused
	var from := maxf(0.0, minf(_since, now - LEAST_BACK))
	_from = from
	var ticks := Time.get_ticks_msec()
	var key := [int(so.get("record_key", 0)), so.get("follows", PackedInt32Array()), int(floor(from))]
	if not (fresh or stopped) and (ticks < _next_ms or (_shown.size() > 0 and _shown[0] == key)):
		return
	_next_ms = ticks + HOLD_MS
	var slow: bool = main.speed_years_per_second() < 0.25
	var told: Dictionary = main.sim.get_chronicle({"from_years": from, "min_weight": Watching.ALSO if slow else Watching.MATTERS,
		"by_weight": true, "limit": MOMENTS})
	var moments: Array = told.get("moments", [])
	moments.sort_custom(func(a, b): return [float(a.last_years), int(a.id)] > [float(b.last_years), int(b.id)])
	var word := Game.part2_year_word()
	var entries := int(told.get("span_entries", 0))
	_foot.text = "Since %s %d: %s · Read them" % [word, Game.part2_year(from), "nothing written" if entries == 0 else Part2Hud.count(entries, "entry", "entries")]
	var rows := moments.map(func(m): return [int(m.id), int(m.count), bool(m.followed)])
	var same: bool = _shown.size() > 1 and _shown[1] == rows
	_shown = [key, rows]
	if same and not fresh:
		return
	changes += 1
	for c in _rows.get_children():
		c.queue_free()
	if moments.is_empty():
		_rows.add_child(ShellPage.small("Nothing that changed much since %s %d." % [word, Game.part2_year(from)]))
		return
	for m in moments:
		_rows.add_child(_make_moment(m))


func _make_moment(m: Dictionary) -> Button:
	var mine := bool(m.get("followed", false))
	var told := Watching.title_of(m)
	var btn := Button.new()
	btn.flat = true
	btn.focus_mode = Control.FOCUS_ALL
	ShellTheme.let_go(btn)
	btn.alignment = HORIZONTAL_ALIGNMENT_LEFT
	btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	btn.clip_text = true
	btn.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	ShellTheme.set_font_size(btn, ShellTheme.SMALL)
	btn.text = "%s%d  %s%s" % ["★ " if mine else "", Game.part2_year(float(m.last_years)), told, Watching.and_more(m)]
	btn.add_theme_color_override("font_color", ShellTheme.GOLD_TITLE if mine else UiTheme.TEXT)
	btn.tooltip_text = "%s\n%s%s%s\nClick to go there and read it." % [told, Watching.years_of(m), " · Followed" if mine else "", Watching.and_more(m)]
	btn.pressed.connect(func(): main.visit_moment(m))
	return btn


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
	btn.focus_mode = Control.FOCUS_ALL
	ShellTheme.let_go(btn)
	btn.alignment = HORIZONTAL_ALIGNMENT_LEFT
	btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	btn.clip_text = true
	btn.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	ShellTheme.set_font_size(btn, ShellTheme.BODY if is_headline else ShellTheme.SMALL)

	var yr := int(floor(float(it.get("years", 0.0)))) + 1
	var prefix := "★ " if is_followed else ("● " if is_headline else ("▪ " if is_summary else "· "))
	var told := String(it.get("title", "")) if main.managing() else Watching.title_of(it)
	btn.text = "%s%d  %s" % [prefix, yr, told]

	var tint: Color = pin[2] if is_headline else (UiTheme.TEXT if is_summary else UiTheme.MUTED)
	btn.add_theme_color_override("font_color", tint)
	btn.add_theme_color_override("font_hover_color", UiTheme.TEXT)

	var tip_parts: Array = [told]
	var meta: Array = []
	if is_headline:
		meta.append("Headline" + (" (paused)" if bool(it.get("paused", false)) else " (slowed)"))
	elif is_summary:
		meta.append("Summary of %s" % Part2Hud.count(int(it.get("count", 1)), "event"))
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
				if it.has("bridge"):
					main.travel.to_crossing(it["bridge"], "The bridge")
				else:
					main.travel.to(dir))
	btn.tooltip_text = "\n".join(tip_parts)
	return btn
