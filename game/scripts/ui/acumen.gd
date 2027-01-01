# Spend at a living community. The simulation checks its identity again on receipt.
extends VBoxContainer

const NAMES := ["Keeper of grain", "River engineer", "Maker of ploughs", "Lean years", "Guest right",
	"Council speaker", "River oracle", "Fish curer", "Interpreters", "Reconciliation",
	"Potter", "Weaver", "Coppersmith", "Bronze founder", "Ironworker", "Wheelwright",
	"Road surveyor", "Mason", "Terrace builder", "Palisade builder", "Reserve charter", "Trade lens",
	"Pilot of the open sea", "Bridgewright", "Harvest feast", "Market truce", "Trade fair",
	"Census roll", "River watcher", "Longer forecast", "Seismograph", "Flood stair", "Stone circle of seasons",
	"Beacon on the point", "Bridge of names", "The house of shared grain", "Pilgrimage", "Alliance by marriage",
	"Seed fleet", "Joint water council", "Common harbour", "Return of the tide charts", "Refuge compact",
	"Orchard keeper", "Keeper of weights", "Names of the dead", "Seed exchange", "Sacred grove",
	"Spring inspection", "Mutual aid at the bridge", "Settlement atlas"]
const BIRTHS := [0, 1, 2, 5, 6, 7, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 22, 23]
const PRACTICES := [0, 1, 2, -1, -1, -1, -1, 4, -1, -1, 5, 6, 7, 8, 9, 10, 11, 12, 13, 3]
const RESERVE_CHARTER := 20
const TRADE_LENS := 21
const PILOT := 22
const BRIDGEWRIGHT := 23
const HARVEST_FEAST := 24
const CENSUS_ROLL := 27
const SEISMOGRAPH := 30
const FLOOD_STAIR := 31
const SETTLEMENT_ATLAS := 50
const PEACE_COUNCIL := 51
const PROJECT_EFFECTS := [
	"Serve real grain at a feast and bring nearby traders together.",
	"Pause raids between two trading peoples for four years. A war ends the agreement.",
	"Convene a fair and build familiarity if at least two cargoes make the gathering possible.",
	"Open Census in the Ledger to compare population and reserves at the latest count.",
	"Watch for high or low water in the gauge's downstream districts.",
	"See up to sixteen seasons in Carry the Flame. The later seasons depend on today's assumptions.",
	"Observe faults and volcanoes within 400 km of the station. Check the Record for changes in unrest.",
	"Build a lasting flood landmark and record later high water at its stairs.",
	"Build an observatory. Its keepers enter each year's harvest in the Record.",
	"Raise a harbour beacon. Keepers set aside timber in years when ships actually call.",
	"Two trading peoples dedicate a real crossing and keep both communities in its history.",
	"Raise a public granary and begin a generation of grain sharing among its connected settlements.",
	"Send a recurring party with its own provisions to a sacred place on a working route.",
	"Families hold visits and strengthen reciprocal hospitality while the routes stay open.",
	"Carry seed grain by sea. The receiving community may grow the crop where the land fits.",
	"Two communities use real timber to maintain the canals they already know.",
	"Build and maintain a shared landing on an active sea passage.",
	"Send pilots with supplies on a real sailing link and share practical knowledge with its other shore.",
	"Send grain to a community that recently had to leave its home, through a working route.",
	"Train growers to select a local strain. Their planting stock can spread with trade.",
	"Teach two trading places a common measure to reduce packing and handling losses.",
	"Raise a memorial to an event in the Record and let later elders retell it.",
	"Let two farms exchange real seed at harvest where the plants suit both fields.",
	"Protect a stand at a place the people hold sacred. The village cuts less timber there.",
	"Give crews timber to maintain canals at the start of the growing year.",
	"Both partners supply timber for the bridge approaches, reducing overland cargo losses while the crews keep working.",
	"Save a survey, then compare settlement names, roads, coast and ruins in the Atlas tab.",
]
const EFFECTS := [
	"Raise granaries. Settled farmers can store 30% more grain and lose less to spoilage.",
	"Build canals and banks. River farms gain land and can avert up to 55% of losses from floods and low water.",
	"Teach the plough. Farmers can work 25% more land per hand and open heavy soils.",
	"The whole people begin keeping more in reserve. Hunger teaches them to build granaries faster.",
	"The whole people honour peaceful guests. They become slower to raid or fight trading partners.",
	"A speaker rallies neighbours to pool labour. Councils and canals can emerge where cooperation was weak.",
	"A river oracle makes flood memory sacred. The people learn waterworks faster after floods.",
	"Teach drying and smoking. River, lake and coastal villages can lose up to 70% less fish to spoilage.",
	"Teach a shared trading language to peaceful neighbours. Knowledge crosses language barriers more easily.",
	"Forgive old grievances on both sides of every peaceful contact. Existing wars continue.",
]
const MODELS := [preload("res://assets/art/acumen/harvest.glb"),
	preload("res://assets/art/acumen/water.glb"), preload("res://assets/art/acumen/council.glb")]
