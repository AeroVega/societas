# Whole-game UI: the shell the whole game is played through, before the age of
# life and after it, in every mode. A bar along the top holds what is always
# true (the mode, what the player can spend, time, the generation) and one
# workspace on the right follows what the player is doing: shaping the planet,
# or what is selected on the map. Going from a town to its trade route to its
# partner is a trail; Back walks it, and puts the view back where it was at
# each step. The left edge is the map's own: its layers, who is followed, news.
class_name GameShell
extends Control

const PAGES := {
	"build": preload("res://scripts/ui/shell/build_page.gd"),
	"cell": preload("res://scripts/ui/shell/cell_page.gd"),
	"world": preload("res://scripts/ui/shell/world_page.gd"),
	"people": preload("res://scripts/ui/shell/people_page.gd"),
	"panel": preload("res://scripts/ui/shell/panel_page.gd"),
	"place": preload("res://scripts/ui/shell/place_page.gd"),
	"way": preload("res://scripts/ui/shell/way_page.gd"),
	"route": preload("res://scripts/ui/shell/route_view_page.gd"),
	"land": preload("res://scripts/ui/shell/land_page.gd"),
	"animal": preload("res://scripts/ui/shell/animal_page.gd"),
	"plan": preload("res://scripts/ui/shell/plan_page.gd"),
	"generations": preload("res://scripts/ui/shell/generations_page.gd"),
	"report": preload("res://scripts/ui/shell/report_page.gd"),
	"atlas": preload("res://scripts/ui/shell/atlas_page.gd"),
}
const WATCH_PAGE := preload("res://scripts/ui/shell/world_watch_page.gd")   # the "world" page of a world that is watched
const HOMES := ["build", "world"]   # where a trail starts, before the age of life and after it
const BAR := 56.0
const WIDTH := 432.0
const EDGE := 12.0
const TRAIL_MAX := 16
const STOP_RESULT := 7            # StopCause (sim/simulation.h)
const REBUILD_MS := 900          # a page follows running time about once a second
const GUARD_MS := 400            # a press this soon after another button came under the pointer was meant for the last one
# How far the whole planet, a region and a place are seen from (globe radii; km for the last).
const PLANET := 2.2
const REGION := 0.045
const COMPACT := 1360.0          # narrower than this, the bar's secondary buttons lose their words

var main: Node
var active := false               # there is a planet to play with
var people := false               # the age of life has begun
var moving := false               # the trail is changing: nothing else may change it
var before_jump := {}            # group id -> measure(), as the last jump began (this session only)

var _trail: Array = []           # [{page, args, opened, scroll, pose}]
var _page: ShellPage
var _page_key := []
var _page_ms := 0
var _page_check_ver := -1
var _refresh := false
var _met := false                # a planet has been seen
var _welcomed := false           # its first page has been shown
var _watch_seen := {}            # record -> state
var _jumps_seen := -1
var _lit := PackedVector3Array()
var _lit_key := ""
var _pairs := {}                 # group id -> its trade partners
var _pairs_key := []

var time_note: TimeNote           # why time stopped, or what it runs to
var guide := preload("res://scripts/ui/shell/first_steps.gd").new()
var _stop_seen := -1
var _run_seen := []               # [paused, run_until]: the page says at once that time runs or stands
var _settling := 0               # frames until a rebuilt page's wrapped text has its height
var _fit := true                 # the workspace may take the height its page needs (else it holds, and the foot stays put)
var _fit_key := []
var _stage: Variant = null
var _under := ""                 # what the pointer was on as the page changed under it
var _guard_until := 0            # until then, a press meant for that goes nowhere
var _guarding := false
var _place_key := []             # cached layout state for _place() so unchanged frames skip Control tree walks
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
var _atlas: Button
var _world: Button
var _layers: Button
var _build: Button
var _commit: Button
var _free: Label
var _scales: HBoxContainer        # Planet, Region, Place: the three heights a world is watched from
var _scale_shown := -1
var _managed := false             # the management layer, as the pages on view were built
var _tabs: HBoxContainer
var _workspace: PanelContainer
var _back: Button
var _title: Label
var _subtitle: Label
var _scroll: ScrollContainer
var _body: MarginContainer
var _foot: MarginContainer
var _foot_row: HBoxContainer
var _sync_sig := []


func setup(main_node: Node) -> void:
	main = main_node
	name = "Shell"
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
	time_note = TimeNote.new()
	add_child(time_note)
	time_note.setup(self)
	add_child(guide)
	guide.setup(self)
	_middle.add_child(main.ui.time_row)
	for b in main.ui.bar_end:
		_end_slot.add_child(b)
	visible = false
	resized.connect(func():
		if active and main.state.has("orbit"):   # a narrow bar words the date shorter
			main.ui._clock.text = main.ui._clock_text(main.state))


# --- Building -----------------------------------------------------------------------------------

