# Whole-game UI, stage 1: the shell the game is played through. A bar along the
# top holds what is always true (the mode, what the player can spend, time, the
# generation) and one workspace on the right follows what is selected on the
# map. Going from a town to its trade route to its partner is a trail; Back
# walks it, and puts the view back where it was at each step.
#
# Stage 1: Chronicles only. The shell takes the time controls and the map-layer
# menu from the HUD while it is active and gives them back when it is not, so
# every other mode keeps the interface it had. The panels not moved here yet
# (Acumen, Challenges, the Flame, the Record...) open where the workspace
# stands, and it returns when they close.
class_name GameShell
extends Control

const PAGES := {
	"place": preload("res://scripts/ui/shell/place_page.gd"),
	"route": preload("res://scripts/ui/shell/route_view_page.gd"),
	"land": preload("res://scripts/ui/shell/land_page.gd"),
	"plan": preload("res://scripts/ui/shell/plan_page.gd"),
	"generations": preload("res://scripts/ui/shell/generations_page.gd"),
	"report": preload("res://scripts/ui/shell/report_page.gd"),
}
const BAR := 56.0
const WIDTH := 432.0
const EDGE := 12.0
const TRAIL_MAX := 16
const REBUILD_MS := 900          # a page follows running time about once a second
const ROOMY := 1860.0            # wide enough for the powers beside the workspace
const COMPACT := 1700.0          # narrower than this, the bar's secondary buttons lose their words

var main: Node
var active := false
var waiting_for_watch := false   # time was let run until an intervention shows
var before_jump := {}            # group id -> measure(), as the last jump began (this session only)
var powers_open := false

var _trail: Array = []           # [{page, args, opened, scroll, pose}]
var _page: ShellPage
var _page_key := []
var _page_ms := 0
var _refresh := false
var _watch_seen := {}            # record -> state
var _jumps_seen := -1
var _lit := PackedVector3Array()
var _lit_key := ""
var _pairs := {}                 # group id -> its trade partners
var _pairs_key := []

var _marks: MapMarks
var _bar: PanelContainer
var _left: HBoxContainer
var _middle: CenterContainer
var _right: HBoxContainer
var _end_slot: HBoxContainer
var _mode: Label
var _mana: Label
var _acumen: Label
var _gen: Button
var _powers: Button
var _record: Button
var _more: MenuButton
var _people_menu: PopupMenu
var _workspace: PanelContainer
var _back: Button
var _title: Label
var _subtitle: Label
var _scroll: ScrollContainer
var _body: MarginContainer
var _foot: MarginContainer
var _foot_row: HBoxContainer


func setup(main_node: Node) -> void:
	main = main_node
	name = "Shell"
	theme = ShellTheme.theme()
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_marks = MapMarks.new()
	_marks.main = main
	_marks.shell = self
	_marks.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	main.ui.add_child(_marks)
	main.ui.move_child(_marks, 0)   # on the map: under every panel and tip
	_build_bar()
	_build_workspace()
	visible = false
	resized.connect(func():
		if active:   # a narrow bar words the date shorter
			main.ui._clock.text = main.ui._clock_text(main.state))


# --- Building -----------------------------------------------------------------------------------

func _build_bar() -> void:
	_bar = PanelContainer.new()
	var ground := UiTheme._box(ShellTheme.SURFACE, Color(1, 1, 1, 0.10), 0, 0)
	ground.set_border_width_all(0)
	ground.border_width_bottom = 1
	ground.content_margin_left = 16
	ground.content_margin_right = 12
	_bar.add_theme_stylebox_override("panel", ground)
	_bar.set_anchors_and_offsets_preset(Control.PRESET_TOP_WIDE)
	_bar.custom_minimum_size.y = BAR
	add_child(_bar)
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 12)
	_bar.add_child(row)
	_left = HBoxContainer.new()
	_left.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_left.add_theme_constant_override("separation", 18)
	row.add_child(_left)
	_mode = ShellTheme.label("Chronicles", ShellTheme.SECTION, ShellTheme.TEXT, ShellTheme.bold(), false)
	_left.add_child(_mode)
	_mana = _purse("mana", ShellTheme.MANA)
	_acumen = _purse("council", ShellTheme.ACUMEN)
	_middle = CenterContainer.new()
	row.add_child(_middle)
	_right = HBoxContainer.new()
	_right.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_right.alignment = BoxContainer.ALIGNMENT_END
	_right.add_theme_constant_override("separation", 6)
	row.add_child(_right)
	_gen = ShellTheme.button("Generations", func(): toggle("generations"))
	_gen.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_gen.tooltip_text = "What you changed, whether it held, and the 30 years it earns"
	_right.add_child(_gen)
	_powers = _bar_button("rain", "Powers", func(): show_powers(not powers_open))
	Controls.tip(_powers, "Rain, rivers, land and climate: choose one, then a place on the map ({tool_1} to {tool_10})")
	_powers.toggle_mode = true
	_record = _bar_button("record", "Record", func(): main.toggle_history())
	Controls.tip(_record, "The record ({record}): what happened, and why")
	_more = MenuButton.new()
	_more.text = "More"
	_more.flat = false
	_more.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_right.add_child(_more)
	_more.about_to_popup.connect(_fill_more)
	_more.get_popup().id_pressed.connect(_on_more)
	_people_menu = PopupMenu.new()
	_people_menu.id_pressed.connect(func(id: int): main.ui.part2.pin_people(id))
	_end_slot = HBoxContainer.new()
	_end_slot.add_theme_constant_override("separation", 6)
	_end_slot.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_right.add_child(_end_slot)