var main: Node
var _group := -1
# Everything there is to do, by what it is for: [what, choices].
const KINDS := [["A Great Person is born", BIRTHS], ["Rites and beliefs", [3, 4, 24, 32, 36, 45, 47]],
	["Peace and trade", [8, 9, 51, 25, 26, 34, 37, 40, 41, 42, 43, 44]], ["Shared works", [20, 31, 33, 35, 38, 39, 46, 48, 49]],
	["Ways for you to see more", [21, 27, 28, 29, 30, 50]]]
const KIND_SHORT := ["Great People", "Rites", "Peace & Trade", "Works", "Tools"]
var _doing := 0                       # the choice on show (an index into NAMES; PEACE_COUNCIL after them)
var _chosen := VBoxContainer.new()    # what it is and what it would do
var _list := VBoxContainer.new()      # everything there is to choose from
var _list_rows := VBoxContainer.new() # filtered rows inside _list
var _list_only_ready := true          # show early/fitting choices first; toggle to Full catalogue anytime
var _list_kind := -1                  # -1: all categories, 0..4: one KINDS bucket
var _list_query := ""
var _list_search: LineEdit
var _list_cats: HFlowContainer
var _list_ready_btn: Button
var _list_all_btn: Button
var _list_balance: Label
var _list_earn_box: VBoxContainer
var _list_kind_btns: Array[Button] = []
var _name := ShellTheme.label("", ShellTheme.SECTION, ShellTheme.GOLD_SOFT, ShellTheme.heading_font())
var _council := OptionButton.new()
var _wars: Array[Dictionary] = []
var _target := UiTheme.note("")
var _effects := UiTheme.note("")
var _terms := UiTheme.note("")
var _goal := VBoxContainer.new()      # what it would be judged by, before it is paid for
var _money := ShellTheme.label("", ShellTheme.BODY, ShellTheme.ACUMEN, ShellTheme.medium())   # its price against what the player has
var _spend: Button
var _list_key := []
var _sent_ms := -1                    # when a choice was given, until the snapshot shows it paid
var _sent_from := 0
var _find: Button
var _archive := VBoxContainer.new()
var _key := []
var map_points := []
var _view := SubViewport.new()
var _models: Array[Node3D] = []


func setup(game: Node) -> void:
	main = game
	add_theme_constant_override("separation", 7)
	var frame := SubViewportContainer.new()
	frame.custom_minimum_size = Vector2(304, 132)
	frame.stretch = true
	frame.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(frame)
	_view.own_world_3d = true
	_view.transparent_bg = true
	_view.msaa_3d = Viewport.MSAA_4X
	# The shell can reflow after the one-shot portrait has rendered. A resize
	# replaces its backing texture, so paint the new surface as well.
	_view.size_changed.connect(_redraw_portrait)
	frame.add_child(_view)
	var camera := Camera3D.new()
	camera.projection = Camera3D.PROJECTION_ORTHOGONAL
	camera.size = 4.0
	_view.add_child(camera)
	camera.position = Vector3(3, 5, 9)
	camera.look_at_from_position(camera.position, Vector3(0, 0.55, 0))
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-52, -36, 0)
	sun.light_energy = 1.6
	_view.add_child(sun)
	var sky := Environment.new()
	sky.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	sky.ambient_light_color = Color("ffe9cc")
	sky.ambient_light_energy = 0.65
	camera.environment = sky
	for scene in MODELS:
		var model: Node3D = scene.instantiate()
		_view.add_child(model)
		_models.append(model)
	move_child(frame, 0)
	add_theme_constant_override("separation", 14)
	var who := VBoxContainer.new()
	add_child(who)
	_target.add_theme_color_override("font_color", UiTheme.TEXT)
	who.add_child(_target)
	var row := HBoxContainer.new()
	who.add_child(row)
	row.add_child(UiTheme.button("‹", _cycle.bind(-1)))
	var find := UiTheme.button("Look at them", _visit)
	find.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	row.add_child(find)
	row.add_child(UiTheme.button("›", _cycle.bind(1)))
	who.add_child(UiTheme.note("Or click another place on the map."))
	_chosen.add_theme_constant_override("separation", 8)
	add_child(_chosen)
	var head := HBoxContainer.new()
	_chosen.add_child(head)
	head.add_child(_name)
	head.add_child(ShellTheme.button("Choose another", _show_list.bind(true)))
	_effects.add_theme_color_override("font_color", UiTheme.TEXT)
	_chosen.add_child(_effects)
	_council.item_selected.connect(func(_i):
		_council_terms(main.state.society)
		_show_goal())
	_council.hide()
	_chosen.add_child(_council)
	_chosen.add_child(_terms)
	_chosen.add_child(_goal)
	_find = UiTheme.button("Find a community", _find_home)
	_chosen.add_child(_find)
	_chosen.add_child(_money)
	_spend = ShellTheme.button("", _apply, "PrimaryButton")
	_chosen.add_child(_spend)
	_list.add_theme_constant_override("separation", 8)
	_list.hide()
	_build_list_chrome()
	add_child(_list)
	add_child(_archive)