func _build_bar() -> void:
	_bar = PanelContainer.new()
	var ground := UiTheme._box(ShellTheme.SURFACE, Color(ShellTheme.ACCENT, 0.34), 0, 0)
	ground.set_border_width_all(0)
	ground.border_width_bottom = 1
	ground.content_margin_left = 16
	ground.content_margin_right = 12
	_bar.add_theme_stylebox_override("panel", ground)
	GildedOrnament.decorate(_bar, "bar")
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
	_mode = ShellTheme.label("Chronicles", ShellTheme.SECTION + 1, ShellTheme.GOLD_TITLE, ShellTheme.display(), false)
	_left.add_child(_mode)
	_mana = _purse("mana", ShellTheme.MANA)
	_acumen = _purse("council", ShellTheme.ACUMEN)
	_free = ShellTheme.label("Everything is free", ShellTheme.SMALL, ShellTheme.MUTED, null, false)
	_free.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_left.add_child(_free)
	_scales = HBoxContainer.new()
	_scales.add_theme_constant_override("separation", 2)
	_scales.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_left.add_child(_scales)
	for s in [["Planet", "The whole world from orbit"], ["Region", "The country below: its coasts, rivers, towns and the ways between them"],
			["Place", "Down to the settlement on view, or the nearest"]]:
		var at := _scales.get_child_count()
		var b := ShellTheme.button(s[0], func(): go_scale(at))
		b.toggle_mode = true
		b.tooltip_text = s[1]
		_scales.add_child(b)
	_layers = _bar_button("layers", "Map layers", func(): main.ui.layers.toggle(), _left)
	Controls.tip(_layers, "What the map shows: climate, peoples, trade, names ({toggle_minimaps})")
	_layers.toggle_mode = true
	_middle = CenterContainer.new()
	row.add_child(_middle)
	_right = HBoxContainer.new()
	_right.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_right.alignment = BoxContainer.ALIGNMENT_END
	_right.add_theme_constant_override("separation", 6)
	row.add_child(_right)
	_build = _bar_button("sculpt", "Shape the planet", func(): toggle("build"))
	_build.tooltip_text = "Its orbit, water, land and moon, and how hard life will be"
	_build.toggle_mode = true
	_commit = ShellTheme.button("Begin the age of life…", func(): main.commit_panel.open(), "PrimaryButton")
	_commit.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_commit.tooltip_text = "Lock the planet, follow life ashore and meet the first tool users."
	_right.add_child(_commit)
	_world = _bar_button("people", "World", func(): toggle("world"))
	_world.tooltip_text = "Who needs help, the peoples, and what you can take on"
	_world.toggle_mode = true
	_powers = _bar_button("rain", "Powers", func(): show_powers(not powers_shown()))
	Controls.tip(_powers, "Rain, rivers, land and climate: choose one, then a place on the map ({tool_1} to {tool_10})")
	_powers.toggle_mode = true
	_gen = ShellTheme.button("Generations", func(): toggle("generations"))
	_gen.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	_gen.tooltip_text = "What you changed, whether it held, and Time Jump"
	_right.add_child(_gen)
	_record = _bar_button("record", "Record", func(): main.toggle_history())
	Controls.tip(_record, "The record ({record}): what happened, and why")
	_record.toggle_mode = true
	_atlas = _bar_button("atlas", "Atlas", func(): main.toggle_atlas())
	Controls.tip(_atlas, "Historical Atlas ({atlas}): origins, migrations, lineages and timeline")
	_atlas.toggle_mode = true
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


func _bar_button(icon: String, words: String, callback: Callable, into: Control = null) -> Button:
	var b := UiIcons.button(icon, "", callback, words, 18.0)
	b.accessibility_name = words
	b.focus_mode = Control.FOCUS_ALL
	b.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	ShellTheme.let_go(b)
	(into if into != null else _right).add_child(b)
	return b


func _build_workspace() -> void:
	_workspace = PanelContainer.new()
	_workspace.theme_type_variation = "BarePanel"
	GildedOrnament.decorate(_workspace, "workspace")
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
	var head := _margins(20, 12, 12, 8)
	column.add_child(head)
	var stack := VBoxContainer.new()
	stack.add_theme_constant_override("separation", 2)
	head.add_child(stack)
	_back = ShellTheme.button("", back, "QuietButton")
	_back.alignment = HORIZONTAL_ALIGNMENT_LEFT
	_back.clip_text = true
	_back.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	_back.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	stack.add_child(_back)
	var nav := HBoxContainer.new()
	stack.add_child(nav)
	_title = ShellTheme.label("", ShellTheme.TITLE, ShellTheme.GOLD_TITLE, ShellTheme.display())
	_title.add_theme_constant_override("line_spacing", -4)
	nav.add_child(_title)
	var shut := UiIcons.button("close", "", close, "", 16.0)
	shut.theme_type_variation = "QuietButton"
	shut.focus_mode = Control.FOCUS_ALL
	shut.accessibility_name = "Close"
	shut.size_flags_horizontal = Control.SIZE_SHRINK_END
	shut.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
	ShellTheme.let_go(shut)
	Controls.tip(shut, "Close, and leave the map clear")
	nav.add_child(shut)
	_subtitle = ShellTheme.label("", ShellTheme.SMALL, ShellTheme.MUTED)
	stack.add_child(_subtitle)
	_tabs = HBoxContainer.new()
	_tabs.add_theme_constant_override("separation", 2)
	stack.add_child(_tabs)
	column.add_child(GildedOrnament.divider("arc"))
	_scroll = ShellTheme.scroller()
	_scroll.follow_focus = true
	column.add_child(_scroll)
	_body = _margins(20, 14, 20, 20)
	_body.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_scroll.add_child(_body)
	_foot = _margins(20, 12, 20, 14)
	var foot := VBoxContainer.new()
	foot.add_theme_constant_override("separation", 0)
	column.add_child(foot)
	foot.add_child(GildedOrnament.divider("rule"))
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
	r.color = UiTheme.LINE_FAINT
	r.custom_minimum_size.y = 1
	r.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return r


# --- With every snapshot --------------------------------------------------------------------------

# Called by hud.gd (_sync_part).
func sync(state: Dictionary) -> void:
	active = state.get("has_planet", false)
	visible = active
	if not active:
		return
	var now: bool = state.get("locked", false)
	if now != people or not _met:
		_met = true
		people = now
		reset()
		_arrive()
	if main.managing() != _managed:   # the layer came or went while the world was open: its pages go with it
		_managed = main.managing()
		if people:
			_sync_sig = []
			main.set_tool(-1)
			close()
			open("world", {})
	var sync_sig := [int(state.get("version", -1)), int(state.get("planet_serial", -1)),
		bool(state.get("paused", false)), bool(state.get("busy", false)), now, main.play_mode(), main.in_ages(), main.free_play()]
	if sync_sig == _sync_sig:
		return
	_sync_sig = sync_sig
	var so: Dictionary = state.get("society", {})
	_sync_bar(so)
	time_note.sync(state)
	if people:
		_sync_watches(so)
		_sync_jump(so)
		if _page != null:
			_page.live()
	elif not _welcomed and not main.in_ages():
		_welcomed = true
		if Game.settings.guide_world < 0 or Game.settings.guide_paused:
			open("build", {"section": 0})


# Before and after the age of life the bar offers different things to do.
func _arrive() -> void:
	_build.visible = not people
	for c in [_world, _powers, _gen, _record, _atlas, _scales]:
		c.visible = people
	main.ui.layers.set_part(people)