# What the player can spend: an icon, the amount and its name.
func _purse(icon: String, colour: Color) -> Label:
	var box := HBoxContainer.new()
	box.add_theme_constant_override("separation", 6)
	box.mouse_filter = Control.MOUSE_FILTER_PASS
	box.mouse_default_cursor_shape = Control.CURSOR_HELP
	var v := UiIcons.view(icon, 19, colour)
	v.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	box.add_child(v)
	var l := ShellTheme.label("", ShellTheme.BODY, colour, ShellTheme.medium(), false)
	box.add_child(l)
	_left.add_child(box)
	return l


func _bar_button(icon: String, words: String, callback: Callable) -> Button:
	var b := UiIcons.button(icon, "", callback, words, 18.0)
	b.accessibility_name = words
	b.focus_mode = Control.FOCUS_ALL
	b.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	ShellTheme.let_go(b)
	_right.add_child(b)
	return b


func _build_workspace() -> void:
	_workspace = PanelContainer.new()
	_workspace.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT)
	_workspace.offset_left = -WIDTH - EDGE
	_workspace.offset_right = -EDGE
	_workspace.offset_top = BAR + EDGE
	_workspace.custom_minimum_size.x = WIDTH
	_workspace.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	_workspace.mouse_filter = Control.MOUSE_FILTER_STOP
	add_child(_workspace)
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 0)
	_workspace.add_child(column)
	var head := _margins(20, 12, 12, 12)
	column.add_child(head)
	var stack := VBoxContainer.new()
	stack.add_theme_constant_override("separation", 2)
	head.add_child(stack)
	var nav := HBoxContainer.new()
	stack.add_child(nav)
	_back = ShellTheme.button("", back, "QuietButton")
	_back.alignment = HORIZONTAL_ALIGNMENT_LEFT
	_back.clip_text = true
	_back.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	_back.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_back.add_theme_constant_override("h_separation", 6)
	nav.add_child(_back)
	var shut := UiIcons.button("close", "", close, "", 16.0)
	shut.theme_type_variation = "QuietButton"
	shut.focus_mode = Control.FOCUS_ALL
	shut.accessibility_name = "Close"
	shut.size_flags_horizontal = Control.SIZE_SHRINK_END
	ShellTheme.let_go(shut)
	Controls.tip(shut, "Close, and leave the map clear")
	nav.add_child(shut)
	_title = ShellTheme.label("", ShellTheme.TITLE, ShellTheme.TEXT, ShellTheme.bold())
	_title.add_theme_constant_override("line_spacing", -4)
	stack.add_child(_title)
	_subtitle = ShellTheme.label("", ShellTheme.SMALL, ShellTheme.MUTED)
	stack.add_child(_subtitle)
	column.add_child(_rule())
	_scroll = ScrollContainer.new()
	_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_scroll.follow_focus = true
	column.add_child(_scroll)
	_body = _margins(20, 16, 20, 20)
	_body.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_scroll.add_child(_body)
	_foot = _margins(20, 12, 20, 14)
	var foot := VBoxContainer.new()
	foot.add_theme_constant_override("separation", 0)
	column.add_child(foot)
	foot.add_child(_rule())
	foot.add_child(_foot)
	_foot_row = HBoxContainer.new()
	_foot_row.add_theme_constant_override("separation", 8)
	_foot.add_child(_foot_row)
	_workspace.visible = false


static func _margins(left: int, top: int, right: int, bottom: int) -> MarginContainer:
	var m := MarginContainer.new()
	for side in [["left", left], ["top", top], ["right", right], ["bottom", bottom]]:
		m.add_theme_constant_override("margin_" + side[0], side[1])
	return m


static func _rule() -> ColorRect:
	var r := ColorRect.new()
	r.color = Color(1, 1, 1, 0.09)
	r.custom_minimum_size.y = 1
	r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return r


