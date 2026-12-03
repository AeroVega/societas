# The globe view: hex-cell mesh, data textures, atmosphere rim and wind
# arrows. It only displays snapshots; it never computes simulation values.
class_name Globe
extends Node3D

const OVERLAYS := ["Terrain", "Temperature", "Rainfall", "Biomes", "Winds", "Ice cover"]
const ARROW_LEVEL := 4
const EXAGGERATION := 30.0

var overlay := 0
var _mesh_instance: MeshInstance3D
var _material: ShaderMaterial
var _atmosphere: MeshInstance3D
var _atmo_material: ShaderMaterial
var _arrows: MultiMeshInstance3D
var _arrow_material: ShaderMaterial
var _tex_a: ImageTexture
var _tex_b: ImageTexture
var _tex_size := Vector2i.ZERO
var _grid_generation := -1


func _ready() -> void:
	_material = ShaderMaterial.new()
	_material.shader = load("res://assets/shaders/globe.gdshader")
	_mesh_instance = MeshInstance3D.new()
	_mesh_instance.name = "Surface"
	_mesh_instance.material_override = _material
	_mesh_instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_mesh_instance.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	add_child(_mesh_instance)

	_atmo_material = ShaderMaterial.new()
	_atmo_material.shader = load("res://assets/shaders/atmosphere.gdshader")
	var sphere := SphereMesh.new()
	sphere.radius = 1.022
	sphere.height = 2.044
	sphere.radial_segments = 96
	sphere.rings = 48
	_atmosphere = MeshInstance3D.new()
	_atmosphere.name = "Atmosphere"
	_atmosphere.mesh = sphere
	_atmosphere.material_override = _atmo_material
	_atmosphere.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_atmosphere)

	_arrow_material = ShaderMaterial.new()
	_arrow_material.shader = load("res://assets/shaders/wind_arrow.gdshader")
	_arrows = MultiMeshInstance3D.new()
	_arrows.name = "WindArrows"
	_arrows.material_override = _arrow_material
	_arrows.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_arrows.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
	_arrows.visible = false
	add_child(_arrows)


func has_mesh() -> bool:
	return _grid_generation >= 0


# Rebuilds geometry when the grid changes (new planet or new level).
func sync_grid(sim: RefCounted, state: Dictionary) -> bool:
	var generation: int = state.get("grid_generation", -1)
	if generation == _grid_generation:
		return false
	_grid_generation = generation
	var arrays: Array = sim.get_mesh_arrays()
	var mesh := ArrayMesh.new()
	var flags := Mesh.ARRAY_CUSTOM_RGBA_FLOAT << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays, [], {}, flags)
	_mesh_instance.mesh = mesh
	_build_arrows(sim)
	return true


func _build_arrows(sim: RefCounted) -> void:
	var cells: Dictionary = sim.get_arrow_cells(ARROW_LEVEL)
	var positions: PackedVector3Array = cells.get("positions", PackedVector3Array())
	var ids: PackedInt32Array = cells.get("cells", PackedInt32Array())
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_custom_data = true
	mm.mesh = _arrow_mesh()
	mm.instance_count = positions.size()
	for i in positions.size():
		mm.set_instance_transform(i, Transform3D.IDENTITY)
		var p := positions[i]
		mm.set_instance_custom_data(i, Color(float(ids[i]), p.x, p.y, p.z))
	_arrows.multimesh = mm


func _arrow_mesh() -> ArrayMesh:
	# A flat arrow along +X in the XZ plane: shaft and head.
	var v := PackedVector3Array([
		Vector3(-0.5, 0, -0.08), Vector3(0.15, 0, -0.08), Vector3(0.15, 0, 0.08), Vector3(-0.5, 0, 0.08),
		Vector3(0.15, 0, -0.25), Vector3(0.5, 0, 0.0), Vector3(0.15, 0, 0.25),
	])
	var idx := PackedInt32Array([0, 1, 2, 0, 2, 3, 4, 5, 6])
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = v
	arrays[Mesh.ARRAY_INDEX] = idx
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


# Uploads the snapshot's data textures and parameters.
func update_data(sim: RefCounted, state: Dictionary) -> void:
	var w: int = sim.get_texture_width()
	var h: int = sim.get_texture_height()
	if h <= 0:
		return
	var img_a := Image.create_from_data(w, h, false, Image.FORMAT_RGBAH, sim.get_texture_a())
	var img_b := Image.create_from_data(w, h, false, Image.FORMAT_RGBAH, sim.get_texture_b())
	if _tex_a == null or _tex_size != Vector2i(w, h):
		_tex_a = ImageTexture.create_from_image(img_a)
		_tex_b = ImageTexture.create_from_image(img_b)
		_tex_size = Vector2i(w, h)
		for m in [_material, _arrow_material]:
			m.set_shader_parameter("data_a", _tex_a)
			m.set_shader_parameter("data_b", _tex_b)
			m.set_shader_parameter("tex_width", w)
	else:
		_tex_a.update(img_a)
		_tex_b.update(img_b)
	var params: Dictionary = state.get("params", {})
	var radius_m: float = params.get("radius_km", 6371.0) * 1000.0
	var ocean: float = params.get("ocean_level_m", 0.0)
	for m in [_material, _arrow_material]:
		m.set_shader_parameter("ocean_level", ocean)
		m.set_shader_parameter("radius_m", radius_m)
		m.set_shader_parameter("exaggeration", EXAGGERATION)


func set_overlay(index: int) -> void:
	overlay = clampi(index, 0, OVERLAYS.size() - 1)
	_material.set_shader_parameter("overlay", overlay)
	_material.set_shader_parameter("night_level", 0.16 if overlay == 0 else 0.55)
	_arrows.visible = overlay == 4


func set_sun(direction: Vector3, day_night: float) -> void:
	_material.set_shader_parameter("sun_dir", direction.normalized())
	_material.set_shader_parameter("day_night", day_night)
	_atmo_material.set_shader_parameter("sun_dir", direction.normalized())
	_atmo_material.set_shader_parameter("day_night", day_night)


func set_map_light(direction: Vector3) -> void:
	_material.set_shader_parameter("map_light", direction.normalized())


func set_cursor(direction: Vector3, angle: float, width: float) -> void:
	_material.set_shader_parameter("cursor_dir", direction.normalized())
	_material.set_shader_parameter("cursor_angle", angle)
	_material.set_shader_parameter("cursor_width", width)


func set_cursor_limited(limited: bool) -> void:
	_material.set_shader_parameter("cursor_color", Color(1.0, 0.62, 0.2) if limited else Color.WHITE)


func set_selected(cell: int) -> void:
	_material.set_shader_parameter("selected_cell", cell)


# Surface radius (in globe units) under a direction, for picking and camera limits.
func surface_radius() -> float:
	return 1.0