# The first look at a world with people in it, once the film and the choice of a mode are over.
func welcome() -> void:
	if people and not _welcomed and not main.curated_booting and main.play_mode() != 0 and not main.name_dialog.is_open and not main.journey.playing \
			and int(main.state.get("planet_serial", -1)) == main._planet_wanted:   # not the world before, while another loads
		_welcomed = true
		if _trail.is_empty() and (main.sandbox_world() or Game.settings.guide_people < 0 or Game.settings.guide_paused):
			open("world", {})


# Another planet or another save: nothing of this one's trail applies.
func reset() -> void:
	guide.reset()
	_welcomed = false
	_sync_sig = []
	before_jump = {}
	_stop_seen = -1
	_watch_seen = {}
	_jumps_seen = -1
	_pairs = {}
	_pairs_key = []
	close()


# --- The bar --------------------------------------------------------------------------------------

func _sync_bar(so: Dictionary) -> void:
	var mode: int = main.play_mode()
	var ages: bool = main.in_ages()
	_mode.text = ["Age of life", "Sandbox", "Chronicles"][clampi(mode, 0, 2)] if people else ("The age of life" if ages else "Worldbuilding")
	if people and main.experimenting:
		_mode.text += " · experimenting"
	# Within an age no time passes: its own band says so, and holds the way on.
	main.ui.time_row.visible = not ages
	_commit.visible = not people and not ages
	var pays: bool = people and not main.free_play() and main.managing()
	(_mana.get_parent() as Control).visible = pays
	(_acumen.get_parent() as Control).visible = pays
	_free.visible = people and main.sandbox_world()
	_powers.visible = people and main.can_shape()
	_scales.visible = people and not main.managing()
	_world.tooltip_text = "Who needs help, the peoples, and what you can take on" if main.managing() else "What shaped this world, places to visit and its peoples"
	if not people:
		_commit.disabled = main.state.get("busy", false)
		return
	_mana.text = "%s Mana" % Part2Hud.mana_held(float(so.get("mana", 0.0)))
	(_mana.get_parent() as Control).tooltip_text = main.ui.part2._mana_tip(so)
	_acumen.text = "%s Acumen" % Part2Hud.num(float(so.get("acumen", 0)))
	(_acumen.get_parent() as Control).tooltip_text = "Acumen helps people: Great People, rites and projects.\nEarned when a change you made holds, and by challenges."
	var j: Dictionary = so.get("jump", {})
	var words := "Generations"
	var ready := false
	if j.get("running", false):
		words = passing_words(main.state)
	else:
		# Years held and unspent never hide what is still being followed.
		ready = j.get("can", false) and main.mode_rules().get("earned_jump", false)
		var next := soonest(so)
		var left := "" if next.is_empty() else "%s left" % ShellPage.seasons(int(next["seasons_left"]))
		if ready:
			words = "%d years ready" % int(j.get("years", 30)) + ("" if left == "" else "  ·  " + left)
		elif left != "":
			words = "Following, " + left
	_gen.text = words
	var kind := "PrimaryButton" if ready else ""
	if String(_gen.theme_type_variation) != kind:
		_gen.theme_type_variation = kind
		UiMotion.rewire(_gen)


# The followed act that shows next ({}: none). The bar, the page and the line under the play button
# all count down to this one.
static func soonest(so: Dictionary) -> Dictionary:
	var next := {}
	for w in so.get("watches", []):
		if int(w["state"]) == 0 and (next.is_empty() or int(w["seasons_left"]) < int(next["seasons_left"])):
			next = w
	return next


# How far a Time Jump has come: "Year 18 of 30".
static func passing_words(state: Dictionary) -> String:
	var j: Dictionary = state["society"]["jump"]
	var years := maxi(1, roundi(float(j.get("years", 30.0))))
	var gone := float(state.get("era_years", 0.0)) - float(j.get("from", 0.0))
	return "Year %d of %d" % [clampi(int(gone) + 1, 1, years), years]


func on_jump_progress(state: Dictionary) -> void:
	if not active or not people:
		return
	var j: Dictionary = state.get("society", {}).get("jump", {})
	if j.get("running", false):
		_gen.text = passing_words(state)
		if _page != null:
			_page.live()


func powers_shown() -> bool:
	return panel_open("powers") or panel_open("power")


func show_powers(on: bool) -> void:
	if on:
		open_panel("powers")
	else:
		main.set_tool(-1)
		close_panel("powers")


# --- Watching: how high the view stands --------------------------------------------------------------

# 0 the planet, 1 a region, 2 a place.
func scale_now() -> int:
	var d: float = main.view_dist() if main.flat_map_active() else main.rig.destination_dist()
	if main.is_thematic():
		return 0 if d > 0.5 else 1
	return 0 if d > 0.5 else (1 if d * _planet_km() > 12.0 else 2)


func _planet_km() -> float:
	return maxf(float(main.state.get("params", {}).get("radius_km", 6371.0)), 1.0)


# To the planet, the region or the place that is on view: what the open page is about, else what is under the
# eye, else the nearest people. Descending to Place explicitly returns to True colour for ground exploration.
func go_scale(to: int) -> void:
	_scale_shown = -1
	var g: Dictionary = main.sim.get_group(place_shown()) if place_shown() >= 0 else {}
	var eye: Vector3 = main.view_target_dir().normalized() if main.flat_map_active() else main.rig.destination().normalized()
	if g.is_empty() and (to == 2 or not main.sim.knows_place(eye)):
		var best := -2.0
		for other in main.groups():
			var near := (other["direction"] as Vector3).dot(eye)
			if near > best:
				best = near
				g = other
	if to == 2:
		if main.is_thematic():
			main.set_overlay(0)
			main.ui.flash("True colour — descending to %s" % (name_of(g) if not g.is_empty() else "the ground"))
		if g.is_empty():
			main.travel.to_land(eye)
		else:
			main.travel.to_town(g)
	else:
		var target_d := PLANET if to == 0 else (maxf(REGION, main.rig.thematic_min_dist) if main.is_thematic() else REGION)
		main.travel.over(g["direction"] if not g.is_empty() else eye, target_d)


func _sync_scale() -> void:
	if not _scales.visible:
		return
	var thematic: bool = main.is_thematic()
	var place_btn := _scales.get_child(2) as Button
	var want_tip := "Switch to True colour and descend to the settlement on view, or the nearest" if thematic \
		else "Down to the settlement on view, or the nearest"
	if place_btn.tooltip_text != want_tip:
		place_btn.tooltip_text = want_tip
	var now := scale_now()
	if now == _scale_shown:
		return
	_scale_shown = now
	for i in _scales.get_child_count():
		(_scales.get_child(i) as Button).set_pressed_no_signal(i == now)


