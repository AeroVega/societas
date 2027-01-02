# The age of life: what is said over the land (trouble, war, what is under the
# pointer) and the longer tools the workspace holds one at a time
# (shell/panel_page.gd): the powers and the one in hand, the Flame, Acumen,
# challenges, the river gauge, the histories. Where they stand is the shell's
# business (shell/game_shell.gd).
class_name Part2Hud
extends Control

const WAY_WORDS := ["Hunters and gatherers", "Fishers", "Herders", "Farmers", "River farmers"]
const HUNGER := Color(0.95, 0.36, 0.28)
const FOOD_CHANGE_YEARS := 0.01  # smaller forecasts read as little change per person
const SEASON_NAMES := ["sowing", "growing", "harvest", "lean season"]
# What the workspace can hold, and its title there.
const PANELS := {"powers": "Powers", "power": "The power in hand", "flame": "Carry the flame", "weather": "What the weather did",
	"acumen": "Help their people", "promises": "Challenges", "river": "River gauge", "trends": "Charts",
	"bowl": "The spare bowl", "record": "The record", "voices": "What people say"}

var main: Node
var _panels := {}           # id -> its content: on the shelf, or in the workspace
var _shelf := Control.new()
var _alerts: HBoxContainer
var _alert_buttons := {}    # kind -> [Button, Label]
var _alert_items := {}      # kind -> Array of {direction, line}
var _alert_cursor := {}     # kind -> next index shown
var _tools: Array[Button] = []
var _tool_prices: Array[Label] = []
var _tool_subtitles: Array[Label] = []
var _powers_balance: Label
var _powers_ready_btn: Button
var _powers_all_btn: Button
var _powers_ready_box: VBoxContainer
var _powers_all_box: VBoxContainer
var _powers_show_all := false
var _powers_user_chose := false
var _powers_layout_key := []
var _tool_names: PackedStringArray = PackedStringArray()
var _tool_icons: PackedStringArray = PackedStringArray()
var _river_text: Label
var _await_cast := -2
var _weather := preload("res://scripts/ui/weather_history.gd").new()
var _bowl := preload("res://scripts/ui/spare_bowl.gd").new()
var _flame := preload("res://scripts/ui/flame_panel.gd").new()
var _flame_seen := []
var _acumen := preload("res://scripts/ui/acumen.gd").new()
var _balance := -1
var _ages := []
var _promises := preload("res://scripts/ui/promises.gd").new()
var _route := preload("res://scripts/ui/route_follower.gd").new()   # follows a route's cargo
var _trend_plot: Control
var _trend_value: Label
var _trend_desc: Label
var _trend_acts: Label
var _trend_lowest_box: HBoxContainer
var _trend_lowest_label: Label
var _trend_visit: Button
var _trend_visit_group := -1
var _trend_visit_dir := Vector3.ZERO
var _trend_record_box: HBoxContainer
var _trend_record_label: Label
var _trend_record_visit: Button
var _trend_record_group := -1
var _trend_record_dir := Vector3.ZERO
var _trend_metric_buttons: Array[Button] = []
var _trend_metric_idx := 0
var _trend_compare: OptionButton
var _trend_compare_items: Array = []   # [{kind, id, label}]
var _trend_show_acts: CheckBox
var _trend_history: Dictionary = {}
var _trend_year := -1
# The powers, by what they change; TOOL_GROUPS gives each tool's.
const GROUPS := ["Weather", "Water", "Land", "Climate for a year", "Climate for ten years", "Living things"]
const TOOL_GROUPS := [0, 0, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 4, 1, 2, 5, 5, 5]
const TOOL_ICONS := ["rain", "sun", "river", "sculpt", "salt", "volcano", "sun", "rain", "river",
	"rain", "sun", "sun", "cold", "spring", "pass", "plague", "blight", "sprout"]
# What each does, in a line; the tip says the rest.
const TOOL_LINES := ["Half a year of rain over a region", "Half a year of sun; brings a flood down", "New land gets its water, for good; the old bed dries",
	"Raise or cut one district and the ground around it", "Only where the planet holds it, in a dry closed hollow", "Bleed the strain from a volcano or fault before it breaks",
	"Warm a cold growing season by up to 5°C", "Cool the land and bring a little rain", "Nine months of rain across 420 km",
	"Ten years with a third more rain", "Ten years with a third less rain", "Ten years up to 1.2°C warmer", "Ten years up to 1.2°C colder",
	"Deep water rises in dry country and runs to the sea", "Open a way through high, rough country, or close one", "Strikes one place, and spreads along trade",
	"Almost half the crop lost at one place, for six seasons", "A wild plant or herd crosses into new land"]
var _controls: VBoxContainer     # how the power in hand is set: which way, how far
var _controls_key := []
var _preview_box: VBoxContainer  # what it would do at the pointer
var _preview_key := ""
var _forecast_sites: Array = []
var _watched_flow := 0
var _tip: PanelContainer
var _tip_box: VBoxContainer
var _tip_key := ""
var _tip_ms := 0
var _last_mouse := Vector2(-1, -1)
var _tip_version := -1  # the snapshot the tip was last worked out for
var _tip_view := Transform3D()  # and the camera it was seen from
var _update_ms := 0
var _alerts_key := []
var _preview_ms := 0
var _preview_mode_key := ""
var _named_cache := {}
var _named_cache_key := []


func setup(main_node: Node) -> void:
	main = main_node
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_shelf.visible = false
	add_child(_shelf)
	_build_alerts()
	_build_powers()
	_build_panels()
	_build_tip()


# --- Builders -------------------------------------------------------------------------------

func _build_alerts() -> void:
	_alerts = HBoxContainer.new()
	_alerts.set_anchors_and_offsets_preset(Control.PRESET_CENTER_TOP)
	_alerts.offset_top = 68
	_alerts.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_alerts.alignment = BoxContainer.ALIGNMENT_CENTER
	_alerts.add_theme_constant_override("separation", 8)
	_alerts.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_alerts)
	for item in [["warning", UiTheme.WARN, "Warnings: trouble coming. Click to look at the next."],
			["hunger", HUNGER, "Hunger now. Click to look at the next."],
			["raid", Color(1.0, 0.55, 0.35), "Raiders may come. Click to look at the next."],
			["war", Color(1.0, 0.42, 0.32), "War. Click to look at it."]]:
		var kind: String = item[0]
		var b := UiIcons.button(kind, item[2], func(): _next_alert(kind), " ", 18.0)
		b.focus_mode = Control.FOCUS_ALL
		var icon: UiIcons.IconView = b.get_meta("icon")
		icon.colour = item[1]
		var count: Label = (b.get_child(0) as HBoxContainer).get_child(1)
		count.add_theme_color_override("font_color", item[1])
		b.visible = false
		UiIcons.solid(b)
		_alerts.add_child(b)
		_alert_buttons[kind] = [b, count, String(item[2])]
		_alert_items[kind] = []
		_alert_cursor[kind] = 0


# Every power in one list, each with what it does and its price. Choosing one
# takes it in hand; the workspace then shows what it would do (the "power" panel).
func _build_powers() -> void:
	var list := _panel("powers", 12)
	_powers_balance = ShellTheme.label("", ShellTheme.BODY, ShellTheme.MANA, ShellTheme.medium())
	list.add_child(_powers_balance)
	var scope := HBoxContainer.new()
	scope.add_theme_constant_override("separation", 6)
	list.add_child(scope)
	_powers_ready_btn = ShellTheme.button("Ready now", func():
		_powers_user_chose = true
		set_powers_show_all(false), "TabButton")
	_powers_ready_btn.toggle_mode = true
	_powers_ready_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scope.add_child(_powers_ready_btn)
	_powers_all_btn = ShellTheme.button("All powers (18)", func():
		_powers_user_chose = true
		set_powers_show_all(true), "TabButton")
	_powers_all_btn.toggle_mode = true
	_powers_all_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	scope.add_child(_powers_all_btn)
	_powers_ready_box = VBoxContainer.new()
	_powers_ready_box.add_theme_constant_override("separation", 8)
	list.add_child(_powers_ready_box)
	_powers_all_box = VBoxContainer.new()
	_powers_all_box.add_theme_constant_override("separation", 18)
	list.add_child(_powers_all_box)
	var groups: Array[VBoxContainer] = []
	for title in GROUPS:
		var box := VBoxContainer.new()
		box.add_theme_constant_override("separation", 6)
		box.add_child(ShellTheme.label(title, ShellTheme.SECTION, ShellTheme.GOLD_SOFT, ShellTheme.heading_font()))
		_powers_all_box.add_child(box)
		groups.append(box)
	var rules: Dictionary = SimCore.society_rules()
	var defs := [
		["rain", "Rain", 0, "", int(rules["tools"][0]["cost"]), "Rain: half a year of rain over a region. Waters fields; too much floods rivers; the air downwind dries."],
		["sun", "Clear skies", 1, "", int(rules["tools"][1]["cost"]), "Clear skies: half a year of sun. Brings a flood down; can parch fields; the rain falls downwind."],
		["river", "Move a river", main.RIVER_TOOL, "", int(rules["river"]["cost"]), "Move a river: for good. New land gets its water; the old bed dries."],
		["sculpt", "Shape the land", main.SHAPE_TOOL, "", -1, "Shape the land: raise or cut one district and the ground around it. {tool_flip}: raise or lower; {tool_less} {tool_more} or Ctrl-wheel: how far. Costs by the ground moved. What people do with it is theirs."],
		["salt", "Lay bare salt", main.REVEAL_TOOL, "", int(rules["ground"]["reveal_cost"]), "Lay bare salt: only where the planet holds it, in a closed hollow in dry country. Nowhere else, and then free."],
		["volcano", "Ease the ground", main.EASE_TOOL, "", -1, "Ease the ground: bleed the strain from a restless volcano or fault near the pointer, so the eruption or earthquake building there never comes. Costs more the sooner it would. The people feel only small tremors."],
	]
	var tips := [
		"Warm a cold growing season by up to 5°C. Winds carry 15% of the rain away.",
		"Cool the land by up to 2.5°C and add 55 mm of rain. Watch for cold damage.",
		"Bring nine months of rain across 420 km. Check downstream floods and the dry shadow.",
	]
	for i in tips.size():
		var rule: Dictionary = main.weather_rule(6 + i)
		defs.append([["sun", "rain", "river"][i], rule.name, 6 + i, "", int(rule.cost), tips[i]])
	# Powers That Grow: weather over years, then a spring, a pass, plague and blight.
	var decade_tips := [
		"Ten years with a third more rain over a province. Fields and rivers swell; the air downwind is drier; floods and waterlogging follow too much.",
		"Ten years with a third of the rain held back. Rivers shrink and fields parch; the water falls downwind.",
		"Ten years up to 1.2°C warmer. Cold lands gain a longer season; hot, dry lands lose.",
		"Ten years up to 1.2°C colder. Hot lands gain; cold lands near their limit lose their crops.",
	]
	for i in decade_tips.size():
		var rule: Dictionary = main.weather_rule(9 + i)
		defs.append([TOOL_ICONS[9 + i], rule.name, 9 + i, "", int(rule.cost), decade_tips[i]])
	var pw: Dictionary = rules["powers"]
	defs.append(["spring", "Raise a spring", main.SPRING_TOOL, "", int(pw["spring_cost"]),
		"Raise a great spring in dry country: deep water rises and runs to the sea as a river. Land along it grows food; the wells of the dry land around it fall."])
	defs.append(["pass", "A pass", main.PASS_TOOL, "", int(pw["pass_cost"]),
		"Open a pass through high, rough country (a rockfall cleared), or close one ({tool_flip}). Traders, settlers and raiders all use what it opens."])
	defs.append(["plague", "Plague", main.PLAGUE_TOOL, "", int(pw["plague_cost"]),
		"Bring a plague on one place. It kills, worst in crowded towns and cities, and is carried along trade and to near neighbours, weaker at each step. Those it strikes are spared another for a lifetime."])
	defs.append(["blight", "Blight", main.BLIGHT_TOOL, "", int(pw["blight_cost"]),
		"Bring a blight on one place's fields: almost half the crop lost for six seasons, carried to farms near by and along trade."])
	defs.append(["sprout", "Let wild life spread", main.SPREAD_TOOL, "", int(pw["spread_cost"]),
		"Let the wild ancestor of a crop ({tool_flip}: or of a herd) cross into new land: seed on the wind or a current, a herd over a land bridge or winter ice. It grows wild there; whether people tame it is theirs. The Crops and herds view shows where each grows."])
	for d in defs:
		var tool: int = d[2]
		# Powers That Grow: a weather tool's or a power's price grows with the people it touches.
		var scaled: bool = main.is_weather(tool) or main.is_power(tool)
		var price := ("%d+" if scaled else "%d") % d[4] if int(d[4]) >= 0 else "by reach"
		if scaled:
			d[5] += " The price shown is over empty land; it grows with the people it touches."
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 10)
		var icon := UiIcons.view(d[0], 20.0)
		icon.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
		row.add_child(icon)
		var says := VBoxContainer.new()
		says.add_theme_constant_override("separation", 1)
		says.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		says.mouse_filter = Control.MOUSE_FILTER_IGNORE
		says.add_child(ShellTheme.label(d[1], ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.medium()))
		var sub := ShellPage.small(TOOL_LINES[tool])
		says.add_child(sub)
		row.add_child(says)
		var cost := ShellTheme.label(price, ShellTheme.BODY, ShellTheme.MANA, ShellTheme.medium(), false)
		cost.set_meta("price", price)
		cost.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
		row.add_child(cost)
		var b := ShellTheme.row_button(row, func(): main.set_tool(tool if main.weather_tool != tool else -1), "%s, %s Mana" % [d[1], price])
		# Standard Controls: the tool's slot key, the same slot as its kind of power before the age of life.
		Controls.tip(b, "{tool_%d}  ·  %s" % [main.slot_of_tool(tool) + 1, d[5]])
		b.toggle_mode = true
		groups[TOOL_GROUPS[tool]].add_child(b)
		_tools.append(b)
		_tool_prices.append(cost)
		_tool_subtitles.append(sub)
		_tool_names.append(String(d[1]))
		_tool_icons.append(String(d[0]))
	var held := _panel("power", 16)
	_controls = VBoxContainer.new()
	_controls.add_theme_constant_override("separation", 10)
	held.add_child(_controls)
	_preview_box = VBoxContainer.new()
	_preview_box.add_theme_constant_override("separation", 8)
	held.add_child(_preview_box)


