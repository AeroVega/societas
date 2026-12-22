# The map stays central. The dock groups geography tools, the View menu controls
# overlays, and the right-hand panel shows river readings or society trends.
class_name Part2Hud
extends Control

const WAY_ICONS := ["forage", "fish", "herd", "farm", "river_farm"]
const WAY_WORDS := ["Hunters and gatherers", "Fishers", "Herders", "Farmers", "River farmers"]
const CONTACT_ICONS := ["met", "trade", "raid"]
const CONTACT_WORDS := ["met", "trade", "raids"]
const HUNGER := Color(0.95, 0.36, 0.28)
const CARD_WIDTH := 340
const SEASON_NAMES := ["sowing", "growing", "harvest", "lean season"]

var main: Node
var _strip: HBoxContainer
var _chips := {}            # people id -> {button, swatch, name, nums, badges}
var _strip_key := ""
var _card: PanelContainer
var _card_box: VBoxContainer
var _card_people := -1
var _card_key := ""
var _renaming := false
var _alerts: HBoxContainer
var _alert_buttons := {}    # kind -> [Button, Label]
var _alert_items := {}      # kind -> Array of {direction, line}
var _alert_cursor := {}     # kind -> next index shown
var _mana: Button
var _mana_label: Label
var _view_button: Button
var _tools: Array[Button] = []
# Whole-game UI: what the shell puts away while Chronicles is played through it.
var _dock: PanelContainer
var _shelved: Array[Control] = []
var _corner: HBoxContainer
var _tool_tabs: TabContainer
var _view_menu: MenuButton
var _readings: PanelContainer
var _scroll := ScrollContainer.new()
var _pages := VBoxContainer.new()
var _reading_title: Label
var _river_body: VBoxContainer
var _river_text: Label
var _wind_buttons: Array[Button] = []
var _turn_prices: Array[float] = []
var _weather_button: Button
var _await_cast := -2
var _weather := preload("res://scripts/ui/weather_history.gd").new()
var _bowl := preload("res://scripts/ui/spare_bowl.gd").new()
var _bowl_button: Button
var _flame := preload("res://scripts/ui/flame_panel.gd").new()
var _flame_button: Button
var _flame_seen := []
var _acumen := preload("res://scripts/ui/acumen.gd").new()
var _acumen_button: Button
var _balance := -1
var _ages := []
var _promise_button: Button
var _promises := preload("res://scripts/ui/promises.gd").new()
# Sandbox and Chronicles: the generation's jump, the resource editor, a route from both ends.
var _generations := preload("res://scripts/ui/generations.gd").new()
var _gen_button: Button
var _resources := preload("res://scripts/ui/resource_editor.gd").new()
var _res_button: Button
var _route := preload("res://scripts/ui/route_page.gd").new()
var _mode_button: Button
var _jump_seen := -1
var _trend_body: VBoxContainer
var _trend_plot: Control
var _trend_value: Label
var _trend_metric: OptionButton
var _trend_year := -1
# The dock's tab for each tool. Powers That Grow: weather over years has its
# own tab (Decades), a spring joins Water, a pass Land, plague and blight Life.
# Living Resources: letting a wild plant or herd spread joins Life.
const TOOL_TABS := [0, 0, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 4, 1, 2, 5, 5, 5]
const TOOL_ICONS := ["rain", "sun", "river", "sculpt", "salt", "volcano", "sun", "rain", "river",
	"rain", "sun", "sun", "cold", "spring", "pass", "plague", "blight", "sprout"]
const VIEW_TOGGLES := {"show_labels": "Map labels and badges", "show_routes": "Routes",
	"show_clouds": "Clouds", "show_sun": "Sun", "show_moon": "Moon"}
var _preview: PanelContainer
var _preview_box: VBoxContainer
var _preview_key := ""
var _forecast_sites: Array = []
var _watched_flow := 0
var _layer: PanelContainer
var layer_legend: VBoxContainer   # the HUD builds a layer's legend here in Part 2
var _layer_name: Label
var _tip: PanelContainer
var _tip_box: VBoxContainer
var _tip_key := ""
var _tip_ms := 0
var _last_mouse := Vector2(-1, -1)
var _tip_version := -1  # the snapshot the tip was last worked out for
var _tip_view := Transform3D()  # and the camera it was seen from
var _update_ms := 0


func setup(main_node: Node) -> void:
	main = main_node
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_build_strip()
	_build_card()
	_build_alerts()
	_build_corner()
	_build_tools()
	_build_layer()
	_build_views()
	_build_readings()
	_build_tip()


# --- Builders -------------------------------------------------------------------------------

func _build_strip() -> void:
	_strip = HBoxContainer.new()
	var scroll := ScrollContainer.new()
	scroll.position = Vector2(12, 64)
	scroll.size = Vector2(340, 53)
	scroll.vertical_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	add_child(scroll)
	_shelved.append(scroll)
	_strip.add_theme_constant_override("separation", 6)
	_strip.mouse_filter = Control.MOUSE_FILTER_IGNORE
	scroll.add_child(_strip)


func _panel() -> PanelContainer:
	var p := PanelContainer.new()
	add_child(p)
	return p


func _build_card() -> void:
	_card = _panel()
	_card.position = Vector2(12, 122)
	_card.custom_minimum_size = Vector2(CARD_WIDTH, 0)
	_card_box = VBoxContainer.new()
	_card_box.add_theme_constant_override("separation", 8)
	_card.add_child(_card_box)
	_card.visible = false


func _build_alerts() -> void:
	_alerts = HBoxContainer.new()
	_alerts.set_anchors_and_offsets_preset(Control.PRESET_CENTER_TOP)
	_alerts.offset_top = 70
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


func _build_corner() -> void:
	var row := HBoxContainer.new()
	row.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT)
	row.offset_right = -12
	row.offset_top = 64
	row.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	row.add_theme_constant_override("separation", 6)
	add_child(row)
	_shelved.append(row)
	_corner = row
	_mana = UiIcons.button("mana", "", func(): pass, "0", 18.0)
	_mana.mouse_default_cursor_shape = Control.CURSOR_HELP
	(_mana.get_meta("icon") as UiIcons.IconView).colour = Color(0.72, 0.62, 1.0)
	_mana_label = (_mana.get_child(0) as HBoxContainer).get_child(1)
	_mana_label.add_theme_color_override("font_color", Color(0.80, 0.74, 1.0))
	_mana_label.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 2)
	_mana.custom_minimum_size.x = 76
	_mode_button = UiIcons.solid(UiTheme.button("", _on_mode_button))
	_mode_button.hide()
	row.add_child(_mode_button)
	row.add_child(UiIcons.solid(_mana))
	_view_button = UiIcons.button("planet", "", func(): main.toggle_region_view())
	Controls.tip(_view_button, "Fly out to the planet ({toggle_close_up})")
	row.add_child(UiIcons.solid(_view_button))
	_view_menu = MenuButton.new()
	_view_menu.text = "View"
	_view_menu.flat = false
	row.add_child(_view_menu)
	var popup := _view_menu.get_popup()
	for i in Globe.SOCIETY_VIEWS.size():
		popup.add_radio_check_item(Globe.SOCIETY_VIEWS[i], 300 + i)
	popup.add_separator()
	for i in Globe.OVERLAYS.size():
		popup.add_radio_check_item(Globe.OVERLAYS[i], i)
	popup.add_separator()
	for i in VIEW_TOGGLES.size():
		popup.add_check_item(VIEW_TOGGLES.values()[i], 100 + i)
	popup.add_item("Hide interface", 200)
	popup.about_to_popup.connect(refresh_view_menu)
	popup.id_pressed.connect(func(id: int):
		if id == 200:
			main.toggle_interface()
		elif id >= 300:
			main.set_overlay(Globe.SOCIETY + id - 300)
		elif id >= 100:
			main.toggle_view(VIEW_TOGGLES.keys()[id - 100])
		else:
			main.set_overlay(id))
	row.add_child(UiIcons.solid(Controls.tip(UiIcons.button("record", "", func(): main.toggle_history(), "Record"), "Record ({record}): what happened, and why")))
	row.add_child(UiIcons.solid(Controls.tip(UiIcons.button("voices", "", func(): main.toggle_chronicles()), "Chronicles ({chronicles}): what the people say")))
	row.add_child(UiIcons.solid(UiIcons.button("layers", "Population and food trends", toggle_trends, "Trends")))


func refresh_view_menu() -> void:
	var popup := _view_menu.get_popup()
	for i in Globe.OVERLAYS.size():
		popup.set_item_checked(popup.get_item_index(i), i == main.globe.overlay)
	for i in Globe.SOCIETY_VIEWS.size():
		popup.set_item_checked(popup.get_item_index(300 + i), Globe.SOCIETY + i == main.globe.overlay)
	for i in VIEW_TOGGLES.size():
		popup.set_item_checked(popup.get_item_index(100 + i), Game.settings[VIEW_TOGGLES.keys()[i]])


