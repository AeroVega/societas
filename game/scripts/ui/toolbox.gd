# The worldbuilding toolbox (Reimagine Part One): the pages of the workspace
# that shape the land, the water, the climate, the rock, the riches and the
# events of a planet, and the story of what was made of it. The tools
# themselves are the hand's (scripts/world_hand.gd); this lays them out, shows
# the settings of the one in the hand and says how the world answered.
class_name Toolbox
extends Node

# The number on a page's tab is its place here: the whole planet first (hud.gd), then the hand's pages.
const PAGE_IDS := ["planet", "land", "water", "climate", "geology", "riches", "events", "hardships", "history"]
const SEE := [["Warmth", 1], ["Rain", 2], ["What grows", 3], ["Winds", 4], ["Ice", 5], ["Currents", 6]]
const MAX_STORY := 14
const BY_THE_CLOCK := ["fade", "volcano_years"]   # settings that count years: no year passes within an age

var main: Node
var hud: Control
var hand: WorldHand
var marks: HandMarks
var buttons := {}          # tool -> Button
var _cards := {}           # page -> VBoxContainer: the settings of the tool in the hand
var _card_for := {}        # page -> what its card shows now
var _sliders := {}         # setting -> [HSlider, Label]
var _notes := {}           # name -> Label
var _undo: Button
var _redo: Button
var _behind: Label
var _behind_ms := 0
var _renew: Array[Control] = []
var _water_by: HSlider
var _preview: Button      # the water preview's switch
var _water_words: Label
var _air := {}             # gas -> [HSlider, Label, index]
var _influences: VBoxContainer
var _influence_key := ""
var _stories: Array[VBoxContainer] = []
var _story_serial := -1
var _story_ui_dirty := true
var _story_ui_sig := ""
var _aged: Array = []      # [[controls, tools of the ages, Label]]: what a chapter of the age of life may lock, and where it says why
var _age_key := []


func setup(main_node: Node, owner_hud: Control) -> void:
	main = main_node
	hud = owner_hud
	hand = main.hand
	marks = HandMarks.new()
	hud.add_child(marks)
	marks.setup(main, hand)
	main.water_preview = WaterPreview.new()
	hud.add_child(main.water_preview)
	main.water_preview.setup(main, hand)
	main.weather_preview = WeatherPreview.new()
	hud.add_child(main.weather_preview)
	main.weather_preview.setup(main)
	hand.changed.connect(_on_hand)
	Game.controls_changed.connect(_forget_cards)


func _exit_tree() -> void:
	if Game.controls_changed.is_connected(_forget_cards):
		Game.controls_changed.disconnect(_forget_cards)


# The page of the workspace that is open ("" when none of these is).
func open_page() -> String:
	if hud.shell == null or hud.shell.showing() != "build":
		return ""
	return PAGE_IDS[clampi(int(hud.shell.about().get("section", 0)), 0, PAGE_IDS.size() - 1)]


func show_page(id: String) -> void:
	hud._show_section(PAGE_IDS.find(id))


# --- The pages -----------------------------------------------------------------------------

# Above every page: what is still catching up with the last change.
func build_head(box: VBoxContainer) -> void:
	_behind = ShellTheme.label("Rivers and lakes are catching up with the land…", ShellTheme.SMALL, ShellTheme.ACCENT)
	_behind.modulate.a = 0.0   # it keeps its place, so nothing below it jumps
	box.add_child(_behind)


func build_land(box: VBoxContainer) -> void:
	_tools(box, ["raise", "lower", "smooth", "roughen", "flatten", "move"], "By hand")
	_tools(box, ["valley", "ridge", "plateau", "weather"], "Whole landforms")
	_card(box, "land")
	by_age(box, [_act(_row(box), "Erode all land", func(): main.geological_pulse(main.ERODE),
		"One age of rivers and ice over the whole planet. What they wear away settles on plains, in lakes and at the coast.")], ["passing"])
	_notes["relief"] = _note(box, "")