# --- Taking over from the HUD, and giving back ---------------------------------------------------

# Called with every snapshot (hud.gd _sync_part).
func sync(state: Dictionary) -> void:
	var on: bool = state.get("locked", false) and main.play_mode() == main.MODE_CHRONICLES
	if on != active:
		_set_active(on)
	if not active:
		return
	var so: Dictionary = state.get("society", {})
	_sync_bar(so)
	_sync_watches(so)
	_sync_jump(so)


func _set_active(on: bool) -> void:
	active = on
	visible = on
	var hud: Control = main.ui
	hud.lend_time_bar(_middle if on else null, _end_slot if on else null)
	hud.part2.set_shell(on, _right, _record.get_index())
	powers_open = false
	if not on:
		reset()
		main.ui.compass.offset_left = -Compass.SIZE - 16.0
		main.ui.compass.offset_right = -16.0
		main.ui.compass.offset_top = 110.0 if main.locked() else 60.0
		main.ui.compass.offset_bottom = main.ui.compass.offset_top + Compass.SIZE
		main.ui._flash.offset_left = -640
		main.ui._flash.offset_right = -20
		main.news_feed.place(12.0, -96.0)
		main.outliner.place_right()
		for p in [main.history_panel, main.chronicles_panel]:
			p.offset_top = 184
			p.offset_bottom = -110
		main.ledger_panel.offset_top = 118


# Another planet or another save: nothing of this one's trail applies.
func reset() -> void:
	waiting_for_watch = false
	before_jump = {}
	_watch_seen = {}
	_jumps_seen = -1
	_pairs = {}
	_pairs_key = []
	close()


# --- The bar --------------------------------------------------------------------------------------

func _sync_bar(so: Dictionary) -> void:
	_mana.text = "%s Mana" % Part2Hud.num(floorf(float(so.get("mana", 0.0))))
	(_mana.get_parent() as Control).tooltip_text = main.ui.part2._mana_tip(so)
	_acumen.text = "%s Acumen" % Part2Hud.num(float(so.get("acumen", 0)))
	(_acumen.get_parent() as Control).tooltip_text = "Acumen helps people: Great People, rites and projects.\nEarned when a change you made holds, and by challenges."
	var j: Dictionary = so.get("jump", {})
	var words := "Generations"
	var ready := false
	if j.get("running", false):
		words = "Year %d of %d" % [mini(int(float(main.state.get("era_years", 0.0)) - float(j["from"])) + 1, int(j["years"])), int(j["years"])]
	elif j.get("can", false):
		words = "%d years ready" % int(j.get("years", 30))
		ready = true
	else:
		var left := -1
		for w in so.get("watches", []):
			if int(w["state"]) == 0 and (left < 0 or int(w["seasons_left"]) < left):
				left = int(w["seasons_left"])
		if left >= 0:
			words = "Following, %s left" % ShellPage.seasons(left)
	_gen.text = words
	var kind := "PrimaryButton" if ready else ""
	if String(_gen.theme_type_variation) != kind:
		_gen.theme_type_variation = kind
		UiMotion.rewire(_gen)


func _fill_more() -> void:
	var p := _more.get_popup()
	p.clear()
	if _people_menu.get_parent() == null:
		p.add_child(_people_menu)
	_people_menu.clear()
	for q in main.state.get("society", {}).get("peoples", []):
		if float(q.get("population", 1.0)) > 0.0:
			_people_menu.add_item("%s, %s" % [Part2Hud.people_name(q), Part2Hud.short_number(float(q.get("population", 0.0)))], int(q["id"]))
	p.add_submenu_node_item("Peoples", _people_menu)
	p.add_item("What people say", 1)
	p.add_item("Ledger: every place, people and route", 2)
	p.add_item("Population and food trends", 3)
	p.add_separator()
	p.add_item("Challenges", 4)
	p.add_item("Carry the flame", 5)
	if int(main.state.get("society", {}).get("last_weather", -1)) >= 0:
		p.add_item("Weather history", 6)
	if main.ui.part2._bowl_button.visible:
		p.add_item("Spare bowl", 7)
	p.add_separator()
	p.add_item("Fly out to the planet" if main.region_view.close else "Fly down to the land", 8)
	p.add_item("Hide interface", 9)


func _on_more(id: int) -> void:
	var part2: Part2Hud = main.ui.part2
	match id:
		1: main.toggle_chronicles()
		2: main.toggle_ledger()
		3: part2.toggle_trends()
		4: part2.toggle_promises()
		5: part2.toggle_flame()
		6: part2.toggle_weather()
		7: part2.toggle_bowl()
		8: main.toggle_region_view()
		9: main.toggle_interface()


