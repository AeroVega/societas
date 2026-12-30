# Sprint 13: the scenery's meshes, from the .glb files made in Blender
# (game/assets/art/<folder>/<family>.glb; the sources and the generator sit
# beside them and in game/assets/art/src). Each family holds three variants,
# each at LOD0 and LOD1, and the trees a CARD for the far band. Meshes are
# looked up as "<family>/<variant>/<LOD0|LOD1|CARD>".
class_name SceneryAssets
extends RefCounted

# An authored metre occupies a metre along the planet's surface.
const KM_PER_M := 0.001

const FAMILIES := {
	"tree_copse": "foliage", "tree_conifer": "foliage", "tree_broadleaf": "foliage", "tree_palm": "foliage", "tree_scrub": "foliage",
	# A Wider World: more species for the biomes' tree mixes (scenery_view.gd PLANTS).
	"tree_birch": "foliage", "tree_willow": "foliage", "tree_cypress": "foliage", "tree_baobab": "foliage", "tree_kapok": "foliage",
	# Otherworlds: growths and stones for planets unlike Earth (otherworld.gd; scenery_view.gd SPECIES).
	"tree_spire": "trees", "tree_bladder": "trees", "tree_cushion": "trees", "tree_creeper": "trees", "tree_parasol": "trees",
	"tree_puffball": "trees", "tree_lantern": "trees", "tree_crystal": "trees", "tree_pipes": "trees", "tree_corkscrew": "trees",
	"tree_fan": "trees", "tree_hoop": "trees", "oddrock": "rocks",
	# The legendary biomes (wonders_view.gd): glass trees and what falls from them, and salt.
	"tree_glasswood": "wonders", "glassfall": "wonders", "saltform": "wonders",
	"livestock_pen": "farm",
	"hut": "buildings", "hall": "buildings", "granary": "buildings", "warehouse": "buildings",
	"quarters": "buildings", "commons": "buildings", "workshop": "buildings", "town_house": "buildings",
	# The settlement kit (assets/art/src/settlement_kit.py, placed by town_dresser.gd).
	"homestead": "buildings", "farmyard": "farm", "closes": "walls", "waterfront": "harbour", "stalls": "props",
	"dock": "harbour",
	"boats": "boats",
	"vehicles": "vehicles",
	"people": "people",
	"harbour_props": "props", "cargo": "props", "town_props": "props",
	"ways": "ways", "walls": "walls", "boulders": "rocks", "ruins": "ruins",
	# A Richer Landscape: rocks (LOD0, LOD1, CARD) and ground cover (LOD0, LOD1).
	"outcrop": "rocks", "basalt": "rocks", "arid_rock": "rocks", "coast_rock": "rocks", "scree": "rocks", "bank_stones": "rocks",
	"grass": "foliage", "reeds": "foliage", "shrub": "foliage", "flowers": "foliage", "cactus": "ground", "deadwood": "ground",
	"river_craft": "rivers",
	"early": "early",
	# Knowledge travels: what a people does, believes and how it decides (places_view.gd _culture).
	"defences": "culture", "works": "culture", "shrines": "culture", "seats": "culture",
	# Built From Every Age: structures by purpose across the ages (structure_catalogue.gd, places_view.gd _signatures).
	"dwellings": "structures", "industry": "structures", "farmsteads": "structures", "civic": "structures",
	"faith": "structures", "commerce": "structures", "care": "structures", "forts": "structures",
	"transport": "structures", "culture": "structures",
	# Homes and barns as a storm leaves them and as they are put right (assets/art/src/building_states.py). After the
	# whole ones: a model in a state stands on the whole one's footprint (places_view.gd _make).
	"hut_torn": "damage", "quarters_torn": "damage", "commons_torn": "damage", "town_house_torn": "damage", "homestead_torn": "damage", "dwellings_torn": "damage", "farmyard_torn": "damage",
	"hut_mending": "damage", "quarters_mending": "damage", "commons_mending": "damage", "town_house_mending": "damage", "homestead_mending": "damage", "dwellings_mending": "damage", "farmyard_mending": "damage",
	"hut_patched": "damage", "quarters_patched": "damage", "commons_patched": "damage", "town_house_patched": "damage", "homestead_patched": "damage", "dwellings_patched": "damage", "farmyard_patched": "damage",
}

# The states a building can be drawn in besides whole: "homestead/ell" torn is "homestead_torn/ell".
const STATES := ["torn", "mending", "patched"]

const ROCK_FAMILIES := ["boulders", "outcrop", "basalt", "arid_rock", "coast_rock", "scree", "bank_stones", "oddrock", "glassfall", "saltform"]
const GLASS := ["tree_glasswood", "glassfall", "saltform"]   # drawn by glasswood.gdshader
const COVER_FAMILIES := ["grass", "reeds", "shrub", "flowers", "cactus", "deadwood"]
const LANDSCAPE_FAMILIES := ["outcrop", "basalt", "arid_rock", "coast_rock", "scree", "bank_stones",
	"grass", "reeds", "shrub", "flowers", "cactus", "deadwood"]