# The climate and weather preview's switch, where a page shapes what it shows.
func weather_button(box: VBoxContainer) -> void:
	var b := _act(_row(box), "Climate and weather", func(): main.weather_preview.toggle(), "")
	b.focus_mode = Control.FOCUS_NONE
	Controls.tip(b, "What the weather is normally like, what it is doing now, and what your changes did to it.\nKey: {toggle_weather_preview}")


func build_water(box: VBoxContainer) -> void:
	_tools(box, ["river", "basin", "strait", "bridge", "delta"], "Where water goes")
	_preview = _act(_row(box), "Water preview", func(): main.water_preview.toggle(), "")
	_preview.toggle_mode = true
	Controls.tip(_preview, "Show where the water drains. With it on, a path or an area is forecast before it is made.\nKey: {toggle_water_preview}")
	weather_button(box)
	_card(box, "water")
	_notes["rivers"] = _note(box, "")
	_heading(box, "How much there is")
	_water_words = _slider_row(box, "Sea level")
	_water_by = HSlider.new()
	_water_by.min_value = -500.0
	_water_by.max_value = 500.0
	_water_by.step = 10.0
	_water_by.value = 100.0
	_water_by.focus_mode = Control.FOCUS_NONE
	_water_by.custom_minimum_size.y = 20
	box.add_child(_water_by)
	var add := _act(_row(box), "", func(): hand.add_water(_water_by.value),
		"Digging moves no water. This changes how much the whole planet has, and every coast with it.")
	var words := func(_v = 0.0):
		var v := _water_by.value
		_water_words.text = "%s%.0f m" % ["+" if v > 0.0 else ("−" if v < 0.0 else ""), absf(v)]
		add.text = "Add this water" if v >= 0.0 else "Take this water away"
		add.disabled = absf(v) < 1.0
		add.tooltip_text = "Move the Sea level slider away from 0 m first." if add.disabled else "Digging moves no water. This changes how much the whole planet has, and every coast with it."
	_water_by.value_changed.connect(words)
	words.call()
	by_age(box, [_water_by, add], ["water"])
	_notes["water"] = _note(box, "")


func build_climate(box: VBoxContainer) -> void:
	_renew_offer(box)
	_tools(box, ["warmer", "cooler", "wetter", "drier", "lift"], "Push a region for a time")
	_tools(box, ["paler", "darker", "natural"], "Colour its ground")
	_card(box, "climate")
	weather_button(box)
	_influences = VBoxContainer.new()
	_influences.add_theme_constant_override("separation", 2)
	box.add_child(_influences)
	_heading(box, "The air")
	_gas(box, "carbon_dioxide", "Carbon dioxide", 0.0001, 0.05,
		"The planet's own thermostat: more traps heat. Rock binds it again over millions of years.")
	_gas(box, "nitrogen", "Nitrogen", 0.3, 3.0, "Thicker air holds heat better and carries it farther toward the poles.")
	by_age(box, [_air["carbon_dioxide"][0], _air["nitrogen"][0]], ["air"])
	_notes["climate"] = _note(box, "")
	_heading(box, "See")
	var grid := GridContainer.new()
	grid.columns = 3
	box.add_child(grid)
	for s in SEE:
		var overlay: int = s[1]
		var b := _act(grid, s[0], func(): main.set_overlay(overlay if main.globe.overlay != overlay else 0), "")
		b.toggle_mode = true
		b.set_meta("overlay", overlay)
		Controls.tip(b, "Show it on the globe ({map_view_%d})" % (overlay + 1))
		buttons["see_%d" % overlay] = b


func build_geology(box: VBoxContainer) -> void:
	_renew_offer(box)
	_tools(box, ["volcano", "plume", "age"], "Volcanoes")
	_tools(box, ["push", "split", "weld", "range", "rift"], "Plates")
	_card(box, "geology")
	by_age(box, [_act(_row(box), "Drift the plates", func(): main.geological_pulse(main.DRIFT),
		"Carry plates and land through 5 million years of motion at once. The clock stays where it is.")], ["passing"])
	_notes["plates"] = _note(box, "")
	_notes["volcanoes"] = _note(box, "")


