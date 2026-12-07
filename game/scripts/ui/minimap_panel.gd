# The mini-map panel: a column of small flat maps on the right, one per
# layer, so the data can be seen all at once while the globe stays the
# central view. The player shows or hides each map with the chips at the
# top, and Tab hides the whole column. Clicking a map puts its layer on the
# globe; hovering a map or the globe drops a marker at that place on every
# map (and on the globe while the pointer is over a map).
#
# The maps draw from the same data textures and the same overlay colours as
# the globe (minimap.gdshader), through the core's lookup from map pixels
# to the smooth globe's triangles. Nothing here computes a simulation value.
class_name MinimapPanel
extends PanelContainer

const WIDTH := 252
const MAP_HEIGHT := 112
const LOOKUP_SIZE := Vector2i(512, 256)
const SHORT_NAMES := ["True colour", "Temperature", "Rainfall", "Biomes", "Winds", "Ice", "Cradles", "Currents"]

signal layout_changed

var main: Node
var _maps: Array[Control] = []        # one per overlay, in overlay order
var _materials: Array[ShaderMaterial] = []
var _cards: Array[Control] = []
var _labels: Array[Label] = []
var _chips: Array[Button] = []
var _list: VBoxContainer
var _lookup_cells: ImageTexture
var _lookup_weights: ImageTexture
var _grid_generation := -1
var _textures_bound := false
var _hovered_map := -1
var _hover_amount: Array[float] = []
var _empty_note: Label
var shown := true  # the player's choice; visible lags it while the column fades out
var _probe_shown := false  # the globe shows this panel's probe
var _labels_active := -2   # the overlay the labels were last coloured for


func setup(main_node: Node) -> void:
	main = main_node
	name = "MiniMaps"
	set_anchors_preset(Control.PRESET_RIGHT_WIDE)
	offset_right = -12
	offset_left = -12 - WIDTH
	offset_top = 12
	offset_bottom = -12
	mouse_filter = Control.MOUSE_FILTER_STOP
	var scroll := ScrollContainer.new()
	scroll.horizontal_scroll_mode = ScrollContainer.SCROLL_MODE_DISABLED
	add_child(scroll)
	var box := VBoxContainer.new()
	box.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	box.add_theme_constant_override("separation", 8)
	scroll.add_child(box)

	var head := HBoxContainer.new()
	head.add_child(UiTheme.heading("Maps"))
	var spacer := Control.new()
	spacer.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	head.add_child(spacer)
	head.tooltip_text = "Tab hides the maps. Click a map to put its layer on the globe."
	head.mouse_filter = Control.MOUSE_FILTER_PASS
	box.add_child(head)

	# One chip per layer: which maps the column shows.
	var chips := HFlowContainer.new()
	chips.add_theme_constant_override("h_separation", 3)
	chips.add_theme_constant_override("v_separation", 4)
	for i in Globe.OVERLAYS.size():
		var chip := Button.new()
		chip.text = str(i + 1)
		chip.toggle_mode = true
		chip.focus_mode = Control.FOCUS_NONE
		chip.custom_minimum_size = Vector2(29, 26)
		for state in ["normal", "hover", "pressed", "hover_pressed", "disabled"]:
			var sb: StyleBox = Game.theme.get_stylebox(state, "Button").duplicate()
			sb.content_margin_left = 4
			sb.content_margin_right = 4
			chip.add_theme_stylebox_override(state, sb)
		chip.tooltip_text = "Show or hide the %s map" % Globe.OVERLAYS[i]
		chip.button_pressed = Game.settings.minimaps.has(i)
		chip.toggled.connect(_on_chip.bind(i))
		chips.add_child(chip)
		_chips.append(chip)
	box.add_child(chips)

	_list = VBoxContainer.new()
	_list.add_theme_constant_override("separation", 10)
	box.add_child(_list)
	var shader: Shader = load("res://assets/shaders/minimap.gdshader")
	for i in Globe.OVERLAYS.size():
		var card := VBoxContainer.new()
		card.add_theme_constant_override("separation", 3)
		var label := Label.new()
		label.text = "%d  %s" % [i + 1, SHORT_NAMES[i]]
		label.add_theme_font_size_override("font_size", UiTheme.FONT_SIZE - 2)
		label.add_theme_color_override("font_color", UiTheme.MUTED)
		card.add_child(label)
		_labels.append(label)
		var mat := ShaderMaterial.new()
		mat.shader = shader
		Palette.apply(mat)
		mat.set_shader_parameter("overlay", i)
		mat.set_shader_parameter("lookup_size", Vector2(LOOKUP_SIZE))
		mat.set_shader_parameter("night_level", 1.0)
		mat.set_shader_parameter("day_night", 0.0)
		var map := ColorRect.new()
		map.custom_minimum_size = Vector2(0, MAP_HEIGHT)
		map.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		map.material = mat
		map.mouse_filter = Control.MOUSE_FILTER_STOP
		map.mouse_default_cursor_shape = Control.CURSOR_POINTING_HAND
		map.tooltip_text = "Click to put %s on the globe" % Globe.OVERLAYS[i]
		map.gui_input.connect(_on_map_input.bind(i))
		map.mouse_exited.connect(func():
			if _hovered_map == i:
				_hovered_map = -1)
		card.add_child(map)
		_list.add_child(card)
		_cards.append(card)
		_maps.append(map)
		_materials.append(mat)
		_hover_amount.append(0.0)
	_empty_note = UiTheme.note("All maps are hidden. Pick a layer above to show its map.")
	box.add_child(_empty_note)
	_sync_cards()
	shown = Game.settings.minimaps_shown
	visible = shown
	main.snapshot_applied.connect(_on_snapshot)