func _build_list_chrome() -> void:
	_list_balance = ShellTheme.label("", ShellTheme.BODY, ShellTheme.ACUMEN, ShellTheme.bold())
	_list.add_child(_list_balance)
	_list_earn_box = VBoxContainer.new()
	_list_earn_box.add_theme_constant_override("separation", 4)
	_list_earn_box.visible = false
	_list.add_child(_list_earn_box)
	var scope := HBoxContainer.new()
	scope.add_theme_constant_override("separation", 6)
	_list.add_child(scope)
	_list_ready_btn = ShellTheme.button("Suggested here", func():
		set_list_show_all(false), "TabButton")
	_list_ready_btn.toggle_mode = true
	_list_ready_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scope.add_child(_list_ready_btn)
	_list_all_btn = ShellTheme.button("All choices", func():
		set_list_show_all(true), "TabButton")
	_list_all_btn.toggle_mode = true
	_list_all_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scope.add_child(_list_all_btn)
	_list_search = LineEdit.new()
	_list_search.placeholder_text = "Filter all 52 choices by name or effect…"
	_list_search.clear_button_enabled = true
	_list_search.text_changed.connect(func(q: String):
		_list_query = q.strip_edges().to_lower()
		_fill_list())
	_list.add_child(_list_search)
	_list_cats = HFlowContainer.new()
	_list_cats.add_theme_constant_override("h_separation", 12)
	_list_cats.add_theme_constant_override("v_separation", 4)
	_list.add_child(_list_cats)
	_list_kind_btns.clear()
	for idx in range(-1, KIND_SHORT.size()):
		var k := idx
		var lbl: String = "All" if k < 0 else String(KIND_SHORT[k])
		var b := ShellTheme.button(lbl, func():
			_list_kind = k
			_fill_list(), "QuietButton")
		ShellTheme.set_font_size(b, ShellTheme.MIN_FONT)
		b.toggle_mode = true
		_list_cats.add_child(b)
		_list_kind_btns.append(b)
	_list_rows.add_theme_constant_override("separation", 4)
	_list.add_child(_list_rows)


func set_list_show_all(show_all_choices: bool) -> void:
	_list_only_ready = not show_all_choices
	_fill_list()
	if main != null and main.ui != null and main.ui.shell != null:
		main.ui.shell.refit()


func _redraw_portrait() -> void:
	_view.render_target_update_mode = SubViewport.UPDATE_ONCE


# The choices, filterable by what is available at this settlement now, category, or search.
func _show_list(on: bool) -> void:
	_list.visible = on
	_chosen.visible = not on
	_archive.visible = not on
	get_child(0).visible = not on
	if not on:
		return
	var so: Dictionary = main.state.society
	_list_key = [so.acumen, _group]
	# In Chronicles default to progressive "Suggested here" so players see fitting early choices first.
	# In Sandbox (everything free) show the full catalogue by default, with Suggested here one click away.
	_list_only_ready = _pays(so)
	_list_kind = -1
	_list_query = ""
	if _list_search != null:
		_list_search.text = ""
	_fill_list()


