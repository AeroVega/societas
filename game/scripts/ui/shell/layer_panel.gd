# Whole-game UI: what the map shows. Before the age of life, each layer has a
# small map; after it, the 6 everyday views sit at the top with a direct
# Climate & weather toggle, and specialist planet/culture layers unfold cleanly
# under "More layers". Put away, it leaves only the active layer's key.
class_name LayerPanel
extends PanelContainer

const WIDTH := 344.0
# Everyday Part 2 society views (indices into Globe.SOCIETY_VIEWS): Peoples, Food, Settlements, Trade, Population.
const EVERYDAY_SOCIETY := [1, 4, 2, 3, 0]
const SPECIALIST_SOCIETY := [5, 6, 7, 8]
const TOGGLES := [["show_labels", "Names and signs", ""], ["show_routes", "Trade routes", ""],
	["show_clouds", "Clouds", "{toggle_clouds}: the ash, haze and steam stay"],
	["show_sun", "Sun", "{toggle_sun}: its light stays"], ["show_moon", "Moon", "{toggle_moon}: its tides stay"]]
# What each of the planet's layers shows.
const TIPS := [
	"The planet as it would look from orbit",
	"How warm it is",
	"A year's rainfall",
	"What this climate would grow",
	"Teal winds blow from the east, orange from the west",
	"Sea ice and snow",
	"The warmth or cold a current carries, and which way the water flows",
	"What will make life hard: choose which on the Hardships page",
	"Each plate in its own colour, its edges by kind; dark red dots are volcanoes, orange dots plumes, and warm ground shakes",
	"Where a skill spread and when, from the first places to the latest, with a line at each front",
]

var main: Node
var is_open := false
var legend: VBoxContainer        # the layer's key (hud.gd fills it)
var maps: MinimapPanel
var buttons := {}                # overlay -> Button
var toggles := {}                # setting -> CheckBox
var _title: Label
var _shut: Button
var _name: Label
var _scroll: ScrollContainer
var _list: VBoxContainer
var _planet: GridContainer
var _people: VBoxContainer       # everyday Part 2 views
var _more_btn: Button            # discloses specialist society + planet layers in Part 2
var _more_box: VBoxContainer
var _more_open := false
var _before: Array[Control] = [] # only before people
var _hint: Label
var _is_people := false


func setup(main_node: Node) -> void:
	main = main_node
	name = "MapLayers"
	custom_minimum_size.x = WIDTH
	mouse_filter = Control.MOUSE_FILTER_STOP
	GildedOrnament.decorate(self, "panel")
	var column := VBoxContainer.new()
	column.add_theme_constant_override("separation", 8)
	add_child(column)
	var head := HBoxContainer.new()
	column.add_child(head)
	_title = ShellTheme.label("", ShellTheme.SECTION, ShellTheme.GOLD_TITLE, ShellTheme.heading_font())
	_title.autowrap_mode = TextServer.AUTOWRAP_OFF
	head.add_child(_title)
	_shut = UiIcons.button("close", "", _on_shut, "", 14.0)
	_shut.theme_type_variation = "QuietButton"
	_shut.accessibility_name = "Close"
	head.add_child(_shut)
	_name = ShellTheme.label("", ShellTheme.BODY, ShellTheme.ACCENT, ShellTheme.medium())
	column.add_child(_name)
	legend = VBoxContainer.new()
	legend.add_theme_constant_override("separation", 4)
	column.add_child(legend)
	_scroll = ScrollContainer.new()
	_scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	_scroll.follow_focus = true
	column.add_child(_scroll)
	_list = VBoxContainer.new()
	_list.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	_list.add_theme_constant_override("separation", 8)
	_scroll.add_child(_list)

	# Part 2 everyday views: True colour + the 5 daily society lenses + Climate & weather.
	_people = VBoxContainer.new()
	_people.add_theme_constant_override("separation", 6)
	_list.add_child(_people)
	_people.add_child(ShellPage.small("Everyday views"))
	var everyday := _grid(_people)
	_layer_button(everyday, 0, Globe.OVERLAYS[0], "%s ({map_view_1})" % TIPS[0])
	for i in EVERYDAY_SOCIETY:
		_layer_button(everyday, Globe.SOCIETY + i, Globe.SOCIETY_VIEWS[i], "%s ({society_view_%d})" % [SocietyLegend.TIPS[i], i + 1], SocietyLegend.ICONS[i])
	var weather_btn := UiIcons.button("weather", "", func(): main.weather_preview.toggle(), "Climate & weather", 16.0)
	weather_btn.theme_type_variation = "RowButton"
	weather_btn.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	ShellTheme.set_font_size(weather_btn, ShellTheme.SMALL)
	Controls.tip(weather_btn, "Live storms, winds, seasonal temperature and rainfall ({toggle_weather_preview})")
	_people.add_child(weather_btn)

	# Part 2 collapsible specialist layers (4 extra society views + 9 planet overlays).
	_more_btn = ShellTheme.button("Show more layers (13)", func():
		_more_open = not _more_open
		_sync_more(), "QuietButton")
	_more_btn.alignment = HORIZONTAL_ALIGNMENT_LEFT
	_more_btn.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	_people.add_child(_more_btn)
	_more_box = VBoxContainer.new()
	_more_box.add_theme_constant_override("separation", 6)
	_more_box.visible = false
	_people.add_child(_more_box)
	_more_box.add_child(ShellPage.small("Culture & conflict"))
	var spec := _grid(_more_box)
	for i in SPECIALIST_SOCIETY:
		_layer_button(spec, Globe.SOCIETY + i, Globe.SOCIETY_VIEWS[i], "%s ({society_view_%d})" % [SocietyLegend.TIPS[i], i + 1], SocietyLegend.ICONS[i])
	_more_box.add_child(ShellPage.small("Planet overlays"))

	# Part 1 minimaps.
	maps = MinimapPanel.new()
	_list.add_child(maps)
	maps.setup(main, self)
	_before.append(maps)
	_planet = _grid(_list)
	for i in range(1, Globe.OVERLAYS.size()):
		_layer_button(_planet, i, Globe.OVERLAYS[i], "%s ({map_view_%d})" % [TIPS[i], i + 1])

	_list.add_child(ShellPage.small("Also on the map"))
	var also := _grid(_list)
	for t in TOGGLES:
		var key: String = t[0]
		var b := CheckBox.new()
		b.text = t[1]
		b.focus_mode = Control.FOCUS_ALL
		ShellTheme.let_go(b)
		if t[2] != "":
			Controls.tip(b, t[2])
		b.set_pressed_no_signal(Game.settings[key])
		b.toggled.connect(func(_on): main.toggle_view(key))
		also.add_child(b)
		toggles[key] = b
	var hide_all := ShellTheme.button("", main.toggle_interface, "QuietButton")
	Controls.caption(hide_all, "Hide the whole interface ({toggle_interface})")
	hide_all.size_flags_horizontal = Control.SIZE_SHRINK_BEGIN
	_list.add_child(hide_all)
	_hint = ShellPage.small("")
	_list.add_child(_hint)
	set_part(false)
	on_overlay(0)