func set_powers_show_all(show_all: bool) -> void:
	_powers_user_chose = true
	_powers_show_all = show_all
	_powers_layout_key = []
	if main != null and not main.state.is_empty():
		_sync_powers_catalogue(main.state)
	if main != null and main.ui != null and main.ui.shell != null:
		main.ui.shell.refit()


func _sync_powers_catalogue(state: Dictionary) -> void:
	if _powers_ready_box == null or _powers_all_box == null or main == null:
		return
	var so: Dictionary = state.get("society", {})
	if so.is_empty():
		return
	if not _powers_user_chose:
		_powers_show_all = main.free_play()
	var k := ChronicleCatalogue.powers_cache_key(main, state, _powers_show_all)
	if k == _powers_layout_key:
		return
	_powers_layout_key = k
	var free: bool = main.free_play()
	var mana := float(so.get("mana", 0.0))
	var plan := ChronicleCatalogue.powers_plan(main, state)
	var ready: Array = plan["ready"]
	var coming: Array = plan["coming_soon"]
	var all_info: Array = plan["all"]

	_powers_balance.visible = not free
	if not free:
		_powers_balance.text = "You have %s Mana · earned at harvest and from history" % mana_held(mana)
	_powers_ready_btn.text = "Ready now (%d)" % ready.size()
	_powers_ready_btn.set_pressed_no_signal(not _powers_show_all)
	_powers_all_btn.text = "All powers (%d)" % _tools.size()
	_powers_all_btn.set_pressed_no_signal(_powers_show_all)
	_powers_ready_box.visible = not _powers_show_all
	_powers_all_box.visible = _powers_show_all

	# Update every full-catalogue button's subtitle with truthful requirements (no hover needed).
	for i in mini(_tools.size(), all_info.size()):
		var info: Dictionary = all_info[i]
		var req := String(info["requirement"])
		var base_line := String(TOOL_LINES[i])
		_tool_subtitles[i].text = base_line if req == "" else "%s · %s" % [base_line, req]
		_tools[i].accessibility_name = "%s, %s. %s" % [
			_tool_names[i],
			"free" if free else "%s Mana" % String(_tool_prices[i].get_meta("price")),
			_tool_subtitles[i].text]

	if _powers_show_all:
		return

	ShellTheme.empty(_powers_ready_box)
	if ready.is_empty():
		_powers_ready_box.add_child(ShellPage.status_banner("mana", "No powers are affordable right now",
			"You have %s Mana. Let harvests pass or complete a challenge to earn more." % mana_held(mana), ShellTheme.MANA))
	else:
		_powers_ready_box.add_child(ShellTheme.label("Ready to use now", ShellTheme.SECTION, ShellTheme.GOLD_SOFT, ShellTheme.heading_font()))
		for info in ready:
			_powers_ready_box.add_child(_ready_power_row(info, free))
	if not coming.is_empty():
		var gap := Control.new()
		gap.custom_minimum_size.y = 6
		_powers_ready_box.add_child(gap)
		_powers_ready_box.add_child(ShellTheme.label("Coming into reach", ShellTheme.SECTION, ShellTheme.GOLD_SOFT, ShellTheme.heading_font()))
		for info in coming:
			_powers_ready_box.add_child(_coming_power_row(info, free))
	var more_gap := Control.new()
	more_gap.custom_minimum_size.y = 4
	_powers_ready_box.add_child(more_gap)
	var browse := ShellTheme.button("Browse full catalogue (all %d powers)" % _tools.size(), func():
		_powers_user_chose = true
		set_powers_show_all(true), "QuietButton")
	browse.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	_powers_ready_box.add_child(browse)


func _ready_power_row(info: Dictionary, free: bool) -> Button:
	var tool := int(info["tool"])
	var price := "" if free else String(_tool_prices[tool].get_meta("price"))
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	var icon := UiIcons.view(_tool_icons[tool], 20.0)
	icon.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
	row.add_child(icon)
	var says := VBoxContainer.new()
	says.add_theme_constant_override("separation", 1)
	says.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	says.mouse_filter = Control.MOUSE_FILTER_IGNORE
	says.add_child(ShellTheme.label(_tool_names[tool], ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.medium()))
	says.add_child(ShellPage.small(TOOL_LINES[tool]))
	row.add_child(says)
	if price != "":
		var cost_lbl := ShellTheme.label(price, ShellTheme.BODY, ShellTheme.MANA, ShellTheme.medium(), false)
		cost_lbl.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
		row.add_child(cost_lbl)
	var b := ShellTheme.row_button(row, func(): main.set_tool(tool if main.weather_tool != tool else -1),
		"%s, %s. %s" % [_tool_names[tool], "free" if free else "%s Mana" % price, TOOL_LINES[tool]])
	b.name = "ReadyPower%d" % tool
	b.toggle_mode = true
	b.set_pressed_no_signal(main.weather_tool == tool)
	if _tools[tool].has_meta("_base_tip"):
		b.tooltip_text = String(_tools[tool].get_meta("_base_tip"))
	else:
		b.tooltip_text = _tools[tool].tooltip_text
	return b


func _coming_power_row(info: Dictionary, free: bool) -> Button:
	var tool := int(info["tool"])
	var price := "" if free else String(_tool_prices[tool].get_meta("price"))
	var req := String(info["requirement"])
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	var icon := UiIcons.view(_tool_icons[tool], 18.0, ShellTheme.MUTED)
	icon.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
	row.add_child(icon)
	var says := VBoxContainer.new()
	says.add_theme_constant_override("separation", 1)
	says.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	says.mouse_filter = Control.MOUSE_FILTER_IGNORE
	says.add_child(ShellTheme.label(_tool_names[tool], ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.medium()))
	says.add_child(ShellPage.small(req if req != "" else TOOL_LINES[tool]))
	row.add_child(says)
	if price != "":
		var cost_lbl := ShellTheme.label(price, ShellTheme.BODY, ShellTheme.MANA if bool(info["affordable"]) else ShellTheme.LOSS, ShellTheme.medium(), false)
		cost_lbl.size_flags_vertical = Control.SIZE_SHRINK_BEGIN
		row.add_child(cost_lbl)
	var b := ShellTheme.row_button(row, func():
		if bool(info["affordable"]):
			main.set_tool(tool)
		else:
			_powers_user_chose = true
			set_powers_show_all(true),
		"%s, %s. %s" % [_tool_names[tool], "free" if free else "%s Mana" % price, req], "ListRow")
	b.name = "ComingPower%d" % tool
	b.tooltip_text = req if req != "" else TOOL_LINES[tool]
	return b


# A Ledger for a Growing World: the view bar, above the continent map. The society's own
# views first (Alt+1 to Alt+9), then the planet's physical layers in a menu, then the ledger.


# A panel's content, on the shelf until the workspace asks for it.
func _panel(id: String, gap := 8) -> VBoxContainer:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", gap)
	adopt(id, box)
	return box


func adopt(id: String, content: Control) -> void:
	content.name = id.capitalize()
	content.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_shelf.add_child(content)
	_panels[id] = content


