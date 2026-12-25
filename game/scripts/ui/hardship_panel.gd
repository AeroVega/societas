# The four opening readings and the survey cards share one snapshot and one
# picked layer. Selecting a card puts the same map and cause on the globe.
extends Node

const Gauge := preload("res://scripts/ui/hardship_gauge.gd")
const MapShader := preload("res://assets/shaders/hardship_minimap.gdshader")
const SHORT := ["Fertile land", "Climate", "Isolation", "Soil", "Salt", "Floods", "Droughts", "Volcanism", "First homes"]
const DIALS := ["ease", "steadiness", "years"]

var main: Node
var detail: VBoxContainer
var readings: Array = []
var selected := -1
var _gauges: Array[Control] = []
var _cards: Array[Button] = []
var _titles: Array[Label] = []
var _bars: Array[Control] = []
var _materials: Array[ShaderMaterial] = []
var _textures: Array[ImageTexture] = []
var _cause: Label
var _scale: HBoxContainer
var _key := -1
var _map_key := -1
var _map_size := Vector2i.ZERO
var _before: Array = []
var _references: Array
var _time_range: Vector2


func setup(main_node: Node, summary: VBoxContainer, details: VBoxContainer) -> void:
	main = main_node
	detail = details
	_references = SimCore.hardship_presets()
	_time_range = SimCore.hardship_time_range()
	var summary_row: HBoxContainer
	for i in 4:
		if i % 2 == 0:
			summary_row = HBoxContainer.new()
			summary_row.add_theme_constant_override("separation", 14)
			summary.add_child(summary_row)
		var gauge := Gauge.new()
		gauge.setup(["Ease", "Steadiness", "Time", "Start difficulty"][i], false, i == 2)
		gauge.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		if i < DIALS.size():
			var help: PackedStringArray = []
			for ref in _references:
				gauge.ticks.append(_fraction(DIALS[i], ref[DIALS[i]]))
				help.append("%s  %s · difficulty %d%%" % [ref["label"], _value_text(DIALS[i], ref[DIALS[i]]), roundi(ref["difficulty"] * 100.0)])
			gauge.tooltip_text = ["Land, soil, salt, access and first homes.",
				"Climate, floods, droughts and volcanic provinces.",
				"Earth years from committing to the first tool users."][i] + "\n\nSeed 1 preset ticks\n" + "\n".join(help)
		else:
			gauge.tooltip_text = "The difficulty around a chosen starting place."
		gauge.update_value(-1.0, "—")
		summary_row.add_child(gauge)
		_gauges.append(gauge)
	_build_cards()
	detail.visibility_changed.connect(_refresh_maps)


func _build_cards() -> void:
	var grid := GridContainer.new()
	grid.columns = 3
	grid.add_theme_constant_override("h_separation", 5)
	grid.add_theme_constant_override("v_separation", 5)
	detail.add_child(grid)
	var group := ButtonGroup.new()
	group.allow_unpress = false
	for i in SHORT.size():
		var card := Button.new()
		card.custom_minimum_size = Vector2(98, 72)
		card.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		card.toggle_mode = true
		card.button_group = group
		card.pressed.connect(func(): select(i, true))
		grid.add_child(card)
		_cards.append(card)
		var inset := VBoxContainer.new()
		inset.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
		inset.offset_left = 5
		inset.offset_top = 4
		inset.offset_right = -5
		inset.offset_bottom = -4
		inset.add_theme_constant_override("separation", 1)
		inset.mouse_filter = Control.MOUSE_FILTER_IGNORE
		card.add_child(inset)
		var title := Label.new()
		title.text = SHORT[i]
		ShellTheme.set_font_size(title, ShellTheme.MIN_FONT)
		title.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		inset.add_child(title)
		_titles.append(title)
		var map := ColorRect.new()
		map.custom_minimum_size = Vector2(0, 35)
		map.size_flags_vertical = Control.SIZE_EXPAND_FILL
		map.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var material := ShaderMaterial.new()
		material.shader = MapShader
		map.material = material
		_materials.append(material)
		inset.add_child(map)
		var bar := Gauge.new()
		bar.setup("", true, true)
		inset.add_child(bar)
		_bars.append(bar)
	_scale = HBoxContainer.new()
	detail.add_child(_scale)
	for item in [["Low", Color(0.36, 0.66, 0.69)], ["", Color(0.93, 0.68, 0.32)], ["High", Color(0.91, 0.46, 0.34)]]:
		var chip := Label.new()
		chip.text = item[0] if item[0] != "" else "━"
		chip.add_theme_color_override("font_color", item[1])
		chip.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
		chip.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		_scale.add_child(chip)
	_cause = UiTheme.note("")
	detail.add_child(_cause)