func _build_tools() -> void:
	var dock := PanelContainer.new()
	_dock = dock
	add_child(dock)
	dock.set_anchors_and_offsets_preset(Control.PRESET_CENTER_BOTTOM, Control.PRESET_MODE_MINSIZE, 12)
	dock.grow_horizontal = Control.GROW_DIRECTION_BOTH
	dock.grow_vertical = Control.GROW_DIRECTION_BEGIN
	dock.custom_minimum_size.x = 465
	_tool_tabs = TabContainer.new()
	_tool_tabs.use_hidden_tabs_for_min_size = true
	dock.add_child(_tool_tabs)
	for category in ["Weather", "Water", "Land", "Climate", "Decades", "Life"]:
		var row := HBoxContainer.new()
		row.name = category
		row.alignment = BoxContainer.ALIGNMENT_CENTER
		row.add_theme_constant_override("separation", 6)
		_tool_tabs.add_child(row)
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
		var label := ("%s  %d+" if scaled else "%s  %d") % [d[1], d[4]] if int(d[4]) >= 0 else String(d[1])
		if scaled:
			d[5] += " The price shown is over empty land; it grows with the people it touches."
		var b := UiIcons.button(d[0], "", func(): main.set_tool(tool if main.weather_tool != tool else -1), label, 20.0)
		# Standard Controls: the tool's slot key, the same slot as its kind of power before the age of life.
		Controls.tip(b, "{tool_%d}  ·  %s" % [main.slot_of_tool(tool) + 1, d[5]])
		b.toggle_mode = true
		_tool_tabs.get_child(TOOL_TABS[tool]).add_child(b)
		_tools.append(b)
	for tool in rules.tools:
		_turn_prices.append(float(tool.cost) + float(rules.turn_cost))
	for tab in [0, 3, 4]:
		var wind := HBoxContainer.new()
		_tool_tabs.get_child(tab).add_child(wind)
		wind.add_theme_constant_override("separation", 2)
		for turn in [-1, 0, 1]:
			var button := UiTheme.button(["Left", "Wind", "Right"][turn + 1], func(): main.set_wind_turn(turn), true)
			button.focus_mode = Control.FOCUS_NONE
			Controls.tip(button, "Follow the prevailing wind ({tool_flip})" if turn == 0 else (
				"Turn the wind %d° %s for %d extra mana. The second circle moves." %
				[rules.turn_degrees, "left ({tool_less})" if turn < 0 else "right ({tool_more})", rules.turn_cost]))
			wind.add_child(button)
			_wind_buttons.append(button)
	_tool_tabs.tab_changed.connect(func(tab: int):
		if main.weather_tool >= 0 and TOOL_TABS[main.weather_tool] != tab:
			main.set_tool(-1))
	_preview = PanelContainer.new()
	add_child(_preview)
	_preview.set_anchors_and_offsets_preset(Control.PRESET_CENTER_BOTTOM, Control.PRESET_MODE_MINSIZE, 12)
	_preview.offset_bottom = -118
	_preview.grow_horizontal = Control.GROW_DIRECTION_BOTH
	_preview.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_preview.custom_minimum_size = Vector2(640, 0)
	_preview_box = VBoxContainer.new()
	_preview_box.add_theme_constant_override("separation", 4)
	_preview.add_child(_preview_box)
	_preview.visible = false


func _build_layer() -> void:
	_layer = _panel()
	_layer.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT, Control.PRESET_MODE_MINSIZE, 12)
	_layer.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_layer.offset_bottom = -292
	var col := VBoxContainer.new()
	_layer.add_child(col)
	var head := HBoxContainer.new()
	head.add_child(UiIcons.view("layers", 18))
	_layer_name = Label.new()
	_layer_name.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(_layer_name)
	head.add_child(Controls.tip(UiIcons.button("close", "", func(): main.set_overlay(0), "", 14.0), "Back to true colour ({map_view_1})"))
	col.add_child(head)
	layer_legend = VBoxContainer.new()
	col.add_child(layer_legend)
	_layer.visible = false


# A Ledger for a Growing World: the view bar, above the continent map. The society's own
# views first (Alt+1 to Alt+9), then the planet's physical layers in a menu, then the ledger.
var _view_bar: PanelContainer
var _society_buttons: Array[Button] = []
var _planet_menu: MenuButton


func _build_views() -> void:
	_view_bar = _panel()
	_shelved.append(_view_bar)
	_view_bar.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT, Control.PRESET_MODE_MINSIZE, 12)
	_view_bar.grow_vertical = Control.GROW_DIRECTION_BEGIN
	_view_bar.offset_bottom = -240
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 2)
	_view_bar.add_child(row)
	for i in Globe.SOCIETY_VIEWS.size():
		var v := Globe.SOCIETY + i
		var b := UiIcons.button(SocietyLegend.ICONS[i], "", func(): main.set_overlay(0 if main.globe.overlay == v else v), "", 17.0)
		Controls.tip(b, "%s ({society_view_%d})" % [SocietyLegend.TIPS[i], i + 1])
		b.toggle_mode = true
		row.add_child(b)
		_society_buttons.append(b)
	row.add_child(VSeparator.new())
	_planet_menu = MenuButton.new()
	_planet_menu.text = "Planet"
	_planet_menu.flat = false
	_planet_menu.tooltip_text = "The planet's own layers: temperature, rainfall, biomes, winds, ice, currents, hardships, plates and where knowledge spread"
	var popup := _planet_menu.get_popup()
	for i in Globe.OVERLAYS.size():
		popup.add_radio_check_item(Globe.OVERLAYS[i], i)
	popup.about_to_popup.connect(func():
		for i in Globe.OVERLAYS.size():
			popup.set_item_checked(i, i == main.globe.overlay))
	popup.id_pressed.connect(func(id: int): main.set_overlay(id))
	row.add_child(_planet_menu)
	row.add_child(Controls.tip(UiIcons.button("ledger", "", func(): main.toggle_ledger(), "Ledger", 17.0),
		"The ledger ({ledger}): every people, place, trade route and capability, sortable; click a row to go there"))


func _build_readings() -> void:
	var row := HBoxContainer.new()
	add_child(row)
	_shelved.append(row)
	row.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT)
	row.offset_right = -92
	row.offset_top = 118
	row.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	row.add_theme_constant_override("separation", 6)
	_bowl_button = UiIcons.solid(UiTheme.button("Spare bowl", toggle_bowl))
	_bowl_button.tooltip_text = "See what survived the last generation and where the first gift travelled."
	_bowl_button.add_theme_color_override("font_color", Color("94dbcd"))
	_bowl_button.hide()
	row.add_child(_bowl_button)
	_flame_button = UiIcons.solid(UiTheme.button("Carry the flame", toggle_flame))
	_flame_button.add_theme_color_override("font_color", Color("ffa273"))
	Controls.tip(_flame_button, "Follow one community and its descendants for 25 years. Choose who carries the fire. ({flame})")
	row.add_child(_flame_button)
	_weather_button = UiIcons.solid(UiTheme.button("Weather history", toggle_weather))
	_weather_button.tooltip_text = "See which communities gained food or lost it and follow them to their new homes."
	_weather_button.add_theme_color_override("font_color", Color("81d9d0"))
	row.add_child(_weather_button)
	_weather_button.hide()
	_promise_button = UiTheme.button("Challenges", toggle_promises)
	row.add_child(_promise_button)
	_promise_button.add_theme_color_override("font_color", UiTheme.ACCENT)
	_promise_button.tooltip_text = "Choose what matters over the next five years and draw mana to help."
	UiIcons.solid(_promise_button)
	_acumen_button = UiIcons.solid(UiTheme.button("Acumen", toggle_acumen))
	_acumen_button.add_theme_color_override("font_color", Color("ffce83"))
	_acumen_button.tooltip_text = "Earn Acumen through challenges. Choose a birthplace for a Great Person or hold a rite."
	row.add_child(_acumen_button)
	_res_button = UiIcons.solid(UiTheme.button("Resources", toggle_resources))
	_res_button.add_theme_color_override("font_color", Color("a8d8a0"))
	_res_button.tooltip_text = "Add or take away what the land holds at a place: forest, ore, salt, fish, wild plants and herds."
	row.add_child(_res_button)
	_gen_button = UiIcons.solid(UiTheme.button("Generations", toggle_generations))
	_gen_button.add_theme_color_override("font_color", Color("b9c8ff"))
	_gen_button.tooltip_text = "What you did and whether it held, and a jump of a generation."
	row.add_child(_gen_button)
	_readings = _panel()
	_readings.set_anchors_and_offsets_preset(Control.PRESET_TOP_RIGHT, Control.PRESET_MODE_MINSIZE, 12)
	_readings.offset_top = 162
	_readings.grow_horizontal = Control.GROW_DIRECTION_BEGIN
	_readings.custom_minimum_size.x = 342
	_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_scroll.follow_focus = true
	_readings.add_child(_scroll)
	var column := _pages
	column.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	column.add_theme_constant_override("separation", 8)
	_scroll.add_child(column)
	column.minimum_size_changed.connect(_fit_readings)
	resized.connect(_fit_readings)
	var head := HBoxContainer.new()
	column.add_child(head)
	_reading_title = UiTheme.heading("River gauge")
	_reading_title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(_reading_title)
	head.add_child(UiIcons.button("close", "Close readings", close_readings, "", 16.0))
	column.add_child(_bowl)
	_bowl.setup(main)
	_bowl.hide()
	column.add_child(_flame)
	_flame.setup(main)
	_flame.hide()
	column.add_child(_weather)
	_weather.setup(main)
	_weather.hide()
	column.add_child(_acumen)
	_acumen.setup(main)
	_acumen.hide()
	column.add_child(_promises)
	_promises.setup(main)
	_promises.hide()
	for page in [_generations, _resources, _route]:
		column.add_child(page)
		page.setup(main)
		page.hide()
	_river_body = VBoxContainer.new()
	column.add_child(_river_body)
	_river_text = UiTheme.note("")
	_river_body.add_child(_river_text)
	_trend_body = VBoxContainer.new()
	column.add_child(_trend_body)
	_trend_metric = OptionButton.new()
	_trend_metric.add_item("Population")
	_trend_metric.add_item("Lowest food reserves")
	_trend_metric.get_popup().set_item_tooltip(1, "Months of food in the least supplied settlement.")
	_trend_metric.fit_to_longest_item = false
	_trend_metric.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	_trend_metric.item_selected.connect(func(_i: int): _refresh_trend(main.state, true))
	_trend_body.add_child(_trend_metric)
	_trend_plot = preload("res://scripts/ui/society_trend.gd").new()
	_trend_body.add_child(_trend_plot)
	_trend_value = UiTheme.note("")
	_trend_body.add_child(_trend_value)
	_readings.hide()