func _build_panels() -> void:
	for pair in [["bowl", _bowl], ["flame", _flame], ["weather", _weather], ["acumen", _acumen], ["promises", _promises]]:
		adopt(pair[0], pair[1])
		pair[1].setup(main)
	_route.setup(main)
	_river_text = ShellPage.para("")
	_panel("river").add_child(_river_text)
	var trend := _panel("trends", 10)
	var pills := HFlowContainer.new()
	pills.add_theme_constant_override("h_separation", 6)
	pills.add_theme_constant_override("v_separation", 6)
	trend.add_child(pills)
	var trend_script := preload("res://scripts/ui/society_trend.gd")
	for i in trend_script.METRIC_NAMES.size():
		var idx := i
		var b := ShellTheme.button(trend_script.METRIC_NAMES[i], func(): _select_trend_metric(idx), "TabButton")
		b.toggle_mode = true
		b.set_pressed_no_signal(i == 0)
		pills.add_child(b)
		_trend_metric_buttons.append(b)
	_trend_desc = ShellPage.small(trend_script.METRIC_DESCRIPTIONS[0])
	trend.add_child(_trend_desc)
	var bar := HBoxContainer.new()
	bar.add_theme_constant_override("separation", 12)
	trend.add_child(bar)
	var cmp_lbl := ShellTheme.label("Compare with", ShellTheme.SMALL, ShellTheme.MUTED, null, false)
	cmp_lbl.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	bar.add_child(cmp_lbl)
	_trend_compare = OptionButton.new()
	_trend_compare.add_item("World only")
	_trend_compare.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_trend_compare.fit_to_longest_item = false
	_trend_compare.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	_trend_compare.item_selected.connect(_on_trend_compare_selected)
	bar.add_child(_trend_compare)
	_trend_show_acts = CheckBox.new()
	_trend_show_acts.text = "Show your acts"
	_trend_show_acts.button_pressed = true
	_trend_show_acts.focus_mode = Control.FOCUS_NONE
	_trend_show_acts.toggled.connect(func(on: bool): _trend_plot.set_show_acts(on))
	bar.add_child(_trend_show_acts)
	_trend_plot = trend_script.new()
	_trend_plot.point_changed.connect(_on_trend_point)
	trend.add_child(_trend_plot)
	_trend_value = ShellPage.para("")
	trend.add_child(_trend_value)
	_trend_lowest_box = HBoxContainer.new()
	_trend_lowest_box.add_theme_constant_override("separation", 10)
	_trend_lowest_box.visible = false
	trend.add_child(_trend_lowest_box)
	_trend_lowest_label = ShellPage.para("", ShellTheme.LOSS)
	_trend_lowest_box.add_child(_trend_lowest_label)
	_trend_visit = ShellTheme.button("Visit", func(): _visit_trend_place(_trend_visit_group, _trend_visit_dir))
	_trend_lowest_box.add_child(_trend_visit)
	_trend_acts = ShellPage.small("", ShellTheme.ACCENT)
	_trend_acts.visible = false
	trend.add_child(_trend_acts)
	_trend_record_box = HBoxContainer.new()
	_trend_record_box.add_theme_constant_override("separation", 10)
	_trend_record_box.visible = false
	trend.add_child(_trend_record_box)
	_trend_record_label = ShellPage.small("")
	_trend_record_box.add_child(_trend_record_label)
	_trend_record_visit = ShellTheme.button("Visit", func(): _visit_trend_place(_trend_record_group, _trend_record_dir), "QuietButton")
	_trend_record_box.add_child(_trend_record_visit)


# --- The workspace borrows a panel, and gives it back (shell/panel_page.gd) ------------------

func lend_panel(id: String, to: Control) -> void:
	var content: Control = _panels[id]
	content.reparent(to, false)
	content.visible = true
	if main.weather_tool >= 0 and id != "power":
		main.set_tool(-1)
	match id:
		"powers":
			if not _powers_user_chose:
				_powers_show_all = main.free_play()
			_powers_layout_key = []
			_sync_powers_catalogue(main.state)
		"record":
			main.history_panel.refresh(true)
		"voices":
			main.chronicles_panel.refresh(true)
		"trends":
			_refresh_trend(main.state, true)
		"river":
			_refresh_river(main.state)
		"bowl":
			_bowl.refresh(main.state.society, true)
		"weather":
			_weather.refresh(main.state.society, true)
		"promises":
			_promises.refresh(main.state.society, true)
		"flame":
			_flame.refresh(main.state.society)


func take_panel_back(id: String) -> void:
	var content: Control = _panels[id]
	content.reparent(_shelf, false)
	match id:
		"record", "voices":
			content.visible = false
			main.history_panel.end_chain()
		"acumen":
			main.globe.set_selected(-1)
		"river":
			main.society_view.focus_river(Vector3.ZERO)
		"power":
			if main.weather_tool >= 0:
				main.set_tool(-1)


# The title of the power in hand, and the one or two things to press at its foot.
func panel_title(id: String) -> String:
	if id == "power" and main.weather_tool >= 0:
		return main.tool_name(main.weather_tool)
	return PANELS[id]


func panel_subtitle(id: String) -> String:
	match id:
		"powers":
			return ("Everything is free in Sandbox" if main.sandbox_world() else "Experimental: free, anywhere on the planet") if main.free_play() else "Choose one, then a place on the map"
		"power":
			if main.weather_target != Vector3.ZERO:
				return "Time waits while you compare"
			return "Lasting: this can't be taken back" if main.weather_tool in [main.RIVER_TOOL, main.SPRING_TOOL, main.PASS_TOOL] else ("Nothing is spent until you cast it" if main.is_weather(main.weather_tool) else "Nothing is spent until you click the land")
		"acumen":
			return "Great People, rites and projects"
		"record":
			return "What happened, why, and what it led to"
		"voices":
			return "Newest first. Many voices about one thing mark real trouble"
		"flame":
			return "One community and its descendants, for 25 years"
		"trends":
			return "Hover for point values, click to pin a year, and compare a people or place with the world"
	return ""


func panel_width(id: String) -> float:
	return 900.0 if id == "trends" else GameShell.WIDTH


func panel_key(id: String) -> Array:
	if id == "power":
		return [main.weather_tool, main.weather_target != Vector3.ZERO, main.forecast_ready(main.state.get("preview", {})),
			main.state.get("preview", {}).get("affordable", true)]
	return [main.free_play()]


func panel_footer(id: String) -> Array[Control]:
	var out: Array[Control] = []
	if id != "power" or main.weather_tool < 0:
		return out
	out.append(Controls.caption(ShellTheme.button("", func(): main.set_tool(-1)), "Put it away"))
	if main.weather_target != Vector3.ZERO:
		var preview: Dictionary = main.state.get("preview", {})
		var ready: bool = main.forecast_ready(preview)
		var afford: bool = preview.get("affordable", true)
		var cast := ShellTheme.button("Cast " + main.tool_name(main.weather_tool).to_lower(), main.cast_pinned_weather, "PrimaryButton")
		cast.disabled = not ready or not afford
		if cast.disabled:
			cast.tooltip_text = "Waiting for the weather forecast to finish." if not ready else "Not enough Mana yet for this cast."
		out.append(cast)
	return out


# From a key or a button: show it, or put it away.
func toggle_panel(id: String) -> void:
	if not main.panel_open_to_player(id):
		main.ui.flash("This belongs to the retired management layer, which Options can bring back.")
		return
	if UiMotion.is_shown(main.ledger_panel):
		main.ledger_panel.toggle()
	if main.ui.shell.panel_open(id):
		main.ui.shell.close_panel(id)
	else:
		main.ui.shell.open_panel(id)


func close_readings() -> void:
	_route.stop_follow()
	if main.ui.shell.panel_open():
		main.ui.shell.close_panel()


func reset_readings() -> void:
	close_readings()
	_trend_year = -1
	_weather.reset()
	_flame.reset()
	_flame_seen = []
	_balance = -1
	_ages.clear()
	_await_cast = -2
	_powers_show_all = false
	_powers_user_chose = false
	_powers_layout_key = []


func await_weather(previous: int, preview: Dictionary) -> void:
	_await_cast = previous
	_weather.expect_cast(preview)


func toggle_bowl() -> void:
	if main.state.society.bowl.is_empty() or not main.managing():
		return
	if not main.ui.shell.panel_open("bowl"):
		main.set_paused(true, "the spare bowl is open")
	toggle_panel("bowl")


func gift_journey() -> Dictionary:
	return _bowl.journey() if main.weather_tool < 0 else {}


func toggle_flame(group := -1) -> void:
	if group >= 0 and main.ui.shell.panel_open("flame"):
		_flame.begin(group)
		return
	toggle_panel("flame")
	if main.ui.shell.panel_open("flame"):
		_flame.begin(group)


func preview_handoff() -> void:
	toggle_flame()
	_flame.preview_handoff()


func fire_sites() -> Array:
	if main.weather_tool >= 0:
		return []
	return _acumen.map_points if _acumen.is_visible_in_tree() else _flame.map_points()


func select_branch(id: int) -> void:
	if _acumen.is_visible_in_tree():
		_acumen.select_home(id)
	else:
		_flame.select_branch(id)


func _update_fire(so: Dictionary) -> void:
	var f: Dictionary = so.flame
	if main.managing() and not _flame_seen.is_empty() and _flame_seen[0] == f.origin and f.origin >= 0:
		if f.get("outcome", -1) >= 0 and _flame_seen[4] < 0:
			if not _flame.is_visible_in_tree():
				toggle_flame()
			var result := "You beat both forecasts!" if f.score > f.forecast else "The Third Path has ended."
			var camp := " A new band set out." if f.camp else (" No band left in those years." if f.expected_camp else "")
			main.ui.flash("%s %d well-fed seasons.%s" % [result, f.score, camp])
		elif so.bowl.get("record", -1) >= 0 and _flame_seen[3] != so.bowl.record:
			main.ui.flash("A gift reached a hungry home. World shows its journey, under the spare bowl.")
		elif f.verdict >= 0 and _flame_seen[2] == -1:
			main.ui.flash(Controls.text("The generation has ended. {flame} opens the flame's verdict."))
		elif _flame_seen[1] < f.branches:
			main.ui.flash("A new branch has left home. Who should carry the flame?")
	_flame_seen = [f.origin, f.branches, f.verdict, so.bowl.get("record", -1), f.get("outcome", -1)]


# Where the flame stands, in a line (the World page).
func flame_line(so: Dictionary) -> String:
	var f: Dictionary = so.get("flame", {})
	if f.is_empty():
		return ""
	if f.forecast >= 0 and f.outcome < 0:
		return "Third Path: %d of %d seasons fed, %d left" % [f.score, f.forecast + 1, f.horizon - f.progress]
	if f.active:
		return "%d of %d seasons fed" % [f.fed, f.goal]
	return "The verdict is in" if f.verdict >= 0 else "Follow one community and its descendants for 25 years"


func challenge_line(so: Dictionary) -> String:
	var active: Dictionary = so.get("challenges", {}).get("active", {})
	if not active.is_empty():
		return "%s, %s" % [active.title, active.target]
	var p: Dictionary = so.get("promises", {})
	if not p.is_empty() and p.current >= 0:
		var v: Dictionary = p.choices[p.current]
		if p.elapsed < p.duration:
			return "%s: %d of %d seasons, %d left" % [v.name, v.hits, v.goal, p.duration - p.elapsed]
		return "%s: %s" % [v.name, "kept" if v.kept else "broken"]
	return "A goal to meet" if main.free_play() else "A goal to meet, for Mana and Acumen"


func toggle_weather() -> void:
	toggle_panel("weather")


func _update_acumen(so: Dictionary) -> void:
	var notice := ""
	if _balance >= 0 and so.acumen > _balance:
		notice = "+%d Acumen. Choose a birthplace or hold a rite." % (so.acumen - _balance)
	elif _balance > so.acumen:
		notice = "Acumen spent. Open the Record to see what changed."
	for i in so.lives.size():
		var life: Dictionary = so.lives[i]
		if i >= _ages.size():
			if _balance >= 0:
				notice = "%s is born at %s." % [life.name, life.place]
			_ages.append(life.age)
		if _ages[i] != life.age:
			for age in [16, 32, 52, 72, 100, 500, 1000]:
				if _ages[i] < age and life.age >= age:
					if age < 72:
						var reached := count(life.taught, "gathering") if life.calling in [5, 6] else count(life.taught, "community", "communities")
						notice = "%s at %d. Lessons have reached %s." % [life.name, age, reached]
					elif age == 72:
						notice = "%s has died. Their birthplace is under Help their people." % life.name
					else:
						notice = "%d years since the birth of %s. See what remains under Help their people." % [age, life.name]
			_ages[i] = life.age
	_balance = so.acumen
	if not notice.is_empty() and main.managing():
		main.ui.flash(notice)