func build_riches(box: VBoxContainer) -> void:
	_tools(box, ["deposit", "salt", "soil", "wild", "clear"], "What the land will hold")
	_card(box, "riches")
	_notes["riches"] = _note(box, "")


func build_events(box: VBoxContainer) -> void:
	_tools(box, ["impact", "moon"], "From the sky")
	_card(box, "events")
	_notes["moon"] = _note(box, "")
	_heading(box, "What happened last")
	_stories.append(_story_box(box, 3))
	_act(_row(box), "All of its history", func(): show_page("history"), "")


func build_history(box: VBoxContainer) -> void:
	_stories.append(_story_box(box, MAX_STORY))


# The two buttons at the foot of every page: what the next undo takes back, by name.
func foot() -> Array[Control]:
	_undo = ShellTheme.button("", func(): main.undo())
	_redo = ShellTheme.button("", func(): main.redo())
	for b in [_undo, _redo]:
		b.clip_text = true
		b.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
		b.focus_mode = Control.FOCUS_NONE
	_sync_undo()
	return [_undo, _redo]


# --- Parts -----------------------------------------------------------------------------------

func _heading(box: Control, text: String) -> void:
	box.add_child(ShellTheme.label(text, ShellTheme.BODY, ShellTheme.TEXT, ShellTheme.bold()))


func _note(box: Control, text: String) -> Label:
	var l := ShellTheme.label(text, ShellTheme.SMALL, ShellTheme.MUTED)
	box.add_child(l)
	return l


func _row(box: Control) -> HBoxContainer:
	var row := HBoxContainer.new()
	box.add_child(row)
	return row


func _act(box: Control, text: String, callback: Callable, tip: String) -> Button:
	var b := ShellTheme.button(text, callback)
	b.focus_mode = Control.FOCUS_NONE
	b.tooltip_text = tip
	b.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	b.add_theme_font_size_override("font_size", ShellTheme.SMALL)
	box.add_child(b)
	return b


# The tools of a kind, three to a row, each with the key that picks it.
func _tools(box: Control, ids: Array, heading: String) -> void:
	_heading(box, heading)
	var grid := GridContainer.new()
	grid.columns = 3
	grid.add_theme_constant_override("h_separation", 6)
	grid.add_theme_constant_override("v_separation", 6)
	box.add_child(grid)
	for id: String in ids:
		var b := _act(grid, WorldHand.title(id), func(): hand.toggle(id), "")
		b.toggle_mode = true
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.custom_minimum_size = Vector2(124, 34)
		var slot: int = (WorldHand.PAGES[WorldHand.page_of(id)] as Array).find(id) + 1
		Controls.tip(b, "%s\nKey: {tool_%d}, while this page is open" % [WorldHand.TOOLS[id][3], slot])
		var key := ShellTheme.label("", ShellTheme.SMALL - 2, Color(ShellTheme.MUTED, 0.75), null, false)
		Controls.caption(key, "{tool_%d}" % slot)
		b.add_child(key)
		key.set_anchors_and_offsets_preset(Control.PRESET_CENTER_RIGHT, Control.PRESET_MODE_MINSIZE, 8)
		key.grow_horizontal = Control.GROW_DIRECTION_BEGIN
		b.set_meta("tip", b.tooltip_text)
		buttons[id] = b
	var of_ages := []
	for id: String in ids:
		if not WorldHand.AGE_TOOLS[id] in of_ages:
			of_ages.append(WorldHand.AGE_TOOLS[id])
	by_age(box, [], of_ages)


# What a chapter of the age of life may take out of the player's hands (sim/ages.h tool_rule): the
# controls that then rest, and under them a line that says why. The tools' own buttons follow
# WorldHand.why_not.
func by_age(box: Control, controls: Array, tools: Array) -> void:
	var why := ShellTheme.label("", ShellTheme.SMALL, ShellTheme.MUTED)
	why.visible = false
	box.add_child(why)
	_aged.append([controls, tools, why])