func show_powers(on: bool) -> void:
	powers_open = on
	if not on and main.weather_tool >= 0:
		main.set_tool(-1)


# --- The trail ------------------------------------------------------------------------------------

func toggle(page: String) -> void:
	if showing() == page and _workspace.is_visible_in_tree():
		back()
	else:
		main.close_open_panel()
		open(page, {})


# The page on view ("": the workspace is closed).
func showing() -> String:
	return "" if _trail.is_empty() else String(_trail[-1]["page"])


# how: "push" adds to the trail, "new" starts another, "replace" takes this page's place.
func open(page: String, args: Dictionary, how := "push") -> void:
	if not _trail.is_empty():
		var top: Dictionary = _trail[-1]
		if top["page"] == page and _same(top["args"], args):
			return
		_keep()
		if how == "new":
			_trail.clear()
		elif how == "replace":
			_trail.pop_back()
	_trail.append({"page": page, "args": args, "opened": {}, "scroll": 0, "pose": {}})
	while _trail.size() > TRAIL_MAX:
		_trail.pop_front()
	_show_top()


# The same subject: a drawn path or a planned price may differ.
static func _same(a: Dictionary, b: Dictionary) -> bool:
	for k in ["group", "a", "b", "direction"]:
		if a.get(k) != b.get(k):
			return false
	return a.has("plan") == b.has("plan") and a.get("note", {}) == b.get("note", {}) and (not a.has("plan") or a["plan"].get("name") == b["plan"].get("name"))


# What this step must find again when Back comes to it.
func _keep() -> void:
	if _trail.is_empty():
		return
	_trail[-1]["scroll"] = _scroll.scroll_vertical
	_trail[-1]["pose"] = pose()
	if _page:
		_page.leave()


func back() -> void:
	if _trail.size() <= 1:
		close()
		return
	if _page:
		_page.leave()
	_trail.pop_back()
	_show_top()
	restore_pose(_trail[-1]["pose"])
	var to := int(_trail[-1]["scroll"])
	if to > 0:
		await get_tree().process_frame
		await get_tree().process_frame
		_scroll.scroll_vertical = to


func close() -> void:
	if _page:
		_page.leave()
		_page.queue_free()
		_page = null
	_trail.clear()
	if _workspace.visible:
		UiMotion.conceal(_workspace, Vector2(1.0, 0.0), false)
	_marks.marks = []
	_light(PackedVector3Array())


# Esc, once tools and the older panels have had it: stop following, then a step back.
func cancel() -> bool:
	if not active:
		return false
	if main.ui.part2._route.following:
		main.ui.part2._route.stop_follow()
		refresh_page()
		return true
	if powers_open:
		show_powers(false)
		return true
	if _trail.is_empty():
		return false
	back()
	return true


func _show_top() -> void:
	var top: Dictionary = _trail[-1]
	if _page:
		_body.remove_child(_page)
		_page.queue_free()
	_page = PAGES[top["page"]].new()
	_page.opened = top["opened"]
	_page.setup(self, top["args"])
	_body.add_child(_page)
	_page.build()
	_after_build()
	_scroll.scroll_vertical = 0
	if not UiMotion.is_shown(_workspace):
		UiMotion.reveal(_workspace, Vector2(1.0, 0.0), false)


func refresh_page() -> void:
	_refresh = true


# The same page again from the world as it is now, keeping where the player was in it.
func _rebuild() -> void:
	_refresh = false
	if _page == null:
		return
	var held := get_viewport().gui_get_focus_owner()
	var kept := _buttons(_workspace).find(held) if held != null and _workspace.is_ancestor_of(held) else -1
	for c in _page.get_children():
		_page.remove_child(c)
		c.queue_free()
	_page.build()
	if _page == null:
		return
	_after_build()
	if kept >= 0:
		var now := _buttons(_workspace)
		if not now.is_empty():
			(now[mini(kept, now.size() - 1)] as Control).grab_focus()


static func _buttons(from: Node) -> Array:
	return from.find_children("*", "BaseButton", true, false).filter(func(b): return not b.is_queued_for_deletion())


func _after_build() -> void:
	_page_key = _page.key()
	_page_ms = Time.get_ticks_msec()
	_title.text = _page.title()
	_subtitle.text = _page.subtitle()
	_subtitle.visible = _subtitle.text != ""
	_back.disabled = _trail.size() < 2
	_back.modulate.a = 1.0 if _trail.size() > 1 else 0.0
	if _trail.size() > 1:
		_back.text = "‹  " + _title_of(_trail[-2])
		_back.tooltip_text = "Back to %s, and to where you were looking (Esc)" % _title_of(_trail[-2])
	for c in _foot_row.get_children():
		_foot_row.remove_child(c)
		c.queue_free()
	var feet := _page.footer()
	for b in feet:
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		_foot_row.add_child(b)
	(_foot.get_parent() as Control).visible = not feet.is_empty()
	_marks.marks = _page.marks()
	_light(_page.lit_path())