func toggle_acumen() -> void:
	var opening: bool = not main.ui.shell.panel_open("acumen")
	var cell := -1
	if main.ui.shell.showing() == "place":
		cell = int(main.sim.get_group(int(main.ui.shell.about().get("group", -1))).get("cell", -1))
	elif main.selected_cell >= 0:
		cell = main.selected_cell
	toggle_panel("acumen")
	if opening and main.managing():
		main.set_paused(true, "Acumen is open")
		_acumen.begin(cell)


# A click on the map while helping people picks who.
func pick_community(direction: Vector3) -> bool:
	return _acumen.pick(direction)


func pick_place(id: int) -> bool:
	if not _acumen.is_visible_in_tree():
		return false
	_acumen.select_home(id)
	return true


func find_people(id: int) -> Dictionary:
	for p in main.state.get("society", {}).get("peoples", []):
		if int(p["id"]) == id:
			return p
	return {}


func open_resources(at: Vector3) -> void:
	main.ui.shell.open("land", {"group": -1, "direction": at})


# From a place's or a route's page: help for the people at one place, with a choice made.
func open_acumen_at(group: int, choice: int) -> void:
	var g: Dictionary = main.sim.get_group(group)
	if g.is_empty() or not main.managing():
		return
	main.ui.shell.open_panel("acumen")
	_acumen.begin(int(g.cell), group)
	if choice >= 0:
		_acumen.select_choice(choice)
	else:
		_acumen.show_all()   # everything there is, each with its price


func toggle_promises() -> void:
	toggle_panel("promises")


func toggle_trends() -> void:
	toggle_panel("trends")


func select_river(direction: Vector3) -> void:
	main.ui.shell.open_panel("river", "new")
	main.society_view.focus_river(direction)
	_refresh_river(main.state)


func _refresh_river(state: Dictionary) -> void:
	var reading: Dictionary = main.society_view.river_reading(state)
	if reading.is_empty():
		_river_text.text = "No reading is available at the selected reach."
		return
	var last := float(reading["last_flow"])
	var expected := float(reading.get("expected_flow", 1.0))
	if reading.get("has_reading", false):
		_river_text.text = "Last season · %d%% of usual flow" % roundi(last * 100.0)
		if last > 1.5:
			_river_text.text += "\nHigh water"
	else:
		_river_text.text = "Waiting for the first complete season."
	if reading.get("improved", false):
		_river_text.text += "\nExpected this season · %d%% of usual flow" % roundi(expected * 100.0)


func _select_trend_metric(idx: int) -> void:
	_trend_metric_idx = idx
	for i in _trend_metric_buttons.size():
		_trend_metric_buttons[i].set_pressed_no_signal(i == idx)
	_trend_desc.text = _trend_plot.METRIC_DESCRIPTIONS[idx]
	_trend_plot.set_metric(idx)


func _on_trend_compare_selected(idx: int) -> void:
	if idx <= 0 or idx - 1 >= _trend_compare_items.size():
		_trend_plot.set_comparison("", -1, "")
		return
	var item: Dictionary = _trend_compare_items[idx - 1]
	_trend_plot.set_comparison(String(item["kind"]), int(item["id"]), String(item["label"]))


func _visit_trend_place(group_id: int, dir: Vector3) -> void:
	if group_id >= 0 and not main.sim.get_group(group_id).is_empty():
		main.ui.shell.open_place(group_id, true)
	elif dir != Vector3.ZERO:
		main.travel.to(dir)


func _on_trend_point(info: Dictionary) -> void:
	if info.is_empty():
		_trend_value.text = "Waiting for annual samples."
		_trend_lowest_box.visible = false
		_trend_acts.visible = false
		return
	var parts := PackedStringArray()
	for v in info.get("values", []):
		parts.append("%s: %s" % [String(v["label"]), String(v["text"])])
	if String(info.get("compare", "")) != "":
		parts.append(String(info["compare"]))
	var tag := " (pinned — click chart to unpin)" if info.get("pinned", false) else ("" if info.get("hovering", false) else " (latest)")
	_trend_value.text = "Year %d%s  ·  %s" % [int(info["year_num"]), tag, "   ·   ".join(parts)]
	var pname := String(info.get("poorest_name", ""))
	var pgroup := int(info.get("poorest_group", -1))
	var show_lowest := _trend_metric_idx in [2, 3] and (pname != "" or info.has("poorest_months"))
	_trend_lowest_box.visible = show_lowest
	if show_lowest:
		var mo := float(info.get("poorest_months", 0.0))
		if pname != "":
			_trend_lowest_label.text = "Lowest reserve in year %d: %s (%.1f months)" % [int(info["year_num"]), pname, mo]
		else:
			_trend_lowest_label.text = "Lowest reserve in year %d: %.1f months (place name recorded from newer years onward)" % [int(info["year_num"]), mo]
		var dirs: Dictionary = _trend_history.get("group_directions", {})
		_trend_visit_group = pgroup
		_trend_visit_dir = dirs.get(pgroup, Vector3.ZERO)
		var can_visit: bool = (pgroup >= 0 and not (main.sim.get_group(pgroup) as Dictionary).is_empty()) or _trend_visit_dir != Vector3.ZERO
		_trend_visit.visible = pname != "" and can_visit
		_trend_visit.text = "Visit %s" % pname
	var near_acts: Array = info.get("acts", [])
	_trend_acts.visible = not near_acts.is_empty()
	if not near_acts.is_empty():
		var alines := PackedStringArray()
		for a in near_acts.slice(0, 3):
			alines.append("Your act (Year %d): %s" % [Game.part2_year(float(a["years"])), String(a["title"])])
		_trend_acts.text = "\n".join(alines)


func _refresh_trend(state: Dictionary, force := false) -> void:
	var year := int(state.get("society", {}).get("year_index", 0))
	if year == _trend_year and not force:
		return
	_trend_year = year
	var history: Dictionary = main.sim.get_scores()
	_trend_history = history
	# Rebuild comparison dropdown while keeping the current selection if still alive.
	var prev_key := ""
	if _trend_compare.selected > 0 and _trend_compare.selected - 1 < _trend_compare_items.size():
		var cur: Dictionary = _trend_compare_items[_trend_compare.selected - 1]
		prev_key = "%s:%d" % [cur["kind"], int(cur["id"])]
	_trend_compare.clear()
	_trend_compare.add_item("World only")
	_trend_compare_items.clear()
	var pick := 0
	for p in history.get("people_list", []):
		var label := "People: %s (%s)" % [chip_name(p), short_number(float(p["population"]))]
		_trend_compare.add_item(label)
		_trend_compare_items.append({"kind": "people", "id": int(p["id"]), "label": chip_name(p)})
		if prev_key == "people:%d" % int(p["id"]):
			pick = _trend_compare_items.size()
	for g in history.get("place_list", []):
		var label := "Place: %s (%s)" % [String(g["name"]), short_number(float(g["population"]))]
		_trend_compare.add_item(label)
		_trend_compare_items.append({"kind": "place", "id": int(g["id"]), "label": String(g["name"])})
		if prev_key == "place:%d" % int(g["id"]):
			pick = _trend_compare_items.size()
	_trend_compare.select(pick)
	if pick == 0:
		_trend_plot.set_comparison("", -1, "")
	_trend_plot.set_history(history, _trend_metric_idx)
	# Highlight the single lowest food-reserve year on record so "when did food fall, and where?" is immediate.
	var yrs: PackedFloat64Array = history.get("years", PackedFloat64Array())
	var poorest: PackedFloat64Array = history.get("poorest", PackedFloat64Array())
	var pnames: PackedStringArray = history.get("poorest_name", PackedStringArray())
	var pgroups: PackedInt32Array = history.get("poorest_group", PackedInt32Array())
	if not yrs.is_empty() and poorest.size() == yrs.size():
		var worst_i := 0
		for i in range(1, poorest.size()):
			if poorest[i] < poorest[worst_i]:
				worst_i = i
		var wname := String(pnames[worst_i]) if worst_i < pnames.size() else ""
		var wgrp := int(pgroups[worst_i]) if worst_i < pgroups.size() else -1
		var wmo := poorest[worst_i] * 12.0
		_trend_record_label.text = "Lowest reserve on record: Year %d · %.1f months%s" % [
			Game.part2_year(yrs[worst_i]), wmo, (" at %s" % wname) if wname != "" else ""]
		var dirs: Dictionary = history.get("group_directions", {})
		_trend_record_group = wgrp
		_trend_record_dir = dirs.get(wgrp, Vector3.ZERO)
		var can_v: bool = (wgrp >= 0 and not (main.sim.get_group(wgrp) as Dictionary).is_empty()) or _trend_record_dir != Vector3.ZERO
		_trend_record_visit.visible = wname != "" and can_v
		_trend_record_visit.text = "Visit %s" % wname
		_trend_record_box.visible = true
	else:
		_trend_record_box.visible = false


func _build_tip() -> void:
	_tip = PanelContainer.new()
	_tip.theme_type_variation = "TipPanel"
	add_child(_tip)
	_tip.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_tip_box = VBoxContainer.new()
	_tip_box.add_theme_constant_override("separation", 2)
	_tip_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_tip.add_child(_tip_box)
	_tip.visible = false


# --- Updates --------------------------------------------------------------------------------

func update(state: Dictionary, now := false) -> void:
	var every := 200 if main.speed_years_per_second() <= 1.0 else 350
	if not now and not state.get("paused", false) and Time.get_ticks_msec() - _update_ms < every:
		return
	_update_ms = Time.get_ticks_msec()
	var so: Dictionary = state.get("society", {})
	var watched := int(so.get("river_watcher", 0))
	if watched != 0 and watched != _watched_flow:
		main.ui.flash("River watcher reports %s downstream" % ("high water" if watched > 0 else "low water"))
	_watched_flow = watched
	_update_alerts(state)
	_watch_wars(so)
	var mana: float = so.get("mana", 0.0)
	var free: bool = main.free_play()
	for i in _tools.size():
		var cost: float = main.tool_cost(i)
		_tools[i].disabled = mana < cost
		_tools[i].set_pressed_no_signal(main.weather_tool == i)
		_tool_prices[i].text = "" if free else String(_tool_prices[i].get_meta("price"))
		_tool_prices[i].add_theme_color_override("font_color", ShellTheme.MANA if free or mana >= cost else ShellTheme.LOSS)
		if _tools[i].disabled:
			_tools[i].tooltip_text = "Needs at least %s Mana (you have %s)." % [mana_price(cost), mana_held(mana)]
		elif not _tools[i].has_meta("_base_tip"):
			_tools[i].set_meta("_base_tip", _tools[i].tooltip_text)
		else:
			_tools[i].tooltip_text = String(_tools[i].get_meta("_base_tip"))
	_sync_powers_catalogue(state)
	_hold_power()
	_update_controls()
	_update_preview(state)
	_update_fire(so)
	if _await_cast != -2 and int(so.get("last_weather", -1)) > _await_cast:
		_await_cast = -2
		_weather.accept_cast(int(so["last_weather"]))
		if not _weather.is_visible_in_tree():
			toggle_weather()
	_update_acumen(so)
	for panel in [_bowl, _flame, _weather, _acumen, _promises]:
		if panel.is_visible_in_tree():
			panel.refresh(so)
	if main.ui.shell.panel_open("river"):
		_refresh_river(state)
	elif main.ui.shell.panel_open("trends"):
		_refresh_trend(state)


