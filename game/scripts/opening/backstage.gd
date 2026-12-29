# Gets the main scene's heavy things into memory while the opening shows: its scripts, the
# shaders it starts with (cold shader and pipeline work can block even a single frame for
# seconds) and the models. One thing a frame, mostly while the splash holds
# still, so that the main scene can later be put together behind the formation film without
# stopping it. Nothing depends on this: whatever has not been done yet is loaded where it is
# used, as ever. What is loaded stays for the rest of the run, as it would after the first game.
class_name Backstage
extends Node

const FILES := ["res://scenes/main.tscn", "res://scripts/ui/hud.gd", "res://scripts/moon_view.gd", "res://scripts/event_view.gd", "res://scripts/flow_view.gd",
	"res://assets/textures/surface_albedo.png", "res://assets/textures/surface_normal.png",
	"res://assets/art/foliage/leaves.png", "res://assets/art/foliage/far.png",
	"res://assets/art/foliage/far_normal.png", "res://assets/art/foliage/far_high.png", "res://assets/art/foliage/far_high_normal.png"]
const SHADERS := ["globe", "globe_solid", "globe_cells", "globe_true", "horizon_sky", "sun", "moon", "flow_line", "debris", "impact_curtain", "impact_glow",
	"land_contact", "air", "scenery", "scenery_solid", "foliage", "grove", "settlement_cluster", "far_mark", "trade_route", "trade_line", "cartographic_territory",
	"cartographic_border", "road", "farmland", "far_road", "map_glyph", "plume", "streak", "waterfall", "fall_mist", "fall_churn", "birds", "motes", "minimap", "hardship_minimap",
	"life/life_wipe", "life/life_sky", "life/life_sea", "life/life_cell", "life/life_drift", "life/life_rock", "life/life_ground", "life/life_plant", "life/life_body", "life/life_coat", "life/life_skin", "life/life_far", "life/life_leaf", "life/life_water",
	"life/life_swim", "life/life_jelly", "life/life_ice", "life/life_fire", "wildlife/animal"]
# What the film brings on after the menu, or shows in a new way: drawn once beforehand, out of sight. The graphics driver
# builds what it needs for a thing when it is first drawn, and the first time on a machine that
# stopped the film for up to two seconds under an impact. "ground" is a mesh laid out as the globe's.
const DRAWN := [["chip", "opening/rock_field"], ["chip", "opening/rock"], ["quad", "opening/sparks"], ["chip", "opening/rock_fragments"], ["quad", "opening/blast"], ["ball", "opening/molten_body"],
	["ground", "globe_true_solid"], ["ground", "opening/molten_globe"], ["ground", "clouds"], ["ball", "atmosphere"]]
# Met in the sun, with its shadows: what the driver builds for that is another thing again. The land's own shaders are drawn so too.
const SUNLIT := [["sheet", "waterfall"], ["sheet", "fall_churn"], ["puffs", "fall_mist"], ["grove", "grove"]]
const LAND := ["region_true", "region_true_interior", "region_true_close", "region_true_near"]
const LAND_PLAIN := ["region_plain", "region_plain_interior"]

static var wait := false        # something on screen is moving: not now
static var _kept := []          # what has been loaded, for the rest of the run
static var _todo := []
static var _begun := false
static var _models := false
static var _undrawn := []      # [mesh, shader, with the main scene's screen effects, in the sun]

var _booth: SubViewport        # where they are drawn
var _booth_meshes := {}
var _booth_mats := {}
var _booth_effects := -1


static func done() -> bool:
	return _begun and _todo.is_empty() and _undrawn.is_empty() and _models


# Describe the work in flight. Queuing a draw doesn't mean the driver has finished it.
static func phase() -> String:
	if not _todo.is_empty():
		return "Loading the world" if _todo.front().get_method() == &"_load" else "Preparing shaders"
	return "Preparing the scenery" if _undrawn.is_empty() else "Preparing graphics"


func _ready() -> void:
	if _begun:
		return
	_begun = true
	for path in FILES:
		_todo.append(_load.bind(path))
	var land := LAND_PLAIN if GraphicsQuality.level() == GraphicsQuality.LOW else LAND
	# The first map change also needs the two overlay variants. Prepare them
	# one per frame like the globe variants, without extra draws in the film.
	var maps := [] if GraphicsQuality.level() == GraphicsQuality.LOW else ["region", "region_interior"]
	for file in land + maps + SHADERS:
		var path := "res://assets/shaders/%s.gdshader" % file
		if ResourceLoader.exists(path):
			_todo.append(_compile.bind(path))
	for it in DRAWN:
		for effects in [false, true]:
			_undrawn.append([it[0], it[1], effects, false])
	for it in land.map(func(file): return ["tile", file]) + SUNLIT:
		for effects in [false, true]:
			_undrawn.append([it[0], it[1], effects, true])