func _sync_age(state: Dictionary) -> void:
	var rules: Dictionary = state.get("journey", {}).get("tools", {})
	var key := [state.get("journey", {}).get("stage", -1), state.get("fate", {}).get("has_moon", false)]
	if key == _age_key:
		return
	_age_key = key
	for id in buttons:
		if WorldHand.TOOLS.has(id):
			var no := hand.why_not(id)
			(buttons[id] as Button).disabled = no != ""
			(buttons[id] as Button).tooltip_text = no if no != "" else String(buttons[id].get_meta("tip"))
	for part in _aged:
		var words: PackedStringArray = []
		for t in part[1]:
			if rules.has(t) and not rules[t]["allowed"]:
				words.append(rules[t]["text"])
		(part[2] as Label).text = " ".join(words)
		(part[2] as Label).visible = not words.is_empty()
		for c in part[0]:
			if c is Slider:
				(c as Slider).editable = words.is_empty()
			else:
				(c as BaseButton).disabled = not words.is_empty()
	_forget_cards()


func _card(box: Control, page: String) -> void:
	var ground := PanelContainer.new()
	ground.add_theme_stylebox_override("panel", UiTheme._box(ShellTheme.WELL, UiTheme.LINE_FAINT, 5, 10))
	box.add_child(ground)
	var inside := VBoxContainer.new()
	inside.add_theme_constant_override("separation", 5)
	ground.add_child(inside)
	_cards[page] = inside
	_card_for[page] = "?"
	_fill_card(page)


# The settings of the tool in the hand, or a word on how to begin.
func _fill_card(page: String) -> void:
	var id: String = hand.tool if WorldHand.page_of(hand.tool) == page else ""
	if _card_for.get(page, "?") == id:
		return
	_card_for[page] = id
	var box: VBoxContainer = _cards[page]
	for k in _sliders.keys():
		if box.is_ancestor_of(_sliders[k][0]):
			_sliders.erase(k)
	ShellTheme.empty(box)
	if id == "":
		box.add_child(ShellTheme.label("Choose a tool, then use it on the globe.", ShellTheme.SMALL, ShellTheme.MUTED))
		return
	if id not in WorldHand.PAIRS:
		box.add_child(ShellTheme.label(WorldHand.TOOLS[id][3], ShellTheme.SMALL, ShellTheme.SPOKEN))
	if id == "salt":
		var readout := preload("res://scripts/ui/cause_readout.gd")
		box.add_child(readout.chain([
			["Target", "Land", ShellTheme.TEXT],
			["Change", "Salt source", ShellTheme.GOLD_SOFT],
			["Later", "People may work it", ShellTheme.MUTED],
		]))
	var rule := hand.age_rule(id)
	if String(rule.get("text", "")) != "":
		box.add_child(ShellTheme.label(rule["text"], ShellTheme.SMALL, ShellTheme.ACCENT))
	if id == "impact":
		var row := HFlowContainer.new()
		row.add_theme_constant_override("h_separation", 6)
		row.add_theme_constant_override("v_separation", 4)
		box.add_child(row)
		for i in WorldHand.BODIES.size():
			var b := _act(row, WorldHand.BODIES[i][0], func(): hand.take_body(i), "")
			b.size_flags_horizontal = Control.SIZE_FILL
	box.add_child(ShellTheme.label(WorldHand.GESTURE_WORDS[WorldHand.gesture(id)] if id != "move" else "Drag the land", ShellTheme.SMALL, ShellTheme.TEXT))
	var sizes: Array = WorldHand.options_of(id)
	if not sizes.is_empty() and WorldHand.DETAIL.has(sizes[0]):
		_detail(box, sizes[0])
	for option in WorldHand.options_of(id):
		if main.in_ages() and option in BY_THE_CLOCK:
			continue   # the chapter says how long it lasts
		if WorldHand.OPTIONS[option].size() == 2:
			_pick(box, option)
		else:
			_setting(box, option)
	if id == "flatten":
		var from_press := CheckBox.new()
		from_press.text = "To the height where I press"
		from_press.focus_mode = Control.FOCUS_NONE
		from_press.set_pressed_no_signal(hand.sample_level)
		from_press.toggled.connect(func(on):
			hand.sample_level = on
			hand.changed.emit())
		box.add_child(from_press)
		_sliders["sample"] = [from_press, null]
	var keys: PackedStringArray = []
	var parts: Array = WorldHand.TOOLS[id][2]
	if not parts.is_empty():
		keys.append("Shift-scroll or {tool_less} {tool_more}: " + String(WorldHand.OPTIONS[parts[0]][0]).to_lower())
	if parts.size() > 1 and parts[1] != "":
		keys.append("Ctrl-scroll: " + String(WorldHand.OPTIONS[parts[1]][0]).to_lower())
	if hand.flip_text() != "":
		var way := ShellTheme.label("", ShellTheme.SMALL, ShellTheme.ACCENT)
		box.add_child(way)
		_sliders["flip"] = [way, null]
		_sync_flip()
	if not keys.is_empty() or id != "":
		if not main.in_ages():
			keys.append("{undo}: undo")
		keys.append("{cancel}: put down")
		box.add_child(ShellTheme.label(Controls.text(" · ".join(keys)), ShellTheme.SMALL, ShellTheme.MUTED))