func _fill_list() -> void:
	ShellTheme.empty(_list_rows)
	ShellTheme.empty(_list_earn_box)
	var so: Dictionary = main.state.society
	var g := _current()
	var plan := ChronicleCatalogue.acumen_plan(main, so, g)
	var pays := _pays(so)
	var all_total := int(plan["total_all"])
	var ready_list: Array = plan["suggested_ready"]
	var aim_list: Array = plan["aim_for"]
	var later_list: Array = plan["later"]
	var all_map: Dictionary = plan["all"]

	_list_balance.visible = pays
	if pays:
		_list_balance.text = "You have %d Acumen." % so.acumen
	_list_earn_box.visible = pays and int(so.acumen) == 0
	if _list_earn_box.visible:
		_list_earn_box.add_child(ShellPage.small(ChronicleCatalogue.earn_acumen_hint(so)))
		if not so.get("promises", {}).is_empty() or not so.get("challenges", {}).is_empty():
			var ch_btn := ShellTheme.button("See challenges to earn Acumen", func(): main.ui.part2.toggle_promises(), "QuietButton")
			ch_btn.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
			_list_earn_box.add_child(ch_btn)

	var sug_count := ready_list.size() if not ready_list.is_empty() else aim_list.size()
	_list_ready_btn.text = "Suggested here (%d)" % sug_count
	_list_ready_btn.set_pressed_no_signal(_list_only_ready)
	_list_all_btn.text = "All (%d)" % all_total
	_list_all_btn.set_pressed_no_signal(not _list_only_ready)
	_list_search.visible = not _list_only_ready
	_list_cats.visible = not _list_only_ready

	if _list_only_ready:
		var who := GameShell.name_of(g) if not g.is_empty() else "this place"
		if not ready_list.is_empty():
			_list_rows.add_child(UiTheme.heading("Useful at %s now" % who))
			for item in ready_list:
				_list_rows.add_child(_choice_row(so, item))
		if not aim_list.is_empty():
			var gap := Control.new()
			gap.custom_minimum_size.y = 6
			_list_rows.add_child(gap)
			_list_rows.add_child(UiTheme.heading("First choices to aim for" if int(so.acumen) == 0 else "Next within reach"))
			for item in aim_list:
				_list_rows.add_child(_choice_row(so, item))
		if not later_list.is_empty():
			var gap2 := Control.new()
			gap2.custom_minimum_size.y = 6
			_list_rows.add_child(gap2)
			_list_rows.add_child(UiTheme.heading("Unlocks as your realm grows"))
			for item in later_list:
				_list_rows.add_child(_choice_row(so, item))
		var more_gap := Control.new()
		more_gap.custom_minimum_size.y = 6
		_list_rows.add_child(more_gap)
		var all_btn := ShellTheme.button("Browse full catalogue (%d choices)" % all_total, func():
			set_list_show_all(true), "QuietButton")
		all_btn.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
		_list_rows.add_child(all_btn)
		return

	for bi in _list_kind_btns.size():
		var active := (bi - 1) == _list_kind
		_list_kind_btns[bi].set_pressed_no_signal(active)
		_list_kind_btns[bi].add_theme_color_override("font_color", ShellTheme.GOLD_TITLE if active else ShellTheme.MUTED)
	var shown := 0
	for ki in KINDS.size():
		if _list_kind >= 0 and ki != _list_kind:
			continue
		var kind: Array = KINDS[ki]
		var kept := []
		for i in kind[1]:
			var st: Dictionary = all_map.get(int(i), {})
			if st.is_empty():
				continue
			var cname := String(st["name"])
			var cline := String(st["line"])
			var snote := String(st["status_note"])
			if _list_query != "" and not cname.to_lower().contains(_list_query) and not cline.to_lower().contains(_list_query) and not snote.to_lower().contains(_list_query):
				continue
			kept.append(st)
		if kept.is_empty():
			continue
		var gap := Control.new()
		gap.custom_minimum_size.y = 4
		_list_rows.add_child(gap)
		_list_rows.add_child(UiTheme.heading(kind[0]))
		for st in kept:
			_list_rows.add_child(_choice_row(so, st))
			shown += 1
	if shown == 0:
		var empty_msg := "No choices match “%s”." % _list_query if _list_query != "" else "No choices in this category."
		_list_rows.add_child(ShellPage.small(empty_msg))


func _choice_row(so: Dictionary, st: Dictionary) -> Button:
	var i := int(st["choice"])
	var cname := String(st["name"])
	var cline := String(st["line"])
	var snote := String(st["status_note"])
	var short := bool(st["short"])
	var ready := bool(st["useful_now"])
	var price := "" if not _pays(so) else "%d Acumen" % int(st["price"])
	var sub := cline if snote == "" else "%s · %s" % [cline, snote]
	var col := ShellTheme.LOSS if short else (ShellTheme.ACUMEN if ready else ShellTheme.MUTED)
	var b := ShellPage.link_row(cname, sub, price, select_choice.bind(i), col)
	b.name = "Choice%d" % i
	if snote != "":
		b.tooltip_text = snote
	return b


func show_all() -> void:
	_show_list(true)


# The player can't pay for it, whatever else may stand in its way.
static func _short(so: Dictionary, i: int) -> bool:
	return _pays(so) and int(so.acumen) < _price_of(so, i) and not (i == TRADE_LENS and so.trade_lens)


static func _price_of(so: Dictionary, i: int) -> int:
	return int(so.peace_council_cost) if i == PEACE_COUNCIL else int(so.costs[i])


func _can(so: Dictionary, i: int) -> bool:
	var g := _current()
	if g.is_empty() or (_pays(so) and so.acumen < _price_of(so, i)):
		return false
	if i == PEACE_COUNCIL:
		return so.contacts.any(func(c): return c.war and c.council_ready and g.people in [c.a, c.b])
	if i == TRADE_LENS:
		return not so.trade_lens
	if i == RESERVE_CHARTER:
		return main.sim.get_reserve_charter(_group).available
	if i >= HARVEST_FEAST:
		return main.sim.get_acumen_project(_group, i).available
	return bool(int(g.inspire) & (1 << i))