# The workspace shows the power in hand for as long as it is held.
func _hold_power() -> void:
	var shell: GameShell = main.ui.shell
	if shell.moving or not shell.active:
		return
	if main.weather_tool >= 0 and not shell.panel_open("power"):
		shell.open_panel("power")
	elif main.weather_tool < 0 and shell.panel_open("power"):
		shell.close_panel("power")


# How the power in hand is set. Built again only when a setting changes, so a
# press on one is never lost to the preview changing under it.
func _update_controls() -> void:
	var tool: int = main.weather_tool
	var rules: Dictionary = main.mode_rules()
	var mana := float(main.state.get("society", {}).get("mana", 0.0))
	var steering: bool = main.is_weather(tool)
	var dear: bool = steering and not main.free_play() and mana < float(SimCore.society_rules()["tools"][main.WEATHER_SLOTS[tool]]["cost"]) + float(SimCore.society_rules()["turn_cost"])
	var key := [tool, main.wind_turn, dear, main.shape_raise, main.shape_step, main.shape_rings(), main.pass_open, main.spread_plant, rules.get("broad_land", false)]
	if key == _controls_key:
		return
	_controls_key = key
	for c in _controls.get_children():
		_controls.remove_child(c)
		c.queue_free()
	if steering:
		var turn: Dictionary = SimCore.society_rules()
		_pick("Wind", ["Turned left", "As it blows", "Turned right"], main.wind_turn + 1, func(i: int): main.set_wind_turn(i - 1),
			["{tool_less}: turned %d° left, for %d extra Mana" % [turn.turn_degrees, turn.turn_cost], "{tool_flip}: the prevailing wind",
			"{tool_more}: turned %d° right, for %d extra Mana" % [turn.turn_degrees, turn.turn_cost]], [0, 2] if dear else [])
	elif tool == main.SHAPE_TOOL:
		_pick("The ground", ["Raise", "Lower"], 0 if main.shape_raise else 1, func(i: int): main.set_shape(i == 0, main.shape_step), ["{tool_flip}", "{tool_flip}"])
		_step("How far", "%d m" % int(main.shape_step), func(by: int): main.shape_step_by(by), "{tool_less}", "{tool_more}")
		if rules.get("broad_land", false):
			var rings: int = main.shape_rings()
			_step("How wide", "one district" if rings == 0 else "%d rings" % (rings + 1), func(by: int): main.shape_reach_by(by), "Shift-scroll", "Shift-scroll")
	elif tool == main.PASS_TOOL:
		_pick("The pass", ["Open", "Close"], 0 if main.pass_open else 1, func(i: int): main.set_pass_open(i == 0), ["{tool_flip}", "{tool_flip}"])
	elif tool == main.SPREAD_TOOL:
		_pick("What spreads", ["A plant", "A herd"], 0 if main.spread_plant else 1, func(i: int): main.set_spread_plant(i == 0), ["{tool_flip}", "{tool_flip}"])
	if tool >= 0:
		var hint := ""
		if steering:
			hint = "{tool_less}/{tool_more}: turn wind · {tool_flip}: prevailing · Click: preview · Shift-click: cast at once · {cancel}: put away"
		elif tool == main.SHAPE_TOOL:
			hint = "{tool_flip}: raise/lower · {tool_less}/{tool_more} or Ctrl-wheel: depth · Click: shape · {cancel}: put away"
		elif tool == main.PASS_TOOL or tool == main.SPREAD_TOOL:
			hint = "{tool_flip}: switch mode · Click map: apply · {cancel}: put away"
		else:
			hint = "Click map: choose place · {cancel}: put away"
		var strip := ShellPage.small(Controls.text(hint))
		_controls.add_child(strip)


# One of a few: a word for what is chosen, then a button for each.
func _pick(what: String, words: Array, at: int, choose: Callable, tips: Array, shut := []) -> void:
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 4)
	box.add_child(ShellPage.small(what))
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	box.add_child(row)
	for i in words.size():
		var b := ShellTheme.button(words[i], func(): choose.call(i))
		b.toggle_mode = true
		b.set_pressed_no_signal(i == at)
		b.disabled = i in shut
		b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		if b.disabled:
			b.tooltip_text = "Needs more Mana to turn the wind as well as cast."
		else:
			Controls.tip(b, tips[i])
		row.add_child(b)
	_controls.add_child(box)


# A little less or a little more.
func _step(what: String, now: String, by: Callable, less: String, more: String) -> void:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	row.add_child(ShellPage.para(what))
	row.add_child(Controls.tip(ShellTheme.button("Less", func(): by.call(-1)), less))
	var l := ShellTheme.label(now, ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.bold(), false)
	l.custom_minimum_size.x = 92
	l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	row.add_child(l)
	row.add_child(Controls.tip(ShellTheme.button("More", func(): by.call(1)), more))
	_controls.add_child(row)


static func num(v) -> String:
	var n := int(round(float(v)))
	var s := str(absi(n))
	var out := ""
	while s.length() > 3:
		out = "," + s.substr(s.length() - 3) + out
		s = s.substr(0, s.length() - 3)
	return ("-" if n < 0 else "") + s + out


# A count and its noun, agreeing: "1 home", "1,240 homes". `many` is needed only where "s" won't do.
static func count(n, one: String, many := "") -> String:
	return "%s %s" % [num(n), one if int(round(float(n))) == 1 else (many if many != "" else one + "s")]


# Mana is held to fractions and spent to a tenth. What is held shows its whole Mana, rounded down, in
# the bar and wherever a plan says what is left; a price shows exactly what will be taken.
static func mana_held(v: float) -> String:
	return num(floorf(v + 1e-6))


static func mana_price(v: float) -> String:
	return num(v) if absf(v - roundf(v)) < 0.05 else "%.1f" % v


static func months(food_year: float) -> String:
	var m := int(round(maxf(food_year, 0.0) * 12.0))
	if m >= 24:
		return "%d years" % int(round(food_year))
	if m == 12:
		return "a year"
	return "%d %s" % [m, "month" if m == 1 else "months"]


static func short_number(v: float) -> String:
	if v >= 1e6:
		return "%.1fM" % (v / 1e6)
	if v >= 1e4:
		return "%dk" % int(round(v / 1e3))
	if v >= 1e3:
		return "%.1fk" % (v / 1e3)
	return "%d" % int(round(v))


# A people's name as the land labels it ("Vaikaitan", "People").
static func chip_name(p: Dictionary) -> String:
	var n := String(p.get("name", "")).trim_prefix("the ").trim_prefix("The ")
	return n.left(1).to_upper() + n.substr(1)


static func people_name(p: Dictionary) -> String:
	return Game.sentence(String(p.get("name", "")))


func _mana_tip(so: Dictionary) -> String:
	var earned: int = int(so.get("earned", 0))
	var triggers: Array = SimCore.society_rules()["triggers"]
	var next: Array = []
	for i in triggers.size():
		if (earned >> i) & 1 == 0:
			next.append("%s +%s" % [String(triggers[i]["title"]), mana_price(float(triggers[i]["mana"]) * float(so.get("mana_scale", 1.0)))])
	var text := "Mana: earned from moments in their history"
	# Powers That Grow: a yearly income by how many live and how well, paid at harvest.
	var income: Dictionary = so.get("income", {})
	if not income.is_empty():
		text += ", and each harvest by how well the world is doing"
		text += "\nThis year: +%s  (the poorest tenth fed %d%% of their need, %d%% of people sure of food)" % [
			mana_price(float(income.get("mana", 0.0))), roundi(float(income.get("poorest", 0.0)) * 100.0),
			roundi(float(income.get("secure", 0.0)) * 100.0)]
	if float(so.get("mana_scale", 1.0)) > 1.005:
		text += " (your start's difficulty pays %.1f times the usual)" % float(so["mana_scale"])
	if not next.is_empty():
		text += "\nStill to come: " + ", ".join(next.slice(0, 3))
	return text


# --- Knowledge travels: the card's culture rows -------------------------------------------


# --- Alerts ---------------------------------------------------------------------------------