# The plants made of leaf cards (assets/art/src/foliage.py, drawn by foliage.gdshader). They fill the
# same boxes as the models of the same names, so both kinds stand in the same places.
const FOLIAGE := ["tree_copse", "tree_conifer", "tree_broadleaf", "tree_palm", "tree_scrub", "tree_birch", "tree_willow",
	"tree_cypress", "tree_baobab", "tree_kapok", "grass", "reeds", "shrub", "flowers"]

static var _meshes := {}
static var _next := 0   # how many families are loaded


static func leafy(family: String) -> bool:
	return FOLIAGE.has(family)


static func load_all() -> void:
	while not load_next():
		pass


# Loads one more family; true once all are in.
static func load_next() -> bool:
	if _next >= FAMILIES.size():
		if not _meshes.has("civicworks/well/LOD0"):
			_meshes.merge(CivicMeshes.all())   # made in code, not loaded (civic_meshes.gd)
		return true
	var family: String = FAMILIES.keys()[_next]
	_next += 1
	var path := "res://assets/art/%s/%s.glb" % [FAMILIES[family], family]
	if not ResourceLoader.exists(path):
		if not LANDSCAPE_FAMILIES.has(family):   # the landscape families arrive from the art pipeline: absent ones are skipped
			push_warning("scenery: no %s" % path)
		return false
	var scene: PackedScene = load(path)
	if scene != null:
		var root := scene.instantiate()
		_collect(root, family)
		root.free()
	return false


static func _collect(node: Node, family: String) -> void:
	if node is MeshInstance3D and (node as MeshInstance3D).mesh != null:
		# <family>_<variant>_<LOD>: the variant may hold underscores itself.
		var n := String(node.name)
		var lod := n.get_slice("_", n.get_slice_count("_") - 1)
		var variant := n.trim_prefix(family + "_").trim_suffix("_" + lod)
		var model := (node as MeshInstance3D).mesh
		_meshes["%s/%s/%s" % [family, variant, lod]] = _without_water(model) if variant == "fish_weir" else model
	for c in node.get_children():
		_collect(c, family)


# A model that stands in the game's own water, without the flat patch of water it was made with. The patch
# would show wherever the river falls away under it.
static func _without_water(model: Mesh) -> Mesh:
	var out := ArrayMesh.new()
	for surf in model.get_surface_count():
		var arrays := model.surface_get_arrays(surf)
		var points: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
		var kept := PackedInt32Array()
		var index: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
		for i in range(0, index.size(), 3):
			if [0, 1, 2].any(func(k): return absf(points[index[i + k]].y) > 0.06):
				kept.append_array(index.slice(i, i + 3))
		if kept.is_empty():
			continue
		arrays[Mesh.ARRAY_INDEX] = kept
		out.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
		out.surface_set_material(out.get_surface_count() - 1, model.surface_get_material(surf))
	return out


static func mesh(key: String) -> Mesh:
	load_all()
	return _meshes.get(key, null)


# The variants each landscape family is expected to hold, in the order the placement
# refers to them. variants() lists those that exist (and any the art pipeline renamed or added).
const VARIANTS := {
	"boulders": ["rounded", "slab", "split"],
	"outcrop": ["tor", "ledge", "crag"], "basalt": ["columns", "cone", "flow"], "arid_rock": ["mesa", "butte", "arch", "hoodoo", "stepped"],
	"coast_rock": ["stack", "skerry", "shelf"], "scree": ["talus", "gravel", "erratic"], "bank_stones": ["pebbles", "cobbles", "boulders"],
	"grass": ["tuft", "meadow", "dry"], "reeds": ["reeds", "rushes", "cattail"], "shrub": ["heather", "bare", "flowering"],
	"flowers": ["lupin", "meadow", "red"], "cactus": ["column", "prickly", "barrel"], "deadwood": ["trunk", "driftwood", "stump"],
}
static var _variants := {}


# The variants of a family that have a LOD0 mesh: empty when the family is missing.
static func variants(family: String) -> Array:
	load_all()
	if _variants.has(family):
		return _variants[family]
	var out := []
	for v in VARIANTS.get(family, []):
		if _meshes.has("%s/%s/LOD0" % [family, v]):
			out.append(v)
	var extra := []
	for k in _meshes:
		var s := String(k)
		if s.begins_with(family + "/") and s.ends_with("/LOD0"):
			var v := s.get_slice("/", 1)
			if not out.has(v) and not extra.has(v):
				extra.append(v)
	extra.sort()
	out.append_array(extra)
	_variants[family] = out
	return out


# A building's model in one of STATES, or the whole one where none was made for it.
static func in_state(key: String, state: String) -> String:
	var hurt := "%s_%s/%s" % [key.get_slice("/", 0), state, key.get_slice("/", 1)]
	return hurt if has(hurt + "/LOD0") else key