# A step's name for the Back button, read from what it was about.
func _title_of(step: Dictionary) -> String:
	var a: Dictionary = step["args"]
	match String(step["page"]):
		"place":
			return group_name(int(a["group"])) if int(a.get("group", -1)) >= 0 else String(a.get("note", {}).get("title", "the place"))
		"route":
			return "%s and %s" % [group_name(int(a["a"])), group_name(int(a["b"]))]
		"land":
			return "The land at %s" % group_name(int(a["group"]))
		"report":
			return "What changed"
		"plan":
			return String(a["plan"].get("name", ""))
	return "Generations"


# --- Coming from the map --------------------------------------------------------------------------

# A town clicked on the map: a new trail, unless it is an end of the route on view.
func select_place(id: int) -> void:
	var how := "new"
	if showing() == "route" and id in [int(_trail[-1]["args"]["a"]), int(_trail[-1]["args"]["b"])]:
		how = "push"
	main.close_open_panel()
	open("place", {"group": id}, how)


# A route clicked on the map. From one of its ends, it goes on that trail.
func select_route(a: int, b: int, points: PackedVector3Array, closed := "") -> void:
	main.close_open_panel()
	if showing() == "place" and int(_trail[-1]["args"].get("group", -1)) in [a, b]:
		var here := int(_trail[-1]["args"]["group"])
		_open_route(here, b if here == a else a, points, false, "push", closed)
	else:
		_open_route(a, b, points, false, "new", closed)


func open_place(id: int, fly: bool, push := true) -> void:
	open("place", {"group": id}, "push" if push else "new")
	var g: Dictionary = main.sim.get_group(id)
	if fly and not g.is_empty():
		look_at_place(g["direction"])


func open_route(a: int, b: int, points: PackedVector3Array, frame: bool) -> void:
	_open_route(a, b, points, frame, "push")


func _open_route(a: int, b: int, points: PackedVector3Array, frame: bool, how: String, closed := "") -> void:
	if points.size() < 2:
		for p in trade_of(a):
			if int(p["other"]) == b:
				points = p["path"]
	open("route", {"a": a, "b": b, "points": points, "closed": closed}, how)
	if frame:
		_frame_ends(main.sim.get_group(a), main.sim.get_group(b))


# Both ends in view at once, clear of the workspace.
func _frame_ends(a: Dictionary, b: Dictionary) -> void:
	if a.is_empty() or b.is_empty():
		return
	var from: Vector3 = (a["direction"] as Vector3).normalized()
	var to: Vector3 = (b["direction"] as Vector3).normalized()
	var clear := (size.x - WIDTH - EDGE) / maxf(size.y, 1.0)   # the map's width beside the workspace, in heights
	_fly_clear((from + to).normalized(), clampf(from.angle_to(to) * 2.0 / clear, 0.018, 0.6))


# From the report: the place where something happened, and what to look for there.
func visit_change(c: Dictionary) -> void:
	open("place", {"group": int(c.get("group", -1)), "direction": c.get("direction", Vector3.ZERO),
		"note": {"title": String(c["title"]), "text": String(c["text"]), "voice": String(c.get("voice", "")), "speaker": String(c.get("speaker", ""))}})
	look_at_place(c.get("direction", Vector3.ZERO))


# --- The view, kept and put back --------------------------------------------------------------------

func pose() -> Dictionary:
	var rig: CameraRig = main.rig
	var at := rig.target
	var d := rig._target_dist
	if rig.flying():   # where it is going, not where it is
		var to: PackedFloat64Array = rig._fly["to"]
		at = Vector3(to[0], to[1], to[2])
		d = exp(float(rig._fly["l1"]))
	return {"at": at, "dist": d, "heading": rig.heading, "tilt": rig.tilt_bias}


func restore_pose(p: Dictionary) -> void:
	if p.is_empty():
		return
	var rig: CameraRig = main.rig
	var now := pose()
	if (now["at"] as Vector3).angle_to(p["at"]) < 1e-5 and absf(float(now["dist"]) / float(p["dist"]) - 1.0) < 0.01 \
			and absf(angle_difference(float(now["heading"]), float(p["heading"]))) < 0.01 and absf(float(now["tilt"]) - float(p["tilt"])) < 0.01:
		return
	rig.fly_to(p["at"], float(p["dist"]))
	if UiMotion.reduced():
		rig.heading = p["heading"]
		rig.tilt_bias = p["tilt"]
		return
	var h0 := rig.heading
	var t0 := rig.tilt_bias
	create_tween().set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_IN_OUT).tween_method(func(s: float):
		rig.heading = lerp_angle(h0, float(p["heading"]), s)
		rig.tilt_bias = lerpf(t0, float(p["tilt"]), s), 0.0, 1.0, 0.8)