# --- The trail ------------------------------------------------------------------------------------

func toggle(page: String) -> void:
	if showing() == page and _workspace.is_visible_in_tree():
		_step_back()
	else:
		main.close_open_panel()
		open(page, {}, "new" if page in HOMES else "push")


# A page that holds one of the longer tools (Part2Hud.PANELS): the Flame, Acumen, the Record, the powers.
func open_panel(id: String, how := "push") -> void:
	if not main.panel_open_to_player(id):
		return
	if not panel_open(id):
		open("panel", {"panel": id}, how)


func panel_open(id := "") -> bool:
	return showing() == "panel" and (id == "" or String(_trail[-1]["args"]["panel"]) == id)


# Takes a panel away wherever the trail has it, and leaves the view alone.
func close_panel(id := "") -> void:
	var top := panel_open(id)
	if top and _page:
		_leave_page()
	_trail = _trail.filter(func(step): return step["page"] != "panel" or (id != "" and step["args"]["panel"] != id))
	if not top:
		return
	if _trail.is_empty():
		close()
	else:
		_show_top()


# The page on view ("": the workspace is closed).
func showing() -> String:
	return "" if _trail.is_empty() else String(_trail[-1]["page"])


# What that page is about.
func about() -> Dictionary:
	return {} if _trail.is_empty() else _trail[-1]["args"]


# how: "push" adds to the trail, "new" starts another, "replace" takes this page's place.
func open(page: String, args: Dictionary, how := "push") -> void:
	if not _trail.is_empty():
		var top: Dictionary = _trail[-1]
		if top["page"] == page and _same(top["args"], args):
			return
		_keep()
		if how == "new":   # another trail, from the same home
			_trail = _trail.slice(0, 1) if String(_trail[0]["page"]) in HOMES and page not in HOMES else []
		elif how == "replace":
			_trail.pop_back()
	_trail.append({"page": page, "args": args, "opened": {}, "scroll": 0, "pose": {}, "from": {}})
	while _trail.size() > TRAIL_MAX:
		_trail.pop_front()
	_show_top()


# The same subject: a drawn path or a planned price may differ.
static func _same(a: Dictionary, b: Dictionary) -> bool:
	for k in ["group", "a", "b", "direction", "panel", "section", "cell", "people", "kind", "id"]:
		if a.get(k) != b.get(k):
			return false
	return a.has("plan") == b.has("plan") and a.get("note", {}) == b.get("note", {}) and (not a.has("plan") or a["plan"].get("name") == b["plan"].get("name"))


# What this step must find again when Back comes to it.
func _keep() -> void:
	if _trail.is_empty():
		return
	_trail[-1]["scroll"] = _scroll.scroll_vertical
	_trail[-1]["pose"] = pose()
	_leave_page()


# The page puts back what it borrowed. What that sets off must not touch the trail.
func _leave_page() -> void:
	if _page == null:
		return
	moving = true
	_page.leave()
	_body.remove_child(_page)
	_page.queue_free()
	_page = null
	moving = false


# The view before the player was taken somewhere from this page: Back puts it back first.
func keep_view() -> void:
	if _trail.is_empty() or not (_trail[-1]["from"] as Dictionary).is_empty():
		return
	_trail[-1]["from"] = pose()
	_sync_back()


func _view_to_return_to() -> bool:
	return not _trail.is_empty() and not (_trail[-1]["from"] as Dictionary).is_empty()


func back() -> void:
	if _view_to_return_to():
		var from: Dictionary = _trail[-1]["from"]
		_trail[-1]["from"] = {}
		restore_pose(from)
		_sync_back()
		return
	_step_back()


func _step_back() -> void:
	if _trail.size() <= 1:
		close()
		return
	_leave_page()
	_trail.pop_back()
	_show_top()
	restore_pose(_trail[-1]["pose"])
	var to := int(_trail[-1]["scroll"])
	if to > 0:
		await get_tree().process_frame
		await get_tree().process_frame
		_scroll.scroll_vertical = to


func close() -> void:
	_leave_page()
	_trail.clear()
	main.travel.forget()
	if _workspace.visible:
		UiMotion.conceal(_workspace, Vector2(1.0, 0.0), false)
	_marks.marks = []
	_light(PackedVector3Array())
	if time_note != null and main != null and not main.state.is_empty():
		time_note.sync(main.state)


# True when the open workspace footer holds an active burnished-gold PrimaryButton.
func has_primary_footer() -> bool:
	if _page == null or _foot_row == null or not _workspace.visible or _workspace.has_meta("ui_motion_closing"):
		return false
	for c in _foot_row.get_children():
		if c is Button and not c.is_queued_for_deletion() and c.visible and not (c as Button).disabled \
				and String(c.theme_type_variation) == "PrimaryButton":
			return true
	return false


# Esc, once tools and the older panels have had it: stop following, then a step back.
func cancel() -> bool:
	if not active:
		return false
	if main.ui.part2._route.following:
		main.ui.part2._route.stop_follow()
		refresh_page()
		return true
	if _trail.is_empty() or (_trail.size() == 1 and showing() in HOMES and not _view_to_return_to()):
		return false   # home: Esc is the menu's
	back()
	return true


func _show_top() -> void:
	var top: Dictionary = _trail[-1]
	_mind_pointer()
	_leave_page()
	_fit = true
	main.travel.forget()
	_page = (WATCH_PAGE if top["page"] == "world" and not main.managing() else PAGES[top["page"]]).new()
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


# The page asks for the height it needs now, as when the player unfolds a part of it.
func refit() -> void:
	_fit = true
	_settling = 3
	_place_key = []


# What stands under the pointer in the workspace: a button by its words, without the numbers that run on.
func _pointed() -> String:
	var at := get_global_mouse_position()
	if not _workspace.is_visible_in_tree() or not _workspace.get_global_rect().has_point(at):
		return ""
	if _back.is_visible_in_tree() and _back.get_global_rect().has_point(at):
		return "back"   # it goes back whatever page it names
	for b: BaseButton in _buttons(_workspace):
		if not b.is_visible_in_tree() or not b.get_global_rect().has_point(at) \
				or (_scroll.is_ancestor_of(b) and not _scroll.get_global_rect().has_point(at)):
			continue
		var words := b.accessibility_name.get_slice(". ", 0) if b.accessibility_name != "" else (b as Button).text if b is Button else ""
		var bare := ""
		for c in words:
			if not c in "0123456789.,":
				bare += c
		return bare if bare != "" else "?"
	return ""