func reset() -> void:
	selected = -1
	_key = -1
	_map_key = -1
	readings = []
	_before = []
	_cause.text = ""
	for gauge in _gauges:
		gauge.update_value(-1.0, "—")
	for card in _cards:
		card.disabled = true
		card.tooltip_text = "Waiting for the planet survey to finish."
		card.set_pressed_no_signal(false)
	_scale.visible = false


func update_survey(survey: Dictionary) -> void:
	if survey.is_empty() or int(survey["key"]) == _key:
		return
	_key = survey["key"]
	_map_size = survey["map_size"]
	readings = survey["readings"]
	var before: Dictionary = survey.get("before", {})
	_before = before.get("readings", [])
	for i in DIALS.size():
		var key: String = DIALS[i]
		var old := _fraction(key, before[key]) if before.has(key) else -1.0
		_gauges[i].update_value(_fraction(key, survey[key]), _value_text(key, survey[key]), old)
	for i in readings.size():
		var row: Dictionary = readings[i]
		var value: float = row["score"]
		var old: float = _before[i]["score"] if i < _before.size() else -1.0
		_bars[i].update_value(value, "", old)
		var change := value - old if old >= 0.0 else 0.0
		_titles[i].text = SHORT[i] + (" ▲" if change >= 0.0005 else (" ▼" if change <= -0.0005 else ""))
		_titles[i].add_theme_color_override("font_color", Gauge.HARD if change >= 0.0005 else (Gauge.GOOD if change <= -0.0005 else UiTheme.TEXT))
		_cards[i].disabled = false
		_cards[i].tooltip_text = "%s · %.1f%%\n%s\n%s" % [row["name"], value * 100.0, row["cause"], row["place"]]
		if absf(change) >= 0.0005:
			_cards[i].tooltip_text += "\nLast edit: %+.1f points" % (change * 100.0)
	_refresh_maps()


func open_layer() -> void:
	if readings.is_empty():
		return
	if selected < 0:
		selected = 0
		for i in readings.size():
			if readings[i]["score"] > readings[selected]["score"]:
				selected = i
	_refresh_maps()
	_apply_layer()


func select(index: int, focus: bool) -> void:
	if index < 0 or index >= readings.size():
		return
	selected = index
	main.set_overlay(Globe.HARDSHIPS)
	var at: Vector3 = readings[index]["direction"]
	if focus and at != Vector3.ZERO and readings[index]["score"] > 0.0:
		main.show_place(at, main.rig.target_distance)


func _refresh_maps() -> void:
	if readings.is_empty() or (not detail.is_visible_in_tree() and main.globe.overlay != Globe.HARDSHIPS):
		return
	if _key != _map_key:
		var maps: Array = main.sim.hardship_maps()
		if maps.size() != _materials.size():
			return
		_map_key = _key
		for i in maps.size():
			var image := Image.create_from_data(_map_size.x, _map_size.y, false, Image.FORMAT_RG8, maps[i])
			if i >= _textures.size():
				_textures.append(ImageTexture.create_from_image(image))
				_materials[i].set_shader_parameter("hardship_map", _textures[i])
			else:
				_textures[i].update(image)
			var at: Vector3 = readings[i]["direction"] if readings[i]["score"] > 0.0 else Vector3.ZERO
			_materials[i].set_shader_parameter("marker", MinimapPanel.dir_to_uv(at) if at != Vector3.ZERO else Vector2(-1, -1))
	_scale.visible = true
	_apply_layer()


func _apply_layer() -> void:
	if selected < 0 or selected >= _textures.size():
		return
	var row: Dictionary = readings[selected]
	_cards[selected].set_pressed_no_signal(main.globe.overlay == Globe.HARDSHIPS)
	_cause.text = "%s\n%s" % [row["cause"], row["place"]]
	main.globe.set_hardship_map(_textures[selected], row["direction"] if row["score"] > 0.0 else Vector3.ZERO, selected)


static func time_text(years: float) -> String:
	return "%.2f bn yr" % (years / 1e9)


static func _value_text(key: String, value: float) -> String:
	return time_text(value) if key == "years" else "%d%%" % roundi(value * 100.0)


func _fraction(key: String, value: float) -> float:
	return clampf(inverse_lerp(_time_range.x, _time_range.y, value), 0.0, 1.0) if key == "years" else value