# A way through the land, lit until the page leaves it. Its points lie on the
# planet's sphere; the line lies on the ground as drawn now, so it is laid
# again when that ground changes (closer, or taller from afar).
func _light(path: PackedVector3Array) -> void:
	if main.society_view == null:
		return
	_lit = path
	_lit_key = _ground_key()
	if path.size() < 2:
		main.society_view.pinned_focus = {}
	else:
		var rv: RegionView = main.region_view
		var laid: PackedVector3Array = main.sim.surface_points(rv.center, rv.radius_km, SocietyView._chaikin(SocietyView._chaikin(path)),
			main.globe.exaggeration_now, rv.terrain_at(path[path.size() / 2].normalized()))
		main.society_view.pinned_focus = {"path": laid, "colour": Color(1.0, 0.80, 0.42, 0.95), "width_km": 2.2 if main.region_view.close else 5.0}
	main.society_view.set_focus({})


func _ground_key() -> String:
	return "%.3f|%d|%s" % [main.globe.exaggeration_now, main.region_view.terrain_revision, main.region_view.close]


# Flies to a place so that it stands in the middle of the map left clear of the workspace.
func look_at_place(direction: Vector3) -> void:
	if main.locked() and main.region_view.build(main.state) and main.sim.knows_place(direction):
		_fly_clear(direction, clampf(main.rig._target_dist, CameraRig.MIN_DIST, 0.05))
	else:
		main.show_problem(direction)


func _fly_clear(direction: Vector3, d: float) -> void:
	var up := direction.normalized()
	var f: Array = RegionView.frame_at(up)
	var right: Vector3 = (f[2] as Vector3) * cos(main.rig.heading) - (f[1] as Vector3) * sin(main.rig.heading)
	var across := 2.0 * d * tan(deg_to_rad(CameraRig.fov_at(d) * 0.5)) * size.x / maxf(size.y, 1.0)
	main.rig.fly_to((up + right * across * 0.5 * (WIDTH + EDGE) / maxf(size.x, 1.0)).normalized(), d)


# --- Interventions and generations --------------------------------------------------------------------

# Time runs at the speed chosen until something followed is judged.
func wait_for_watch() -> void:
	waiting_for_watch = true
	main.set_paused(false)
	refresh_page()


func take_jump() -> void:
	before_jump = {}
	for w in main.state.get("society", {}).get("watches", []):
		var id := int(w["group"])
		if id >= 0 and not before_jump.has(id):
			before_jump[id] = measure(id)
	main.take_generation_jump()


func _sync_watches(so: Dictionary) -> void:
	var settled := false
	for w in so.get("watches", []):
		var k := int(w["record"])
		var now := int(w["state"])
		if _watch_seen.has(k) and int(_watch_seen[k]) == 0 and now != 0:
			settled = true
			main.ui.flash("“%s” %s." % [String(w["what"]), "held" if now == 1 else "did not hold"])
		_watch_seen[k] = now
	if settled and waiting_for_watch:
		waiting_for_watch = false
		main.set_paused(true)
		if showing() != "generations":
			open("generations", {})
		refresh_page()


func _sync_jump(so: Dictionary) -> void:
	var j: Dictionary = so.get("jump", {})
	var jumps := int(j.get("jumps", 0))
	if _jumps_seen >= 0 and jumps > _jumps_seen and not j.get("running", false):
		main.close_open_panel()
		open("report", {})
	_jumps_seen = jumps


# A place in numbers, for then and now: [[what, value]...].
func measure(id: int) -> Dictionary:
	var g: Dictionary = main.sim.get_group(id)
	if g.is_empty():
		return {}
	var rows: Array = [["People", Part2Hud.num(float(g["population"]))], ["Food ahead", Part2Hud.months(float(g.get("food_year", 1.0)))]]
	var ec: Dictionary = main.sim.get_economy(id)
	for k in [0, 4, 3]:
		var made: PackedFloat64Array = ec.get("made", PackedFloat64Array())
		var brought: PackedFloat64Array = ec.get("in", PackedFloat64Array())
		if k < made.size() and made[k] >= 1.0:
			rows.append(["%s made a year" % ShellPage.sentence(good_name(k)), Part2Hud.num(made[k])])
		if k < brought.size() and brought[k] >= 1.0:
			rows.append(["%s bought a year" % ShellPage.sentence(good_name(k)), Part2Hud.num(brought[k])])
	rows.append(["Trade partners", str(trade_of(id).size())])
	return {"rows": rows}