func _forget_cards() -> void:
	for page in _cards:
		_card_for[page] = "?"
		_fill_card(page)


# One click from shaping a continent to shaping one lake or valley; the slider below still sets any size.
func _detail(box: Control, option: String) -> void:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 6)
	box.add_child(row)
	row.add_child(ShellTheme.label("Detail", ShellTheme.SMALL + 1))
	for i in WorldHand.DETAIL_NAMES.size():
		var v: float = WorldHand.DETAIL[option][i]
		var b := _act(row, WorldHand.DETAIL_NAMES[i], func(): hand.set_value(option, v), "")
		b.toggle_mode = true
		b.set_pressed_no_signal(is_equal_approx(hand.values[option], v))
		_sliders["detail%d" % i] = [b, v, option]


func _slider_row(box: Control, title: String) -> Label:
	var row := HBoxContainer.new()
	row.add_child(ShellTheme.label(title, ShellTheme.SMALL + 1))
	var value := ShellTheme.label("", ShellTheme.SMALL + 1, UiTheme.VALUE, ShellTheme.medium(), false)
	row.add_child(value)
	box.add_child(row)
	return value


func _setting(box: Control, option: String) -> void:
	var o: Array = WorldHand.OPTIONS[option]
	var value := _slider_row(box, o[0])
	var s := HSlider.new()
	s.min_value = 0.0
	s.max_value = 1.0
	s.step = 0.002
	s.focus_mode = Control.FOCUS_NONE
	s.custom_minimum_size.y = 18
	box.add_child(s)
	_sliders[option] = [s, value]
	_sync_setting(option)
	s.value_changed.connect(func(t: float):
		hand.set_value(option, o[1] * pow(hand.maximum(option) / o[1], t) if o[3] else lerpf(o[1], o[2], t)))


func _sync_setting(option: String) -> void:
	var o: Array = WorldHand.OPTIONS[option]
	var v := hand.setting(option)
	(_sliders[option][0] as HSlider).set_value_no_signal(log(v / o[1]) / log(hand.maximum(option) / o[1]) if o[3] else inverse_lerp(o[1], o[2], v))
	(_sliders[option][1] as Label).text = WorldHand.say(o[5], v)


func _pick(box: Control, option: String) -> void:
	var names: Array = hand.names_of(option)
	if names.size() > 5:
		var row := HBoxContainer.new()
		box.add_child(row)
		row.add_child(ShellTheme.label(WorldHand.OPTIONS[option][0], ShellTheme.SMALL + 1))
		var list := OptionButton.new()
		list.focus_mode = Control.FOCUS_NONE
		for n in names:
			list.add_item(n)
		list.select(int(hand.values[option]))
		list.item_selected.connect(func(i): hand.set_value(option, i))
		row.add_child(list)
		_sliders[option] = [list, null]
		return
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 4)
	box.add_child(row)
	for i in names.size():
		var b := _act(row, names[i], func(): hand.set_value(option, i), "")
		b.toggle_mode = true
		b.set_pressed_no_signal(int(hand.values[option]) == i)
	_sliders[option] = [row, null]