# What it does, in its first sentence.
static func _line(so: Dictionary, i: int) -> String:
	var text := ""
	match i:
		PEACE_COUNCIL:
			text = "Two weary peoples lay down arms, and the land stays where it stands."
		RESERVE_CHARTER:
			text = "Granary settlements on one road send each other spare grain for a generation."
		TRADE_LENS:
			text = "See a route's last cargo, its stops, and what was lost on the way."
		PILOT:
			text = "Their people learn to sail twice as fast."
		BRIDGEWRIGHT:
			text = "River crossings near by are bridged for less traffic."
		_:
			text = PROJECT_EFFECTS[i - HARVEST_FEAST] if i >= HARVEST_FEAST else (EFFECTS[i] if i < EFFECTS.size() else String(so.calling_effects[i]))
	return text.get_slice(". ", 0).trim_suffix(".")


func begin(cell: int, id := -1) -> void:   # `id`: which of those living there, where there are more
	_show_list(false)
	_key.clear()
	var so: Dictionary = main.state.society
	for g in main.groups():
		if g.id == id or (id < 0 and g.cell == cell):
			_group = g.id
			break
	if _current().is_empty() and not main.groups().is_empty():
		_group = main.groups().front().id
	_doing = ChronicleCatalogue.pick_default_choice(main, so, _current())
	refresh(so)
	_visit()


# Sandbox and Chronicles: a route's page opens a project here, chosen.
func select_choice(choice: int) -> void:
	if choice < 0 or choice > PEACE_COUNCIL:
		return
	_doing = choice
	_key.clear()
	_show_list(false)
	refresh(main.state.society)


func _current() -> Dictionary:
	return main.sim.get_group(_group)


func pick(direction: Vector3) -> bool:
	if not is_visible_in_tree() or main.weather_tool >= 0:
		return false
	var cell: int = main.sim.cell_at(direction)
	for g in main.groups():
		if g.cell == cell:
			select_home(g.id)
			return true
	main.ui.flash("Choose an inhabited district or use the arrows")
	return true


func select_home(id: int) -> void:
	_group = id
	refresh(main.state.society)
	_visit()


func _cycle(step: int) -> void:
	if main.groups().is_empty():
		return
	var index := 0
	for i in main.groups().size():
		if main.groups()[i].id == _group:
			index = i
			break
	select_home(main.groups()[posmod(index + step, main.groups().size())].id)


func _visit() -> void:
	var g := _current()
	if not g.is_empty():
		main.show_problem(g.direction)
		main.globe.set_selected(g.cell)
		if (main.region_view.close or (main.locked() and main.sim.knows_place(g.direction))) and map_points.size() > 1:
			var radius: float = map_points.back().angle
			main.frame_family(g.direction, minf(radius, 0.06))


# The goal, its numbers and what may stand in the way, from the world as it stands (sim/play.h, goal_of).
func _show_goal() -> void:
	ShellTheme.empty(_goal)
	if _spend.disabled:
		return   # it can't be done here now, and the terms say why
	var said: Dictionary = main.sim.peace_council_goal(_wars[_council.selected].war_record) if _doing == PEACE_COUNCIL else main.sim.inspire_goal(_group, _doing)
	var box := ShellPage.goal(String(said["goal"]), String(said["caveat"]), main.mode_rules().get("earned_jump", false))
	if box != null:
		_goal.add_child(box)


func _apply() -> void:
	if _sent_ms >= 0 or _short(main.state.society, _doing):
		return
	_sent_ms = Time.get_ticks_msec()
	_sent_from = int(main.state.society.acumen)
	if _doing == PEACE_COUNCIL:
		if _council.selected < 0:
			return
		main.sim.hold_peace_council(_wars[_council.selected].war_record)
	elif _doing == TRADE_LENS:
		main.sim.inspire(-1, TRADE_LENS)
	elif (_doing >= CENSUS_ROLL and _doing < SEISMOGRAPH) or _doing == SETTLEMENT_ATLAS:
		main.sim.inspire(-1, _doing)
	else:
		main.sim.inspire(_group, _doing)
	_spend.disabled = true
	_key.clear()


# What it costs against what they have, on every choice, before the button; and once it is given, what was paid.
func _show_money(so: Dictionary) -> void:
	var i := _doing
	_money.visible = _pays(so)
	var price := _price_of(so, i)
	var short := _short(so, i)
	_money.text = "Costs %d Acumen. You have %d." % [price, so.acumen]
	_money.add_theme_color_override("font_color", ShellTheme.LOSS if short else ShellTheme.ACUMEN)
	if short:
		_spend.disabled = true
		_spend.text = "Not enough Acumen"
		_terms.text = "Meeting an intervention goal earns 1 Acumen. A promise can earn %d. Bread for all also requires a weather rescue." % so.acumen_reward
	if _sent_ms >= 0:
		var paid := _sent_from - int(so.acumen)
		if paid > 0:
			main.ui.flash("Done. You paid %d Acumen and have %d left." % [paid, so.acumen])
			_sent_ms = -1
		elif Time.get_ticks_msec() - _sent_ms > (2000 if _pays(so) else 400):
			_sent_ms = -1
		else:
			_spend.disabled = true
			_spend.text = "Doing it…"
			_key.clear()