func _on_chip(on: bool, index: int) -> void:
	var maps: Array = Game.settings.minimaps.duplicate()
	if on and not maps.has(index):
		maps.append(index)
		maps.sort()
	elif not on:
		maps.erase(index)
	Game.set_setting("minimaps", maps)
	_sync_cards()


func _sync_cards() -> void:
	var any := false
	for i in _cards.size():
		var shown: bool = Game.settings.minimaps.has(i)
		_cards[i].visible = shown
		any = any or shown
	_empty_note.visible = not any


# Sprint 9: the column belongs to Part 1 (worldbuilding's layers); Part 2's
# view is about the peoples, so the column stays out of it whatever Tab
# last chose.
var _allowed := true


func set_part_allowed(on: bool) -> void:
	if on == _allowed:
		return
	_allowed = on
	visible = shown and on
	layout_changed.emit()


# Tab: the whole column in or out (Part 1).
func toggle() -> void:
	if not _allowed:
		return
	shown = not shown
	Game.set_setting("minimaps_shown", shown)
	if shown:
		UiMotion.reveal(self, Vector2(1.0, 0.5))
		layout_changed.emit()
	else:
		# The inspector slides into the clearing space as the column leaves.
		UiMotion.conceal(self, Vector2(1.0, 0.5))
		layout_changed.emit()


func shown_width() -> float:
	return WIDTH + 12.0 if shown and _allowed else 0.0


func _on_snapshot(state: Dictionary) -> void:
	if not state.get("has_planet", false) or state.get("busy", false):
		return
	var generation: int = state.get("grid_generation", -1)
	if generation != _grid_generation:
		_grid_generation = generation
		_build_lookup()
	var tex: Dictionary = main.globe.data_textures()
	if tex.is_empty():
		return
	var params: Dictionary = state.get("params", {})
	for mat in _materials:
		if not _textures_bound or mat.get_shader_parameter("data_a") != tex["a"]:
			for k in ["a", "b", "c", "d", "e", "f"]:
				mat.set_shader_parameter("data_" + k, tex[k])
			mat.set_shader_parameter("tex_width", tex["width"])
		mat.set_shader_parameter("ocean_level", params.get("ocean_level_m", 0.0))
		mat.set_shader_parameter("radius_m", params.get("radius_km", 6371.0) * 1000.0)
		mat.set_shader_parameter("exaggeration", Globe.EXAGGERATION)
	_textures_bound = true