# The page is about to change: a press already on its way must not land on what takes the place of its button.
func _mind_pointer() -> void:
	if not _guarding:
		_under = _pointed()
		_guarding = _workspace.is_visible_in_tree() and _workspace.get_global_rect().has_point(get_global_mouse_position())
	if _guarding:
		_guard_until = Time.get_ticks_msec() + GUARD_MS


func _input(event: InputEvent) -> void:
	var press := event as InputEventMouseButton
	if press != null and press.pressed and press.button_index == MOUSE_BUTTON_LEFT and guarded() \
			and _workspace.get_global_rect().has_point(press.position):
		get_viewport().set_input_as_handled()


func guarded() -> bool:
	return Time.get_ticks_msec() < _guard_until and _workspace.is_visible_in_tree()


# The same page again from the world as it is now, keeping where the player was in it.
func _rebuild() -> void:
	_refresh = false
	if _page == null:
		return
	var held := get_viewport().gui_get_focus_owner()
	var kept := _buttons(_workspace).find(held) if held != null and _workspace.is_ancestor_of(held) else -1
	if _page.hosts:   # its content keeps itself current
		_after_build()
		return
	_mind_pointer()
	if _page.update_in_place():
		_after_build()
		return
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
	_page_check_ver = int(main.state.get("version", -1))
	_settling = 3
	if _page.hosts or _page.stage() != _stage:
		_fit = true
	_stage = _page.stage()
	_place_key = []
	_title.text = _page.title()
	_subtitle.text = _page.subtitle()
	_subtitle.visible = _subtitle.text != ""
	var tabs := _page.tabs()
	if _tabs.get_child_count() > 0 or not tabs.is_empty():
		for c in _tabs.get_children():
			_tabs.remove_child(c)
			c.queue_free()
		for b in tabs:
			_tabs.add_child(b)
	_tabs.visible = not tabs.is_empty()
	_sync_back()
	var feet := _page.footer()
	if _foot_row.get_child_count() > 0 or not feet.is_empty():
		for c in _foot_row.get_children():
			_foot_row.remove_child(c)
			c.queue_free()
		for b in feet:
			b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			_foot_row.add_child(b)
	(_foot.get_parent() as Control).visible = not feet.is_empty()
	if feet.is_empty():   # nothing at the foot to keep in its place
		_fit = true
	_marks.marks = _page.marks()
	_light(_page.lit_path())
	if time_note != null and not main.state.is_empty():
		time_note.sync(main.state)


func _sync_back() -> void:
	_back.visible = _trail.size() > 1 or _view_to_return_to()
	if _view_to_return_to():
		_back.text = "‹  Your earlier view"
		_back.tooltip_text = "Back to where you were looking before (Esc)"
	elif _trail.size() > 1:
		var moved := not _same_view(_trail[-2]["pose"])
		_back.text = "‹  " + _title_of(_trail[-2]) + (", and your view there" if moved else "")
		_back.tooltip_text = "Back to %s%s (Esc)" % [_title_of(_trail[-2]), ", and to where you were looking" if moved else ""]


# A step's name for the Back button, read from what it was about.
func _title_of(step: Dictionary) -> String:
	var a: Dictionary = step["args"]
	match String(step["page"]):
		"place":
			return group_name(int(a["group"])) if int(a.get("group", -1)) >= 0 else String(a.get("note", {}).get("title", "the place"))
		"route":
			return "%s and %s" % [group_name(int(a["a"])), group_name(int(a["b"]))]
		"land":
			return "The land at %s" % group_name(int(a["group"])) if int(a.get("group", -1)) >= 0 else "The land"
		"report":
			return "What changed"
		"build":
			return "Shape the planet"
		"world":
			return "The world"
		"people":
			return Part2Hud.people_name(main.ui.part2.find_people(int(a["people"])))
		"cell":
			return "The land"
		"panel":
			return String(Part2Hud.PANELS[a["panel"]])
		"plan":
			return String(a["plan"].get("name", ""))
		"way":
			var pr: PackedStringArray = SocietyLegend.rules().get("practices", PackedStringArray())
			var idx := int(a.get("practice", -1))
			return Game.sentence(String(pr[idx])) if idx >= 0 and idx < pr.size() else "What they know"
		"atlas":
			return "Historical Atlas"
	return "Generations"


# --- Coming from the map --------------------------------------------------------------------------

# A town clicked on the map: a new trail, unless it is an end of the route on view.
func select_place(id: int) -> void:
	var how := "new"
	if showing() == "panel" and main.ui.part2.pick_place(id):
		return
	if showing() == "route" and id in [int(_trail[-1]["args"]["a"]), int(_trail[-1]["args"]["b"])]:
		how = "push"
	main.close_open_panel()
	open("place", {"group": id}, how)


# A route clicked on the map. From one of its ends, it goes on that trail.
func select_route(a: int, b: int, points: PackedVector3Array) -> void:
	main.close_open_panel()
	if showing() == "place" and int(_trail[-1]["args"].get("group", -1)) in [a, b]:
		var here := int(_trail[-1]["args"]["group"])
		_open_route(here, b if here == a else a, points, false, "push")
	else:
		_open_route(a, b, points, false, "new")


# Open land clicked on the map: what it holds. With the land's page open, it reads the new place.
func select_land(direction: Vector3) -> void:
	if not main.sim.knows_place(direction):
		return
	main.close_open_panel()
	open("land", {"group": -1, "direction": direction}, "replace" if showing() == "land" else "new")


func open_people(id: int) -> void:
	open("people", {"people": id})


func open_atlas(kind := "", id: Variant = -1, how := "push") -> void:
	var valid_ref := ((typeof(id) == TYPE_STRING or typeof(id) == TYPE_STRING_NAME) and String(id) != "") if kind == "ruin" else (typeof(id) == TYPE_INT and int(id) >= 0)
	if showing() == "atlas" and _page != null and _page.has_method("select_subject") and kind != "" and valid_ref:
		_page.select_subject(kind, id, true)
		return
	main.close_open_panel()
	open("atlas", {"kind": kind, "id": id}, how)