# Show the reach under current conditions. Migration, new villages and changes of
# allegiance can all change the audience before the actual lessons take place.
static func _in_use(g: Dictionary, action: int) -> bool:
	if action == 5:
		return g.council
	if action == 6:
		return bool(g.beliefs & 1)
	if action == PILOT:
		return g.get("sailing", false)
	return action < PRACTICES.size() and PRACTICES[action] >= 0 and bool(g.practices & (1 << PRACTICES[action]))


static func _is_envoy(action: int) -> bool:
	return action == 8 or action == 9


static func _fits(g: Dictionary, action: int) -> bool:
	if action == 7:
		return g.home == 3 and (g.on_river or g.fishing_water)
	if action in [0, 1, 2]:
		return g.farming and g.home == 3 and (action != 1 or g.on_river)
	if action == PILOT:
		return g.fishing_water
	if action == BRIDGEWRIGHT:
		return g.home == 3 and g.on_river
	return action < 10 or g.home == 3


# Cycle through homes that could benefit today. A future village is still a valid
# manual choice, and no suggested location spends the player's reward.
func _find_home() -> void:
	var so: Dictionary = main.state.society
	var action := _doing
	if action == SEISMOGRAPH:
		var station: Dictionary = main.sim.get_acumen_project(_group, action)
		if station.has("station"):
			main.show_problem(station.station)
		return
	if (action >= HARVEST_FEAST and action < CENSUS_ROLL) or (action >= FLOOD_STAIR and action < PEACE_COUNCIL):
		for g in main.groups():
			if g.home == 3 and main.sim.get_acumen_project(g.id, action).available:
				select_home(g.id)
				return
		main.ui.flash("No community is ready for this project this season")
		return
	if action == RESERVE_CHARTER:
		for g in main.groups():
			if _in_use(g, 0) and main.sim.get_reserve_charter(g.id).available:
				select_home(g.id)
				return
		main.ui.flash("No connected granary settlements are ready to charter")
		return
	if action == PEACE_COUNCIL:
		var ready := {}
		for link in so.contacts:
			if link.council_ready:
				ready[link.a] = true
				ready[link.b] = true
		for g in main.groups():
			if ready.has(g.people):
				select_home(g.id)
				for index in _wars.size():
					if _wars[index].council_ready:
						_council.select(index)
						_council_terms(so)
						main.show_problem(_wars[index].war_place)
						break
				return
		main.ui.flash("No war here can end through a council this season")
		return
	var sites := []
	for g in main.groups():
		if not (int(g.inspire) & (1 << action)):
			continue
		if action in BIRTHS and (not _fits(g, action) or _in_use(g, action)):
			continue
		sites.append(g.id)
	if sites.is_empty():
		main.ui.flash("No new beneficiaries here this season")
		return
	select_home(sites[(sites.find(_group) + 1) % sites.size()])


func _audience(so: Dictionary, home: Dictionary, choice: int) -> String:
	map_points = []
	if home.is_empty():
		return ""
	var partners := {}
	if _is_envoy(choice):
		for link in so.contacts:
			if home.people in [link.a, link.b] and (link.missions & (1 << choice)):
				partners[link.a if link.b == home.people else link.b] = true
	var reachable := 0
	var ready := 0
	var nearby := []
	for g in main.groups():
		var angle: float = home.direction.angle_to(g.direction)
		if _is_envoy(choice):
			if not partners.has(g.people) and g.id != home.id:
				continue
		elif g.people != home.people and (choice not in BIRTHS or angle > so.teaching_angle):
			continue
		reachable += 1
		var fit := _fits(g, choice)
		if fit and choice in BIRTHS and not _in_use(g, choice):
			ready += 1
		var label := "Birthplace" if g.id == home.id else ("Age 32" if g.people == home.people else "Age 52")
		if choice in [5, 6] and g.people == home.people and g.id != home.id:
			label = "Age 16"
		if _is_envoy(choice):
			label = "Envoys" if g.id == home.id else "Partner"
		elif choice not in BIRTHS:
			label = "Gather here" if g.id == home.id else "Shares the rite"
		elif _in_use(g, choice):
			label += "  /  In use"
		elif fit and choice >= 10:
			label += "  /  Could learn"
		elif fit:
			label += "  /  Ready"
		elif choice == 7:
			label += "  /  Needs fishing village"
		elif choice == 1 and not g.on_river:
			label += "  /  No river"
		else:
			label += "  /  Needs suitable ground" if choice >= 10 else "  /  Needs fields"
		nearby.append({"id": g.id, "parent": home.id if g.id != home.id else -1,
			"name": label, "chosen": g.id == home.id, "direction": main.society_view.village_site(g),
			"lit": false, "lost": false, "risk": false, "angle": angle, "teaching": true})
	nearby.sort_custom(func(a, b): return a.angle < b.angle)
	map_points = nearby.slice(0, 12)
	if _is_envoy(choice):
		return "One neighbouring people can take part." if partners.size() == 1 else "%d neighbouring peoples can take part." % partners.size()
	if choice not in BIRTHS:
		return "The rite reaches %s today." % Part2Hud.count(reachable, "community", "communities")
	return "Today, %d of %s in reach could learn." % [ready, Part2Hud.count(reachable, "community", "communities")]