# --- Reading the world for the pages ---------------------------------------------------------------------

static func name_of(g: Dictionary) -> String:
	if g.is_empty():
		return "a place now gone"
	var n := String(g.get("name", ""))
	return n if n != "" else ShellPage.sentence(String(g.get("place", "a place")))


# Where a place stands on the drawn ground: its models' own spot, or the land
# at its cell while only its map symbol shows.
func site_of(g: Dictionary) -> Vector3:
	var at: Vector3 = main.society_view.village_site(g)
	return main.rig.surface_at(at.normalized()) if absf(at.length() - 1.0) < 1e-6 else at


func group_name(id: int) -> String:
	return name_of(main.sim.get_group(id))


func good_name(k: int) -> String:
	var goods: PackedStringArray = main.state.get("society", {}).get("goods", PackedStringArray())
	return String(goods[k]) if k >= 0 and k < goods.size() else "goods"


# "9,408 timber and 152 grain a year"
func flow_words(flows: Array, most: int) -> String:
	var parts := PackedStringArray()
	for f in flows.slice(0, most):
		parts.append("%s %s" % [Part2Hud.num(float(f["amount"])), good_name(int(f["good"]))])
	return " and ".join(parts) + " a year"


# A place's open trade, by partner, the largest first:
# [{other, in: [{good, amount, delivered}], out: [...], total, path}].
func trade_of(id: int) -> Array:
	var so: Dictionary = main.state.get("society", {})
	var k := [so.get("season", 0), so.get("resource_edits", 0), main.state.get("planet_serial", 0)]
	if k != _pairs_key:
		_pairs_key = k
		_pairs = {}
		var by := {}
		for r in main.sim.get_trade_routes(1.0, false):
			for side in [["from", "to", "out"], ["to", "from", "in"]]:
				var me := int(r[side[0]])
				var other := int(r[side[1]])
				var place: Dictionary = by.get_or_add(me, {})
				var p: Dictionary = place.get_or_add(other, {"other": other, "in": [], "out": [], "total": 0.0, "path": r["path"]})
				p[side[2]].append({"good": int(r["good"]), "amount": float(r["arrived_last"]), "delivered": float(r["delivered"])})
				p["total"] = float(p["total"]) + float(r["arrived_last"])
		for me in by:
			var list: Array = by[me].values()
			list.sort_custom(func(x, y): return float(x["total"]) > float(y["total"]))
			for p in list:
				for way in ["in", "out"]:
					p[way].sort_custom(func(x, y): return float(x["amount"]) > float(y["amount"]))
			_pairs[me] = list
	return _pairs.get(id, [])


# The last thing someone at a place said, if it is recent.
func newest_voice(id: int) -> Dictionary:
	var best := {}
	var now := float(main.state.get("era_years", 0.0))
	for v in main.sim.get_voices():
		if int(v["group"]) == id and now - float(v["years"]) < 6.0 and (best.is_empty() or float(v["years"]) > float(best["years"])):
			best = v
	return best


# --- Each frame ---------------------------------------------------------------------------------------------

func _process(_delta: float) -> void:
	if not active or not is_visible_in_tree():
		return
	var t0 := Time.get_ticks_usec()
	if _page != null and not Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT):
		var due: bool = main.state.get("paused", false) or Time.get_ticks_msec() - _page_ms > REBUILD_MS
		if _refresh or (due and _page.key() != _page_key):
			_rebuild()
	if _lit.size() >= 2 and _ground_key() != _lit_key and not main.rig.flying():
		_light(_lit)
	_place()
	main._prof("shell_frame", t0)