func _fit_readings() -> void:
	# Long family names and a larger UI scale should never put a choice below the window.
	var height := minf(_pages.get_combined_minimum_size().y, maxf(104, size.y - _readings.offset_top - 40))
	if not is_equal_approx(height, _scroll.custom_minimum_size.y):
		_scroll.custom_minimum_size.y = height
		_readings.reset_size.call_deferred()


# The shell takes the place of the button rows and shows the tools only when
# they are asked for; the map-layer menu moves to its bar. Off: all as before.
func set_shell(on: bool, bar: Control, at: int) -> void:
	for c in _shelved:
		c.visible = not on
	_dock.visible = not on
	var home := _view_menu.get_parent()
	if on and home != bar:
		_view_menu.set_meta("home_index", _view_menu.get_index())
		_view_menu.reparent(bar, false)
		bar.move_child(_view_menu, at)
		_view_menu.text = "Map layers"
		_view_menu.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	elif not on and home != _corner:
		_view_menu.reparent(_corner, false)
		_corner.move_child(_view_menu, int(_view_menu.get_meta("home_index", _corner.get_child_count() - 1)))
		_view_menu.text = "View"
		_view_menu.size_flags_vertical = Control.SIZE_FILL
	if not on:
		_card.position = Vector2(12, 122)
		_layer.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_LEFT, Control.PRESET_MODE_MINSIZE, 12)
		_layer.offset_bottom = -292
		_readings.offset_top = 162


func readings_open() -> bool:
	return _readings.is_visible_in_tree()


func close_readings() -> void:
	_route.stop_follow()
	if _acumen.visible:
		main.globe.set_selected(-1)
		_acumen.hide()
	_readings.hide()
	main.society_view.focus_river(Vector3.ZERO)


func reset_readings() -> void:
	close_readings()
	_trend_year = -1
	_weather.reset()
	_flame.reset()
	_flame_seen = []
	_balance = -1
	_ages.clear()
	_await_cast = -2


func await_weather(previous: int) -> void:
	_await_cast = previous


func toggle_bowl() -> void:
	if _bowl.is_visible_in_tree():
		close_readings()
		return
	if main.state.society.bowl.is_empty():
		return
	if main.weather_tool >= 0:
		main.set_tool(-1)
	main.set_paused(true)
	_open_readings(false)
	_trend_body.hide()
	_bowl.show()
	_reading_title.text = "The spare bowl"
	_bowl.refresh(main.state.society, true)


func gift_journey() -> Dictionary:
	return _bowl.journey() if main.weather_tool < 0 else {}


func toggle_flame(group := -1) -> void:
	if _readings.visible and _flame.visible and group < 0:
		close_readings()
		return
	if main.weather_tool >= 0:
		main.set_tool(-1)
	_open_readings(false)
	_trend_body.hide()
	_flame.show()
	_reading_title.text = "Carry the flame"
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
	_bowl_button.visible = not so.bowl.is_empty()
	if main.weather_tool >= 0 and (_flame.is_visible_in_tree() or _bowl.is_visible_in_tree() or _acumen.is_visible_in_tree()):
		close_readings()
	_flame_button.text = "Carry the flame"
	if f.forecast >= 0 and f.outcome < 0:
		_flame_button.text = "Third Path   ·   %d/%d fed   ·   %d left" % [f.score, f.forecast + 1, f.horizon - f.progress]
	elif f.active:
		_flame_button.text = "Flame  ·  %d/%d fed" % [f.fed, f.goal]
	elif f.verdict >= 0:
		_flame_button.text = "Flame  ·  Verdict"
	if not _flame_seen.is_empty() and _flame_seen[0] == f.origin and f.origin >= 0:
		if f.get("outcome", -1) >= 0 and _flame_seen[4] < 0:
			if not _flame.is_visible_in_tree():
				toggle_flame()
			var result := "You beat both forecasts!" if f.score > f.forecast else "The Third Path has ended."
			var camp := " A new band set out." if f.camp else (" No band left in those years." if f.expected_camp else "")
			main.ui.flash("%s %d well-fed seasons.%s" % [result, f.score, camp])
		elif so.bowl.get("record", -1) >= 0 and _flame_seen[3] != so.bowl.record:
			main.ui.flash("A gift reached a hungry home. Open Spare bowl to trace the journey.")
		elif f.verdict >= 0 and _flame_seen[2] == -1:
			main.ui.flash("The generation has ended. Open Flame to read the verdict.")
		elif _flame_seen[1] < f.branches:
			main.ui.flash("A new branch has left home. Who should carry the flame?")
	_flame_seen = [f.origin, f.branches, f.verdict, so.bowl.get("record", -1), f.get("outcome", -1)]


func toggle_weather() -> void:
	if _readings.visible and _weather.visible:
		close_readings()
		return
	_open_readings(false)
	_trend_body.hide()
	_weather.show()
	_reading_title.text = "Weather history"
	_weather.refresh(main.state.society, true)


# Announce crossings even when several years pass between HUD updates.
# Sandbox and Chronicles: the mode's badge, the Generations button, and the jump's end.
func _update_mode(so: Dictionary) -> void:
	var mode := int(so.get("mode", 0))
	_mode_button.visible = mode != 0
	_mode_button.text = ["", "Sandbox", "Chronicles", "Choose a mode"][clampi(mode, 0, 3)]
	_mode_button.tooltip_text = ["", "Sandbox: every tool free, every speed, the broad land brush and stock edits. Click for Generations.",
		"Chronicles: Mana for the land, Acumen for the people, ordinary speeds, jumps earned. Click for Generations.",
		"This game was saved before Sandbox and Chronicles and keeps its old rules. Click to choose."][clampi(mode, 0, 3)]
	var j: Dictionary = so.get("jump", {})
	if j.get("running", false):
		_gen_button.text = "A generation passes…"
	elif j.get("can", false) and j.get("earned", false):
		_gen_button.text = "Generations  ·  ready"
	else:
		_gen_button.text = "Generations"
	# A jump ended: time is stopped; show what changed.
	var jumps := int(j.get("jumps", 0))
	if _jump_seen >= 0 and jumps > _jump_seen and not j.get("running", false) and not main.ui.shell.active:
		if not (_readings.visible and _generations.visible):
			toggle_generations()
		main.ui.flash("%d years have passed. Here is what changed." % int(round(float(j.get("report_years", 0.0)) - float(j.get("report_from", 0.0)))))
	_jump_seen = jumps


func _update_acumen(so: Dictionary) -> void:
	_acumen_button.text = "Acumen  free" if main.free_play() else "Acumen  %d" % so.acumen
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
						var unit := "gatherings" if life.calling in [5, 6] else "communities"
						notice = "%s at %d. Lessons have reached %d %s." % [life.name, age, life.taught, unit]
					elif age == 72:
						notice = "%s has died. Visit their birthplace in Acumen." % life.name
					else:
						notice = "%d years since the birth of %s. Open Acumen to see what remains." % [age, life.name]
			_ages[i] = life.age
	_balance = so.acumen
	if not notice.is_empty():
		main.ui.flash(notice)


func toggle_acumen() -> void:
	if _acumen.is_visible_in_tree():
		close_readings()
		return
	var cell: int = main.selected_cell
	main.set_tool(-1)
	main.set_paused(true)
	_open_readings(false)
	_trend_body.hide()
	_acumen.show()
	_reading_title.text = "Acumen  /  Great People & rites"
	_acumen.begin(cell)


func pick_community(direction: Vector3) -> bool:
	return _resources.pick(direction) or _acumen.pick(direction)


func toggle_generations() -> void:
	if _readings.visible and _generations.visible:
		close_readings()
		return
	_open_readings(false)
	_trend_body.hide()
	_generations.show()
	_reading_title.text = "Generations"
	_generations.refresh(main.state.society, true)