# The settlement whose page is open (its group's id), or -1.
func place_shown() -> int:
	return int(about().get("group", -1)) if showing() == "place" else -1


func open_place(id: int, fly: bool, push := true) -> void:
	open("place", {"group": id}, "push" if push else "new")
	var g: Dictionary = main.sim.get_group(id)
	if fly and not g.is_empty():
		main.travel.to_town(g, false)   # the page before keeps the view


func open_way(group_id: int, practice: int, annal_id := -1) -> void:
	open("way", {"group": group_id, "practice": practice, "annal": annal_id})


func open_route(a: int, b: int, points: PackedVector3Array, frame: bool) -> void:
	_open_route(a, b, points, frame, "push")


func _open_route(a: int, b: int, points: PackedVector3Array, frame: bool, how: String) -> void:
	if points.size() < 2:
		for p in trade_of(a):
			if int(p["other"]) == b:
				points = p["path"]
	open("route", {"a": a, "b": b, "points": points}, how)
	if frame:
		_frame_ends(main.sim.get_group(a), main.sim.get_group(b))


# Both ends in view at once, clear of the workspace.
func _frame_ends(a: Dictionary, b: Dictionary) -> void:
	if a.is_empty() or b.is_empty():
		return
	var from: Vector3 = (a["direction"] as Vector3).normalized()
	var to: Vector3 = (b["direction"] as Vector3).normalized()
	var clear := maxf(size.x - WIDTH - EDGE, size.x * 0.5) / maxf(size.y, 1.0)   # the map's width beside the workspace, in heights
	main.travel.over((from + to).normalized(), clampf(from.angle_to(to) * 2.0 / clear, 0.018, 0.6))


# From the report: the place where something happened, and what to look for there.
func visit_change(c: Dictionary) -> void:
	open("place", {"group": int(c.get("group", -1)), "direction": c.get("direction", Vector3.ZERO),
		"note": {"title": String(c["title"]), "text": String(c["text"]), "voice": String(c.get("voice", "")), "speaker": String(c.get("speaker", ""))}})
	var g: Dictionary = main.sim.get_group(int(c.get("group", -1)))
	if g.is_empty():
		main.travel.to_land(c.get("direction", Vector3.ZERO), String(c["title"]))
	else:
		main.travel.to_town(g, false)


# --- The view, kept and put back --------------------------------------------------------------------

func pose() -> Dictionary:
	if main.flat_map_active():
		return {"at": main.flat_map.destination_dir(), "dist": main.flat_map.destination_dist(), "heading": 0.0, "tilt": 0.0, "side": 0.0, "held": false}
	var rig: CameraRig = main.rig   # where it is going, not where it is
	return {"at": rig.destination(), "dist": rig.destination_dist(), "heading": rig.destination_heading(), "tilt": rig.destination_tilt(), "side": rig.side_goal, "held": rig.held}


# Whether the view is, or is on its way to, one that was kept.
func _same_view(p: Dictionary) -> bool:
	if p.is_empty():
		return true
	var now := pose()
	return (now["at"] as Vector3).angle_to(p["at"]) < 1e-5 and absf(float(now["dist"]) / float(p["dist"]) - 1.0) < 0.01 \
		and absf(angle_difference(float(now["heading"]), float(p["heading"]))) < 0.01 and absf(float(now["tilt"]) - float(p["tilt"])) < 0.01


func restore_pose(p: Dictionary) -> void:
	if p.is_empty():
		return
	if _same_view(p):
		return
	main.travel.forget()
	if main.flat_map_active():
		main.flat_map.fly_to(p["at"], float(p["dist"]))
		return
	var rig: CameraRig = main.rig
	rig.fly_to(p["at"], float(p["dist"]), -1.0, float(p["side"]))
	rig.held = p["held"]
	rig.turn_to(float(p["heading"]), float(p["tilt"]))   # part of the flight: whatever breaks it off ends the turning too


# A way through the land, lit until the page leaves it. Its points lie on the
# planet's sphere; the line lies on the ground as drawn now, so it is laid
# again when that ground changes (closer, or taller from afar).
# The path the open page speaks of.
func lit() -> PackedVector3Array:
	return _lit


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
		main.society_view.pinned_focus = {"path": laid, "colour": Color(1.0, 0.80, 0.42, 0.95)}
	main.society_view.set_focus({})


func _ground_key() -> String:
	return "%.3f|%d|%s" % [main.globe.exaggeration_now, main.region_view.terrain_revision, main.region_view.close]


# Where the middle of the map left clear is while the workspace covers the right of it: a share of half the
# width, to the left (CameraRig.side). What stands at the left beside the middle of the screen covers it too.
func clear_side() -> float:
	if covered() == 0.0:
		return 0.0
	var from := 0.0
	for c: Control in [main.ui.layers, main.outliner, main.news_feed, main.ui.continent_map]:
		var at := c.get_global_rect()
		if c.is_visible_in_tree() and at.position.y < size.y * 0.65 and at.end.y > size.y * 0.35:
			from = maxf(from, at.end.x)
	return clampf((covered() - from) / maxf(size.x, 1.0), 0.0, 0.5)


# --- Interventions and generations --------------------------------------------------------------------

# Time runs until something followed is judged, passing over milestones (sim/society.h, RunUntil).
func wait_for_watch() -> void:
	main.sim.run_until(TimeNote.RESULT)


func take_jump(years := 0.0) -> void:
	before_jump = {}
	for w in main.state.get("society", {}).get("watches", []):
		var id := int(w["group"])
		if id >= 0 and not before_jump.has(id):
			before_jump[id] = measure(id)
	main.take_generation_jump(years)