# Where everything stands: one place for each thing, nothing over anything else.
func _place() -> void:
	var part2: Part2Hud = main.ui.part2
	var width := size.x
	var compact := width < COMPACT
	for b in [_powers, _record]:
		var words: Label = (b.get_child(0) as HBoxContainer).get_child(1)
		if words.visible == compact:
			words.visible = not compact
	main.ui._clock.custom_minimum_size.x = clampf(width * 0.5 - 640.0, 190.0, 330.0)
	_mode.visible = width >= 1400.0
	var armed: bool = main.weather_tool >= 0
	var powers := powers_open or armed
	_powers.set_pressed_no_signal(powers)
	part2._dock.visible = powers
	if powers:   # beside the small map, not over it
		var dock_x := (width - part2._dock.size.x) * 0.5
		part2._dock.position.x = maxf(dock_x, minf(ContinentMap.PX + 28.0 + EDGE, width - part2._dock.size.x - EDGE))
	# The older panels stand where the workspace does; it waits behind them.
	var other: bool = part2.readings_open() or UiMotion.is_shown(main.history_panel) or UiMotion.is_shown(main.chronicles_panel) \
		or UiMotion.is_shown(main.ledger_panel)
	var room := width >= ROOMY or not powers
	var want := _page != null and not other and room
	if not _workspace.has_meta("ui_motion_closing") and _workspace.visible != want:
		_workspace.visible = want
		_workspace.modulate.a = 1.0
	_marks.visible = _page != null and not UiMotion.is_shown(main.ledger_panel)
	var tall := size.y - BAR - EDGE * 2.0
	if want:
		var column: Control = _workspace.get_child(0)
		var rest := column.get_combined_minimum_size().y - _scroll.get_combined_minimum_size().y
		var h := minf(_body.get_combined_minimum_size().y, maxf(120.0, tall - rest))
		if not is_equal_approx(h, _scroll.custom_minimum_size.y):
			_scroll.custom_minimum_size.y = h
			_workspace.reset_size()
	var side := WIDTH + EDGE if want or other else 0.0
	# What is said over the land stands in the middle of the land that shows.
	for c in [part2._alerts, part2._notice]:
		if c != null:
			c.position.x = (width - side - c.size.x) * 0.5
	var compass: Control = main.ui.compass
	compass.offset_right = -side - EDGE
	compass.offset_left = compass.offset_right - Compass.SIZE
	compass.offset_top = BAR + EDGE
	compass.offset_bottom = compass.offset_top + Compass.SIZE
	main.ui._flash.offset_right = -side - EDGE - 8.0
	main.ui._flash.offset_left = main.ui._flash.offset_right - minf(520.0, width - side - 40.0)
	for p in [main.history_panel, main.chronicles_panel]:
		p.offset_top = BAR + EDGE
		p.offset_bottom = -EDGE
	main.ledger_panel.offset_top = BAR + EDGE
	part2._readings.offset_top = BAR + EDGE
	# The left edge, from the top: a people's card, those followed, the map layer's key.
	var y := BAR + EDGE
	for c in [part2._card, main.outliner, part2._layer]:
		if c.visible:
			c.position = Vector2(EDGE, y)
			y += c.size.y + 8.0
	var map_top: float = main.ui.continent_map.offset_top
	main.news_feed.place(EDGE, map_top - 8.0)
	main.news_feed.crowded = y > size.y + map_top - 8.0 - 240.0


func _unhandled_input(event: InputEvent) -> void:
	if not active or not is_visible_in_tree() or _trail.is_empty() or main.pause_menu.is_open or main.name_dialog.is_open:
		return
	var step: bool = event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_XBUTTON1
	if step and _workspace.is_visible_in_tree():
		back()
		get_viewport().set_input_as_handled()


# The places the workspace is about, ringed and named on the map.
class MapMarks extends Control:
	var main: Node
	var shell: GameShell
	var marks: Array = []

	func _init() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _process(_delta: float) -> void:
		queue_redraw()

	func _draw() -> void:
		if main == null or main.rig == null or main.region_view == null:
			return
		var face := ShellTheme.bold()
		for m in marks:
			var at := Vector3.ZERO
			if m.has("group"):
				var g: Dictionary = main.sim.get_group(int(m["group"]))
				if g.is_empty():
					continue
				at = shell.site_of(g)
			else:
				at = main.rig.surface_at((m["direction"] as Vector3).normalized())
			if at == Vector3.ZERO or main.rig.behind(at):
				continue
			var p: Vector2 = main.rig.screen_point(at)
			if not Rect2(Vector2.ZERO, size).grow(40.0).has_point(p):
				continue
			var ring := p - Vector2(0, 8)
			draw_arc(ring, 25.0, 0.0, TAU, 40, Color(0.05, 0.05, 0.07, 0.75), 5.0, true)
			draw_arc(ring, 25.0, 0.0, TAU, 40, ShellTheme.ACCENT, 2.5, true)
			var words := String(m.get("name", ""))
			var w := face.get_string_size(words, HORIZONTAL_ALIGNMENT_LEFT, -1, ShellTheme.BODY).x
			var plate := Rect2(ring + Vector2(-w * 0.5 - 9.0, 14.0), Vector2(w + 18.0, 25.0))
			draw_style_box(UiTheme._box(ShellTheme.SURFACE, Color(1, 1, 1, 0.12), 5, 0), plate)
			draw_string(face, plate.position + Vector2(9.0, 18.0), words, HORIZONTAL_ALIGNMENT_LEFT, -1, ShellTheme.BODY, ShellTheme.TEXT)