func _process(_delta: float) -> void:
	if wait:
		return
	if not _todo.is_empty():
		(_todo.pop_front() as Callable).call()
	elif not _undrawn.is_empty():
		_draw(_undrawn.pop_front())
	elif SceneryAssets.load_next() and GroveView.make_next():
		_models = true
		if _booth != null:
			_booth.queue_free()
		set_process(false)


static func _load(path: String) -> void:
	_kept.append(load(path))


# A shader is compiled when a material first takes it.
static func _compile(path: String) -> void:
	var m := ShaderMaterial.new()
	m.shader = load(path)
	_kept.append(m)


func _draw(it: Array) -> void:
	if _booth == null:
		_booth = SubViewport.new()
		_booth.size = Vector2i(64, 64)
		_booth.own_world_3d = true
		_booth.render_target_update_mode = SubViewport.UPDATE_ALWAYS
		var lens := Camera3D.new()
		lens.environment = Environment.new()
		lens.position.z = 4.0
		_booth.add_child(lens)
		_booth.add_child(MeshInstance3D.new())
		_booth.add_child(DirectionalLight3D.new())
		_booth.add_child(MultiMeshInstance3D.new())
		add_child(_booth)
	var env: Environment = (_booth.get_child(0) as Camera3D).environment
	var want_effects := 1 if it[2] else 0
	if want_effects != _booth_effects:
		_booth_effects = want_effects
		GraphicsQuality.apply(_booth, env)
		if not it[2]:
			env.ssao_enabled = false
			env.ssil_enabled = false
	var sun := _booth.get_child(2) as DirectionalLight3D
	sun.visible = it[3]
	sun.shadow_enabled = it[3]
	var shader_name: String = it[1]
	var m: ShaderMaterial = _booth_mats.get(shader_name, null)
	if m == null:
		m = ShaderMaterial.new()
		m.shader = load("res://assets/shaders/%s.gdshader" % shader_name)
		_booth_mats[shader_name] = m
		_kept.append(m)
	var kind: String = it[0]
	if not _booth_meshes.has(kind):
		_booth_meshes[kind] = _mesh(kind)
	var one := _booth.get_child(1) as MeshInstance3D
	var many := _booth.get_child(3) as MultiMeshInstance3D
	one.mesh = _booth_meshes[kind] as Mesh
	many.multimesh = _booth_meshes[kind] as MultiMesh
	for shown: GeometryInstance3D in [one, many]:
		shown.custom_aabb = AABB(-Vector3.ONE, Vector3.ONE * 2.0)
		shown.material_override = m


static func _mesh(kind: String) -> Resource:   # a Mesh, or a MultiMesh of many
	match kind:
		"puffs": return FallsView._puffs(1, 0)
		"grove": return GroveView.corner()
		"quad": return QuadMesh.new()
		"ball": return SphereMesh.new()
		"sheet": return FallsView._mesh(PackedVector3Array([Vector3.ZERO, Vector3.RIGHT, Vector3.UP]), PackedInt32Array([0, 1, 2]))
		"tile": return RegionView.corner_mesh()
		"chip": return Game.stage.rock_mesh("Chip", 2) if Game.stage != null else QuadMesh.new()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = PackedVector3Array([Vector3.ZERO, Vector3.RIGHT, Vector3.UP])
	arrays[Mesh.ARRAY_NORMAL] = PackedVector3Array([Vector3.BACK, Vector3.BACK, Vector3.BACK])
	arrays[Mesh.ARRAY_TANGENT] = PackedFloat32Array([1, 0, 0, 1, 1, 0, 0, 1, 1, 0, 0, 1])
	arrays[Mesh.ARRAY_CUSTOM0] = PackedFloat32Array([0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0])
	arrays[Mesh.ARRAY_INDEX] = PackedInt32Array([0, 1, 2])
	var ground := ArrayMesh.new()
	ground.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays, [], {}, Mesh.ARRAY_CUSTOM_RGBA_FLOAT << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT)
	return ground