func _update_alerts(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	_alerts.visible = not main.observing()   # a watcher finds who is in trouble on the World page and the map
	var akey := [int(state.get("planet_serial", -1)), int(so.get("problems_key", 0)),
		int(so.get("contacts_key", 0)), (so.get("peoples", []) as Array).size()]
	if akey == _alerts_key:
		return
	_alerts_key = akey
	var items := {"warning": [], "hunger": [], "raid": [], "war": []}
	for p in so.get("problems", []):
		var stage: int = p["stage"]
		if (stage != 1 and stage != 2) or int(p.get("quiet", 0)) > 0:
			continue
		var line := "%s · %s · %s people" % [String(p.get("kind_name", "trouble")).capitalize(), String(p.get("place", "")),
			Part2Hud.num(p["people"])]
		items["hunger" if stage == 2 else "warning"].append({"direction": p["direction"], "line": line})
	var names := {}
	for q in so.get("peoples", []):
		names[int(q["id"])] = Part2Hud.people_name(q)
	for c in so.get("contacts", []):
		if not c.get("current", true):
			continue
		var path: PackedVector3Array = c.get("path", PackedVector3Array())
		var mid: Vector3 = path[path.size() / 2] if path.size() > 0 else Vector3.ZERO
		var pair := "%s and %s" % [names.get(int(c["a"]), "?"), names.get(int(c["b"]), "?")]
		if c.get("war", false):
			items["war"].append({"direction": c.get("war_place", mid), "line": pair})
		elif int(c.get("threat", 0)) > 0:
			items["raid"].append({"direction": mid, "line": pair})
	for kind in items:
		_alert_items[kind] = items[kind]
		var entry: Array = _alert_buttons[kind]
		var b: Button = entry[0]
		var n: int = items[kind].size()
		(entry[1] as Label).text = str(n)
		var lines: Array = [entry[2]]
		for it in items[kind].slice(0, 5):
			lines.append(it["line"])
		b.tooltip_text = "\n".join(lines)
		b.accessibility_name = "%d %s" % [n, kind]
		b.accessibility_description = b.tooltip_text
		if (n > 0) != b.visible:
			UiMotion.show_if(b, n > 0, Vector2(0.5, 0.0))


func _next_alert(kind: String) -> void:
	var items: Array = _alert_items.get(kind, [])
	if items.is_empty():
		return
	var i: int = int(_alert_cursor.get(kind, 0)) % items.size()
	_alert_cursor[kind] = i + 1
	main.show_problem(items[i]["direction"])


# A stretch of time to come, in words: "3 months", "2 years".
static func span(years: float) -> String:
	if years * 12.0 < 1.0:
		return "less than a month"
	var m := roundi(years * 12.0)
	if m < 24:
		return "%d month%s" % [m, "" if m == 1 else "s"]
	return "%d years" % roundi(years)


# --- The armed tool's preview ---------------------------------------------------------------

func _mark_forecast(g: Dictionary, reading: String, change: float) -> void:
	var place := GameShell.name_of(g)
	_forecast_sites.append({"direction": g.direction, "label": "%s   %s" % [Game.sentence(place), reading],
		"tint": UiTheme.WARN if change < 0 else UiTheme.VALUE})


func weather_path(pv: Dictionary) -> Dictionary:
	if main.weather_tool < 0:
		return _weather.map_trace()
	if not main.is_weather(main.weather_tool) or main.rain_hover == Vector3.ZERO or not pv.get("valid", false):
		return {}
	if pv.tool != main.weather_tool or pv.turn != main.wind_turn:
		return {}
	var pinned: bool = main.weather_target != Vector3.ZERO
	if pinned and not main.forecast_ready(pv):
		return {}
	return {"source": pv.direction, "end": pv.downwind, "rain": main.weather_rule(main.weather_tool).rain_mm > 0,
		"sites": _forecast_sites if pinned else []}


func _update_preview(state: Dictionary) -> void:
	var tool: int = main.weather_tool
	if tool < 0:
		for c in _preview_box.get_children():
			_preview_box.remove_child(c)
			c.queue_free()
		_preview_key = ""
		_forecast_sites = []
		return
	if tool == main.SHAPE_TOOL or tool == main.REVEAL_TOOL:
		_land_preview(state, tool)
		return
	if tool == main.EASE_TOOL:
		_ease_preview(state)
		return
	if main.is_power(tool):
		_power_preview(state, tool)
		return
	var river: bool = tool == main.RIVER_TOOL
	var pv: Dictionary = state.get("river_preview", {}) if river else state.get("preview", {})
	var pinned: bool = main.weather_target != Vector3.ZERO
	var turning: bool = not river and (pv.get("turn", 0) != main.wind_turn or
		(pinned and pv.get("valid", false) and not main.forecast_ready(pv)))
	var valid: bool = not turning and pv.get("valid", false) and (river or int(pv.get("tool", -1)) == tool) and main.rain_hover != Vector3.ZERO
	var key := "%d|%s|%s|%s" % [tool, str(valid), str(pv.get("summary", "")), str(pv.get("reason", ""))]
	key += "|%d|%d|%s|%s|%s" % [hash(pv.get("effects", [])), main.wind_turn, str(turning), str(pinned), str(pv.get("affordable", true))]
	if not river:
		key += "|%s|%s" % [pv.get("river_group", -1), pv.get("river_change", 0.0)]
	key += "|%d" % main.weather_for
	if pinned:
		key += "|%d|%d" % [hash(main.weather_target), state.society.season]
	key += _goal_key(state)
	if key == _preview_key:
		return
	var mode_key := "%d|%s|%s|%s|%d|%d" % [tool, str(valid), str(turning), str(pinned), main.wind_turn, main.weather_for]
	var now_pv := Time.get_ticks_msec()
	if not pinned and mode_key == _preview_mode_key and not state.get("paused", false) and now_pv - _preview_ms < 200:
		return
	_preview_mode_key = mode_key
	_preview_ms = now_pv
	_preview_key = key
	_forecast_sites = []
	for c in _preview_box.get_children():
		_preview_box.remove_child(c)
		c.queue_free()
	_price(float(main.tool_cost(tool)), true)
	if tool > main.EASE_TOOL:
		var rule: Dictionary = main.weather_rule(tool)
		var moisture := "+%d mm" % rule.rain_mm if rule.rain_mm > 0 else "%+d%% rain" % roundi(-float(rule.hold_share) * 100)
		var downwind := "Drier" if rule.rain_mm > 0 or float(rule.hold_share) < 0.0 else "Wetter"
		var span := "%d months" % roundi(rule.years * 12) if rule.years < 2 else "%d years" % roundi(rule.years)
		if rule.rain_mm == 0 and float(rule.hold_share) == 0.0:
			_preview_box.add_child(_muted("%s  ·  %d km  ·  %+.1f°C" % [span, rule.radius_km, rule.warm_c]))
		else:
			_preview_box.add_child(_muted("%s  ·  %d km  ·  %+.1f°C  ·  %s  ·  %s downwind" % [
				span, rule.radius_km, rule.warm_c, moisture, downwind]))
		var price_note := _price_note(state.get("preview", {}))
		if price_note != "":
			_preview_box.add_child(_muted(price_note))
	if main.rain_hover == Vector3.ZERO:
		_preview_box.add_child(_muted("Point at the land to see what it would do."))
	elif turning:
		_preview_box.add_child(_muted("Checking the new wind direction…"))
	elif not valid:
		_preview_box.add_child(_muted("Not here: " + String(pv.get("reason", "out of reach"))))
	else:
		if not river:
			var gaining := 0.0
			var losing := 0.0
			for fx in pv.get("effects", []):
				var delta := float(fx.food_after) - float(fx.food_before)
				if delta >= FOOD_CHANGE_YEARS:
					gaining += float(fx.people)
				elif delta <= -FOOD_CHANGE_YEARS:
					losing += float(fx.people)
			if gaining + losing > 0:
				var forecast := PackedStringArray()
				if gaining > 0:
					forecast.append("%s people may gain" % num(gaining))
				if losing > 0:
					forecast.append("%s may lose food" % num(losing))
				var balance := ShellTheme.label("; ".join(forecast), ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.bold())
				balance.add_theme_color_override("font_color", UiTheme.WARN if losing > 0 else UiTheme.VALUE)
				_preview_box.add_child(balance)
		var shown := 0
		if not river and main.weather_for >= 0:
			_promised_row(pv, pinned)
		for fx in pv.get("effects", []):
			if shown >= 4:
				break
			if not river and int(fx.group) == main.weather_for:
				continue
			var row := _effect_row(fx, river)
			if row == null:
				continue
			if pinned and shown == 0:
				var delta := (float(fx.food_after) - float(fx.food_before)) * 12
				if absf(delta) >= FOOD_CHANGE_YEARS * 12:
					var g: Dictionary = main.sim.get_group(fx.group)
					if not g.is_empty():
						_mark_forecast(g, "food %+.1f mo" % delta, delta)
			_preview_box.add_child(row)
			shown += 1
		if shown == 0:
			_preview_box.add_child(_muted("Little change expected in food supplies" if river or main.weather_for < 0 else "Little change expected for anyone else"))
		if not river:
			_total_row(pv)
			var dw_losers := PackedStringArray()
			for fx in pv.get("effects", []):
				if fx.get("downwind", false) and float(fx.food_after) - float(fx.food_before) < -0.005:
					dw_losers.append(_named(fx))
			if not dw_losers.is_empty():
				var who := ", ".join(dw_losers.slice(0, 2))
				_preview_box.add_child(_muted("Less food is expected downwind at %s. Compare another wind direction." % who))
		if not river and pv.get("river_group", -1) >= 0:
			var g: Dictionary = main.sim.get_group(pv.river_group)
			if not g.is_empty():
				var words := "The river at %s" % GameShell.name_of(g)
				var change := "%+.1f%%" % (pv.river_change * 100.0)
				var colour := ShellTheme.LOSS if pv.river_change < 0 else ShellTheme.GAIN
				if pinned:
					_mark_forecast(g, "river " + change, pv.river_change)
					_preview_box.add_child(ShellPage.choice(words, "Visit it before you decide: farther downstream may change too", change, func(): main.show_problem(g.direction), colour))
				else:
					_preview_box.add_child(ShellPage.fact(words, change, colour))
		_add_goal(state)
		if pinned:
			var actions := HFlowContainer.new()
			actions.add_theme_constant_override("h_separation", 6)
			actions.add_theme_constant_override("v_separation", 6)
			_preview_box.add_child(actions)
			actions.add_child(ShellTheme.button("Where it falls", func(): main.travel.over(pv.direction)))
			actions.add_child(ShellTheme.button("Downwind", func(): main.travel.over(pv.downwind)))
			actions.add_child(ShellTheme.button("Both", func():
				main.come_down(true)
				main.frame_weather(pv.direction, pv.downwind)))
		else:
			var hint := "Click the land to do it." if river else "Click the land to hold it there, compare, and then cast."
			_preview_box.add_child(_muted(hint + ("" if pv.get("affordable", true) else  " Not enough Mana.")))


# Restless Ground: easing the ground, armed. What is building under the
# pointer, how soon, who lives within its reach, the price. In years from
# now, not a date: the people only know the signs.
func _ease_preview(state: Dictionary) -> void:
	var pv: Dictionary = state.get("ease_preview", {})
	var hovering: bool = main.rain_hover != Vector3.ZERO and pv.get("armed", false)
	var key := "ease|%s|%s|%s|%s|%.0f|%s" % [str(hovering), str(pv.get("valid", false)), str(pv.get("summary", "")),
		str(pv.get("reason", "")), float(pv.get("cost", 0.0)), str(pv.get("affordable", false))]
	key += _goal_key(state)
	if key == _preview_key:
		return
	_preview_key = key
	for c in _preview_box.get_children():
		_preview_box.remove_child(c)
		c.queue_free()
	_price(float(pv.get("cost", 0.0)) if hovering and pv.get("valid", false) else -1.0, true)
	if not hovering:
		_preview_box.add_child(_muted("Point at a volcano or a fault line in the known land."))
	elif not pv.get("valid", false):
		_preview_box.add_child(_muted("Not here: " + String(pv.get("reason", ""))))
		_preview_box.add_child(_muted("Nothing is spent."))
	else:
		var text := Label.new()
		text.text = String(pv.get("summary", ""))
		text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		_preview_box.add_child(text)
		var years := maxf(0.0, float(pv.get("next_years", 0.0)) - float(state.get("era_years", 0.0)))
		var when := "within a lifetime" if years < 60.0 else ("within a few lifetimes" if years < 250.0 else "far off, but building")
		_preview_box.add_child(_muted("It would come %s · it costs more the sooner it would come" % when))
		_add_goal(state)
		_preview_box.add_child(_muted("Click the land to do it." + ("" if pv.get("affordable", true) else  " Not enough Mana.")))


# Sprint 10: the land brush and the salt tool, armed. The brush: which way
# and how far, the districts it moves (before → after at the centre), the
# crossing it changes, the mana by the ground moved. Salt: why it is there,
# or why not (then it is free). Nothing promises what people will do.
func _land_preview(state: Dictionary, tool: int) -> void:
	var shape: bool = tool == main.SHAPE_TOOL
	var pv: Dictionary = state.get("shape_preview" if shape else "reveal_preview", {})
	var hovering: bool = main.rain_hover != Vector3.ZERO and pv.get("armed", false)
	var key := "%d|%s|%s|%s|%s|%.1f|%s|%s" % [tool, str(hovering), str(pv.get("valid", false)), str(pv.get("summary", "")),
		str(pv.get("reason", "")), float(pv.get("cost", 0.0)), str(main.shape_raise), str(main.shape_step)]
	key += "|%d|%d" % [(pv.get("eligible", PackedVector3Array()) as PackedVector3Array).size(), main.shape_rings()]
	key += _goal_key(state)
	if key == _preview_key:
		return
	_preview_key = key
	for c in _preview_box.get_children():
		_preview_box.remove_child(c)
		c.queue_free()
	var known: bool = hovering and pv.get("valid", false)
	_price(float(pv.get("cost", 0.0)) if known else float(main.tool_cost(tool)), known or not shape)
	if not shape:
		# Sprint 11 (playtest): where it can be done, before a place is picked.
		var places := (pv.get("eligible", PackedVector3Array()) as PackedVector3Array).size()
		_preview_box.add_child(_muted("Outlined in white: the %d %s in the known land where salt lies in a dry closed hollow" % [places, "place" if places == 1 else "places"]
			if places > 0 else "Nowhere in the known land holds salt in a dry closed hollow"))
	if not hovering:
		_preview_box.add_child(_muted("Point at the land to see what it would do."))
	elif not pv.get("valid", false):
		_preview_box.add_child(_muted("Can't use this here · " + String(pv.get("reason", ""))))
		_preview_box.add_child(_muted("Nothing is spent."))
	else:
		if not shape:
			var readout := preload("res://scripts/ui/cause_readout.gd")
			_preview_box.add_child(readout.chain([
				["Land", "Dry closed hollow", ShellTheme.TEXT],
				["Change", "Salt laid bare", ShellTheme.GOLD_SOFT],
				["Later", "People may work it", ShellTheme.MUTED],
			]))
		var text := Label.new()
		text.text = String(pv.get("summary", ""))
		text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		_preview_box.add_child(text)
		if shape:
			var used := int(pv.get("cells_after", 0))
			var cap := int(SimCore.society_rules()["ground"]["max_cells"])
			_preview_box.add_child(_muted("Districts reshaped in all: %d of %d · what people do with it is theirs" % [used, cap]
				+ (" · held at its bound" if pv.get("limited", false) else "")))
		_add_goal(state)
		_preview_box.add_child(_muted("Click the land to do it" + (", and again to go further." if shape else ".")
			+ ("" if pv.get("affordable", true) else  " Not enough Mana.")))


# What the armed act would be judged by, under what it would do (the core works both out together).
func _goal_key(state: Dictionary) -> String:
	return "|%d" % hash([state.get("act_goal", ""), state.get("act_caveat", "")])


func _add_goal(state: Dictionary) -> void:
	var said := ShellPage.goal(String(state.get("act_goal", "")), String(state.get("act_caveat", "")),
		main.mode_rules().get("earned_jump", false))
	if said != null:
		_preview_box.add_child(said)


# Powers That Grow: why the price is what it is. Empty when nobody lives in reach.
func _price_note(pv: Dictionary) -> String:
	var people := float(pv.get("people", 0.0))
	var base := float(pv.get("base_cost", 0.0))
	if not pv.get("valid", false) or people < 1.0 or base <= 0.0:
		return ""
	return "%d over empty land · %d here, for the %s people in reach" % [roundi(base), ceili(float(pv.get("cost", base))), num(people)]


# Powers That Grow: a spring, a pass, plague or blight, armed. The core's
# plan: who gains and who pays, the chance each neighbour is struck, the
# price by the people it touches. What follows is traced in the record.
func _power_preview(state: Dictionary, tool: int) -> void:
	var pv: Dictionary = state.get("power_preview", {})
	var hovering: bool = main.rain_hover != Vector3.ZERO and pv.get("armed", false) and int(pv.get("tool", -1)) == tool
	var valid: bool = hovering and pv.get("valid", false)
	var key := "power|%d|%s|%s|%s|%s|%.1f|%s|%s|%d" % [tool, str(hovering), str(valid), str(pv.get("summary", "")),
		str(pv.get("reason", "")), float(pv.get("cost", 0.0)), str(pv.get("affordable", false)), str(main.pass_open),
		hash(pv.get("effects", []))] + str(main.spread_plant)
	var sites: Array = pv.get("sites", []) if tool == main.PASS_TOOL and main.pass_open else []
	key += "|%d" % hash(sites)
	key += _goal_key(state)
	if key == _preview_key:
		return
	_preview_key = key
	for c in _preview_box.get_children():
		_preview_box.remove_child(c)
		c.queue_free()
	if valid and String(pv.get("name", "")) != "":
		_preview_box.add_child(ShellTheme.label(String(pv["name"]), ShellTheme.SECTION, ShellTheme.TEXT, ShellTheme.bold()))
	_price(ceilf(float(pv.get("cost", 0.0))) if valid else float(main.tool_cost(tool)), valid)
	if not hovering:
		var where: String = ["Point at dry land", "Point at high, rough ground between two peoples", "Point at a place", "Point at a farming place",
			"Point at land beyond a wild kind's range"][tool - main.SPRING_TOOL]
		_preview_box.add_child(_muted(where + "."))
	elif not valid:
		_preview_box.add_child(_muted("Not here: " + String(pv.get("reason", ""))))
		_preview_box.add_child(_muted("Nothing is spent."))
	else:
		var text := Label.new()
		text.text = String(pv.get("summary", ""))
		text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		_preview_box.add_child(text)
		var gaining := 0.0
		var losing := 0.0
		for fx in pv.get("effects", []):
			if fx.get("loses", false):
				losing += float(fx.people) * float(fx.get("chance", 1.0))
			else:
				gaining += float(fx.people)
		if gaining + losing > 0.0:
			var parts := PackedStringArray()
			if gaining > 0.0:
				parts.append("%s people gain" % num(gaining))
			if losing > 0.0:
				parts.append(("%s people in its way" if tool >= main.PLAGUE_TOOL else "%s people pay") % num(losing))
			var balance := ShellTheme.label("; ".join(parts), ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.bold())
			balance.add_theme_color_override("font_color", UiTheme.WARN if losing > 0.0 else UiTheme.VALUE)
			_preview_box.add_child(balance)
		var shown := 0
		for fx in pv.get("effects", []):
			if shown >= 5:
				break
			_preview_box.add_child(_power_row(tool, fx))
			shown += 1
		var price := _price_note(pv)
		if price != "":
			_preview_box.add_child(_muted(price))
		_add_goal(state)
		_preview_box.add_child(_muted("Click the land to do it."
			+ ("" if pv.get("affordable", true) else  " Not enough Mana.")))
	# Where one would matter, the best first. It may be opened anywhere high or rough all the same.
	if tool == main.PASS_TOOL and main.pass_open and pv.get("armed", false):
		_preview_box.add_child(ShellTheme.label("Where a pass would shorten a way", ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.bold()))
		if sites.is_empty():
			_preview_box.add_child(_muted("Nowhere near this view. High ground keeps no two places here apart."))
		for site in sites.slice(0, 5):
			_preview_box.add_child(ShellPage.choice("%s – %s" % [site.a, site.b], "Go there", SocietyView.pass_saving(site),
				func(): main.show_problem(site.direction), ShellTheme.GAIN))


# One place a power reaches, in the units its plan gives: people fed for a
# spring, days of travel for a pass, the dead for a plague, food for a blight.
func _power_row(tool: int, fx: Dictionary) -> Control:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	var loses: bool = fx.get("loses", false)
	row.add_child(UiIcons.view("village", 16, UiTheme.WARN if loses else UiTheme.VALUE))
	var place := Label.new()
	place.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var detail := Label.new()
	detail.add_theme_color_override("font_color", UiTheme.WARN if loses else UiTheme.VALUE)
	var before := float(fx.get("before", 0.0))
	var after := float(fx.get("after", 0.0))
	var chance := float(fx.get("chance", 1.0))
	place.text = _named(fx)
	place.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	if String(fx.get("note", "")) != "":
		place.text = String(fx.note)
	match tool:
		main.SPRING_TOOL, main.SPREAD_TOOL:
			detail.text = "feeds %s → %s" % [num(before), num(after)]
		main.PASS_TOOL:
			detail.text = ""
		_:
			if chance < 0.999:
				detail.text = "%d%% chance, %s people" % [roundi(chance * 100.0), num(float(fx.people))]
			elif tool == main.PLAGUE_TOOL:
				detail.text = "struck · about %s die at first" % num(maxf(0.0, before - after))
			else:
				detail.text = "struck · harvest %d%% lower" % roundi((1.0 - after / maxf(before, 1e-6)) * 100.0)
	row.add_child(place)
	if detail.text != "":
		row.add_child(detail)
	return row


func _muted(text: String) -> Label:
	return ShellPage.small(text)


# What it costs, and what would be left. `sure`: the price for this very place.
func _price(cost: float, sure: bool) -> void:
	if main.free_play():
		_preview_box.add_child(ShellPage.fact("Costs", "nothing"))
		return
	var have := float(main.state.get("society", {}).get("mana", 0.0))
	var text := "by what it moves" if cost <= 0.0 else "%s Mana" % mana_price(cost)
	if not sure and cost > 0.0:
		text = "from " + text
	_preview_box.add_child(ShellPage.fact("Costs", text, ShellTheme.MANA if cost <= have else ShellTheme.LOSS))


# One village the tool would change: its name, then before → after.
# The town's name, as its page has it; the valley's where no town is known.
func _named(fx: Dictionary) -> String:
	var gid := int(fx.get("group", -1))
	if gid < 0:
		return Game.sentence(String(fx.get("place", "")))
	var ck := [int(main.state.get("planet_serial", -1)), int(main.state.get("society", {}).get("season", -1))]
	if ck != _named_cache_key:
		_named_cache_key = ck
		_named_cache.clear()
	if _named_cache.has(gid):
		return String(_named_cache[gid])
	var g: Dictionary = main.sim.get_group(gid)
	var out := GameShell.name_of(g) if not g.is_empty() else Game.sentence(String(fx.get("place", "")))
	_named_cache[gid] = out
	return out


# The community this weather was opened for, always first: what it would do for them, or that it misses them.
func _promised_row(pv: Dictionary, pinned: bool) -> void:
	var g: Dictionary = main.sim.get_group(main.weather_for)
	if g.is_empty():
		return
	for fx in pv.get("effects", []):
		if int(fx.group) != main.weather_for:
			continue
		var delta := (float(fx.food_after) - float(fx.food_before)) * 12
		var row := _effect_row(fx, false)
		_preview_box.add_child(row if row != null else ShellPage.fact(GameShell.name_of(g), "no change in food expected", ShellTheme.MUTED))
		if pinned:
			_mark_forecast(g, "food %+.1f mo" % delta if absf(delta) >= FOOD_CHANGE_YEARS * 12 else "little change", delta)
		return
	var what: String = "The rain" if main.weather_rule(main.weather_tool).rain_mm > 0 else "This weather"
	var line := ShellTheme.label("%s will not reach %s." % [what, GameShell.name_of(g)], ShellTheme.BODY, UiTheme.WARN, ShellTheme.bold())
	line.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_preview_box.add_child(line)
	if pinned:
		_mark_forecast(g, "not reached", -1.0)


# Aggregate the year-ahead estimate in the same units as the later seasonal tally.
func _total_row(pv: Dictionary) -> void:
	var estimate: Vector2 = preload("res://scripts/ui/cause_readout.gd").weather_estimate(pv.get("effects", []))
	if estimate.x + estimate.y >= 1.0:
		_preview_box.add_child(ShellPage.metric_strip([
			["Forecast gain", "<1" if 0.0 < estimate.x and estimate.x < 1.0 else num(estimate.x), ShellTheme.GAIN],
			["Forecast loss", "<1" if 0.0 < estimate.y and estimate.y < 1.0 else num(estimate.y), ShellTheme.LOSS],
		]))
		_preview_box.add_child(_muted("Person-months of food in the year ahead, with this cast compared to without it."))
	if main.state.society.get("events", []).any(func(e): return e.get("player", false) and float(e.get("end_years", 0.0)) > float(main.state.get("era_years", 0.0)) and _overlaps(e, pv)):
		_preview_box.add_child(_muted("Weather you called before is still at work here. This is what the new weather adds to it; where the two overlap, their reports share the result."))


# Whether weather already called reaches where this would fall, or its downwind side.
func _overlaps(e: Dictionary, pv: Dictionary) -> bool:
	var at: Vector3 = e.get("direction", Vector3.ZERO)
	if at == Vector3.ZERO:
		return false
	var reach := (float(e.get("radius_km", 0.0)) + float(pv.get("radius_km", 0.0))) / maxf(1.0, float(main.state.get("params", {}).get("radius_km", 6371.0)))
	return at.angle_to(pv.direction) < reach or at.angle_to(pv.downwind) < reach


func _effect_row(fx: Dictionary, river: bool) -> Control:
	var before: float = fx.get("before", 0.0)
	var after: float = fx.get("after", 0.0)
	if not river and not fx.get("floods", false) and absf(after - before) < 0.01 and absf(float(fx.get("food_after", 0.0)) - float(fx.get("food_before", 0.0))) < FOOD_CHANGE_YEARS:
		return null
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	var better := after > before
	row.add_child(UiIcons.view("village", 16, UiTheme.MUTED))
	var place := Label.new()
	place.text = _named(fx) + (" (downwind)" if fx.get("downwind", false) else "")
	place.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	place.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	place.tooltip_text = place.text
	place.mouse_filter = Control.MOUSE_FILTER_PASS
	row.add_child(place)
	var people := Label.new()
	people.text = short_number(float(fx.get("people", 0.0)))
	people.add_theme_color_override("font_color", UiTheme.MUTED)
	row.add_child(people)
	var change := Label.new()
	if river:
		change.text = "feeds %s → %s" % [short_number(before), short_number(after)]
	else:
		var food_delta := float(fx.food_after) - float(fx.food_before)
		if absf(food_delta) >= FOOD_CHANGE_YEARS:
			better = food_delta > 0
			change.text = "food %.1f → %.1f mo" % [float(fx.food_before) * 12, float(fx.food_after) * 12]
		else:
			change.text = "harvest %d%% → %d%%" % [int(round(before * 100.0)), int(round(after * 100.0))]
	change.add_theme_color_override("font_color", Color(0.62, 0.90, 0.70) if better else HUNGER)
	row.add_child(change)
	if fx.get("floods", false):
		row.add_child(UiIcons.view("warning", 16, UiTheme.WARN))
		var risk := ShellTheme.label("Flood risk", ShellTheme.SMALL, ShellTheme.LOSS)
		risk.size_flags_horizontal = Control.SIZE_FILL
		row.add_child(risk)
	return row


# --- Time stopped for something -------------------------------------------------------------

# The HUD has pinned the place and turned the view; here, what belongs to
# this interface: mana that came glows.
func on_interrupt(it: Dictionary, _pin: Array) -> void:
	if int(it.get("kind", -1)) == 3:
		var purse: Control = main.ui.shell._mana.get_parent()
		purse.modulate = Color(1.6, 1.4, 2.0)
		purse.create_tween().tween_property(purse, "modulate", Color.WHITE, 1.2).set_trans(Tween.TRANS_EXPO).set_ease(Tween.EASE_OUT)


# The one notice that interrupts the land (sprint 9): a war has begun. Who,
# in a line, for a few seconds once time runs again; the land shows the rest.
var _notice: PanelContainer
var _notice_ran_ms := -1


# A war that began since the last look: its notice, whatever time does.
var _war_seen := -2.0


func _watch_wars(so: Dictionary) -> void:
	var newest := -1.0
	for c in so.get("contacts", []):
		if c.get("war", false):
			newest = maxf(newest, float(c["war_since"]))
	if _war_seen < -1.0:
		_war_seen = newest  # a game just opened: a war under way is no news
		return
	if newest > _war_seen:
		_war_seen = newest
		_war_notice()


func forget_wars() -> void:
	_war_seen = -2.0


func _war_notice() -> void:
	var so: Dictionary = main.state.get("society", {})
	var war: Dictionary = {}
	for c in so.get("contacts", []):
		if c.get("war", false) and (war.is_empty() or float(c["war_since"]) > float(war["war_since"])):
			war = c
	if war.is_empty():
		return
	if _notice == null:
		_notice = PanelContainer.new()
		add_child(_notice)
		_notice.mouse_filter = Control.MOUSE_FILTER_STOP
		_notice.gui_input.connect(func(e):
			if e is InputEventMouseButton and e.pressed:
				UiMotion.conceal(_notice, Vector2(0.5, 0.0)))
		var style := UiTheme._elevated_box(ShellTheme.SURFACE, Color(1.0, 0.40, 0.28, 0.85), 6, 12, 8)
		_notice.add_theme_stylebox_override("panel", style)
		GildedOrnament.decorate(_notice, "panel")
	for ch in _notice.get_children():
		_notice.remove_child(ch)
		ch.queue_free()
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(UiIcons.view("war", 30, Color(1.0, 0.30, 0.24)))
	var title := Label.new()
	title.text = "War"
	title.add_theme_font_override("font", ShellTheme.display())
	title.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 9)
	title.add_theme_color_override("font_color", Color(1.0, 0.55, 0.44))
	row.add_child(title)
	var names := {}
	for p in so.get("peoples", []):
		names[int(p["id"])] = p
	for id in [int(war["a"]), int(war["b"])]:
		var sw := UiIcons.view("", 16)
		sw.fill = SocietyView.people_colour(id)
		sw.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		row.add_child(sw)
		var l := Label.new()
		l.text = chip_name(names.get(id, {}))
		l.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 3)
		row.add_child(l)
	_notice.add_child(row)
	_notice.set_anchors_and_offsets_preset(Control.PRESET_CENTER_TOP, Control.PRESET_MODE_MINSIZE, 12)
	_notice.offset_top = 112
	_notice.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_notice.tooltip_text = "Click to close. The pointer on the red ring's mark tells more."
	_notice_ran_ms = -1
	UiMotion.reveal(_notice, Vector2(0.5, 0.0))


