# The planet's layers as small maps: each one a picture of the planet drawn that
# way, in the layer panel before the age of life (shell/layer_panel.gd). A click
# puts that layer on the globe. The pointer over a map marks the place on every
# map and on the globe, and the pointer over the globe marks it on the maps.
class_name MinimapPanel
extends GridContainer

const LOOKUP_SIZE := Vector2i(512, 256)
const MAP_HEIGHT := 76.0

var main: Node
var _maps: Array[Control] = []        # one per layer, in overlay order
var _materials: Array[ShaderMaterial] = []
var _cards: Array[Control] = []
var _labels: Array[Label] = []
var _lookup_cells: ImageTexture
var _lookup_weights: ImageTexture
var _grid_generation := -1
var _textures_bound := false
var _hovered_map := -1
var _hover_amount: Array[float] = []
var shown := false                    # the layer panel is open
var _probe_shown := false             # the globe shows this panel's probe
var _labels_active := -2              # the overlay the labels were last coloured for
var _panel: Control


func setup(main_node: Node, panel: Control) -> void:
	main = main_node
	_panel = panel
	name = "MiniMaps"
	columns = 2
	add_theme_constant_override("h_separation", 8)
	add_theme_constant_override("v_separation", 8)
	var shader: Shader = load("res://assets/shaders/minimap.gdshader")
	for i in Globe.HARDSHIPS:
		var card := VBoxContainer.new()
		card.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		card.add_theme_constant_override("separation", 1)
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
		Controls.tip(map, "%s ({map_view_%d})" % [LayerPanel.TIPS[i], i + 1])
		map.gui_input.connect(_on_map_input.bind(i))
		map.mouse_exited.connect(func():
			if _hovered_map == i:
				_hovered_map = -1)
		card.add_child(map)
		var label := ShellTheme.label(Globe.OVERLAYS[i], ShellTheme.SMALL, ShellTheme.MUTED, null, false)
		card.add_child(label)
		_labels.append(label)
		add_child(card)
		_cards.append(card)
		_maps.append(map)
		_materials.append(mat)
		_hover_amount.append(0.0)
	main.snapshot_applied.connect(_on_snapshot)


# The key that shows the maps shows the layer panel they are in.
func toggle() -> void:
	_panel.toggle()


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
	if _hovered_map >= 0:
		var map := _maps[_hovered_map]
		var local := map.get_local_mouse_position()
		if Rect2(Vector2.ZERO, map.size).has_point(local):
			probe = uv_to_dir(local / map.size)
			on_map = true
		else:
			_hovered_map = -1
	if not on_map and main.hand.tool == "" and _pointer_on_globe():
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