func toggle_resources() -> void:
	if _readings.visible and _resources.visible:
		close_readings()
		return
	var at: Vector3 = main.sim.cell_center(main.selected_cell) if main.selected_cell >= 0 else main.rig.target
	open_resources(at)


func open_resources(at: Vector3) -> void:
	main.set_tool(-1)
	_open_readings(false)
	_trend_body.hide()
	_resources.show()
	_reading_title.text = "Resources"
	_resources.begin(at)
	_resources.refresh(main.state.society)


# From a route's page: the Acumen panel at one end, with a project chosen.
func open_acumen_at(group: int, choice: int) -> void:
	var g: Dictionary = main.sim.get_group(group)
	if g.is_empty():
		return
	main.set_tool(-1)
	_open_readings(false)
	_trend_body.hide()
	_acumen.show()
	_reading_title.text = "Acumen  /  Great People & rites"
	_acumen.begin(int(g.cell))
	_acumen.select_choice(choice)


func _on_mode_button() -> void:
	if main.play_mode() == main.MODE_CLASSIC:
		main.name_dialog.open_mode_choice()
	else:
		toggle_generations()


func toggle_promises() -> void:
	if _readings.visible and _promises.visible:
		close_readings()
		return
	_open_readings(false)
	_trend_body.hide()
	_promises.show()
	_reading_title.text = "Challenges and promises"
	_promises.refresh(main.state.society, true)


func toggle_trends() -> void:
	if _readings.visible and _trend_body.visible:
		close_readings()
		return
	_open_readings(false)
	_refresh_trend(main.state, true)


func select_river(direction: Vector3) -> void:
	main.society_view.focus_river(direction)
	_open_readings(true)
	_refresh_river(main.state)


func _open_readings(river: bool) -> void:
	if not river:
		main.society_view.focus_river(Vector3.ZERO)
	main.ui.show_inspector(false)
	main.globe.set_selected(-1)
	main.selected_cell = -1
	if UiMotion.is_shown(main.history_panel):
		main.history_panel.toggle()
	if UiMotion.is_shown(main.chronicles_panel):
		main.chronicles_panel.toggle()
	_acumen.hide()
	_promises.hide()
	_weather.hide()
	_flame.hide()
	_bowl.hide()
	_generations.hide()
	_resources.hide()
	_route.hide()
	_route.stop_follow()
	_river_body.visible = river
	_trend_body.visible = not river
	_reading_title.text = "River gauge" if river else "Trends"
	_readings.show()
	_scroll.scroll_vertical = 0
	_fit_readings.call_deferred()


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


func _refresh_trend(state: Dictionary, force := false) -> void:
	var year := int(state.get("society", {}).get("year_index", 0))
	if year == _trend_year and not force:
		return
	_trend_year = year
	var history: Dictionary = main.sim.get_scores()
	var food := _trend_metric.selected == 1
	_trend_plot.set_history(history, food)
	var values: PackedFloat64Array = history["poorest" if food else "population"]
	_trend_value.text = ""
	if not values.is_empty():
		var last := values[-1]
		var value := months(last) if food else "%s people" % num(last)
		var years: PackedFloat64Array = history["years"]
		_trend_value.text = "Year %d · %s" % [Game.part2_year(years[-1]), value]


func _build_tip() -> void:
	_tip = PanelContainer.new()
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
	_update_strip(state)
	_update_card(state)
	_update_alerts(state)
	_watch_wars(so)
	var mana: float = so.get("mana", 0.0)
	var free: bool = main.free_play()
	_mana_label.text = "Free" if free else "%d" % int(mana)
	_mana.tooltip_text = "Sandbox: every tool and every Acumen choice is free. Mana and Acumen are not spent." if free else _mana_tip(so)
	_update_mode(so)
	Controls.tip(_view_button, "Fly out to the planet ({toggle_close_up})" if main.region_view.close else "Fly down to the land ({toggle_close_up})")
	(_view_button.get_meta("icon") as UiIcons.IconView).set_kind("planet" if main.region_view.close else "close_view")
	for i in _tools.size():
		_tools[i].disabled = mana < main.tool_cost(i)
		_tools[i].set_pressed_no_signal(main.weather_tool == i)
	if main.weather_tool >= 0:
		_tool_tabs.current_tab = TOOL_TABS[main.weather_tool]
	var steering: bool = main.is_weather(main.weather_tool)
	for i in _wind_buttons.size():
		var button := _wind_buttons[i]
		button.disabled = not steering or (i % 3 != 1 and not free and mana < _turn_prices[main.WEATHER_SLOTS[main.weather_tool]])
		button.set_pressed_no_signal(steering and i % 3 == main.wind_turn + 1)
	_update_preview(state)
	_update_fire(so)
	_weather_button.visible = int(so.get("last_weather", -1)) >= 0
	if _await_cast != -2 and int(so.get("last_weather", -1)) > _await_cast:
		_await_cast = -2
		_weather.reset()
		if not _weather.is_visible_in_tree():
			toggle_weather()
	var p: Dictionary = so.get("promises", {})
	_update_acumen(so)
	_promise_button.visible = not p.is_empty()
	if not p.is_empty():
		_promise_button.text = "Challenges"
		if p.current >= 0:
			var v: Dictionary = p.choices[p.current]
			var status := "Kept" if v.kept else "Broken"
			if p.elapsed < p.duration:
				status = "%d/%d  ·  %d left" % [v.hits, v.goal, p.duration - p.elapsed]
			_promise_button.text = "%s   /   %s" % [v.name, status]
		var active: Dictionary = so.get("challenges", {}).get("active", {})
		if not active.is_empty():
			_promise_button.text = "Challenge   /   %s" % active.title
	if _readings.visible:
		if _bowl.visible:
			_bowl.refresh(so)
		elif _flame.visible:
			_flame.refresh(so)
		elif _weather.visible:
			_weather.refresh(so)
		elif _acumen.visible:
			_acumen.refresh(so)
		elif _promises.visible:
			_promises.refresh(so)
		elif _generations.visible:
			_generations.refresh(so)
		elif _resources.visible:
			_resources.refresh(so)
		elif _route.visible:
			pass
		elif _river_body.visible:
			_refresh_river(state)
		else:
			_refresh_trend(state)


func on_overlay_changed(index: int) -> void:
	_layer_name.text = Globe.overlay_name(index)
	UiMotion.show_if(_layer, index != 0, Vector2(0.0, 1.0))
	for i in _society_buttons.size():
		_society_buttons[i].set_pressed_no_signal(index == Globe.SOCIETY + i)
	if Globe.is_society(index):
		SocietyLegend.build(layer_legend, index - Globe.SOCIETY, main)


static func num(v) -> String:
	var n := int(round(float(v)))
	var s := str(absi(n))
	var out := ""
	while s.length() > 3:
		out = "," + s.substr(s.length() - 3) + out
		s = s.substr(0, s.length() - 3)
	return ("-" if n < 0 else "") + s + out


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


# A people's name on its chip, as the land labels it ("Vaikaitan", "People").
static func chip_name(p: Dictionary) -> String:
	var n := String(p.get("name", "")).trim_prefix("the ").trim_prefix("The ")
	return n.left(1).to_upper() + n.substr(1)


static func people_name(p: Dictionary) -> String:
	return EonFilm._sentence(String(p.get("name", "")))


# The groups of each people that go hungry or face raiders, for the chips' marks.
func _troubles(state: Dictionary) -> Dictionary:
	var so: Dictionary = state.get("society", {})
	var out := {}
	for p in so.get("peoples", []):
		if p.get("has_hunger", false):
			out[int(p.id)] = {"hunger": true}
	for c in so.get("contacts", []):
		if c.get("current", true) and int(c.get("threat", 0)) > 0:
			for id in [int(c["a"]), int(c["b"])]:
				out[id] = out.get(id, {})
				out[id]["raid"] = true
		if c.get("war", false):
			for id in [int(c["a"]), int(c["b"])]:
				out[id] = out.get(id, {})
				out[id]["war"] = true
	return out