static func _grid(parent: Control) -> GridContainer:
	var g := GridContainer.new()
	g.columns = 2
	g.add_theme_constant_override("h_separation", 6)
	g.add_theme_constant_override("v_separation", 4)
	parent.add_child(g)
	return g


func _layer_button(parent: Control, overlay: int, words: String, tip: String, icon := "") -> void:
	var b: Button
	if icon != "":
		b = UiIcons.button(icon, "", func(): main.set_overlay(overlay), words, 17.0)
		b.accessibility_name = words
		(b.get_child(0) as BoxContainer).alignment = BoxContainer.ALIGNMENT_BEGIN
	else:
		b = ShellTheme.button(words, func(): main.set_overlay(overlay))
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
	b.toggle_mode = true
	b.theme_type_variation = "RowButton"
	b.focus_mode = Control.FOCUS_ALL
	ShellTheme.let_go(b)
	b.custom_minimum_size = Vector2(152, 34)
	b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	ShellTheme.set_font_size(b, ShellTheme.SMALL)
	Controls.tip(b, tip)
	parent.add_child(b)
	buttons[overlay] = b


func _sync_more() -> void:
	_more_box.visible = _is_people and _more_open
	_more_btn.text = "Hide more layers" if _more_open else "Show more layers (13)"
	if _is_people:
		_planet.visible = _more_open
	reset_size()


# Before the age of life the layers with a picture are picked by it.
func set_part(people: bool) -> void:
	_is_people = people
	_people.visible = people
	for c in _before:
		c.visible = not people
	if people:
		if _planet.get_parent() != _more_box:
			_planet.reparent(_more_box, false)
		for i in range(1, Globe.OVERLAYS.size()):
			buttons[i].visible = true
		_sync_more()
	else:
		if _planet.get_parent() != _list:
			_planet.reparent(_list, false)
			_list.move_child(_planet, _list.get_children().find(maps) + 1)
		_planet.visible = true
		for i in range(1, Globe.OVERLAYS.size()):
			buttons[i].visible = (i >= Globe.HARDSHIPS and i != Globe.KNOWLEDGE)
	for key in ["show_labels", "show_routes"]:
		toggles[key].visible = people
	if _hint != null:
		Controls.caption(_hint, "Keys: {map_view_next} next layer · {map_view_1} true colour · {toggle_minimaps} layers" if people \
			else "Keys: {map_view_next} next layer · {map_view_1} true colour · {toggle_minimaps} layers")
	_sync()


func toggle() -> void:
	is_open = not is_open
	Game.set_setting("minimaps_shown", is_open)
	_sync()


func _on_shut() -> void:
	if is_open:
		toggle()
	else:
		main.set_overlay(0)


func on_overlay(index: int) -> void:
	for i in buttons:
		buttons[i].set_pressed_no_signal(i == index)
	# If the player switched via hotkey to a specialist layer, expand "More layers" so active state is visible.
	if _is_people and index != 0 and not (index >= Globe.SOCIETY and (index - Globe.SOCIETY) in EVERYDAY_SOCIETY):
		_more_open = true
		_sync_more()
	_name.text = Globe.overlay_name(index)
	_sync()


func refresh() -> void:
	for key in toggles:
		toggles[key].set_pressed_no_signal(Game.settings[key])


func _sync() -> void:
	var layer: int = main.globe.overlay if main.globe else 0
	visible = is_open or layer != 0
	_scroll.visible = is_open
	_title.text = "Map layers" if is_open else _name.text
	_name.visible = is_open and layer != 0
	Controls.tip(_shut, "Put the list away" if is_open else "Back to true colour ({map_view_1})")
	maps.shown = is_open
	reset_size()


# As tall as it needs, and no taller than the room it is given.
func fit(room: float) -> void:
	if not visible:
		return
	var want_w := roundf(WIDTH * clampf(ShellTheme.text_scale, 1.0, 1.18))
	if not is_equal_approx(custom_minimum_size.x, want_w):
		custom_minimum_size.x = want_w
	if is_open:
		var rest := get_combined_minimum_size().y - _scroll.get_combined_minimum_size().y
		var h := clampf(_list.get_combined_minimum_size().y, 0.0, maxf(120.0, room - rest))
		if not is_equal_approx(h, _scroll.custom_minimum_size.y):
			_scroll.custom_minimum_size.y = h
	if size.y > get_combined_minimum_size().y + 0.5:
		reset_size()