func _age_notice() -> void:
	if _notice == null or not _notice.visible:
		return
	if not main.state.get("paused", true) and _notice_ran_ms < 0:
		_notice_ran_ms = Time.get_ticks_msec()
	if _notice_ran_ms >= 0 and Time.get_ticks_msec() - _notice_ran_ms > 4000 and UiMotion.is_shown(_notice):
		UiMotion.conceal(_notice, Vector2(0.5, 0.0))


# --- What is under the pointer --------------------------------------------------------------

# For scripted captures: show what the pointer would say at a point, and
# keep it there until released.
var tip_frozen := false
var _trouble_button: Button


func inspect_trouble(button: Button, info: Dictionary) -> void:
	if _trouble_button == button:
		_trouble_button = null
		_set_tip({})
		return
	_trouble_button = button
	_set_tip(info)
	_place_tip(button.get_global_rect().get_center())


var _route_pinned := false


# A way no two known places share: only its tip, held until the next press.
func pin_route(at: Vector2, info: Dictionary) -> void:
	_set_tip(info)
	_place_tip(at)
	_route_pinned = true


func show_tip_at(at: Vector2) -> void:
	tip_frozen = true
	_set_tip(main.society_view.hover_info(at))
	_place_tip(at)


func _input(event: InputEvent) -> void:
	if _route_pinned and event.is_pressed():
		_route_pinned = false
		_set_tip({})