func _update_strip(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
	var peoples: Array = so.get("peoples", []).duplicate()
	peoples.sort_custom(func(a, b): return float(a["population"]) > float(b["population"]))
	var key := ""
	for p in peoples:
		if int(p.get("groups", 0)) > 0:
			key += "%d:%s|" % [p["id"], p["name"]]
	if key != _strip_key:
		_strip_key = key
		for c in _strip.get_children():
			_strip.remove_child(c)
			c.queue_free()
		_chips.clear()
		for p in peoples:
			if int(p.get("groups", 0)) <= 0:
				continue
			_strip.add_child(_make_chip(p))
	var troubles := _troubles(state)
	for p in peoples:
		var chip: Dictionary = _chips.get(int(p["id"]), {})
		if chip.is_empty():
			continue
		(chip["nums"] as Label).text = short_number(float(p["population"]))
		(chip["swatch"] as UiIcons.IconView).set_kind(WAY_ICONS[clampi(int(p["way"]), 0, 4)])
		var t: Dictionary = troubles.get(int(p["id"]), {})
		var badges: HBoxContainer = chip["badges"]
		var want := []
		for k in ["war", "raid", "hunger"]:
			if t.get(k, false):
				want.append(k)
		if float(p.get("sail_since", -1.0)) >= 0.0:
			want.append("boat")  # sprint 11: they sail
		if str(want) != String(badges.get_meta("key", "")):
			badges.set_meta("key", str(want))
			for c in badges.get_children():
				c.queue_free()
			for k in want:
				var tint := UiTheme.VALUE if k == "boat" else (HUNGER if k != "raid" else Color(1.0, 0.55, 0.35))
				badges.add_child(UiIcons.view(k, 16, tint))
		(chip["button"] as Button).tooltip_text = _people_tip(p, t)
		(chip["button"] as Button).set_pressed_no_signal(_card_people == int(p["id"]) and _card.visible)


func _make_chip(p: Dictionary) -> Button:
	var id: int = p["id"]
	var b := UiIcons.solid(Button.new())
	b.toggle_mode = true
	b.focus_mode = Control.FOCUS_NONE
	b.pressed.connect(func(): pin_people(id if not (_card_people == id and _card.visible) else -1))
	var row := HBoxContainer.new()
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_theme_constant_override("separation", 7)
	b.add_child(row)
	var sw := UiIcons.view(WAY_ICONS[clampi(int(p["way"]), 0, 4)], 24, Color(0.06, 0.06, 0.08))
	sw.fill = SocietyView.people_colour(id)
	sw.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	row.add_child(sw)
	var name := Label.new()
	name.text = chip_name(p)
	name.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(name)
	var nums := Label.new()
	nums.add_theme_color_override("font_color", UiTheme.VALUE)
	nums.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(nums)
	var badges := HBoxContainer.new()
	badges.add_theme_constant_override("separation", 2)
	badges.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(badges)
	row.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT, Control.PRESET_MODE_MINSIZE, 6)
	_chips[id] = {"button": b, "swatch": sw, "name": name, "nums": nums, "badges": badges, "row": row}
	# The button sizes itself to its row.
	row.minimum_size_changed.connect(func(): b.custom_minimum_size = row.get_combined_minimum_size() + Vector2(12, 8))
	b.custom_minimum_size = Vector2(160, 36)
	return b


func _people_tip(p: Dictionary, t: Dictionary) -> String:
	var lines: Array = []
	lines.append("%s · %s people in %d %s" % [WAY_WORDS[clampi(int(p["way"]), 0, 4)], Part2Hud.num(p["population"]),
		int(p["groups"]), "place" if int(p["groups"]) == 1 else "places"])
	if t.get("war", false):
		lines.append("At war")
	if t.get("hunger", false):
		lines.append("Some of them are hungry")
	if t.get("raid", false):
		lines.append("Raiders may come")
	if float(p.get("sail_since", -1.0)) >= 0.0:
		lines.append("They sail out of sight of land")
	lines.append("Click for more")
	return "\n".join(lines)


func _mana_tip(so: Dictionary) -> String:
	var earned: int = int(so.get("earned", 0))
	var triggers: Array = SimCore.society_rules()["triggers"]
	var next: Array = []
	for i in triggers.size():
		if (earned >> i) & 1 == 0:
			next.append("%s +%s" % [String(triggers[i]["title"]), _mana_text(float(triggers[i]["mana"]) * float(so.get("mana_scale", 1.0)))])
	var text := "Mana: earned from moments in their history"
	# Powers That Grow: a yearly income by how many live and how well, paid at harvest.
	var income: Dictionary = so.get("income", {})
	if not income.is_empty():
		text += ", and each harvest by how well the world is doing"
		text += "\nThis year: +%s  (the poorest tenth fed %d%% of their need, %d%% of people sure of food)" % [
			_mana_text(float(income.get("mana", 0.0))), roundi(float(income.get("poorest", 0.0)) * 100.0),
			roundi(float(income.get("secure", 0.0)) * 100.0)]
	if float(so.get("mana_scale", 1.0)) > 1.005:
		text += " (your start's difficulty pays %.1f times the usual)" % float(so["mana_scale"])
	if not next.is_empty():
		text += "\nStill to come: " + ", ".join(next.slice(0, 3))
	return text


func _mana_text(mana: float) -> String:
	return "%d" % roundi(mana) if absf(mana - roundf(mana)) < 0.05 else "%.1f" % mana


# --- The pinned card ------------------------------------------------------------------------

func pin_people(id: int) -> void:
	_card_people = id
	_renaming = false
	_card_key = ""
	if id < 0:
		if _card.visible:
			UiMotion.conceal(_card, Vector2(0.0, 0.0))
	else:
		_update_card(main.state)
		if not UiMotion.is_shown(_card):
			UiMotion.reveal(_card, Vector2(0.0, 0.0))
	update(main.state, true)


func card_open() -> bool:
	return _card.visible and _card_people >= 0


func _find_people(state: Dictionary, id: int) -> Dictionary:
	for p in state.get("society", {}).get("peoples", []):
		if int(p["id"]) == id:
			return p
	return {}


func _update_card(state: Dictionary) -> void:
	if _card_people < 0:
		return
	var p := _find_people(state, _card_people)
	if p.is_empty() or int(p.get("groups", 0)) <= 0:
		pin_people(-1)
		return
	_card.position.y = _strip.position.y + _strip.size.y + 8.0
	# Sprint 12 (review F13): while the name is being typed the card stays as
	# it is; a rebuild (every few hundred ms as numbers change) freed the field.
	if _renaming and _card_key != "":
		return
	var so: Dictionary = state.get("society", {})
	var key := "%s|%d|%d|%d|%d|%s|%s" % [p["name"], int(p["population"] / 100.0), int(float(p["poorest"]) * 100.0),
		int(float(p["happiness"]) * 100.0), int(p["groups"]), str(_renaming), str(so.get("myths", []).size())]
	key += "|f%s" % str(main.follows(0, int(p["id"])))
	for c in so.get("contacts", []):
		key += "|%d-%d:%d:%d:%s" % [c["a"], c["b"], c["state"], int(c.get("current", true)), str(c.get("war", false))]
	var cu: Dictionary = main.sim.get_culture(int(p["id"]))  # knowledge travels: on demand, only while the card is open
	key += _culture_key(cu)
	if key == _card_key:
		return
	_card_key = key
	for c in _card_box.get_children():
		_card_box.remove_child(c)
		c.queue_free()
	var id: int = p["id"]
	# Head: swatch, name (or the rename field), rename, close.
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 8)
	var sw := UiIcons.view(WAY_ICONS[clampi(int(p["way"]), 0, 4)], 30, Color(0.06, 0.06, 0.08))
	sw.fill = SocietyView.people_colour(id)
	head.add_child(sw)
	if _renaming:
		var edit := LineEdit.new()
		edit.text = people_name(p).trim_prefix("The ")
		edit.max_length = 40
		edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		edit.text_submitted.connect(func(t):
			main.sim.rename_people(id, t)
			_renaming = false
			_card_key = "")
		head.add_child(edit)
		edit.call_deferred("grab_focus")
	else:
		var name := Label.new()
		name.text = people_name(p)
		name.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 5)
		name.add_theme_color_override("font_color", SocietyView.people_colour(id).lightened(0.3))
		name.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		name.clip_text = true
		head.add_child(name)
		var first_unnamed: bool = int(p.get("parent", -1)) < 0 and String(state.get("species", {}).get("name", "")) == ""
		head.add_child(UiIcons.button("rename", "Rename", func():
			if first_unnamed:
				main.open_naming()
			else:
				_renaming = true
				_card_key = ""
				_update_card(main.state), "", 16.0))
	head.add_child(UiIcons.button("show", "Look at them", func(): main.show_problem(p.get("heart", p["direction"])), "", 16.0))
	# A Ledger for a Growing World: follow them in the outliner.
	var followed: bool = main.follows(0, id)
	var star := UiIcons.button("followed" if followed else "follow", "Stop following them" if followed else "Follow them: they stay in the list on the right",
		func():
			main.follow(0, id, not main.follows(0, id))
			_card_key = ""
			_update_card(main.state), "", 16.0)
	if followed:
		(star.get_meta("icon") as UiIcons.IconView).colour = UiTheme.ACCENT
	head.add_child(star)
	head.add_child(Controls.tip(UiIcons.button("close", "", func(): pin_people(-1), "", 16.0), "Close ({cancel})"))
	_card_box.add_child(head)
	# How they live, and how many.
	_card_box.add_child(_fact(WAY_ICONS[clampi(int(p["way"]), 0, 4)], "%s · %s" % [WAY_WORDS[clampi(int(p["way"]), 0, 4)],
		"salt of their own" if p.get("salt", false) else ("salt by trade" if p.get("salt_traded", false) else "no salt")],
		String(p.get("food", ""))))
	_card_box.add_child(_fact("people", "%s in %d %s" % [Part2Hud.num(p["population"]), int(p["groups"]),
		"place" if int(p["groups"]) == 1 else "places"], ""))
	_card_box.add_child(_meter("Poorest", float(p["poorest"]), "Food the worst-off place has for the year ahead, as a share of its need"))
	_card_box.add_child(_meter("Happiness", float(p["happiness"]), "Share of the last five years they ate their fill"))
	if int(p.get("parent", -1)) >= 0:
		var why := "far from where %s began" % p.get("origin", "") if String(p.get("barrier", "distance")) == "distance" \
			else "%s lay between" % p.get("barrier", "")
		_card_box.add_child(_fact("split", "A people since year %d" % (Game.part2_year(float(p["founded_years"]))),
			"Set apart: %s" % why))
	# Knowledge travels: how they decide, what they do and what they believe.
	_add_culture(cu)
	# Their neighbours.
	var names := {}
	for q in so.get("peoples", []):
		names[int(q["id"])] = q
	for c in so.get("contacts", []):
		if not c.get("current", true) or (int(c["a"]) != id and int(c["b"]) != id):
			continue
		var other: int = int(c["b"]) if int(c["a"]) == id else int(c["a"])
		if not names.has(other):
			continue
		_card_box.add_child(_neighbour(names[other], c, id, _speech_with(cu, other)))
	# Their stories, by title; hover tells what each changed.
	for m in so.get("myths", []):
		if int(m["people"]) != id:
			continue
		var row := _fact("story", String(m["title"]), String(m["effect"]))
		_card_box.add_child(row)
	_card.call_deferred("reset_size")
	var foot := HBoxContainer.new()
	foot.add_theme_constant_override("separation", 6)
	foot.add_child(Controls.tip(UiIcons.button("voices", "", func(): main.toggle_chronicles(), "Voices"), "Chronicles ({chronicles})"))
	foot.add_child(Controls.tip(UiIcons.button("record", "", func(): main.toggle_history(), "Record"), "Record ({record})"))
	_card_box.add_child(foot)