func _council_choices(so: Dictionary, home: Dictionary) -> void:
	var previous := -1
	if _council.selected >= 0:
		previous = _wars[_council.selected].war_record
	_council.clear()
	_wars.clear()
	if not home.is_empty():
		var names := {}
		for p in so.peoples:
			names[p.id] = Part2Hud.people_name(p)
		var selected := -1
		for link in so.contacts:
			if not link.war or home.people not in [link.a, link.b]:
				continue
			_wars.append(link)
			_council.add_item("%s and %s" % [names.get(link.a, "People"), names.get(link.b, "People")])
			if link.war_record == previous:
				selected = _wars.size() - 1
		if not _wars.is_empty():
			_council.select(maxi(0, selected))
	_council.visible = not _wars.is_empty()
	_council_terms(so)


func _council_terms(so: Dictionary) -> void:
	var price: int = so.peace_council_cost if _pays(so) else 0
	_spend.text = "Convene council  (%s)" % _price(so, so.peace_council_cost)
	_find.text = "Find a war ready for a council"
	_find.show()
	_find.disabled = false
	_effects.text = "Both peoples must be weary. Peace leaves the land where it stands, and trade can return after a generation."
	_spend.disabled = true
	if _council.selected < 0:
		_terms.text = "Choose a community whose people are at war."
		return
	var war: Dictionary = _wars[_council.selected]
	if not war.council_ready:
		_terms.text = "A council needs years of fighting and heavy losses on both sides."
	elif so.acumen < price:
		_terms.text = "Both sides are ready. You have %d of the %d Acumen needed." % [so.acumen, price]
	else:
		_terms.text = "Both sides are ready to lay down arms."
		_spend.disabled = false


# Sandbox and Chronicles: in Sandbox nothing is paid (the simulation charges nothing there either).
static func _pays(so: Dictionary) -> bool:
	return bool(so.get("rules", {}).get("pays", true))


static func _cost(so: Dictionary, i: int) -> int:
	return int(so.costs[i]) if _pays(so) else 0


static func _price(so: Dictionary, n: int) -> String:
	return "%d Acumen" % n if _pays(so) else "free in Sandbox"