func _gas(box: Control, gas: String, title: String, lo: float, hi: float, tip: String) -> void:
	var value := _slider_row(box, title)
	var s := HSlider.new()
	s.min_value = 0.0
	s.max_value = 1.0
	s.step = 0.002
	s.focus_mode = Control.FOCUS_NONE
	s.custom_minimum_size.y = 18
	s.tooltip_text = tip
	box.add_child(s)
	var index: int = (SimCore.shaping_rules()["gases"] as Array).find(gas)
	_air[gas] = [s, value, index, lo, hi, 0]
	var bar := func(t: float) -> float: return lo * pow(hi / lo, t)
	s.set_meta("held", false)
	s.drag_started.connect(func(): s.set_meta("held", true))
	s.drag_ended.connect(func(moved: bool):
		s.set_meta("held", false)
		if moved:
			_air[gas][5] = Time.get_ticks_msec()
			hand.set_gas(index, bar.call(s.value)))
	s.value_changed.connect(func(t: float):
		value.text = _gas_text(gas, bar.call(t))
		if not s.get_meta("held"):   # a click on the bar
			_air[gas][5] = Time.get_ticks_msec()
			hand.set_gas(index, bar.call(t)))


func _gas_text(gas: String, bar: float) -> String:
	if gas != "carbon_dioxide":
		return "%.2f bar" % bar
	var total: float = maxf(main.state.get("atmosphere", {}).get("total_bar", 1.0), 1e-6)
	return "%s parts per million" % Part2Hud.num(1e6 * bar / total)


# A world saved before these winds, seas and volcanoes keeps its own until the player takes the new ones.
func _renew_offer(box: Control) -> void:
	var offer := VBoxContainer.new()
	box.add_child(offer)
	_note(offer, "This planet was saved with older winds, seas and volcanoes. It keeps them unless you choose the new ones.")
	_act(offer, "Take up the new winds and seas", func(): main.sim.shape("renew", {}), "Its climate will shift. Undo brings the old ones back.")
	offer.visible = false
	_renew.append(offer)


# --- Keeping up ----------------------------------------------------------------------------------

func _on_hand() -> void:
	for id in buttons:
		if WorldHand.TOOLS.has(id):
			(buttons[id] as Button).set_pressed_no_signal(hand.tool == id)
	var page := WorldHand.page_of(hand.tool)
	if page != "" and open_page() != "" and open_page() != page:
		show_page(page)
	for p in _cards:
		_fill_card(p)
	for option in _sliders:
		var part: Array = _sliders[option]
		if option == "flip":
			_sync_flip()
		elif option == "sample":
			(part[0] as CheckBox).set_pressed_no_signal(hand.sample_level)
		elif String(option).begins_with("detail"):
			(part[0] as Button).set_pressed_no_signal(is_equal_approx(hand.values[part[2]], part[1]))
		elif part[0] is HSlider:
			_sync_setting(option)
		elif part[0] is OptionButton:
			(part[0] as OptionButton).select(int(hand.values[option]))
		else:
			for i in (part[0] as Control).get_child_count():
				((part[0] as Control).get_child(i) as Button).set_pressed_no_signal(int(hand.values[option]) == i)


func _sync_flip() -> void:
	(_sliders["flip"][0] as Label).text = Controls.text(hand.flip_text() + " · {tool_flip} swaps")


func on_overlay(index: int) -> void:
	for s in SEE:
		var b: Button = buttons.get("see_%d" % s[1])
		if b:
			b.set_pressed_no_signal(index == s[1])