func _fact(icon: String, text: String, tip: String) -> Control:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 8)
	row.tooltip_text = tip
	row.mouse_filter = Control.MOUSE_FILTER_PASS if tip != "" else Control.MOUSE_FILTER_IGNORE
	var ic := UiIcons.view(icon, 18, UiTheme.MUTED)
	ic.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	row.add_child(ic)
	var l := Label.new()
	l.text = text
	l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	l.clip_text = true
	l.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(l)
	if tip == "" and text.length() > 40:
		row.tooltip_text = text
		row.mouse_filter = Control.MOUSE_FILTER_PASS
	return row


func _meter(title: String, v: float, tip: String) -> Control:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 8)
	row.tooltip_text = tip
	row.mouse_filter = Control.MOUSE_FILTER_PASS
	var l := Label.new()
	l.text = title
	l.custom_minimum_size = Vector2(90, 0)
	l.add_theme_color_override("font_color", UiTheme.MUTED)
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(l)
	var bar := ProgressBar.new()
	bar.min_value = 0.0
	bar.max_value = 1.0
	bar.value = clampf(v, 0.0, 1.0)
	bar.show_percentage = false
	bar.custom_minimum_size = Vector2(0, 8)
	bar.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bar.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	if v < 0.95:
		var fill := StyleBoxFlat.new()
		fill.bg_color = HUNGER if v < 0.6 else UiTheme.WARN
		fill.set_corner_radius_all(3)
		bar.add_theme_stylebox_override("fill", fill)
	row.add_child(bar)
	var n := Label.new()
	n.text = "%d%%" % int(round(v * 100.0))
	n.custom_minimum_size = Vector2(48, 0)
	n.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
	n.add_theme_color_override("font_color", UiTheme.VALUE)
	n.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(n)
	return row


# --- Knowledge travels: the card's culture rows -------------------------------------------

const PRACTICE_ICONS := ["granary", "canal", "plough", "palisade", "rack"]
const POLITY_ICONS := ["bands", "council", "chief"]


static func _culture_key(cu: Dictionary) -> String:
	var k := "|c%d" % int(cu.get("polity", 0))
	for pr in cu.get("practices", []):
		k += ":%d.%d.%d" % [int(pr["practice"]), int(pr["villages"]), int(pr["knowing"])]
	for b in cu.get("beliefs", []):
		k += ":b%d%s" % [int(b["belief"]), "h" if b["held"] else ""]
	return k


func _add_culture(cu: Dictionary) -> void:
	if cu.is_empty():
		return
	# How they decide: one line, the reason on hover.
	var polity := clampi(int(cu.get("polity", 0)), 0, 2)
	var seat := String(cu.get("seat_place", ""))
	var how: String = ["Each band decides for itself", "The elders decide together",
		"A chief rules" + (" from " + seat if seat != "" else "")][polity]
	var tip := String(cu.get("polity_why", ""))
	if float(cu.get("polity_since", -1.0)) > 0.0 and tip != "":
		tip = "Since year %d: %s" % [Game.part2_year(float(cu["polity_since"])), tip]
	_card_box.add_child(_fact(POLITY_ICONS[polity], how, tip))
	# What they do: a glyph a practice, bright where villages use it, faint where it is only known.
	var practices: Array = cu.get("practices", [])
	if not practices.is_empty():
		var row := HBoxContainer.new()
		row.add_theme_constant_override("separation", 10)
		for pr in practices:
			var used := int(pr["villages"]) > 0
			var ic := UiIcons.view(PRACTICE_ICONS[clampi(int(pr["practice"]), 0, 4)], 22,
				UiTheme.VALUE if used else Color(UiTheme.MUTED, 0.45))
			ic.mouse_filter = Control.MOUSE_FILTER_PASS
			ic.tooltip_text = _practice_tip(pr)
			row.add_child(ic)
		_card_box.add_child(row)
	# What they believe, once it is held.
	for b in cu.get("beliefs", []):
		if b["held"]:
			_card_box.add_child(_fact("belief", String(b["name"]), String(b["does"])))


static func _practice_tip(pr: Dictionary) -> String:
	var t := String(pr["name"])
	var word := String(pr.get("word", ""))
	if word != "":
		t += ": they call it \"%s\"" % word
		if String(pr.get("word_from", "")) != "":
			t += ", a word of %s" % pr["word_from"]
	var used := int(pr["villages"])
	var known := int(pr["knowing"])
	if used > 0:
		t += "\nUsed in %d %s" % [used, "village" if used == 1 else "villages"]
	else:
		t += "\nKnown in %d %s, but no village uses it: it does not fit their land or needs" % [known, "village" if known == 1 else "villages"]
	if String(pr.get("learned_from", "")) != "":
		t += "\nLearned from %s" % pr["learned_from"]
	t += "\n" + String(pr["does"])
	return t


static func _speech_with(cu: Dictionary, other: int) -> float:
	for sd in cu.get("speech", []):
		if int(sd["people"]) == other:
			return float(sd["understanding"])
	return -1.0


func _neighbour(q: Dictionary, c: Dictionary, me: int, understood := -1.0) -> Control:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 8)
	row.mouse_filter = Control.MOUSE_FILTER_PASS
	var war: bool = c.get("war", false)
	var state_i: int = clampi(int(c["state"]), 0, 2)
	var icon: String = "war" if war else CONTACT_ICONS[state_i]
	var col := Color(1.0, 0.42, 0.32) if war or state_i == 2 else (Color(1.0, 0.82, 0.45) if state_i == 1 else UiTheme.MUTED)
	var ic := UiIcons.view(icon, 18, col)
	ic.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	row.add_child(ic)
	var sw := UiIcons.view("", 12)
	sw.fill = SocietyView.people_colour(int(q["id"]))
	sw.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	row.add_child(sw)
	var l := Label.new()
	l.text = people_name(q)
	l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(l)
	if understood >= 0.0:
		# Their speech: the bubbles fade as the tongues part.
		var sp := UiIcons.view("speech", 16, Color(UiTheme.MUTED, lerpf(0.25, 1.0, understood)))
		sp.size_flags_vertical = Control.SIZE_SHRINK_CENTER
		row.add_child(sp)
	var days := maxi(1, int(round(float(c["cost"]))))
	var d := Label.new()
	d.text = "%d %s" % [days, "day" if days == 1 else "days"]
	d.add_theme_color_override("font_color", UiTheme.MUTED)
	d.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(d)
	var goods: Array = []
	var a_is_me := int(c["a"]) == me
	if c.get("salt_ab", false):
		goods.append("salt to " + ("them" if a_is_me else "us"))
	if c.get("salt_ba", false):
		goods.append("salt to " + ("us" if a_is_me else "them"))
	var to_them := float(c.get("food_ab" if a_is_me else "food_ba", 0.0))
	var to_us := float(c.get("food_ba" if a_is_me else "food_ab", 0.0))
	if to_them >= 1.0:
		goods.append("food to them")
	if to_us >= 1.0:
		goods.append("food to us")
	var what: String = "At war" if war else ["They have met", "They trade", "Raids between them"][state_i]
	row.tooltip_text = what + ((": " + ", ".join(goods)) if not goods.is_empty() else "") + \
		("\nHunger beside full stores: raiders may come" if int(c.get("threat", 0)) > 0 else "") + \
		("" if understood < 0.0 else "\n" + ("They understand each other" if understood >= 0.85
			else ("They understand each other in part" if understood >= 0.5 else "They need go-betweens to talk")))
	return row


# --- Alerts ---------------------------------------------------------------------------------

func _update_alerts(state: Dictionary) -> void:
	var so: Dictionary = state.get("society", {})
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


# --- The armed tool's preview ---------------------------------------------------------------