func _unhandled_input(event: InputEvent) -> void:
	if is_instance_valid(_trouble_button) and event is InputEventMouseButton and event.pressed:
		if event.button_index == MOUSE_BUTTON_LEFT:
			_trouble_button = null
			_set_tip({})


func _process(_delta: float) -> void:
	if not is_visible_in_tree():
		return
	var t0 := Time.get_ticks_usec() if main.profiling else 0
	_process_body()
	if main.profiling:
		main._prof("part2_hud_frame", t0)


func _process_body() -> void:
	_age_notice()
	if _route.following:   # the eye is on the load, not on what the pointer happens to rest over
		_set_tip({})
		return
	if tip_frozen or _route_pinned:
		return
	if main.rig != null and main.rig.flying():
		_set_tip({})
		return
	if is_instance_valid(_trouble_button) and _trouble_button.is_visible_in_tree() and _trouble_button.has_focus():
		_set_tip(main.society_view.hover_info(_trouble_button.get_global_rect().get_center()))
		_place_tip(_trouble_button.get_global_rect().get_center())
		return
	_trouble_button = null
	var mouse := get_viewport().get_mouse_position()
	# Sprint 12 (review F13): a pin is a button (it opens the record), but the
	# tip over it is the pin's own: only other controls hide the tip.
	var hovered := get_viewport().gui_get_hovered_control()
	var over_ui := hovered != null and not hovered.has_meta("pin")
	# Sprint 12 (review F6.6): a still pointer over an unchanged world needs no
	# new tip, paused or not; while time runs or camera glides, throttle hover queries.
	var cam := get_viewport().get_camera_3d()
	var view: Transform3D = Transform3D(Basis.IDENTITY, Vector3(main.flat_map.center_lon, main.flat_map.view_y, main.flat_map.zoom_scale)) \
		if main.flat_map_active() else (cam.global_transform if cam != null else Transform3D())
	var unchanged: bool = mouse == _last_mouse and main._version == _tip_version and view == _tip_view
	var now_ms := Time.get_ticks_msec()
	var throttle_ms := 150 if view != _tip_view else 400
	var recent: bool = now_ms - _tip_ms < throttle_ms
	if over_ui or main.weather_tool >= 0 or (mouse == _last_mouse and (unchanged or recent)):
		if over_ui or main.weather_tool >= 0:
			_set_tip({})
			main.society_view.set_focus({})   # sprint 14: nothing under the pointer lights up
		_last_mouse = mouse
		return
	_last_mouse = mouse
	_tip_version = main._version
	_tip_view = view
	_tip_ms = now_ms
	_set_tip(main.society_view.hover_info(mouse))
	_place_tip(mouse)


func _place_tip(mouse: Vector2) -> void:
	if _tip.visible:
		var size := _tip.get_combined_minimum_size()
		var screen := get_viewport().get_visible_rect().size
		var at := mouse + Vector2(18, 18)
		if at.x + size.x > screen.x - 8:
			at.x = mouse.x - size.x - 18
		if at.y + size.y > screen.y - 8:
			at.y = mouse.y - size.y - 18
		_tip.position = at


func _set_tip(info: Dictionary) -> void:
	var key := str(info)
	if key == _tip_key:
		return
	_tip_key = key
	for c in _tip_box.get_children():
		_tip_box.remove_child(c)
		c.queue_free()
	if info.is_empty():
		_tip.visible = false
		return
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 6)
	head.mouse_filter = Control.MOUSE_FILTER_IGNORE
	if info.has("people"):
		var sw := UiIcons.view(String(info.get("icon", "")), 18, Color(0.06, 0.06, 0.08))
		sw.fill = SocietyView.people_colour(int(info["people"]))
		head.add_child(sw)
	elif info.has("icon"):
		head.add_child(UiIcons.view(String(info["icon"]), 18, info.get("colour", UiTheme.TEXT)))
	var t := Label.new()
	t.text = String(info.get("title", ""))
	t.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 1)
	t.mouse_filter = Control.MOUSE_FILTER_IGNORE
	head.add_child(t)
	_tip_box.add_child(head)
	for line in info.get("lines", []):
		var l := Label.new()
		l.text = String(line)
		l.add_theme_color_override("font_color", UiTheme.MUTED)
		l.mouse_filter = Control.MOUSE_FILTER_IGNORE
		# Only a long line wraps, and then at a set width (a wrapping label
		# with no width grows a character wide and the card tall).
		if String(line).length() > 48:
			l.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
			l.custom_minimum_size = Vector2(360, 0)
		_tip_box.add_child(l)
	_tip.visible = true
	_tip.reset_size()
	_tip.call_deferred("reset_size")  # a wrapped line knows its height a frame later
