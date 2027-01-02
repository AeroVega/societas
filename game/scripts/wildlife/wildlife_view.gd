# The animals to be seen from near the ground: herds, flocks, schools and the beasts people keep. How many
# of each kind live here is the simulation's own count (sim/core wildlife.h); where each stands and what it
# does is worked out natively (sim_wildlife.cpp). This node loads models as they come into view, and draws them.
class_name WildlifeView
extends Node3D

const DIR := "res://assets/art/wildlife/"
const SEEN_KM := 6.0             # farther from the ground looked at, nothing here is as large as a pixel
const FAST_YEARS := 0.20         # a second: with the seasons flying by, migrants stand where they are over the year
const MOST := [350, 700, 1000]   # animals drawn, by graphics level
const LODS := 3

var main: Node
var drive := -1.0                # fixed-step capture drive, seconds a frame (-1: follow the clock)
var hidden_for_test := false

var _names: PackedStringArray = []
var _info := {}
var _nodes: Array[MultiMeshInstance3D] = []
var _loaded := {}                # model -> WildlifeModel
var _asked := {}                 # model -> true, being read
var _tex := {}
var _on := false
var _sites := PackedVector3Array()
var _site_groups := PackedInt32Array()
var _site_km := PackedFloat32Array()
var _sites_key := ""


func setup(main_node: Node) -> void:
	main = main_node
	name = "Wildlife"
	visible = false


# The first time animals can be seen: what each model measures, and an empty instance for each level of detail.
func begin() -> bool:
	if not _names.is_empty():
		return true
	var book: WildlifeModel = load(DIR + "catalogue.res")
	if book == null:
		return false
	_info = book.info
	var rows := []
	for id: String in _info:
		var i: Dictionary = _info[id]
		var meshes := []
		for lod in LODS:
			var mm := MultiMesh.new()
			mm.transform_format = MultiMesh.TRANSFORM_3D
			mm.use_custom_data = true
			var node := MultiMeshInstance3D.new()
			node.name = "%s_%d" % [id, lod]
			node.multimesh = mm
			node.custom_aabb = AABB(Vector3(-1.3, -1.3, -1.3), Vector3(2.6, 2.6, 2.6))
			node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON if lod < 2 else GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			node.visible = false
			add_child(node)
			_nodes.append(node)
			meshes.append(mm)
		var row := i.duplicate()
		row["species"] = id.trim_suffix("_kept")
		row["kept"] = id.ends_with("_kept")
		row["meshes"] = meshes
		rows.append(row)
		_names.append(id)
	main.sim.set_wildlife_models(rows)
	return true


func reset() -> void:
	if main.sim != null:
		main.sim.clear_wildlife()
	for node in _nodes:
		node.visible = false
	_on = false
	_sites_key = ""


# Called each frame after the light (main.gd).
func update(sun: Vector3) -> void:
	var t0 := Time.get_ticks_usec()
	_update(sun, get_process_delta_time())
	main._prof("wildlife", t0)


func _update(sun: Vector3, delta: float) -> void:
	var km: float = main.state.get("params", {}).get("radius_km", 6371.0)
	var near: bool = main.rig.dist * km < SEEN_KM and main.region_view.low and main.globe.overlay == 0 and not hidden_for_test
	if not near or not main.state.get("has_planet", false) or not begin():
		if _on:
			reset()
		visible = false
		return
	_on = true
	visible = true
	_gather_sites(km)
	var cam: Camera3D = main.rig.camera
	var anchor: Vector3 = main.rig.world_origin
	position = anchor
	var dt := drive if drive >= 0.0 else (delta if main.motion_running() else 0.0)
	if UiMotion.reduced() and drive < 0.0 and main.motion_running():
		dt = 0.0001
	var pixels := cam.get_viewport().get_visible_rect().size.y * 0.5 / tan(deg_to_rad(cam.fov) * 0.5)
	var fast: bool = not main.state.get("paused", true) and float(main.speed_years_per_second()) > FAST_YEARS
	var counts: PackedInt32Array = main.sim.step_wildlife(dt, main.rig.eye(), main.rig.target, main.rig.frustum(), pixels, GraphicsQuality.range_scale(),
		MOST[GraphicsQuality.level()], anchor, main.society_view._exaggeration(), sun, fast, _sites, _site_groups, _site_km)
	for i in counts.size():
		var node := _nodes[i]
		var n := counts[i]
		if n > 0 and node.multimesh.mesh == null:
			_want(i / LODS)
		var show := n > 0 and node.multimesh.mesh != null
		if node.visible != show:
			node.visible = show
	if not _asked.is_empty():
		_take()


# The places near enough to have animals about them, and how far each reaches from its middle.
func _gather_sites(km: float) -> void:
	var places: PlacesView = main.society_view.places
	var key := "%d|%s" % [places.layouts_serial if places != null else -1, str(main.rig.target.snapped(Vector3.ONE * 0.0001))]
	if key == _sites_key:
		return
	_sites_key = key
	_sites.clear()
	_site_groups.clear()
	_site_km.clear()
	if places == null or not main.society_view.visible:
		return
	for gid: int in places.town_layouts:
		var layout: Dictionary = places.town_layouts[gid]
		var site: Vector3 = layout.get("site", Vector3.ZERO)
		if site == Vector3.ZERO or site.distance_to(main.rig.target) * km > 12.0:
			continue
		var wide := 0.035
		for home: Vector3 in layout.get("homes", []):
			wide = maxf(wide, home.distance_to(site) * km + 0.012)
		_sites.append(site)
		_site_groups.append(gid)
		_site_km.append(minf(wide, 2.5))


func _want(model: int) -> void:
	if _asked.has(model) or _loaded.has(model):
		return
	_asked[model] = true
	ResourceLoader.load_threaded_request(DIR + _names[model] + ".res")


# One at a time, so that a new country does not hold up a frame.
func _take() -> void:
	for model: int in _asked:
		var path := DIR + _names[model] + ".res"
		var status := ResourceLoader.load_threaded_get_status(path)
		if status == ResourceLoader.THREAD_LOAD_IN_PROGRESS:
			continue
		_asked.erase(model)
		var it: WildlifeModel = ResourceLoader.load_threaded_get(path) if status == ResourceLoader.THREAD_LOAD_LOADED else null
		_loaded[model] = it
		if it == null:
			push_warning("wildlife: no %s" % path)
			return
		var info: Dictionary = _info[_names[model]]
		var mat := ShaderMaterial.new()
		mat.shader = load("res://assets/shaders/wildlife/animal.gdshader")
		mat.set_shader_parameter("poses", ImageTexture.create_from_image(it.poses))
		mat.set_shader_parameter("pattern", info.pattern)
		var c: Color = info.pat_col
		mat.set_shader_parameter("pat_col", Vector3(c.r, c.g, c.b))
		mat.set_shader_parameter("pat_scale", info.pat_scale)
		mat.set_shader_parameter("cover", info.get("cover", 0))
		mat.set_shader_parameter("in_water", 1.0 if info.body == "fish" and not info.warm else 0.0)
		main.globe.add_surface_material(mat)
		for lod in LODS:
			var node := _nodes[model * LODS + lod]
			node.multimesh.mesh = it.lods[lod]
			node.material_override = mat
		return


# For films and tests: the models of what is about have all been read.
func ready_to_show() -> bool:
	return _asked.is_empty()