func _sync_watches(so: Dictionary) -> void:
	for w in so.get("watches", []):
		var k := int(w["record"])
		var now := int(w["state"])
		if not _watch_seen.has(k) and now == 0:
			Game.onboarding.note_action(true, not guide.visible)
		if _watch_seen.has(k) and int(_watch_seen[k]) == 0 and now != 0:
			main.ui.flash("“%s” %s." % [String(w["what"]), String(w["verdict"])])
		_watch_seen[k] = now
	var run := [main.state.get("paused", false), so.get("run_until", 0)]
	if run != _run_seen:
		_run_seen = run
		refresh_page()
	var stop: Dictionary = main.state.get("last_stop", {})
	var judged := int(stop.get("cause", 0)) == STOP_RESULT and int(stop["serial"]) != _stop_seen and _stop_seen >= 0
	_stop_seen = int(stop.get("serial", 0))
	if judged:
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
	var at: Vector3 = main.society_view.visit_site(g)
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
		if _refresh:
			_rebuild()
		else:
			var now_ms := Time.get_ticks_msec()
			var ver := int(main.state.get("version", -1))
			if (main.state.get("paused", false) and ver != _page_check_ver) or now_ms - _page_ms > REBUILD_MS:
				_page_ms = now_ms
				_page_check_ver = ver
				if _page.key() != _page_key:
					_rebuild()
	if _lit.size() >= 2 and _ground_key() != _lit_key and not main.rig.flying():
		_light(_lit)
	_sync_scale()
	_place()
	main._prof("shell_frame", t0)


# Where everything stands: one place for each thing, nothing over anything else.
func _place() -> void:
	var part2: Part2Hud = main.ui.part2
	var width := size.x
	var height := size.y
	welcome()
	guide.sync()
	var ledger: bool = UiMotion.is_shown(main.ledger_panel)
	var picking: bool = main.start_picker.is_open or main.commit_panel.is_open
	var want := _page != null and not ledger and not picking
	var free_now: bool = main.free_play()
	var layers: LayerPanel = main.ui.layers
	var flash: Label = main.ui._flash
	var base_w: float = _page.preferred_width() if want else 0.0
	var pkey := [
		width, height, people, free_now, main.managing(), showing(), powers_shown(), panel_open("record"),
		layers.is_open, layers.visible, layers.size.x, layers.size.y,
		main.outliner.visible, main.outliner.size.x, main.outliner.size.y,
		ledger, picking, want, _workspace.visible, _workspace.has_meta("ui_motion_closing"),
		_workspace.size.x, _workspace.size.y, base_w, ShellTheme.text_scale, _settling,
		time_note.visible, time_note.size.y, time_note.position.x,
		guide.visible, guide.size,
		main.ui.continent_map.visible, main.ui.continent_map.offset_top,
		flash.visible, flash.text, main.weather_target != Vector3.ZERO,
		part2._alerts.size.x if part2._alerts != null else 0.0,
		part2._notice.size.x if part2._notice != null else 0.0,
		roundf(main.weather_preview.foot_of_panel()) if main.weather_preview != null else 0.0,
	]
	if _settling == 0 and pkey == _place_key:
		return
	_place_key = pkey
	var compact := width < COMPACT
	for b in [_world, _powers, _record, _atlas, _layers, _build]:
		var words: Label = (b.get_child(0) as HBoxContainer).get_child(1)
		if words.visible == compact:
			words.visible = not compact
	var want_bar_h := roundf(BAR * clampf(ShellTheme.text_scale, 1.0, 1.18))
	if not is_equal_approx(_bar.custom_minimum_size.y, want_bar_h):
		_bar.custom_minimum_size.y = want_bar_h
	var want_clock_w := clampf((width * 0.5 - (620.0 if people else 540.0)), 185.0 * clampf(ShellTheme.text_scale, 1.0, 1.15), 340.0)
	if not is_equal_approx(main.ui._clock.custom_minimum_size.x, want_clock_w):
		main.ui._clock.custom_minimum_size.x = want_clock_w
	if main.state.has("orbit"):
		var want_clk: String = main.ui._clock_text(main.state)
		if main.ui._clock.text != want_clk:
			main.ui._clock.text = want_clk
	_mode.visible = width >= 1400.0 or not people or free_now   # Sandbox has no purses to show
	_free.visible = people and main.sandbox_world() and width >= 1500.0
	# A watcher lets years pass from the time bar; so does a narrow Sandbox, where the three heights take the room.
	_gen.visible = people and (main.managing() or (main.sandbox_world() and width >= 1500.0))
	_powers.set_pressed_no_signal(powers_shown())
	_record.set_pressed_no_signal(panel_open("record"))
	_atlas.set_pressed_no_signal(showing() == "atlas")
	_world.set_pressed_no_signal(showing() == "world")
	_build.set_pressed_no_signal(showing() == "build")
	_layers.set_pressed_no_signal(layers.is_open)
	# The ledger is as wide as the window: the workspace waits behind it.
	if not _workspace.has_meta("ui_motion_closing") and _workspace.visible != want:
		_workspace.visible = want
		_workspace.modulate.a = 1.0
	_marks.visible = (_page != null or not guide.target_mark().is_empty()) and not ledger
	var bar_h := maxf(BAR, _bar.size.y)
	var tall := height - bar_h - EDGE * 2.0
	if want:
		var want_w := minf(maxf(base_w, WIDTH * clampf(ShellTheme.text_scale, 1.0, 1.24)), maxf(WIDTH, width - EDGE * 2.0))
		if not is_equal_approx(_workspace.custom_minimum_size.x, want_w):
			_workspace.custom_minimum_size.x = want_w
			_workspace.offset_left = -want_w - EDGE
			_workspace.reset_size()
		if not is_equal_approx(_workspace.offset_top, bar_h + EDGE):
			_workspace.offset_top = bar_h + EDGE
		var column: Control = _workspace.get_child(0)
		var rest := column.get_combined_minimum_size().y - _scroll.get_combined_minimum_size().y
		var h := minf(_body.get_combined_minimum_size().y, maxf(120.0, tall - rest))
		# New text is measured unwrapped until it has been laid out: the panel keeps its height meanwhile.
		_settling = maxi(_settling - 1, 0)
		# With buttons at its foot a page then holds that height: what it adds or drops scrolls above them.
		var fit_key := [height, want_w, ShellTheme.text_scale]
		if fit_key != _fit_key:
			_fit_key = fit_key
			_fit = true
		if _settling == 0:
			if not _fit:
				h = minf(_scroll.custom_minimum_size.y, maxf(120.0, tall - rest))
			if not is_equal_approx(h, _scroll.custom_minimum_size.y):
				_scroll.custom_minimum_size.y = h
			if _foot.is_visible_in_tree():
				_fit = false
			if _guarding:
				_guarding = false
				_guard_until = 0 if _pointed() == _under else Time.get_ticks_msec() + GUARD_MS
		if _workspace.size.y > _workspace.get_combined_minimum_size().y + 0.5:
			_workspace.reset_size()
	var side := covered()
	# What is said over the land stands in the middle of the land that shows.
	# Beside the left edge's panels where there is room, over them (and they move down) where there is not.
	var column := 0.0
	for c in [layers, main.outliner]:
		if c.visible:
			column = maxf(column, EDGE + c.size.x)
	time_note.place(column + EDGE, width - side - EDGE * 2.0 - Compass.SIZE, BAR + 6.0)
	var under := time_note.size.y + 2.0 if time_note.visible else 0.0
	var top := BAR + EDGE + (under if time_note.position.x < column else 0.0)
	if guide.visible:
		guide.position = Vector2(EDGE, BAR + EDGE + under)
		top = guide.position.y + guide.size.y + 8.0
	for c in [[part2._alerts, 68.0], [part2._notice, 112.0]]:
		if c[0] != null:
			c[0].position = Vector2((width - side - c[0].size.x) * 0.5, c[1] + under)
	var compass: Control = main.ui.compass
	compass.offset_right = -side - EDGE
	compass.offset_left = compass.offset_right - Compass.SIZE
	compass.offset_top = BAR + EDGE
	compass.offset_bottom = compass.offset_top + Compass.SIZE
	flash.offset_right = -side - EDGE - 8.0
	flash.offset_left = flash.offset_right - minf(520.0, width - side - 40.0)
	flash.offset_bottom = -EDGE - 8.0
	flash.offset_top = flash.offset_bottom - flash.get_combined_minimum_size().y
	main.ledger_panel.offset_top = BAR + EDGE
	# The left edge is the map's: its layers from the top, then who is followed; news over the small map.
	var foot := EDGE
	if main.ui.continent_map.visible:
		foot = -main.ui.continent_map.offset_top + 8.0
	layers.position = Vector2(EDGE, top)
	layers.fit(height - top - foot)
	var y := top
	if layers.visible:
		y += layers.size.y + 8.0
	if main.outliner.visible:
		main.outliner.position = Vector2(EDGE, y)
		y += main.outliner.size.y + 8.0
	main.outliner.crowded = layers.is_open or (main.weather_preview != null and main.weather_preview.on)
	main.news_feed.place(EDGE, -foot)
	# A held forecast needs the map: its two ends and what lies between.
	if main.weather_preview != null:
		y = maxf(y, main.weather_preview.foot_of_panel())   # the climate and weather preview stands here too
	main.news_feed.crowded = y > height - foot - 240.0 or ledger or (width < COMPACT and main.weather_target != Vector3.ZERO)


