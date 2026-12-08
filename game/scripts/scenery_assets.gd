# Sprint 13: the scenery's meshes, from the .glb files made in Blender
# (game/assets/art/<folder>/<family>.glb; the sources and the generator sit
# beside them and in game/assets/art/src). Each family holds three variants,
# each at LOD0 and LOD1, and the trees a CARD for the far band. Meshes are
# looked up as "<family>/<variant>/<LOD0|LOD1|CARD>".
class_name SceneryAssets
extends RefCounted

# Model metres to km as drawn: the diorama scale the places and the scenery
# share (a 5 m hut draws 0.6 km across; Sprint 11's huts were 0.4 to 1.7 km).
const KM_PER_M := 0.12

const FAMILIES := {
	"tree_conifer": "trees", "tree_broadleaf": "trees", "tree_palm": "trees", "tree_scrub": "trees",
	"crop_field": "farm", "livestock_pen": "farm",
	"hut": "buildings", "hall": "buildings", "granary": "buildings", "warehouse": "buildings",
	"workshop": "buildings", "town_house": "buildings",
	"dock": "harbour",
	"boats": "boats",
	"vehicles": "vehicles",
	"people": "people",
	"harbour_props": "props", "cargo": "props", "town_props": "props",
	"ways": "ways", "walls": "walls", "boulders": "rocks", "ruins": "ruins",
	"river_craft": "rivers",
	"early": "early",
	# Knowledge travels: what a people does, believes and how it decides (places_view.gd _culture).
	"defences": "culture", "works": "culture", "shrines": "culture", "seats": "culture",
}

static var _meshes := {}
static var _loaded := false


static func load_all() -> void:
	if _loaded:
		return
	_loaded = true
	for family in FAMILIES:
		var path := "res://assets/art/%s/%s.glb" % [FAMILIES[family], family]
		if not ResourceLoader.exists(path):
			push_warning("scenery: no %s" % path)
			continue
		var scene: PackedScene = load(path)
		if scene == null:
			continue
		var root := scene.instantiate()
		_collect(root, family)
		root.free()


static func _collect(node: Node, family: String) -> void:
	if node is MeshInstance3D and (node as MeshInstance3D).mesh != null:
		# <family>_<variant>_<LOD>: the variant may hold underscores itself.
		var n := String(node.name)
		var lod := n.get_slice("_", n.get_slice_count("_") - 1)
		var variant := n.trim_prefix(family + "_").trim_suffix("_" + lod)
		_meshes["%s/%s/%s" % [family, variant, lod]] = (node as MeshInstance3D).mesh
	for c in node.get_children():
		_collect(c, family)


static func mesh(key: String) -> Mesh:
	load_all()
	return _meshes.get(key, null)


static func has(key: String) -> bool:
	load_all()
	return _meshes.has(key)


static func keys() -> Array:
	load_all()
	return _meshes.keys()


# The shared material for a kind of scenery (scenery.gdshader's `kind`),
# registered with the globe so it reads the same data and light as the land.
static var _materials := {}
static var _palette: ImageTexture


static func material(main: Node, kind: int) -> ShaderMaterial:
	var key := str(kind)
	if _materials.has(key) and is_instance_valid(_materials[key]):
		return _materials[key]
	if _palette == null:
		_palette = SceneryPalette.texture()
	var m := ShaderMaterial.new()
	m.shader = load("res://assets/shaders/scenery.gdshader")
	m.set_shader_parameter("palette", _palette)
	m.set_shader_parameter("kind", kind)
	main.globe.add_surface_material(m)
	_materials[key] = m
	return m


static func all_materials() -> Array:
	return _materials.values()