func refresh(so: Dictionary) -> void:
	var i := _doing
	if _list.visible:   # choosing: the list stays put, until what they can pay for changes
		if _list_key != [so.acumen, _group]:
			_show_list(true)
		return
	var key := [so.season, so.acumen, _group, i, so.lives.map(func(l): return l.name)]   # a rename shows at once
	if key == _key:
		return
	_key = key
	_name.text = "Peace council" if i == PEACE_COUNCIL else NAMES[i]
	for j in _models.size():
		_models[j].visible = j == ([0, 1, 0, 2, 2, 2, 1, 1, 2, 2][i] if i < 10 else 2)
	_redraw_portrait()
	var g := _current()
	_target.text = "No community here. Browse for another home."
	if not g.is_empty():
		_target.text = "%s\n%s people, %s, %s of food in their stores" % [GameShell.name_of(g),
			Part2Hud.num(g.population), "farming" if g.farming else "no fields", Part2Hud.months(g.stores_years)]
	if i == PEACE_COUNCIL:
		map_points = []
		_council_choices(so, g)
	elif i >= HARVEST_FEAST:
		map_points = []
		_council.hide()
		_find.visible = i < CENSUS_ROLL or (i >= FLOOD_STAIR and i < SETTLEMENT_ATLAS)
		_find.text = "Find a community"
		_find.disabled = so.acumen < _cost(so, i)
		_effects.text = PROJECT_EFFECTS[i - HARVEST_FEAST]
		var plan: Dictionary = main.sim.get_acumen_project(_group, i)
		_terms.text = plan.text
		if i == SEISMOGRAPH and plan.has("station"):
			_find.show()
			_find.disabled = false
			_find.text = "Visit station"
			_terms.text = "No recent ground signals near the station." if plan.signals.is_empty() else "\n".join(plan.signals)
		_spend.text = "%s  (%s)" % [NAMES[i], _price(so, so.costs[i])]
		_spend.disabled = not plan.available
	elif i == RESERVE_CHARTER or i == TRADE_LENS:
		map_points = []
		_council.hide()
		_find.visible = i == RESERVE_CHARTER
		_find.text = "Find connected granaries"
		_find.disabled = so.acumen < _cost(so, i)
		_spend.text = "%s  (%s)" % ["Charter reserves" if i == RESERVE_CHARTER else "Acquire trade lens", _price(so, so.costs[i])]
		if i == RESERVE_CHARTER:
			var charter: Dictionary = main.sim.get_reserve_charter(_group)
			_effects.text = "For a generation, connected granary settlements send spare grain after ordinary trade. Donors keep six months of food."
			_spend.disabled = not charter.available
			_terms.text = "Choose connected settlements with granaries and secure food." if charter.members.is_empty() else ", ".join(charter.members)
			if charter.has("remaining"):
				_terms.text += "\n%s left on this charter." % ShellPage.seasons(charter.remaining)
		else:
			_effects.text = "Inspect a trade route to see its last cargo, its intermediate stops, and what was lost on the way."
			_terms.text = "The lens is ready. Select a route on the map." if so.trade_lens else ""
			_spend.disabled = so.trade_lens or so.acumen < _cost(so, i)
	else:
		_find.show()
		_council.hide()
		var effect: String = EFFECTS[i] if i < EFFECTS.size() else so.calling_effects[i]
		if i == PILOT:
			map_points = []
			effect = "From age 16, the pilot helps their people practise sailing twice as fast at a port with timber and fibre."
		elif i == BRIDGEWRIGHT:
			map_points = []
			effect = "From age 16, the bridgewright helps nearby river crossings justify construction with less traffic. The builders still need timber and labour."
		else:
			effect += " " + _audience(so, g, i)
		_effects.text = effect
		_find.text = "Find a peaceful contact" if _is_envoy(i) else "Find a new audience"
		_find.disabled = so.acumen < _cost(so, i)
		if i in [5, 6]:
			_effects.text += "\nAt 16 they influence their whole people. At 32 they renew that work. At 52 they reach peoples within 600 km of their birthplace."
		elif i in BIRTHS and i != PILOT and i != BRIDGEWRIGHT:
			_effects.text += "\nAt 16 they teach at home, at 32 across their people, at 52 within 600 km of their birthplace. The map shows today's homes."
		_spend.text = "%s  (%s)" % ["Begin a life" if i in BIRTHS else "Send envoys" if _is_envoy(i) else "Hold rite", _price(so, so.costs[i])]
		_spend.disabled = g.is_empty() or not (int(g.inspire) & (1 << i))
		_terms.text = "A promise or feeding a generation can earn %d Acumen. Bread for all also requires a weather rescue. Beat both Third Path forecasts for +1." % so.acumen_reward
		if so.acumen >= _cost(so, i) and _spend.disabled and not g.is_empty():
			_terms.text = "A Great Person already lives here." if i in BIRTHS else "This people already holds that belief."
			if _is_envoy(i):
				_terms.text = "No peaceful neighbour needs this intervention."
	_show_money(so)
	_show_goal()
	var using_now := {}
	for action in BIRTHS:
		using_now[action] = 0
	for community in main.groups():
		for practice in BIRTHS:
			if _in_use(community, practice):
				using_now[practice] += 1
	for child in _archive.get_children():
		_archive.remove_child(child)
		child.queue_free()
	if not so.lives.is_empty():
		_archive.add_child(UiTheme.heading("Great People"))
	for n in range(so.lives.size() - 1, -1, -1):
		var life: Dictionary = so.lives[n]
		var age := "Age %d" % life.age if life.age < 72 else "Born %d years ago" % life.age
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 6)
		var visit := UiTheme.button("%s   ·   %s" % [life.name, age], main.show_problem.bind(life.direction))
		visit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		row.add_child(visit)
		# Towns and Cities: the player may rename a Great Person, as a place or a people.
		row.add_child(UiTheme.button("Rename", main.rename_thing.bind({"kind": 4, "id": int(life.get("index", n)),
			"where": life.direction, "name": String(life.name), "what": "%s, %s at %s" % [life.name, NAMES[life.calling].to_lower(), life.place]})))
		_archive.add_child(row)
		if life.calling in [PILOT, BRIDGEWRIGHT]:
			_archive.add_child(UiTheme.note("%s at %s. Active from age 16 to 72." % [NAMES[life.calling], life.place]))
		else:
			_archive.add_child(UiTheme.note("%s at %s. %s. %s this tradition today." %
				[NAMES[life.calling], life.place, Part2Hud.count(life.taught, "gathering") if life.calling in [5, 6] else Part2Hud.count(life.taught, "community", "communities") + " taught",
				Part2Hud.count(using_now[life.calling], "community shows", "communities show")]))