func _sync_undo() -> void:
	if _undo == null or not is_instance_valid(_undo):
		return
	var sh: Dictionary = main.state.get("shaping", {})
	for pair in [[_undo, "Undo", "undo", "undo_count"], [_redo, "Redo", "redo", "redo_count"]]:
		var b: Button = pair[0]
		var step: Dictionary = sh.get(pair[2], {})
		var what := String(step.get("text", ""))
		b.disabled = int(main.state.get(pair[3], 0)) == 0 and what == ""
		b.text = pair[1] if what == "" else "%s %s" % [pair[1], what]
		var tip := "%s%s ({%s})" % [pair[1], (" " + what) if what != "" else "", pair[2]]
		if step.get("rewinds", false):
			tip += "\nThe whole world goes back to %s old, just as it was." % Game.format_age(float(step.get("years", 0.0)))
		b.tooltip_text = Controls.text(tip)


# The page just opened, read from the state already known.
func fill() -> void:
	if main.state.get("has_planet", false):
		sync(main.state)


func sync(state: Dictionary) -> void:
	if state.get("locked", false):
		return
	var sh: Dictionary = state.get("shaping", {})
	_sync_undo()
	# Only a wait long enough to notice is worth a word, and only after a change of the
	# player's: while time runs the water always trails the weather a little.
	var now := Time.get_ticks_msec()
	if not sh.get("water_behind", false):
		_behind_ms = now
	_behind.modulate.a = 1.0 if now - _behind_ms > 300 and now - int(main.last_edit_ms) < 15000 else 0.0
	for o in _renew:
		o.visible = sh.get("nature_outdated", false) and not main.in_ages()
	_sync_age(state)
	if int(sh.get("craft_serial", -1)) != _story_serial:
		_story_serial = int(sh.get("craft_serial", -1))
		main.craft = main.sim.get_craft()
		_story_ui_dirty = true
	var page_now := open_page()
	if _story_ui_dirty and page_now in ["events", "history"]:
		_story_ui_dirty = false
		_fill_stories()
	match page_now:
		"land":
			var relief: Dictionary = state.get("relief", {})
			_notes["relief"].text = "Gravity's limits here: peaks %.1f km, basins %.1f km" % [
				relief.get("max_height_m", 9000.0) / 1000.0, relief.get("max_depth_m", 11000.0) / 1000.0]
		"water":
			_preview.set_pressed_no_signal(main.water_preview.on)
			_notes["rivers"].text = "%s lakes stand in the rain that falls now. With no tool in hand, click land to see where its water goes." % Part2Hud.num(sh.get("lakes", 0)) if sh.get("water_ready", false) else "Tracing the rivers…"
			_notes["water"].text = hud._water_text(state)
			if main.in_ages():
				_notes["water"].text += " The first change you make in a chapter lets the climate settle, and the lakes and the sea with it. Undo gives back the land, not the readings from before."
		"climate":
			_sync_climate(state, sh)
		"geology":
			var active := int(sh.get("volcanoes_active", 0))
			var all := int(sh.get("volcanoes", 0))
			var words := "No volcano has built a mountain yet." if all == 0 else "%d volcanoes with mountains of their own, %d still growing." % [all, active]
			if state.get("fate", {}).get("volcanic_years_left", 0.0) > 0.0:
				words += " A volcanic age has %s to go." % Game.format_age(state["fate"]["volcanic_years_left"])
			_notes["volcanoes"].text = words
		"riches":
			var n := int(sh.get("endowments", 0))
			_notes["riches"].text = ("Nothing placed by hand yet. " if n == 0 else "%d placed by hand, ringed on the globe. " % n) + \
				"The rock has its own riches too. Forests, herds and goods come later, with life."