# The whole building's key, whatever state (and LOD) `key` names.
static func whole(key: String) -> String:
	var family := key.get_slice("/", 0)
	var cut := family.rfind("_")
	return family.left(cut) + key.substr(family.length()) if cut > 0 and family.substr(cut + 1) in STATES else key


static func has(key: String) -> bool:
	load_all()
	return _meshes.has(key)


static func keys() -> Array:
	load_all()
	return _meshes.keys()


# The shared material for a kind of scenery (scenery.gdshader's `kind`),
# registered with the globe so it reads the same data and light as the land.
static var _materials := {}
static var _registered_globe := {}
static var _palette: ImageTexture


static func _ensure_globe_material(main: Node, key: String, m: ShaderMaterial) -> void:
	if main == null or main.globe == null:
		return
	var gid: int = main.globe.get_instance_id()
	if _registered_globe.get(key, 0) != gid:
		_registered_globe[key] = gid
		main.globe.add_surface_material(m)


static func material(main: Node, kind: int) -> ShaderMaterial:
	var key := str(kind)
	if _materials.has(key) and is_instance_valid(_materials[key]):
		var cached: ShaderMaterial = _materials[key]
		_ensure_globe_material(main, key, cached)
		return cached
	if _palette == null:
		_palette = SceneryPalette.texture()
	var m := ShaderMaterial.new()
	var solid := kind != 0 and kind != 7
	m.shader = load("res://assets/shaders/street_folk.gdshader" if kind == 8 else (
		"res://assets/shaders/scenery_solid.gdshader" if solid else "res://assets/shaders/scenery.gdshader"))
	m.set_shader_parameter("palette", _palette)
	m.set_shader_parameter("kind", kind)
	_materials[key] = m
	_ensure_globe_material(main, key, m)
	return m


# The legendary biomes' growths and stones (glasswood.gdshader), one an instance or a grove of them.
static func glass_material(main: Node, family: String, grove := false) -> ShaderMaterial:
	var key := "salt" if family == "saltform" else ("glass grove" if grove else "glass")
	if not _materials.has(key) or not is_instance_valid(_materials[key]):
		var m := ShaderMaterial.new()
		m.shader = load("res://assets/shaders/glasswood_grove.gdshader" if grove else "res://assets/shaders/glasswood.gdshader")
		m.set_shader_parameter("salt", family == "saltform")
		_materials[key] = m
	_ensure_globe_material(main, key, _materials[key])
	return _materials[key]


# The material a plant's family is drawn with: leaf cards, or the plain models' (kind 0 trees, 7 ground cover).
static func plant_material(main: Node, family: String) -> ShaderMaterial:
	var cover := COVER_FAMILIES.has(family)
	if not leafy(family):
		return material(main, 7 if cover else 0)
	var palm := family == "tree_palm"
	var key := "leafy cover" if cover else ("leafy palm" if palm else "leafy tree")
	if _materials.has(key) and is_instance_valid(_materials[key]):
		var cached: ShaderMaterial = _materials[key]
		_ensure_globe_material(main, key, cached)
		return cached
	if _palette == null:
		_palette = SceneryPalette.texture()
	var m := ShaderMaterial.new()
	m.shader = load("res://assets/shaders/foliage.gdshader")
	m.set_shader_parameter("palette", _palette)
	m.set_shader_parameter("leaves", load("res://assets/art/foliage/leaves.png"))
	m.set_shader_parameter("far_trees", load("res://assets/art/foliage/far.png"))
	m.set_shader_parameter("far_normal", load("res://assets/art/foliage/far_normal.png"))
	m.set_shader_parameter("far_high", load("res://assets/art/foliage/far_high.png"))
	m.set_shader_parameter("far_high_normal", load("res://assets/art/foliage/far_high_normal.png"))
	m.set_shader_parameter("cover", cover)
	m.set_shader_parameter("palm", palm)
	_materials[key] = m
	_ensure_globe_material(main, key, m)
	return m


# The forest's middle distance (grove_view.gd): the far tree cards, a patch of them an instance.
static func grove_material(main: Node) -> ShaderMaterial:
	const KEY := "groves"
	if not _materials.has(KEY) or not is_instance_valid(_materials[KEY]):
		if _palette == null:
			_palette = SceneryPalette.texture()
		var m := ShaderMaterial.new()
		m.shader = load("res://assets/shaders/grove.gdshader")
		m.set_shader_parameter("palette", _palette)
		m.set_shader_parameter("far_trees", load("res://assets/art/foliage/far.png"))
		m.set_shader_parameter("far_normal", load("res://assets/art/foliage/far_normal.png"))
		m.set_shader_parameter("far_high", load("res://assets/art/foliage/far_high.png"))
		m.set_shader_parameter("far_high_normal", load("res://assets/art/foliage/far_high_normal.png"))
		_materials[KEY] = m
	_ensure_globe_material(main, KEY, _materials[KEY])
	return _materials[KEY]


static func all_materials() -> Array:
	return _materials.values()