func _build_lookup() -> void:
	var lookup: Dictionary = main.sim.get_map_lookup(LOOKUP_SIZE.x, LOOKUP_SIZE.y)
	if lookup.is_empty():
		return
	var cells: PackedFloat32Array = lookup["cells"]
	var weights: PackedFloat32Array = lookup["weights"]
	var img_c := Image.create_from_data(LOOKUP_SIZE.x, LOOKUP_SIZE.y, false, Image.FORMAT_RGBF, cells.to_byte_array())
	var img_w := Image.create_from_data(LOOKUP_SIZE.x, LOOKUP_SIZE.y, false, Image.FORMAT_RGBF, weights.to_byte_array())
	_lookup_cells = ImageTexture.create_from_image(img_c)
	_lookup_weights = ImageTexture.create_from_image(img_w)
	for mat in _materials:
		mat.set_shader_parameter("lookup_cells", _lookup_cells)
		mat.set_shader_parameter("lookup_weights", _lookup_weights)


func _on_map_input(event: InputEvent, index: int) -> void:
	if event is InputEventMouseMotion:
		_hovered_map = index
	elif event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
		main.set_overlay(index)
		accept_event()


# --- Hover markers -----------------------------------------------------------

static func uv_to_dir(uv: Vector2) -> Vector3:
	var lon := (uv.x * 2.0 - 1.0) * PI
	var lat := (0.5 - uv.y) * PI
	return Vector3(cos(lat) * cos(lon), sin(lat), -cos(lat) * sin(lon))


static func dir_to_uv(d: Vector3) -> Vector2:
	var lat := asin(clampf(d.y, -1.0, 1.0))
	var lon := atan2(-d.z, d.x)
	return Vector2((lon / PI + 1.0) * 0.5, 0.5 - lat / PI)


func _process(delta: float) -> void:
	if main == null or main.globe == null:
		return
	# Sprint 12 (review F6.6): hidden (Part 2, or folded away), it does nothing:
	# no raycast, no uniforms, no label overrides every frame.
	if not is_visible_in_tree():
		if _probe_shown:
			main.globe.set_probe(Vector3.ZERO)
			_probe_shown = false
		return
	var probe := Vector3.ZERO
	var on_map := false
	if shown and _hovered_map >= 0:
		var map := _maps[_hovered_map]
		var local := map.get_local_mouse_position()
		if Rect2(Vector2.ZERO, map.size).has_point(local):
			probe = uv_to_dir(local / map.size)
			on_map = true
		else:
			_hovered_map = -1
	if not on_map and main.brush_kind < 0 and _pointer_on_globe():
		probe = main.pick(get_viewport().get_mouse_position())
	var uv := dir_to_uv(probe) if probe != Vector3.ZERO else Vector2(-1, -1)
	var active: int = main.globe.overlay
	var flow_time: float = main.flow_time
	var reduced: bool = Game.settings.reduce_motion
	var fade := 1.0 if reduced else 1.0 - exp(-delta / 0.08)
	for i in _materials.size():
		var mat := _materials[i]
		mat.set_shader_parameter("marker_uv", uv)
		mat.set_shader_parameter("flow_time", flow_time)
		mat.set_shader_parameter("season_cos", main.globe.season_cos)
		mat.set_shader_parameter("eon_myr", main.globe.eon_myr)
		mat.set_shader_parameter("current_shimmer", 0.0 if reduced else 1.0)
		_hover_amount[i] = lerpf(_hover_amount[i], 1.0 if i == _hovered_map else 0.0, fade)
		mat.set_shader_parameter("hover", _hover_amount[i])
		mat.set_shader_parameter("active", 1.0 if i == active else 0.0)
	if active != _labels_active:
		_labels_active = active
		for i in _labels.size():
			_labels[i].add_theme_color_override("font_color", UiTheme.ACCENT if i == active else UiTheme.MUTED)
	main.globe.set_probe(probe if on_map else Vector3.ZERO)
	_probe_shown = on_map


# True when the pointer is over the planet's view, not over a panel.
func _pointer_on_globe() -> bool:
	var vp := get_viewport()
	var hovered := vp.gui_get_hovered_control()
	if hovered != null and hovered.mouse_filter != Control.MOUSE_FILTER_IGNORE:
		return false
	return true