func _sync_climate(state: Dictionary, sh: Dictionary) -> void:
	var partial: Dictionary = state["atmosphere"]["partial_bar"]
	for gas in _air:
		var a: Array = _air[gas]
		var s: HSlider = a[0]
		# The slider waits for the order just given to come back in a snapshot.
		if s.get_meta("held") or Time.get_ticks_msec() - int(a[5]) < 600:
			continue
		var bar: float = maxf(partial.get(gas, 0.0), 1e-9)
		s.set_value_no_signal(clampf(log(bar / a[3]) / log(a[4] / a[3]), 0.0, 1.0))
		(a[1] as Label).text = _gas_text(gas, bar)
	var cl: Dictionary = state["climate"]
	var words := "%.1f °C over a year · %.0f%% sea, %.0f%% of it free of ice · greenhouse %+.1f W/m² against Earth's" % [
		cl.get("annual_mean_temperature_c", 0.0), cl["ocean_share"] * 100.0, cl["liquid_ocean_share"] * 100.0, state["atmosphere"]["greenhouse_wm2"]]
	var dust: float = sh.get("dust_wm2", 0.0)
	if dust < -0.5:
		words += "\nDust and ash take %.0f W/m² of sunlight; they settle within years." % absf(dust)
	if state.get("paused", false) and not main.in_ages():
		words += "\nTime is stopped: the climate answers as it runs."
	_notes["climate"].text = words
	var list: Array = sh.get("influences", [])
	var key := str(list.map(func(e): return [e["id"], roundi(e["share"] * 100.0)]))
	if key == _influence_key:
		return
	_influence_key = key
	ShellTheme.empty(_influences)
	for e in list.slice(-3):
		var at: Vector3 = e["direction"]
		var b := ShellTheme.button("%s at %s · %.0f%% left" % [["Warmer", "Cooler", "Wetter", "Drier"][int(e["kind"])], place(at), e["share"] * 100.0],
			func(): main.show_place(at, main.rig.target_distance), "QuietButton")
		b.alignment = HORIZONTAL_ALIGNMENT_LEFT
		b.focus_mode = Control.FOCUS_NONE
		b.add_theme_font_size_override("font_size", ShellTheme.SMALL)
		_influences.add_child(b)


static func place(at: Vector3) -> String:
	var lat := rad_to_deg(asin(clampf(at.y, -1.0, 1.0)))
	var lon := rad_to_deg(atan2(-at.z, at.x))
	return "%.0f°%s %.0f°%s" % [absf(lat), "N" if lat >= 0.0 else "S", absf(lon), "E" if lon >= 0.0 else "W"]


# --- The planet's story ----------------------------------------------------------------------------

func _story_box(box: Control, most: int) -> VBoxContainer:
	var v := VBoxContainer.new()
	v.add_theme_constant_override("separation", 6)
	v.set_meta("most", most)
	box.add_child(v)
	return v


func _fill_stories() -> void:
	var story: Array = main.craft.get("story", [])
	var sig := "%d" % story.size()
	if not story.is_empty():
		var tail: Dictionary = story[story.size() - 1]
		sig += "|%d|%s|%.3f" % [int(tail.get("id", -1)), String(tail.get("title", "")), float(tail.get("years", 0.0))]
	if sig == _story_ui_sig:
		return
	_story_ui_sig = sig
	for box in _stories:
		ShellTheme.empty(box)
		if story.is_empty():
			box.add_child(ShellTheme.label("Nothing yet. Impacts, volcanoes, new seas and rivers will be remembered here.", ShellTheme.SMALL, ShellTheme.MUTED))
			continue
		var most: int = box.get_meta("most")
		# Newest first; the same thing happening again and again is one line.
		var shown := 0
		var i := story.size() - 1
		while i >= 0 and shown < most:
			var e: Dictionary = story[i]
			var times := 1
			while i - times >= 0 and story[i - times]["title"] == e["title"] and story[i - times]["kind"] == e["kind"]:
				times += 1
			i -= times
			shown += 1
			var go := func():
				if e["placed"]:
					main.show_place(e["direction"], maxf(main.rig.target_distance, 1.25))
			var title := String(e["title"]) + (" (%d times, the last here)" % times if times > 1 else "")
			box.add_child(ShellPage.choice(title, String(e["text"]) if most > 3 else "", Game.format_age(e["years"]), go))