func _mark_forecast(g: Dictionary, reading: String, change: float) -> void:
	var place := String(g.place).rsplit(" of ", true, 1)[-1]
	_forecast_sites.append({"direction": g.direction, "label": "%s   %s" % [EonFilm._sentence(place), reading],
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
		if _preview.visible:
			UiMotion.conceal(_preview, Vector2(0.5, 1.0))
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
	if pinned:
		key += "|%d|%d" % [hash(main.weather_target), state.society.season]
	if key == _preview_key and UiMotion.is_shown(_preview):
		return
	_preview_key = key
	_forecast_sites = []
	for c in _preview_box.get_children():
		_preview_box.remove_child(c)
		c.queue_free()
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 8)
	head.add_child(UiIcons.view(TOOL_ICONS[tool], 20, UiTheme.ACCENT))
	var title := Label.new()
	title.text = main.tool_name(tool)
	title.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 2)
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(title)
	if not river:
		var wind: String = ["Wind left", "Prevailing wind", "Wind right"][main.wind_turn + 1]
		head.add_child(_muted(Controls.text("%s   ·   {tool_less} {tool_more} turn   ·   {tool_flip} reset") % wind))
	if river:
		# The one tool that can't be taken back: said where the player decides.
		var tag := Label.new()
		tag.text = "Permanent"
		tag.add_theme_color_override("font_color", UiTheme.WARN)
		head.add_child(tag)
	head.add_child(UiIcons.view("mana", 16, Color(0.72, 0.62, 1.0)))
	var cost := Label.new()
	cost.text = "%d" % int(main.tool_cost(tool))
	cost.add_theme_color_override("font_color", Color(0.80, 0.74, 1.0))
	head.add_child(cost)
	_preview_box.add_child(head)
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
		_preview_box.add_child(_muted(Controls.text("Point at the land · {cancel} or right-click cancels")))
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
				if delta >= 0.01:
					gaining += float(fx.people)
				elif delta <= -0.01:
					losing += float(fx.people)
			if gaining + losing > 0:
				var forecast := PackedStringArray()
				if gaining > 0:
					forecast.append("%s people may gain" % num(gaining))
				if losing > 0:
					forecast.append("%s may lose food" % num(losing))
				var balance := UiTheme.heading("Food outlook   /   " + "   ·   ".join(forecast), 15)
				balance.add_theme_color_override("font_color", UiTheme.WARN if losing > 0 else UiTheme.VALUE)
				_preview_box.add_child(balance)
		var shown := 0
		for fx in pv.get("effects", []):
			if shown >= 4:
				break
			var row := _effect_row(fx, river)
			if row == null:
				continue
			if pinned and shown == 0:
				var delta := (float(fx.food_after) - float(fx.food_before)) * 12
				if absf(delta) >= 0.12:
					var g: Dictionary = main.sim.get_group(fx.group)
					if not g.is_empty():
						_mark_forecast(g, "food %+.1f mo" % delta, delta)
			_preview_box.add_child(row)
			shown += 1
		if shown == 0:
			_preview_box.add_child(_muted("Little change expected in food supplies"))
		if not river and pv.get("river_group", -1) >= 0:
			var g: Dictionary = main.sim.get_group(pv.river_group)
			if not g.is_empty():
				var words := "Downwind runoff   ·   %+.1f%% of normal river flow at %s" % [pv.river_change * 100.0, g.place]
				var risk: Control
				if pinned:
					_mark_forecast(g, "river %+.1f%%" % (pv.river_change * 100.0), pv.river_change)
					risk = UiTheme.button(words + "   ›", func(): main.show_problem(g.direction))
					risk.tooltip_text = "Visit this river before you decide. The food outlook may miss changes farther downstream."
				else:
					risk = _muted(words)
				risk.add_theme_color_override("font_color", UiTheme.WARN if pv.river_change < 0 else UiTheme.VALUE)
				_preview_box.add_child(risk)
		if pinned:
			var actions := HBoxContainer.new()
			_preview_box.add_child(actions)
			var cast := UiTheme.button("Cast " + main.tool_name(tool), main.cast_pinned_weather)
			cast.disabled = not pv.affordable
			cast.add_theme_color_override("font_color", UiTheme.ACCENT)
			actions.add_child(cast)
			actions.add_child(UiTheme.button("See downwind", func(): main.show_problem(pv.downwind)))
			actions.add_child(UiTheme.button("Both", func():
				main.come_down(true)
				main.frame_weather(pv.direction, pv.downwind)))
			actions.add_child(UiTheme.button("Return to source", func(): main.show_problem(pv.direction)))
			actions.add_child(UiTheme.button("Cancel", func(): main.set_tool(-1)))
		else:
			var hint := Controls.text("Click to pay   ·   {cancel} cancels" if river else "Click to pay   ·   Shift-click to pin and compare winds   ·   {cancel} cancels")
			_preview_box.add_child(_muted(hint + ("" if pv.get("affordable", true) else " · not enough mana")))
	if not UiMotion.is_shown(_preview):
		UiMotion.reveal(_preview, Vector2(0.5, 1.0))