# How much of the map's right side is under the workspace.
func covered() -> float:
	return (maxf(_workspace.custom_minimum_size.x, _workspace.size.x) + EDGE) if _workspace.visible and not _workspace.has_meta("ui_motion_closing") else 0.0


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
	var _had_any := false

	func _init() -> void:
		mouse_filter = Control.MOUSE_FILTER_IGNORE

	func _process(_delta: float) -> void:
		var guide_mark: Dictionary = shell.guide.target_mark() if shell != null and shell.guide != null else {}
		var has_any: bool = not marks.is_empty() or not guide_mark.is_empty() or (main != null and main.travel != null and not main.travel.mark.is_empty())
		if has_any or _had_any:
			_had_any = has_any
			queue_redraw()

	func _draw() -> void:
		if main == null or main.rig == null or main.region_view == null:
			return
		var face := ShellTheme.heading_font()
		var all := marks
		var guide_mark: Dictionary = shell.guide.target_mark() if shell != null and shell.guide != null else {}
		if not guide_mark.is_empty() and not all.any(func(m): return m.get("group", -1) == guide_mark.get("group", -2)):
			all = all + [guide_mark]
		var come: Dictionary = main.travel.mark
		if not come.is_empty() and not all.any(func(m): return m.get("group", -1) == come.get("group", -2)):
			all = all + [come]
		# What is being followed carries its own words: a ring it stands in stays away.
		var moving := Vector2.INF
		if come.get("bare", false) and not main.is_point_behind(come["at"].call()):
			moving = main.point_on_screen(come["at"].call())
		for m in all:
			var at := Vector3.ZERO
			if m.has("at"):
				at = m["at"].call()
			elif m.has("group"):
				var g: Dictionary = main.sim.get_group(int(m["group"]))
				if g.is_empty():
					continue
				at = shell.site_of(g)
				# Keep the locator through the descent, including delayed or rejected layouts.
				if not main.flat_map_active() and main.rig.held and not main.rig.flying() and come.get("group", -1) == g.id \
						and main.rig.eye().distance_to(at) * main.travel._planet_km() < 0.08 \
						and main.society_view.places.shelter_drawn(g.id):
					continue
			else:
				var there: Vector3 = m["where"].call() if m.has("where") else m["direction"]
				at = there.normalized() if main.flat_map_active() else main.rig.surface_at(there.normalized())
			if at == Vector3.ZERO or main.is_point_behind(at):
				continue
			var p: Vector2 = main.point_on_screen(at)
			if not Rect2(Vector2.ZERO, size).grow(40.0).has_point(p):
				continue
			if not m.has("bare") and p.distance_to(moving) < 90.0:
				continue
			var ring := p - Vector2(0, 8)
			if not m.get("bare", false):
				draw_arc(ring, 25.0, 0.0, TAU, 40, Color(0.04, 0.03, 0.02, 0.78), 5.0, true)
				draw_arc(ring, 25.0, 0.0, TAU, 40, UiTheme.GOLD_BRIGHT, 2.4, true)
			var words := String(m.get("name", ""))
			var w := face.get_string_size(words, HORIZONTAL_ALIGNMENT_LEFT, -1, ShellTheme.BODY).x
			var plate := Rect2(ring + Vector2(-w * 0.5 - 9.0, 14.0), Vector2(w + 18.0, 26.0))
			draw_style_box(UiTheme._box(ShellTheme.SURFACE, UiTheme.LINE_STRONG, 4, 0), plate)
			draw_string(face, plate.position + Vector2(9.0, 18.5), words, HORIZONTAL_ALIGNMENT_LEFT, -1, ShellTheme.BODY, ShellTheme.GOLD_TITLE)