# Restless Ground: easing the ground, armed. What is building under the
# pointer, how soon, who lives within its reach, the price. In years from
# now, not a date: the people only know the signs.
func _ease_preview(state: Dictionary) -> void:
	var pv: Dictionary = state.get("ease_preview", {})
	var hovering: bool = main.rain_hover != Vector3.ZERO and pv.get("armed", false)
	var key := "ease|%s|%s|%s|%s|%.0f|%s" % [str(hovering), str(pv.get("valid", false)), str(pv.get("summary", "")),
		str(pv.get("reason", "")), float(pv.get("cost", 0.0)), str(pv.get("affordable", false))]
	if key == _preview_key and UiMotion.is_shown(_preview):
		return
	_preview_key = key
	for c in _preview_box.get_children():
		_preview_box.remove_child(c)
		c.queue_free()
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 8)
	head.add_child(UiIcons.view("volcano", 20, UiTheme.ACCENT))
	var title := Label.new()
	title.text = main.tool_name(main.EASE_TOOL)
	title.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 2)
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(title)
	head.add_child(UiIcons.view("mana", 16, Color(0.72, 0.62, 1.0)))
	var cost := Label.new()
	cost.text = "%d" % int(round(float(pv.get("cost", 0.0)))) if hovering and pv.get("valid", false) else "–"
	cost.add_theme_color_override("font_color", Color(0.80, 0.74, 1.0))
	head.add_child(cost)
	_preview_box.add_child(head)
	if not hovering:
		_preview_box.add_child(_muted(Controls.text("Point at a volcano or a fault line in the known land · {cancel} cancels")))
	elif not pv.get("valid", false):
		_preview_box.add_child(_muted("Not here: " + String(pv.get("reason", ""))))
		_preview_box.add_child(_muted("Nothing is paid"))
	else:
		var text := Label.new()
		text.text = String(pv.get("summary", ""))
		text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		text.custom_minimum_size = Vector2(600, 0)
		_preview_box.add_child(text)
		var years := maxf(0.0, float(pv.get("next_years", 0.0)) - float(state.get("era_years", 0.0)))
		var when := "within a lifetime" if years < 60.0 else ("within a few lifetimes" if years < 250.0 else "far off, but building")
		_preview_box.add_child(_muted("It would come %s · it costs more the sooner it would come" % when))
		_preview_box.add_child(_muted(Controls.text("Click to pay · {cancel} cancels") + ("" if pv.get("affordable", true) else " · not enough mana")))
	if not UiMotion.is_shown(_preview):
		UiMotion.reveal(_preview, Vector2(0.5, 1.0))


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
	if key == _preview_key and UiMotion.is_shown(_preview):
		return
	_preview_key = key
	for c in _preview_box.get_children():
		_preview_box.remove_child(c)
		c.queue_free()
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 8)
	head.add_child(UiIcons.view("sculpt" if shape else "salt", 20, UiTheme.ACCENT))
	var title := Label.new()
	title.text = main.tool_name(tool)
	if shape:
		title.text += " · %s %d m" % ["raise" if main.shape_raise else "lower", int(main.shape_step)]
	title.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 2)
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(title)
	head.add_child(UiIcons.view("mana", 16, Color(0.72, 0.62, 1.0)))
	var cost := Label.new()
	var amount: float = float(pv.get("cost", 0.0)) if hovering and pv.get("valid", false) else float(main.tool_cost(tool))
	cost.text = ("%.1f" % amount) if shape and amount < 10.0 else "%d" % int(round(amount))
	cost.add_theme_color_override("font_color", Color(0.80, 0.74, 1.0))
	head.add_child(cost)
	_preview_box.add_child(head)
	if shape and main.mode_rules().get("broad_land", false):
		# Sandbox: how wide, apart from how high: a district up to a mountain range.
		var reach := HBoxContainer.new()
		reach.add_theme_constant_override("separation", 6)
		var rings: int = main.shape_rings()
		var words := Label.new()
		words.text = "Reach: one district and its ring" if rings == 0 else "Reach: %d rings beyond the centre" % (rings + 1)
		words.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		reach.add_child(words)
		var narrower := UiTheme.button("Narrower", func(): main.shape_reach_by(-1))
		narrower.disabled = rings <= 0
		reach.add_child(narrower)
		var wider := UiTheme.button("Wider", func(): main.shape_reach_by(1))
		wider.disabled = rings >= main.BROAD_REACH[-1]
		reach.add_child(wider)
		_preview_box.add_child(reach)
	if not shape:
		# Sprint 11 (playtest): where it can be done, before a place is picked.
		var places := (pv.get("eligible", PackedVector3Array()) as PackedVector3Array).size()
		_preview_box.add_child(_muted("Outlined in white: the %d %s in the known land where salt lies in a dry closed hollow" % [places, "place" if places == 1 else "places"]
			if places > 0 else "Nowhere in the known land holds salt in a dry closed hollow"))
	if not hovering:
		var wide := " · Shift-scroll how wide" if shape and main.mode_rules().get("broad_land", false) else ""
		_preview_box.add_child(_muted(Controls.text("Point at the land · " + ("{tool_flip} raise or lower · {tool_less} {tool_more} how far" + wide + " · " if shape else "") + "{cancel} cancels")))
	elif not pv.get("valid", false):
		_preview_box.add_child(_muted(("Not here: " if shape else "No salt here: ") + String(pv.get("reason", ""))))
		_preview_box.add_child(_muted(Controls.text("Nothing is paid" + (" · {tool_flip} raise or lower · {tool_less} {tool_more} how far" if shape else ""))))
	else:
		var text := Label.new()
		text.text = String(pv.get("summary", ""))
		text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		text.custom_minimum_size = Vector2(600, 0)
		_preview_box.add_child(text)
		if shape:
			var used := int(pv.get("cells_after", 0))
			var cap := int(SimCore.society_rules()["ground"]["max_cells"])
			_preview_box.add_child(_muted("Districts reshaped in all: %d of %d · what people do with it is theirs" % [used, cap]
				+ (" · held at its bound" if pv.get("limited", false) else "")))
		_preview_box.add_child(_muted("Click to pay" + (" (again to go further)" if shape else "") + " · Esc cancels"
			+ ("" if pv.get("affordable", true) else " · not enough mana")))
	if not UiMotion.is_shown(_preview):
		UiMotion.reveal(_preview, Vector2(0.5, 1.0))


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
	if key == _preview_key and UiMotion.is_shown(_preview):
		return
	_preview_key = key
	for c in _preview_box.get_children():
		_preview_box.remove_child(c)
		c.queue_free()
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 8)
	head.add_child(UiIcons.view(TOOL_ICONS[tool], 20, UiTheme.ACCENT))
	var title := Label.new()
	title.text = String(pv.get("name", "")) if valid and String(pv.get("name", "")) != "" else main.tool_name(tool)
	if tool == main.PASS_TOOL:
		title.text += " · " + ("open" if main.pass_open else "close")
	elif tool == main.SPREAD_TOOL and not valid:
		title.text += " · " + ("a plant" if main.spread_plant else "a herd")
	title.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 2)
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(title)
	if tool == main.SPRING_TOOL or tool == main.PASS_TOOL:
		# Neither fades: said where the player decides.
		var tag := Label.new()
		tag.text = "Lasting"
		tag.add_theme_color_override("font_color", UiTheme.WARN)
		head.add_child(tag)
	head.add_child(UiIcons.view("mana", 16, Color(0.72, 0.62, 1.0)))
	var cost := Label.new()
	cost.text = "%d" % ceili(float(pv.get("cost", 0.0))) if valid else "%d+" % int(main.tool_cost(tool))
	cost.add_theme_color_override("font_color", Color(0.80, 0.74, 1.0))
	head.add_child(cost)
	_preview_box.add_child(head)
	var flip := " · {tool_flip} open or close" if tool == main.PASS_TOOL else (" · {tool_flip} plant or herd" if tool == main.SPREAD_TOOL else "")
	if not hovering:
		var where: String = ["Point at dry land", "Point at high, rough ground between two peoples", "Point at a place", "Point at a farming place",
			"Point at land beyond a wild kind's range"][tool - main.SPRING_TOOL]
		_preview_box.add_child(_muted(Controls.text(where + flip + " · {cancel} cancels")))
	elif not valid:
		_preview_box.add_child(_muted("Not here: " + String(pv.get("reason", ""))))
		_preview_box.add_child(_muted(Controls.text("Nothing is paid" + flip)))
	else:
		var text := Label.new()
		text.text = String(pv.get("summary", ""))
		text.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		text.custom_minimum_size = Vector2(600, 0)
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
			var balance := UiTheme.heading("   ·   ".join(parts), 15)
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
		_preview_box.add_child(_muted(Controls.text("Click to pay" + flip + " · {cancel} cancels")
			+ ("" if pv.get("affordable", true) else " · not enough mana")))
	if not UiMotion.is_shown(_preview):
		UiMotion.reveal(_preview, Vector2(0.5, 1.0))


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
	place.text = EonFilm._sentence(String(fx.get("place", "")))
	if String(fx.get("note", "")) != "":
		place.text = String(fx.note)
		place.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
		place.custom_minimum_size = Vector2(460, 0)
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
	var l := Label.new()
	l.text = text
	l.add_theme_color_override("font_color", UiTheme.MUTED)
	l.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE - 1)
	return l


# One village the tool would change: its name, then before → after.
func _effect_row(fx: Dictionary, river: bool) -> Control:
	var before: float = fx.get("before", 0.0)
	var after: float = fx.get("after", 0.0)
	if not river and absf(after - before) < 0.01 and absf(float(fx.get("food_after", 0.0)) - float(fx.get("food_before", 0.0))) < 0.01:
		return null
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	var better := after > before
	row.add_child(UiIcons.view("village", 16, UiTheme.MUTED))
	var place := Label.new()
	place.text = EonFilm._sentence(String(fx.get("place", ""))) + (" (downwind)" if fx.get("downwind", false) else "")
	place.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	place.clip_text = true
	place.custom_minimum_size = Vector2(320, 0)
	place.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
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
		if absf(food_delta) >= 0.01:
			better = food_delta > 0
			change.text = "food %.1f → %.1f mo" % [float(fx.food_before) * 12, float(fx.food_after) * 12]
		else:
			change.text = "harvest %d%% → %d%%" % [int(round(before * 100.0)), int(round(after * 100.0))]
	change.add_theme_color_override("font_color", Color(0.62, 0.90, 0.70) if better else HUNGER)
	row.add_child(change)
	if fx.get("floods", false):
		row.add_child(UiIcons.view("warning", 16, UiTheme.WARN))
		row.tooltip_text = "The river would flood"
		row.mouse_filter = Control.MOUSE_FILTER_PASS
	return row


# --- Time stopped for something -------------------------------------------------------------

# The HUD has pinned the place and turned the view; here, what belongs to
# this interface: mana that came glows.
func on_interrupt(it: Dictionary, _pin: Array) -> void:
	if int(it.get("kind", -1)) == 3:
		var tw := _mana.create_tween()
		_mana.modulate = Color(1.6, 1.4, 2.0)
		tw.tween_property(_mana, "modulate", Color.WHITE, 1.2).set_trans(Tween.TRANS_EXPO).set_ease(Tween.EASE_OUT)
		_mana.tooltip_text = String(it.get("text", "")) + "\n\n" + _mana_tip(main.state.get("society", {}))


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
		var style := StyleBoxFlat.new()
		style.bg_color = Color(0.09, 0.04, 0.04, 0.95)
		style.border_color = Color(1.0, 0.30, 0.24)
		style.set_border_width_all(2)
		style.set_corner_radius_all(10)
		style.set_content_margin_all(12)
		_notice.add_theme_stylebox_override("panel", style)
	for ch in _notice.get_children():
		_notice.remove_child(ch)
		ch.queue_free()
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 10)
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	row.add_child(UiIcons.view("war", 30, Color(1.0, 0.30, 0.24)))
	var title := Label.new()
	title.text = "War"
	title.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE + 9)
	title.add_theme_color_override("font_color", Color(1.0, 0.55, 0.48))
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


func pin_route(at: Vector2, info: Dictionary) -> void:
	close_readings()
	# Sandbox and Chronicles: the route from both ends, with its cargo to follow.
	if info.has("pair_a") and _route.open(int(info["pair_a"]), int(info["pair_b"]), info.get("pair_points", PackedVector3Array())):
		_set_tip({})
		_open_readings(false)
		_trend_body.hide()
		_route.show()
		_reading_title.text = "Route"
		main.society_view.set_focus({"path": _route._points, "colour": Color(1.0, 0.86, 0.55, 0.95), "width_km": 2.4})
		_route_pinned = true
		return
	_set_tip(info)
	_place_tip(at)
	_route_pinned = true


func show_tip_at(at: Vector2) -> void:
	tip_frozen = true
	_set_tip(main.society_view.hover_info(at))
	_place_tip(at)


func _input(event: InputEvent) -> void:
	if _route_pinned and event.is_pressed() and not (_route.visible and _readings.visible):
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
	_age_notice()
	if _route.following:
		_route.step_follow()
	if tip_frozen or _route_pinned or _route.following:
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
	var view: Transform3D = cam.global_transform if cam != null else Transform3D()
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
